//========================================================================================
//
//  KIDMCPVerify.h
//
//  Did the change I just made do what was asked - AND NOTHING ELSE?
//
//  THE QUESTION THIS EXISTS FOR (2026-08-26): a request carried out through MCP needs a way
//  to check the result - because an edit can land in the wrong place.
//
//  That second half is the whole design. A tool that shows what an object looks like NOW
//  answers the first half and misses the second entirely: if the wrong frame was edited, or a
//  PARAGRAPH STYLE was rewritten instead of one run being overridden, looking at the thing you
//  meant to change reports success. The failure hides exactly where nobody is looking.
//
//  SO THE COMPARISON IS THE WHOLE DOCUMENT, NOT THE SELECTION. "Nothing else changed" is only
//  worth saying if it was checked somewhere other than the place you were already watching. An
//  earlier draft of this scoped the snapshot to the selection and would have missed the very case
//  named above.
//
//  ***** WHO ANSWERS WHICH HALF (2026-12-20) *****
//
//      a call's own answer   WHAT IT TOUCHED - the objects its commands named and what its window saw made, written and
//                            deleted, each with the values read in front of the first command that named it and again
//                            after the script (TouchedReport, KIDMCPCallValues). The live document is read for those
//                            objects only: nothing whole is compared on a call. (From 2026-10-12; every value of every
//                            open document was read around each call as well from 2026-11-01 to 2026-12-20, and is now
//                            read only for a call that asks - observe=true, KIDMCPValuesTool.)
//      task_diff             "AND NOTHING ELSE" - the whole document against its task start, once, at the job's end
//                            (DiffAgainstMark), and by itself wherever a start would go uncompared (KIDMCPTaskGate).
//
//  ***** WHERE task_diff's "BEFORE" COMES FROM: THE DOCUMENT'S INX *****
//
//  SINCE 2026-10-12 (verify V2): every comparison here
//  reads two WHOLE-DOCUMENT INX exports (KIDMCPInxSnapshot - IINXManager::ExportINX into memory) parsed into models:
//  the state taken at the task start (KIDMCPInxCache's mark), and an export of the document now - which KIDMCPInxCache
//  keeps while two seals say nothing has happened since (KIDMCPCmdWatch::Generation, KIDMCPHistorySeal), so a start
//  taken right after a comparison exports nothing again. Undo/redo compare the same way around the step. (For one
//  evening, 2026-10-12, each call compared a "before" kept from the call before it against an "after" exported when
//  its script ended - 0.15 s on a small document, 8 s on fifty pages, a call.) The document itself is
//  never moved. Routes that are gone and are worth naming so that nobody rebuilds one:
//
//      a baseline TAKEN BY HAND (snapshot/diff)  - needed the caller to know IN ADVANCE that they
//                                                  would want to check, which is never the case;
//      REWIND (undo, read, redo)                 - moved the user's document twice per call;
//      an A/B PAIR of open documents (twodoc)    - a second whole document on screen;
//      a DATABASE CLONE per call (2026-09-02 to 2026-10-12) - IDataBase::Clone, which the programming guide
//                                                  says is not exposed to third parties; KIDMCP goes to Exchange.
//                                                  ONE clone
//                                                  is back, taken at the task start only, as the source Copy ...
//                                                  from Task Start brings task-start selves out of - gated by
//                                                  fingerprints (KIDMCPTaskSource.h).
//                                                  Nothing per call compares against it.
//
//  AND IT COSTS THE CALLER ALMOST NOTHING, because of an asymmetry worth stating plainly:
//
//      the export     - whole document, megabytes if need be - NEVER LEAVES THIS PROCESS
//      the answer     - what changed, and a count of what did not - is a few lines
//
//  ***** HOW THE DATA IS OBTAINED, AND WHY NOT FROM THE SCRIPTING DOM *****
//
//  Measured 2026-08-26, on this machine:
//
//      doc.exportFile(INDESIGN_MARKUP)               -> Error: the required parameter "to" is missing
//      doc.exportFile(INDESIGN_MARKUP, "<path>")     -> OK, 32,936 bytes ON DISK
//      "exportToStream" in doc                       -> false
//
//  => A SCRIPT CANNOT DO THIS WITHOUT WRITING A FILE. There is no stream form in the DOM, and `to`
//  is mandatory. The requirement here is the opposite - no data left on the local machine - so
//  this is C++-only territory: the export writes into an IPMStream made of memory.
//  Nothing touches disk. (It was the page-item snippet, ISnippetExport, until 2026-10-12.)
//
//  ***** WHAT THE SNIPPET KNOWS THAT THE DOM DOES NOT *****
//
//  One honest correction first: it is NOT true in general that IDML "writes only what is set".
//  A page item's element dumps a great many attributes at their defaults (measured: GradientFillStart,
//  GradientFillLength and dozens more). Where it IS true is the place that matters most here:
//
//      <CharacterStyleRange AppliedCharacterStyle="[No character style]">
//      <CharacterStyleRange AppliedCharacterStyle="[No character style]" PointSize="17.0079">
//
//  A STYLE RANGE CARRIES ITS OVERRIDES AND NOTHING ELSE. The DOM cannot tell you this: ask any
//  character for pointSize and you get an effective number, whether it was set or inherited. So
//  "is the style actually doing the work, or did a local override get left behind?" - the question
//  behind most of "did it come out as I asked" - is answerable here and awkward there.
//
//  AND THE REPEATED PREAMBLE IS NOT WASTE. Measured: three separate frame exports were 56%
//  identical, and that shared half is the STYLE, SWATCH, LAYER AND OBJECT-STYLE DEFINITIONS.
//  Exporting everything in one call writes it once, which is both smaller and semantically right -
//  it is one document state rather than N copies of it, and it is what catches a style definition
//  being edited when a single run was meant to be.
//
//  ***** THREE INSTRUMENTS, AND WHY THE THIRD IS NOT OPTIONAL *****
//
//  The structural diff (this file) and the command watcher (KIDMCPCmdWatch) share one blind spot:
//  NEITHER CAN SEE TEXT RE-FLOWING ONTO A LATER PAGE. Measured 2026-08-30: a page-1 edit showed up
//  as a change to the Story, and the line it pushed onto page 3 produced NOTHING - 170 objects, 169
//  unchanged, not one frame touched. Composition is not a command and no attribute records it. The
//  dirty watch around the script sees it (KIDMCPDirtyWatch::ScriptWindow - composing dirties the
//  frames it composed), and KIDMCPTouchedPages names those pages on every verified call. (Until
//  2026-10-12 the third instrument was an image comparison of those same pages - KIDMCPPixelRun,
//  weighed against the structure by KIDMCPCrossCheck - retired that day.)
//
//  ***** report AND raw *****
//
//  report HAS TO CHOOSE, because everything in the file is "present" whether or not it is
//  meaningful. It works from a curated allow-list and SAYS SO in its output. raw is the document's
//  INX itself (the page-item snippet until 2026-10-12) - and exists because a distillation that
//  cannot be checked against the original is just a claim.
//
//========================================================================================

