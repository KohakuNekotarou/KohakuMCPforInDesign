//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - the `values` tool, and what every call gets from it (2026-11-01). See KIDMCPAllValues.h for what is read.
//
//  THE TOOL (a checker of every property's change): take, do anything - a script, invoke_action, click_widget, a person's hand - then diff. The answer after a script says what its
//   commands named; this says what differs, by reading everything twice, so it does not depend on anything having been named. Also: compare (two objects, or two documents), find (who holds this value),
//   outliers (what does not match the others of its kind and style), undo_check (does undo put everything back, and redo everything forward).
//  WHAT A SCRIPT'S CALL GETS WHEN IT IS READ AROUND - observe=true on the call, or every call after values action=auto on=true
//   (it was every call from 2026-11-01 to 2026-12-20; a call's answer is what its commands named now, and every value is
//   compared at the job's end by task_diff):
//    - ALSO CHANGED: what the call changed that its answer did not say. The answer's own lines read named objects by hand; with every value read before and after, what they did not reach is at least listed.
//      Silent when there is nothing to add.
//    - CHANGED BETWEEN YOUR CALLS: what differs from where the last such call left it - a person's hand, another tool. A person fixes one thing by hand and the next call knows exactly which properties moved.
//    A document whose read takes longer than a few seconds is left out, and said so once: this runs on the main thread.
//    (2026-11-17) Such a document is heard by its index instead: its items and stories (KIDMCPIndex - a few columns an object, 2,000
//     frames in about a second) copied at the end of a call that changed it and compared at the next call's start - "CHANGED BETWEEN
//     YOUR CALLS ... heard by its index".
//  THE AUDIT (a debugging aid, where slow is fine - left on while working, it finds the changes an answer did not report): on, every run_extendscript reads every open document afresh before and after, whatever its size,
//   and ends with all of it: said, not said, changed in the database with no value saying so. Off by default.
//  task_diff says every value that differs since the task start, too.
//
//========================================================================================

#ifndef __KIDMCPValuesTool_h__
#define __KIDMCPValuesTool_h__

#include <string>
#include <vector>


class IDataBase;
class IDocument;

namespace KIDMCPValuesTool
{
	struct Request
	{
		Request() : fMaxLines(400), fSteps(0), fOn(false), fHasOn(false), fEach(false), fPython(false) {}
		std::string	fAction;	///< take, diff, read, find, compare, outliers, undo_check, last, status, clear, auto, audit
		std::string	fTarget;	///< an expression for the objects (ExtendScript; Python with fPython); empty: a whole document
		std::string	fDocument;	///< which document, by name; empty: the one in front
		std::string	fWords;		///< read: only these
		std::string	fValue;		///< find: what a value holds
		std::string	fA;			///< compare: an expression
		std::string	fB;			///< compare: another
		int32		fMaxLines;
		int32		fSteps;		///< undo_check: how many steps; 0: all those since take
		bool		fOn;		///< auto, audit
		bool		fHasOn;
		bool		fEach;		///< take: as a script reads, property by property, to compare the two ways
		bool		fPython;	///< fTarget, fA and fB are Python expressions - among the names run_python's scripts left
	};

	/** One call of the tool, on the main thread. @return false when it refused, with `out` saying why. */
	bool Run(const Request& request, std::string& out);

	/** A document is closing: what is held of it goes - a document opened later can be handed its address. */
	void Forget(IDataBase* db);

	/** The plug-in is going: what is held goes. */
	void Shutdown();

	/** (2026-11-17) Each story of the document an edit left damaged, composed - what this file's reads do before their seal, so a
		read does not compose them and run commands in the middle. The document index (KIDMCPIndex) reads the same way. */
	void ComposeWhatEditsLeftDamaged(IDocument* doc);

	/** In front of a script. @param writes IN run_extendscript. A read (read_extendscript) reads nothing unless what is known of a document has gone stale, and then says what moved, as this does. */
	void CallBegins(bool writes);

	/** Behind it, with its whole answer as text: what the call changed that the answer did not say; with the audit on, everything. "" when there is nothing to add.
		@param inTrial IN the call is about to be thrown away: what it did is said, and what is known stays as it was before it. */
	std::string CallEnded(const std::string& answer, const std::string& script, bool inTrial);

	/** What CallBegins found had moved since the last call: "" when nothing had. To stand in front of the verify. */
	std::string ChangedBetweenCalls();

	/** (2026-12-17) The script about to cross to the main thread is click_widget's then_script, right after its own press: what the
		next CallBegins finds moved is said as the press's, not as changed between calls. Any thread; the next CallBegins takes it. */
	void PressedBefore();

	/** A script's call nobody read around (the default since 2026-12-20; observe=false before): CallBegins and CallEnded were not
		run, so what is known of every document is let go - the next call that is read around reads afresh and says nothing moved
		"between your calls" for what this one did. values take's held reading and the task start's are left: they are asked for by
		name. */
	void CallUnobserved();

	/** Whether a script's call is read around when it does not say (its observe argument): values action=auto on=true, or the
		audit on - which reads every document before and after by its own contract. Off from the start. */
	bool ObservesEveryCall();

	/** (2026-12-16) A tool that said what it changed - verify undo / redo: what is known of each document is read again now, as a
		script's call does at its end (CallEnded), so the next call's CHANGED BETWEEN YOUR CALLS does not tell it again. */
	void ToldByATool();

}

#endif // __KIDMCPValuesTool_h__

// End, KIDMCPValuesTool.h.
