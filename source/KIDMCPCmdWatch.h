//========================================================================================
//
//  KIDMCPCmdWatch.h
//
//  Which OBJECTS a change touched - the one question neither the undo history nor the
//  snippet can answer.
//
//  WHY THIS EXISTS, AND WHY IT IS THE THIRD ATTEMPT AT THE SAME QUESTION. verify can already
//  say WHAT changed, in two different ways, and neither of them can say what was TOUCHED:
//
//      ICmdHistory      - names and a count, and its own header says it "hides single commands
//                         and command sequences". "Apply Paragraph Style" - to what? It cannot say.
//      the snippet diff - exact, attribute by attribute, but it is a comparison of two states.
//                         It sees consequences, and it costs a whole-document export to get them.
//
//  A command knows both. ICommand::GetName says what it is and ICommand::GetItemList() says which
//  objects it operates on, and ICommandInterceptor is handed every command before it runs.
//
//  AND ONE FACT MAKES THAT COMPLETE RATHER THAN APPROXIMATE (2026-08-26): every change to the model
//  must go through a command. That is not a guess; undo/redo only works because it is true. So a
//  record taken here is not a sample of what happened, it is ALL of what happened.
//
//  AND IT IS IMPOSSIBLE FROM UXP, which is the point of this whole plug-in. A script is a
//  CLIENT of the command processor; it cannot stand in front of it. Nothing in the scripting DOM
//  reports "a command is about to run, and here is what it will touch".
//
//  ***** WHAT THIS COSTS, AND THE THREE RULES THAT KEEP IT FROM COSTING MORE *****
//
//  ICommandInterceptor.h says, in as many words: "Use with extreme caution from third-party
//  client code." It is right. This sits on the path of EVERY command in the application, it is
//  allowed to CANCEL them, and there is not one example of its use anywhere in the SDK - the
//  header, the id, and the two lines in ICommandProcessor that install it are all there is.
//
//  So:
//
//    1. IT NEVER RETURNS ANYTHING BUT kCmdHandled FOR A COMMAND IT REFUSES, and refuses two only: in the MCP edition
//       since 2026-12-15, a text another program copied, pasted inside a call that came through the door
//       (KIDMCPPasteGuard.h); in both editions since 2026-12-16, a save inside a trial's or a read's step
//       (KIDMCPTrial::RefusesSave). Guards, not the record's: every other command gets kCmdNotHandled - not on
//       error, not when full, not when disabled.
//       The one thing worse than a missing record is a command that did not run.
//    2. EVERY CALLBACK IS WRAPPED IN try/catch. An exception thrown out of here would travel up
//       through InDesign's own command processing, which is not a place that expects one.
//    3. RECORDING IS OFF UNTIL ASKED - AND THE INTERCEPTOR ITSELF IS NOT. Those are two costs,
//       not one, and only the first is a tax: the recorder copies an item list, a class name and a
//       ring entry per command, while the resident half - which documents a call's OWN work
//       touched - is one comparison per command outside that work, from a callback that was going
//       to run anyway. They shared a switch until 2026-08-31.
//       (The resident half also noticed somebody ELSE editing a document - the staleness guard of
//        the A/B pair. Nothing read it after that pair went on 2026-09-02; it went on 2026-10-12.)
//
//  AND THE HOT PATH DOES AS LITTLE AS POSSIBLE. Names are stored UNTRANSLATED (a PMString copy)
//  and translated only when somebody reads the report - translation is a table lookup per string,
//  and a single user action can fire hundreds of commands. The item list is copied but capped.
//
//  ***** WHAT IT IS NOT (YET) *****
//
//  Stage one: observe, count, and report honestly - including how much it saw, so that the
//  "firehose" worry can be answered with a number instead of an opinion. It does not resolve UIDs
//  to names or filter out the bookkeeping. It DOES place objects on pages now - at first sight,
//  for the pixel instrument (Sighting::fPlacedWhenSeen). It no longer reads command SEQUENCES:
//  that call is internal (ICommandProcessor.h) and went on 2026-10-12 - see Touch in the .cpp.
//
//========================================================================================