#ifndef __KIDMCPVerify_h__
#define __KIDMCPVerify_h__

#include <map>
#include <set>
#include <string>
#include <vector>


class ICmdHistory;
class IDataBase;
class IDocument;
class UIDRef;

/** Compare the document against the copy taken before the change. MAIN THREAD ONLY - everything
	here reads the object model. */
namespace KIDMCPVerify
{
	/** Records how far the current verify has got, so that a throw can say where it happened.

		WHY THIS EXISTS, AND IT IS A MEASURED NEED (2026-09-01). A script that created a document
		and added two pages came back as, in its entirety:
		    Internal error handling tools/call
		Eight words, the same for every tool and every fault. Nothing else in the server knew any
		more either - the exchange ring recorded the call as "ok" (the crossing DID succeed; the
		error was the payload), the document really had been created, and the boundary had to be
		found by bisecting with live scripts one call at a time. Adding what() to the handler
		turned that into "invalid vector subscript" in one call; this turns it into WHERE.

		A BREADCRUMB, NOT A STACK. The last stage entered is enough to name a block of code, which
		is what a reader needs in order to open the right file - and it costs one string assignment
		per stage rather than a trace nobody reads when nothing goes wrong.

		MAIN THREAD ONLY, like everything else in this file: verify runs inside the crossing, and
		 the crossing is what makes it main-thread work. This is a plain file-static with no lock,
		 and that is a statement about who may call it, not an oversight (memory:
		 model-plugin-thread-safety).
		@param what IN a few words naming the stage, or nil to clear it.
	*/
	void NoteStage(const char* what);

