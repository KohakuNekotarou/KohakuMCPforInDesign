//========================================================================================
//
//  KIDMCPDocWatch.h
//
//  What happened to the DOCUMENTS themselves - created, opened, closed, saved, exported -
//  which is the one class of change neither the command watcher nor the snippet diff can see.
//
//  WHY THIS EXISTS, MEASURED RATHER THAN ASSUMED (2026-08-27). verify can already say what
//  changed inside a document, in three ways, and not one of them notices the document itself:
//
//      the snippet diff  - compares two states OF ONE DOCUMENT. A second document appearing is
//                          not a difference in the first one; it is invisible by construction.
//      KIDMCPCmdWatch    - is handed every command. A single app.documents.add() was measured
//                          running 351 commands of 88 classes - "New Layer", "Insert Page",
//                          "Apply Layout Grid", "Create Color Group" - ALL OF THEM BUILDING THE
//                          CONTENTS, and not one of them naming the document that had just been
//                          created. An interceptor runs BEFORE each command, so a command that
//                          creates something cannot name the thing it is about to create.
//      ping              - answers "how many are open NOW". It cannot answer "did that call open
//                          one", which is the question a test actually asks.
//
//  A signal is fired AFTER the fact and carries the document with it. That is the whole difference.
//
//  AND THE SAME MEASUREMENT SHOWED WHY IT MATTERS BEYOND TIDINESS. During that session the
//  document count appeared to drop from 2 to 1 with no explanation, and the honest answer to
//  "what happened" was that nobody could say - the watch held 351 commands and none of them was
//  about a document closing. => THE INSTRUMENT THAT WOULD HAVE ANSWERED IT IS THIS ONE.
//
//  ***** WHAT IT RECORDS, AND WHAT IT DELIBERATELY DOES NOT *****
//
//  11 signals, chosen for one job - testing a plug-in on a live machine:
//
//      documents (6)  New / Open / Close / Save / SaveAs - the shape of the session
//      export (3)     Before / After / FAILED - THE ONLY PLACE A FAILED EXPORT IS REPORTED.
//                     IExportProviderSignalData carries the document, the file AND the format,
//                     so "which document went where, in what format, and did it work" is one
//                     record rather than an inference.
//      script (2)     Before / After running a script - the only way to see that somebody ELSE
//                     ran a script. (Believed on 2026-08-26 to be where InDesign discards undo
//                     history; that was its low-memory purge, found 2026-10-17 - KIDMCPPurgeWatch.)
//
//  kMissingFontSignalResponderService WAS CONSIDERED AND REJECTED. Its header says the font
//  manager fires it "in response to IFontMgr::QueryFont" to give responders "a chance to supply a
//  suitable substitute" - it is a REQUEST FOR A RESULT (HaveResult/SetResult), not a notification
//  that a missing-font dialog is coming, and it sits on font resolution, which is a hot path.
//
//  ***** THE RULES IT BORROWS FROM KIDMCPCmdWatch, FOR THE SAME REASONS *****
//
//    1. IT NEVER THROWS. An exception leaving a responder travels up through InDesign's own
//       signal dispatch, which is not a place that expects one.
//    2. IT ONLY RECORDS. A responder is allowed to act - the missing-font one is expected to -
//       and this one deliberately does not. An instrument that changes what it measures is not
//       an instrument.
//    3. NAMES ARE TAKEN AT CAPTURE, NOT AT READ. kAfterCloseDoc arrives with an INVALID UIDRef,
//       because by then the document is gone - docwatch's own comment says so. The name has to be
//       taken at kBeforeCloseDoc or it cannot be had at all.
//
//  ***** A NAME IS NOT A DOCUMENT (2026-09-20, measured) *****
//
//  An import run by another plug-in printed, truthfully:
//
//      documents: +0 created "Untitled-4", closed "tcy.indd"
//
//  while tcy.indd - the reader's own document - stayed open throughout. ONE document was created
//  unnamed, RENAMED to the origin document's name (another plug-in's NameCopyAfterOrigin, kSetDocNameCmdBoss,
//  so that a File Name variable in the copy answers as the original), and closed again. Two names,
//  one document; and the reader, holding a document of that name, read it as "mine was closed" and
//  spent a call proving otherwise.
//
//  => Every event now carries WHICH document it was about - the database's address, compared and
//  never dereferenced - and Since() pairs a close with the create that it ended. **A REPORT THAT
//  IS TRUE AND READS AS FALSE COSTS WHAT A WRONG ONE COSTS.** The names could not say this; only
//  the identity could.
//  (another plug-in stopped renaming its copy when its Task Start became a file on disk. The
//   lesson stands for any plug-in that renames a document it made.)
//
//  AND IT IS ON BY DEFAULT, unlike the command watcher. That is a decision, not an oversight:
//  a command interceptor sits on the path of EVERY command and costs something on every user
//  action, while these signals fire only when a document or an export does - a handful of records
//  in a session. An instrument that has to be armed in advance cannot answer "what just
//  happened", which is the only question anybody asks it.
//
//========================================================================================