#ifndef __KIDMCPCmdWatch_h__
#define __KIDMCPCmdWatch_h__

#include <map>
#include <string>
#include <vector>

class IDataBase;

/** Watches the command processor. RESIDENT, but RECORDING is off by default; see the header
	comment's rule 3 for why those are two different things.
*/
#include "UIDRef.h"

class IScript;

namespace KIDMCPCmdWatch
{
	/** Puts the interceptor in place. Called once from KIDMCPStartupShutdown::Startup, on the main
		thread, and safe to call again - a second call finds it already installed and does nothing.

		NOT AN ERROR TO FAIL. If the command processor cannot be reached there is nothing this
		plug-in can do about it, and everything here degrades to "saw nothing", which every reader
		already has to handle. Startup does not get to refuse to start over it.

		WHY START() DOES NOT DO THIS: the resident half has to be in place before ANY call's own
		work begins, armed recorder or not - every call is asked which documents it touched.
		(The reason given here until 2026-10-12 was the staleness guard - "did somebody other than
		us change this document" - which went that day; see the header comment's rule 3.)
	*/
	void Install();

	/** Starts RECORDING, and drops whatever was recorded before. Safe to call when already
		recording.

		@param out OUT what state it is in now.
		@return true when it is recording afterwards.
	*/
	bool Start(std::string& out);

	/** While true, Start() does NOT drop what was recorded: a task start is held, and task_diff reads the record from
		the task start's mark, across every call of the job (2026-10-13, a job of five scripts). Until then each call's
		Start() emptied it, and a task_diff over two calls or more said "the record was restarted" and listed every change
		of the earlier calls as "not found in the record" - on every job it exists for.
		Set by KIDMCPTaskSource when a task start is taken, cleared when it is let go. The record still runs only while a
		 call does: a change made by hand between the calls is in no record, which is what makes it tell from the job's.
		The ring (40,000 commands) still rotates the oldest out; a window that begins in what was rotated out is still
		 told so by Evidence. */
	void KeepAcrossCalls(bool keep);

	/** Records page items a call's dirty window saw WRITTEN that no command of the call named (KIDMCPDirtyWatch::
		ScriptWindow::Written), under a mark of their own - "no command (written in the window)" (2026-10-13). A group's
		command names none of its items: O1 and G1 put into G2 were changed by the call, and task_diff said "[?] changed,
		and no command of a KIDMCP call named it - changed by hand" about G1. Page items only (IGeometry, on a spread,
		not a page, a spread or a spread layer): a definition is compared by its name, never joined by UID. Only while
		recording; dated at the call's last command, so no later call's window holds it. */
	void NoteWritten(IDataBase* db, const std::map<uint32, uint32>& written);

	/** Stops recording. The interceptor STAYS INSTALLED (its resident half never stops) and the
		records are KEPT, so that a caller can stop the tax and still read what was collected. Use
		Clear to drop them.
	*/
	bool Stop(std::string& out);

	/** What has been touched since recording began.

		@param maxRows IN how many commands to print. The count of what was NOT printed is always
		       said, because a truncation nobody mentions reads as a complete answer.
	*/
	bool Report(int32 maxRows, std::string& out);

	/** Drops the records and the counters, leaving the watch in whatever state it is in. */
	void Clear();

	/** Deinstalls if installed. Called at shutdown: leaving a pointer to a released object in
		InDesign's command processor is the one failure here that could outlive the plug-in.
		THE ONLY PLACE THAT DEINSTALLS, now that Install() is the only place that installs.
	*/
	void Shutdown();

