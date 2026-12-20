//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - the job since the task start, taken back and put back whole (2026-11-05).
//
//  WHAT IT IS FOR: a job of many calls - scripts and tools - goes back when the person does not like it. AUTO_UNDO was measured
//   to lose work on redo, so the undo may be several steps, as long as the KMCP menu, or a call, puts the document back to
//   before the job - and redo brings it forward again, whole.
//  THREE PARTS:
//   1. WHILE A JOB IS OPEN (a task start taken - Start Task Now, or app.kesTaskStart() - until task_diff action=done or the
//      next task start), run_extendscript runs each call as ONE undo step named "KMCP" (RunScriptParams::kUndoEntireScript):
//      a call is all or nothing, and the person's Edit menu says "Undo KMCP". Outside a job nothing changes.
//   2. THE LEDGERS (KIDMCPJobLedger) mirror each task-start document's undo history above its task start, read at every tool
//      call's begin and end (HandleToolsCall's BetweenScope) and around the menu's own undo: what came inside a call is this
//      server's, what came between calls the person's - or, after a call answered off the main thread (click_widget,
//      send_input) with nobody's hand on the machine since, still this server's.
//   3. UNDO TO TASK START / REDO TO TASK END: ICmdHistory through KIDMCPVerify::Revert / Redo (which name the top step and say
//      what the steps changed), then whether the document is as at the task start (KIDMCPVerify::SameAsTaskStart). Steps not
//      made through KIDMCP, a purge that cut into the job, or a history that could not be followed are said first, and the
//      undo waits for a yes (the menu's dialog, verify's include_person=true).
//  MAIN THREAD ONLY, except AnsweredOffMain. One job at a time - OVER EVERY DOCUMENT WHOSE TASK START WAS TAKEN WHILE IT WAS
//   OPEN (2026-12-18: one task start per document, KIDMCPTaskSource), each with a ledger of its own. Undo to Task Start and
//   Redo to Task End step the front document's, as InDesign's undo does; the answer names the job's other documents left.
//  THE JOB'S DOCUMENTS ARE FOUND BY THEIR DATABASES, never followed after they close: Forget is called at the close
//   (KIDMCPDocWatch), so a later document at the same address is never taken for one.
//
//========================================================================================

#ifndef __KIDMCPJobUndo_h__
#define __KIDMCPJobUndo_h__

#include <string>

class IDataBase;
class IDocument;

namespace KIDMCPJobUndo
{
	/** The undo step's name while a job is open: "KMCP" (2026-11-05 - as short as the menu bar's column). A job given a name
		(app.kesTaskStart(name), 2026-11-24) has its steps called "KMCP: <name>" instead - StepNameFor. */
	extern const char* const kStepName;

	/** A task start was taken for doc (KIDMCPVerify::MarkTaskStart): while a job is open, doc's ledger begins (again) and the
		job's other documents keep theirs; otherwise a new job opens and the previous one's ledgers go. A non-empty jobName
		becomes the job's.
		@param jobName IN the name the script gave the job (app.kesTaskStart(name)) - "" for none, and for the menu's. Line ends
		       and tabs become spaces, the ends are trimmed, and 60 characters are kept. */
	void TaskStarted(IDocument* doc, const std::string& jobName = std::string());

	/** (2026-11-24) The name run_extendscript and run_python give the call's undo step while a job is open, kept as the running
		call's (CallStepName): "KMCP: <the job's name>", or "KMCP" for a job with none. A SCRIPT THAT TAKES THE TASK START
		ITSELF begins a new job inside its own call, whose step is opened before the script runs - and an open step is not
		renamed (the only way to reach it, ICommandProcessor::GetCurrentCommandSequence, is marked for internal use): its name
		is read off the script's text when it is written there as text (app.kesTaskStart('Fix captions'), or
		undoName='Fix captions'), and a name held in a variable names the calls after it only. Main thread.
		AND THE CALL'S OWN NAME (2026-12-16): callName (run_python's undo_name), or else the first indesign.undo_step('...')
		 the script writes as text - or the undoName= of its app.doScript(function, ...) - goes after it: "KMCP: <name>", or
		 "KMCP: <the job's name> - <name>". */
	std::string StepNameFor(const std::string& script, const std::string& callName = std::string(), const std::string& requestName = std::string());

	/** (2026-12-20) A step name StepNameFor gave - the request's name cut at 60 characters, the first change at 40 - as it read
		before the cut; "" for a name it did not cut, or never gave. verify's undo and redo match expect against both. Main thread. */
	std::string UncutStepName(const std::string& shown);

