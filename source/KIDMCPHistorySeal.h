//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - a document's undo history, reduced to a seal (2026-10-12, verify V2) - and the
//  application's own (2026-10-13, ReadApplication).
//
//  WHY: KIDMCPInxCache keeps each document's last known state and reuses it as the next call's "before" only while
//   nobody has changed the document since. Commands are counted by the resident interceptor (KIDMCPCmdWatch::
//   Generation) - but UNDO AND REDO DO NOT PASS THE INTERCEPTOR, so a
//   person's Ctrl+Z between two calls would leave a stale "before" in place and the next answer would blame the
//   undo on the script. The undo history moves on exactly those: the step counts and the top step's name
//   (measured in V1 #5 - menu Undo took the count 2 -> 1 and redo 0 -> 1, Redo put both back).
//  NOT ENOUGH ON ITS OWN: an undo followed by a new action of the same name leaves the same counts and names
//   (V1 #5) - the command generation catches that one. The two seals together are the cache's validity.
//
//========================================================================================

#ifndef __KIDMCPHistorySeal_h__
#define __KIDMCPHistorySeal_h__

#include <string>
#include <vector>

class IDocument;

namespace KIDMCPHistorySeal
{
	/** The undo history of one document (or of the application), as much of it as says "something was undone, redone
		or done". */
	struct Seal
	{
		int			fUndo;		///< undo steps
		int			fRedo;		///< redo steps
		std::string	fTopUndo;	///< the newest undo step's name, untranslated (compared, never shown)
		std::string	fTopRedo;	///< the newest redo step's name, untranslated
		bool		fRead;		///< false when the history could not be read - then nothing is "the same"

		Seal() : fUndo(0), fRedo(0), fRead(false) {}
	};

	/** Reads the seal of one document's undo history (ICmdHistory on the command processor, targeted at the
		document - the route KIDMCPVerify's ReadHistory documents). */
	Seal Read(IDocument* doc);

	/** Whether `doc`'s history, read now, is still the one sealed in `kept` - Same(kept, Read(doc)), the kept seal FIRST.
		WHY A FUNCTION OF ITS OWN (2026-10-28, RF1): both kept "before" states - KIDMCPInxCache's and KIDMCPDocSettings' -
		 called Same(Read(doc), kept), the two seals swapped, so a history the low-memory purge had only pruned read as
		 "more undo steps: something was done", and the next call re-exported the whole document (32-43 s for a story with
		 2,000 tracked changes). Same's own tests passed throughout (a test program) - the order was the callers'.
		 Here the order cannot be swapped: the history now is read inside. Suite cache measures it. */
	bool Unchanged(const Seal& kept, IDocument* doc);

	/** Reads the seal of the APPLICATION's own undo history - the one app.undo() and app.redo() work on (2026-10-13).
		MEASURED THROUGH run_extendscript: a text default set by script (app.textDefaults) was app.undo()'s step while
		 the front document held one of its own, which stayed - and with the application's history empty, app.undo()
		 threw 90371 "cannot undo the last command" whatever the document held. doc.undo() is a document's.
		The target is UIDRef::gNull, which ICmdHistory.h names the application defaults document. */
	Seal ReadApplication();

	/** The names of the newest `count` steps of the APPLICATION's undo history, newest first, as the Edit menu shows them -
		translated, verify action=history's way (2026-11-18, for the answer's line when a script changed the application's
		defaults: KIDMCPMcp.cpp, ApplicationDefaultsNote). Fewer when the history holds fewer. */
	std::vector<std::string> ApplicationStepNames(int count);

	/** (2026-12-16) Undoes the newest `steps` steps of the APPLICATION's own undo history - what a call that failed inside a job
		put on the application's defaults, taken back as its step of the document is (KIDMCPMcpCall). False, and why, when the
		history does not hold them or the undo failed. Main thread. */
	bool UndoApplication(int steps, std::string& why);

	/** Whether the history moved between the seal kept with a state (kept) and the one read now (now) in a way
		that can mean the document changed. false when either could not be read: an unreadable history must not
		keep a stale state alive.
		INDESIGN PRUNES UNDO HISTORY ON ITS OWN, every open document's (measured 2026-10-12: a document no script
		 touched went 1/0 -> 0/0 while another document's script ran; earlier, 6 steps became 3 and 7 became 1 - put
		 down to script boundaries until 2026-10-17, when the pruning was found to be InDesign's low-memory purge,
		 KIDMCPPurgeWatch.h). Pruning drops the oldest undo steps and leaves the redo side and the newest step
		 alone, while an Undo always moves a step ONTO the redo side - so fewer undo steps, the same redo side and
		 the same newest step (or none left) is a pruning, not a change. A new action is a command, which the
		 other seal (KIDMCPCmdWatch::Generation) catches.
		SDK-free on purpose - tested outside InDesign (a test program). */
	inline bool Same(const Seal& kept, const Seal& now)
	{
		if (!kept.fRead || !now.fRead)
			return false;
		if (kept.fRedo != now.fRedo || kept.fTopRedo != now.fTopRedo)
			return false;			// an undo or a redo - or a new action clearing the redo side
		if (kept.fUndo == now.fUndo)
			return kept.fTopUndo == now.fTopUndo;
		if (now.fUndo < kept.fUndo)
			return now.fUndo == 0 || kept.fTopUndo == now.fTopUndo;		// pruned
		return false;				// more undo steps: something was done
	}