	/** true while RECORDING.

		IT USED TO MEAN "installed", AND THE RENAME OF ITS MEANING IS LOAD-BEARING. AutoWatch in
		KIDMCPMcp.cpp asks this to decide whether somebody else already armed the recorder, and
		leaves it alone if so. Had this kept answering "installed" once the interceptor became
		resident, AutoWatch would have believed a recorder was running on every single call, armed
		nothing, and verify's blame column would have gone quietly empty.
	*/
	bool IsRunning();

	// ***** THE HALF THAT IS FOR OTHER MODULES, NOT FOR A READER *****
	//
	// WHY verify NEEDS THIS AND CANNOT WORK IT OUT. A snippet diff says an object's PointSize
	// went from 17.0079 to 21.2598. It cannot say WHICH COMMAND did that, because the before and
	// after states of a file have no author in them. The command processor knows the author and
	// never the value - GetItemList names the objects, and the value lives inside a data interface
	// whose type differs per command, so there is no generic way to read it from here.
	//
	// => NEITHER ONE IS A DESCRIPTION SOMEBODY COULD REPRODUCE. Together they are: "the point size
	// of story u100 became 21.2598, and it was kUserApplyAttrCmdBoss (0x232) that did it" is a
	// sentence you can act on. That sentence is the reason both tools exist, and until now the
	// caller had to assemble it by hand from two separate answers.

	/** How many commands are on record right now.

		PASS IT BACK TO Evidence() TO SEE ONLY WHAT ARRIVED AFTER THIS MOMENT. Without it a watch
		that was already running when a script started would blame that script for whatever the
		user did five minutes earlier - and a wrong attribution is worse than no attribution,
		because it reads exactly like a right one.
	*/
	size_t Mark();

	// (Oldest() stood here until 2026-10-12 - a mark covering everything the watcher still held, for the image
	//  comparison's page choice, which was not handed the call's own mark. Its successor KIDMCPTouchedPages is,
	//  so the over-attribution warned of above at Mark went with it.)

	/** What the watcher saw, in a form another module can join to its own answer. */
	struct Sighting
	{
		bool		fRunning;		///< the interceptor is installed right now
		bool		fComplete;		///< nothing was dropped and no item list was clipped

		/** WHY IT IS NOT COMPLETE, IN WORDS, AND WHY THAT MATTERS MORE THAN THE FLAG. "This
			object changed and no command touched it" is an alarm only when the record is whole; if
			the buffer overflowed, the same sentence is a statement about this watcher and not
			about the document. A consumer that prints the alarm without the caveat would send
			somebody hunting for a defect in InDesign that is really a ceiling in here.
		*/
		std::string	fLimit;

		/** "u100" -> "Apply Text Attribute (0x232)", translated, ready to print. */
		std::map<std::string, std::string>	fByObject;