#ifndef __KIDMCPDocWatch_h__
#define __KIDMCPDocWatch_h__

#include <string>
#include <utility>
#include <vector>

/** Records document-level events. ON by default; see the header comment for why. */
namespace KIDMCPDocWatch
{
	/** How many events are on record right now.

		PASS IT BACK TO Since() TO SEE ONLY WHAT HAPPENED AFTER THIS MOMENT - the same
		mark/window discipline KIDMCPCmdWatch uses, and for the same reason: blaming a call for
		something the user did five minutes earlier reads exactly like a correct answer.
	*/
	size_t Mark();

	/** Did this document appear - created or opened - during the window?

		WHAT IT IS FOR: verify's sentence for a document that is new in this call. It has no
		previous state anywhere - no copy, no undo step - and saying "the copy could not be read"
		instead sends the reader looking for a fault in the copy (KIDMCPMcp.cpp,
		SubjectIsNewInThisCall). It was first written (2026-09-01) to keep the rewind away from such
		a document, because InDesign's own ICmdHistory::Undo threw on it - a measured fact about
		InDesign that outlived the rewind, which went on 2026-09-02.

		MATCHED BY THE DOCUMENT, and by name only for an event that carried none (2026-10-12; it
		was by name alone until then, so a document renamed in the call - or another of the same
		name opened in it - answered wrongly). The same identity Since() pairs closes with.
		@param sinceMark IN a mark from Mark().
		@param doc IN the document's database, compared and never followed.
		@param docName IN the document's name, as scripting spells it - the fallback.
		@param opened OUT (optional) true when it was OPENED rather than created (2026-10-13: the answer for an opened
		       document spoke of "what every new document holds").
	*/
	bool AppearedSince(size_t sinceMark, const void* doc, const std::string& docName, bool* opened = nullptr);

	/** Did a document come, go or get saved during the window - created, opened, closed, saved, saved-as?
		FOR read_extendscript (2026-10-11), which promises not to change a document and has no copy to compare: any of
		 these is a change the call made to the documents themselves. An export is not one (it writes a file from the
		 document and leaves the document as it was), and neither is a script's start or end.
		 In the scripts-only edition, which keeps no record, Mark and this read a count of those - for a Python step
		 (KIDMCPDomRequest's: a step a document came, went or was saved in is not taken back).
		@param sinceMark IN a mark from Mark(). */
	bool DocumentsChangedSince(size_t sinceMark);

	/** Did a document come - created or opened - while none was open, during the window? The count is followed from
		openAtMark, the documents open at the mark, through the closes and the comings recorded since.
		FOR THE ANSWER'S NOTE ON A PANEL THAT WENT (2026-11-18 - KIDMCPUiWatch): the first document
		 after none puts back the workspace InDesign saved when it last quit, and a panel not shown in that one goes - the
		 answer said "panel ... hidden" and not why, nor how to keep it.
		@param openAtMark IN how many documents were open at sinceMark; below 0 = not known, and then false.
		@return false too when events after the mark were dropped (the count cannot be followed). */
	bool CameWithNoneOpenSince(size_t sinceMark, int openAtMark);

	/** One line describing what happened since sinceMark - or NOTHING AT ALL.
		(This description stood above AppearedSince, one declaration up, until 2026-10-12.)

		IT RETURNS false AND WRITES NOTHING WHEN NOTHING HAPPENED, and that is the point.
		A note appended to every successful call is noise, and noise is read past; this server
		already learned that with the modal-dialog notice. A line from here appearing at all is
		itself the signal that a document came or went.

		SCRIPT EVENTS ARE RECORDED BUT NOT PRINTED HERE. run_extendscript is itself a script, so every
		call it makes would report "a script ran" - a fact the caller already knows, printed on
		every line it reads. They are kept for Report().

		@return true when something was written.
	*/
	bool Since(size_t sinceMark, std::string& out);

