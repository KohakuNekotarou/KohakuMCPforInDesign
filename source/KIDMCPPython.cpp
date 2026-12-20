//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - the CPython this plug-in carries, hosted in the process. KIDMCPPython.h says what it is
//  and what a host must know; this file is how.
//
//  NO HEADER OF CPYTHON'S. Every function is found in python3NN.dll by its name (Bind) and called through a pointer whose
//   type is written here - so the types below are this file's word against the DLL's. They are CPython's documented ones
//   (docs.python.org/3/c-api), all but the PyInitConfig_* ones part of the Stable ABI, and every one of them is called by
//   a test program against the real DLL. A CPython that lacks one of the names is refused in Start(), by name.
//
//  STARTING CANNOT END THE PROCESS. Py_Initialize ends the process when it fails ("it is a fatal error if the
//   initialization fails"); Py_InitializeFromInitConfig (CPython 3.14) returns the failure in words. Only that one is used,
//   so a CPython older than 3.14 is refused. The configuration is the isolated one (PyInitConfig_Create's default): no
//   environment variable, no user site directory, no signal handler - and UTF-8 mode on, which CPython 3.15 makes the
//   default: open() reads and writes UTF-8 unless told otherwise, on every PC alike.
//   (The start installs no signal handler and loads no signal module. CPython itself installs its SIGINT handler the
//   first time a script imports signal - subprocess does. In a process without a console nothing ever sends that signal.)
//
//  STOPPING. Py_AddPendingCall has the interpreter call a function of ours at its next safe point, on its main thread;
//   that function raises KeyboardInterrupt there. Each run has a serial number, and a request carries the serial of the run
//   it was made for: one that arrives late finds another serial and does nothing. No signal is used (the process's signal
//   handling is the host's).
//
//========================================================================================

#include "VCPlugInHeaders.h"		// the precompiled header; the offline test supplies a stub of the same name

#include "KIDMCPPython.h"
#include "KIDMCPPythonBootstrap.h"

#include <windows.h>

#include <atomic>
#include <clocale>
#include <cstdint>
#include <cstdio>		// snprintf - the address a refusal names
#include <cstring>
#include <cwctype>		// towlower - a startup folder's name
#include <fcntl.h>		// _O_WRONLY ... - os.open's flags
#include <exception>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <thread>
#include <vector>

namespace
{
	typedef struct _object PyObject;
	typedef struct PyInitConfig PyInitConfig;
	typedef intptr_t PySize;				// Py_ssize_t

	const int kFileInput = 257;				// Py_file_input: the source is a sequence of statements
	const size_t kLargestFile = 64u * 1024u * 1024u;
	const int kVarArgs = 1;					// METH_VARARGS: the function takes (self, a tuple of the arguments)
	const int kDeepest = 64;				// how deep a value handed to the host may be nested
	const DWORD kShutdownMs = 5000;			// what Shutdown gives the functions a session left before it stops them

	// PyMethodDef: what PyCFunction_NewEx makes a function of. Python keeps the pointer, so one never moves or goes.
	struct MethodDef
	{
		const char* name;
		PyObject* (*function)(PyObject*, PyObject*);
		int flags;
		const char* doc;
	};

	// The functions of python3NN.dll this file calls. A "borrowed" result is not ours to release.
	struct Api
	{
		int (*IsInitialized)() = nullptr;
		PyInitConfig* (*InitConfigCreate)() = nullptr;
		void (*InitConfigFree)(PyInitConfig*) = nullptr;
		int (*InitConfigSetInt)(PyInitConfig*, const char*, int64_t) = nullptr;
		int (*InitConfigGetError)(PyInitConfig*, const char**) = nullptr;
		int (*InitializeFromInitConfig)(PyInitConfig*) = nullptr;
		const char* (*GetVersion)() = nullptr;

		PyObject* (*ImportAddModule)(const char*) = nullptr;									// borrowed
		PyObject* (*ModuleGetDict)(PyObject*) = nullptr;										// borrowed
		PyObject* (*CompileString)(const char*, const char*, int) = nullptr;
		PyObject* (*EvalCode)(PyObject*, PyObject*, PyObject*) = nullptr;
		PyObject* (*CallObject)(PyObject*, PyObject*) = nullptr;

		void (*ErrClear)() = nullptr;
		PyObject* (*ErrGetRaised)() = nullptr;
		void (*ErrSetNone)(PyObject*) = nullptr;
		PyObject** KeyboardInterrupt = nullptr;													// a variable of the DLL's

		PyObject* (*Repr)(PyObject*) = nullptr;
		PyObject* (*Str)(PyObject*) = nullptr;
		int (*IsTrue)(PyObject*) = nullptr;
		long (*LongAsLong)(PyObject*) = nullptr;
		PyObject* (*BoolFromLong)(long) = nullptr;
		const char* (*UnicodeAsUTF8AndSize)(PyObject*, PySize*) = nullptr;
		PyObject* (*UnicodeFromStringAndSize)(const char*, PySize) = nullptr;
		PyObject* (*BytesFromStringAndSize)(const char*, PySize) = nullptr;
		PyObject* (*TupleNew)(PySize) = nullptr;
		int (*TupleSetItem)(PyObject*, PySize, PyObject*) = nullptr;							// takes the item over
		PyObject* (*TupleGetItem)(PyObject*, PySize) = nullptr;								// borrowed
		PySize (*TupleSize)(PyObject*) = nullptr;
		int (*DictSetItemString)(PyObject*, const char*, PyObject*) = nullptr;
		PyObject* (*DictGetItemString)(PyObject*, const char*) = nullptr;						// borrowed

		void (*IncRef)(PyObject*) = nullptr;
		void (*DecRef)(PyObject*) = nullptr;
		int (*AddPendingCall)(int (*)(void*), void*) = nullptr;
		int (*GILStateCheck)() = nullptr;														// 1: this thread holds Python now

		// For the functions of the host's that scripts call (Provide).
		PyObject* (*CFunctionNewEx)(MethodDef*, PyObject*, PyObject*) = nullptr;
		PyObject* (*LongFromLongLong)(long long) = nullptr;
		long long (*LongAsLongLong)(PyObject*) = nullptr;										// -1 and an error raised
		PyObject* (*FloatFromDouble)(double) = nullptr;
		double (*FloatAsDouble)(PyObject*) = nullptr;											// -1.0 and an error raised
		PyObject* (*UnicodeDecodeUTF8)(const char*, PySize, const char*) = nullptr;
		PyObject* (*UnicodeAsEncodedString)(PyObject*, const char*, const char*) = nullptr;	// a str as bytes - a lone surrogate's too
		int (*BytesAsStringAndSize)(PyObject*, char**, PySize*) = nullptr;					// the bytes' own buffer: borrowed
		PyObject* (*ErrOccurred)() = nullptr;													// borrowed
		void (*ErrSetString)(PyObject*, const char*) = nullptr;
		PyObject** TypeError = nullptr;															// a variable of the DLL's

	};