	/** (2026-12-19, task starts stage 3 part 4) A new request whose starts are taken where it writes: the ledgers of the documents
		whose starts it let go are let go with them - the job a later undo job=true takes back is this request's - and the job
		line explains itself once more. requestName in StepNameFor: the job's name while no document has joined it yet. */
	void RequestBegins(const std::vector<IDataBase*>& released);

	/** The step name StepNameFor gave the running (or the last) call - what an undo of that step expects on top. */
	std::string CallStepName();

	/** The open job's step name as its later calls will carry it: "KMCP: <name>", or "" when the job has no name (or none is held). */
	std::string NamedStep();

	/** task_diff action=done (every task start let go): later calls do not join the job. The ledgers stay - Undo to Task
		Start still works. */
	void TaskDone();

	/** A document is closing (KIDMCPDocWatch): its ledger goes, and the job with its last document. */
	void Forget(IDataBase* closing);

	/** Fresh values. */
	void Shutdown();

	/** Whether run_extendscript runs this script as one step "KMCP": a job is open - or the script itself takes the task start
		(app.kesTaskStart() in a job's first script: the job begins inside this very call). */
	bool JobOpenFor(const std::string& script);

	/** (2026-11-09) For the life of the object, run_extendscript is running a script as the job's one step "KMCP" (when `on`). A
		task start taken in it puts no mark in the undo history (KIDMCPVerify::MarkTaskStart): the mark would be a part of the
		call's step - never seen by its name, and in a call that did nothing else a step that undoes nothing, counted as the
		job's first (the jobundo suite: app.kesTaskStart() alone in a call left "JOB: 1 undo step(s) above the task start").
		Main thread. Nested, the outer state comes back at the end. */
	class JobStep
	{
	public:
		explicit JobStep(bool on);
		~JobStep();
	private:
		bool fWas;
		JobStep(const JobStep&);
		JobStep& operator=(const JobStep&);
	};

	/** Whether a script is running as the job's step now (JobStep). */
	bool InJobStep();

	/** A tool call reaches the main thread / ends there (HandleToolsCall's BetweenScope). */
	void CallBegins();
	void CallEnds();

	/** A call was answered without the main thread - a press of it may land after its answer. Any thread. */
	void AnsweredOffMain();

	/** Whether the front document is one of the job's and has steps above its task start to undo / job steps undone to redo. */
	bool CanUndo();
	bool CanRedo();

	/** (2026-12-18, stage 2 decision 3) The job's calls standing above db's task start - the KMCP steps of this plug-in's calls on
		its undo side, the person's own steps not counted - read before a start moves past them (KIDMCPVerify::MarkTaskStart).
		@return 0 when db holds no part of the job, -1 when its history could not be followed. Main thread. */
	int JobStepsIn(IDataBase* db);

	/** What Undo to Task Start (undo) or Redo to Task End would do, in English, and whether a person must say yes first:
		steps not made through KIDMCP, a purge that cut into the job, a history that could not be followed.
		@return true when the caller must ask first. */
	bool Plan(bool undo, std::string& text);

	/** Undo to Task Start. Refused (nothing done) when Plan asks for a yes and includePerson is false.
		@param out OUT what was undone, what the steps changed, and whether the document is now as at the task start. */
	bool Undo(bool includePerson, std::string& out);

	/** (2026-12-19, stage 2 Task 4) Undo to Task Start for a named document, which must be the one in front (an undo steps the
		front document) - Undo is UndoIn on the front one; KMCP > History: Go to Start Task's way back for a start the AI took.
		@param alsoBack OUT the job's other documents the same undo took back, as names with their steps ("\"b.indd\" (1 step(s))")
		       - "" when it took back none. A call that changed several documents is one step in each, and undone in each. */
	bool UndoIn(IDocument* doc, bool includePerson, std::string& out, std::string& alsoBack);

	/** (2026-12-19, stage 2 decision 8) The job taken back over EVERY document of it - the plan, one line each, open or closed, as
		KMCP > History: Take Back the Job (N documents)... and verify action=undo job=true documents=all show it:
		  "ch1.indd" open - undo to its task start (12 step(s))
		  "ch2.indd" closed at 12:45:50 - cannot be taken back (saved and closed in the job)
		  "ch3.indd" open - cannot be taken back all the way (InDesign let 3 step(s) go, low memory) - left as it stands
		One that cannot be taken back names its copy at the task start when Save a Copy at Each Task Start made one.
		@param list OUT the lines, each ending in a line break.
		@param documents OUT how many documents they name.
		@param ask OUT steps not the job's own (the person's, or a history that could not be followed) are among those taken back.
		@return the open documents it takes back. Main thread. */
	int PlanAll(std::string& list, int& documents, bool& ask);