		/** Where an object WAS when the first command named it - the answer nobody can get later.

			THE ONE THING THIS WATCHER CAN DO THAT NOTHING ELSE CAN, AND THE REASON IT MOVED HERE.
			An interceptor stands in front of the command; a reader stands behind the whole call. For
			a DELETION those are different worlds: by the time the pixel instrument asks "which page
			was that rectangle on", GetClass answers kInvalidClass and the question has no answer at
			all. Measured 2026-09-04: deleting a layer contributed ZERO pages to the selection while
			the structural diff named the two rectangles perfectly - the record was right and the
			lookup was simply too late.
			THE ORDER MAKES IT SAFE FOR AN OBJECT A COMMAND NAMES, measured 2026-09-04 before this
			was written (the proposal asked for exactly that): for all 18 objects a layer deletion
			removed, the first command to name an object arrived BEFORE the "remove from hierarchy"
			that unhooks it.
			BUT BEING NAMED FIRST IS NOT STILL BEING ATTACHED, AND A LAYER DELETION IS WHERE THE
			TWO COME APART. kDeleteLayerCmdBoss runs ahead of every per-item command, so by the time
			0xf03 names a rectangle its parent has already let go: PageOfItem answers kInvalidUID and
			the layer contributes nothing whatever. Measured again 2026-09-04 on a 12-page document
			with rectangles on p.9 and p.11 - the report said "the choice rested on the command
			record alone (0)" and photographed all twelve pages to say nothing had changed on ten.
			=> THE CONTENTS ARE READ AHEAD INSTEAD, at the one moment they are all still attached:
			the deletion command itself. See LookAheadAtLayerContents in the .cpp.

			ONLY WHAT COULD BE PLACED IS IN HERE. A swatch, a style or a preference object is on no
			page and is simply absent - absent means "not a page item", never "page unknown".
			THE POINTER IS FOR COMPARING, NEVER FOR DEREFERENCING - the same rule as
			OwnTouchedDatabases, and for the same reason. A page UID means a different page in a
			different database, so a consumer MUST check fDb against the database it is working in
			before believing fPage.
		*/
		struct Placed
		{
			uint32		fPage;		///< the page's UID, raw
			IDataBase*	fDb;		///< which database that UID is in. Compare it. Do not follow it.
			uint32		fClass;		///< what KIND of object it was, so the report can say
			/** WHAT IT WAS TO A PERSON, AND ITS LABEL, read at the same first sight (2026-10-12, the touched report):
				"Rectangle" and "R2" for an object a script deleted, which nothing can ask once it is gone.
				KIDMCPTouchedPages::ShapeWord / LabelOf - "" for an object that is no spline or group. */
			std::string	fShape;
			std::string	fLabel;
			uint32		fParent;	///< its parent's UID at that sight, raw (0: none read) - in fDb, like fPage

			Placed() : fPage(0), fDb(nil), fClass(0), fParent(0) {}
			Placed(uint32 page, IDataBase* db, uint32 cls, const std::string& shape, const std::string& label)
				: fPage(page), fDb(db), fClass(cls), fShape(shape), fLabel(label), fParent(0) {}
		};

		/** "u139" -> the page it was on when it was first seen. Keyed exactly like fByObject. */
		std::map<std::string, Placed>	fPlacedWhenSeen;

		/** "u112" -> what a DEFINITION was when the window first saw it - fShape "Swatch" / "Layer" / "Style" and fLabel
			its name ("Brand"), fPage 0 (2026-10-13: a deleted swatch read "deleted PMColor u112"). Kept apart from
			fPlacedWhenSeen, whose readers take every entry as a page. Same database rule. */
		std::map<std::string, Placed>	fNamedWhenSeen;

		/** "u139" -> the databases whose commands named it during the window (2026-10-12).
			BECAUSE THE INDEX IS KEYED BY UID ALONE, and a UID names a different object in a different database:
			 two documents' objects with the same number share one record, so a page list or a "no command claimed
			 it" test that reads fByObject for ONE document was reading the other's objects too. KeepOnly uses this.
			AN EMPTY LIST MEANS "NOT KEPT" - more databases named it than the record holds (two), or the command
			 named no database - and a reader takes it as any. Compared, never followed. */
		std::map<std::string, std::vector<IDataBase*> >	fDbsOf;

		/** The objects that HAD a page but were not page items: class -> how many.

			KEPT BECAUSE THE FIRST VERSION OF THIS ROUTE MANUFACTURED PAGES, AND ONLY A COUNT
			WOULD HAVE SHOWN IT. Measured 2026-09-04: deleting an EMPTY layer - a change the pixels
			say altered nothing at all - had ILayoutUtils::GetOwnerPageUID answer with a real page
			for each of the layer's per-spread objects, and the route named EIGHT pages for a
			document where nothing moved. The filter that stops it is "does this object have
			IGeometry", and a filter nobody can see the effect of is a filter that will be removed
			by somebody tidying up.
			=> A READER CAN NOW TELL "the route found nothing" FROM "the route found things and
			refused them", which are different facts about different documents.
		*/
		std::map<uint32, int>			fNotPlacedByClass;

		int			fCommands;		///< how many commands the window covers