	Api gApi;
	std::atomic<bool> gStarted(false);
	std::atomic<bool> gShut(false);
	std::string gBroken;						// why the one attempt to start the interpreter failed
	DWORD gThread = 0;							// the thread of Start(): the interpreter's main thread, and the only one that runs
	PyObject* gRun = nullptr;					// the bootstrap's _run, _rest, _shutdown and _install, held
	PyObject* gRest = nullptr;
	PyObject* gShutdown = nullptr;
	PyObject* gInstall = nullptr;
	PyObject* gCall = nullptr;					// ... and its _call: a function of one of the host's modules, called by the host
	PyObject* gNames = nullptr;					// the names of _kidmcp_host - the module is never let go, so they stay

	// A function of the host's that scripts call. Python holds def, so an entry is never taken out again.
	struct Provided
	{
		std::string name;
		KIDMCPPython::HostCall call = nullptr;
		MethodDef def = {};
	};
	std::vector<std::unique_ptr<Provided>> gProvided;		// the thread of Start() only

	uint64_t gSerial = 0;						// the last run's serial (the thread of Start() only)
	std::atomic<uint64_t> gRunning(0);			// the serial of the run in flight; 0 between runs
	std::atomic<uint64_t> gAsked(0);			// the run a stop was asked of
	std::atomic<uint64_t> gInsisted(0);		// the run a stop was asked of twice
	std::atomic<uint64_t> gTaken(0);			// the run a stop reached
	std::atomic<int> gQueued(0);				// calls of StopNow the interpreter still holds

	// An object of ours, released when this goes.
	struct Ref
	{
		PyObject* p;
		explicit Ref(PyObject* object) : p(object) {}
		~Ref() { if (p != nullptr) gApi.DecRef(p); }
		Ref(const Ref&) = delete;
		Ref& operator=(const Ref&) = delete;
		PyObject* Give() { PyObject* const given = p; p = nullptr; return given; }
	};

