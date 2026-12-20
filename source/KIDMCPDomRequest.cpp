//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - one request of the scripting DOM, made for a script in a language this plug-in runs.
//  KIDMCPDomRequest.h says what a request is and what it keeps; this file is how.
//
//  The road is IScriptRequestHandler in the engine's own context - Adobe's own in CScriptProvider.cpp, and the one
//  another plug-in's code has asked the DOM by since 2026-10-20. Its contracts, as that file found them: the request
//  data comes from IScriptEngine::CreateScriptRequestData and is used once (SetRequestContext is internal use only); an
//  error left raised would read as the next request's, so it is cleared when a refusal has been read; a get of one object
//  by its index answers a list of one; a put answers its error code alone, when it answers at all.
//
//  NAMES ARE THE DOM'S OWN DESCRIPTION OF ITSELF (IScriptInfoManager), formatted for the engine's context - the names a
//   script in that language writes. What a class has is read once for each class and kept by name: its ScriptIDs are what
//   the requests are made with. Nothing of the description's own objects is kept, only names and IDs.
//
//  NO NUMBER IS WRITTEN OR READ AS TEXT HERE. A script may have changed the process's locale (Python's
//   locale.setlocale); numbers travel as numbers.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes
#include "IApplication.h"
#include "ICommandSequence.h"
#include "IScript.h"
#include "IScriptCoreFunctor.h"
#include "IScriptEngine.h"
#include "IScriptError.h"
#include "IScriptInfoManager.h"
#include "IScriptManager.h"
#include "IScriptPreferences.h"		// a type size read in points (PointsWhileAsked)
#include "IScriptRequestData.h"
#include "IScriptRequestHandler.h"
#include "IScriptUtils.h"
#include "IScriptVersionInfo.h"

// General includes
#include "CmdUtils.h"			// a script's own step of undo: BeginCommandSequence / EndCommandSequence
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "IDFile.h"
#include "PMString.h"
#include "ScriptData.h"
#include "ScriptInfo.h"
#include "ScriptInfoDefs.h"
#include "ScriptingDefs.h"
#include "ScriptingID.h"
#include "ScriptObject.h"		// a reference of every object of a collection (AppendSpecifier with kFormAll)
#include "ScriptReturnData.h"
#include "Utils.h"
#include "MeasurementSystemID.h"	// kPointsBoss - the same

#include "KIDMCPDomRequest.h"
#include "KIDMCPDocWatch.h"		// whether a document came or went inside a script's step of undo
#include "KIDMCPCommandEvents.h"	// Recorded / ThrowAwaySince - a step taken back tells none of its commands (2026-11-22, O2)
#include "KIDMCPTypeUnits.h"		// a type size given in words ("13Q") - the units it knows
#include "KIDMCPDom.h"			// what the DOM says of a class, in the dom tool's words - a script's help()

