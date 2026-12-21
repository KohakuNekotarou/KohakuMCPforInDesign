//========================================================================================
//
//  KIDMCPDirtyWatch.h
//
//  NO LONGER ONLY A PROBE (2026-09-04). It began as a measurement probe for one design
//  question; the answer came back yes, and ScriptWindow below NAMES THE PAGES A CHANGE RECOMPOSED
//  (KIDMCPTouchedPages - until 2026-10-12 it chose which pages the image comparison photographed,
//  and that comparison went that day). Both roles are live: app.kmcpDirty is still the hand-driven
//  probe.
//
//  ***** THE QUESTION *****
//
//  When text reflows onto later pages, does InDesign call DirtyObject for anything on those
//  pages? The pages were chosen, until then, by a guess assembled from the UIDs a command
//  declared it would touch plus the pages the touched story runs onto. IDatabaseObserver with
//  kWatchDirties would replace that guess with an answer - but only if a reflow actually
//  dirties something on the pages it reflowed onto. (It does: measured 2026-09-04.)
//
//  THE SAME QUESTION ALREADY CAME BACK NEGATIVE ONCE, ASKED OF A DIFFERENT INSTRUMENT: a
//  reflow left NO trace in the snippet XML (170 objects, 169 unchanged, not one frame touched),
//  because composed results are not stored there. "Dirty behaves the same way" is a perfectly
//  good answer for this probe to return, and it closes a line of investigation rather than
//  failing.
//
//  ***** WHAT THE ANSWER IS USED FOR, WHICH DECIDES WHAT COUNTS AS GOOD *****
//
//  THE TWO ERRORS ARE NOT EQUAL (the rule since 2026-09-04 - it held for the photographs
//  and holds for the page list that replaced them on 2026-10-12): too many is fine, too few is not.
//
//      a MISS (changed, not named)     - THE WORST FAILURE THIS FILE CAN HAVE. The page list leaves
//                                        that page out, and the answer reads as "unchanged there".
//      a FALSE POSITIVE (named, nothing to see) - one extra page named. Acceptable, and preferred
//                                        to any narrowing: ScriptWindow only ever WIDENS.
//
//  => AND THAT IS WHY BlockingClass() EXISTS: when anything unmeasured was dirtied, the list is
//  thrown away and the answer says EVERY page may have changed instead.
//
//  => THE REPORT THEREFORE HAS TO CARRY THE NOISE, not just the hits: how many records arrived
//  in total, over how many distinct UIDs, over how many distinct (UID, tag) pairs. One character
//  producing six records is a usable signal; one character producing three hundred is a signal
//  that needs folding first - and 300 records over 4 UIDs is a completely different situation
//  from 300 records over 300 UIDs. Only the pair says which.
//
//  ***** WHY THE TAG IS RECORDED AND NOT JUST THE UID *****
//
//  SetDirty is handed the UID that was dirtied AND the ImplementationID that was dirtied. The
//  ImplementationID is the only thing in the callback that can tell "the geometry changed" from
//  "the text changed", so it is also the only thing that could FOLD a burst of records down to
//  the few that matter. A probe that drops it answers half the question.
//
//  ***** WHAT IT COSTS, AND THE RULES THAT KEEP IT FROM COSTING MORE *****
//
//  IDatabaseObserver.h calls kWatchDirties "expensive!" in the header itself. That is fine
//  while it is armed and not fine otherwise, so:
//
//    1. OFF UNTIL ASKED. Nothing is observed until somebody assigns "start".
//    2. ATTACH AND DETACH IN PAIRS. IDataBase.h:222-226 requires it, and this file is the only
//       place that calls either.
//    3. EVERY CALLBACK IS WRAPPED IN try/catch AND RETURNS NOTHING. We are standing inside the
//       database's own dirty path; an exception leaving here travels somewhere that does not
//       expect one.
//    4. THE HOT PATH ONLY COUNTS. No interface is queried, no name is looked up, no page is
//       resolved - all of that happens when somebody READS the report, off the dirty path.
//
//  ***** WHAT IT ATTACHES TO *****
//
//  The ACTIVE document's database, and only that one. Not the session, not every open document:
//  a probe that watches more than the thing under test cannot tell the two apart.
//
//  THERE IS ZERO USAGE OF IDatabaseObserver ANYWHERE IN THE SDK. A grep of source/ finds the
//  header, CDatabaseObserver, the two lines in IDataBase that install it, and nothing that ever
//  calls any of them. Everything here is written from the header comment, so anything that does
//  not behave as documented is worth writing down rather than working around.
//
//========================================================================================

#ifndef __KIDMCPDirtyWatch_h__
#define __KIDMCPDirtyWatch_h__

#include <map>
#include <set>
#include <string>

class IDataBase;		// ScriptWindow::Database - UIDs are per-database and the caller must check