	std::string ToUtf8(const std::wstring& wide)
	{
		if (wide.empty())
			return std::string();
		const int size = ::WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
		if (size <= 0)
			return std::string();
		std::string utf8(static_cast<size_t>(size), '\0');
		::WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), &utf8[0], size, nullptr, nullptr);
		return utf8;
	}

	// The path in full, "." and ".." worked out, no backslash at its end. Empty for an empty one.
	std::wstring FullPath(const std::wstring& path)
	{
		if (path.empty())
			return std::wstring();
		std::vector<wchar_t> full(32768);
		const DWORD length = ::GetFullPathNameW(path.c_str(), static_cast<DWORD>(full.size()), full.data(), nullptr);
		if (length == 0 || length >= full.size())
			return path;
		std::wstring whole(full.data(), length);
		while (whole.size() > 3 && whole.back() == L'\\')
			whole.pop_back();
		return whole;
	}

	bool IsFolder(const std::wstring& path)
	{
		const DWORD attributes = ::GetFileAttributesW(path.c_str());
		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	}

	bool IsFile(const std::wstring& path)
	{
		const DWORD attributes = ::GetFileAttributesW(path.c_str());
		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
	}

	// A zip archive ends in its end-of-central-directory record ("PK" 5 6, 22 bytes), a comment of 65535 bytes at most after it.
	bool LooksLikeZip(const std::wstring& file)
	{
		std::ifstream in(file.c_str(), std::ios::binary | std::ios::ate);
		if (!in)
			return false;
		const std::streamoff size = in.tellg();
		if (size < 22)
			return false;
		const std::streamoff tail = (size < 65557) ? size : 65557;
		std::vector<char> bytes(static_cast<size_t>(tail));
		in.seekg(size - tail);
		in.read(bytes.data(), tail);
		if (in.gcount() != tail)
			return false;
		for (size_t at = bytes.size() - 21; at-- > 0; )
			if (bytes[at] == 'P' && bytes[at + 1] == 'K' && bytes[at + 2] == 5 && bytes[at + 3] == 6)
				return true;
		return false;
	}

	// NN of a name "python3NN.dll" (any case), -1 for another name - "python3.dll", the Stable ABI's forwarder, among them.
	int MinorOf(const std::wstring& name)
	{
		static const wchar_t kHead[] = L"python3";
		static const wchar_t kTail[] = L".dll";
		if (name.size() <= 7 + 4 || ::_wcsnicmp(name.c_str(), kHead, 7) != 0 || ::_wcsicmp(name.c_str() + name.size() - 4, kTail) != 0)
			return -1;
		int minor = 0;
		for (size_t at = 7; at < name.size() - 4; ++at)
		{
			if (name[at] < L'0' || name[at] > L'9' || minor > 9999)
				return -1;
			minor = minor * 10 + (name[at] - L'0');
		}
		return minor;
	}

	template <typename Function>
	void** Slot(Function& member)
	{
		return reinterpret_cast<void**>(&member);
	}

	// Finds every function in the DLL. False, and the names it lacks (each after a blank).
	bool Bind(HMODULE dll, std::string& missing)
	{
		const struct { const char* name; void** slot; } wanted[] = {
			{ "Py_IsInitialized", Slot(gApi.IsInitialized) },
			{ "PyInitConfig_Create", Slot(gApi.InitConfigCreate) },
			{ "PyInitConfig_Free", Slot(gApi.InitConfigFree) },
			{ "PyInitConfig_SetInt", Slot(gApi.InitConfigSetInt) },
			{ "PyInitConfig_GetError", Slot(gApi.InitConfigGetError) },
			{ "Py_InitializeFromInitConfig", Slot(gApi.InitializeFromInitConfig) },
			{ "Py_GetVersion", Slot(gApi.GetVersion) },
			{ "PyImport_AddModule", Slot(gApi.ImportAddModule) },
			{ "PyModule_GetDict", Slot(gApi.ModuleGetDict) },
			{ "Py_CompileString", Slot(gApi.CompileString) },
			{ "PyEval_EvalCode", Slot(gApi.EvalCode) },
			{ "PyObject_CallObject", Slot(gApi.CallObject) },
			{ "PyErr_Clear", Slot(gApi.ErrClear) },
			{ "PyErr_GetRaisedException", Slot(gApi.ErrGetRaised) },
			{ "PyErr_SetNone", Slot(gApi.ErrSetNone) },
			{ "PyExc_KeyboardInterrupt", Slot(gApi.KeyboardInterrupt) },
			{ "PyObject_Repr", Slot(gApi.Repr) },
			{ "PyObject_Str", Slot(gApi.Str) },
			{ "PyObject_IsTrue", Slot(gApi.IsTrue) },
			{ "PyLong_AsLong", Slot(gApi.LongAsLong) },
			{ "PyBool_FromLong", Slot(gApi.BoolFromLong) },
			{ "PyUnicode_AsUTF8AndSize", Slot(gApi.UnicodeAsUTF8AndSize) },
			{ "PyUnicode_FromStringAndSize", Slot(gApi.UnicodeFromStringAndSize) },
			{ "PyBytes_FromStringAndSize", Slot(gApi.BytesFromStringAndSize) },
			{ "PyTuple_New", Slot(gApi.TupleNew) },
			{ "PyTuple_SetItem", Slot(gApi.TupleSetItem) },
			{ "PyTuple_GetItem", Slot(gApi.TupleGetItem) },
			{ "PyTuple_Size", Slot(gApi.TupleSize) },
			{ "PyDict_SetItemString", Slot(gApi.DictSetItemString) },
			{ "PyDict_GetItemString", Slot(gApi.DictGetItemString) },
			{ "Py_IncRef", Slot(gApi.IncRef) },
			{ "Py_DecRef", Slot(gApi.DecRef) },
			{ "Py_AddPendingCall", Slot(gApi.AddPendingCall) },
			{ "PyGILState_Check", Slot(gApi.GILStateCheck) },
			{ "PyCFunction_NewEx", Slot(gApi.CFunctionNewEx) },
			{ "PyLong_FromLongLong", Slot(gApi.LongFromLongLong) },
			{ "PyLong_AsLongLong", Slot(gApi.LongAsLongLong) },
			{ "PyFloat_FromDouble", Slot(gApi.FloatFromDouble) },
			{ "PyFloat_AsDouble", Slot(gApi.FloatAsDouble) },
			{ "PyUnicode_DecodeUTF8", Slot(gApi.UnicodeDecodeUTF8) },
			{ "PyUnicode_AsEncodedString", Slot(gApi.UnicodeAsEncodedString) },
			{ "PyBytes_AsStringAndSize", Slot(gApi.BytesAsStringAndSize) },
			{ "PyErr_Occurred", Slot(gApi.ErrOccurred) },
			{ "PyErr_SetString", Slot(gApi.ErrSetString) },
			{ "PyExc_TypeError", Slot(gApi.TypeError) },
		};
		missing.clear();
		for (const auto& one : wanted)
		{
			*one.slot = reinterpret_cast<void*>(::GetProcAddress(dll, one.name));
			if (*one.slot == nullptr)
				missing += std::string(" ") + one.name;
		}
		return missing.empty();
	}

	// A str's text; empty when it has none to give as UTF-8 (the error is cleared).
	std::string TextOf(PyObject* str)
	{
		PySize size = 0;
		const char* const utf8 = (str != nullptr) ? gApi.UnicodeAsUTF8AndSize(str, &size) : nullptr;
		if (utf8 == nullptr)
		{
			gApi.ErrClear();
			return std::string();
		}
		return std::string(utf8, static_cast<size_t>(size));
	}

	// The error Python has raised, as text, and no longer raised. as: PyObject_Repr ("ZeroDivisionError('division by
	// zero')") or PyObject_Str (the message alone).
	std::string Raised(PyObject* (*as)(PyObject*))
	{
		Ref raised(gApi.ErrGetRaised());
		if (raised.p == nullptr)
			return "(Python raised nothing)";
		Ref text(as(raised.p));
		if (text.p == nullptr)
		{
			gApi.ErrClear();
			return "(a Python error that has no text)";
		}
		return TextOf(text.p);
	}

	PyObject* NewText(const std::string& utf8)
	{
		return gApi.UnicodeFromStringAndSize(utf8.data(), static_cast<PySize>(utf8.size()));
	}

	bool SetText(PyObject* names, const char* name, const std::string& utf8)
	{
		Ref text(NewText(utf8));
		return text.p != nullptr && gApi.DictSetItemString(names, name, text.p) == 0;
	}

	// One of the bootstrap's functions, held from now on; nullptr when it left none of that name.
	PyObject* Held(PyObject* names, const char* name)
	{
		PyObject* const function = gApi.DictGetItemString(names, name);
		if (function != nullptr)
			gApi.IncRef(function);
		return function;
	}


	// Runs the Python half once (KIDMCPPythonBootstrap.h) in a module of its own and keeps what it left.
	bool Bootstrap(const std::wstring& home, std::string& why)
	{
		PyObject* const module = gApi.ImportAddModule("_kidmcp_host");
		PyObject* const names = (module != nullptr) ? gApi.ModuleGetDict(module) : nullptr;
		PyObject* const builtins = gApi.ImportAddModule("builtins");
		if (names == nullptr || builtins == nullptr || gApi.DictSetItemString(names, "__builtins__", builtins) != 0
			|| !SetText(names, "_folder", ToUtf8(home)))
		{
			why = "the Python half of the plug-in found no module to run in: " + Raised(gApi.Repr);
			return false;
		}
		gApi.IncRef(module);		// never let go: its functions are called until the process ends
		Ref code(gApi.CompileString(KIDMCPPython::kBootstrap, KIDMCPPython::kHostFile, kFileInput));
		if (code.p == nullptr)
		{
			why = "the Python half of the plug-in did not compile: " + Raised(gApi.Repr);
			return false;
		}
		Ref done(gApi.EvalCode(code.p, names, names));
		if (done.p == nullptr)
		{
			why = "the Python half of the plug-in did not start: " + Raised(gApi.Repr);
			return false;
		}
		gRun = Held(names, "_run");
		gRest = Held(names, "_rest");
		gShutdown = Held(names, "_shutdown");
		gInstall = Held(names, "_install");
		gCall = Held(names, "_call");
		if (gRun == nullptr || gRest == nullptr || gShutdown == nullptr || gInstall == nullptr || gCall == nullptr)
		{
			why = "the Python half of the plug-in left no _run, _rest, _shutdown, _install or _call";
			return false;
		}
		gNames = names;
		return true;
	}

	// Called by the interpreter on its main thread at a safe point: the running script gets a KeyboardInterrupt - when it
	// is still the run the request was made for.
	int StopNow(void* argument)
	{
		--gQueued;
		const uint64_t serial = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(argument));
		if (serial == 0 || gRunning.load() != serial)
			return 0;
		gTaken = serial;
		// Asked twice: this call comes again at the next safe point, and the next, until the run is over - a script that
		// swallows one KeyboardInterrupt is thrown out of the handler that swallowed it.
		if (gInsisted.load() == serial && gQueued.load() == 0)
		{
			++gQueued;
			if (gApi.AddPendingCall(StopNow, argument) != 0)
				--gQueued;
		}
		gApi.ErrSetNone(*gApi.KeyboardInterrupt);
		return -1;
	}

	// True when the interpreter can be asked something now, on this thread.
	bool Awake(std::string& why)
	{
		if (!gStarted)
			why = "Python is not started";
		else if (gShut)
			why = "Python was shut down (the process is ending)";
		else if (::GetCurrentThreadId() != gThread)
			why = "Python runs on the main thread only (the thread that started it), and this is another";
		else
			return true;
		return false;
	}

	// True when a run can begin now, on this thread.
	bool Ready(std::string& why)
	{
		if (!Awake(why))
			return false;
		if (gRunning.load() != 0)
		{
			why = "a Python script is running already (one at a time)";
			return false;
		}
		return true;
	}

	// ---- values between a script and the host (KIDMCPWire) -------------------------------------------------------------
	// A value crosses as a tuple whose first item is one letter, its kind (KIDMCPPython.h lists them). Reading one that
	// a script made trusts nothing about it: every function used here answers a wrong type with an error, not a crash.

	// False, with a TypeError of these words raised in place of whatever was.
	bool Refuse(const char* words)
	{
		gApi.ErrClear();
		gApi.ErrSetString(*gApi.TypeError, words);
		return false;
	}

	const char kShape[] = "a value for the host must be a tuple that begins with its kind: ('n',) ('b', flag) ('i', integer) ('f', number) "
						  "('s', text) ('l', (value, ...)) ('r', ((name, value), ...)) ('o', specifier, class) ('e', code, name) ('u', points) "
						  "('d', microseconds) ('p', path) ('c', number)";

	// A str's text, as UTF-8. False (a TypeError raised) for what is no str.
	// A LONE SURROGATE GOES AS ITS OWN THREE BYTES (2026-11-16, another plug-in's regression: findWhat = 'c\udc00t' was refused here -
	//  "its text must be ... one that can be written as UTF-8" - where ExtendScript hands "c\uDC00t" to InDesign as it is,
	//  and InDesign's UTF-16 holds it). UTF-8 has no form for one, so Python's own "surrogatepass" writes it, ED A0..BF xx,
	//  and the DOM's side reads those back as the one UTF-16 unit (KIDMCPDomRequest's TextIn); a text without one is the
	//  UTF-8 it always was.
	bool TextInto(PyObject* str, std::string& out)
	{
		PySize size = 0;
		const char* const utf8 = gApi.UnicodeAsUTF8AndSize(str, &size);
		if (utf8 != nullptr)
		{
			out.assign(utf8, static_cast<size_t>(size));
			return true;
		}
		gApi.ErrClear();
		Ref bytes(gApi.UnicodeAsEncodedString(str, "utf-8", "surrogatepass"));
		char* data = nullptr;
		if (bytes.p == nullptr || gApi.BytesAsStringAndSize(bytes.p, &data, &size) != 0 || data == nullptr)
			return Refuse("a value for the host: its text must be a str");
		out.assign(data, static_cast<size_t>(size));
		return true;
	}

	// The value a script handed over. False with a Python error raised: TypeError for another shape, and what the
	// conversion itself raised for a number (OverflowError for an integer beyond 64 bits).
	bool FromPython(PyObject* object, KIDMCPWire& out, int depth)
	{
		if (depth > kDeepest)
			return Refuse("a value for the host is nested deeper than 64 levels");
		const PySize size = gApi.TupleSize(object);		// -1, an error raised, for what is no tuple
		std::string kind;
		if (size < 1 || !TextInto(gApi.TupleGetItem(object, 0), kind) || kind.size() != 1)
			return Refuse(kShape);
		PyObject* const first = (size > 1) ? gApi.TupleGetItem(object, 1) : nullptr;
		PyObject* const second = (size > 2) ? gApi.TupleGetItem(object, 2) : nullptr;
		const PySize wanted = (kind[0] == 'n') ? 1 : (kind[0] == 'o' || kind[0] == 'e') ? 3 : 2;
		if (size != wanted)
			return Refuse(kShape);
		switch (kind[0])
		{
			case 'n':
				out.kind = KIDMCPWire::kNone;
				return true;
			case 'b':
			{
				const int flag = gApi.IsTrue(first);
				if (flag < 0)
					return false;						// its __bool__ raised: that error stands
				out.kind = KIDMCPWire::kBool;
				out.b = (flag == 1);
				return true;
			}
			case 'i':
			case 'd':
			case 'c':
				out.i = gApi.LongAsLongLong(first);
				if (gApi.ErrOccurred() != nullptr)
					return false;
				out.kind = (kind[0] == 'i') ? KIDMCPWire::kInt : (kind[0] == 'd') ? KIDMCPWire::kDate : KIDMCPWire::kFunction;
				return true;
			case 'f':
			case 'u':
				out.f = gApi.FloatAsDouble(first);
				if (gApi.ErrOccurred() != nullptr)
					return false;
				out.kind = (kind[0] == 'f') ? KIDMCPWire::kFloat : KIDMCPWire::kUnit;
				return true;
			case 's':
			case 'p':
				out.kind = (kind[0] == 's') ? KIDMCPWire::kText : KIDMCPWire::kFile;
				return TextInto(first, out.text);
			case 'o':
				out.kind = KIDMCPWire::kObject;
				return TextInto(first, out.text) && TextInto(second, out.more);
			case 'e':
				out.i = gApi.LongAsLongLong(first);
				if (gApi.ErrOccurred() != nullptr)
					return false;
				out.kind = KIDMCPWire::kEnum;
				return TextInto(second, out.text);
			case 'l':
			{
				const PySize count = gApi.TupleSize(first);
				if (count < 0)
					return Refuse(kShape);
				out.kind = KIDMCPWire::kList;
				out.items.resize(static_cast<size_t>(count));
				for (PySize at = 0; at < count; ++at)
					if (!FromPython(gApi.TupleGetItem(first, at), out.items[static_cast<size_t>(at)], depth + 1))
						return false;
				return true;
			}
			case 'r':
			{
				const PySize count = gApi.TupleSize(first);
				if (count < 0)
					return Refuse(kShape);
				out.kind = KIDMCPWire::kRecord;
				out.items.resize(static_cast<size_t>(count));
				out.names.resize(static_cast<size_t>(count));
				for (PySize at = 0; at < count; ++at)
				{
					PyObject* const pair = gApi.TupleGetItem(first, at);
					if (gApi.TupleSize(pair) != 2)
						return Refuse(kShape);
					if (!TextInto(gApi.TupleGetItem(pair, 0), out.names[static_cast<size_t>(at)])
						|| !FromPython(gApi.TupleGetItem(pair, 1), out.items[static_cast<size_t>(at)], depth + 1))
						return false;
				}
				return true;
			}
			default:
				return Refuse(kShape);
		}
	}

	// A tuple of these, each taken over; nullptr - each let go, Python's error raised - when one of them is nullptr.
	PyObject* TupleOf(std::initializer_list<PyObject*> items)
	{
		bool whole = true;
		for (PyObject* const item : items)
			whole = whole && (item != nullptr);
		PyObject* const tuple = whole ? gApi.TupleNew(static_cast<PySize>(items.size())) : nullptr;
		PySize at = 0;
		for (PyObject* const item : items)
		{
			if (tuple != nullptr)
				gApi.TupleSetItem(tuple, at++, item);
			else if (item != nullptr)
				gApi.DecRef(item);
		}
		return tuple;
	}

	PyObject* Letter(char kind)
	{
		return gApi.UnicodeFromStringAndSize(&kind, 1);
	}

	// Text of the host's as a str: a lone surrogate's own three bytes become that code point (TextInto's way back -
	// 2026-11-16), and bytes that are no UTF-8 become U+FFFD, so that a text can always be handed over.
	PyObject* HostText(const std::string& utf8)
	{
		PyObject* const text = gApi.UnicodeDecodeUTF8(utf8.data(), static_cast<PySize>(utf8.size()), "surrogatepass");
		if (text != nullptr)
			return text;
		gApi.ErrClear();
		return gApi.UnicodeDecodeUTF8(utf8.data(), static_cast<PySize>(utf8.size()), "replace");
	}

	// The value for a script: a new object, or nullptr with Python's error raised (no memory).
	PyObject* ToPython(const KIDMCPWire& wire)
	{
		switch (wire.kind)
		{
			case KIDMCPWire::kNone:		return TupleOf({ Letter('n') });
			case KIDMCPWire::kBool:		return TupleOf({ Letter('b'), gApi.BoolFromLong(wire.b ? 1 : 0) });
			case KIDMCPWire::kInt:		return TupleOf({ Letter('i'), gApi.LongFromLongLong(wire.i) });
			case KIDMCPWire::kFloat:	return TupleOf({ Letter('f'), gApi.FloatFromDouble(wire.f) });
			case KIDMCPWire::kUnit:		return TupleOf({ Letter('u'), gApi.FloatFromDouble(wire.f) });
			case KIDMCPWire::kDate:		return TupleOf({ Letter('d'), gApi.LongFromLongLong(wire.i) });
			case KIDMCPWire::kFunction:	return TupleOf({ Letter('c'), gApi.LongFromLongLong(wire.i) });
			case KIDMCPWire::kText:		return TupleOf({ Letter('s'), HostText(wire.text) });
			case KIDMCPWire::kFile:		return TupleOf({ Letter('p'), HostText(wire.text) });
			case KIDMCPWire::kObject:	return TupleOf({ Letter('o'), HostText(wire.text), HostText(wire.more) });
			case KIDMCPWire::kEnum:		return TupleOf({ Letter('e'), gApi.LongFromLongLong(wire.i), HostText(wire.text) });
			case KIDMCPWire::kError:	return TupleOf({ Letter('!'), gApi.LongFromLongLong(wire.i), HostText(wire.text) });
			case KIDMCPWire::kList:
			case KIDMCPWire::kRecord:
			{
				const bool named = (wire.kind == KIDMCPWire::kRecord);
				Ref items(gApi.TupleNew(static_cast<PySize>(wire.items.size())));
				if (items.p == nullptr)
					return nullptr;
				for (size_t at = 0; at < wire.items.size(); ++at)
				{
					PyObject* one = ToPython(wire.items[at]);
					if (named)
						one = TupleOf({ HostText(at < wire.names.size() ? wire.names[at] : std::string()), one });
					if (one == nullptr)
						return nullptr;
					gApi.TupleSetItem(items.p, static_cast<PySize>(at), one);
				}
				return TupleOf({ Letter(named ? 'r' : 'l'), items.Give() });
			}
		}
		return TupleOf({ Letter('n') });
	}

	// What Python calls for every function given with Provide: self is the function's place in gProvided.
	PyObject* Called(PyObject* self, PyObject* arguments)
	{
		// No C++ exception may leave through the interpreter's own frames.
		try
		{
			KIDMCPWire answer;
			if (gShut)
				answer = KIDMCPWire::Error(0, "the host is shut down (the program is ending): nothing more is asked of it");
			else if (::GetCurrentThreadId() != gThread)
				answer = KIDMCPWire::Error(0, "the host is asked from the main thread only - the thread the script itself runs on - and this is a thread the script started");
			else
			{
				const long long at = gApi.LongAsLongLong(self);
				const KIDMCPPython::HostCall call = (at >= 0 && static_cast<size_t>(at) < gProvided.size()) ? gProvided[static_cast<size_t>(at)]->call : nullptr;
				if (call == nullptr)
				{
					Refuse("this function of the host's is not there");
					return nullptr;
				}
				const PySize count = gApi.TupleSize(arguments);
				std::vector<KIDMCPWire> values(static_cast<size_t>(count > 0 ? count : 0));
				for (PySize n = 0; n < count; ++n)
					if (!FromPython(gApi.TupleGetItem(arguments, n), values[static_cast<size_t>(n)], 0))
						return nullptr;
				bool taken = false;
				try
				{
					taken = call(values, answer);
				}
				catch (const std::exception& error)
				{
					answer = KIDMCPWire::Error(0, std::string("the host failed: ") + error.what());
				}
				catch (...)
				{
					answer = KIDMCPWire::Error(0, "the host failed");
				}
				if (!taken && answer.kind != KIDMCPWire::kError)
					answer = KIDMCPWire::Error(0, "the host refused and gave no reason");
				// The host called back into Python while it answered (KIDMCPPython::Call), and what left that call is
				// still raised - the run's own stop: it goes on to the script from here, in place of the answer.
				if (gApi.ErrOccurred() != nullptr)
					return nullptr;
			}
			return ToPython(answer);
		}
		catch (...)
		{
			Refuse("the host could not take the call (no memory)");
			return nullptr;
		}
	}

	// The whole file's bytes. False and why.
	bool ReadWhole(const std::wstring& path, std::string& bytes, std::string& why)
	{
		if (IsFolder(path))
		{
			why = ToUtf8(path) + " is a folder, not a file";
			return false;
		}
		std::ifstream in(path.c_str(), std::ios::binary | std::ios::ate);
		if (!in)
		{
			why = "there is no file " + ToUtf8(path) + " that can be read";
			return false;
		}
		const std::streamoff size = in.tellg();
		if (size < 0 || static_cast<unsigned long long>(size) > kLargestFile)
		{
			why = ToUtf8(path) + " is larger than 64 MB";
			return false;
		}
		bytes.assign(static_cast<size_t>(size), '\0');
		in.seekg(0);
		if (size > 0)
			in.read(&bytes[0], size);
		if (in.gcount() != size)
		{
			why = ToUtf8(path) + " could not be read to its end";
			return false;
		}
		return true;
	}

	// The C library's locale, which is one for the whole process (the host and CPython share the C library): a script that
	// sets it - locale.setlocale(locale.LC_ALL, '') is a common line - would leave the host reading and writing numbers
	// by it ("1,5"). RunObject puts back the one it found.
	std::string LocaleNow()
	{
		const char* const now = std::setlocale(LC_ALL, nullptr);
		return (now != nullptr) ? now : "";
	}

	// Runs source (a str, or a file's bytes - the caller's object) through the bootstrap's _run. given: what the host
	// hands this run by name, or nullptr - a tuple of (name, value) pairs for _run, each value as it crosses for Provide.
	// asText: the value as text, not its repr() (KIDMCPPython::RunText).
	bool RunObject(PyObject* source, const std::string& label, const std::string& path, bool fresh, const KIDMCPPython::Given* given,
				   bool asText, KIDMCPPython::Outcome& out, std::string& why)
	{
		Ref arguments(gApi.TupleNew(6));
		Ref labelText(NewText(label));
		Ref pathText(NewText(path));
		Ref freshFlag(gApi.BoolFromLong(fresh ? 1 : 0));
		Ref textFlag(gApi.BoolFromLong(asText ? 1 : 0));
		const size_t count = (given != nullptr) ? given->size() : 0;
		Ref handed(gApi.TupleNew(static_cast<PySize>(count)));
		bool whole = (handed.p != nullptr);
		for (size_t at = 0; whole && at < count; ++at)
		{
			PyObject* const pair = TupleOf({ HostText((*given)[at].first), ToPython((*given)[at].second) });
			whole = (pair != nullptr);
			if (whole)
				gApi.TupleSetItem(handed.p, static_cast<PySize>(at), pair);
		}
		if (arguments.p == nullptr || labelText.p == nullptr || pathText.p == nullptr || freshFlag.p == nullptr || textFlag.p == nullptr
			|| !whole)
		{
			why = "the script could not be handed to Python: " + Raised(gApi.Repr);
			return false;
		}
		gApi.IncRef(source);
		gApi.TupleSetItem(arguments.p, 0, source);
		gApi.TupleSetItem(arguments.p, 1, labelText.Give());
		gApi.TupleSetItem(arguments.p, 2, pathText.Give());
		gApi.TupleSetItem(arguments.p, 3, freshFlag.Give());
		gApi.TupleSetItem(arguments.p, 4, handed.Give());
		gApi.TupleSetItem(arguments.p, 5, textFlag.Give());

		const std::string locale = LocaleNow();
		const uint64_t serial = ++gSerial;
		gRunning = serial;
		Ref result(gApi.CallObject(gRun, arguments.p));
		gRunning = 0;
		out.stopped = (gTaken.load() == serial);
		if (!locale.empty() && LocaleNow() != locale)
			std::setlocale(LC_ALL, locale.c_str());

		if (result.p == nullptr || gApi.TupleSize(result.p) != 10)
		{
			// _run did not come to its report: a stop that insists caught it between the script and the report, or a
			// script took away what _run stands on (Python's own builtins, say). What was printed is still there.
			const std::string raised = (result.p == nullptr) ? Raised(gApi.Repr) : std::string("its runner gave no report");
			gApi.ErrClear();
			out.error = out.stopped ? raised
									: "Python could not run the script - a script before it may have broken Python for the rest of this session (restarting the program gives it back): " + raised;
			Ref rest(gApi.CallObject(gRest, nullptr));
			if (rest.p == nullptr || gApi.TupleSize(rest.p) != 2)
				gApi.ErrClear();
			else
			{
				out.printed = TextOf(gApi.TupleGetItem(rest.p, 0));
				out.printedCut = gApi.IsTrue(gApi.TupleGetItem(rest.p, 1)) == 1;
			}
			return true;
		}
		out.hasValue = gApi.IsTrue(gApi.TupleGetItem(result.p, 0)) == 1;
		out.value = TextOf(gApi.TupleGetItem(result.p, 1));
		out.valueCut = gApi.IsTrue(gApi.TupleGetItem(result.p, 2)) == 1;
		out.printed = TextOf(gApi.TupleGetItem(result.p, 3));
		out.printedCut = gApi.IsTrue(gApi.TupleGetItem(result.p, 4)) == 1;
		out.error = TextOf(gApi.TupleGetItem(result.p, 5));
		out.errorLine = static_cast<int>(gApi.LongAsLong(gApi.TupleGetItem(result.p, 6)));
		out.errorSource = TextOf(gApi.TupleGetItem(result.p, 7));
		out.none = gApi.IsTrue(gApi.TupleGetItem(result.p, 8)) == 1;
		out.note = TextOf(gApi.TupleGetItem(result.p, 9));
		gApi.ErrClear();
		return true;
	}
}