#include <algorithm>
#include <charconv>		// a type size written as "<points>pt", read from "13Q" - whatever the C locale says
#include <cstring>		// memcpy, strncpy_s - the crash record's line (gDomAsked)
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
	/** The lines of ExtendScript a language's own module runs through app.doScript (KIDMCPDomRequest::OwnExtendScript): what
		ExtendScript has and InDesign's DOM has not - alert, confirm, prompt, the file choosers, $.locale. Each takes what it is
		asked with as its arguments. Kept here word for word, because none of them writes to a document: a doScript of one takes
		no task start (StartsTaken), where any other doScript may reach every open document and takes the start of each. */
	const std::map<std::string, std::string>& OwnExtendScripts()
	{
		static std::map<std::string, std::string> scripts;
		if (scripts.empty())
		{
			scripts["open"] = "var p = arguments[0] === \"\" ? undefined : arguments[0], t = arguments[1] === \"\" ? undefined : arguments[1], m = arguments[2] === \"1\"; var f = arguments[3] === \"\" ? File.openDialog(p, t, m) : Folder(arguments[3]).openDlg(p, t, m); var out = []; if (f) { if (f instanceof Array) { for (var i = 0; i < f.length; i++) { out.push(f[i].fsName); } } else { out.push(f.fsName); } } out;";
			scripts["save"] = "var f = File.saveDialog(arguments[0] === \"\" ? undefined : arguments[0], arguments[1] === \"\" ? undefined : arguments[1]); var out = []; if (f) { if (f instanceof Array) { for (var i = 0; i < f.length; i++) { out.push(f[i].fsName); } } else { out.push(f.fsName); } } out;";
			scripts["save_at"] = "var d = arguments[2] === \"\" ? Folder.myDocuments : Folder(arguments[2]); var f = File(d.fsName + \"/\" + (arguments[3] === \"\" ? \"Untitled\" : arguments[3])).saveDlg(arguments[0] === \"\" ? undefined : arguments[0], arguments[1] === \"\" ? undefined : arguments[1]); var out = []; if (f) { if (f instanceof Array) { for (var i = 0; i < f.length; i++) { out.push(f[i].fsName); } } else { out.push(f.fsName); } } out;";
			scripts["folder"] = "var p = arguments[0] === \"\" ? undefined : arguments[0]; var f = arguments[1] === \"\" ? Folder.selectDialog(p) : Folder(arguments[1]).selectDlg(p); var out = []; if (f) { if (f instanceof Array) { for (var i = 0; i < f.length; i++) { out.push(f[i].fsName); } } else { out.push(f.fsName); } } out;";
			scripts["alert"] = "alert(arguments[0], arguments[1] === \"\" ? undefined : arguments[1], arguments[2] === \"1\");";
			scripts["confirm"] = "confirm(arguments[0], arguments[1] === \"1\", arguments[2] === \"\" ? undefined : arguments[2]);";
			scripts["prompt"] = "prompt(arguments[0], arguments[1], arguments[2] === \"\" ? undefined : arguments[2]);";
			scripts["locale"] = "$.locale";
		}
		return scripts;
	}

	/** What a script asks of the DOM at this moment, for the crash record (KIDMCPDomRequest::AskedNow, 2026-12-17: a crash test
		set every property of eight classes to extreme values, InDesign ended inside its own provider, and the record could not
		say which property or which value). A fixed buffer, as KIDMCPAllValues' reading: the crash handler reads it while the
		process dies. The main thread writes it; a request asked inside another's provider puts the outer one back. */
	char gDomAsked[288] = "";

	/** A value as the crash record shows it: short, and never more than a line. */
	std::string WireHead(const KIDMCPWire& w)
	{
		switch (w.kind)
		{
			case KIDMCPWire::kNone:		return "None";
			case KIDMCPWire::kBool:		return w.b ? "True" : "False";
			case KIDMCPWire::kInt:		return std::to_string(w.i);
			case KIDMCPWire::kFloat:
			case KIDMCPWire::kUnit:
			{
				char number[40] = "";
				::_snprintf_s(number, sizeof(number), _TRUNCATE, "%.9g", w.f);		// (1e300 as 1e+300, not 301 digits)
				return number;
			}
			case KIDMCPWire::kText:		return "'" + w.text.substr(0, 48) + (w.text.size() > 48 ? "...'" : "'") + " (" + std::to_string(w.text.size()) + " bytes)";
			case KIDMCPWire::kList:		return "a list of " + std::to_string(w.items.size());
			case KIDMCPWire::kRecord:	return "a record of " + std::to_string(w.items.size());
			case KIDMCPWire::kObject:	return w.more + " " + w.text.substr(0, 64);
			case KIDMCPWire::kEnum:		return w.text.empty() ? std::to_string(w.i) : w.text;
			default:					return "a value of kind " + std::to_string(static_cast<int>(w.kind));
		}
	}

	/** Notes a request in gDomAsked for its scope, and puts back what was there. */
	class NoteAsking
	{
	public:
		explicit NoteAsking(const std::string& what)
		{
			::memcpy(fSaved, gDomAsked, sizeof(gDomAsked));
			std::string line = what;
			for (char& c : line)
				if (c == '\n' || c == '\r')
					c = ' ';
			::strncpy_s(gDomAsked, sizeof(gDomAsked), line.c_str(), _TRUNCATE);
		}
		~NoteAsking()
		{
			::memcpy(gDomAsked, fSaved, sizeof(gDomAsked));
		}
	private:
		char fSaved[sizeof(gDomAsked)];
		NoteAsking(const NoteAsking&);
		NoteAsking& operator=(const NoteAsking&);
	};

	typedef KIDMCPWire Wire;

	const int kDeepest = 32;		// how deep a value's lists and records are followed

	// A date of the DOM's is Windows' file time - hundreds of nanoseconds since 1601-01-01 UTC (measured 2026-11-14: a
	// document's creation date beside ExtendScript's Date of it). On its way to a script it is MICROSECONDS since 1970
	// (2026-11-16: it was seconds, and a change's date read 0:37:15.000 in Python where ExtendScript's getTime() held .833 -
	// another plug-in's regression counts by the millisecond). A microsecond is Python's finest; the file time's last digit is let go.
	const long long kFileTimeAt1970 = 116444736000000000LL;
	const long long kFileTimePerMicrosecond = 10LL;

	std::string U8(const PMString& text)
	{
		PMString copy(text);
		copy.SetTranslatable(kFalse);
		return copy.GetUTF8String();
	}

	// A LONE SURROGATE CROSSES, BOTH WAYS (2026-11-16, another plug-in's regression: findWhat = 'c\udc00t' written in Python was
	//  refused on its way here, where ExtendScript hands "c\uDC00t" to InDesign as it is). InDesign's text is UTF-16 and
	//  holds a surrogate with no partner, as ExtendScript's strings do; UTF-8 has no form for one. Between here and a
	//  language's side the text is UTF-8 but for that: such a unit is its own three bytes, ED A0..BF xx - what Python's
	//  "surrogatepass" writes and reads (KIDMCPWire.h). Written and read by hand here, both ways: PMString's own UTF-8 is
	//  not leaned on for a unit UTF-8 has no form for.

	// A text of the DOM's for a script: UTF-8, a pair of surrogates the one character it is, one alone its own three bytes.
	std::string TextOut(const PMString& text)
	{
		PMString copy(text);
		copy.SetTranslatable(kFalse);
		int32 count = 0;
		const UTF16TextChar* const units = copy.GrabUTF16Buffer(&count);
		std::string out;
		if (units == nil || count <= 0)
			return out;
		out.reserve(static_cast<size_t>(count) * 3);
		for (int32 at = 0; at < count; ++at)
		{
			uint32 c = units[at];
			if (c >= 0xD800 && c <= 0xDBFF && at + 1 < count && units[at + 1] >= 0xDC00 && units[at + 1] <= 0xDFFF)
			{
				c = 0x10000 + ((c - 0xD800) << 10) + (static_cast<uint32>(units[at + 1]) - 0xDC00);
				++at;
			}
			if (c < 0x80)
				out += static_cast<char>(c);
			else if (c < 0x800)
			{
				out += static_cast<char>(0xC0 | (c >> 6));
				out += static_cast<char>(0x80 | (c & 0x3F));
			}
			else if (c < 0x10000)		// a lone surrogate among these
			{
				out += static_cast<char>(0xE0 | (c >> 12));
				out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
				out += static_cast<char>(0x80 | (c & 0x3F));
			}
			else
			{
				out += static_cast<char>(0xF0 | (c >> 18));
				out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
				out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
				out += static_cast<char>(0x80 | (c & 0x3F));
			}
		}
		return out;
	}

	// Whether a script's text holds a lone surrogate's three bytes: ED, then A0..BF.
	bool HoldsLoneSurrogate(const std::string& bytes)
	{
		for (size_t at = 0; at + 1 < bytes.size(); ++at)
			if (static_cast<unsigned char>(bytes[at]) == 0xED && (static_cast<unsigned char>(bytes[at + 1]) & 0xE0) == 0xA0)
				return true;
		return false;
	}

	// Such a text as InDesign's UTF-16: each sequence its code point - a surrogate's three bytes that one unit, so two such
	// in a row are the pair they spell - and a byte that begins no whole sequence U+FFFD.
	PMString TextIn(const std::string& bytes)
	{
		std::vector<UTF16TextChar> units;
		units.reserve(bytes.size());
		const size_t n = bytes.size();
		for (size_t at = 0; at < n; )
		{
			const unsigned char lead = static_cast<unsigned char>(bytes[at]);
			const int follow = (lead < 0x80) ? 0 : ((lead & 0xE0) == 0xC0) ? 1 : ((lead & 0xF0) == 0xE0) ? 2 : ((lead & 0xF8) == 0xF0) ? 3 : -1;
			uint32 c = (follow <= 0) ? lead : (follow == 1) ? (lead & 0x1Fu) : (follow == 2) ? (lead & 0x0Fu) : (lead & 0x07u);
			bool whole = (follow >= 0) && (at + static_cast<size_t>(follow) < n);
			for (int k = 1; whole && k <= follow; ++k)
			{
				const unsigned char next = static_cast<unsigned char>(bytes[at + static_cast<size_t>(k)]);
				whole = (next & 0xC0) == 0x80;
				c = (c << 6) | (next & 0x3Fu);
			}
			if (!whole || c > 0x10FFFF)
			{
				units.push_back(0xFFFD);
				++at;
				continue;
			}
			at += static_cast<size_t>(follow) + 1;
			if (c >= 0x10000)
			{
				units.push_back(static_cast<UTF16TextChar>(0xD800 + ((c - 0x10000) >> 10)));
				units.push_back(static_cast<UTF16TextChar>(0xDC00 + ((c - 0x10000) & 0x3FF)));
			}
			else
				units.push_back(static_cast<UTF16TextChar>(c));
		}
		PMString text;
		if (!units.empty())
			text.SetXString(units.data(), static_cast<int32>(units.size()));
		text.SetTranslatable(kFalse);
		return text;
	}

	PMString Plain(const std::string& utf8)
	{
		PMString text;
		text.SetUTF8String(utf8);
		text.SetTranslatable(kFalse);
		return text;
	}

	// A text a script handed over. One that begins with "$ID/" is a key of InDesign's string table and is translated -
	// the scripting client's part (IScriptUtils.h: "If a scripting client hands us a string that begins with the
	// keyStringPrefix, we assume it is a key string, and we use this method to translate it"; measured 2026-11-14: left
	// undone, app.translateKeyString("$ID/Layers") answered the key itself and a panel was not found by its name key).
	PMString FromScript(const std::string& utf8)
	{
		PMString text;
		if (HoldsLoneSurrogate(utf8))
			text = TextIn(utf8);
		else
			text.SetUTF8String(utf8);
		if (utf8.compare(0, 4, keyStringPrefix) == 0)
			Utils<IScriptUtils>()->TranslateKeyStringFromScriptClient(text);
		text.SetTranslatable(kFalse);
		return text;
	}

	Wire TextWire(const std::string& text)
	{
		Wire wire;
		wire.kind = Wire::kText;
		wire.text = text;
		return wire;
	}

	Wire ListWire()
	{
		Wire wire;
		wire.kind = Wire::kList;
		return wire;
	}

	// A method as a request is made of it: its ID, and its parameters' names and IDs in their order.
	struct Method
	{
		ScriptID id;
		std::vector<std::pair<std::string, ScriptID> > parameters;
	};

	// One thing a class has, by the name a script writes.
	struct Member
	{
		enum What { kProperty, kMethod, kCollection };
		What what = kProperty;
		ScriptID id;									// the property's; the collection's element class's
		bool writable = false;							// a property's
		Method method;									// a method's
		std::string element;							// a collection's element class
		std::vector<std::string> onCollectionOrder;		// the collection's own methods (add), as the DOM lists them
		std::map<std::string, Method> onCollection;
	};

	struct Class
	{
		std::vector<std::string> order;					// the names, as the DOM lists them
		std::map<std::string, Member> members;
		std::vector<std::string> bases;					// the classes it is based on, nearest first
	};

	// What was learnt of one context's DOM: a language's names, in one DOM version.
	struct Dom
	{
		bool listed = false;
		std::map<std::string, ScriptID> classIds;
		std::vector<std::string> enumOrder;
		std::map<std::string, ScriptID> enumIds;
		std::unordered_map<uint32, std::string> enumerators;	// an enumerator's code to "Enumeration.VALUE"
		std::map<std::string, Class> classes;
		std::set<std::string> plain;					// the classes whose objects' references are no ranges (no text)
	};

	std::map<std::string, Dom> gDoms;					// by client and version; the main thread only

	// ---- one step of undo a script opens (the request "step") -----------------------------------------------------------
	// A COMMAND SEQUENCE OF THE SCRIPT'S OWN, open from "begin" to "end": every command the requests between them run is
	//  a part of it, so together they are one step of undo, by the name given. Ended with an error raised, a sequence is
	//  rolled back whole (CmdUtils.h - KIDMCPDomGaps' Set Default Composer ends its own so): what "end" does for a block
	//  that raised.
	// NOT INSIDE A RUN THAT IS ONE STEP ALREADY (the runner's entire-script mode: a job's call, a trial). A sequence
	//  closed inside an abortable one is not taken back by its abort, and a
	//  trial is thrown away by an abort. "begin" answers false there: the block is a part of the run's own step.
	// NOT TAKEN BACK WHEN A DOCUMENT CAME, WENT OR WAS SAVED INSIDE IT: a rollback that reaches into a document that is
	//  gone is not known to be safe (KIDMCPTrial.h ends its step then, for the same reason). The step is ended as it
	//  stands, and "end" says so.
	ICommandSequence*	gStep = nil;			// the step a script has open - the main thread only
	size_t				gStepDocMark = 0;		// KIDMCPDocWatch's mark when it was begun
	uint64				gStepCommandMark = 0;	// KIDMCPCommandEvents' mark when it was begun (EndStep)
	bool				gRunIsOneStep = false;	// KIDMCPDomRequest::Run - the run itself is one step
	size_t				gStepsBack = 0;			// how many steps were taken back so far (StepsTakenBack)
	IAbortableCmdSeq*	gInnerStep = nil;		// (2026-12-16) the step a script opened inside a run that is one step already - abortable

	// A function of a script's as InDesign holds one, made and read by the language it is of (KIDMCPDomRequest::Functions).
	KIDMCPDomRequest::MakeFunction gMakeFunction = nil;
	KIDMCPDomRequest::ReadFunction gReadFunction = nil;

	// The objects InDesign handed a function it calls back, each under the reference it travels by, for as long as the
	// call lasts (KIDMCPDomRequest::Held) - a reference held here: let go by Held's end. gHolding: the value being made
	// ready is such a call's.
	struct HeldObject
	{
		std::string	reference;
		IScript*	object;
	};
	std::vector<HeldObject> gHeld;
	bool gHolding = false;

	// The open step ended: standing (ran), or taken back. What it says when it could not take it back; "" otherwise.
	std::string EndStep(bool ran)
	{
		// INSIDE A RUN THAT IS ONE STEP ALREADY (2026-12-16): the step is an abortable one inside it - aborted to take it back.
		if (gInnerStep != nil)
		{
			IAbortableCmdSeq* const inner = gInnerStep;
			gInnerStep = nil;
			std::string said;
			bool back = !ran;
			if (back && KIDMCPDocWatch::DocumentsChangedSince(gStepDocMark))
			{
				back = false;
				said = "a document was made, opened, closed or saved inside the step, so what the step did before the error was NOT "
					   "taken back: it stands, inside the call's own step";
			}
			if (back)
			{
				++gStepsBack;
				CmdUtils::AbortCommandSequence(inner);
				KIDMCPCommandEvents::ThrowAwaySince(gStepCommandMark);
			}
			else
				CmdUtils::EndCommandSequence(inner);
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			return said;
		}
		if (gStep == nil)
			return std::string();
		ICommandSequence* const step = gStep;
		gStep = nil;
		std::string said;
		bool back = !ran;
		if (back && KIDMCPDocWatch::DocumentsChangedSince(gStepDocMark))
		{
			back = false;
			said = "a document was made, opened, closed or saved inside the step, so what the step did before the error was NOT "
				   "taken back: it stands, as one step of undo";
		}
		// A sequence ended with an error raised is rolled back; the error is this function's own, and goes with it.
		if (back)
		{
			++gStepsBack;
			ErrorUtils::PMSetGlobalErrorCode(kFailure);
		}
		CmdUtils::EndCommandSequence(step);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		// A STEP TAKEN BACK TELLS NONE OF ITS COMMANDS (2026-11-22, O2 of the two-language run: cmdevents2's thrown-away-not-told
		//  fell in every Python run of the day, never in ExtendScript's - app.doScript(f, ENTIRE_SCRIPT) whose f raised was taken
		//  back, its rectangle gone (measured), and kesAfterCommand told of the rectangle all the same; the first such step after
		//  a watch was begun, not the ones after it). The command events find a step InDesign threw away from the undo
		//  history's messages; this one is thrown away here, and says so itself - as a trial does (KIDMCPTrial: ThrowAwaySince).
		if (back)
			KIDMCPCommandEvents::ThrowAwaySince(gStepCommandMark);
		return said;
	}

	bool StepRequest(const std::vector<KIDMCPWire>& a, KIDMCPWire& answer)
	{
		typedef KIDMCPWire Wire;
		const bool begin = a.size() == 3 && a[1].kind == Wire::kText && a[1].text == "begin" && a[2].kind == Wire::kText;
		const bool end = a.size() == 3 && a[1].kind == Wire::kText && a[1].text == "end" && a[2].kind == Wire::kBool;
		if (!begin && !end)
		{
			answer = Wire::Error(0, "step takes \"begin\" and the step's name, or \"end\" and whether its block ran to its end");
			return false;
		}
		// An error somebody left raised and nobody read: a sequence begun under one ends in a protective shutdown
		// (CmdUtils.h), and one ended under it is rolled back whatever the script meant. Cleared here, and told.
		const ErrorCode stale = ErrorUtils::PMGetGlobalErrorCode();
		std::string words;
		if (stale != kSuccess)
		{
			PMString text = ErrorUtils::PMGetGlobalErrorString();
			text.SetTranslatable(kFalse);
			words = text.GetUTF8String();
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		}
		if (begin)
		{
			if (stale != kSuccess)
			{
				answer = Wire::Error(static_cast<long long>(stale), "InDesign was still reporting an error from an earlier command, and no step was begun: " + words);
				return false;
			}
			answer = Wire();
			answer.kind = Wire::kBool;
			answer.b = false;
			if (gStep != nil || gInnerStep != nil)
				return true;
			// INSIDE A RUN THAT IS ONE STEP ALREADY (2026-12-16, a tryout: inside a job's call a block that raised left its
			//  rectangle, and its name was nowhere): no step of its own on the history - the call's step is the one there, and
			//  the block's name goes on it (KIDMCPJobUndo::StepNameFor) - but all or nothing all the same: an abortable step
			//  inside the run's, aborted when the block raises.
			if (gRunIsOneStep)
			{
				gInnerStep = CmdUtils::BeginAbortableCmdSeq("KIDMCPDomRequest");
				if (gInnerStep == nil)
					return true;
				gStepDocMark = KIDMCPDocWatch::Mark();
				gStepCommandMark = KIDMCPCommandEvents::Recorded();
				answer.b = true;
				return true;
			}
			gStep = CmdUtils::BeginCommandSequence();
			if (gStep == nil)
				return true;
			PMString name;
			name.SetUTF8String(a[2].text.empty() ? std::string("Script") : a[2].text);
			name.SetTranslatable(kFalse);
			gStep->SetName(name);
			gStepDocMark = KIDMCPDocWatch::Mark();
			gStepCommandMark = KIDMCPCommandEvents::Recorded();
			answer.b = true;
			return true;
		}
		const bool open = gStep != nil || gInnerStep != nil;
		std::string said = EndStep(a[2].b && stale == kSuccess);
		if (open && a[2].b && stale != kSuccess)
			said = "InDesign was still reporting an error from a command inside the step (" + words + "), so the step was taken back";
		answer = Wire();
		if (!said.empty())
		{
			answer.kind = Wire::kText;
			answer.text = said;
		}
		return true;
	}

	// The table changes of a table, a row or a column are not asked for: InDesign 21.0.2 ends when a table that holds a
	// graphic cell is asked for them (the read is in InDesign's own code; a cell's changes read).
	bool EndsInDesignWhenAsked(const std::string& parentClass, const std::string& elementClass)
	{
		return elementClass == "Change" && (parentClass == "Table" || parentClass == "Row" || parentClass == "Column");
	}

	// ---- type sizes in a unit of their own (KIDMCPDomRequest::TypeUnits, 2026-12-18) --------------------------------------
	double	gTypePointsPer = 0.0;		// points in one of the unit; 0: nothing is converted
	size_t	gTypeConverted = 0;			// the values converted so far, either way (counted up)

	// The script's measurementUnit set to points while one request is asked, and put back as it stood - kInvalidClass, the
	// rulers' units, as such (KIDMCPPythonLang::ScriptUnits does the same for a whole call). A provider puts a measurement into
	// the unit the engine names when it answers (ScriptData::SetUnit - the kind of unit is not asked while the engine names
	// one), so under points every type size reads in points, whatever units= or the rulers say. wanted false: nothing.
	class PointsWhileAsked
	{
	public:
		PointsWhileAsked(IScriptEngine* engine, bool wanted) : fEngine(wanted ? engine : nil), fBefore(kInvalidClass), fSet(false)
		{
			if (fEngine == nil)
				return;
			InterfacePtr<IScriptPreferences> preferences(fEngine, UseDefaultIID());
			if (preferences == nil)
				return;
			fBefore = preferences->GetUnitOfMeasure();
			preferences->SetUnitOfMeasure(kPointsBoss);
			fSet = true;
		}
		~PointsWhileAsked()
		{
			if (!fSet)
				return;
			InterfacePtr<IScriptPreferences> preferences(fEngine, UseDefaultIID());
			if (preferences != nil)
				preferences->SetUnitOfMeasure(fBefore);
		}
	private:
		IScriptEngine*	fEngine;
		ClassID			fBefore;
		bool			fSet;
		PointsWhileAsked(const PointsWhileAsked&);
		PointsWhileAsked& operator=(const PointsWhileAsked&);
	};

	class Request
	{
	public:
		explicit Request(IScriptEngine* engine) : fEngine(engine), fContext(engine->GetRequestContext()), fBase(0), fDom(nil), fChanged(false) {}

		// The request was a set or a method: InDesign may have scheduled commands (a close) that the caller processes
		// once this request and every object it held are gone.
		bool Changed() const { return fChanged; }

		// A value of the DOM's that is no request's answer - an argument InDesign hands a script's run - as it travels.
		bool Value(const ScriptData& value, Wire& out, std::string& why) { return ToWire(value, out, why); }
		bool Data(const Wire& value, ScriptData& out, std::string& why, bool dropUnknownNames = false)
		{
			fDropUnknownNames = dropUnknownNames;
			const bool done = FromWire(value, nil, out, why);
			fDropUnknownNames = false;
			return done;
		}

		bool Open(std::string& why)
		{
			Utils<IScriptUtils> utils;
			if (!utils.Exists())
			{
				why = "the scripting DOM cannot be reached (no IScriptUtils)";
				return false;
			}
			if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
			{
				// Somebody's earlier failure, never read: it would read as this request's. Said once, and cleared, so that
				// the script's next request is made.
				why = "InDesign was still reporting an error from an earlier command, and the DOM was not asked: " + U8(ErrorUtils::PMGetGlobalErrorString());
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				return false;
			}
			// The context's DOM version is the engine's preference, which a script may lower: every answer would then be
			// that older DOM's. Compared with this InDesign's own (IScriptVersionInfo on the application, RequestContext.h's way).
			ISession* const session = GetExecutionContextSession();
			InterfacePtr<IApplication> application(session != nil ? session->QueryApplication() : nil);
			InterfacePtr<IScriptVersionInfo> versions(application, UseDefaultIID());
			if (versions == nil)
			{
				why = "the scripting DOM cannot be reached (no script version info)";
				return false;
			}
			const ScriptVersion current = versions->GetCurrentScriptDOMVersion();
			if (versions->GetApplicableDOMVersion(fContext) < current)
			{
				why = "the scripting DOM is set to version " + std::to_string(fContext.GetVersion().GetMajorVersion()) + "." + std::to_string(fContext.GetVersion().GetMinorVersion())
					+ " (scriptPreferences.version), older than this InDesign's " + std::to_string(current.GetMajorVersion()) + "." + std::to_string(current.GetMinorVersion());
				return false;
			}
			InterfacePtr<IScriptManager> manager(fEngine->QueryScriptManager());
			fBase = (manager != nil) ? manager->GetBaseIndex() : 0;
			fHandler.reset(utils->QueryScriptRequestHandler(fContext));
			fInfo.reset(utils->QueryScriptInfoManager(fContext));
			if (fHandler == nil || fInfo == nil)
			{
				why = "the scripting DOM cannot be reached (no request handler)";
				return false;
			}
			fDom = &gDoms[std::to_string(static_cast<unsigned long long>(fContext.GetClient().Get())) + "/" + std::to_string(fContext.GetVersion().GetMajorVersion())
						  + "." + std::to_string(fContext.GetVersion().GetMinorVersion())];
			return true;
		}

		bool Run(const std::vector<Wire>& a, Wire& answer)
		{
			if (a.empty() || a[0].kind != Wire::kText)
				return Refuse(answer, "a request begins with its name");
			const std::string& op = a[0].text;
			if (op == "app")
			{
				InterfacePtr<IScript> application(Utils<IScriptUtils>()->QueryApplicationScript());
				std::string why;
				if (application == nil || !ObjectWire(application, answer, why))
					return Refuse(answer, why.empty() ? "InDesign gave no application object" : why);
				return true;
			}
			if (op == "enums")
			{
				List();
				answer = ListWire();
				for (const std::string& name : fDom->enumOrder)
					answer.items.push_back(TextWire(name));
				return true;
			}
			if (op == "class" || op == "enum")
			{
				if (a.size() != 2 || a[1].kind != Wire::kText)
					return Refuse(answer, op + " takes a name");
				return (op == "class") ? DescribeClass(a[1].text, answer) : DescribeEnum(a[1].text, answer);
			}

			if (op == "help")
			{
				// What the DOM itself says of a class, a collection or an enumeration (a[1]) - with a[2], of its members
				// whose name or help text holds that - as the dom tool reports it (KIDMCPDom): a script's help().
				if (a.size() != 3 || a[1].kind != Wire::kText || a[2].kind != Wire::kText || a[1].text.empty())
					return Refuse(answer, "help takes a class's name and what to find in it");
				std::string said;
				if (!KIDMCPDom::Describe(fContext, a[1].text, a[2].text, std::string(), said))
					return Refuse(answer, said.empty() ? "the DOM says nothing of " + a[1].text : said);
				answer = TextWire(said);
				return true;
			}

			if (op == "valid")
			{
				// Whether the reference still stands for one object - a script's isValid, which is no property of the DOM's:
				// each engine answers it for its own references (measured 2026-11-14: no class's description has it).
				if (a.size() != 2 || a[1].kind != Wire::kObject)
					return Refuse(answer, "valid takes an object");
				InterfacePtr<IScript> object;
				std::string gone;
				answer = Wire();
				answer.kind = Wire::kBool;
				answer.b = Resolve(a[1], object, gone) && !object->HasBeenDeleted(fContext);
				return true;
			}

			// The rest are asked of an object: a[1], and a[2] names its property, method or collection.
			if (a.size() < 3 || a[2].kind != Wire::kText)
				return Refuse(answer, op + " takes an object and a name");
			if (a[1].kind == Wire::kList)
				return Many(op, a, answer);
			InterfacePtr<IScript> target;
			std::string why;
			if (!Resolve(a[1], target, why))
				return Refuse(answer, why);
			// The class is the object's own, as it is now - what the script's reference says it was is not taken for it: the
			// IDs a request is made with are always the ones of the class the object has.
			const ScriptInfo::ObjectScriptElement* const itsClass = target->GetObjectInfo(fContext);
			const std::string kind = (itsClass != nil) ? ClassName(itsClass) : a[1].more;
			const Class* const table = ClassOf(kind, why);
			if (table == nil)
				return Refuse(answer, why);
			const std::map<std::string, Member>::const_iterator found = table->members.find(a[2].text);
			if (found == table->members.end())
				return Refuse(answer, kind + " has no " + a[2].text);
			const Member& member = found->second;
			// (what the crash record says was being asked, if InDesign ends inside this request - see gDomAsked)
			const NoteAsking asking(op + " " + kind + "." + a[2].text
									+ ((op == "set" && a.size() == 4) ? " = " + WireHead(a[3]) : std::string())
									+ " of " + a[1].text.substr(0, 96));


			if (op == "get" && a.size() == 3 && member.what == Member::kProperty)
			{
				InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
				if (data == nil)
					return Refuse(answer, "no request could be made");
				const Expecting expecting(*this, itsClass, member);
				// A type size read in points and put into the type unit (KIDMCPDomRequest::TypeUnits); those of a record of
				// properties are read again, each alone (TypeOutOfProperties).
				const TypeKind type = TypeKindOf(a[2].text);
				bool done = false;
				{
					const PointsWhileAsked points(fEngine, type == kTypeInUnits);
					done = Answered(target, fHandler->DoGetProperty(target, member.id, data), data, answer);
				}
				if (done && type != kNotType)
					TypeOut(answer, type);
				else if (done && gTypePointsPer > 0.0 && member.id == ScriptID(p_Properties))
					TypeOutOfProperties(target, table, answer);
				return done;
			}
			if (op == "set" && a.size() == 4 && member.what == Member::kProperty)
			{
				InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
				ScriptData value;
				// A type size given in the type unit, as the DOM takes it (KIDMCPDomRequest::TypeUnits); a record's, in FromWire.
				const TypeKind type = TypeKindOf(a[2].text);
				Wire typed;
				const Wire* given = &a[3];
				if (type != kNotType)
				{
					typed = a[3];
					TypeIn(typed, type);
					given = &typed;
				}
				if (data == nil || !FromWire(*given, table, value, why))
					return Refuse(answer, why.empty() ? "no request could be made" : why);
				// None SET IS ExtendScript's null (2026-11-22, D12 of the two-language run): app.kesFrontBook = None was
				//  refused by InDesign's type check ("expected Book, received nothing", 30477) before the property's provider
				//  saw it - None goes as nothing, an empty value - where ExtendScript's null reached the provider, which
				//  answered in its own words. A property set to None is set to an object that is none, as InDesign answers
				//  null (an s_object of nil - ToWire).
				if (given->kind == Wire::kNone)
					value = ScriptData(static_cast<IScript*>(nil));
				bool done = false;
				ScriptRecordData record;
				if (member.id == ScriptID(p_Properties) && given->kind == Wire::kRecord && value.GetRecord(record) == kSuccess)
				{
					// properties = { ... }: each property of the record goes into the request under its OWN ID, and the handler
					// sets them all, in the DOM's order (IScriptRequestData::InsertRequestData( record ) and
					// IScriptRequestHandler::SetProperties - "Set multiple properties of an object"). Put under the one ID of
					// "properties", the record is taken by nobody: measured 2026-11-14 - no error, and nothing set.
					// A RECORD READ FROM properties GOES BACK (2026-11-22, D10 of the two-language run): its read-only properties
					//  (parent, id, index...) are left out, as ExtendScript leaves them out - SetProperties refused the whole record
					//  for one of them ("'properties' is read-only", 30474), and the save-and-put-back of x.properties (saved =
					//  x.properties ... x.properties = saved) failed in Python alone. A name of no property of the class is left in.
					ScriptRecordData settable;
					for (const ScriptIDValuePair& one : record)
					{
						bool readOnly = false;
						for (const std::pair<const std::string, Member>& m : table->members)
						{
							if (m.second.what == Member::kProperty && m.second.id == one.Key())
							{
								readOnly = !m.second.writable;
								break;
							}
						}
						if (!readOnly)
							settable.push_back(one);
					}
					if (data->InsertRequestData(settable) != kSuccess)
						return Refuse(answer, "InDesign did not take the properties");
					done = Answered(target, fHandler->SetProperties(target, data), data, answer);
				}
				else
				{
					// The value goes under the property's own ID, where a provider extracts it.
					if (data->InsertRequestData(member.id, value) != kSuccess)
						return Refuse(answer, "InDesign did not take the value");
					done = Answered(target, fHandler->DoSetProperty(target, member.id, data), data, answer);
				}
				fChanged = true;
				if (done)
					answer = Wire();
				return done;
			}
			if (op == "call" && a.size() == 4 && member.what == Member::kMethod)
			{
				InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
				if (data == nil || !Arguments(a[3], member.method, table, data, why))
					return Refuse(answer, why.empty() ? "no request could be made" : why);
				const Expecting expecting(*this, itsClass, member);
				const bool done = Answered(target, fHandler->DoHandleMethod(target, member.method.id, data), data, answer);
				fChanged = true;
				return done;
			}
			if (member.what != Member::kCollection)
				return Refuse(answer, kind + "." + a[2].text + " is not asked with " + op);
			if (EndsInDesignWhenAsked(kind, member.element))
				return Refuse(answer, "the changes of a table, a row or a column are not read: InDesign 21 ends when the table holds a graphic cell. Read each cell's changes");

			// (2026-11-22, D14) InDesign's own reference of every object of the collection - what ExtendScript's everyItem() is:
			//  the parent's reference and the element's with no key, /.../story[@id=336]/character. A request of it is ONE
			//  reference found again (ResolveAll), where the objects listed one by one were as many found again.
			if (op == "every" && a.size() == 3)
			{
				// THE PARENT'S REFERENCE AS THE SCRIPT HOLDS IT (2026-11-22, the re-check): it found the parent again at the head of
				//  this request, where the parent's own reference may not - a graphic layer's finds the Document (D4), the Pages
				//  panel's nothing (D6). Made afresh only for an object held for a function's call (whose reference is no specifier).
				bool heldParent = false;
				for (const HeldObject& held : gHeld)
					heldParent = heldParent || held.reference == a[1].text;
				PMString reference;
				if (!heldParent)
					reference = Plain(a[1].text);
				const ScriptInfo::ObjectScriptElement* const element = fInfo->FindObject(member.id);
				if (element == nil || (heldParent && Utils<IScriptUtils>()->GenerateSpecifier(fContext, target, reference, kFormDefault) != kSuccess)
					|| Utils<IScriptUtils>()->AppendSpecifier(fContext, element, ScriptObject(ScriptData(), member.id, kFormAll), reference) != kSuccess
					|| reference.IsEmpty())
				{
					ErrorUtils::PMSetGlobalErrorCode(kSuccess);
					return Refuse(answer, "InDesign gave no reference to every " + member.element + " of " + kind + "." + a[2].text);
				}
				answer = Wire();
				answer.kind = Wire::kObject;
				answer.text = U8(reference);
				answer.more = member.element;
				return true;
			}
			if (op == "callc" && a.size() == 5 && a[3].kind == Wire::kText)
			{
				const std::map<std::string, Method>::const_iterator method = member.onCollection.find(a[3].text);
				if (method == member.onCollection.end())
					return Refuse(answer, kind + "." + a[2].text + " has no " + a[3].text);
				InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
				if (data == nil || !Arguments(a[4], method->second, ClassOf(member.element, why), data, why))
					return Refuse(answer, why.empty() ? "no request could be made" : why);
				const bool done = Answered(target, fHandler->DoHandleCollectionMethod(target, member.id, method->second.id, data), data, answer);
				fChanged = true;
				return done;
			}
			if (op == "count" && a.size() == 3)
			{
				// The collection's own count first - the count method every collection's provider answers (e_Count:
				// RepresentScriptProvider::CountObjects, publiclib's CScriptProvider.cpp), which makes no object. Asked for
				// all of its objects to count them, a story's characters are a hundred thousand objects, each with its
				// reference made. A collection that does not answer it so is counted by its objects, as before.
				{
					InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
					Wire counted;
					if (data != nil && Answered(target, fHandler->DoHandleCollectionMethod(target, member.id, ScriptID(e_Count), data), data, counted)
						&& counted.kind == Wire::kInt && counted.i >= 0)
					{
						answer = counted;
						return true;
					}
				}
				if (!Items(target, member, kFormAll, ScriptData(), answer))
					return false;
				const long long count = static_cast<long long>(answer.items.size());
				answer = Wire();
				answer.kind = Wire::kInt;
				answer.i = count;
				return true;
			}
			if (op == "item" && a.size() == 5 && a[3].kind == Wire::kText)
			{
				const std::string& form = a[3].text;
				if (form == "all")
					return Items(target, member, kFormAll, ScriptData(), answer, &a[1]);
				ScriptData key;
				if (form == "range")
				{
					ScriptListData ends;
					if (a[4].kind != Wire::kList || a[4].items.size() != 2)
						return Refuse(answer, "a range takes its first and its last");
					// A range of text is one object: answered as that, and not as every character between.
					if (TextBetween(target, member, a[4].items[0], a[4].items[1], answer))
						return true;
					for (const Wire& end : a[4].items)
					{
						ScriptData one;
						if (!Key(end, one, why))
							return Refuse(answer, why);
						ends.push_back(one);
					}
					key.SetList(ends);
					return Items(target, member, kFormRange, key, answer);
				}
				if (form == "index" && a[4].kind == Wire::kInt)
					Key(a[4], key, why);
				else if (form == "name" && a[4].kind == Wire::kText)
					key.SetPMString(FromScript(a[4].text));
				else if (form == "id" && a[4].kind == Wire::kInt)
					key.SetInt32(static_cast<int32>(a[4].i));
				else
					return Refuse(answer, "an item is asked for by index (a number), name (a text), id (a number), all or range");
				if (!Items(target, member, (form == "index") ? kFormIndex : (form == "name") ? kFormName : kFormUniqueID, key, answer, &a[1]))
					return false;
				if (answer.items.empty())
					return Refuse(answer, kind + "." + a[2].text + " holds no such " + member.element);
				const Wire first = answer.items[0];
				answer = first;
				return true;
			}
			return Refuse(answer, "no request is called " + op + " with " + std::to_string(a.size() - 1) + " argument(s)");
		}

	private:
		static bool Refuse(Wire& answer, const std::string& words)
		{
			answer = Wire::Error(0, words);
			return false;
		}

		// ---- type sizes in a unit of their own (KIDMCPDomRequest::TypeUnits) -------------------------------------------
		// WHICH PROPERTIES ARE TYPE SIZES WAS MEASURED (2026-12-18, InDesign 21.6.1: a
		//  document's rulers in inches and centimetres, its strokes in millimetres, every property of 30 kinds of object read
		//  under POINTS, MILLIMETERS and AUTO_VALUE): these six are measurements that follow the script's measurementUnit and,
		//  under AUTO_VALUE, the text size and typographic units - the DOM gives no kind of unit with them, so a name is how
		//  they are known. rubyFontSize and kentenFontSize are numbers of points to the DOM whatever the units (typed Real: it
		//  refuses "6pt"), -1 their "auto". The rest of what reads as points under AUTO_VALUE are lengths of the line kind
		//  (strokes, underline offsets) and stay in units=.
		enum TypeKind { kNotType, kTypeInUnits, kTypeInPoints };
		static TypeKind TypeKindOf(const std::string& name)
		{
			if (gTypePointsPer <= 0.0)
				return kNotType;
			static const char* const kInUnits[] = { "pointSize", "leading", "baselineShift", "opticalMarginSize",
													"leadingKeyIncrement", "baselineShiftKeyIncrement" };
			static const char* const kInPoints[] = { "rubyFontSize", "kentenFontSize" };
			for (const char* one : kInUnits)
				if (name == one)
					return kTypeInUnits;
			for (const char* one : kInPoints)
				if (name == one)
					return kTypeInPoints;
			return kNotType;
		}

		// "<points>pt": a measurement in points whatever unit the script's numbers are in (written with a point whatever the
		//  C locale says - a script may set it).
		static std::string PointsText(double points)
		{
			char buffer[64];
			const std::to_chars_result made = std::to_chars(buffer, buffer + sizeof(buffer), points);
			return std::string(buffer, made.ptr) + "pt";
		}

		// A type size written in words - "13Q", "1.5 cicero", "12" (a number alone is in the type unit) - in points; false
		// for words in a unit this does not know ("1p6": InDesign reads it).
		static bool PointsInWords(const std::string& words, double& points)
		{
			const size_t first = words.find_first_not_of(" \t");
			if (first == std::string::npos)
				return false;
			double number = 0.0;
			const std::from_chars_result read = std::from_chars(words.data() + first, words.data() + words.size(), number);
			if (read.ec != std::errc() || !std::isfinite(number))
				return false;
			std::string unit(read.ptr, words.data() + words.size());
			unit.erase(0, std::min(unit.find_first_not_of(" \t"), unit.size()));
			unit.erase(unit.find_last_not_of(" \t") + 1);
			double each = gTypePointsPer;
			std::string why;
			if (!unit.empty() && (unit == "as_is" || !KIDMCPTypeUnits::Named(unit, each, why)))
				return false;
			points = number * each;
			return true;
		}

		// A type size read in points, put into the type unit: a number, or each number of a list (everyItem()'s answer).
		// An "auto" of rubyFontSize's (-1) is left as it is.
		static void TypeOut(Wire& value, TypeKind kind)
		{
			if (value.kind == Wire::kList)
			{
				for (Wire& one : value.items)
					TypeOut(one, kind);
				return;
			}
			if (value.kind != Wire::kFloat && value.kind != Wire::kInt)
				return;
			const double points = (value.kind == Wire::kFloat) ? value.f : static_cast<double>(value.i);
			if (kind == kTypeInPoints && points < 0.0)
				return;
			value = Wire();
			value.kind = Wire::kFloat;
			value.f = Tidied(points / gTypePointsPer);
			++gTypeConverted;
		}

		// A type size a script gives - a number in the type unit, a measurement, a length in words ("13Q") - as the DOM takes
		// it: "<points>pt" for a property in the script's units, a number of points for one the DOM keeps in points. Anything
		// else (Leading.AUTO, "1p6", an "auto" -1) goes as it came.
		static void TypeIn(Wire& value, TypeKind kind)
		{
			double points = 0.0;
			if (value.kind == Wire::kFloat || value.kind == Wire::kInt)
			{
				const double given = (value.kind == Wire::kFloat) ? value.f : static_cast<double>(value.i);
				if (!std::isfinite(given) || (kind == kTypeInPoints && given < 0.0))
					return;		// (FromWire refuses an infinite one; -1 is "auto")
				points = given * gTypePointsPer;
			}
			else if (value.kind == Wire::kUnit)
			{
				if (!std::isfinite(value.f))
					return;
				points = value.f;	// a measurement - in points already
			}
			else if (value.kind != Wire::kText || !PointsInWords(value.text, points))
				return;
			value = Wire();
			if (kind == kTypeInUnits)
			{
				value.kind = Wire::kText;
				value.text = PointsText(points);
			}
			else
			{
				value.kind = Wire::kFloat;
				value.f = points;
			}
			++gTypeConverted;
		}

		// The type sizes of a record of properties, put into the type unit. In the record each is in the script's unit - under
		// AUTO_VALUE the document's text size or typographic unit, which nothing in the record names - so each is read again,
		// alone, in points. One that does not read again is left as the record had it.
		void TypeOutOfProperties(IScript* target, const Class* table, Wire& record)
		{
			if (record.kind != Wire::kRecord)
				return;
			for (size_t n = 0; n < record.items.size() && n < record.names.size(); ++n)
			{
				const TypeKind type = TypeKindOf(record.names[n]);
				if (type == kNotType || (record.items[n].kind != Wire::kFloat && record.items[n].kind != Wire::kInt))
					continue;
				if (type == kTypeInPoints)
				{
					TypeOut(record.items[n], type);
					continue;
				}
				ScriptID id;
				InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
				if (data == nil || !PropertyId(table, record.names[n], id))
					continue;
				Wire again;
				bool read = false;
				{
					const PointsWhileAsked points(fEngine, true);
					read = Answered(target, fHandler->DoGetProperty(target, id, data), data, again);
				}
				if (read && (again.kind == Wire::kFloat || again.kind == Wire::kInt))
				{
					TypeOut(again, type);
					record.items[n] = again;
				}
			}
		}

		// A class's name as a script writes it. (Through the base: the class's own two-argument form is not public.)
		std::string ClassName(const ScriptInfo::BaseScriptInfo* element) const
		{
			return U8(element->GetFormattedName(fContext, kObjectElement));
		}

		// Every class and enumeration of this context's DOM by its name, once.
		void List()
		{
			Dom& dom = *fDom;
			if (dom.listed)
				return;
			for (ScriptInfo::ObjectElementIterator it = fInfo->Objects(); it.current() != it.end(); ++it)
			{
				const ScriptInfo::ObjectScriptElement* const one = it;
				if (one == nil || !one->HasSingular())
					continue;
				const std::string name = ClassName(one);
				if (!name.empty())
					dom.classIds.insert(std::make_pair(name, one->GetScriptID()));
			}
			for (ScriptInfo::EnumElementIterator it = fInfo->Enums(); it.current() != it.end(); ++it)
			{
				const ScriptInfo::EnumScriptElement* const one = it;
				if (one == nil)
					continue;
				const std::string name = U8(one->GetFormattedName(fContext, kEnumElement));
				if (name.empty() || !dom.enumIds.insert(std::make_pair(name, one->GetScriptID())).second)
					continue;
				dom.enumOrder.push_back(name);
				const ScriptInfo::EnumValueList& values = one->GetValues();
				for (size_t n = 0; n < values.size(); ++n)
				{
					const uint32 code = static_cast<uint32>(values[n].GetScriptID().Get());
					const std::string named = name + "." + U8(values[n].GetFormattedName(fContext, kEnumValueElement));
					// 'nada' GOES BY NothingEnum when no declared type names it (EnumeratorName): KinsokuSet,
					//  MojikumiTableDefaults and PageColorOptions have the code too, and are listed before it.
					if (name == "NothingEnum")
						dom.enumerators[code] = named;
					else
						dom.enumerators.insert(std::make_pair(code, named));
				}
			}
			dom.listed = true;
		}

		// AN ENUMERATOR IS NAMED AFTER THE ENUMERATION ITS ANSWER'S DECLARED TYPE NAMES, as the DOM types the property or the
		//  method's value: 249 of the DOM's codes are shared by several enumerations ('none' by 40 of them), and the first one
		//  listed named them all - textDefaults.position read Capitalization.NORMAL, gridAlignment PreviewTypes.NONE,
		//  warichuAlignment Leading.AUTO and kesQuery's NULL PageColorOptions.NOTHING (measured 2026-11-17). An enumerator
		//  no declared type holds goes by the first enumeration listed (by NothingEnum for 'nada').
		std::string EnumeratorName(const ScriptID& id)
		{
			for (const ScriptInfo::EnumScriptElement* const enumeration : fExpected)
			{
				const ScriptInfo::EnumValueList& values = enumeration->GetValues();
				for (size_t n = 0; n < values.size(); ++n)
					if (values[n].GetScriptID() == id)
						return U8(enumeration->GetFormattedName(fContext, kEnumElement)) + "." + U8(values[n].GetFormattedName(fContext, kEnumValueElement));
			}
			List();
			const std::unordered_map<uint32, std::string>::const_iterator named = fDom->enumerators.find(static_cast<uint32>(id.Get()));
			return (named != fDom->enumerators.end()) ? named->second : std::string();
		}

		// The enumerations a declared type names - through its variable types and a struct's fields (an array's elements are
		// its own type).
		void EnumsOf(const ScriptInfo::TypeInfo& type, int depth)
		{
			if (depth > 8)
				return;
			if (type.IsVariableType() || type.IsStructType())
			{
				const ScriptInfo::TypeInfoList& parts = type.IsVariableType() ? type.GetVariableTypes() : type.GetStructFields();
				for (size_t n = 0; n < parts.size(); ++n)
					EnumsOf(parts[n], depth + 1);
				return;
			}
			if (!type.IsEnumType(fContext))
				return;
			const ScriptInfo::EnumScriptElement* const enumeration = fInfo->FindEnum(type.GetType());
			if (enumeration != nil && std::find(fExpected.begin(), fExpected.end(), enumeration) == fExpected.end())
				fExpected.push_back(enumeration);
		}

		// What a property of `of` holds, or a method of it answers, as its declared type names the enumerations.
		void Expect(const ScriptInfo::ObjectScriptElement* of, const Member& member)
		{
			fExpected.clear();
			fExpectedOf = of;
			fPropertiesRecord = (of != nil && member.what == Member::kProperty && member.id == ScriptID(p_Properties));
			if (of == nil)
				return;
			if (member.what == Member::kProperty)
			{
				const ScriptInfo::PropertyProviderPacket* const packet = of->FindProperty(member.id);
				if (packet != nil && packet->Element() != nil)
					EnumsOf(packet->Element()->GetStorageType(of), 0);
			}
			else if (member.what == Member::kMethod)
			{
				const ScriptInfo::MethodProviderPacket* const packet = of->FindMethod(member.method.id);
				if (packet != nil && packet->Element() != nil)
					EnumsOf(packet->Element()->GetReturnType(of), 0);
			}
		}

		// The enumerations an answer's type names, for as long as the answer is put into words.
		struct Expecting
		{
			Expecting(Request& request, const ScriptInfo::ObjectScriptElement* of, const Member& member) : fRequest(request) { fRequest.Expect(of, member); }
			~Expecting()
			{
				fRequest.fExpected.clear();
				fRequest.fExpectedOf = nil;
				fRequest.fPropertiesRecord = false;
			}
			Request& fRequest;
		};

		Method MethodOf(const ScriptInfo::MethodScriptElement* method, const ScriptInfo::ObjectScriptElement* of) const
		{
			Method made;
			made.id = method->GetScriptID();
			const ScriptInfo::MethodParamList parameters = method->GetParameters(of);
			for (const ScriptInfo::MethodParam& parameter : parameters)
				made.parameters.push_back(std::make_pair(U8(parameter.GetFormattedName(fContext, kMethodParameterElement)), parameter.GetScriptID()));
			return made;
		}

		// What the class has, read off the DOM's description the first time it is asked about. nil and why for no such class.
		const Class* ClassOf(const std::string& name, std::string& why)
		{
			Dom& dom = *fDom;
			const std::map<std::string, Class>::const_iterator known = dom.classes.find(name);
			if (known != dom.classes.end())
				return &known->second;
			List();
			const std::map<std::string, ScriptID>::const_iterator id = dom.classIds.find(name);
			const ScriptInfo::ObjectScriptElement* const element = (id != dom.classIds.end()) ? fInfo->FindObject(id->second) : nil;
			if (element == nil)
			{
				why = "the DOM has no class called " + name;
				return nil;
			}
			Class made;
			// A name is its first holder's: a property before a method before a collection, a class's own before its base's.
			for (ScriptInfo::PropertyProviderIterator it = element->Properties(kTrue); it.current() != it.end(); ++it)
			{
				const ScriptInfo::PropertyScriptElement* const property = it->Element();
				const std::string member = (property != nil) ? U8(property->GetFormattedName(fContext, kPropertyElement)) : std::string();
				if (member.empty() || made.members.find(member) != made.members.end())
					continue;
				Member& one = made.members[member];
				one.what = Member::kProperty;
				one.id = property->GetScriptID();
				one.writable = !element->IsPropertyReadOnly(property->GetScriptElementID());
				made.order.push_back(member);
			}
			for (ScriptInfo::MethodProviderIterator it = element->Methods(kTrue); it.current() != it.end(); ++it)
			{
				const ScriptInfo::MethodScriptElement* const method = it->Element();
				const std::string member = (method != nil) ? U8(method->GetFormattedName(fContext, kMethodElement)) : std::string();
				if (member.empty() || made.members.find(member) != made.members.end())
					continue;
				Member& one = made.members[member];
				one.what = Member::kMethod;
				one.method = MethodOf(method, element);
				made.order.push_back(member);
			}
			for (ScriptInfo::ChildProviderIterator it = element->Children(); it.current() != it.end(); ++it)
			{
				const ScriptInfo::ObjectScriptElement* const child = it->Element();
				if (child == nil || !child->HasCollection())
					continue;
				const std::string member = U8(child->GetCollectionInfo()->GetFormattedName(fContext, kPropertyElement));
				if (member.empty() || made.members.find(member) != made.members.end())
					continue;
				Member& one = made.members[member];
				one.what = Member::kCollection;
				one.id = child->GetScriptID();
				one.element = ClassName(child);
				// nil: under every parent the collection hangs from - the same method comes round once for each.
				for (ScriptInfo::CollectionMethodProviderIterator on = child->CollectionMethods(nil); on.current() != on.end(); ++on)
				{
					const ScriptInfo::MethodScriptElement* const method = on->Element();
					const std::string called = (method != nil) ? U8(method->GetFormattedName(fContext, kMethodElement)) : std::string();
					if (called.empty() || one.onCollection.find(called) != one.onCollection.end())
						continue;
					one.onCollection[called] = MethodOf(method, child);
					one.onCollectionOrder.push_back(called);
				}
				made.order.push_back(member);
			}
			// What the class is based on, nearest first (FindBaseObject - the chain Properties( kTrue ) takes the inherited
			// members from): the classes among its bases, by name. The cap guards against a loop nobody has seen.
			int32 depth = 0;
			for (const ScriptInfo::ObjectScriptElement* base = element->FindBaseObject(); base != nil && depth < 16; base = base->FindBaseObject(), ++depth)
			{
				const std::string its = base->HasSingular() ? ClassName(base) : std::string();
				if (!its.empty() && its != name)
					made.bases.push_back(its);
			}
			return &(dom.classes[name] = made);
		}

		bool DescribeClass(const std::string& name, Wire& answer)
		{
			std::string why;
			const Class* const table = ClassOf(name, why);
			if (table == nil)
				return Refuse(answer, why);
			answer = Wire();
			answer.kind = Wire::kRecord;
			for (const std::string& member : table->order)
			{
				const Member& one = table->members.find(member)->second;
				Wire entry = ListWire();
				if (one.what == Member::kProperty)
				{
					entry.items.push_back(TextWire("p"));
					entry.items.push_back(TextWire(one.writable ? "rw" : "ro"));
				}
				else if (one.what == Member::kMethod)
				{
					entry.items.push_back(TextWire("m"));
					for (const std::pair<std::string, ScriptID>& parameter : one.method.parameters)
						entry.items.push_back(TextWire(parameter.first));
				}
				else
				{
					entry.items.push_back(TextWire("c"));
					entry.items.push_back(TextWire(one.element));
					Wire methods;
					methods.kind = Wire::kRecord;
					for (const std::string& called : one.onCollectionOrder)
					{
						Wire parameters = ListWire();
						for (const std::pair<std::string, ScriptID>& parameter : one.onCollection.find(called)->second.parameters)
							parameters.items.push_back(TextWire(parameter.first));
						methods.names.push_back(called);
						methods.items.push_back(parameters);
					}
					entry.items.push_back(methods);
				}
				answer.names.push_back(member);
				answer.items.push_back(entry);
			}
			// Last, under a name no member can have: what the class is based on.
			if (!table->bases.empty())
			{
				Wire entry = ListWire();
				entry.items.push_back(TextWire("b"));
				for (const std::string& base : table->bases)
					entry.items.push_back(TextWire(base));
				answer.names.push_back("(bases)");
				answer.items.push_back(entry);
			}
			return true;
		}

		bool DescribeEnum(const std::string& name, Wire& answer)
		{
			List();
			const std::map<std::string, ScriptID>::const_iterator id = fDom->enumIds.find(name);
			const ScriptInfo::EnumScriptElement* const enumeration = (id != fDom->enumIds.end()) ? fInfo->FindEnum(id->second) : nil;
			if (enumeration == nil)
				return Refuse(answer, "the DOM has no enumeration called " + name);
			answer = Wire();
			answer.kind = Wire::kRecord;
			const ScriptInfo::EnumValueList& values = enumeration->GetValues();
			for (size_t n = 0; n < values.size(); ++n)
			{
				const std::string value = U8(values[n].GetFormattedName(fContext, kEnumValueElement));
				Wire one;
				one.kind = Wire::kEnum;
				one.i = static_cast<long long>(static_cast<uint32>(values[n].GetScriptID().Get()));
				one.text = name + "." + value;
				answer.names.push_back(value);
				answer.items.push_back(one);
			}
			return true;
		}

		// An object as it travels: its specifier, and its class by the name a script writes. tolerant - an object of a list
		// InDesign answered: one it gives no reference to travels as an object that is not there (its isValid false), and the
		// list with it (2026-11-22, D6 of the two-language run: one of app.panels' 71 has none, and every list of them was
		// refused in Python - ExtendScript's own loop stops at it).
		//  position: its place in the answer of a collection's objects (Items - NamedInCollection), -1 for any other answer.
		bool ObjectWire(IScript* object, Wire& out, std::string& why, bool tolerant = false, long long position = -1)
		{
			PMString specifier;
			const ErrorCode err = Utils<IScriptUtils>()->GenerateSpecifier(fContext, object, specifier, kFormDefault);
			const ScriptInfo::ObjectScriptElement* const element = object->GetObjectInfo(fContext);
			const std::string className = (element != nil) ? ClassName(element) : std::string();
			if (err == kSuccess && !gHolding)
			{
				const bool standing = FoundAgainOrAnother(object, className, specifier);
				PMString named;
				if (position >= 0 && fListing.collection != nullptr && NamedInCollection(object, className, specifier, standing, position, named))
					specifier = named;
			}
			std::string reference = (err == kSuccess) ? U8(specifier) : std::string();
			if (err != kSuccess)
			{
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				if (!gHolding)
				{
					if (tolerant)
					{
						out = Wire();
						out.kind = Wire::kObject;
						out.more = className;
						return true;
					}
					why = "InDesign gave no reference to an object (error " + std::to_string(static_cast<long long>(err)) + ")";
					return false;
				}
				// An object handed to a function for the length of its call needs none: it is held, and found by its
				// place among those held.
				reference = "(handed to the function: object " + std::to_string(gHeld.size() + 1) + ")";
			}
			if (gHolding)
			{
				object->AddRef();
				HeldObject held;
				held.reference = reference;
				held.object = object;
				gHeld.push_back(held);
			}
			out = Wire();
			out.kind = Wire::kObject;
			out.text = reference;
			out.more = className;
			return true;
		}

		// Whether a reference finds one object of the class again - and, given one, that it is that object (IScript::IsEqual:
		//  "Since you can have multiple proxy objects pointing at the same object we need this operator". Measured 2026-11-22,
		//  a probe: /pages-panel[-1] and /pages-panel[0] find a Pages panel of no name -
		//  false; /panel[@name="..."] finds the Pages panel - true).
		bool FoundAgain(const PMString& reference, const std::string& className, const IScript* same = nil)
		{
			ScriptList found;
			const ErrorCode err = Utils<IScriptUtils>()->ResolveSpecifier(fContext, reference, found);
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			if (err != kSuccess || found.size() != 1 || found[0] == nil)
				return false;
			const ScriptInfo::ObjectScriptElement* const itsClass = found[0]->GetObjectInfo(fContext);
			return itsClass != nil && ClassName(itsClass) == className && (same == nil || found[0]->IsEqual(same, fContext));
		}

		// A REFERENCE THAT IS FOUND AGAIN (2026-11-22, D5 and D6 of the two-language run): InDesign's default reference of some
		//  classes is not found again by InDesign itself - a BackgroundTask's /background-task[@id=N] (ExtendScript holds the
		//  same task as /background-task[0]: in Python its status, percentDone and waitForTask() all said "no longer there" while
		//  app.backgroundTasks listed it), the Pages panel's by its name. ExtendScript holds each object it was given; Python finds
		//  it again by its reference at every request. So a class's default is tried on an object of it until it is found again
		//  as one object of that class - then kept for the class; an object it does not find again is given the index form, or
		//  the name form, the first that is. A text element's reference is a range, found again as a Text - Retype - and is not
		//  tried. (Nothing found again: the default, as before.)
		//  THE OTHER FORM MUST FIND THE SAME OBJECT (2026-11-22, measured after the build): the Pages panel's index form,
		//  /pages-panel[-1], is found again as a PagesPanel - one of no name, ANOTHER object - and was taken (app.panels[1].name
		//  read ""); GenerateSpecifier's index form of a text element numbers it by its first character (story/word[9] for the
		//  second word). Answers whether the reference finds the object again: a text element's range does not (a Text).
		bool FoundAgainOrAnother(const IScript* object, const std::string& className, PMString& reference)
		{
			const std::string text = U8(reference);
			if (className.empty() || text.empty())
				return false;
			if (text[0] == '(')
				return className == "Text";
			// A NAME FORM WITH NO NAME IS NOT THE CLASS'S (2026-12-09 re-check, measured): app.panels holds panels of no name -
			//  four of 71 on 21.0.2, ExtendScript reads each with name "" - and their default, /panel[@name=""], finds none of them
			//  again; the class's default had been kept from the panels that have one, and Python read them as gone. Such a
			//  reference is neither trusted for the class nor kept: the other forms below, each checked to be the same object.
			const bool noName = text.find("[@name=\"\"]") != std::string::npos;
			static std::set<std::string> defaultFoundAgain;
			if (!noName && defaultFoundAgain.count(className) != 0)
				return true;
			if (!noName && FoundAgain(reference, className))
			{
				defaultFoundAgain.insert(className);
				return true;
			}
			const SpecifierForm others[] = { kFormIndex, kFormName };
			for (const SpecifierForm form : others)
			{
				PMString other;
				const ErrorCode err = Utils<IScriptUtils>()->GenerateSpecifier(fContext, object, other, form);
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				if (err == kSuccess && !other.IsEmpty() && FoundAgain(other, className, object))
				{
					reference = other;
					return true;
				}
			}
			return false;
		}

		// AN OBJECT OF A COLLECTION NAMED BY ITS PARENT AND ITS PLACE THERE (2026-11-22, D1 and D6 of the two-language run,
		//  measured - a probe): ExtendScript's toSpecifier()
		//  of story.lines[1] is /.../story[@id=259]/line[1] - the parent's reference and the element's index (paragraphs[1].
		//  lines[0]: .../paragraph[1]/line[0]; of a Text: (... to ...)/line[0]; lines[-1]: line[-1]) - found again as that
		//  Line; of app.panels[1], the Pages panel, /panel[1], found again as it. InDesign's own reference of a text element is
		//  its range, found again as a Text; the Pages panel's, /pages-panel[@name="..."], finds nothing. So a text element
		//  asked for by its index, and an object of a collection that its own reference does not find again, are named so: the
		//  parent's reference as the script holds it and AppendSpecifier with the index, name or id it was asked for by - all of
		//  them answered, its place among them - when that finds one object of its class that is it (a text element: the same
		//  range; any other: IScript::IsEqual). ExtendScript's getElements() answers a text element's range, and so does a list
		//  here: Retype finds a range again as the element it was answered as.
		bool NamedInCollection(const IScript* object, const std::string& className, const PMString& own, bool standing, long long position, PMString& named)
		{
			const std::string ownText = U8(own);
			const bool textElement = !ownText.empty() && ownText[0] == '(' && !className.empty() && className != "Text";
			if (textElement ? fListing.form != kFormIndex : standing)
				return false;
			const Wire* const parent = fListing.parent;
			if (parent == nullptr || parent->kind != Wire::kObject || className.empty())
				return false;
			for (const HeldObject& held : gHeld)
				if (held.reference == parent->text)
					return false;		// a held object's reference is no specifier
			const ScriptInfo::ObjectScriptElement* const info = fInfo->FindObject(fListing.collection->id);
			ScriptData key = fListing.key;
			if (fListing.form == kFormAll)
				key.SetInt32(static_cast<int32>(position) + fBase);
			const SpecifierForm form = (fListing.form == kFormAll) ? kFormIndex : fListing.form;
			PMString reference(Plain(parent->text));
			if (info == nil || Utils<IScriptUtils>()->AppendSpecifier(fContext, info, ScriptObject(key, fListing.collection->id, form), reference) != kSuccess
				|| reference.IsEmpty())
			{
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				return false;
			}
			ScriptList found;
			const ErrorCode err = Utils<IScriptUtils>()->ResolveSpecifier(fContext, reference, found);
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			if (err != kSuccess || found.size() != 1 || found[0] == nil)
				return false;
			const ScriptInfo::ObjectScriptElement* const itsClass = found[0]->GetObjectInfo(fContext);
			if (itsClass == nil || ClassName(itsClass) != className)
				return false;
			bool same = false;
			if (textElement)
			{
				PMString range;
				same = Utils<IScriptUtils>()->GenerateSpecifier(fContext, found[0], range, kFormDefault) == kSuccess && U8(range) == ownText;
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			}
			else
				same = found[0]->IsEqual(object, fContext);
			if (!same)
				return false;
			named = reference;
			return true;
		}


		// The one object a reference stands for now.
		bool Resolve(const Wire& wire, InterfacePtr<IScript>& out, std::string& why)
		{
			if (wire.kind != Wire::kObject)
			{
				why = "an object was expected";
				return false;
			}
			// An object InDesign handed the function it is calling back is the one it handed, while the call lasts
			// (KIDMCPDomRequest::Held) - the last handed first: a call inside a call has its own.
			for (size_t at = gHeld.size(); at-- > 0; )
			{
				if (gHeld[at].reference == wire.text)
				{
					gHeld[at].object->AddRef();
					out.reset(gHeld[at].object);
					return true;
				}
			}
			ScriptList found;
			const ErrorCode err = Utils<IScriptUtils>()->ResolveSpecifier(fContext, Plain(wire.text), found);
			if (err != kSuccess || found.size() != 1 || found[0] == nil)
			{
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				why = (err == kSuccess && found.size() > 1) ? "the reference stands for " + std::to_string(found.size()) + " objects, not for one: " + wire.text
															: "the object is no longer there: " + wire.text;
				return false;
			}
			out.reset(found[0].forget());
			Retype(wire, out);
			return true;
		}

		// A TEXT ELEMENT IS FOUND AGAIN AS ITSELF (2026-11-22, D1 of the two-language run): InDesign's own reference of a
		//  character, a word, a line, a paragraph, a text style range (GenerateSpecifier's default, ExtendScript's toSpecifier()
		//  too, for one it answered whole - getElements(), a method's value) is the range of its characters, and a range is
		//  found again as a Text - so what only the Character has (kesGlyphID) or the Line (kesHjViolation) was refused in
		//  Python, which finds an object again by its reference, where ExtendScript holds the object it was given. So the Text
		//  found again is told the class it was answered as - IScript::SetObjectType, IScript.h: "when supporting generic objects
		//  such as page items or text ... we allow the object to be told what type it is" - its range kept.
		//  NOT THE ELEMENT THAT HOLDS THE RANGE (2026-11-22, the re-check, measured - a probe):
		//  kesPutBack answers the text it put back as a TextStyleRange of exactly that text; found
		//  again as the first text style range in its range (text.textStyleRanges[0]) it was "dog.quick" for "quick", the whole
		//  "mekeep me" for "me" - ExtendScript's held TextStyleRange reads "me". SetObjectType keeps "me" (a Word, a Line, a
		//  Character the same: the reference unchanged).
		void Retype(const Wire& wire, InterfacePtr<IScript>& object)
		{
			if (wire.more.empty() || wire.more == "Text" || object == nil || wire.text.empty() || wire.text[0] != '(')
				return;
			const ScriptInfo::ObjectScriptElement* const itsClass = object->GetObjectInfo(fContext);
			if (itsClass == nil || ClassName(itsClass) != "Text")
				return;
			List();
			const std::map<std::string, ScriptID>::const_iterator id = fDom->classIds.find(wire.more);
			if (id != fDom->classIds.end())
				object->SetObjectType(id->second, fContext);
		}

		// The objects a reference stands for now: the one it names - or, a reference of every object of a collection (2026-11-22,
		//  D14 of the two-language run: everyItem() sends InDesign's own reference of them all, /.../story[@id=336]/character,
		//  found again in one go, where each object's own reference had been found again one by one - 3,250 of them for a read of
		//  a story's characters, 1.3 s and a low-memory purge that emptied every open document's undo history) - all of them.
		bool ResolveAll(const Wire& wire, ScriptList& out, std::string& why)
		{
			if (wire.kind != Wire::kObject)
			{
				why = "an object was expected";
				return false;
			}
			for (size_t at = gHeld.size(); at-- > 0; )
			{
				if (gHeld[at].reference == wire.text)
				{
					gHeld[at].object->AddRef();
					out.push_back(InterfacePtr<IScript>(gHeld[at].object));
					return true;
				}
			}
			ScriptList found;
			const ErrorCode err = Utils<IScriptUtils>()->ResolveSpecifier(fContext, Plain(wire.text), found);
			if (err != kSuccess || found.empty())
			{
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				why = "the object is no longer there: " + wire.text;
				return false;
			}
			if (found.size() == 1)
			{
				if (found[0] == nil)
				{
					why = "the object is no longer there: " + wire.text;
					return false;
				}
				InterfacePtr<IScript> one(found[0].forget());
				Retype(wire, one);
				out.push_back(one);
				return true;
			}
			for (size_t n = 0; n < found.size(); ++n)
				if (found[n] != nil)
					out.push_back(found[n]);
			return true;
		}

		// A NUMBER'S LAST DIGITS OF CONVERSION LEFT OUT (2026-12-16, a tryout: under units=mm a frame 10 mm wide read
		//  9.999999999999993 - InDesign keeps points and converts): one within 1e-12 of a number with at most six decimals is
		//  that number; one further from every such number (595.2755905511812, A4's width in points) is left as it is. By
		//  arithmetic, never through text (the C locale is the process's).
		static double Tidied(double v)
		{
			if (!std::isfinite(v) || std::fabs(v) >= 1e9)
				return v;
			const double near6 = std::round(v * 1e6) / 1e6;
			if (std::fabs(v - near6) > 1e-12 * std::max(1.0, std::fabs(v)))
				return v;
			return (near6 == 0.0) ? 0.0 : near6;
		}

		// A value of the DOM's as it travels. False and why for one a script cannot hold.
		bool ToWire(const ScriptData& value, Wire& out, std::string& why, int depth = 0)
		{
			out = Wire();
			switch (value.GetType())
			{
				case ScriptData::s_empty:
					return true;
				case ScriptData::s_boolean:
				{
					bool16 flag = kFalse;
					value.GetBoolean(&flag);
					out.kind = Wire::kBool;
					out.b = (flag != kFalse);
					return true;
				}
				case ScriptData::s_shortint:
				{
					int16 number = 0;
					value.GetInt16(&number);
					out.kind = Wire::kInt;
					out.i = number;
					return true;
				}
				case ScriptData::s_longint:
				{
					int32 number = 0;
					value.GetInt32(&number);
					out.kind = Wire::kInt;
					out.i = number;
					return true;
				}
				case ScriptData::s_longlongint:
				{
					int64 number = 0;
					value.GetInt64(&number);
					out.kind = Wire::kInt;
					out.i = static_cast<long long>(number);
					return true;
				}
				case ScriptData::s_double:
				{
					PMReal number(0.0);
					value.GetPMReal(&number);
					out.kind = Wire::kFloat;
					out.f = Tidied(::ToDouble(number));
					return true;
				}
				case ScriptData::s_unit:
				{
					// The number the DOM made for the script: converted already to the engine's units when the provider set it
					// (GetPMReal refuses this type).
					PMReal number(0.0);
					if (value.RetrieveUnit(&number) != kSuccess)
					{
						ErrorUtils::PMSetGlobalErrorCode(kSuccess);
						why = "InDesign answered a measurement that does not read";
						return false;
					}
					out.kind = Wire::kFloat;
					out.f = Tidied(::ToDouble(number));
					return true;
				}
				case ScriptData::s_string:
				{
					PMString text;
					value.GetPMString(text);
					out.kind = Wire::kText;
					out.text = TextOut(text);		// a lone surrogate as its own three bytes (TextOut says why)
					return true;
				}
				case ScriptData::s_enumeration:
				{
					ScriptID id;
					value.GetEnumeration(&id);
					out.kind = Wire::kEnum;
					out.i = static_cast<long long>(static_cast<uint32>(id.Get()));
					out.text = EnumeratorName(id);
					return true;
				}
				case ScriptData::s_date:
				{
					// The DOM's date is Windows' file time: it travels as microseconds since 1970 (kFileTimeAt1970), rounded down.
					uint64 date = 0;
					value.GetDate(&date);
					const long long ticks = static_cast<long long>(date) - kFileTimeAt1970;
					out.kind = Wire::kDate;
					out.i = ticks / kFileTimePerMicrosecond - ((ticks % kFileTimePerMicrosecond < 0) ? 1 : 0);
					return true;
				}
				case ScriptData::s_file:
				{
					IDFile file;
					if (value.GetFile(&file, fContext, kFalse) != kSuccess)
					{
						ErrorUtils::PMSetGlobalErrorCode(kSuccess);
						why = "InDesign answered a file that does not read";
						return false;
					}
					out.kind = Wire::kFile;
					out.text = U8(FileUtils::SysFileToPMString(file));
					return true;
				}
				case ScriptData::s_object:
				{
					InterfacePtr<IScript> object(value.QueryObject());
					return object == nil || ObjectWire(object, out, why, false, (depth == 0) ? 0 : -1);
				}
				case ScriptData::s_objectlist:
				{
					ScriptList objects;
					value.GetObjectList(objects);
					out.kind = Wire::kList;
					out.items.resize(objects.size());
					for (size_t n = 0; n < objects.size(); ++n)
						if (objects[n] != nil && !ObjectWire(objects[n], out.items[n], why, true, (depth == 0) ? static_cast<long long>(n) : -1))
							return false;
					return true;
				}
				case ScriptData::s_list:
				{
					ScriptListData values;
					value.GetList(values);
					if (depth >= kDeepest)
					{
						why = "InDesign answered a list nested deeper than 32 levels";
						return false;
					}
					out.kind = Wire::kList;
					out.items.resize(values.size());
					for (size_t n = 0; n < values.size(); ++n)
						if (!ToWire(values[n], out.items[n], why, depth + 1))
							return false;
					return true;
				}
				case ScriptData::s_record:
				{
					ScriptRecordData pairs;
					value.GetRecord(pairs);
					if (depth >= kDeepest)
					{
						why = "InDesign answered a record nested deeper than 32 levels";
						return false;
					}
					out.kind = Wire::kRecord;
					out.items.resize(pairs.size());
					// A VALUE OF `properties` IS NAMED BY ITS OWN PROPERTY'S TYPE (2026-11-17, the recheck): textDefaults.properties
					//  read position Capitalization.NORMAL and gridAlignment PreviewTypes.NONE - the record's enumerators went by the
					//  first enumeration listed, as a property read alone did before EnumeratorName. Its keys are the class's
					//  properties: each value is put into words expecting that property's declared type. A record inside it is no
					//  object's properties.
					const bool wasProperties = fPropertiesRecord;
					const bool byKey = wasProperties && fExpectedOf != nil;
					fPropertiesRecord = false;
					bool ok = true;
					for (size_t n = 0; n < pairs.size() && ok; ++n)
					{
						const std::string name = U8(fInfo->FindPropertyName(pairs[n].Key(), kPropertyElement));
						out.names.push_back(name.empty() ? "#" + std::to_string(static_cast<unsigned long long>(pairs[n].Key().Get())) : name);
						std::vector<const ScriptInfo::EnumScriptElement*> answers;
						const ScriptInfo::PropertyProviderPacket* const packet = byKey ? fExpectedOf->FindProperty(pairs[n].Key()) : nil;
						const bool own = (packet != nil && packet->Element() != nil);
						if (own)
						{
							answers.swap(fExpected);
							EnumsOf(packet->Element()->GetStorageType(fExpectedOf), 0);
						}
						ok = ToWire(pairs[n].Value(), out.items[n], why, depth + 1);
						if (own)
							fExpected.swap(answers);
					}
					fPropertiesRecord = wasProperties;
					return ok;
				}
				case ScriptData::s_function:
				{
					// A function of the script's own language, as it crossed: its number (KIDMCPDomRequest::Functions).
					// Another language's - a listener a script in ExtendScript gave - is nothing this script can call.
					InterfacePtr<IScriptCoreFunctor> function(value.QueryFunction());
					long long number = 0;
					if (function == nil || gReadFunction == nil || !gReadFunction(function, number))
					{
						why = "InDesign answered a function of another scripting language, which this script cannot hold";
						return false;
					}
					out.kind = Wire::kFunction;
					out.i = number;
					return true;
				}
				default:
					why = "InDesign answered a value of a kind a script cannot hold (a stream)";
					return false;
			}
		}

		// The ScriptID of a property by its name: the class's own when it has one so called, the DOM's otherwise.
		bool PropertyId(const Class* names, const std::string& name, ScriptID& out)
		{
			if (names != nil)
			{
				const std::map<std::string, Member>::const_iterator own = names->members.find(name);
				if (own != names->members.end() && own->second.what == Member::kProperty)
				{
					out = own->second.id;
					return true;
				}
			}
			out = fInfo->FindProperty(Plain(name), kPropertyElement);
			return out != kInvalidScriptID;
		}

		// A value a script handed over, as the DOM takes it. names: the class whose properties a record's names are.
		bool FromWire(const Wire& wire, const Class* names, ScriptData& out, std::string& why, int depth = 0)
		{
			switch (wire.kind)
			{
				case Wire::kNone:
					out = ScriptData();
					return true;
				case Wire::kBool:
					out.SetBoolean(wire.b ? kTrue : kFalse);
					return true;
				case Wire::kInt:
					if (wire.i >= -2147483647LL - 1 && wire.i <= 2147483647LL)
						out.SetInt32(static_cast<int32>(wire.i));
					else
						out.SetInt64(static_cast<int64>(wire.i));
					return true;
				case Wire::kFloat:
				case Wire::kUnit:
					// NOT INF, NOT NAN (2026-12-17, a crash test: float('inf') reached a property's setter as a number - and ScriptData::GetUnit
					//  lets Infinity through, which ended InDesign once before, 2026-12-13). No script of ExtendScript's hands either over as a
					//  length InDesign meant to take.
					if (!std::isfinite(wire.f))
					{
						why = std::string("the number is ") + (std::isnan(wire.f) ? "nan" : "infinite") + " - InDesign takes only finite numbers";
						return false;
					}
					out.SetPMReal(PMReal(wire.f));
					return true;
				case Wire::kText:
					out.SetPMString(FromScript(wire.text));
					return true;
				case Wire::kEnum:
					out.SetEnumeration(ScriptID(static_cast<uint32>(wire.i)));
					return true;
				case Wire::kDate:
					// Microseconds since 1970, as the DOM's file time. One before 1601, or past the year 9999, is no date of its.
					if (wire.i < -kFileTimeAt1970 / kFileTimePerMicrosecond || wire.i > 253402300799999999LL)
					{
						why = "a date between the years 1601 and 9999 was expected";
						return false;
					}
					out.SetDate(static_cast<uint64>(wire.i * kFileTimePerMicrosecond + kFileTimeAt1970));
					return true;
				case Wire::kFile:
				{
					IDFile file;
					FileUtils::PMStringToIDFile(Plain(wire.text), file);
					out.SetFile(file);
					return true;
				}
				case Wire::kObject:
				{
					InterfacePtr<IScript> object;
					if (!Resolve(wire, object, why))
						return false;
					out.SetObject(object);
					return true;
				}
				case Wire::kList:
				{
					if (depth >= kDeepest)
					{
						why = "a list nested deeper than 32 levels";
						return false;
					}
					ScriptListData values;
					for (const Wire& item : wire.items)
					{
						ScriptData one;
						if (!FromWire(item, nil, one, why, depth + 1))
							return false;
						values.push_back(one);
					}
					out.SetList(values);
					return true;
				}
				case Wire::kRecord:
				{
					if (depth >= kDeepest)
					{
						why = "a record nested deeper than 32 levels";
						return false;
					}
					ScriptRecordData pairs;
					for (size_t n = 0; n < wire.items.size(); ++n)
					{
						const std::string name = (n < wire.names.size()) ? wire.names[n] : std::string();
						ScriptID id;
						ScriptData one;
						if (!PropertyId(names, name, id))
						{
							// A value handed back as ExtendScript's are (KIDMCPDomRequest::Data's dropUnknownNames): the field is
							// lost, as ExtendScript loses it.
							if (fDropUnknownNames)
								continue;
							why = "InDesign has no property called " + name;
							return false;
						}
						// A type size in the type unit, as the DOM takes it (KIDMCPDomRequest::TypeUnits): properties = {...}, withProperties.
						const TypeKind type = TypeKindOf(name);
						if (type != kNotType)
						{
							Wire typed = wire.items[n];
							TypeIn(typed, type);
							if (!FromWire(typed, nil, one, why, depth + 1))
								return false;
						}
						else if (!FromWire(wire.items[n], nil, one, why, depth + 1))
							return false;
						pairs.push_back(ScriptIDValuePair(id, one));
					}
					out.SetRecord(pairs);
					return true;
				}
				case Wire::kFunction:
				{
					// A function of the script's, for InDesign to call later (an event's listener): what InDesign holds is
					// a functor - an object of the language's own, made by it from the number (KIDMCPDomRequest::Functions).
					InterfacePtr<IScriptCoreFunctor> function((gMakeFunction != nil) ? gMakeFunction(wire.i) : nil);
					if (function == nil)
					{
						why = "a function cannot be handed to InDesign by this language";
						return false;
					}
					out.SetFunction(function);
					return true;
				}
				default:
					why = "a refusal is no value";
					return false;
			}
		}

		// Where a collection is entered: a number (the engine's first index added; below zero as it is - from the end), a
		// name, or an object.
		bool Key(const Wire& wire, ScriptData& out, std::string& why)
		{
			if (wire.kind == Wire::kInt)
			{
				out.SetInt32(static_cast<int32>(wire.i < 0 ? wire.i : wire.i + fBase));
				return true;
			}
			if (wire.kind == Wire::kText || wire.kind == Wire::kObject)
				return FromWire(wire, nil, out, why);
			why = "a collection is entered by a number, a name or an object";
			return false;
		}

		// The object at one end of a range: the one of that number or name in the collection, or the object itself.
		bool End(IScript* parent, const Member& collection, const Wire& key, Wire& out)
		{
			if (key.kind == Wire::kObject)
			{
				out = key;
				return true;
			}
			ScriptData where;
			std::string why;
			Wire found;
			if (key.kind == Wire::kInt)
				Key(key, where, why);
			else if (key.kind == Wire::kText)
				where.SetPMString(FromScript(key.text));
			else
				return false;
			if (!Items(parent, collection, (key.kind == Wire::kInt) ? kFormIndex : kFormName, where, found) || found.items.size() != 1 || found.items[0].kind != Wire::kObject)
				return false;
			out = found.items[0];
			return true;
		}

		// One end of a text range as InDesign's own reference of it - its range. An end the script hands over as an object it holds
		// by its parent and its place (NamedInCollection: story/word[0]) is found again and asked for its own reference.
		// fromCollection: the end is the collection's own object (a number or a name) - only such an end says what the class's
		// references are. (An object handed over is not one: it may be of another class than the collection's - a table as an
		// end of characters - and its reference no range for that.)
		bool EndRange(IScript* parent, const Member& collection, const Wire& key, std::string& range, bool& fromCollection)
		{
			fromCollection = (key.kind != Wire::kObject);
			Wire end;
			if (!End(parent, collection, key, end))
				return false;
			range = end.text;
			if (fromCollection || range.empty() || range[0] == '(')
				return true;
			Utils<IScriptUtils> utils;
			ScriptList found;
			PMString own;
			const bool ok = utils->ResolveSpecifier(fContext, Plain(range), found) == kSuccess && found.size() == 1 && found[0] != nil
							&& utils->GenerateSpecifier(fContext, found[0].get(), own, kFormDefault) == kSuccess && !own.IsEmpty();
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			if (ok)
				range = U8(own);
			return ok;
		}

		// The ONE object a range of text is. A text object's own reference is itself a range - "(story/character[4] to
		// story/character[4])" - and the range from one such to another resolves to one object: the text from the first's
		// beginning to the last's end (measured 2026-11-14: its contents are the words between, as ExtendScript's
		// itemByRange gives them, where the collection's range form hands over every character apart - a hundred thousand
		// objects for a long story). False, with nothing said, when the ends are no text or it does not resolve so: the
		// caller then asks for the range of objects, which says what is wrong with it.
		bool TextBetween(IScript* parent, const Member& collection, const Wire& first, const Wire& last, Wire& answer)
		{
			// A class whose objects' references were once seen to be no ranges is not asked again: its ranges cost nothing more.
			if (fDom->plain.find(collection.element) != fDom->plain.end())
				return false;
			// AN END THE SCRIPT HOLDS IS NO WITNESS OF THE CLASS (2026-11-22, the second run of every suite in Python): Python holds
			//  story.words[0] by its parent and its place (story/word[0] - D1), and handed as an end of itemByRange that reference was
			//  read as the class's - characters were marked as no ranges, and every slice of characters afterwards came as a list of
			//  them (pythondom's text-slices). An end handed over is found again and asked for its own reference; the class is
			//  marked only by an end of its own collection.
			std::string from, to;
			bool fromCollection = false, ignored = false;
			if (!EndRange(parent, collection, first, from, fromCollection))
				return false;
			if (from.empty() || from[0] != '(')
			{
				if (fromCollection)
					fDom->plain.insert(collection.element);
				return false;
			}
			if (!EndRange(parent, collection, last, to, ignored) || to.empty() || to[0] != '(')
				return false;
			Utils<IScriptUtils> utils;
			PMString whole;
			if (utils->GenerateRangeSpecifier(fContext, Plain(from), Plain(to), whole) != kSuccess)
				whole = Plain("(" + from + " to " + to + ")");
			ScriptList found;
			std::string why;
			const bool one = utils->ResolveSpecifier(fContext, whole, found) == kSuccess && found.size() == 1 && found[0] != nil;
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			return one && ObjectWire(found[0].get(), answer, why);
		}

		// A method's arguments, each under its parameter's ID. names: the class a withProperties' names are properties of.
		bool Arguments(const Wire& record, const Method& method, const Class* names, IScriptRequestData* data, std::string& why)
		{
			if (record.kind != Wire::kRecord)
			{
				why = "a method's arguments come as a record, each by its parameter's name";
				return false;
			}
			// A DICT IN THE PLACE OF A PARAMETER THAT IS NOT withProperties (2026-12-16, a tryout: rectangles.add({...}) was refused
			//  "Invalid value for parameter 'layer'" - ExtendScript takes add({...}) so): handed to a method that has a withProperties,
			//  with none beside it, a record is that method's properties.
			bool hasWithProperties = false, givenWithProperties = false;
			for (size_t p = 0; p < method.parameters.size(); ++p)
				hasWithProperties = hasWithProperties || method.parameters[p].first == "withProperties";
			for (size_t p = 0; p < record.names.size(); ++p)
				givenWithProperties = givenWithProperties || record.names[p] == "withProperties";
			for (size_t n = 0; n < record.items.size(); ++n)
			{
				std::string name = (n < record.names.size()) ? record.names[n] : std::string();
				if (hasWithProperties && !givenWithProperties && name != "withProperties" && record.items[n].kind == Wire::kRecord)
				{
					name = "withProperties";
					givenWithProperties = true;
				}
				size_t at = 0;
				while (at < method.parameters.size() && method.parameters[at].first != name)
					++at;
				if (at == method.parameters.size())
				{
					why = "the method has no parameter called " + name;
					return false;
				}
				ScriptData value;
				if (!FromWire(record.items[n], names, value, why))
					return false;
				ScriptRecordData properties;
				if (name == "withProperties" && record.items[n].kind == Wire::kRecord && value.GetRecord(properties) == kSuccess)
				{
					// The properties a method that makes an object is to give it: each goes into the request under its OWN
					// ID, and the request says it carries them (IScriptRequestData.h: "Indicates whether a method that
					// creates an object includes data to initialize its properties") - so whoever makes the object has
					// them as it is made. Put under the parameter's one ID, the record is taken by nobody.
					if (data->InsertRequestData(properties) != kSuccess)
					{
						why = "InDesign did not take the properties";
						return false;
					}
					data->SetMethodWithProperties(kTrue);
					continue;
				}
				if (data->InsertRequestData(method.parameters[at].second, value) != kSuccess)
				{
					why = "InDesign did not take the argument " + name;
					return false;
				}
			}
			return true;
		}

		// What a request answered about target: the value, or InDesign's refusal - its code and its words - and the error
		// it left raised cleared.
		bool Answered(IScript* target, ErrorCode err, IScriptRequestData* data, Wire& answer)
		{
			ErrorCode said = kSuccess;
			PMString words;
			ScriptData value;
			// First what the request handler tells its client: IScriptError, on the request data's boss - "Used to pass
			// error info related to a scripting request from the script request handler back to the client". Then what
			// the provider answered for the target (a ScriptReturnData took a raised error over, and cleared it, when the
			// provider made it - ScriptReturnData.cpp).
			InterfacePtr<IScriptError> told(data, UseDefaultIID());
			if (told != nil && told->GetErrorCode() != kSuccess)
			{
				said = told->GetErrorCode();
				words = told->GetErrorString();
			}
			// One answer for a request of one thing; one for each property when several were set at once - the first
			// refusal among them is the request's.
			const uint32 answers = data->GetNumReturnData(target);
			for (uint32 n = 0; n < answers; ++n)
			{
				const ScriptReturnData returned = data->GetNthReturnData(target, n);
				if (returned.GetErrorCode() == kSuccess)
				{
					if (n == 0)
						value = returned.GetReturnValue();
					continue;
				}
				if (said == kSuccess)
					said = returned.GetErrorCode();
				if (words.IsEmpty())
					words = returned.GetErrorString();
				break;
			}
			// An error the request left raised and answered nobody is this request's too: left there, the request after
			// would be refused for it, and this one would have read as done.
			const ErrorCode raised = ErrorUtils::PMGetGlobalErrorCode();
			if (err != kSuccess || said != kSuccess || raised != kSuccess)
			{
				const ErrorCode code = (said != kSuccess) ? said : ((err != kSuccess) ? err : raised);
				if (words.IsEmpty())
					words = ErrorUtils::PMGetGlobalErrorString();		// a raised error's own words, when it was given any
				if (words.IsEmpty())
					words = ErrorUtils::PMGetErrorString(code);			// the code's, from the error string services
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				const std::string text = U8(words);
				answer = Wire::Error(static_cast<long long>(code), text.empty() ? std::string("InDesign refused the request") : text);
				return false;
			}
			std::string why;
			if (!ToWire(value, answer, why))
				return Refuse(answer, why);
			return true;
		}

		// One request made of SEVERAL objects at once - a property read or set, a method called - through the handler's
		// list forms: InDesign answers for each object, and a set or a call is one step of undo however many they are
		// (measured 2026-11-14: a label set on three frames this way was taken back whole by one undo, as ExtendScript's
		// everyItem().label = ... is; asked one by one it is three steps). a[1] is the list of the objects.
		// The answer of a get or a call is the list of what each object answered, in their order; a set answers nothing.
		bool Many(const std::string& op, const std::vector<Wire>& a, Wire& answer)
		{
			if (a[1].items.empty())
				return Refuse(answer, "no object was given");
			ScriptList targets;
			const Class* table = nil;
			const Member* member = nil;
			const ScriptInfo::ObjectScriptElement* firstClass = nil;		// whose declared type names the answer's enumerators
			std::string why, kind;
			// (2026-11-22, D14) Every object the wires stand for, first - everyItem()'s one reference stands for every object of
			//  its collection (ResolveAll) - and which wire each came from (its class name when InDesign gives the object none).
			ScriptList resolved;
			std::vector<size_t> fromWire;
			for (size_t w = 0; w < a[1].items.size(); ++w)
			{
				if (!ResolveAll(a[1].items[w], resolved, why))
					return Refuse(answer, why);
				fromWire.resize(resolved.size(), w);
			}
			const ScriptInfo::ObjectScriptElement* lastClass = nil;		// (a class's table looked up again only when it changes)
			for (size_t r = 0; r < resolved.size(); ++r)
			{
				const Wire& one = a[1].items[fromWire[r]];
				InterfacePtr<IScript> target(resolved[r]);
				// Each object's class is its own, as it is now; what is asked must be one thing of them all.
				const ScriptInfo::ObjectScriptElement* const itsClass = target->GetObjectInfo(fContext);
				if (firstClass == nil)
					firstClass = itsClass;
				if (member != nil && itsClass == lastClass && itsClass != nil)
				{
					targets.push_back(target);
					continue;
				}
				lastClass = itsClass;
				const std::string its = (itsClass != nil) ? ClassName(itsClass) : one.more;
				if (member == nil || its != kind)
				{
					const Class* const itsTable = ClassOf(its, why);
					if (itsTable == nil)
						return Refuse(answer, why);
					const std::map<std::string, Member>::const_iterator found = itsTable->members.find(a[2].text);
					if (found == itsTable->members.end())
						return Refuse(answer, its + " has no " + a[2].text);
					const Member& theirs = found->second;
					if (member == nil)
					{
						table = itsTable;
						member = &theirs;
					}
					else if (theirs.what != member->what || !(((theirs.what == Member::kMethod) ? theirs.method.id : theirs.id) == ((member->what == Member::kMethod) ? member->method.id : member->id)))
						return Refuse(answer, a[2].text + " of " + kind + " and of " + its + " are not one thing: ask them apart");
					kind = its;
				}
				targets.push_back(target);
			}


			InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
			if (data == nil)
				return Refuse(answer, "no request could be made");
			ErrorCode err = kFailure;
			bool valued = true;
			const TypeKind type = TypeKindOf(a[2].text);		// (a type size in the type unit - KIDMCPDomRequest::TypeUnits)
			if (op == "get" && a.size() == 3 && member->what == Member::kProperty)
			{
				const PointsWhileAsked points(fEngine, type == kTypeInUnits);
				err = fHandler->DoGetProperty(targets, member->id, data);
			}
			else if (op == "set" && a.size() == 4 && member->what == Member::kProperty)
			{
				// (A record of properties goes through SetProperties, which takes one object: the caller sets it on each.)
				ScriptData value;
				if (member->id == ScriptID(p_Properties))
					return Refuse(answer, "properties is set on one object at a time");
				Wire typed;
				const Wire* given = &a[3];
				if (type != kNotType)
				{
					typed = a[3];
					TypeIn(typed, type);
					given = &typed;
				}
				if (!FromWire(*given, table, value, why))
					return Refuse(answer, why);
				if (data->InsertRequestData(member->id, value) != kSuccess)
					return Refuse(answer, "InDesign did not take the value");
				err = fHandler->DoSetProperty(targets, member->id, data);
				fChanged = true;
				valued = false;
			}
			else if (op == "call" && a.size() == 4 && member->what == Member::kMethod)
			{
				if (!Arguments(a[3], member->method, table, data, why))
					return Refuse(answer, why.empty() ? "no request could be made" : why);
				err = fHandler->DoHandleMethod(targets, member->method.id, data);
				fChanged = true;
			}
			else
				return Refuse(answer, kind + "." + a[2].text + " is not asked of several objects with " + op);

			// As Answered reads one object's answer: what the handler told its client, then each object's own - the first
			// refusal among them is the request's - then an error left raised.
			ErrorCode said = kSuccess;
			PMString words;
			InterfacePtr<IScriptError> told(data, UseDefaultIID());
			if (told != nil && told->GetErrorCode() != kSuccess)
			{
				said = told->GetErrorCode();
				words = told->GetErrorString();
			}
			std::vector<ScriptData> values;
			for (size_t at = 0; at < targets.size() && said == kSuccess; ++at)
			{
				ScriptData value;
				const uint32 answers = data->GetNumReturnData(targets[at]);
				for (uint32 n = 0; n < answers; ++n)
				{
					const ScriptReturnData returned = data->GetNthReturnData(targets[at], n);
					if (returned.GetErrorCode() != kSuccess)
					{
						said = returned.GetErrorCode();
						words = returned.GetErrorString();
						break;
					}
					if (n == 0)
						value = returned.GetReturnValue();
				}
				values.push_back(value);
			}
			const ErrorCode raised = ErrorUtils::PMGetGlobalErrorCode();
			if (err != kSuccess || said != kSuccess || raised != kSuccess)
			{
				const ErrorCode code = (said != kSuccess) ? said : ((err != kSuccess) ? err : raised);
				if (words.IsEmpty())
					words = ErrorUtils::PMGetGlobalErrorString();
				if (words.IsEmpty())
					words = ErrorUtils::PMGetErrorString(code);
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				const std::string text = U8(words);
				answer = Wire::Error(static_cast<long long>(code), text.empty() ? std::string("InDesign refused the request") : text);
				return false;
			}
			answer = Wire();
			if (!valued)
				return true;
			const Expecting expecting(*this, firstClass, *member);
			answer = ListWire();
			for (const ScriptData& value : values)
			{
				Wire one;
				if (!ToWire(value, one, why))
					return Refuse(answer, why);
				answer.items.push_back(one);
			}
			if (type != kNotType)
				TypeOut(answer, type);
			return true;
		}

		// The collection's objects the form and the key choose, as a list: none for an empty collection asked for all.
		//  parentWire: the parent's reference as the script holds it - an object answered that its own reference does not find
		//  again (or a text element asked for by its index) is named by it and its place in the collection (NamedInCollection).
		bool Items(IScript* parent, const Member& collection, SpecifierForm form, const ScriptData& key, Wire& answer, const Wire* parentWire = nullptr)
		{
			InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
			if (data == nil)
				return Refuse(answer, "no request could be made");
			// A get of objects answers on the parent (IScriptRequestData.h).
			const ErrorCode err = fHandler->DoGetObject(parent, collection.id, form, key, data);
			if (form == kFormAll && err == kInvalidCollectionItemError)
			{
				ErrorUtils::PMSetGlobalErrorCode(kSuccess);
				answer = ListWire();
				return true;
			}
			Listing listing;
			if (parentWire != nullptr && (form == kFormAll || form == kFormIndex || form == kFormName || form == kFormUniqueID))
			{
				listing.parent = parentWire;
				listing.collection = &collection;
				listing.form = form;
				listing.key = key;
			}
			const Listing was = fListing;
			fListing = listing;
			const bool answered = Answered(parent, err, data, answer);
			fListing = was;
			if (!answered)
				return false;
			if (answer.kind != Wire::kList)
			{
				const Wire one = answer;
				answer = ListWire();
				if (one.kind == Wire::kObject)
					answer.items.push_back(one);
			}
			return true;
		}

		IScriptEngine* fEngine;
		const EngineContext fContext;
		int32 fBase;
		Dom* fDom;
		bool fChanged;
		InterfacePtr<IScriptRequestHandler> fHandler;
		InterfacePtr<IScriptInfoManager> fInfo;
		std::vector<const ScriptInfo::EnumScriptElement*> fExpected;	// while an answer is put into words: its type's enumerations (Expecting)
		const ScriptInfo::ObjectScriptElement*			fExpectedOf = nil;		// ...the class it was asked of
		bool											fPropertiesRecord = false;	// ...and that it is that class's `properties` record
		// While the objects of a collection are answered (Items): the parent's reference as the script holds it, the
		//  collection, and how its objects were asked for (NamedInCollection).
		struct Listing
		{
			const Wire*		parent = nullptr;
			const Member*	collection = nullptr;
			SpecifierForm	form = kFormAll;
			ScriptData		key;
		};
		Listing											fListing;
		bool											fDropUnknownNames = false;	// Data's dropUnknownNames, while it converts
	};
}