		/** What the layer look-ahead cost and what it bought, so that the one model WALK in this
			interceptor can be defended rather than assumed.

			A HOT-PATH WALK NOBODY CAN SEE IS A HOT-PATH WALK NOBODY CAN DEFEND. Everything else
			in Remember() is one lookup per DISTINCT OBJECT; the look-ahead is a walk, which makes it
			the one thing in here that grows with the document.
			THREE NUMBERS BECAUSE THE COST HAS TWO HALVES THAT SCALE ON DIFFERENT THINGS, and the
			first version of this reported only one of them - which made an empty layer's deletion
			indistinguishable from no deletion at all (measured 2026-09-04: deleting an EMPTY layer
			asked seven spreads for their layer and visited nothing, and the report said nothing):
			    fLookedAheadSpreads  grows with the DOCUMENT - one Query per spread per doomed
			                         layer, MASTER SPREADS INCLUDED (a layer is on those too)
			    fLookedAheadWalked   grows with the LAYER'S CONTENTS - one visit per object on it
			    fLookedAheadPlaced   what any of it actually bought
			=> spreads>0 with walked==0 is "the walk ran and the layer was empty", which is a fact
			about the document; spreads==0 is "no layer was deleted", which is a fact about the call.
			COUNTS AND NOT A CLOCK, DELIBERATELY. GetTickCount steps in about 16ms and this lands
			under one step, so a millisecond figure would read "0" for every document anybody has and
			stop scaling exactly where it began to matter.
			THEY COVER THE WHOLE RECORDING rather than the window sinceMark names: a look-ahead
			happens once per layer deletion and there is no per-record place to hang it.
		*/
		int			fLookedAheadSpreads;	///< spread layers the look-ahead asked each spread for
		int			fLookedAheadWalked;		///< objects it visited on them
		int			fLookedAheadPlaced;		///< of those, how many it could place on a page

		Sighting()
			: fRunning(false), fComplete(false), fCommands(0), fLookedAheadSpreads(0),
			  fLookedAheadWalked(0), fLookedAheadPlaced(0) {}
	};

	/** Fills in what was seen after sinceMark.

		NEVER FAILS. An empty Sighting with fRunning false is the honest answer when nobody was
		watching, and every consumer has to handle that case anyway - the watch is off by default.
	*/
	void Evidence(size_t sinceMark, Sighting& out);

	/** Who a label is being set on: its UID - or, for what a script holds with no UID of its own (a table), the id it answers to, which is one. */
	UIDRef RefOfLabelled(IScript* script);

	/** The commands since a mark, each class once: "Set Units (0x1208) x2 + (0x13f)". For an answer that can name nothing they did (2026-11-01, the audit): "1 command(s) ... 0 touched" said nothing of what.
		of (2026-11-22): only the commands of that database - and those whose database is not known (a command that names no
		object) - with the others counted into elsewhere: a call that made and closed a document of its own had its 237
		commands listed under the front document, of which none was. of is compared, never followed. */
	std::string CommandNamesSince(size_t sinceMark, size_t maxShown = 6, const IDataBase* of = nil, size_t* elsewhere = nil);

	/** Leaves in `seen` only what the commands named in `db` (2026-10-12): an object named only in other
		databases goes from fByObject and fDbsOf, and a place recorded in another database from fPlacedWhenSeen.
		ONE DOCUMENT'S ANSWER, FROM A RECORD OF THE WHOLE CALL - the page list (KIDMCPTouchedPages) and the
		 comparison (KIDMCPVerify's DiffModels) each speak about one document.
		AN OBJECT WHOSE DATABASES WERE NOT KEPT STAYS (fDbsOf): for a page list a page too many is a glance, a
		 page too few reads as "unchanged there". fNotPlacedByClass and the counts are not per database and are
		 left as they are.
		@param db IN the database being answered for. nil leaves everything.
		@param inApplication OUT, optional: how many of those left out were named only in the APPLICATION's defaults
		       (the session workspace's database - find/change settings, text defaults; 2026-10-13: a script that set
		       app.textDefaults was told it had touched an object "in ANOTHER document").
		@return how many objects were left out. */
	size_t KeepOnly(Sighting& seen, IDataBase* db, size_t* inApplication = nil);