namespace KIDMCPPython
{
	bool Locate(const std::wstring& folder, std::wstring& dll, std::string& why)
	{
		dll.clear();
		why.clear();
		const std::wstring home = FullPath(folder);
		if (home.empty() || !IsFolder(home))
		{
			why = "there is no folder " + ToUtf8(home.empty() ? folder : home) + " (the CPython this plug-in carries)";
			return false;
		}
		int minor = -1;
		WIN32_FIND_DATAW found = {};
		const HANDLE search = ::FindFirstFileW((home + L"\\python3*.dll").c_str(), &found);
		if (search != INVALID_HANDLE_VALUE)
		{
			do
			{
				const int one = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? -1 : MinorOf(found.cFileName);
				if (one > minor)
					minor = one;
			} while (::FindNextFileW(search, &found));
			::FindClose(search);
		}
		if (minor < 0)
		{
			why = ToUtf8(home) + " holds no python3NN.dll (the CPython this plug-in carries)";
			return false;
		}
		const std::wstring name = L"python3" + std::to_wstring(minor);
		const std::wstring stem = home + L"\\" + name;
		if (!IsFile(stem + L"._pth"))
			why = ToUtf8(home) + " holds " + ToUtf8(name) + ".dll and not " + ToUtf8(name) + "._pth (the file that keeps Python away from this PC's own Python)";
		else if (!IsFile(stem + L".zip"))
			why = ToUtf8(home) + " holds " + ToUtf8(name) + ".dll and not " + ToUtf8(name) + ".zip (Python's standard library)";
		else if (!LooksLikeZip(stem + L".zip"))
			why = ToUtf8(name) + ".zip in " + ToUtf8(home) + " (Python's standard library) is not a whole zip archive";
		else
		{
			dll = stem + L".dll";
			return true;
		}
		return false;
	}