	/** The whole record, newest last, for a caller that asks for it explicitly.

		@param maxRows IN how many to print. What is left out is always stated, because a
		       truncation nobody mentions reads as a complete answer.
	*/
	void Report(int32 maxRows, std::string& out);

	/** "active \"B.indd\" (3 open)" - what ping prints instead of listing every document.

		WHY A LINE AND NOT A LIST. The old ping printed one line per open document, which grew
		with the session and still did not answer the question that matters - WHICH ONE IS THE
		TARGET. Worse, printing them in list order invites exactly the mistake this plug-in has
		already made once: GetNthDoc(0) is the first document in the list and has nothing to do
		with the one in front, and a verify built on it undid a change in the wrong document.

		NEEDS THE MAIN THREAD (it asks IActiveContext). Everything else here does not.
	*/
	std::string ActiveLine();

	/** (2026-12-20) "[!] NO DOCUMENT IN FRONT: ..." when a document open has a window but InDesign's front holds none - app.activeDocument
		and app.select fail then, and the answer says which document action=activate brings forward. Empty otherwise, and when every
		open document is windowless (no front is the ordinary state then). Main thread. */
	std::string NoFrontDocumentLine();

	/** "" - or, when documents a tool call made or opened are open still, one line naming them, with how long ago
		(2026-11-03, another plug-in's M9 round: a script cut off before its clean-up left its test
		document open, and ping said only how many were open). A document that came while any call ran counts - a person's
		opened in the same moment would too, which the line's last words allow for. For ping.
		EACH WITH WHEN AND HOW IT CAME (2026-11-30, another plug-in's regression): the clock time, the
		 call it came during, and whether it came inside that call's own work (its script, or what the script asked of
		 InDesign) or on InDesign's own turn while calls ran off the main thread - then with the person's and this server's
		 last input before it - and NO WINDOW for one open with none. Main thread (it asks the UI half about windows). */
	std::string LeftOpenLine();

	/** Did this document come - made or opened - while a tool call ran, and is it open still (LeftOpenLine's record; the
		database's address, compared and never followed)? For the lines that say WHOSE each open document is (2026-11-29:
		after a regression one unsaved document stood open, and whether it was the test's or the
		person's could only be guessed from what was in it): NotByCallLine names the ones no call brought, and document
		action=list has a column for it. Any thread. */
	bool CameInCall(const void* doc);

	/** One line for ping, beside LeftOpenLine's: the open documents NO tool call made or opened, by name (six at most) - a
		person's, or another program's - each with when it came and what stood nearest before it (2026-12-08: a person's input,
		this server's own, the tool call that ended last), or "not seen coming". Empty when there are none. A line of its own, and ping's alone: ActiveLine ends
		invoke_action's answers too, where it would be said at every call. Main thread. */
	std::string NotByCallLine();

	/** (2026-12-16) The documents closed while no tool call ran, since the last answer that said them - "[i] CLOSED SINCE YOUR
		LAST CALL, NOT BY A TOOL CALL (1): "A.indd" (at 07:51:02; a person's input 0.4 s before) - ..." - or "". Said once:
		taken as it is read. Any thread. */
	std::string ClosedAloneLine();


	/** Drops every record. Called at shutdown. */
	void Shutdown();

	/** Stops the recorder from noticing anything while it exists.

		FOR DOCUMENTS THIS SERVER OPENS ON ITS OWN BEHALF, and there is exactly one so far:
		the temporary sheet KIDMCPPdfShot puts a PDF page on. Without this, photographing an
		exported PDF would report a document opening and closing - and a caller reading
		"the open documents changed during this call" would reasonably conclude their own script
		had done it. An instrument that reports its own movements is worse than no instrument:
		the reader cannot tell which readings are theirs.

		IT SILENCES, IT DOES NOT DISCARD. Anything recorded before the guard was made is still
		there, and Mark()/Since() still line up across it, because nothing is removed.

		NOT FOR SILENCING A NOISY OPERATION. Anything the caller asked for must be recorded, or
		the record stops being the answer to "what just happened".

		Nested guards are counted, so an inner one cannot un-silence an outer one.
	*/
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

#endif // __KIDMCPDocWatch_h__