/** Watches IDataBase::DirtyObject on one document. OFF by default; see the header comment. */
namespace KIDMCPDirtyWatch
{
	/** Runs one command against the watch.

		"start"   attach to the ACTIVE document's database and begin recording (clears first)
		"stop"    detach; the records are KEPT so the tax can be stopped before reading them
		"clear"   drop the records, leaving the armed state alone
		"rows N"  how many lines a report prints (default 400); the count NOT printed is always said

		ANYTHING ELSE STOPS, which is the armed-watch convention app.kmcpHttp already uses: for a
		switch whose ON state costs something, a typo must leave the cheap state and not the dear one.

		@param command IN one of the words above.
		@param out OUT what happened, in a sentence.
		@return true when the command did what it said.
	*/
	bool Run(const std::string& command, std::string& out);

	/** Everything recorded, with each UID resolved to its page and each tag left as a number.

		THE NUMBERS ARE THE ANSWER AND THE NAMES ARE NOT AVAILABLE. Measured 2026-08-27 for the
		boss tool: IObjectModel::GetIDName returns empty in a Release build for every id, stock ones
		included - the id-name table is not shipped. The raw ClassID and ImplementationID are printed
		instead, and are resolved off-line against the debug object-model dump.
	*/
	void GetReport(std::string& out);

	/** The boss name for a ClassID THIS BUILD HAS MET, or nil.

		WHAT IT IS FOR: the gate prints the class that refused a selection, and a bare 0x1f39 costs
		a trip out to a ClassID map before it means anything - measured twice on 2026-09-04.

		IT IS A SHORT HAND-KEPT TABLE, NOT THE OBJECT MODEL. IObjectModel::GetIDName returns empty
		in a Release build for every id (measured 2026-08-27; the id-name table is not shipped), and
		carrying all 10,482 names would add roughly 300KB to name classes nobody has seen here. It
		holds the classes the whitelists talk about and the ones measured to block a selection.

		@param cls IN a ClassID as the reports print it.
		@return the name, or nil. NIL rather than "unknown", because what to print in that case
		        differs by caller and only the caller knows which words are honest there.
	*/
	const char* ClassName(uint32 cls);

	/** Where the watch's record stands now - a number that only grows while it records - or 0 when it is not watching
		db. Taken by KIDMCPCallValues in front of a call's first command (2026-10-13). */
	uint64 SequenceNow(IDataBase* db);

	/** Whether the watch, on db, saw uid dirtied after `seq` (SequenceNow's number): asked in front of the command that
		first names an object in a call, to know when the values about to be read as "before" were already changed by
		an earlier command of the call that did not name it (KIDMCPCallValues, 2026-10-13: an index marker went into a
		story under commands that named only the index, and the story read "unchanged"). false when not watching db.
		@param onlyTags IN when not empty, only a dirtying under one of these ImplementationIDs counts. */
	bool DirtiedAfter(IDataBase* db, uint32 uid, uint64 seq, const std::set<uint32>& onlyTags = std::set<uint32>());

	/** Watches ONLY while a caller's script runs, and hands back what that script dirtied.

		WHY A WINDOW AND NOT "READ THE LIVE WATCH". MEASURED 2026-09-04, and the first
		implementation got this wrong: the SAME style change on the SAME 60-page document named
		5 pages when the script ran alone over COM, and 61 - every page - when it ran through
		run_extendscript. The difference was the verify that followed: it rasterised every page
		(until 2026-10-12), rasterising provokes lazy composition, and composing dirties what it
		composed. Whatever reads the document after the script can do the same, so a reader that asks
		the live watch afterwards is reading its own footprints, and it does not help to ask EARLIER
		in the call - the window has to be SHORTER.

		AND OwnWork CANNOT DO IT. run_extendscript's handler (KIDMCPMcp.cpp) opens one own-work
		region from the script to the return - "the script itself, and the comparison" - so being
		inside our own work cannot separate the two halves.

		USE THE SCOPE, NOT THE CALLS. An early return between arming and ending is how the watch is
		left running - and it is "expensive!" by its own header's word.

		IT DOES NOT STEAL AN EXISTING WATCH. If somebody already armed the probe by hand, this
		leaves it completely alone and reports Armed() == false: clearing their records to serve an
		internal optimisation would break the tool they are in the middle of using.
	*/
	class ScriptWindow
	{
	public:
		ScriptWindow();
		~ScriptWindow();

		/** Ends the window: resolves what was dirtied, then detaches. Safe to call twice; the
			destructor calls it. Call it EXPLICITLY as soon as the script returns - the whole
			point is that the comparison must fall outside. */
		void Close();

		/** Did this scope arm the watch? False when somebody else already had it. */
		bool Armed() const { return fArmed; }

