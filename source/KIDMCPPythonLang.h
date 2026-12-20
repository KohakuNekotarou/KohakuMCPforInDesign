//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - Python, one of InDesign's scripting languages (2026-11-13).
//
//  A LANGUAGE OF ITS OWN. kKIDMCPPythonMgrBoss (KIDMCP.fr) is a script manager, as ExtendScript's and UXP's are: InDesign
//   lists it among its languages and asks its runner about every file of the Scripts panel. So a .py in the panel's folders
//   stands there beside the .jsx files and is run by a double click or a keyboard shortcut - as Python, with nothing of
//   another language around it. InDesign's own app.doScript refuses a file of a language it has no name for (measured
//   2026-11-13), so a script of another language runs a Python script through this plug-in's own door, app.kesDoPython
//   (2026-11-15 - RunForScript below): app.doScript's arguments but the language.
//
//  THE INTERPRETER is KIDMCPPython's: the CPython in the folder "KohakuMCPforInDesign-python" beside the .pln, started by the
//   first script that runs. Before that nothing of Python is loaded, and without the folder the plug-in is whole - a script
//   is then refused in words.
//
//  WHAT A RUN IS. A file of the Scripts panel runs as a program of its own (names of its own, gone at its end; an error
//   in InDesign's script error alert, with the line). A script of run_python runs among the names the runs before it
//   left, and its error goes back to the caller, never to an alert.
//   Every run is a script run as InDesign's own runners run one: announced by the run-script signals at its start and its
//   end (the boss carries the signal manager they are sent through), handed its arguments from the run's request - the
//   script reads them as the list arguments - and answered in that request: the value as its return data, a failure's
//   number and words in its IScriptError.
//
//  THE DOOR TO THE DOM. When the interpreter starts, _kidmcp_host._dom is made KIDMCPDomRequest's request - asked in
//   ExtendScript's context, so that the names are ExtendScript's (KIDMCPPythonLang.cpp, AskDom) - the module "indesign"
//   is installed (the DOM by ExtendScript's names - source/python/indesign.py) and app and the enumerations are put among
//   Python's built-in names, behind Python's own. A door that does not open leaves the script not run, in words, and is
//   tried again at the next script.
//
//========================================================================================
#ifndef __KIDMCPPythonLang_h__
#define __KIDMCPPythonLang_h__

#include "KIDMCPPython.h"
#include "ScriptData.h"			// ScriptList - Objects

#include <string>

class IScriptRequestData;
class ScriptData;

namespace KIDMCPPythonLang
{
	// The folder the carried CPython is looked for in: "KohakuMCPforInDesign-python" beside this plug-in's .pln.
	std::wstring Folder();

	// What a run through the language's runner gave.
	struct Ran
	{
		bool					ran = false;		// false: Python did not run the script at all, and why says it
		bool					missing = false;	// ... because the carried CPython could not be started (no folder, a broken one) or its door to InDesign did not open
		std::string				why;
		KIDMCPPython::Outcome	out;
		size_t					stepsBack = 0;		// steps of undo the script opened itself (indesign.undo_step) that were taken back: their block raised
	};

	// Run a script for a caller that reads the answer itself (run_python): through the language's runner, so InDesign sees
	// a script running, and with no alert. The main thread only. The script's names stay for the next call.
	// arguments: a list the script reads as arguments, or nullptr (it then reads an empty list) - handed the way InDesign
	// hands any script its arguments, in the run's request.
	// step: not empty - the whole script is ONE step of undo of that name (the runner's entire-script mode, as
	// run_extendscript's call inside a job is). Not all or nothing here: what a script did before it failed stands, as
	// that one step (measured 2026-11-14 - InDesign takes back the request that failed, and a Python error is no
	// request's). The caller takes that step back: run_python's, by one undo - KIDMCPJobUndo::TakeBackFailedCall.
	// fresh (2026-11-15): the script runs as a program of its own - names of its own, gone when it ends, as a .py of the
	// Scripts panel runs: it meets none of the names earlier calls left and leaves none. WHY: the kept names are ONE
	// namespace for every client of this InDesign - a script that wrote type = 'text' at its top broke type(x) for every
	// call after it, anybody's - and a script meant for the Scripts panel could pass here on a name an earlier call left.
	// asText (2026-11-30 - run_python text=true: three harnesses each kept a reader that took
	// repr() off the value, and one sent it as base64 to keep a path's backslashes single): the value as text - a str as it is,
	// anything else as indesign.es_str spells it (ExtendScript's String()) - not its repr().
	// label: what a traceback calls the script - "<label N>", N counting every RunText (the command log's line: "input").
	Ran RunText(const std::string& utf8, const ScriptData* arguments = nullptr, const std::string& step = std::string(), bool fresh = false,
				bool asText = false, const std::string& label = "run_python");
	Ran RunFile(const std::string& utf8Path, const ScriptData* arguments = nullptr, const std::string& step = std::string(), bool fresh = false,
				bool asText = false);

	// The objects a Python expression gives - one, a collection or a list of them - among the names run_python's scripts
	// left: the values tool's target with python=true, as KIDMCPRunScript::Objects is its target in ExtendScript. A bare
	// number is the front document's page item of that id, else its story. False and why: an expression that fails, or
	// gives no object of InDesign's. The main thread only.
	bool Objects(const std::string& expression, ScriptList& out, std::string& why);

