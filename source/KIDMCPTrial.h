//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - run_extendscript trial=true (2026-10-28 - the C++ strengths plan T6):
//  a script run for real inside an ABORTABLE step, its value and
//  what it touched read, and then the step thrown away - the documents as they were, nothing in the undo history.
//  A script alone can only run and then undo(), which leaves the redo behind and is no unit a Ctrl+Z knows; an abortable
//  command sequence (IAbortableCmdSeq) is opened from C++ only.
//  THE SHAPE IS another plug-in's Commit: the modified flags read first, the step begun,
//   the work, the step aborted, the global error cleared only after the abort put the documents back, and the modified
//   flag put back on a document that was clean before (an abort leaves it set).
//  IT SAYS WHETHER IT WORKED, MEASURED, EVERY TIME: every document open before is read before the run and again after
//   the abort - pages, top-level items, stories, every character (a hash), the undo history, the modified flag - and the
//   two readings are compared. What a script does that an abort cannot reach (a document opened) is said.
//  WHAT INDESIGN LETS A SCRIPT DO INSIDE THE STEP (measured 2026-10-28, suite trial):
//   - save: REFUSED - "a transaction is in progress in the database" (an abortable step holds one open; inside a
//     script's own ENTIRE_SCRIPT step alone the same save went through). No file is written.
//   - undo() and redo(): ALLOWED inside an abortable step alone - they move steps from BEFORE the trial while its own
//     commands stand, and no abort takes them back (measured: a redo stood after the abort, said by the comparison) -
//     and REFUSED inside ENTIRE_SCRIPT ("cannot undo the last command"). => THE SCRIPT RUNS AS ONE ENTIRE_SCRIPT STEP
//     INSIDE THE ABORTABLE ONE (KIDMCPMcp's run_extendscript) - a bracket nobody sees, aborted with the rest (T3: an
//     ENTIRE_SCRIPT step inside the abortable one is rolled back).
//   - close: ALLOWED, at least of a document the trial had not touched.
//  ANY DOCUMENT CLOSED DURING THE TRIAL: the step is ENDED, not aborted - an abort reaching into a database that is gone
//   is not known to be safe - and the answer says the script's changes stand (app.kesTrial's says they are taken back: its
//   method fails, and InDesign takes back what a method that fails changed - RunForScript). The closes are TOLD by the document watch
//   (KIDMCPDocWatch at kBeforeCloseDoc - NoteClosing; a revert closes and opens again, measured): comparing database
//   addresses cannot see them all, a freed address being handed to the next document opened (memory uidref-reuse-after-
//   close - a revert or a close and open reopens at once). The address check stays as a second guard.
//  THE STATES THE VERIFY KEEPS (2026-10-28 re-check, suite trial T13): after a script that wrote a document's settings
//   the verify keeps the document's state as the next call's "before" (KIDMCPDocSettings, KIDMCPInxCache::TakeAfter) - and
//   in a trial that runs BEFORE the abort, which then leaves both seals as they were (no command, no history step): the
//   thrown-away state stood as the next call's "before", and the next call that wrote a setting reported the trial's
//   values as its own change. So the kept states are noted when the step begins, and one replaced during it is let go
//   after the abort (KIDMCPInxCache::ForgetState - not Forget, which would take a task start of before with it). And
//   app.kesTaskStart() is refused while a step is open (StepOpen - KIDMCPVerify::MarkTaskStart): a task start taken
//   inside would hold a state that never stood, and its database copy would be made inside an open transaction.
//  MAIN THREAD ONLY.
//
//========================================================================================

#ifndef __KIDMCPTrial_h__
#define __KIDMCPTrial_h__

#include <string>
#include <vector>

#include "KIDMCPHistorySeal.h"
#include "KIDMCPPurgeWatch.h"		// a low-memory purge in the middle of a trial trims the undo history

class IAbortableCmdSeq;
class ICommand;
class IDataBase;
class IScriptRequestData;
#include "ScriptData.h"