	/** The stage last entered, or empty when nothing is running or it finished cleanly. */
	const std::string& Stage();

	/** WHERE THIS REQUEST'S TIME WENT (2026-10-13): "[i] this call took 34.1 s: script 1.2 s; task start: clone 3.3 s;
		..." - every stage NoteStage named since the request began (NoteStage(nil)), 50 ms and up, and what fell outside
		them. "" while the request is younger than fromMs: a call that is quick says nothing about its time. */
	std::string StageTimes(unsigned long long fromMs);

	/** What InDesign's own undo history says has happened, with no copy of any kind.

		THIS IS THE ONE THING HERE THAT COSTS NOTHING AND NEEDS NOTHING. ICmdHistory is already
		recording, for free, all the time, so "what just happened?" has an answer even about the
		user's own hand edits, which no copy was taken before.

		AND IT IS ONLY NAMES. ICmdHistory.h states plainly that it "hides single commands and
		command sequences": the step names are public, the before-state inside each command is not.
		So this says WHAT was done, in the same words as the Edit menu, and never what it did to.

		@param sinceCount IN a step count from earlier, or -1 for "just list the recent ones".
		@param out OUT the step names, newest first.
		@param document IN (2026-10-17) whose history: a document's name - part of it - or its number from 1, as
		       KIDMCPSnapshot::ChooseDocument takes it; empty = the front document, as before. WHY: a test that works
		       on two documents (another plug-in's undo following a write into another chapter) could read only the front one's,
		       and bringing the other forward to read it is itself a change of the very state being measured.
		@return true when the history could be read.
	*/
	bool History(int32 sinceCount, std::string& out, const std::string& document = std::string());

	// UndoStepCount() WAS PUBLISHED HERE AS "the cheap half of verify" AND IS GONE. Reading the
	// count is indeed free; the trouble is what it means. MEASURED 2026-08-26, through the MCP
	// client on a live document: INDESIGN DISCARDS UNDO HISTORY ON ITS OWN and by no fixed rule -
	// 6 steps became 3 after a one-line script, 7 became 1 on another run, while six changes inside a
	// SINGLE script all survived (put down to script boundaries until 2026-10-17; it is InDesign's
	// low-memory purge, which comes when memory runs short - KIDMCPPurgeWatch.h). So the difference between two readings is not
	// "what this script did", and a count that has fallen back onto a remembered value is not
	// "nothing happened". Both readings were being made, and both were wrong.
	// => Undo is still used where it is an ACTION with its own local arithmetic - Revert and Redo
	// check the step count before and after within one call - and that is sound, because it spans
	// one call rather than the gap between two.

	// (PageSetChanges and DiffAgainstClone stood here until 2026-10-12 - the comparison against a database clone
	//  taken before the script, and the page set read against it.)

	/** Compares the document against the TASK-START mark - the sum of everything since it.

		A DIFFERENT QUESTION FROM EVERY OTHER COMPARISON HERE. The rest answer "what did that
		script do?", because their "before" is the document's state at the start of one call. This one
		answers "is the document now what was asked for?", which spans a whole task: ten scripts,
		some of them wrong, some of them undone. A change made and then reversed shows as nothing;
		a change made five calls ago still shows.
		AND THE UNDO HISTORY CANNOT ANSWER IT. InDesign trims history on its own (its low-memory
		purge - KIDMCPPurgeWatch.h; measured: 6 steps became 3, 7 became 1), so there is no winding back to the
		start of a task - only a copy taken at that moment.

		THE BLAME COLUMN IS SILENT. The command watcher's record covers ONE call; this window is
		many, so the report is told not to claim a command backs its lines.

		THE TASK START IS AN INX STATE (KIDMCPInxCache::TakeMark, 2026-10-12): stories as word diffs, definitions WITH
		 their contents, layers, the stacking order and the page set are compared, as on every call.

		EVERY DOCUMENT'S (2026-12-18): with no document named, a block for each document holding a task start, in the
		 document list's order; with one named, its block alone; with none held, the active document's "none is held".

		@param out OUT the report, or why there was nothing to compare against.
		@return true when a comparison was made (for at least one document).
		(A `pixels` IN stood last until 2026-10-12 - also photograph the pages; it went with the images.)
	*/
	bool DiffAgainstMark(std::string& out, const std::string& document = std::string(), int parts = 7);