	// ***** OUR OWN WORK - WHICH DOCUMENTS A CALL TOUCHED *****
	//
	// WHAT IT IS FOR: "did this call's script also change a document that is not the one being
	// verified?" A script that edited some OTHER document leaves the verified one unchanged, so the
	// comparison is a truthful "nothing changed" about the wrong question - and it ends with "-- and
	// nothing else --", which is evidence-shaped and false. Only the command path can see which
	// databases a call's commands named.
	//
	// AND THE UNDO HISTORY CANNOT ANSWER IT, which is why it lives here and not in ICmdHistory. Undo
	// steps carry no identity of their own (ICmdHistory.h:36-41: it "hides single commands and command
	// sequences"), and the obvious fingerprint - step count plus the name of the top step - MOVES
	// WITHOUT ANYBODY TOUCHING ANYTHING, because InDesign trims undo history on its own (measured: 6 steps
	// became 3, 7 became 1 - put down to script boundaries until 2026-10-17; it is InDesign's low-memory
	// purge, KIDMCPPurgeWatch.h). A command, by contrast, cannot be faked or missed:
	// every change to the model goes through one, and each names the database it will touch.
	//
	// (Until 2026-10-12 this section was THE STALENESS GUARD: the same callback also flagged every
	//  database touched OUTSIDE our own work - "did somebody other than us change this?" - for the A/B
	//  pair, whose copy B only meant anything while exactly one operation behind A. Nothing read that
	//  half after the pair went on 2026-09-02; it went with InOwnWork, SuspendOwnWork/ResumeOwnWork,
	//  NotOwnWork, WasTouchedByOthers and TouchedDatabases, none of which had a caller.)

	/** Marks the start of work THIS plug-in is doing. The databases commands name between here and
		EndOwnWork() are what OwnTouchedDatabases lists.

		NESTS. It is a depth counter rather than a flag, because the outer caller (the tool handler)
		opens a region that inner code (the export for a snapshot, a nested step) may open again - and
		a flag would be cleared by the first inner EndOwnWork, half way through our own work, and the
		rest of it would go unrecorded.

		MAIN THREAD ONLY in practice, and it applies to every thread while it is open: a
		background command running during our own work is counted as a consequence of it.
	*/
	void BeginOwnWork();

	/** Ends the region opened by BeginOwnWork(). Unbalanced calls cannot drive the depth below
		zero; an extra End is ignored rather than left to hide our own work later. */
	void EndOwnWork();

	/** BeginOwnWork/EndOwnWork as a scope. Prefer it: an early return between the two calls leaves
		the depth raised for good, and every later command - a person's editing included - is then
		counted as ours, so every later call is told its script "also changed" documents it never
		touched. */
	class OwnWork
	{
	public:
		OwnWork()  { BeginOwnWork(); }
		~OwnWork() { EndOwnWork(); }
	private:
		OwnWork(const OwnWork&);
		OwnWork& operator=(const OwnWork&);
	};

	/** QUIET (2026-10-12, verify V2 plan 3): while one is open, a command is counted as seen and nothing else - not
		remembered, not noted as our own work, and no database's generation advances. For work of this plug-in's own
		that changes no document's content and is not the script's: the task-start store copying a document's items
		into its private scrap (KIDMCPTaskStore::Take - the route a build without the clone takes since the hybrid of
		2026-10-12; the clone runs no command). Without it every script that took a task start reported a
		database "that is not an open document" (the scrap) and broke verify's kept state for nothing.
		SHORT, MAIN THREAD - and it silences every thread while it is open. Nests (a depth, like OwnWork). */
	class Quiet
	{
	public:
		Quiet();
		~Quiet();
	private:
		Quiet(const Quiet&);
		Quiet& operator=(const Quiet&);
	};

