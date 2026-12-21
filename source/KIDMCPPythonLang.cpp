//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - Python, one of InDesign's scripting languages. KIDMCPPythonLang.h says what it is; this
//  file is the three implementations on kKIDMCPPythonMgrBoss - the language's manager, its engine, its runner - made as
//  the SDK's own base classes say a language is made (CScriptManager.h: "language-specific client implementation should
//  override GetLanguageEnumerator and GetName"; CScriptEngine.h: "may be used as is for most clients with a single
//  engine"; CScriptRunner.h: the eight methods a runner gives).
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IIntData.h"
#include "IScript.h"
#include "IScriptCoreFunctor.h"
#include "IScriptEngine.h"
#include "IScriptError.h"
#include "IScriptManager.h"
#include "IScriptRequestData.h"
#include "IMeasurementSystem.h"		// UnitNamed - whether this InDesign has the unit at all
#include "IScriptPreferences.h"		// ScriptUnits - a script's measurement unit for one call
#include "IScriptRunner.h"
#include "IScriptUtils.h"
#include "ISession.h"				// GetExecutionContextSession - where the UI half's reader is

// General includes:
#include "CScriptEngine.h"
#include "CScriptManager.h"
#include "CScriptRunner.h"
#include "CreateObject.h"
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "IDFile.h"
#include "CJKLayoutID.h"			// kQBoss, kHaBoss - UnitNamed
#include "JavaScriptID.h"		// kJavaScriptMgrBoss - ExtendScript's script manager, in whose context the DOM is asked
#include "PersistUtils.h"		// ::GetClass - whose language's a functor is
#include "PMString.h"
#include "ScriptData.h"
#include "ScriptInfo.h"			// ScriptElement - the request a run was made with
#include "ScriptingDefs.h"		// e_DoScript, p_Arguments - the request RunScriptParams makes, and its one parameter
#include "ScriptingID.h"		// kScriptExecutionCanceled
#include "Utils.h"