	/** One document's block of DiffAgainstMark, in three parts - looks, stories, everything else (KIDMCPTaskDiffSay.h).
		@param frontName IN the active document's name when it is not the one compared and no other block is said ("" otherwise).
		@param parts IN which parts (KIDMCPTaskDiffSay::kAskLooks | kAskStories | kAskElse; 7 is all three). Only all three
		count as "compared" for the gate (KIDMCPTaskGate::Compared) and are remembered for the next comparison's "since your last".
		@param standing IN KIDMCPPageWatch::Now's text when the caller has read it (several documents, one reading); nil: read here. */
	bool DiffOneAgainstMark(std::string& out, IDocument* subject, const std::string& frontName, int parts = 7,
							const std::string* standing = nullptr);

	/** (2026-12-20) How many lines the last DiffAgainstMark - or the last DiffOneAgainstMark called by itself - marked [!]:
		changed, and no call accounts for it - what the request did not ask for, as far as the comparison can tell. 0 when
		it compared nothing. */
	int32 LastDiffNotAsked();

	/** Whether the last TouchedReport listed nothing of the document in front: no object touched, made or deleted, none made
		and removed again, no setting changed - and the document not new in the call. */
	bool LastReportWasEmpty();

	/** (2026-11-05, the job undo - KIDMCPJobUndo) Whether the FRONT document is now as it was at the task start, by
		DiffAgainstMark's own comparison - the INX state held at the task start against an export now, and the page set - as a
		VERDICT, not the report: the undo's own answer already says what its steps changed. DiffModels' `differences` was made
		for exactly this question ("does the document now match the copy?").
		@param verdict OUT one sentence.
		@return 1 the same, 0 it differs, -1 it could not be compared (no task-start state held, the export failed). */
	int SameAsTaskStart(std::string& verdict);

	/** (2026-12-19, stage 2 Task 7) The same for the document named - in front or not (the job's take-back over every document
		of it, KIDMCPJobUndo::UndoAll). */
	int SameAsTaskStartIn(IDocument* subject, std::string& verdict);

	/** (2026-12-19, stage 2 Task 4 - KMCP > History: Go to Start Task's Show Where) What changed in a document since its task
		start, as the layout's objects that hold each change: task_diff's comparison (DiffModels - the same keys it reports), read
		as objects instead of words. Not a comparison of the AI's: nothing is marked compared (KIDMCPTaskGate::Compared) - it is
		the person's look before going back.
		@param changed OUT the page items whose own state changed, and the text frames of the stories whose text changed - UIDs.
		@param added OUT the page items made since - UIDs.
		@param gone OUT the objects deleted since (one for each deleted object, its own insides not counted).
		@param elsewhere OUT the changes no page item holds: definitions (styles, swatches), document settings, stories with no frame.
		@param why OUT why nothing was compared, when false.
		@return false when the document holds no task-start state or could not be read. Main thread. */
	bool ChangedSinceStart(IDocument* doc, std::vector<uint32>& changed, std::vector<uint32>& added, int& gone, int& elsewhere,
						   std::string& why);


	// SaveTaskStart(path) STOOD HERE FOR ONE MORNING (2026-09-03) - writing the task-start copy
	//  to disk. Measured three ways and removed: the copy has no IDocFileHandler, the raw
	//  kSaveACopyCmdBoss answers 0xE0C ("cannot save a copy of unknown document"), and handing
	//  the copy to the InDesignMarkup exporter crashed InDesign. A clone is a database, not a
	//  document with a name; nothing that writes a document accepts it. Record:

	/** Undoes for real and leaves it undone - the repair, once a diff has shown damage.

		WHY THIS IS HERE WHEN A SCRIPT CAN UNDO TOO: it checks the step on top before it acts (expect, below) and
		 photographs what the step changes (the next paragraph) - a script's doc.undo() does neither.
		UNTIL 2026-10-13 THIS SAID "app.undo() FAILS EVERY TIME from a script, because the script asking is itself the
		 top of the undo stack". The failure was real (90371, "cannot undo the last command") and the reason was wrong:
		 app.undo() works on the APPLICATION's own history - changes to its defaults - and that is empty almost always.
		 Measured through run_extendscript: with a text default set by script, app.undo() took that back and left the
		 front document's newest step alone, and doc.undo() undid the document's step, in a call of its own and inside
		 the script that made it.

		AND IT SAYS WHAT THE UNDO DID TO THE DOCUMENT, not only what was undone: the state is
		 photographed the instant before the step, because the step throws it onto the other stack
		 and that is the last moment "before" can be read.

		@param expect IN the step name the caller believes is on top, or empty to skip the check.
		       PASS IT. Between seeing a diff and deciding to undo it, the user may have typed a
		       word, and undoing their work instead of yours is the one unrecoverable mistake here.
		@param document IN (2026-12-19) whose - part of a document's name or its number, as History takes it: stepped where it
		       stands, not brought forward. Empty: the front document.
	*/
	bool Revert(int32 steps, const std::string& expect, std::string& out, bool allOrNothing = false, const std::string& document = std::string());

	/** (2026-12-20) The same, expect one part of a name for each step from the top - verify's expect given as a list. */
	bool Revert(int32 steps, const std::vector<std::string>& expect, std::string& out, bool allOrNothing = false, const std::string& document = std::string());

	/** Puts back what undo took away.

		WHY THIS IS NOT A LUXURY, MEASURED IN ONE SESSION (2026-08-30): it was wanted FOUR times.
		After undoing something in order to look at it, there was NO WAY FORWARD from here - the
		state had to be restored by writing eight lines of ExtendScript that walk the Edit menu by
		index, knowledge that exists in a memory note and in no description this server publishes.
		A tool that can only go backwards makes every look-and-put-back into a one-way trip.

		THE REDO STACK IS THE FRAGILE ONE. Any change after an undo discards it - including one
		character typed by the person at the keyboard while the caller was deciding - so the refusal
		here explains that rather than simply reporting "nothing to redo".

		@param expect IN the step name the caller believes is on top of the REDO stack, or empty to
		       skip the check. Pass it, for the same reason as undo.
		@param document IN whose, as Revert's.
	*/
	bool Redo(int32 steps, const std::string& expect, std::string& out, bool allOrNothing = false, const std::string& document = std::string());

	/** (2026-12-20) The same, expect one part of a name for each step from the top. */
	bool Redo(int32 steps, const std::vector<std::string>& expect, std::string& out, bool allOrNothing = false, const std::string& document = std::string());

	/** The redo steps of target that stand: ICmdHistory's count while InDesign says it can redo, 0 once it says it cannot.
		A NEW STEP DROPS THE REDO SIDE, AND InDesign GOES ON COUNTING IT (2026-12-20, suite jobundo live: redo-lost-said):
		three steps undone, a new change by a script, and GetRedoStepCount read 3 with their names - through 8 s of waiting
		and through CmdUtils::ProcessScheduledCmds - until the scripting DOM was next asked for a property; CanRedo said no
		from the start, and yes for a redo side that stood. The read of every value around each call asked the DOM, so the
		count had settled by a call's end until calls were no longer read around: the job's ledger then held three steps
		to redo that InDesign refused, and verify action=history listed them as waiting.
		Inside a trial's step the count is given as it is: an open step may say no for a redo side that stands.
		-1 when history is nil. Main thread. */
	int32 RedoStepsStanding(ICmdHistory* history, const UIDRef& target);

	/** What the front document holds now, as an inventory (2026-10-12 - an allow-list of elements with every attribute,
		about forty thousand characters for a four-page document, until then): each page's items with label, id, place and
		fill; the stories; the styles, swatches and layers somebody made. action="raw" has every attribute.
		@param out OUT the inventory, or why there is none.
	*/
	bool Report(std::string& out);