	/** ... and done: each open document of the job undone to its task start, in front or not - a step one call left in several
		is undone with the first of them where it is on top in the others too, and said once. One undo cannot take all the way is
		left as it stands. Refused while steps not the job's own are among them, unless includePerson (a person's press is).
		@param out OUT the answer: each document as it is now, by task_diff's comparison; what was not taken back, and why.
		@return true when every one it took back is as at its task start. Main thread. */
	bool UndoAll(bool includePerson, std::string& out, IDocument* only = nil);

	/** (2026-12-20) verify action=undo / redo job=true document=: ONE named document's part of the job. The undo takes it back
		to its own task start in front or not - the one in front as Undo does, another as UndoAll takes each (only: that one,
		the rest of the job left as it stands). The redo steps the document in front, and says so of another. */
	bool UndoOf(IDocument* doc, bool includePerson, std::string& out);
	bool RedoOf(IDocument* doc, std::string& out);

	/** (2026-12-19, stage 2 Task 4) The job's steps above doc's task start - what KMCP > History: Go to Start Task names and asks
		about. @param theirs OUT how many of them were not made through KIDMCP (the person's own). @param trimmed OUT the job's
		oldest steps a low-memory purge dropped. @param uncertain OUT the history changed in a way that could not be followed.
		@return the steps; 0 when doc holds no part of the job, or none above its start. Main thread. */
	int StepsAbove(IDocument* doc, int& theirs, int& trimmed, bool& uncertain);

	/** (2026-12-19) The job's name - the request's (request="..."), or app.kesTaskStart(name)'s; "" for none. */
	std::string JobName();

	/** (2026-12-19, stage 2 Task 5 - decision 7) What the person took back of the job since the AI last heard - the menu's
		History: Go to Start Task (either path), Edit > Undo or the History panel over the job's own steps: one line a document,
		"[!] THE PERSON TOOK YOUR WORK BACK: ...", joined by line breaks; "" for none.
		@param consume IN true: said now - at the head of a call's answer (KIDMCPTaskGate::TakeNotes), main thread; false: ping's
			   read, from any thread - it stays until a call has said it. */
	std::string TookBackLine(bool consume);

	/** (2026-12-19) The job documents' histories read now, outside a call - what the person did since is noted (TookBackLine).
		Main thread: the menu's own undo calls it, so ping says it before the next call. */
	void SyncNow();

	/** Redo to Task End: the steps below the task start that were undone first, then the job's. */
	bool Redo(std::string& out);

	/** (2026-11-14) A script of run_python's failed inside a job: the one step its call left - what it changed before the
		error - is taken back by one undo (KIDMCPVerify::Revert, the step's name checked first), so a call is all or
		nothing as run_extendscript's is. WHY AN UNDO AND NOT INDESIGN'S OWN ROLLBACK: InDesign takes back the REQUEST
		that failed (IScriptRunner.h, the entire-script mode) - a script in ExtendScript runs inside one request, doScript,
		and goes back whole; a Python script is run by its runner directly, and its error is no request's. A step of this
		plug-in's own around the call would be taken back too, but InDesign refuses a save inside one (measured that day),
		which a job's call may do now. The undone step waits on the redo side until the next change, as after any undo.
		No undo is made on a guess: only when the call left exactly one step, no low-memory purge cut the job's history
		while it ran (the step could then not be told from the ones before it), the call changed one document of the job
		alone (2026-12-18 - one undo of a step that changed two took both back, which the other's ledger does not follow),
		and that document is in front.
		@param mayUndo IN false when a document was made, opened, closed or saved during the call: an undo does not take
		       that back, so none is made.
		@param why OUT for kNotTaken, why.
		@return what became of the call's step. Call it before CallNote(false), which then gives the job's line alone. */
	enum Taken
	{
		kTakenBack,		///< the one step the call left was undone
		kNothingLeft,	///< the script failed before it left any step: nothing of the job's document was changed
		kNotTaken		///< what the script did before the error stands (why)
	};
	Taken TakeBackFailedCall(bool mayUndo, std::string& why);

	/** run_extendscript's job lines, after its script ran ("" outside a job). Reads this call's step first. The job's line
		goes out when it has news, a line a document: its first, and when what it counts differs from what it said last.
		@param scriptFailed IN the script ended in an error - inside a job its whole call was taken back.
		@param nothingRan IN (with scriptFailed) no command ran and no setting was touched: the verify block says "NOTHING
			   CHANGED", and nothing is said here of a call taken back. */
	std::string CallNote(bool scriptFailed, bool nothingRan = false);

	/** task_diff's job lines, one a document ("" with no job). */
	std::string Summary();
}

#endif // __KIDMCPJobUndo_h__

// End, KIDMCPJobUndo.h.