namespace KIDMCPTrial
{
	/** One open document, read. */
	struct Reading
	{
		IDataBase*					fDb;		// compared, never followed once the document may be gone
		std::string					fName;
		bool						fModified;
		int							fPages;
		int							fItems;		// the children of every spread layer, spreads and master spreads
		int							fStories;
		long long					fChars;
		unsigned long long			fHash;		// FNV-1a over every user-accessible story's characters
		bool						fHashed;	// false when the text was too long to hash whole
		KIDMCPHistorySeal::Seal		fSeal;
		Reading() : fDb(nil), fModified(false), fPages(0), fItems(0), fStories(0), fChars(0), fHash(0), fHashed(true) {}
	};

	/** The reading before a trial: the documents, and InDesign's memory purges so far - a LOW-MEMORY purge drops the
		oldest undo steps of every open document, a trial or not (measured 2026-10-28: a purge in the middle of a trial
		took one document's history 3 -> 1, and the first build blamed the abort). */
	struct Before
	{
		std::vector<Reading>		fDocs;
		KIDMCPPurgeWatch::Counts	fPurges;
	};

	/** Every open document (twelve at most), read now, with the purge counts. */
	Before Take();

	/** The step of one trial, from Begin to Finish. ITS DESTRUCTOR CLOSES A STEP FINISH NEVER TOOK: a C++ exception out of
		the handler is caught by the crossing (KIDMCPCrossing.cpp), and a step left open would take every command after it -
		the person's own included - into a step nobody closes. It aborts it then, or ends it when a document closed in it. */
	class Step
	{
	public:
		Step() : fSeq(nil), fCommandMark(0), fName("KIDMCP trial") {}
		~Step();

		/** Begins the abortable step, named "KIDMCP trial" (or `name` - read_python's and read_extendscript's are "KIDMCP read",
			2026-12-16); false (and why) when one could not be begun. */
		bool Begin(std::string& why, const char* name = "KIDMCP trial");

		/** (2026-12-16, the read tools) The step ENDED, not thrown away - for a script that turned out to read only and to set
			nothing: an empty step, which leaves no line in Edit > Undo. Finish's other way out, with no report. */
		void Keep();

		/** (2026-12-20, the read tools) The step THROWN AWAY with no report - for a script that changed no document but InDesign's
			own settings (Find/Change's, defaults): what it set is taken back, and no step is left on the application's undo
			history. Ended instead when a document closed during it (as the destructor). True when it was thrown away. */
		bool Discard();

		bool IsOpen() const { return fSeq != nil; }

		/** The step thrown away (or ended, when a document closed during it - see the header), the modified flags put
			back, the documents read again and compared with before: the answer's TRIAL block. An undo history that is only
			SHORTER after a low-memory purge in between is said as the purge's, not counted against the rollback. forScript: app.kesTrial's
			call - for a document closed inside, the words say what a method that fails leaves (the .cpp). */
		std::string Finish(const Before& before, bool noCommandRan = false, bool* allBack = nil, bool forScript = false);

	private:
		/** A document's kept states when the step began - the verify's cache and the settings' "before" (see the head). */
		struct Kept
		{
			IDataBase*					fDb;
			std::string					fName;
			bool						fModified;	// as the step began - every open document's, the ones Take does not read too
		};
		/** After an abort: a kept state replaced during the step is let go (it describes what the abort threw away); how
			many were. */
		int LetGoStatesTakenInside();
		/** The step aborted: what the command and text events recorded during it is not told (2026-11-17 - KIDMCPCommandEvents
			and KIDMCPTextEvents said what the abort had taken back). */
		void ThrownAway();
		/** The abort itself, with the command events told it is the trial's own (KIDMCPCommandEvents::Aborting). */
		static ErrorCode Abort(IAbortableCmdSeq* seq);
		/** After an abort: a document that was not modified as the step began is not modified again - an abort leaves the flag
			set. Every document open then, the ones past the twelve Take reads too (2026-12-12: with fourteen open, two clean
			documents a trial had changed stayed modified, and the destructor's abort put no flag back at all). Before
			LetGoStatesTakenInside, which forgets them. */
		void PutModifiedBack() const;
		/** Whether a document open as the step began is no longer open - then the step is ended, not aborted; its name into
			`gone` when it is not there yet. The document watch tells a close (NoteClosing); this is the guard should it not
			stand, for every document and not the twelve read alone. */
		bool AnyGone(std::vector<std::string>* gone) const;