	/** (2026-12-20, an evaluation: "verify action=report reads only the front document") The same of the document named - part of
		its name or its number from 1, as History takes it; empty: the front one. */
	bool Report(std::string& out, const std::string& document);

	/** WHICH PLUG-INS' DATA THE FRONT DOCUMENT RECORDS (2026-10-31; proposal a7 of another plug-in's 10-28 run: what a script cannot see,
		and verify's other readings do not show, as they read the DOM): its content manager's list (IContentMgr, what InDesign's own
		"missing plug-ins" alert is made from) - each with its id, name, version, company and whether it is missing here.
		@param out OUT the list, or why there is none. */
	bool Plugins(std::string& out);

	/** What a call TOUCHED in the front document (2026-10-12 - only the report of what was touched; the per-call
		before/after comparison went that evening, and task_diff keeps the whole job's): the
		objects the commands named, what the script's window saw created and deleted - each with its kind, label, id,
		page and the commands that named it - the document's own bookkeeping as one count, the top undo step, and the
		other documents the commands named. No export, no copy: the command record, the window's lives and the live
		document.
		@param watchMark IN KIDMCPCmdWatch::Mark() taken before the script.
		@param newDocument IN the front document was created or opened in this call - its objects are listed as new and
		       it is counted, not compared (the documents' own events are the caller's - KIDMCPDocWatch::Since).
		@param out OUT the report: what was touched, a line an object (the counts are the answer's head line - KIDMCPCallSummary).
		@param objectPages OUT (optional) the ordinals of the pages the listed objects stand on - for the page list's
		       "no touched object on them" (KIDMCPTouchedPages::Describe).
		@param openedDocument IN the front document was OPENED in this call (newDocument is false for it - nothing in it
		       is the script's or a new document's own): listed as any other, under a line that says so (2026-10-13).
		@param elsewhere OUT (optional, 2026-12-21) with no front document, what the call did in each document its commands named,
		       a section a document as under a front one ("in \"x\" (not in front):") - "" when they named none.
		@return false when there is no front document, with `out` saying why. */
	bool TouchedReport(size_t watchMark, bool newDocument, std::string& out, std::set<int>* objectPages = nil,
					   bool openedDocument = false, bool keepsItsStep = true,	// keepsItsStep: false for a trial (its step is undone)
					   std::string* elsewhere = nil);

	/** "touched, nothing read as changed" AGAINST THE ANSWER'S OWN "ALSO CHANGED" (2026-11-06, proposal 1 of 2026-11-03):
		kesAddContent and an InCopy export changed a story's link, lockState and storyTitle - values the touched report
		does not read (no INX of them) - and the report said "touched, nothing read as changed: Story ..." above the ALSO
		CHANGED block that listed those very changes. Whether that block (KIDMCPValuesTool's, its objects as "Story 261")
		names an object the last TouchedReport put on its "nothing read as changed" line. */
	bool UnchangedNamedIn(const std::string& alsoChanged);
	/** WHAT A FOLDED LINE SAID OF ONE OF ITS MEMBERS (2026-12-18, an evaluation): "touched  20 x Rectangle labels "B0" .. "B19""
		with the fill under it names neither the id nor the label of B7 - and ALSO CHANGED (KIDMCPValuesTool's UnsaidLines),
		finding an object by those, said B2 .. B18 again one by one. The member's own values lines, as the last TouchedReport
		printed them under a folded line; "" when it folded no such member. */
	std::string FoldedSaid(IDataBase* db, uint32 uid);
	/** The head that line has. */
	extern const char* const kNothingReadAsChanged;

	/** What the call means to change (run_extendscript's expect, 2026-10-13): labels, names, ids or Selves, a trailing *
		matching the beginning. The next TouchedReport consumes it and puts first what changed that is not on the list,
		and what on the list nothing touched - or, all of it met and nothing else changed, has the head line say "expect ok". */
	void SetExpected(const std::vector<std::string>& tokens);

	/** A page as the report names it - "p.iv" (its label, sections counted) or "master A-Master" - or "". */
	std::string PageName(IDataBase* db, uint32 page);