// Project includes:
#include "IKIDMCPUiReader.h"		// ScriptRequestBegins / Done - a request made as ExtendScript's are (AskDom)
#include "KIDMCPCommandEvents.h"	// CallJob - a kesOnCommand job's functor is called through this language's runner
#include "KIDMCPDomRequest.h"
#include "KIDMCPID.h"
#include "KIDMCPOpenWith.h"		// Ask - Windows' "Open with" chooser, for Edit Script on a .py
#include "KIDMCPPython.h"
#include "KIDMCPPythonLang.h"
#include "KIDMCPLog.h"				// AddOutput - what a script printed where nobody was reading
#include "KIDMCPPythonModule.h"		// the module "indesign", as text
#include "KIDMCPScriptingDefs.h"
#include "MeasurementSystemID.h"	// kPointsBoss ... - UnitNamed
#include "KIDMCPSay.h"				// Scope - no mark in what a script is handed (2026-12-20; both editions, as CmdWatch and DocWatch)

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cwchar>
#include <fstream>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace
{
	const wchar_t* const kFolderName = L"KohakuMCPforInDesign-python";

	// What a call of KIDMCPPythonLang::RunText / RunFile hands to the runner and takes from it. The main thread only.
	struct ToolCall
	{
		const std::string*		text = nullptr;	// the script as it was given, UTF-8: it does not go through the PMString of RunScript
		std::string				label;			// what a traceback calls it
		KIDMCPPythonLang::Ran*	ran = nullptr;
		// A script's own call (app.kesDoPython - RunForScript), not this server's: the script is a program of its own, and
		// what its last expression gave goes back as a value of the DOM's.
		bool					own = false;
		// The tool asked for names of the script's own (fresh=true): a program of its own, as a .py of the Scripts panel is.
		bool					fresh = false;
		// The tool asked for the value as text (text=true), not its repr() - KIDMCPPythonLang::RunText.
		bool					asText = false;
		// A tool's own call that reads what the script's last expression gave as a value of the DOM's (the values tool's target).
		bool					typed = false;
		ScriptData*				value = nullptr;
		bool*					hasValue = nullptr;
	};
	ToolCall* gTool = nullptr;
	int gToolRuns = 0;

	std::wstring Wide(const std::string& utf8)
	{
		if (utf8.empty())
			return std::wstring();
		const int size = ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
		if (size <= 0)
			return std::wstring();
		std::wstring wide(static_cast<size_t>(size), L'\0');
		::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &wide[0], size);
		return wide;
	}

	// Text that is no key of a string table.
	PMString Plain(const std::string& utf8)
	{
		PMString text;
		text.SetUTF8String(utf8);
		text.SetTranslatable(kFalse);
		return text;
	}

	std::string PathOf(const IDFile& file)
	{
		PMString path = FileUtils::SysFileToPMString(file);
		path.SetTranslatable(kFalse);
		return path.GetUTF8String();
	}

	bool EndsInPy(const std::string& path)
	{
		const size_t size = path.size();
		return size > 3 && path[size - 3] == '.' && (path[size - 2] == 'p' || path[size - 2] == 'P') && (path[size - 1] == 'y' || path[size - 1] == 'Y');
	}

	// The last line of a traceback that says something: "ZeroDivisionError: division by zero" - not a hint indesign.py put
	// after it ("[hint] ...", 2026-12-16).
	std::string LastLine(const std::string& text)
	{
		size_t end = text.find_last_not_of("\r\n \t");
		while (end != std::string::npos)
		{
			const size_t begin = text.find_last_of('\n', end);
			const size_t from = (begin == std::string::npos) ? 0 : begin + 1;
			if (begin != std::string::npos && text.compare(from, 7, "[hint] ") == 0)
			{
				end = text.find_last_not_of("\r\n \t", begin);
				continue;
			}
			return text.substr(from, end - from + 1);
		}
		return std::string();
	}

	// True when the bytes are UTF-8 through and through.
	bool IsUtf8(const std::string& bytes)
	{
		return bytes.empty() || ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0) > 0;
	}

	// What a .py says of itself at its head: its first comment lines (not "#!..." and not a "coding:" line), three at most.
	std::string HeadComment(const std::wstring& path)
	{
		std::ifstream in(path.c_str(), std::ios::binary);
		if (!in)
			return std::string();
		std::string head(2048, '\0');
		in.read(&head[0], static_cast<std::streamsize>(head.size()));
		head.resize(static_cast<size_t>(in.gcount()));
		if (head.compare(0, 3, "\xEF\xBB\xBF") == 0)
			head.erase(0, 3);
		std::string said;
		int lines = 0;
		size_t at = 0;
		while (at < head.size() && lines < 3)
		{
			size_t end = head.find('\n', at);
			if (end == std::string::npos)
				break;		// a line cut by the 2048 bytes is not taken
			std::string line = head.substr(at, end - at);
			at = end + 1;
			while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
				line.pop_back();
			if (line.empty() || line[0] != '#')
			{
				if (line.empty() && lines == 0)
					continue;
				break;
			}
			// (Python's own rule for a coding line: "coding" followed by : or =, in one of the first two lines.)
			if (line.compare(0, 2, "#!") == 0 || (lines == 0 && (line.find("coding:") != std::string::npos || line.find("coding=") != std::string::npos)))
				continue;
			const size_t text = line.find_first_not_of("# \t");
			if (text == std::string::npos)
				continue;
			said += (lines ? "\n" : "") + line.substr(text);
			++lines;
		}
		return IsUtf8(said) ? said : std::string();
	}


	// A script's arguments as InDesign hands them to its runner: each by name, one call of DefineGlobal for each.
	typedef std::vector<std::pair<std::string, ScriptData> > Named;

	// ExtendScript's default engine, in whose context the DOM is asked (AskDom says why) - a reference the caller lets go.
	IScriptEngine* QueryDomEngine()
	{
		Utils<IScriptUtils> utils;
		InterfacePtr<IScriptManager> extendScript(utils.Exists() ? utils->QueryScriptManager(kJavaScriptMgrBoss) : nil);
		return (extendScript != nil) ? extendScript->QueryDefaultEngine() : nil;
	}

	// One request of the scripting DOM (KIDMCPDomRequest.h). What the module "indesign" calls as _kidmcp_host._dom.
	// ASKED IN EXTENDSCRIPT'S CONTEXT - its script manager's default engine - NOT IN THIS LANGUAGE'S OWN. The DOM a client
	//  sees is that client's: measured 2026-11-14, under this language's own client the DOM has delete, export and package
	//  where ExtendScript has remove, exportFile and packageForPrint, and lacks ten members ExtendScript has (saveAsCloud,
	//  placeCloudAsset, createMissingFontObject ...) - the DOM's description declares names and members client by client.
	//  A Python script is to read and write by ExtendScript's names, so it asks as ExtendScript asks. (The preferences a
	//  script reads as app.scriptPreferences are then that engine's - the ones a script in ExtendScript sees.)
	//  The commands a request scheduled are still processed by this language's own runner, below.
	// WHAT INDESIGN ASKS OF A RUNNER WHILE ITS SCRIPT RUNS (2026-11-14), done between two requests of the DOM and at most
	//  five times a second: HandleIdleTasks ("Handle any periodic tasks requested by the system" - the idle tasks that
	//  are overdue, and the windows painted, when the script preferences let them be: a long script then shows what it
	//  has done so far, where the window stood still until its end) and CheckForUserCancel ("kTrue if user is trying to
	//  cancel script execution") - a script is then stopped as the runner's CancelScriptExecution stops it.
	//  ESCAPE IS NOT THAT (measured 2026-11-14: a person's Escape, InDesign in front, through 45 s of requests of the DOM
	//   left CheckForUserCancel at false, and so did a key sent the same way). What stops a .py is RequestStop - in the MCP
	//   edition the stop window's button and its key (KIDMCPScriptStop), and the tool cancel_script.
	//  Not inside itself: what an idle task does may ask the DOM too.
	//  A SENT MESSAGE IS TAKEN IN THERE, A POSTED ONE IS NOT (measured 2026-11-14 on a .py of the Scripts panel that asked
	//   the DOM for 20 s: the crossing's posted probe went untaken, and a tool call that needs the main thread was
	//   answered only after the script - no other tool call starts in here. The stop window's question, which is sent,
	//   is taken in there: such a .py got no window until KIDMCPScriptStop's Runaway named a Python script for it).
	unsigned long long gLastTick = 0;
	bool gTicking = false;

	// ---- a function of a script's, handed to InDesign (an event's listener) and called back by it ----------------------
	// How deep InDesign is in calling such functions back (the runner's InvokeFunction) - and in running a .py that is an
	// event's listener (a run it hands the event). The main thread only.
	int gCalling = 0;

	struct Calling
	{
		const bool on;
		explicit Calling(bool inside) : on(inside)
		{
			if (on)
				++gCalling;
		}
		~Calling()
		{
			if (on)
				--gCalling;
		}
	};

	// InDesign is ending and Python has been shut down: the functions InDesign still holds are called no more.
	bool gEnded = false;

	// What the functions InDesign called back said where nobody was reading at the time - the traceback of one that
	// raised, what one printed while no script ran (inside a script's run a function's print is that run's own) - goes to
	// the command log, as what a .py of the Scripts panel printed does (Report).
	void Hear(const std::string& head, const std::string& what)
	{
		KIDMCPLog::AddOutput(head, what);
	}


	// (2026-12-14) The number of the module "indesign"'s own caller for a Python script's app.doScript(function, ...) - no
	// function of a script's has it (the module counts them from 1). InDesign's own doScript calls it back
	// (ScriptLanguage.KES_PYTHON), and the caller calls the script's function: called for its value, as kesTrial's function
	// is, so that its failure goes back to the doScript waiting for it and InDesign takes back what the undo mode says.
	const long long kDoScriptCaller = 0;

	// The number of a function of this language's, read from the functor InDesign holds it as - false for a function of
	// another language's (its boss is another).
	bool FunctionNumber(const IScriptCoreFunctor* function, long long& number)
	{
		if (function == nil || ::GetClass(function) != kKIDMCPPythonFunctorBoss)
			return false;
		InterfacePtr<IIntData> held(function, UseDefaultIID());
		if (held == nil)
			return false;
		number = held->Get();
		return true;
	}

	bool ReadFunctor(IScriptCoreFunctor* function, long long& number)
	{
		return FunctionNumber(function, number);
	}

	// A function as InDesign holds one (a new reference, or nil): the number the module "indesign" keeps it by, and the
	// context of THIS language's engine - by the context InDesign finds the runner that calls the function back, as it
	// finds ExtendScript's for a function of ExtendScript's. (The request that hands the functor over is made in
	// ExtendScript's context, AskDom; the functor is this language's all the same - measured 2026-11-14: InDesign called
	// this language's runner, InvokeFunction, for a listener handed over that way.)
	IScriptCoreFunctor* MakeFunctor(long long number)
	{
		if (gEnded || number < kDoScriptCaller || number > 0x7fffffff)
			return nil;
		// (The language's one engine is on its manager's boss - the one ScriptActive counts a run on.)
		Utils<IScriptUtils> utils;
		InterfacePtr<IScriptManager> manager(utils.Exists() ? utils->QueryScriptManager(kKIDMCPPythonMgrBoss) : nil);
		InterfacePtr<IScriptEngine> engine(manager, UseDefaultIID());
		InterfacePtr<IScriptCoreFunctor> function(::CreateObject2<IScriptCoreFunctor>(kKIDMCPPythonFunctorBoss));
		InterfacePtr<IIntData> held(function, UseDefaultIID());
		if (engine == nil || function == nil || held == nil)
			return nil;
		held->Set(static_cast<int32>(number));
		function->SetRequestContext(engine->GetRequestContext());
		return function.forget();
	}

	void Tick(IScriptManager* manager)
	{
		const unsigned long long now = ::GetTickCount64();
		if (gTicking || now - gLastTick < 200)
			return;
		gLastTick = now;
		InterfacePtr<IScriptRunner> runner(manager, UseDefaultIID());
		if (runner == nil || !runner->IsScriptRunning())
			return;
		gTicking = true;
		const ErrorCode before = ErrorUtils::PMGetGlobalErrorCode();
		runner->HandleIdleTasks();
		const bool cancel = (runner->CheckForUserCancel() != kFalse);
		gTicking = false;
		// An error an idle task left raised is no request's of the script's: left there, the script's next request would
		// be refused for it.
		if (before == kSuccess && ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		if (cancel)
			KIDMCPPython::RequestStop();
	}

	// ---- a dialog a script asks a person with (alert, confirm, prompt), kept in sight -----------------------------------
	// RAISED WHILE INDESIGN IS NOT THE FRONT APPLICATION, such a dialog is no window of InDesign's main window's - its
	//  owner is a hidden one - and it stands behind the other applications' windows, and behind InDesign's own main
	//  window once that comes to the front (measured 2026-11-14: Windows called the alert visible, list_modal_dialogs
	//  listed it, and a person saw nothing).
	//  So the module says when it is about to ask (_kidmcp_host._asking), and a thread looks for the dialog of this
	//  process that was not there before, and watches it while it stands. Covered - by another application's window, or
	//  by InDesign's own main window - it is put above the other windows (topmost) WITHOUT being activated: it is seen
	//  where the person is looking, and their keys stay where they were typing - a dialog that took the keyboard would
	//  be answered by the next key meant for something else. Never covered - InDesign in front, as when a person runs
	//  the script themselves - nothing is done.
	//  The thread is let go (detached) and reads nothing of the plug-in's but the turn below: the dialog's end, a newer
	//  question, or the plug-in's end, ends it.
	std::atomic<unsigned long long> gAskingTurn(0);

	struct OurDialogs
	{
		DWORD process;
		std::vector<HWND> found;
	};

	BOOL CALLBACK CollectOurDialog(HWND window, LPARAM into)
	{
		OurDialogs* const ours = reinterpret_cast<OurDialogs*>(into);
		DWORD process = 0;
		::GetWindowThreadProcessId(window, &process);
		wchar_t name[16] = { 0 };
		if (process == ours->process && ::IsWindowVisible(window) && ::GetClassNameW(window, name, 16) > 0 && std::wcscmp(name, L"#32770") == 0)
			ours->found.push_back(window);
		return TRUE;
	}

	std::vector<HWND> DialogsOfThisProcess()
	{
		OurDialogs ours = { ::GetCurrentProcessId(), std::vector<HWND>() };
		::EnumWindows(CollectOurDialog, reinterpret_cast<LPARAM>(&ours));
		return ours.found;
	}

	// _kidmcp_host._asking(): the script is about to ask a person something in a dialog.
	bool Asking(const std::vector<KIDMCPWire>&, KIDMCPWire& answer)
	{
		answer = KIDMCPWire();
		const unsigned long long turn = ++gAskingTurn;
		const std::vector<HWND> before = DialogsOfThisProcess();
		const DWORD process = ::GetCurrentProcessId();
		try
		{
		std::thread([turn, before, process]()
		{
			// The dialog: the one of this process that was not there before - looked for during five seconds.
			HWND dialog = nullptr;
			const ULONGLONG until = ::GetTickCount64() + 5000;
			while (dialog == nullptr && gAskingTurn.load() == turn && ::GetTickCount64() < until)
			{
				for (HWND one : DialogsOfThisProcess())
					if (std::find(before.begin(), before.end(), one) == before.end())
					{
						dialog = one;
						break;
					}
				if (dialog == nullptr)
					::Sleep(50);
			}
			// COVERED IS ASKED OF THE PLACE, for as long as the dialog stands - not of who is in front when it comes: as
			//  the dialog comes InDesign is the front application for a moment, and a second or two later the application
			//  the person was in is in front again and covers it (measured 2026-11-14 - three dialogs of seven stood
			//  covered when "is InDesign in front?" was asked once, as the dialog came). The window Windows finds at the
			//  dialog's centre is another application's, or InDesign's main window: the dialog is put above them, once,
			//  and the watch is over. One of InDesign's own in front of it (a dialog of the dialog's, a menu) is left there.
			while (dialog != nullptr && gAskingTurn.load() == turn && ::IsWindow(dialog) && ::IsWindowVisible(dialog))
			{
				RECT box = { 0, 0, 0, 0 };
				if (::GetWindowRect(dialog, &box))
				{
					const POINT centre = { (box.left + box.right) / 2, (box.top + box.bottom) / 2 };
					const HWND at = ::GetAncestor(::WindowFromPoint(centre), GA_ROOT);
					if (at != nullptr && at != dialog)
					{
						DWORD whose = 0;
						::GetWindowThreadProcessId(at, &whose);
						wchar_t name[16] = { 0 };
						const bool mainWindow = (whose == process) && ::GetClassNameW(at, name, 16) > 0 && ::_wcsicmp(name, L"indesign") == 0;
						if (whose != process || mainWindow)
						{
							::SetWindowPos(dialog, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
							return;
						}
					}
				}
				::Sleep(200);
			}
		}).detach();
		}
		catch (...)
		{
			// (No thread to be had: the dialog stands where Windows puts it, as before.)
		}
		return true;
	}

	// _kidmcp_host._own_script(name): one of the lines of ExtendScript the module runs through app.doScript (alert, the
	// choosers, $.locale - KIDMCPDomRequest::OwnExtendScript), or nothing for a name there is none of.
	bool OwnScript(const std::vector<KIDMCPWire>& arguments, KIDMCPWire& answer)
	{
		answer = KIDMCPWire();
		const std::string text = (!arguments.empty() && arguments[0].kind == KIDMCPWire::kText)
									 ? KIDMCPDomRequest::OwnExtendScript(arguments[0].text) : std::string();
		if (!text.empty())
		{
			answer.kind = KIDMCPWire::kText;
			answer.text = text;
		}
		return true;
	}

	// ---- the value of a run's last expression, handed over as it crosses (a run app.kesDoPython made) -----------------
	// The run's _begin is handed this name among what it is given, and sets the bootstrap's _gave for the run (kNamesModule):
	// the value then comes here as the request "result" - no request of the DOM's - and is kept for the run's answer.
	const char* const kValueMark = " value";		// (no name a script can have: a space leads it)
	bool gHasResult = false;
	KIDMCPWire gResult;

	// How many KIDMCPPythonLang::CalledForValue live: the next function InvokeFunction calls is called for its value.
	int gForValue = 0;

	// Taken by the one call it is for, for the length of that call: a function the call makes InDesign call back in its
	// turn (an event's listener) is called as any other.
	struct ForValueTaken
	{
		const int was;
		ForValueTaken() : was(gForValue) { gForValue = 0; }
		~ForValueTaken() { gForValue = was; }
		ForValueTaken(const ForValueTaken&) = delete;
		ForValueTaken& operator=(const ForValueTaken&) = delete;
	};

	bool OwnCall()
	{
		return gTool != nullptr && gTool->own;
	}

	// A whole number past 32 bits goes back as a real (2026-11-15). The value is for a script of another language, and
	// ExtendScript takes no 64-bit integer: math.factorial(20) made app.kesDoPython fail with nothing but the method's
	// name, and so did 2 ** 40 inside a list. ExtendScript's numbers are doubles - nothing is lost that it could have held.
	void AsScriptsTake(ScriptData& value)
	{
		if (value.GetType() == ScriptData::s_longlongint)
		{
			int64 whole = 0;
			if (value.GetInt64(&whole) == kSuccess)
				value.SetPMReal(PMReal(static_cast<double>(whole)));
		}
		else if (value.GetType() == ScriptData::s_list)
		{
			ScriptListData list;
			if (value.GetList(list) != kSuccess)
				return;
			for (size_t i = 0; i < list.size(); ++i)
				AsScriptsTake(list[i]);
			value.SetList(list);
		}
	}

	// The run at work is to hand its last expression's value over as it crosses: a script's own call, and a tool's that reads it.
	bool WantsValue()
	{
		return gTool != nullptr && (gTool->own || gTool->typed);
	}

	// A RUN A SCRIPT ASKED FOR WITH INDESIGN'S OWN app.doScript (ScriptLanguage.KES_PYTHON, 2026-12-14): what its last
	//  expression gave goes back to that script as a value of the DOM's, as JavaScript's does (until then 6 * 7 came back
	//  as the text "42"). Told apart by where its failure goes: doScript has it go back to the script that asked - no alert
	//  (RunScriptParams::GetShowErrorAlert false); the Scripts panel and a menu's sample show one. This plug-in's own callers
	//  are tool calls (gTool), which decide for themselves; a listener's run is InDesign's, and nobody takes its value.
	bool AskedByScript(const RunScriptParams& params, bool listener)
	{
		return gTool == nullptr && !listener && !params.GetShowErrorAlert();
	}

	void WantValue(KIDMCPPython::Given& given, bool askedByScript)
	{
		gHasResult = false;
		gResult = KIDMCPWire();
		if (WantsValue() || askedByScript)
			given.emplace_back(std::string(kValueMark), KIDMCPWire());
	}

	// A REQUEST IS MADE AS EXTENDSCRIPT'S ARE (2026-11-16, a client measured on 2026-11-15: INTERACT_WITH_ALERTS set
	//  from Python left the New Page Reference dialog of app.menuActions.itemByID(78082).invoke() standing, where
	//  ExtendScript's closed it with its default button - so a script that opens files by the hundred with NEVER_INTERACT
	//  could not be written in Python). InDesign wraps each request of ExtendScript's in ActiveScriptState, which sets the
	//  alerts, the dialogs and the progress bars by the engine's interaction level and puts them back after; that is the
	//  user interface's, done by the UI half (IKIDMCPUiReader::ScriptRequestBegins) around the request and the commands it
	//  scheduled. No UI half (nil) - nothing to show, nothing done. The level is the one of the engine the request is made
	//  in: what app.scriptPreferences answers a script in Python (QueryDomEngine).
	struct RequestAsExtendScriptsAre
	{
		InterfacePtr<IKIDMCPUiReader> ui;
		void* begun;
		explicit RequestAsExtendScriptsAre(IScriptEngine* engine) : ui(GetExecutionContextSession(), UseDefaultIID()), begun(nil)
		{
			if (ui != nil && engine != nil)
				begun = ui->ScriptRequestBegins(engine->GetShowAlerts() != kFalse, engine->GetShowDialogs() != kFalse);
		}
		~RequestAsExtendScriptsAre()
		{
			if (ui != nil && begun != nil)
				ui->ScriptRequestDone(begun);
		}
		RequestAsExtendScriptsAre(const RequestAsExtendScriptsAre&) = delete;
		RequestAsExtendScriptsAre& operator=(const RequestAsExtendScriptsAre&) = delete;
	};

	bool AskDom(const std::vector<KIDMCPWire>& arguments, KIDMCPWire& answer)
	{
		if (arguments.size() == 2 && arguments[0].kind == KIDMCPWire::kText && arguments[0].text == "result")
		{
			gResult = arguments[1];
			gHasResult = true;
			answer = KIDMCPWire();
			return true;
		}
		Utils<IScriptUtils> utils;
		InterfacePtr<IScriptManager> manager(utils.Exists() ? utils->QueryScriptManager(kKIDMCPPythonMgrBoss) : nil);
		InterfacePtr<IScriptEngine> engine(QueryDomEngine());
		bool done = false;
		{
			// (The request and the commands it scheduled under the script's level; the idle tasks after them, below, not.)
			RequestAsExtendScriptsAre asExtendScripts(engine);
			bool scheduled = false;
			done = KIDMCPDomRequest::Handle(engine, arguments, answer, scheduled);
			// INSIDE A FUNCTION INDESIGN IS CALLING BACK (an event's listener) NEITHER OF THE TWO BELOW IS DONE. InDesign is
			//  in the middle of what it called the function from, and holds what the event is about: a document closed there
			//  is closed under it (an object of a document held while the document closes ends InDesign), and an idle task
			//  would run in the middle of a command. So a close a listener asked for stays scheduled until the function has
			//  returned - processed by the request the event came from, or by InDesign when it is idle next - as a close
			//  inside a listener written in ExtendScript is put off to the event's end; and nothing is painted meanwhile.
			//  The same when InDesign itself has turned idle processing off for scripts (IScriptUtils.h: "scheduled command
			//  will NOT be executed, idle task handlers will NOT be executed, and no user cancel events will be detected").
			if (gCalling > 0 || (utils.Exists() && !utils->IsIdleProcessingEnabledDuringScripts()))
				return done;
			// (After the request, when nothing of it is held - and before the commands it scheduled are processed below only
			//  when it scheduled none: a close is processed first, then the idle tasks run.)
			if (scheduled)
			{
				// A SCRIPT ENGINE'S PART, DONE HERE: what InDesign only scheduled during the request (a document's close) is
				//  processed after it - the runner's own door for that (IScriptRunner.h: "Process any commands that were
				//  scheduled during a script request"), so that what a script closed is closed when its next line runs. The
				//  request holds nothing any more (KIDMCPDomRequest.h); the managers and the engine held here are the
				//  languages', no document's.
				InterfacePtr<IScriptRunner> runner(manager, UseDefaultIID());
				if (runner != nil)
					runner->ProcessScheduledCmds();
				// A scheduled command that failed leaves its error raised: it is told as this request's, and cleared - left
				// there, the script's next request would be refused for it.
				const ErrorCode raised = ErrorUtils::PMGetGlobalErrorCode();
				if (raised != kSuccess)
				{
					PMString said = ErrorUtils::PMGetGlobalErrorString();
					said.SetTranslatable(kFalse);
					const std::string words = said.GetUTF8String();
					ErrorUtils::PMSetGlobalErrorCode(kSuccess);
					if (done)
						answer = KIDMCPWire::Error(static_cast<long long>(raised), "a command InDesign had scheduled during the request failed: " + words);
					return false;
				}
			}
		}
		Tick(manager);
		return done;
	}

	// A script runs in this language's engine from here to the scope's end, and the engine counts it - what a client that
	// is its own script manager does (IScriptEngine::IncrementActiveScriptCount; IScriptUtils::ClearScriptProviders: "Call
	// this if you are implementing your own script manager when the active script state changes" - CScriptEngine's count
	// calls it, so the script providers InDesign keeps do not answer by the state of a request before). InDesign's own
	// ActiveScriptState.h does this and also sets alerts and dialogs by the engine's interaction level; that half is the
	// UI's (CAlert, IDialogMgr), done around each request of the DOM through the UI half (AskDom's RequestAsExtendScriptsAre).
	struct ScriptActive
	{
		InterfacePtr<IScriptEngine> engine;
		explicit ScriptActive(IPMUnknown* boss) : engine(boss, UseDefaultIID())
		{
			if (engine != nil)
				engine->IncrementActiveScriptCount();
		}
		~ScriptActive()
		{
			if (engine != nil)
				engine->DecrementActiveScriptCount();
		}
	};

	// What every script has without importing: app, and each enumeration by its name - as a script in ExtendScript has
	// them - and the module indesign itself (indesign.undo_step, indesign.Error, a class by its name). Put among
	// Python's built-in names, behind them: a name Python has already keeps its meaning there, and is reached as
	// indesign.<name>.
	// (put: the names this put there, kept with the built-in names themselves - run a second time, after a door that did
	// not open, it replaces its own and still leaves Python's.)
	// And what each run has of its own, among the script's own names from its first statement (_kidmcp_host._begin,
	// KIDMCPPython.h): arguments - the list InDesign handed the run, an empty one when it handed none - as a script in
	// ExtendScript has its arguments. Put there anew for every run: a name a run before left does not stand in for it.
	// (2026-12-21) And the module told a run begins (indesign._new_run): what a run before set is not this run's intent.
	const char* const kNamesModule =
		"import builtins, indesign, _kidmcp_host\n"
		"put = getattr(builtins, '_kidmcp_put', None)\n"
		"if put is None:\n"
		"    put = builtins._kidmcp_put = set()\n"
		"taken = []\n"
		"for name, value in indesign._names().items():\n"
		"    if hasattr(builtins, name) and name not in put:\n"
		"        taken.append(name)\n"
		"    else:\n"
		"        setattr(builtins, name, value)\n"
		"        put.add(name)\n"
		"if not hasattr(builtins, 'indesign') or 'indesign' in put:\n"
		"    builtins.indesign = indesign\n"
		"    put.add('indesign')\n"
		// (A run app.kesDoPython made is handed the name ' value' - kValueMark: its last expression's value is then handed on
		//  as it crosses, the request "result". Any other run hands nothing on: a collection would be walked for nobody.)
		// (A function crosses as a number the module keeps it under for as long as Python runs - what an event's listener
		//  needs. A value that would hand a NEW function over - a last line that is main, its () forgotten - is not handed
		//  on, and nothing is kept: the caller gets Python's text for it.)
		"def _gave(result):\n"
		"    held = len(indesign._functions)\n"
		"    try:\n"
		"        wire = indesign._wire(result)\n"
		"    finally:\n"
		"        grew = len(indesign._functions) > held\n"
		"        del indesign._functions[held:]\n"
		"    if grew:\n"
		"        raise TypeError('a function is no value to hand back')\n"
		"    _kidmcp_host._dom(('s', 'result'), wire)\n"
		"def _begin(given, names):\n"
		"    names['arguments'] = []\n"
		"    indesign._new_run()\n"
		"    _kidmcp_host._gave = None\n"
		"    for name, wire in given:\n"
		"        if name == ' value':\n"
		"            _kidmcp_host._gave = _gave\n"
		"        else:\n"
		"            names[name] = indesign._value(wire)\n"
		"_kidmcp_host._begin = _begin\n";

	bool gDoorOpen = false;

	// The interpreter, started when it is not, with its door to InDesign: the request function, the module "indesign"
	// that asks through it, and the names a script has without importing. False and why - a script is then not run.
	// Called inside a run (the names are asked of the DOM). A door that did not open is tried again at the next run: what
	// kept it shut may be gone by then (an error another command left raised is cleared by the request that met it), and
	// each of the three steps replaces what an earlier try left.
	bool StartPython(std::string& why)
	{
		if (!KIDMCPPython::Started() && !KIDMCPPython::Start(KIDMCPPythonLang::Folder(), why))
			return false;
		// A function of a script's crosses to InDesign as this language's functor, and back (KIDMCPDomRequest.h).
		KIDMCPDomRequest::Functions(MakeFunctor, ReadFunctor);
		if (!gDoorOpen)
		{
			std::string detail;
			gDoorOpen = KIDMCPPython::Provide("_dom", AskDom, detail)
					 && KIDMCPPython::Provide("_asking", Asking, detail)
					 && KIDMCPPython::Provide("_own_script", OwnScript, detail)
					 && KIDMCPPython::InstallModule("indesign", KIDMCPPython::IndesignModule(), detail)
					 && KIDMCPPython::InstallModule("_kidmcp_names", kNamesModule, detail);
			if (!gDoorOpen)
				why = "Python started, and its door to InDesign did not open (the next script tries again): " + detail;
		}
		return gDoorOpen;
	}

	// The language's runner (a reference the caller lets go), or nil.
	IScriptRunner* QueryRunner()
	{
		Utils<IScriptUtils> utils;
		if (!utils.Exists())
			return nil;
		InterfacePtr<IScriptManager> manager(utils->QueryScriptManager(kKIDMCPPythonMgrBoss));
		if (manager == nil)
			return nil;
		InterfacePtr<IScriptRunner> runner(manager, UseDefaultIID());
		return runner.forget();
	}

	// The run's arguments, put where InDesign carries a script's arguments to its runner: in the run's own request, under
	// the parameter "arguments" of the "do script" that RunScriptParams makes it (the runner's AddArguments takes them
	// from there - the road a script run by any other caller has its arguments by).
	void PutArguments(const RunScriptParams& params, const ScriptData* arguments)
	{
		if (arguments == nullptr)
			return;
		InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
		if (data != nil)
			data->InsertRequestData(ScriptID(p_Arguments), *arguments);
	}
}

// ---- the language's manager ----------------------------------------------------------------------------------------------
class KIDMCPPythonManager : public CScriptManager
{
public:
	KIDMCPPythonManager(IPMUnknown* boss) : CScriptManager(boss) {}

	virtual ScriptID GetLanguageEnumerator() const { return ScriptID(en_KIDMCPPython); }

	virtual PMString GetName() const { return Plain("Python"); }

	// The DOM's names as ExtendScript spells them, so that one vocabulary serves both languages - the base class gives them
	// as the resources hold them ("tool box tools"). A property, a method, its parameter, an event: toolBoxTools. An
	// object, an enumeration, a type: ToolBoxTool. An enumeration's value: PREVIEW_TO_PAGE. (Measured 2026-11-13: with
	// this policy the application has 171 properties under this language, kmcp... among them.)
	virtual FormatNamePolicy GetFormatNamePolicy(ScriptElementType element, const RequestContext&) const
	{
		switch (element)
		{
			case kPropertyElement:
			case kMethodElement:
			case kMethodParameterElement:
			case kEventElement:
			case kStructField:
				return FormatNamePolicy(FormatNamePolicy::kAllLowerCaseExceptInterCaps, FormatNamePolicy::kRemoveSpaces, PMString(), PMString());
			case kObjectElement:
			case kEnumElement:
			case kTypeDefElement:
			case kSuiteElement:
				return FormatNamePolicy(FormatNamePolicy::kUpperCaseFirstCharOfWords, FormatNamePolicy::kRemoveSpaces, PMString(), PMString());
			case kEnumValueElement:
				return FormatNamePolicy(FormatNamePolicy::kAllUpperCase, FormatNamePolicy::kReplaceSpacesWithUnderScore, PMString(), PMString());
			default:
				return FormatNamePolicy();
		}
	}
};
CREATE_PMINTERFACE(KIDMCPPythonManager, kKIDMCPPythonManagerImpl)

// ---- its one engine --------------------------------------------------------------------------------------------------------
class KIDMCPPythonEngine : public CScriptEngine
{
public:
	KIDMCPPythonEngine(IPMUnknown* boss) : CScriptEngine(boss) {}
};
CREATE_PMINTERFACE(KIDMCPPythonEngine, kKIDMCPPythonEngineImpl)

// ---- a function of a script's, as InDesign holds one -------------------------------------------------------------------------
// On kKIDMCPPythonFunctorBoss, beside the function's number (IIntData). Two of them are the same function when their
// numbers are - the module "indesign" gives one function one number - which is how removeEventListener finds the listener
// addEventListener made, and how InDesign knows a listener that is added twice (measured 2026-11-14: the same function
// added twice is one listener, called once).
class KIDMCPPythonFunctor : public CPMUnknown<IScriptCoreFunctor>
{
public:
	KIDMCPPythonFunctor(IPMUnknown* boss) : CPMUnknown<IScriptCoreFunctor>(boss) {}

	virtual void SetRequestContext(const EngineContext& context) { fContext = context; }
	virtual const EngineContext& GetRequestContext() const { return fContext; }

	virtual bool16 IsEqual(const IScriptCoreFunctor* other) const
	{
		long long mine = 0, theirs = 0;
		return (FunctionNumber(this, mine) && FunctionNumber(other, theirs) && mine == theirs) ? kTrue : kFalse;
	}

private:
	EngineContext fContext;
};
CREATE_PMINTERFACE(KIDMCPPythonFunctor, kKIDMCPPythonFunctorImpl)

// ---- its runner ------------------------------------------------------------------------------------------------------------
class KIDMCPPythonRunner : public CScriptRunner
{
public:
	KIDMCPPythonRunner(IPMUnknown* boss) : CScriptRunner(boss) {}

	// Asked of every file of the Scripts panel, and by IScriptUtils::QueryScriptRunner: the files that are this language's.
	virtual bool16 CanHandleFile(const IDFile& idFile) const
	{
		return EndsInPy(PathOf(idFile)) ? kTrue : kFalse;
	}

	// THE ORDER IS INDESIGN'S OWN RUNNERS': the script is marked running (ScriptRunning: the signals, the DOM's version,
	//  the undo mode the caller asked for), its arguments are taken from the run's request (AddArguments), it runs, and
	//  what it gave goes back in the request - its value as the request's return data, its failure in the request's
	//  IScriptError (Report).
	virtual ErrorCode RunFile(const IDFile& idFile, const RunScriptParams& params)
	{
		ScriptRunning running(this, params, idFile);
		ScriptActive active(this);
		// A step of undo the script opens itself (indesign.undo_step): none inside a run that is one step already, and
		// one left open is taken back when the run ends - before the run's own mark does.
		const KIDMCPDomRequest::Run run(params.GetUndoMode() != RunScriptParams::kUndoScriptRequest);
		KIDMCPPythonLang::Ran ran;
		KIDMCPPython::Given given;
		ErrorCode refused = kSuccess;
		ran.missing = !StartPython(ran.why);
		// A .py MAY BE AN EVENT'S LISTENER (the DOM takes a file where it takes a function): InDesign then runs it in
		//  the middle of the event, and hands it the event. An object handed to a run is held for the run, and such a run
		//  is one InDesign calls back - what InvokeFunction keeps to holds here (AskDom).
		KIDMCPDomRequest::Held held;
		bool listener = false;
		if (!ran.missing && this->Hand(params, given, ran, refused, held))
		{
			listener = HandedEvent(given);
			// (A run app.kesDoPython made is, as a listener's, in the middle of what InDesign is doing - the caller's request.)
			const Calling calling(listener || OwnCall());
			const KIDMCPSay::Scope outside(KIDMCPSay::kOutside, 0);		// what the script is handed carries no mark (as RunOnce)
			WantValue(given, AskedByScript(params, listener));
			// (Python runs one script at a time: a .py listener whose event happens inside a Python script's run is not
			//  run - a function is called there, KIDMCPPython::Call - and that is said.)
			if (listener && KIDMCPPython::Running())
				ran.why = "the .py was not run: its event happened inside a Python script's run, and Python runs one script at a time - a function given as the listener (addEventListener(event, function)) is called there too";
			else
				ran.ran = KIDMCPPython::RunFile(Wide(PathOf(idFile)), gTool == nullptr || gTool->own || gTool->fresh, ran.out, ran.why, &given,
												gTool != nullptr && gTool->asText);
		}
		return Report(ran, params, idFile, refused, listener);
	}

	virtual ErrorCode RunScript(const PMString& scriptText, const RunScriptParams& params)
	{
		ScriptRunning running(this, params, scriptText);
		ScriptActive active(this);
		const KIDMCPDomRequest::Run run(params.GetUndoMode() != RunScriptParams::kUndoScriptRequest);		// (as RunFile)
		KIDMCPPythonLang::Ran ran;
		KIDMCPPython::Given given;
		ErrorCode refused = kSuccess;
		ran.missing = !StartPython(ran.why);
		KIDMCPDomRequest::Held held;		// (as RunFile)
		bool listener = false;
		if (!ran.missing && this->Hand(params, given, ran, refused, held))
		{
			listener = HandedEvent(given);
			// (A run app.kesDoPython made is, as a listener's, in the middle of what InDesign is doing - the caller's request.)
			const Calling calling(listener || OwnCall());
			const KIDMCPSay::Scope outside(KIDMCPSay::kOutside, 0);		// what the script is handed carries no mark (as RunOnce)
			WantValue(given, AskedByScript(params, listener));
			if (gTool != nullptr && gTool->text != nullptr)
				ran.ran = KIDMCPPython::RunText(*gTool->text, gTool->label, gTool->fresh, ran.out, ran.why, &given, gTool->asText);
			else
			{
				// A TEXT RUN BY ANOTHER CALLER THAN run_python (the menu's Python samples - KIDMCPUISamples.cpp - or any
				//  caller in C++) IS A PROGRAM OF ITS OWN, as a file of the Scripts panel is: its names are gone at its
				//  end, and it meets none of what run_python's scripts left (2026-11-14 - until then it ran among them).
				PMString text(scriptText);
				text.SetTranslatable(kFalse);
				ran.ran = KIDMCPPython::RunText(text.GetUTF8String(), "<script>", true, ran.out, ran.why, &given);
			}
		}
		return Report(ran, params, IDFile(), refused, listener);
	}

	// INDESIGN CALLS A FUNCTION A SCRIPT HANDED IT - an event's listener, when the event happens. The order is the one
	//  of a run (RunFile): marked running with the functor, counted on the engine, and then the function is called with
	//  what the call's request holds - every value of it, in its order, as the function's arguments (a listener is handed
	//  the event). What it returns goes back in that request.
	//  It may come at any time: when no script runs (a person saved a document), in the middle of a request a Python
	//  script made (the script saved it), in the middle of a script of another language's. Inside a Python script's run
	//  the call is a call of that run (KIDMCPPython::Call).
	// WHAT IT IS HANDED IS HELD FOR THE CALL (KIDMCPDomRequest::Held): an event is alive while it is dispatched and is
	//  not found again by a reference.
	// A FUNCTION THAT RAISES does not raise in whatever InDesign was doing: its failure is kept for the next answer of a
	//  tool that runs scripts (Heard), and goes back to InDesign as CameBack says - to InDesign's own alert when a person
	//  made the event happen, to no alert while a call of this server's is at work.
	virtual ErrorCode InvokeFunction(const IScriptCoreFunctor* function, const RunScriptParams& params)
	{
		// A kesOnCommand JOB (2026-11-16): its listener's function is a functor of this plug-in's carrying this language's
		//  context, so InDesign calls this runner for it - the command events decide whether the person's function (of any
		//  language) is called, and call it through its own runner.
		if (function != nil && ::GetClass(function) == kKIDMCPCommandJobBoss)
			return KIDMCPCommandEvents::CallJob(function, params);
		// (2026-11-22, D11) Called for its value - kesTrial's call (KIDMCPPythonLang::CalledForValue): this call alone.
		bool forValue = gForValue > 0;
		const ForValueTaken taken;
		long long number = 0;
		if (!FunctionNumber(function, number))
			return kFailure;		// a function of another language's is not this runner's to call
		if (number == kDoScriptCaller)
			forValue = true;		// a Python script's app.doScript(function, ...), through InDesign's own doScript
		if (gEnded)
			return kSuccess;		// InDesign is ending (an event of its quitting): not called, no alert, nothing kept
		// A function that makes its own event happen again is called from inside itself, each call deeper in InDesign's own
		// commands, without end: past this depth it is not called, and that is said. (InDesign stops some of these itself -
		// measured 2026-11-14: a save inside a listener of "after save" is refused, "the database has a transaction in
		// progress", error 90940 - and that refusal is the listener's failure.)
		const int kDeepest = 16;
		if (gCalling >= kDeepest)
		{
			const std::string deep = "it was being called back " + std::to_string(kDeepest) + " deep - a function that makes its own event happen again calls itself without end";
			// Called for its value (kesTrial), the caller is waiting for it: the refusal goes back in the request, as every
			// other failure of such a call does (2026-11-22, the re-check: CameBack keeps it for a later answer instead).
			if (forValue)
			{
				InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
				InterfacePtr<IScriptError> error(data, UseDefaultIID());
				if (error != nil)
					error->SetErrorCode(kFailure, Plain("The Python function was not called: " + deep));
				return kFailure;
			}
			Hear("[a Python function InDesign called was NOT called again]", deep);
			return this->CameBack(params, kFailure, "The Python function was not called again: " + deep);
		}
		ScriptRunning running(this, params, function);
		ScriptActive active(this);
		const KIDMCPDomRequest::Run run(params.GetUndoMode() != RunScriptParams::kUndoScriptRequest);
		const Calling calling(true);
		const bool inside = KIDMCPPython::Running();		// inside a Python script's run

		KIDMCPPython::Outcome out;
		std::string why;
		bool called = false;
		// The value a call for its value hands back comes as the request "result" (AskDom) - what a run's own last value comes
		// as: whatever a run around this call had there is put back after it.
		const bool hadResult = gHasResult;
		const KIDMCPWire hadWire = gResult;
		gHasResult = false;
		gResult = KIDMCPWire();
		bool gotResult = false;
		KIDMCPWire gotWire;
		{
			KIDMCPDomRequest::Held held;
			std::vector<KIDMCPWire> values(1);
			values[0].kind = KIDMCPWire::kInt;
			values[0].i = number;
			bool handed = KIDMCPPython::Started() && gDoorOpen;
			if (!handed)
				why = "Python is not running any more";
			InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
			if (handed && data != nil)
			{
				InterfacePtr<IScriptEngine> engine(QueryDomEngine());
				const ScriptRecordData given = data->GetRequestData();
				for (size_t at = 0; handed && at < given.size(); ++at)
				{
					KIDMCPWire wire;
					std::string detail;
					handed = held.Value(engine, given[at].Value(), wire, detail);
					if (handed)
						values.push_back(wire);
					else
						why = "what InDesign hands the function cannot be handed to Python: " + detail;
				}
			}
			if (handed)
				called = KIDMCPPython::Call("indesign", forValue ? "_invoke_for_value" : "_invoke", values, out, why);
			gotResult = gHasResult;
			gotWire = gResult;
		}
		gHasResult = hadResult;
		gResult = hadWire;

		InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
		if (called && out.error.empty())
		{
			if (!inside && !out.printed.empty())
				Hear("[a Python function InDesign called printed]", out.printed);
			InterfacePtr<IScript> target(params.QueryTarget());
			if (forValue)
			{
				// Its value as a value of the DOM's (None: none). One the DOM has no kind for fails the call, as it fails a
				// value app.kesDoPython hands back.
				if (gotResult && data != nil && target != nil)
				{
					ScriptData value;
					std::string unsaid;
					InterfacePtr<IScriptEngine> engine(QueryDomEngine());
					if (!KIDMCPDomRequest::Data(engine, gotWire, value, unsaid, true))
					{
						InterfacePtr<IScriptError> error(data, UseDefaultIID());
						if (error != nil)
							error->SetErrorCode(kFailure, Plain("the Python function's value cannot be handed back: " + unsaid));
						return kFailure;
					}
					AsScriptsTake(value);
					const ScriptInfo::ScriptElement* const request = data->GetRequestInfo();
					data->AppendReturnData(target, (request != nil) ? request->GetScriptID() : ScriptID(e_DoScript), value);
				}
				return kSuccess;
			}
			if (out.hasValue && data != nil && target != nil)
			{
				const ScriptInfo::ScriptElement* const request = data->GetRequestInfo();
				data->AppendReturnData(target, (request != nil) ? request->GetScriptID() : ScriptID(e_DoScript), ScriptData(Plain(out.value)));
			}
			return kSuccess;
		}
		std::string said = called ? LastLine(out.error) : why;
		if (said.empty())
			said = "The Python function failed.";
		const ErrorCode code = out.stopped ? static_cast<ErrorCode>(kScriptExecutionCanceled) : kFailure;
		// Called for its value, the failure goes back to the caller waiting for it - in the request, nothing kept for later.
		if (forValue)
		{
			InterfacePtr<IScriptError> error(data, UseDefaultIID());
			if (error != nil)
				error->SetErrorCode(code, Plain(said));
			return code;
		}
		Hear(out.stopped ? "[a Python function InDesign called was stopped]" : "[a Python function InDesign called failed]",
			 (called ? out.error : why) + ((!inside && !out.printed.empty()) ? "\n[what it printed before that]\n" + out.printed : std::string()));
		return this->CameBack(params, code, said);
	}

	virtual PMString GetScriptDescription(const IDFile& idFile) const
	{
		return Plain(HeadComment(Wide(PathOf(idFile))));
	}

	// The icon a .py has in the Scripts panel: this plug-in's own (KIDMCP.fr) - the letters "Py", in the grey of the
	// panel's other icons (not the Python logo). Asked for every row at every drawing.
	virtual PMRsrcID GetFileIcon(const IDFile&) const
	{
		return PMRsrcID(kKIDMCPPythonFileIconRsrcID, kKIDMCPPluginID);
	}

	// Edit Script, on the Scripts panel's menus. The base class leaves the editing to Windows, and Windows has a program to
	// edit a .py with only where one registered itself for that: on a PC with none the item did nothing at all for a .py
	// (seen 2026-11-15). So where the base is refused, Windows is asked which program to open the file with - its own "Open
	// with" chooser (KIDMCPOpenWith.h). NEVER BY "OPENING" THE FILE: the program a .py is opened with may be Python
	//  itself, and the script would be run - outside InDesign.
	virtual ErrorCode EditFile(const IDFile& idFile) const
	{
		if (CScriptRunner::EditFile(idFile) == kSuccess)
			return kSuccess;
		unsigned long refused = 0;
		return KIDMCPOpenWith::Ask(Wide(PathOf(idFile)), refused) ? kSuccess : kFailure;
	}

	virtual ErrorCode CancelScriptExecution() const
	{
		KIDMCPPython::RequestStop();
		return kSuccess;
	}

	// A script's arguments, one by one: CScriptRunner::AddArguments calls this for each parameter of the run's request
	// that holds a value, by the parameter's name. (The request RunScriptParams makes is "do script", whose one parameter
	// is "arguments" - p_Arguments: a list a caller put there arrives here by the name arguments.) scriptContext is what
	// Hand gave AddArguments: where they are kept for the run.
	virtual ErrorCode DefineGlobal(void* scriptContext, const PMString& name, const ScriptData& value)
	{
		if (scriptContext == nullptr)
			return kFailure;
		PMString plain(name);
		plain.SetTranslatable(kFalse);
		static_cast<Named*>(scriptContext)->emplace_back(plain.GetUTF8String(), value);
		return kSuccess;
	}

private:
	// What a listener that did not go well - a function InDesign called back, a .py it ran with the event - comes back as.
	// INDESIGN RAISES AN ALERT OF ITS OWN for a listener that comes back as a failure: "the attached script raised this
	//  error: <the words in the request's IScriptError>. Disable this event handler?" (measured 2026-11-14 on InDesign
	//  21.0.2, with a function that raised) - so this runner raises none itself: the failure goes back in the request, and
	//  InDesign asks its question.
	ErrorCode CameBack(const RunScriptParams& params, ErrorCode code, const std::string& said) const
	{
		InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
		InterfacePtr<IScriptError> error(data, UseDefaultIID());
		if (error != nil)
			error->SetErrorCode(code, Plain(said));
		return code;
	}

	// True when InDesign runs the script as an event's listener: such a run is handed the event, an object, under the
	// name evt and no arguments (measured 2026-11-14: a .py given to addEventListener('afterSave', file) was run with
	// evt, a DocumentEvent). A caller in C++ that hands its script objects among the arguments is no listener.
	static bool HandedEvent(const KIDMCPPython::Given& given)
	{
		for (const std::pair<std::string, KIDMCPWire>& one : given)
			if (one.first == "evt" && one.second.kind == KIDMCPWire::kObject)
				return true;
		return false;
	}

	// What InDesign hands this run by name - the script's arguments - made ready for Python: a value as the DOM would
	// answer it, an object as its reference - held, for the run, by held. False: the script is not to run - ran says
	// why, refused is InDesign's code.
	bool Hand(const RunScriptParams& params, KIDMCPPython::Given& given, KIDMCPPythonLang::Ran& ran, ErrorCode& refused, KIDMCPDomRequest::Held& held)
	{
		InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
		if (data == nil)
			return true;
		Named named;
		const ErrorCode added = this->AddArguments(&named, data);
		if (added != kSuccess)
		{
			// AddArguments has written its refusal to the request's IScriptError (an argument of a kind the request's
			// parameter does not take).
			InterfacePtr<IScriptError> error(data, UseDefaultIID());
			PMString said = (error != nil) ? error->GetErrorString() : PMString();
			if (said.IsEmpty())
				said = ErrorUtils::PMGetErrorString(added);
			said.SetTranslatable(kFalse);
			ran.why = "InDesign refused the script's arguments (error " + std::to_string(static_cast<long long>(added)) + "): " + said.GetUTF8String();
			refused = added;
			return false;
		}
		if (named.empty())
			return true;
		InterfacePtr<IScriptEngine> engine(QueryDomEngine());
		for (const std::pair<std::string, ScriptData>& one : named)
		{
			KIDMCPWire wire;
			std::string why;
			if (!held.Value(engine, one.second, wire, why))
			{
				ran.why = "the script's " + one.first + " cannot be handed to Python: " + why;
				refused = kFailure;
				return false;
			}
			given.emplace_back(one.first, wire);
		}
		return true;
	}

	// What the run gave goes to whoever asked: to the tool's call as it is; to a person as InDesign's script error alert
	// (the error's last line, the script's own line and its text); and to a caller in C++ in the run's own request, as
	// InDesign's runners give theirs - the value as the request's return data, a failure in the request's IScriptError.
	// listener: InDesign ran the script as an event's listener (HandedEvent).
	ErrorCode Report(const KIDMCPPythonLang::Ran& ran, const RunScriptParams& params, const IDFile& file, ErrorCode refused, bool listener) const
	{
		if (!listener && gTool != nullptr && gTool->ran != nullptr)
			*gTool->ran = ran;		// (a listener run inside the tool's script is not the tool's run)
		// WHAT THE SCRIPT PRINTED GOES TO THE COMMAND LOG WHERE NOBODY READS IT OTHERWISE (2026-11-15): a .py of the Scripts
		//  panel or of a menu, and a script another language ran (app.kesDoPython) - until now thrown away. A tool's own
		//  script has its print in the tool's answer. With the run's own line: which script, and how it ended.
		if (!listener && (gTool == nullptr || gTool->own))
		{
			std::string name = PathOf(file);
			const size_t slash = name.find_last_of("\\/");
			if (slash != std::string::npos)
				name.erase(0, slash + 1);
			std::string head = "Python  " + (name.empty() ? std::string("(a script given as text)") : name);
			// (what the runner says of the run - the script's own modules read again - leads what the script printed)
			std::string text = ran.out.note + ran.out.printed;
			if (!ran.ran)
			{
				head += "  - not run";
				text += ran.why;
			}
			else if (!ran.out.error.empty())
			{
				head += ran.out.stopped ? "  - stopped" : "  - failed";
				if (!text.empty() && text.back() != '\n')
					text += "\n";
				text += ran.out.error;
			}
			KIDMCPLog::AddOutput(head, text);
		}
		InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
		if (ran.ran && ran.out.error.empty())
		{
			// Returned under the id of the request the run was made with (RunScriptParams makes it "do script"): as a value of
			// the DOM's when the run handed its value over as it crosses (a run app.kesDoPython made, or app.doScript in
			// KES_PYTHON - a number, a list, an object), as the text Python shows for it otherwise - and when it is a value the
			// DOM has no kind for.
			ScriptData value;
			bool has = false;
			if (!listener && (WantsValue() || AskedByScript(params, listener)) && gHasResult)
			{
				std::string unsaid;
				InterfacePtr<IScriptEngine> engine(QueryDomEngine());
				has = KIDMCPDomRequest::Data(engine, gResult, value, unsaid);
				if (!has)
					value = ScriptData();
				else
					AsScriptsTake(value);
			}
			gHasResult = false;
			gResult = KIDMCPWire();
			if (!has && ran.out.hasValue)
			{
				value = ScriptData(Plain(ran.out.value));
				has = true;
			}
			if (!listener && WantsValue() && gTool->value != nullptr && gTool->hasValue != nullptr)
			{
				*gTool->value = value;
				*gTool->hasValue = has;
			}
			InterfacePtr<IScript> target(params.QueryTarget());
			if (has && data != nil && target != nil)
			{
				const ScriptInfo::ScriptElement* const request = data->GetRequestInfo();
				data->AppendReturnData(target, (request != nil) ? request->GetScriptID() : ScriptID(e_DoScript), value);
			}
			return kSuccess;
		}
		std::string said = ran.ran ? LastLine(ran.out.error) : ran.why;
		if (said.empty())
			said = "The Python script failed.";
		const ErrorCode code = (refused != kSuccess) ? refused : ran.out.stopped ? static_cast<ErrorCode>(kScriptExecutionCanceled) : kFailure;
		// A .py that is an event's listener comes back as a function InDesign called back does (CameBack): its failure
		// kept for the next answer, no alert of this runner's.
		if (listener)
		{
			Hear(ran.out.stopped ? "[a Python script InDesign ran - an event's listener - was stopped]" : "[a Python script InDesign ran - an event's listener - failed]",
				 ran.ran ? ran.out.error : ran.why);
			return this->CameBack(params, code, said);
		}
		// A SCRIPT RUNNER'S PART: the failure's number and words go back in the request's IScriptError (IScriptError.h:
		//  "Used to pass error info related to a scripting request from the script request handler back to the client").
		//  Without it whoever ran the script through IScriptRunner learns that it failed and nothing of why.
		//  (Arguments InDesign refused are there already, in InDesign's own words - AddArguments wrote them: left as they are.)
		InterfacePtr<IScriptError> error(data, UseDefaultIID());
		if (error != nil && !(refused != kSuccess && error->GetErrorCode() == refused))
			error->SetErrorCode(code, Plain(said));
		if (params.GetShowErrorAlert() && !ran.out.stopped)
			this->DisplayErrorMessage(code, Plain(said), ran.out.errorLine, Plain(ran.out.errorSource), PMString(), file);
		return code;
	}
};
CREATE_PMINTERFACE(KIDMCPPythonRunner, kKIDMCPPythonRunnerImpl)

// ---- for the rest of the plug-in ---------------------------------------------------------------------------------------------
std::wstring KIDMCPPythonLang::Folder()
{
	HMODULE self = nullptr;
	if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							  reinterpret_cast<LPCWSTR>(&KIDMCPPythonLang::Folder), &self) || self == nullptr)
		return std::wstring();
	std::vector<wchar_t> path(32768);
	const DWORD length = ::GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size()));
	if (length == 0 || length >= path.size())
		return std::wstring();
	std::wstring folder(path.data(), length);
	const size_t slash = folder.find_last_of(L'\\');
	if (slash == std::wstring::npos)
		return std::wstring();
	return folder.substr(0, slash + 1) + kFolderName;
}