		/** Was a watch ALREADY RUNNING, armed by hand, so that this scope deliberately left it
			alone?

			IT IS NOT THE NEGATION OF Armed(), AND READING IT AS ONE PRINTED A LIE FOR A WEEK.
			Armed() is false in two completely different situations - nobody was watching, and
			somebody was - and the page report said "No dirty window was open" for both. The second
			is the normal state while a person measures this feature by hand (app.kmcpDirty="start"
			is what makes the whole-document comparison and the dirty set readable in ONE call), so
			the sentence was at its most wrong exactly when somebody was checking it.
		*/
		bool ForeignWatch() const { return fForeign; }

		/** The pages holding something the script dirtied. Empty until Close(). */
		const std::set<uint32>& Pages() const { return fPages; }

		// (OffPage() - the dirtied page items on the pasteboard - and its set stood here until 2026-10-24 with no
		//  reader; Close() passes nil for them to CollectPages, which the report still calls with its own set.)

		/** 0 when Pages() may be used to NAME the pages that changed; otherwise the ClassID of the
			first dirtied object that makes the list unsafe.

			WHY A GATE EXISTS AT ALL. Measured 2026-09-04 with a 24-page document and an
			A/B harness (truth = whole-document comparison, feature = selection): hiding a layer
			changes EVERY page, and the watch named ONE. The layer boss is dirtied; the pages it
			hides are not. A list built on that names one page and reports the other twenty-three
			as untouched - the single failure this whole design must not have (too many pages named
			is fine, too few is not).

			THE RULE IS A WHITELIST, NOT A BLACKLIST, AND THAT IS THE POINT. An object that
			resolves to no page is only tolerated when its class has been MEASURED to dirty the
			pages it affects as well. Anything unmeasured - a class this build has never seen -
			falls to "every page may have changed" by construction. A blacklist would do the
			opposite: every InDesign feature nobody thought to test would be trusted.

			AND IT NAMES THE CLASS so the next person can measure it and move it, instead of
			guessing why the answer says every page.
		*/
		uint32 BlockingClass() const { return fBlocking; }

		/** The first object of BlockingClass() the window saw - so that the answer can name it (2026-10-13) - or 0. */
		uint32 BlockingUid() const { return fBlockingUid; }

		/** The other classes that would have refused the list too, each once (2026-10-13: the first alone hid the rest
			until each had been measured away in turn). */
		const std::set<uint32>& MoreBlocking() const { return fMoreBlocking; }

		/** The database Pages() are UIDs IN, or nil when the answer must not be used.

			UIDs ARE PER-DATABASE, AND THE TWO ENDS OF THIS FEATURE PICK THEIR DOCUMENT AT
			DIFFERENT MOMENTS: the window attaches to whatever was in front when the script started,
			the page list names pages of whatever is in front when IT runs. A script that opens
			or activates another document makes those different, and page UID 0x107 exists in both
			while meaning different pages. A caller MUST compare this against the database it is
			about to name pages in and drop the list when they differ.

			It is nil whenever identity could not be proved - the document went away, another one
			came to the front, or its name changed since the window opened. Nil means "from the
			commands alone", and the answer says so.
		*/
		IDataBase* Database() const { return fDb; }

		/** The UIDs the script created that still stand, and the ones that stood before it and are gone - UID -> its
			ClassID (2026-10-12, the touched report). Empty until Close(), and when Database() is nil. */
		const std::map<uint32, uint32>& Created() const { return fCreated; }
		const std::map<uint32, uint32>& Deleted() const { return fDeleted; }

		/** The UIDs born in the window and gone again before it closed - neither created nor deleted, but named by the
			commands that made and removed them. */
		const std::set<uint32>& BornAndGone() const { return fBornAndGone; }

		/** False when the life record hit its ceiling (kMaxDistinctLives) - Created and Deleted may then be short. */
		bool LivesComplete() const { return fLivesComplete; }

		/** The UIDs the script WROTE - dirtied at least once in a way that could mark the document modified
			(IDatabaseObserver's dbModified) - that still stand and were not born in the window: UID -> its ClassID
			(2026-10-13). WHAT NO COMMAND NAMES SHOWS HERE: a style edit's command names the workspace and nothing else,
			and the style itself (kStyleBoss) is written - measured with app.kmcpDirty: six records on the edited style,
			all dbModified, none on any style when one is merely applied; a group's command names no item, and the items
			put into it are written. Re-flow and the transform caches are dirtied WITHOUT dbModified, and are not here.
			Empty until Close(), and when Database() is nil. */
		const std::map<uint32, uint32>& Written() const { return fWritten; }