	/** Whether the undo (undo true) or the redo of ONE step moved this history, from the seal read before that operation (kept -
		where the one before it ended) to the seal now. THE HISTORY SUBJECT SAYS WHICH, NOT WHOSE (2026-11-16, measured - a test plug-in's
		 observer on the command processor's ISubject, IID_ICMDHISTORY): an undo of a step ends with kUndoHistoryItemMessage, a
		 redo with kRedoHistoryItemMessage, one message a step. An undo puts the step on
		 the redo side - it grew; a redo takes it off - it shrank. A low-memory purge touches only the oldest undo steps.
		AND THE STEP IS THE ONE THAT MOVED (2026-11-17): the undone step is the one that was the newest undo step and is now the
		 newest redo step; the redone one the reverse. A new action empties the redo side too - with another document in front a
		 redo's step comes back only after that document's own push, and every look between reads every document.
		false when either could not be read. SDK-free - tested outside InDesign (a test program). */
	inline bool StepMoved(const Seal& kept, const Seal& now, bool undo)
	{
		if (!kept.fRead || !now.fRead)
			return false;
		return undo ? (now.fRedo > kept.fRedo && now.fTopRedo == kept.fTopUndo)
					: (now.fRedo < kept.fRedo && now.fTopUndo == kept.fTopRedo);
	}

	/** Whether the history gained a step by a NEW ACTION between kept and now - not an undo, a redo or a low-memory purge
		(2026-11-18, the application's defaults line: KIDMCPMcp.cpp, ApplicationDefaultsNote). A new action pushes on top and
		empties the redo side: the redo side is empty now, the undo side holds a step, and the seals are not Same (which calls
		a purge the same). An undo grows the redo side; a redo puts the step that was on top of the redo side on top of the
		undo side - the move KIDMCPMcp.cpp's MovedSteps calls REDID, left out here so that one move is never told twice.
		A redo of EVERY step of a redo side longer than one reads as a new action of that many steps - it is one too, in a
		 way: it puts the defaults those steps set back. false when either could not be read. SDK-free - tested outside
		 InDesign (a test program).
		A NEW STEP OF THE SAME NAME AS THE ONE UNDONE READS AS ITS REDO (2026-11-18, suite appdefaults live): app.undo() of a
		 text default, then a text default set again - 0/1 -> 1/0, the newest named as the redo side's was - and the answer said
		 "REDID 1 STEP(S)" and nothing of the change. A redo runs no command (an undo or a redo passes no interceptor - the
		 header's top), so a command that named this history's database in the same stretch makes the move a new action.
		A PURGE AND A NEW STEP IN ONE STRETCH READ AS NO CHANGE (2026-11-22, D3 of the two-language run - suite appdefaults,
		 in either language now and then): a low-memory purge took the oldest step off while the call's command put one on -
		 the same counts and the same newest name, Same. With a command on the history's database AND a purge in between AND
		 the undo side as long as it was, it is a new action all the same. (A shorter one is Same as a purge alone, with or
		 without a step of the same name on top - not told: a command that puts no step, and a purge, read so too - the
		 re-check of the same day.)
		@param commandsNamedIt IN whether a command named the database this history belongs to between kept and now
		       (KIDMCPCmdWatch::Generation moved) - false keeps the reading by counts and names alone.
		@param purgedBetween IN whether InDesign purged memory at a low-memory level between kept and now (KIDMCPPurgeWatch). */
	inline bool NewAction(const Seal& kept, const Seal& now, bool commandsNamedIt = false, bool purgedBetween = false)
	{
		if (!kept.fRead || !now.fRead || now.fUndo == 0)
			return false;
		// A STEP STILL OPEN KEEPS THE REDO SIDE FOR A MOMENT (2026-12-20, suite appdefaults live): inside a job's step the new
		//  step was on top while the redo side of before still stood - 0/1 -> 1/1, the redo side gone when the step closed -
		//  and "the redo side is empty now" called it no new action: a text default set after app.undo(), a document in
		//  front, went unsaid. One more undo step of another name, the redo side as it was, and a command on the history's
		//  database: a new action all the same.
		if (now.fRedo != 0)
			return commandsNamedIt && now.fUndo > kept.fUndo && now.fTopUndo != kept.fTopUndo
				   && now.fRedo == kept.fRedo && now.fTopRedo == kept.fTopRedo;
		if (Same(kept, now))
			return commandsNamedIt && purgedBetween && now.fUndo == kept.fUndo;
		if (commandsNamedIt)
			return true;
		const bool redid = now.fRedo < kept.fRedo && now.fUndo > kept.fUndo && now.fTopUndo == kept.fTopRedo;
		return !redid;
	}
}

#endif // __KIDMCPHistorySeal_h__

// End, KIDMCPHistorySeal.h.