namespace
{
	// The whole script as one step of undo of that name: RunScriptParams' entire-script mode, which ScriptRunning makes
	// the step of (measured 2026-11-14: one undo took back a frame made, filled and labelled by three requests).
	void OneStep(RunScriptParams& params, const std::string& step)
	{
		if (step.empty())
			return;
		params.SetUndoMode(RunScriptParams::kUndoEntireScript);
		params.SetUndoName(Plain(step));
	}
}

KIDMCPPythonLang::Ran KIDMCPPythonLang::RunText(const std::string& utf8, const ScriptData* arguments, const std::string& step, bool fresh,
											   bool asText, const std::string& label)
{
	Ran ran;
	InterfacePtr<IScriptRunner> runner(QueryRunner());
	if (runner == nil)
	{
		ran.why = "Python is not among InDesign's scripting languages (its script manager was not found)";
		return ran;
	}
	ToolCall call;
	call.text = &utf8;
	call.label = "<" + label + " " + std::to_string(++gToolRuns) + ">";
	call.ran = &ran;
	call.fresh = fresh;
	call.asText = asText;
	ToolCall* const outer = gTool;
	gTool = &call;
	RunScriptParams params(runner);
	params.SetShowErrorAlert(kFalse);
	OneStep(params, step);
	PutArguments(params, arguments);
	const size_t stepsBack = KIDMCPDomRequest::StepsTakenBack();
	runner->RunScript(Plain("run_python"), params);
	gTool = outer;
	ran.stepsBack = KIDMCPDomRequest::StepsTakenBack() - stepsBack;
	return ran;
}