namespace
{
	// The engines the requests being handled are asked in, innermost last (a request can come inside another: an event's
	// listener called during it makes its own).
	// AND WHETHER THAT ENGINE RAN A SCRIPT OF ITS OWN WHEN THE REQUEST BEGAN (2026-11-22, the re-check): a script of ExtendScript's
	//  that the Python script runs in it (app.doScript of a text, no #targetengine) asks in the same engine, inside the Python
	//  script's request - its kesWatchCommand was named Python. Its engine is running a script then that it was not before.
	struct AskingOne
	{
		const IScriptEngine*	engine;
		bool					wasActive;
	};
	std::vector<AskingOne> gAsking;
	struct Asking
	{
		explicit Asking(const IScriptEngine* engine)
		{
			AskingOne one;
			one.engine = engine;
			one.wasActive = (engine != nil) && engine->IsScriptActive() != kFalse;
			gAsking.push_back(one);
		}
		~Asking() { gAsking.pop_back(); }
		Asking(const Asking&) = delete;
		Asking& operator=(const Asking&) = delete;
	};
}

bool KIDMCPDomRequest::AskedOf(const IScriptEngine* engine)
{
	return engine != nil && !gAsking.empty() && gAsking.back().engine == engine
		&& (engine->IsScriptActive() != kFalse) == gAsking.back().wasActive;
}