		/** Whether the script can have changed one of the document's settings or definitions - what the whole-document export
			after it is taken for (KIDMCPDocSettings). WIDER THAN Written() OF THE DOCUMENT AND ITS WORKSPACE (2026-11-01, the
			audit): a view setting - the guides shown, the ruler origin, the zero point, the grid's divisions - is dirtied on the
			workspace with dbModified false (measured: kDocGuideShowViewPrefDataImpl, "no"), and an article, a colour group, a URL
			destination, an ink, a kinsoku table, a master's name are objects of their own, written with no word of them in the
			answer. So: the document or its workspace dirtied at all, past the records every edit leaves there; or an object that
			names no page, of a class that is not measured to be harmless (the page list's own gate, BlockingClass); or an index's
			records. Empty document: false. Until Close(), false. */
		bool SettingsMayHaveChanged() const { return fSettingsTouched; }

		/** What the window saw in ONE document other than the front one: Created, Deleted, BornAndGone and Written, by the
			same rules. */
		struct Other
		{
			std::map<uint32, uint32>	fCreated;
			std::map<uint32, uint32>	fDeleted;
			std::set<uint32>			fBornAndGone;
			std::map<uint32, uint32>	fWritten;
			bool						fLivesComplete;

			Other() : fLivesComplete(true) {}
		};

		/** THE OTHER OPEN DOCUMENTS ARE WATCHED TOO (2026-12-20). The window watched the front document alone, and a script
			names its documents more often than it brings them forward: what it made in a document behind the front one was
			listed only where a later command named it, a style it edited there not at all, and expect= could not be checked
			there. Each document open when the window opened has an observer of its own until Close() - one that hears only
			when its document is written, so a document the script leaves alone costs nothing. Pages are not asked of them
			(Pages() is the front document's), nor settings.
			A document opened or made while the window is open is not in it; one closed while it is open is not either.
			AND THE DOCUMENT THE WINDOW OPENED ON, when the script brought another to the front: Database() is nil then and
			 the readings above are empty - they are here, under its database.
			Empty until Close(). The keys are compared, never followed: each was an open document's when Close() ran. */
		const std::map<IDataBase*, Other>& Others() const { return fOthers; }

	private:
		ScriptWindow(const ScriptWindow&);
		ScriptWindow& operator=(const ScriptWindow&);

		bool				fArmed;
		bool				fSidesOnly;		// no document in front as it opened: the others alone were watched (2026-12-21)
		bool				fClosed;
		bool				fForeign;
		uint32				fBlocking;
		uint32				fBlockingUid;
		std::set<uint32>	fMoreBlocking;
		IDataBase*			fDb;
		std::set<uint32>	fPages;
		std::map<uint32, uint32>	fCreated;
		std::map<uint32, uint32>	fDeleted;
		std::set<uint32>			fBornAndGone;
		bool						fLivesComplete;
		std::map<uint32, uint32>	fWritten;
		bool						fSettingsTouched;
		std::map<IDataBase*, Other>	fOthers;
	};

	/** A label is being set on this object (kSetScriptingTagCmdBoss - KIDMCPCallValues, which reads the command's own list of
		targets, 2026-11-01). A label changes no page: an object the window then saw written on one implementation alone - its
		label's, each class has its own (kSwatchScriptImpl, kTableScriptPersistImpl ...) - is not one that "changes pages
		without naming them". Forgotten when a window opens. */
	void NoteLabelTarget(IDataBase* db, uint32 uid);

	/** The watched document is closing - or one a ScriptWindow watches beside it: detach NOW, while its database is still alive.

		WHY (2026-10-12). The watch knew its document only by the
		database's ADDRESS, and a freed address is handed to the next document opened:
		"start" then answered "already attached" about a document it had
		never been attached to, and every "nothing was dirtied" after that was false - while "stop"
		could only leak the observer, the database it was in being gone. kBeforeCloseDoc is the one
		moment both are avoided, the same moment the clone and the marks let go.
		Called by KIDMCPDocWatch's close responder, on the main thread. The records are KEPT.
		@param db IN the closing document's database; one that is not watched is ignored.
	*/
	void NoticeDocumentClosing(IDataBase* db);

	/** Detaches if attached. Called at shutdown: an observer left in a database's list after this
		DLL unloads is the one failure here that could outlive the plug-in.
	*/
	void Shutdown();

	/** QUIET (2026-10-12, verify V2 plan 3): while one is open, dirties and UID lives are not recorded. The task-
		start store's copy (KIDMCPTaskStore::Take - the route a build without the clone takes since the hybrid of
		2026-10-12) dirties the document's font groups (kFontGroupBoss, class 0x3e03)
		without changing its content - recorded, that one class sent "EVERY page may have changed" into the answer of
		every script that took a task start. The same kind of scope as KIDMCPCmdWatch::Quiet. Nests. */
	class Quiet
	{
	public:
		Quiet();
		~Quiet();
	private:
		Quiet(const Quiet&);
		Quiet& operator=(const Quiet&);
	};
}

#endif // __KIDMCPDirtyWatch_h__