KIDMCPPythonLang::Ran KIDMCPPythonLang::RunFile(const std::string& utf8Path, const ScriptData* arguments, const std::string& step, bool fresh,
											   bool asText)
{
	Ran ran;
	InterfacePtr<IScriptRunner> runner(QueryRunner());
	if (runner == nil)
	{
		ran.why = "Python is not among InDesign's scripting languages (its script manager was not found)";
		return ran;
	}
	IDFile file;
	FileUtils::PMStringToIDFile(Plain(utf8Path), file);
	ToolCall call;
	call.ran = &ran;
	call.fresh = fresh;
	call.asText = asText;
	ToolCall* const outer = gTool;
	gTool = &call;
	RunScriptParams params(runner);
	params.SetShowErrorAlert(kFalse);
	OneStep(params, step);
	PutArguments(params, arguments);
	const size_t stepsBack = KIDMCPDomRequest::StepsTakenBack();
	runner->RunFile(file, params);
	gTool = outer;
	ran.stepsBack = KIDMCPDomRequest::StepsTakenBack() - stepsBack;
	return ran;
}

bool KIDMCPPythonLang::Objects(const std::string& expression, ScriptList& out, std::string& why)
{
	out.clear();
	InterfacePtr<IScriptRunner> runner(QueryRunner());
	if (runner == nil)
	{
		why = "Python is not among InDesign's scripting languages (its script manager was not found)";
		return false;
	}
	// A bare number is an id, as it is for the ExtendScript target: the front document's page item of that id, else its story.
	std::string text = expression;
	if (!text.empty() && text.find_first_not_of("0123456789") == std::string::npos)
		text = "(lambda d, n: (d.pageItems.itemByID(n) if d.pageItems.itemByID(n).isValid else (d.stories.itemByID(n) if d.stories.itemByID(n).isValid else None)))(app.activeDocument, " + text + ")";
	Ran ran;
	ScriptData value;
	bool has = false;
	ToolCall call;
	call.text = &text;
	call.label = "<values target>";
	call.ran = &ran;
	call.typed = true;
	call.value = &value;
	call.hasValue = &has;
	ToolCall* const outer = gTool;
	gTool = &call;
	{
		RunScriptParams params(runner);
		params.SetShowErrorAlert(kFalse);
		runner->RunScript(Plain("values"), params);
	}
	gTool = outer;
	if (!ran.ran)
	{
		why = "the target did not evaluate: " + (ran.why.empty() ? std::string("Python did not run it") : ran.why);
		return false;
	}
	if (!ran.out.error.empty())
	{
		why = "the target did not evaluate: " + LastLine(ran.out.error);
		return false;
	}
	if (has && value.GetType() == ScriptData::s_object)
	{
		InterfacePtr<IScript> one(value.QueryObject());
		if (one != nil)
			out.push_back(one);
	}
	else if (has && value.GetType() == ScriptData::s_objectlist)
		value.GetObjectList(out);
	else if (has && value.GetType() == ScriptData::s_list)
	{
		ScriptListData list;
		value.GetList(list);
		for (size_t i = 0; i < list.size(); ++i)
			if (list[i].GetType() == ScriptData::s_object)
			{
				InterfacePtr<IScript> one(list[i].QueryObject());
				if (one != nil)
					out.push_back(one);
			}
	}
	if (out.empty())
	{
		why = "the target gives no object of InDesign's" + (ran.out.hasValue ? ": " + ran.out.value.substr(0, 120) : std::string(" (it gives nothing)"));
		return false;
	}
	return true;
}