bool KIDMCPDomRequest::Handle(IScriptEngine* engine, const std::vector<KIDMCPWire>& arguments, KIDMCPWire& answer, bool& scheduled)
{
	const Asking asking(engine);
	scheduled = false;
	if (engine == nil)
	{
		answer = KIDMCPWire::Error(0, "the scripting DOM cannot be reached (no script engine)");
		return false;
	}
	// A step of undo begun or ended: no question of the DOM's, and not refused for an error left raised - "end" has to
	// end the step whatever stands (StepRequest reads the error itself).
	if (!arguments.empty() && arguments[0].kind == KIDMCPWire::kText && arguments[0].text == "step")
		return StepRequest(arguments, answer);
	// The request, its data and every object it resolved are gone when this returns: what the caller does next - the
	// commands InDesign scheduled, processed - finds nothing of them held.
	Request request(engine);
	std::string why;
	if (!request.Open(why))
	{
		answer = KIDMCPWire::Error(0, why);
		return false;
	}
	const bool done = request.Run(arguments, answer);
	scheduled = request.Changed();
	return done;
}

bool KIDMCPDomRequest::Value(IScriptEngine* engine, const ScriptData& value, KIDMCPWire& out, std::string& why)
{
	if (engine == nil)
	{
		why = "the scripting DOM cannot be reached (no script engine)";
		return false;
	}
	Request request(engine);
	return request.Open(why) && request.Value(value, out, why);
}