	bool Start(const std::wstring& folder, std::string& why)
	{
		why.clear();
		if (gStarted)
			return true;
		if (!gBroken.empty())
		{
			why = gBroken;
			return false;
		}
		const std::wstring home = FullPath(folder);
		std::wstring dll;
		if (!Locate(home.empty() ? folder : home, dll, why))
			return false;

		const HMODULE module = ::LoadLibraryExW(dll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
		if (module == nullptr)
		{
			const DWORD error = ::GetLastError();
			why = "Windows could not load " + ToUtf8(dll) + " (error " + std::to_string(error) + ")";
			return false;
		}
		std::string missing;
		if (!Bind(module, missing))
		{
			gApi = Api();
			::FreeLibrary(module);
			why = ToUtf8(dll) + " is not a CPython this plug-in can host: it has no" + missing + " (CPython 3.14 or later is needed)";
			return false;
		}
		if (gApi.IsInitialized() != 0)
		{
			why = "a Python interpreter is started already from " + ToUtf8(dll) + " in this process, and not by this plug-in";
			return false;
		}

		// From here on a failure is kept and the start never tried again: an interpreter half started is not to be trusted.
		PyInitConfig* const config = gApi.InitConfigCreate();
		if (config == nullptr)
		{
			gBroken = why = "CPython in " + ToUtf8(home) + " could not make its configuration (no memory)";
			return false;
		}
		// write_bytecode 0 (2026-11-15): no __pycache__ folder appears beside a script's own files (the Scripts panel's
		// folders among them) - and a module read again because its file changed (the bootstrap's _reread) is compiled from
		// the file: CPython takes a .pyc for good when the source's time, in whole seconds, and its size are the same.
		const bool started = gApi.InitConfigSetInt(config, "install_signal_handlers", 0) == 0
						  && gApi.InitConfigSetInt(config, "utf8_mode", 1) == 0
						  && gApi.InitConfigSetInt(config, "write_bytecode", 0) == 0
						  && gApi.InitializeFromInitConfig(config) == 0;
		if (!started)
		{
			const char* message = nullptr;
			gApi.InitConfigGetError(config, &message);
			why = "CPython in " + ToUtf8(home) + " did not start: " + ((message != nullptr) ? message : "it gave no reason");
		}
		gApi.InitConfigFree(config);
		if (!started)
		{
			gBroken = why;
			return false;
		}
		gThread = ::GetCurrentThreadId();
		const bool booted = Bootstrap(home, why);
		if (!booted)
		{
			gBroken = why;
			return false;
		}
		gStarted = true;
		return true;
	}

	bool Started()
	{
		return gStarted;
	}

	std::string Version()
	{
		if (!gStarted)
			return std::string();
		const char* const version = gApi.GetVersion();		// "3.14.10 (tags/v3.14.10:..., ...) [MSC v.1944 64 bit (AMD64)]"
		const std::string text = (version != nullptr) ? version : "";
		return text.substr(0, text.find(' '));
	}

	void Shutdown()
	{
		if (!gStarted || gShut || gRunning.load() != 0 || ::GetCurrentThreadId() != gThread)
			return;
		gShut = true;
		// A TIME LIMIT (2026-12-15, the review before the MCP edition ships). What runs here - the atexit functions and the
		//  finalizers the session's scripts left - runs on InDesign's main thread while it quits, and nothing could stop one
		//  that does not end: StopNow and RequestStop act on a run, and this was none, so InDesign never ended. It is one now:
		//  after kShutdownMs a stop is asked twice (insisting - StopNow asks again at every safe point), and the function
		//  running then, and each one after it, is thrown out with KeyboardInterrupt at its next line of Python (atexit and
		//  the collector say "Exception ignored" and go on). A function waiting inside C - a lock, an Event, a queue,
		//  a thread's join - is not reached until that wait ends (measured 2026-12-15 on a run: Event.wait(3) and
		//  Lock.acquire(timeout=3) stopped at 3 s); time.sleep is reached - the bootstrap's sleeps in slices.
		const uint64_t serial = ++gSerial;
		gRunning = serial;
		HANDLE ended = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
		std::thread watch;
		if (ended != nullptr)
		{
			try
			{
				watch = std::thread([ended]()
					{
						if (::WaitForSingleObject(ended, kShutdownMs) == WAIT_TIMEOUT)
						{
							RequestStop();
							RequestStop();		// the second insists
						}
					});
			}
			catch (...)
			{
			}
		}
		Ref done(gApi.CallObject(gShutdown, nullptr));
		if (done.p == nullptr)
			gApi.ErrClear();
		gRunning = 0;
		if (ended != nullptr)
		{
			::SetEvent(ended);
			if (watch.joinable())
				watch.join();
			::CloseHandle(ended);
		}
	}

	bool RunText(const std::string& utf8, const std::string& name, bool fresh, Outcome& out, std::string& why, const Given* given,
				 bool asText)
	{
		out = Outcome();
		why.clear();
		if (!Ready(why))
			return false;
		const size_t mark = (utf8.size() >= 3 && utf8.compare(0, 3, "\xEF\xBB\xBF") == 0) ? 3 : 0;
		Ref source(gApi.UnicodeFromStringAndSize(utf8.data() + mark, static_cast<PySize>(utf8.size() - mark)));
		if (source.p == nullptr)
		{
			why = "the script is not UTF-8: " + Raised(gApi.Str);
			return false;
		}
		return RunObject(source.p, name.empty() ? std::string("<script>") : name, std::string(), fresh, given, asText, out, why);
	}

	bool RunFile(const std::wstring& path, bool fresh, Outcome& out, std::string& why, const Given* given, bool asText)
	{
		out = Outcome();
		why.clear();
		if (!Ready(why))
			return false;
		const std::wstring whole = FullPath(path);
		std::string bytes;
		if (!ReadWhole(whole, bytes, why))
			return false;
		Ref source(gApi.BytesFromStringAndSize(bytes.data(), static_cast<PySize>(bytes.size())));
		if (source.p == nullptr)
		{
			why = ToUtf8(whole) + " could not be handed to Python: " + Raised(gApi.Repr);
			return false;
		}
		const std::string name = ToUtf8(whole);
		return RunObject(source.p, name, name, fresh, given, asText, out, why);
	}

	bool Call(const std::string& module, const std::string& function, const std::vector<KIDMCPWire>& values, Outcome& out, std::string& why)
	{
		out = Outcome();
		why.clear();
		if (!Awake(why))
			return false;
		// THE SCRIPT THAT RUNS MAY BE OUTSIDE PYTHON: inside a function of the system's it reached through ctypes, which
		//  lets go of Python for the call - and a function that runs a message loop (a message box) lets the host be
		//  called from in there. Python cannot be entered then (nothing of it may be touched by a thread that does not hold
		//  it: an access violation, measured 2026-11-14), so the call is refused. Asked before anything else of Python's.
		if (gApi.GILStateCheck() != 1)
		{
			why = "the Python script that runs is outside Python now (inside a system function it called), and nothing of Python can be called until it is back";
			return false;
		}
		// (An error of Python's own still raised: a call before this one, inside the same run, was ended by the run's
		//  stop, and the script has not been reached again yet. Nothing more is run until it has.)
		if (gApi.ErrOccurred() != nullptr)
		{
			why = "Python is being stopped: the script that runs has not taken its stop yet";
			return false;
		}
		const uint64_t outer = gRunning.load();		// the run this call is made inside; 0 for none
		Ref handed(gApi.TupleNew(static_cast<PySize>(values.size())));
		bool whole = (handed.p != nullptr);
		for (size_t at = 0; whole && at < values.size(); ++at)
		{
			PyObject* const one = ToPython(values[at]);
			whole = (one != nullptr);
			if (whole)
				gApi.TupleSetItem(handed.p, static_cast<PySize>(at), one);
		}
		Ref arguments(whole ? TupleOf({ NewText(module), NewText(function), handed.Give(), gApi.BoolFromLong(outer != 0 ? 1 : 0) }) : nullptr);
		if (arguments.p == nullptr)
		{
			why = "the call could not be handed to Python: " + Raised(gApi.Repr);
			gApi.ErrClear();
			return false;
		}

		const std::string locale = LocaleNow();
		const uint64_t serial = (outer != 0) ? outer : ++gSerial;
		if (outer == 0)
			gRunning = serial;
		Ref result(gApi.CallObject(gCall, arguments.p));
		if (outer == 0)
		{
			gRunning = 0;
			if (!locale.empty() && LocaleNow() != locale)
				std::setlocale(LC_ALL, locale.c_str());
		}
		out.stopped = (gTaken.load() == serial) && (outer == 0 || result.p == nullptr);
		if (result.p == nullptr && outer != 0)
		{
			// Inside a run, what left the call is the run's own - its stop. It stays raised, and goes on to the script the
			// call was made inside when the host returns to it (Called).
			out.error = "KeyboardInterrupt: the script the call was made inside is being stopped, and the call with it";
			return true;
		}
		if (result.p == nullptr || gApi.TupleSize(result.p) != 10)
		{
			const std::string raised = (result.p == nullptr) ? Raised(gApi.Repr) : std::string("its runner gave no report");
			gApi.ErrClear();
			out.error = out.stopped ? raised : "Python could not make the call: " + raised;
			Ref rest(gApi.CallObject(gRest, nullptr));
			if (rest.p == nullptr || gApi.TupleSize(rest.p) != 2)
				gApi.ErrClear();
			else
			{
				out.printed = TextOf(gApi.TupleGetItem(rest.p, 0));
				out.printedCut = gApi.IsTrue(gApi.TupleGetItem(rest.p, 1)) == 1;
			}
			return true;
		}
		out.hasValue = gApi.IsTrue(gApi.TupleGetItem(result.p, 0)) == 1;
		out.value = TextOf(gApi.TupleGetItem(result.p, 1));
		out.valueCut = gApi.IsTrue(gApi.TupleGetItem(result.p, 2)) == 1;
		out.printed = TextOf(gApi.TupleGetItem(result.p, 3));
		out.printedCut = gApi.IsTrue(gApi.TupleGetItem(result.p, 4)) == 1;
		out.error = TextOf(gApi.TupleGetItem(result.p, 5));
		out.errorLine = static_cast<int>(gApi.LongAsLong(gApi.TupleGetItem(result.p, 6)));
		out.errorSource = TextOf(gApi.TupleGetItem(result.p, 7));
		out.none = gApi.IsTrue(gApi.TupleGetItem(result.p, 8)) == 1;
		gApi.ErrClear();
		return true;
	}

	void RequestStop()
	{
		const uint64_t serial = gRunning.load();
		if (serial == 0)
			return;
		if (gAsked.exchange(serial) == serial)
			gInsisted = serial;
		++gQueued;
		if (gApi.AddPendingCall(StopNow, reinterpret_cast<void*>(static_cast<uintptr_t>(serial))) != 0)
			--gQueued;
	}

	bool Running()
	{
		return gRunning.load() != 0;
	}


	bool Provide(const char* name, HostCall call, std::string& why)
	{
		why.clear();
		if (name == nullptr || *name == '\0' || call == nullptr)
		{
			why = "a function for scripts needs a name and the function";
			return false;
		}
		if (!Awake(why))
			return false;
		size_t at = 0;
		while (at < gProvided.size() && gProvided[at]->name != name)
			++at;
		if (at == gProvided.size())
		{
			if (gApi.DictGetItemString(gNames, name) != nullptr)
			{
				why = std::string("_kidmcp_host has a ") + name + " of its own already";
				return false;
			}
			gProvided.emplace_back(new Provided);
			Provided& entry = *gProvided.back();
			entry.name = name;
			entry.def.name = entry.name.c_str();
			entry.def.function = Called;
			entry.def.flags = kVarArgs;
			entry.def.doc = nullptr;
		}
		Provided& entry = *gProvided[at];
		Ref self(gApi.LongFromLongLong(static_cast<long long>(at)));
		Ref function((self.p != nullptr) ? gApi.CFunctionNewEx(&entry.def, self.p, nullptr) : nullptr);
		if (function.p == nullptr || gApi.DictSetItemString(gNames, name, function.p) != 0)
		{
			why = std::string("Python could not take the function ") + name + ": " + Raised(gApi.Repr);
			return false;
		}
		entry.call = call;
		return true;
	}

	bool InstallModule(const char* name, const std::string& source, std::string& why)
	{
		why.clear();
		if (name == nullptr || *name == '\0')
		{
			why = "a module needs a name";
			return false;
		}
		if (!Ready(why))
			return false;
		Ref arguments(TupleOf({ NewText(name), NewText(source) }));
		if (arguments.p == nullptr)
		{
			why = std::string("the module ") + name + " could not be handed to Python: " + Raised(gApi.Repr);
			return false;
		}
		Ref done(gApi.CallObject(gInstall, arguments.p));
		if (done.p == nullptr)
		{
			why = std::string("the module ") + name + " did not load: " + Raised(gApi.Repr);
			return false;
		}
		return true;
	}
}