int KIDMCPPythonLang::RunForScript(IScriptRequestData* request, const ScriptData& script, const ScriptData* arguments, unsigned long undoMode,
								   const std::string& undoName, ScriptData& value, bool& hasValue, std::string& why)
{
	hasValue = false;
	InterfacePtr<IScriptRunner> runner(QueryRunner());
	if (runner == nil)
	{
		why = "Python is not among InDesign's scripting languages (its script manager was not found)";
		return kFailure;
	}
	// The script: its file, or its text.
	IDFile file;
	PMString text;
	const bool isFile = script.GetType() == ScriptData::s_file;
	if (isFile)
	{
		if (request == nil || script.GetFile(&file, request->GetRequestContext(), kFalse) != kSuccess || !EndsInPy(PathOf(file)))
		{
			why = "the script's file is a Python script's: a File whose name ends in .py";
			return kFailure;
		}
	}
	else if (script.GetType() != ScriptData::s_string || script.GetPMString(text) != kSuccess)
	{
		why = "give the Python script: its text (a string), or its file (a File whose name ends in .py)";
		return kFailure;
	}
	RunScriptParams::UndoMode mode = RunScriptParams::kUndoScriptRequest;
	if (undoMode == static_cast<unsigned long>(RunScriptParams::kUndoEntireScript))
		mode = RunScriptParams::kUndoEntireScript;
	else if (undoMode == static_cast<unsigned long>(RunScriptParams::kFastUndoEntireScript))
		mode = RunScriptParams::kFastUndoEntireScript;
	else if (undoMode == static_cast<unsigned long>(RunScriptParams::kAutoUndoScript))
		mode = RunScriptParams::kAutoUndoScript;
	else if (undoMode != static_cast<unsigned long>(RunScriptParams::kUndoScriptRequest))
	{
		why = "the undo mode is one of UndoModes: SCRIPT_REQUEST, ENTIRE_SCRIPT, FAST_ENTIRE_SCRIPT or AUTO_UNDO";
		return kFailure;
	}
	// Python runs one script at a time.
	if (KIDMCPPython::Running())
	{
		why = "a Python script is running already, and Python here runs one script at a time: app.kesDoPython cannot be called while one runs - by the Python script itself, or by a script it runs (Python -> app.doScript -> app.kesDoPython)";
		return kFailure;
	}
	Ran ran;
	ToolCall call;
	call.ran = &ran;
	call.own = true;
	call.value = &value;
	call.hasValue = &hasValue;
	ToolCall* const outer = gTool;
	gTool = &call;
	ErrorCode result = kFailure;
	{
		RunScriptParams params(runner);
		params.SetShowErrorAlert(kFalse);
		params.SetUndoMode(mode);
		if (!undoName.empty())
			params.SetUndoName(Plain(undoName));
		// What the script is handed: a list as it is, one value as a list of one.
		ScriptData list;
		if (arguments != nullptr && !arguments->IsEmpty())
		{
			if (arguments->GetType() == ScriptData::s_list)
				list = *arguments;
			else
			{
				ScriptListData one;
				one.push_back(*arguments);
				list.SetList(one);
			}
			PutArguments(params, &list);
		}
		result = isFile ? runner->RunFile(file, params) : runner->RunScript(text, params);
	}
	gTool = outer;
	if (result == kSuccess)
		return kSuccess;
	hasValue = false;
	value = ScriptData();
	if (!ran.ran)
		why = ran.why.empty() ? std::string("Python did not run the script") : ran.why;
	else if (ran.out.stopped)
		why = "the Python script was stopped";
	else
	{
		why = LastLine(ran.out.error);
		if (why.empty())
			why = "the Python script failed";
		if (ran.out.errorLine > 0)
			why += " (line " + std::to_string(ran.out.errorLine) + " of the Python script)";
	}
	return result;
}