bool KIDMCPDomRequest::Data(IScriptEngine* engine, const KIDMCPWire& value, ScriptData& out, std::string& why, bool dropUnknownNames)
{
	if (engine == nil)
	{
		why = "the scripting DOM cannot be reached (no script engine)";
		return false;
	}
	Request request(engine);
	return request.Open(why) && request.Data(value, out, why, dropUnknownNames);
}

std::string KIDMCPDomRequest::OwnExtendScript(const std::string& name)
{
	const std::map<std::string, std::string>& scripts = OwnExtendScripts();
	const std::map<std::string, std::string>::const_iterator found = scripts.find(name);
	return (found != scripts.end()) ? found->second : std::string();
}

void KIDMCPDomRequest::Forget()
{
	gDoms.clear();
}

void KIDMCPDomRequest::Functions(MakeFunction make, ReadFunction read)
{
	gMakeFunction = make;
	gReadFunction = read;
}

size_t KIDMCPDomRequest::StepsTakenBack()
{
	return gStepsBack;
}

KIDMCPDomRequest::Held::Held() : fMark(gHeld.size())
{
}

KIDMCPDomRequest::Held::~Held()
{
	while (gHeld.size() > fMark)
	{
		gHeld.back().object->Release();
		gHeld.pop_back();
	}
}