	/** A page as a person reads it - "p.iv" (its label: sections exist) or "master A-Master" - and its ordinal, 1-based in
		the document, or 0 for a master page. PageName's words, for a caller that holds the document already. */
	std::string PageWords(IDocument* doc, IDataBase* db, UID page, int32& ordinal);

	/** What an INX length attribute's change is in units - " pt (3 mm -> 5 mm)" - or "" for an attribute that is no
		length the table knows (task_diff's own rule, element by element: a bleed is a ruler length, a style's
		"...Offset" a text space). `was` or `now` empty for one that came or went. KIDMCPDocSettings speaks it too. */
	std::string LengthNote(const std::string& element, const std::string& name, const std::string& was,
						   const std::string& now, IDocument* doc);

	/** An object as the touched report names it - 'Swatch u104 "Brand"', 'Section u188 "Sec"' - or its class and UID
		when it is no kind the report names (2026-10-13: "EVERY page may have changed" named a class and never the object). */
	std::string ObjectWords(IDataBase* db, uint32 uid);

	/** (2026-11-23) What an object is in the touched report's words alone - "Rectangle", "TextFrame", "Page" - for capture's
		page check (canvas_step's @kind lines); "" for one the report does not name. */
	std::string KindWords(IDataBase* db, uint32 uid);

	/** What the script's window saw born and die (KIDMCPDirtyWatch::ScriptWindow::Created / Deleted / BornAndGone),
		and what it saw written on no page (DirtiedOffPage - an edited style is there and nowhere else), handed to the
		next TouchedReport and consumed by it.
		@param db IN the database those UIDs are in - nil when the window watched nothing.
		@param complete IN false when the window's life record overflowed. */
	void SetScriptLives(const std::map<uint32, uint32>& created, const std::map<uint32, uint32>& deleted,
						const std::set<uint32>& bornAndGone, const std::map<uint32, uint32>& dirtiedOffPage,
						IDataBase* db, bool complete);

	/** The same of ONE OTHER document the window watched (KIDMCPDirtyWatch::ScriptWindow::Others, 2026-12-20) - called after
		SetScriptLives, once a document; spent by the same TouchedReport. */
	void SetOtherLives(IDataBase* db, const std::map<uint32, uint32>& created, const std::map<uint32, uint32>& deleted,
					   const std::set<uint32>& bornAndGone, const std::map<uint32, uint32>& written, bool complete);

	/** The snippet XML itself, entire. TENS OF KILOBYTES.

		@param maxBytes IN a ceiling; what is cut is said so in the text rather than silently
		       dropped, because a truncation nobody mentions is indistinguishable from an object
		       that ends there.
	*/
	bool Raw(int maxBytes, std::string& out);

	/** Whether a diff names the COMMAND behind each line - "<- Apply Text Attribute (0x232)".

		WHOSE QUESTION THIS ANSWERS, AND WHY IT IS OFF BY DEFAULT (2026-08-30):
		it helps somebody developing a plug-in, and somewhere that only wants
		InDesign driven it is not wanted. The ClassID is the bridge from "this changed" to
		"call this from C++", which is worth a great deal to somebody writing a plug-in and is
		noise to everybody else.
		Another reason - this plug-in is going to Adobe Exchange - holds as well.
		 Either way the default stays OFF on the second half of the argument, which
		 still holds: printed and not wanted, it hides the lines that matter (measured - one added
		 frame carried EIGHT command names); wanted and not printed, it is one assignment away, and
		 verify action="touched" reports the same records in full.

		IT IS A SETTING, NOT AN ARGUMENT, because the answer is a property of the MACHINE rather
		than of the call: a plug-in developer wants it every time, and nobody else ever does.
		MAIN THREAD ONLY, like everything else here. It is read while a diff is being written.
	*/
	void SetShowBlame(bool on);
	bool ShowBlame();

	/** Called at shutdown. (It threw the undo/redo photograph away until 2026-10-12; the kept states are
		KIDMCPInxCache's now and go with their documents.) */
	void Clear();

	// (SnapshotModel - one document as an in-memory snippet, parsed - stood here until 2026-10-12, for the clone route.
	//  KIDMCPInxCache and KIDMCPInxSnapshot are the one export route now.)
}

#endif // __KIDMCPVerify_h__