bool KIDMCPPythonLang::UnitNamed(const std::string& name, ClassID& unit, std::string& why)
{
	// The units of MeasurementUnits a person writes a page in: Q and H (a quarter of a millimetre each) are Japanese
	//  typesetting's, and InDesign takes them as it takes millimetres.
	static const struct { const char* fName; ClassID fUnit; } kUnits[] = {
		{ "pt", kPointsBoss }, { "mm", kMillimetersBoss }, { "cm", kCentimetersBoss }, { "in", kInchesBoss },
		{ "pica", kPicasBoss }, { "q", kQBoss }, { "h", kHaBoss }, { "px", kPixelsBoss } };
	for (size_t i = 0; i < sizeof(kUnits) / sizeof(kUnits[0]); ++i)
		if (name == kUnits[i].fName)
		{
			// A unit the measurement system does not hold is taken by the scripting as points, without a word.
			InterfacePtr<IMeasurementSystem> system(GetExecutionContextSession(), UseDefaultIID());
			if (system == nil || system->Location(kUnits[i].fUnit) < 0)
			{
				why = std::string("this InDesign has no ") + name + " unit (an InDesign with Japanese features has Q and H) - "
					  "a script given it would read and write points; give mm, or the numbers in points";
				return false;
			}
			unit = kUnits[i].fUnit;
			return true;
		}
	why = "units is pt, mm, cm, in, pica, q, h, px or as_is (the unit the script finds set)";
	return false;
}