	// app.kesDoPython (2026-11-15): a script of another language runs a Python script, as app.doScript runs one of
	// InDesign's own languages. request: the caller's request (a File is read in its context). script: the script's text
	// (a string) or its file. arguments: nullptr, a list, or one value (handed as a list of one). undoMode: one of
	// RunScriptParams' modes (en_UndoScriptRequest ...). The script is a program of its own - its names are gone at its
	// end - and no alert is raised. value / hasValue: what its last expression gave, as a value of the DOM's (a number, a
	// list, an object) where it can be one, as its repr() where it cannot; hasValue false for None or no expression.
	// Returns InDesign's error code (0: it ran and did not fail); why then says it - Python's own last line, the
	// script's line.
	// AS INSIDE A FUNCTION INDESIGN CALLS BACK: the caller is in the middle of a request - of an event, when the caller
	//  is an event's listener - so while the script runs no idle task is run and a command the script scheduled (a
	//  document's close) waits for the caller's request to end.
	// REFUSED WHILE A PYTHON SCRIPT IS RUNNING (Python runs one script at a time): Python -> app.doScript ->
	//  app.kesDoPython is told so.
	int RunForScript(IScriptRequestData* request, const ScriptData& script, const ScriptData* arguments, unsigned long undoMode,
					 const std::string& undoName, ScriptData& value, bool& hasValue, std::string& why);

	// (2026-11-22, D11 of the two-language run) While one lives, the next function this language's runner is asked to call
	// (InvokeFunction) is called for its VALUE - kesTrial's call of a Python script's function (KIDMCPTrial.cpp): what the
	// function returns goes back in the request as a value of the DOM's, as ExtendScript's RunScriptInEngine gives a
	// function's value (a dict's field of no property's name lost, as ExtendScript loses it), not as its repr(); and its
	// failure goes back in the request's IScriptError, with its code - not kept for a later answer as an event listener's is:
	// the caller is waiting for it. Only that call: a function it calls back in its turn is called as any other.
	struct CalledForValue
	{
		CalledForValue();
		~CalledForValue();
		CalledForValue(const CalledForValue&) = delete;
		CalledForValue& operator=(const CalledForValue&) = delete;
	};

	// A FUNCTION OF A SCRIPT'S IS A VALUE INDESIGN TAKES (an event's listener - doc.addEventListener('afterSave', f)):
	//  it is kept by the module "indesign" for as long as Python runs, and InDesign calls it back through the runner's
	//  InvokeFunction whenever the event happens - a person's doing, another script's, this script's own request.
	//  What such functions said where nobody was reading - the traceback of one that raised, what one printed while no
	//  script ran - goes to the command log in the scripts-only edition (KIDMCPLog::AddOutput).

	// units= OF run_python AND read_python (2026-12-15 - a fresh session worked millimetres out into points by hand): the
	//  unit a script's numbers are in - app.scriptPreferences.measurementUnit - for one call. Set on the engine a Python
	//  script's requests are asked in (ExtendScript's default one - AskDom says why), and put back as it stood when the
	//  holder goes, whatever the script set meanwhile: the next call, and a person's own script in that engine, find it as
	//  it was. kInvalidClass sets nothing. The main thread only.
	//  UnitNamed: pt mm cm in pica q h px - false, and why, for another name or for a unit this InDesign has not installed
	//  (Q and H are an InDesign with Japanese features' only: measured 2026-12-15 on English 21.6.1, a script given Q read
	//  and wrote points, and said so only as measurementUnit POINTS).
	bool UnitNamed(const std::string& name, ClassID& unit, std::string& why);
	class ScriptUnits
	{
	public:
		explicit ScriptUnits(const ClassID& unit);
		~ScriptUnits();
		ScriptUnits(const ScriptUnits&) = delete;
		ScriptUnits& operator=(const ScriptUnits&) = delete;
	private:
		ClassID	fBefore;
		bool	fSet;
	};

	// WHAT A SCRIPT LEFT app.scriptPreferences.measurementUnit AT (2026-12-20; a report of 2026-12-18: a script set CICEROS,
	//  failed, and the next call's numbers were ciceros with no word of it). Read in front of the script, and after it - after
	//  ScriptUnits put its own back. A script that FAILED or was a TRIAL: put back as it stood (what such a call did to the
	//  documents is taken back too), and said. One that ran: left as the script set it - a session that sets its unit once
	//  and works in it is not broken - and said, once, in the call that changed it. The main thread only.
	class ScriptUnitsWatch
	{
	public:
		ScriptUnitsWatch();
		ScriptUnitsWatch(const ScriptUnitsWatch&) = delete;
		ScriptUnitsWatch& operator=(const ScriptUnitsWatch&) = delete;
		/** @param kept IN the script ran and its work stays. @return "" when the unit stands as it stood, else the line. */
		std::string Note(bool kept);
	private:
		ClassID	fBefore;
		bool	fRead;
	};

	// Asks the running Python script to stop (any thread); a second request insists - KIDMCPPython::RequestStop.
	void RequestStop();

	// InDesign is ending.
	void Shutdown();
}

#endif // __KIDMCPPythonLang_h__