		IAbortableCmdSeq*	fSeq;
		std::vector<Kept>	fKept;
		uint64				fCommandMark;	// KIDMCPCommandEvents::Recorded() as the step began
		std::string			fName;			// the step's name, as Begin gave it (and as the person's Edit menu would show it)
		Step(const Step&);
		Step& operator=(const Step&);
	};

	/** Whether a trial's step is open now - app.kesTaskStart() is refused then (KIDMCPVerify::MarkTaskStart). */
	bool StepOpen();

	/** (2026-12-16, a tryout: save() and save(File) inside trial=true wrote the file - and renamed the document - while the
		trial said every document read as before) Whether a command is a save the open step refuses: kSaveDocCmdBoss,
		kSaveAsDocCmdBoss or kSaveACopyCmdBoss while a trial's or a read's step is open. A refused one is counted and its
		error set (kFailure, with words): InDesign's save stops there, and the script's call fails saying why. Asked by the
		command interceptor (KIDMCPCmdWatch) - a class comparison, nothing of the document read. */
	bool RefusesSave(ICommand* cmd);

	/** (2026-12-20, a tryout: save() of a document never saved, inside trial=true, stood on InDesign's Save As dialog - that
		dialog comes before any command, so RefusesSave never saw it.) Whether a script's document.save() is refused before
		InDesign's own provider is asked: while a trial's or a read's step is open. Counted, and its error set, as RefusesSave's.
		Asked by the script provider, which takes document.save for this (KIDMCP.fr, KIDMCPScriptProvider::HandleMethodOnObjects). */
	bool RefusesSaveCall();

	/** How many saves RefusesSave and RefusesSaveCall refused since the last asking (or since a step began) - the count then reset. */
	int TakeSavesRefused();

	/** app.kesTrial(job) (2026-11-02): the job - a function, or a script's text - run in the engine of the script that called, as one ENTIRE_SCRIPT
		step inside the abortable one; then the step thrown away as run_extendscript trial=true does (Finish), and the job's
		value handed back. OBJECTS IN THE VALUE COME BACK AS null: one made inside is gone with the step, and the value's
		references are let go BEFORE the abort (a reference held across the rollback of its object is not known to be
		safe). kFailure with `why` when no step could be begun (one open already - a trial cannot hold another), when the
		job threw (its changes thrown away all the same), or when the step could not be rolled back (a document closed in
		it: the step is ended, and InDesign takes back what the failing method changed in the documents still open - their
		modified flag left set, measured 2026-12-12). */
	ErrorCode RunForScript(IScriptRequestData* data, const ScriptData& job, ScriptData& outValue, std::string& why);

	/** (2026-11-28, app.kesWithViewsHeld) A job - a function of ExtendScript's or of a Python script's, or a script's text -
		run in the engine of the script that called, as ONE undo step named undoName (RunScriptParams::kUndoEntireScript):
		nothing thrown away, its value as it is. kFailure with `why` - the job's own words - when it threw.
		ONE STEP, AND ALL OF IT BACK WHEN IT THROWS (2026-12-02): run as the calling script has its undo (until then), each
		 of the job's requests stood as a step of its own and the method's failure took back the LAST of them alone -
		 measured: five rectangles made, then a throw, left four (one made, then a read, then a throw: all left). That is
		 app.doScript's SCRIPT_REQUEST; its ENTIRE_SCRIPT, FAST_ENTIRE_SCRIPT and AUTO_UNDO took all four back.
		THE FAST ENTIRE-SCRIPT MODE (kFastUndoEntireScript - "roll back to the beginning of the entire script"), NOT THE PLAIN
		 ONE ("to the beginning of the script request that generated the error"): run in the plain one, the job's throw is
		 no request's, and its changes were taken back only as the calling method's request ended - after the layout views
		 were put back (kesWithViewsHeld), and taking back the job's own page turn moved the view again (a view zoomed into
		 a page's corner jumped 1,000 pt). */
	ErrorCode RunPlain(IScriptRequestData* data, const ScriptData& job, const PMString& undoName, ScriptData& outValue, std::string& why);

	/** From the document watch (KIDMCPDocWatch, kBeforeCloseDoc - a revert closes and opens again): a document closes.
		Kept only while a trial's step is open. */
	void NoteClosing(const std::string& name);
}

#endif // __KIDMCPTrial_h__

// End, KIDMCPTrial.h.