bool KIDMCPDomRequest::Held::Value(IScriptEngine* engine, const ScriptData& value, KIDMCPWire& out, std::string& why)
{
	const bool outer = gHolding;
	gHolding = true;
	const bool made = KIDMCPDomRequest::Value(engine, value, out, why);
	gHolding = outer;
	return made;
}

KIDMCPDomRequest::Run::Run(bool oneStep) : fWasOneStep(gRunIsOneStep), fStepWasOpen(gStep != nil || gInnerStep != nil)
{
	// (A run inside a run that is one step - a function InDesign calls back while such a script runs - is inside that step.)
	gRunIsOneStep = oneStep || fWasOneStep;
}

KIDMCPDomRequest::Run::~Run()
{
	// A step this run opened and did not close: taken back (EndStep says when it could not - nobody is left to tell).
	if ((gStep != nil || gInnerStep != nil) && !fStepWasOpen)
		EndStep(false);
	gRunIsOneStep = fWasOneStep;
}

const char* KIDMCPDomRequest::AskedNow()
{
	return gDomAsked;
}

KIDMCPDomRequest::TypeUnits::TypeUnits(double pointsPerUnit) : fBefore(gTypePointsPer), fMark(gTypeConverted)
{
	gTypePointsPer = (std::isfinite(pointsPerUnit) && pointsPerUnit > 0.0) ? pointsPerUnit : 0.0;
}

KIDMCPDomRequest::TypeUnits::~TypeUnits()
{
	gTypePointsPer = fBefore;
}

size_t KIDMCPDomRequest::TypeUnits::Converted() const
{
	return gTypeConverted - fMark;
}