KIDMCPPythonLang::ScriptUnits::ScriptUnits(const ClassID& unit) : fBefore(kInvalidClass), fSet(false)
{
	if (unit == kInvalidClass)
		return;
	InterfacePtr<IScriptEngine> engine(QueryDomEngine());
	InterfacePtr<IScriptPreferences> preferences(engine, UseDefaultIID());
	if (preferences == nil)
		return;
	fBefore = preferences->GetUnitOfMeasure();		// kInvalidClass when no script set one: the rulers' units, put back as such
	preferences->SetUnitOfMeasure(unit);
	fSet = true;
}

KIDMCPPythonLang::ScriptUnits::~ScriptUnits()
{
	if (!fSet)
		return;
	InterfacePtr<IScriptEngine> engine(QueryDomEngine());
	InterfacePtr<IScriptPreferences> preferences(engine, UseDefaultIID());
	if (preferences != nil)
		preferences->SetUnitOfMeasure(fBefore);
}

namespace
{
	/** A script unit as a person names it. */
	std::string UnitText(const ClassID& unit)
	{
		if (unit == kInvalidClass)
			return "none set (each document's own ruler units)";
		static const struct { const char* fName; ClassID fUnit; } kNames[] = {
			{ "points", kPointsBoss }, { "millimeters", kMillimetersBoss }, { "centimeters", kCentimetersBoss }, { "inches", kInchesBoss },
			{ "picas", kPicasBoss }, { "Q", kQBoss }, { "H", kHaBoss }, { "pixels", kPixelsBoss } };
		for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i)
			if (unit == kNames[i].fUnit)
				return kNames[i].fName;
		return "another unit (ciceros, agates, inches decimal ...)";
	}
}