	/** Forgets one database. Called from the close signal, so a database that has gone away leaves no
		address behind for a document opened later to land on. */
	void ClearTouched(IDataBase* db);

	/** Every database OUR OWN work has touched since ClearOwnTouched.

		THE POINTERS ARE FOR COMPARING, NEVER FOR DEREFERENCING. A database that closed between the
		command and this call is a dangling address - it is removed on the close signal, so the window
		is small, but a crashed close would leave one, and a freed address can be reused by a document
		opened later. Compare it against databases you are already
		holding; do not Query off it.
	*/
	void OwnTouchedDatabases(std::vector<IDataBase*>& out);

	/** Empties that set. Called at the start of the stretch a caller wants to attribute, which is
		what makes the answer about THIS call rather than about the session. */
	void ClearOwnTouched();

	/** How many commands have named this database since it was first seen (or since its close cleared it) -
		every command, whoever ran it (2026-10-12, verify V2). KIDMCPInxCache's seal: a document's last known
		state is reused only while this has not moved. 0 for a database never named. A command without an item
		list does not move it - which is why the cache has a second seal, the undo history (KIDMCPHistorySeal). */
	uint64 Generation(IDataBase* db);

	/** Generation of the APPLICATION's defaults - the session workspace's database, which find/change settings, text
		defaults and the like live in (2026-11-18): read before and after a call, it says whether a command named them in
		between. A REDO RUNS NO COMMAND - so a step that came back on top of the application's undo history with the same
		name as the one undone is a new one when this moved (KIDMCPHistorySeal::NewAction's commandsNamedIt), and inside a
		trial, whose step is not on the history until its abortable step ends, it is the only evidence. 0 without a session. */
	uint64 ApplicationGeneration();

	/** (2026-11-17) What this plug-in's own work at each command cost on the main thread since ResetOwnTime - the interceptor's
		count, record, the values before (KIDMCPCallValues) and the command log: time inside a script's own, which it lengthens
		(2,000 shapes: InDesign's DoScript 19.8 s, run_extendscript 25.2 s). @param commands OUT how many commands it was. */
	long long OwnTimeUs(long long& commands);

	/** THE LAYOUT VIEW ASKED TO MOVE SINCE THE PREVIOUS ANSWER (2026-11-26) - appended to io as one line, then forgotten: every time the
		command processor was asked to change the page a layout view shows (kSetSpreadCmdBoss) or to zoom it or bring it to a point
		(kZoomToCmdBoss), by a call or with none running (a person's action, or InDesign's own - each counted), even where the view came
		back to where it stood. The answer before and the answer after read the same view then, and nothing else says so (another plug-in's colour
		search walked a view across three pages that way, unseen by any check). Asked, not done: another plug-in's interceptor may stop
		a move after this one has heard of it. The spread's page is named on the main thread only, and only in a document still open;
		elsewhere its UID. Nothing when none. */
	void ViewMovesSince(bool mainThread, std::string& io);

	/** A NEW DOCUMENT'S FIRST VIEW IS THE CALL'S OWN (2026-12-15, the fourth tryout): documents.add() asks for its first spread
		(kSetSpreadCmdBoss) with a window and without one, and every document action=new answer said "THE LAYOUT VIEW WAS ASKED
		TO MOVE ... a person saw it move" about the document the call had just made - a warning about what was asked for. The
		moves in this database made during a call are left out of the next answer's line (ViewMovesSince), and of that one only. */
	void OwnNewDocument(IDataBase* db);

	/** A request begins (KIDMCPVerify::NoteStage(nil)): OwnTimeUs counts from here. */
	void ResetOwnTime();

	/** (2026-12-17) Whether a script runs now - ExtendScript, UXP, COM or Python, a DOM request in progress or a script between its
		requests: what the view moves' record calls "which scripting ran a script". Main thread. */
	bool AnyScriptRunning();
}

#endif // __KIDMCPCmdWatch_h__