KIDMCPPythonLang::ScriptUnitsWatch::ScriptUnitsWatch() : fBefore(kInvalidClass), fRead(false)
{
	InterfacePtr<IScriptEngine> engine(QueryDomEngine());
	InterfacePtr<IScriptPreferences> preferences(engine, UseDefaultIID());
	if (preferences == nil)
		return;
	fBefore = preferences->GetUnitOfMeasure();
	fRead = true;
}

std::string KIDMCPPythonLang::ScriptUnitsWatch::Note(bool kept)
{
	if (!fRead)
		return std::string();
	InterfacePtr<IScriptEngine> engine(QueryDomEngine());
	InterfacePtr<IScriptPreferences> preferences(engine, UseDefaultIID());
	if (preferences == nil)
		return std::string();
	const ClassID now = preferences->GetUnitOfMeasure();
	if (now == fBefore)
		return std::string();
	if (!kept)
	{
		preferences->SetUnitOfMeasure(fBefore);
		return "\n\n[i] app.scriptPreferences.measurementUnit PUT BACK: the script set it to " + UnitText(now) + " and did not stay - it is "
			   + UnitText(fBefore) + " again, as before this call.";
	}
	// (set back to none: said, as the change it is for whoever set the unit before - but no warning)
	if (now == kInvalidClass)
		return "\n\n[i] app.scriptPreferences.measurementUnit is none set again - each document's own ruler units (it was " + UnitText(fBefore) + ").";
	return "\n\n[!] THE SCRIPT LEFT app.scriptPreferences.measurementUnit AT " + UnitText(now) + " (it was " + UnitText(fBefore)
		   + "): every number of the next scripts - yours and the person's own in this engine - is read in it until a script "
			 "sets it back. For one call only, units= does it and puts it back.";
}

void KIDMCPPythonLang::RequestStop()
{
	KIDMCPPython::RequestStop();
}


KIDMCPPythonLang::CalledForValue::CalledForValue()
{
	++gForValue;
}

KIDMCPPythonLang::CalledForValue::~CalledForValue()
{
	--gForValue;
}

void KIDMCPPythonLang::Shutdown()
{
	gEnded = true;
	++gAskingTurn;		// a thread still looking for a script's dialog ends at its next look
	gHasResult = false;
	gResult = KIDMCPWire();
	KIDMCPPython::Shutdown();
	KIDMCPDomRequest::Forget();
}
