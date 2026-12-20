//========================================================================================
//
//  KIDMCPCrossing.h
//
//  How a thread of ours gets work done on the main thread AND KEEPS THE RIGHT TO GIVE UP.
//
//  THE PROBLEM THIS EXISTS FOR (2026-08-26):
//
//      A caller drives InDesign, an unexpected modal dialog appears, and everything stops.
//      Solving that is the root of this project.
//
//  Everything else here - the list_modal_dialogs and answer_modal_dialog tools, forcing showErrorAlert off - is
//  a piece of that. What was still missing is the worst case: when the call that is stuck is THE
//  CALLER'S OWN. Every other tool can be asked from a second connection while a dialog stands
//  open (measured: DoScript returned in 140ms with a Script Alert up), but the request that ran
//  into the dialog returns nothing at all, so the one who needs to know is the one who cannot be
//  told.
//
//  AND THAT WAS UNFIXABLE WHILE COM WAS THE CROSSING (retired 2026-08-26). A cross-apartment call
//  blocks inside COM until the other side takes it; the calling thread is not running while it
//  waits, so it cannot look at anything, cannot time out, cannot report. The reason to stop using
//  COM is not speed and not tidiness. It is that WHOEVER DOES THE WAITING IS THE ONE WHO CAN
//  NOTICE.
//
//  SO THIS THREAD DOES THE WAITING:
//
//      background: queue the job -> PostMessage(our window) -> wait in slices
//      main:       the message loop delivers it -> run the script -> signal
//
//      while waiting, every slice:
//        - after 2s, if any dialog is open  -> STOP WAITING and answer with what it says
//        - after 120s                       -> STOP WAITING and say it is still running
//
//  THE DIALOG CHECK COSTS NOTHING AND CANNOT BE BLOCKED, because KIDMCPModals is Win32 only: window
//  enumeration is an OS service, and it answers whether or not the main thread ever will.
//
//  GIVING UP IS NOT CANCELLING. The script keeps running on the main thread and will finish
//  whenever it is unblocked; what ends is this thread's wait. The answer says so, because a caller
//  told "timed out" who then finds the document changed anyway is worse off than one told the
//  truth.
//
//  WHY PostMessage AND NOT AN IDLE TASK, measured the same day (with app.kmcpDefer, an instrument retired on
//  2026-10-11 - KIDMCPDefer.{h,cpp} are in git at d7e1666): an IIdleTask runs
//  BETWEEN THE STATEMENTS of an executing script, so work handed to one can land in the middle of
//  somebody else's. A posted message waits for the message loop, and the main thread does not
//  reach its message loop until it has returned from whatever it was doing. The idle task would
//  also have to poll, because InstallTask cannot be called from a background thread at all.
//
//  WHAT IS STILL TRUE OF BOTH: a MODAL LOOP pumps messages, so a posted job CAN be delivered
//  while a dialog is standing open (measured: a timer fired with list_modal_dialogs=1). That is wanted here -
//  it is what lets a second request work while a first is stuck - but it means "the message loop
//  is the queue" is not the same as "nothing overlaps".
//
//  AND COM IS GONE (2026-08-26). It survived this rewrite as a fallback for the one case that
//  would otherwise leave the plug-in with no crossing at all - the window could not be created -
//  and that turned out to be the wrong trade. A fallback WITH NO TIMEOUT reinstates the exact
//  defect described above, in the rare case nobody can reproduce, with nothing in the answer to
//  say a different road was taken. It also named its ProgID literally ("InDesign.Application.2026")
//  and used CLSCTX_LOCAL_SERVER, which LAUNCHES InDesign when none is running.
//
//  SO THE ANSWER IS NOW ALWAYS how=post, OR AN HONEST FAILURE NAMING THE STEP. The window is
//  created once, in Startup; if that failed there is no crossing, and saying so is worth more than
//  limping on down a road that cannot be measured.
//
//========================================================================================

#ifndef __KIDMCPCrossing_h__
#define __KIDMCPCrossing_h__

#include <string>
#include <utility>		// Running::fStopKeys (2026-11-05)
#include <vector>

/** Running work on the main thread from a thread that is not it, without losing the ability to
	notice that it never came back.
*/
namespace KIDMCPCrossing
{
	/** What came back.

		TWO SHAPES OF THE SAME ANSWER: fValue is what goes back to the caller, fReport is one line
		about the crossing itself - which road, how long, and the step= that stopped it. KIDMCPHttp
		reads the step to decide what a failed answer advises (WedgeReport) and files the line in
		GET /status's lastError, so neither has to be parsed out of the other.
	*/
	struct Result
	{
		bool16		fOk;		///< did the script run and return?
		std::string	fValue;		///< what it evaluated to, as UTF-8. Empty when fOk is false.
		std::string	fReport;	///< one diagnostic line: "ok=1 how=post ms=12 result=..." or
								///< "ok=0 how=post step=closing (...)".
		/** How long THIS MACHINE WAS ASLEEP while the call waited, in ms; 0 when it was not (2026-10-07).
			The wait's budget counts awake time only, so a sleep neither eats it nor reads as a main thread that
			 would not answer; this says the sleep happened, for whoever records the exchange. */
		unsigned long	fSleptMs;

		Result() : fOk(kFalse), fSleptMs(0) {}
	};

	/** (2026-10-14, proposal C2) The JSON-RPC error a call is answered with when InDesign has CRASHED under it -
		Adobe's crash reporter stands (KIDMCPCrashReporter::FindReporter), so the main thread will never take
		another job. Every other failed crossing is -32000. A code of its own so a caller can stop at the first one
		without reading the prose: on 2026-10-13 a script had to match "INDESIGN APPEARS TO HAVE CRASHED" in it.
		THE NUMBER IS ALSO WRITTEN in answer_modal_dialog's description in kToolsJson (KIDMCPMcp.cpp), a literal that
		 cannot read this constant - change both. Every other text that names it is built from this. */
	const int kCrashedErrorCode = -32010;

	/** Did this crossing end because InDesign crashed (its report carries step=crashed)? */
	bool Crashed(const Result& result);

	/** Creates the message-only window. MAIN THREAD ONLY - a window belongs to the thread that
		made it, and messages posted to it are delivered to that thread's loop. Called from
		KIDMCPStartupShutdown::Startup, which the resource pins to the main thread.
	*/
	void Startup();

	/** Destroys the window and releases every waiter. MAIN THREAD ONLY.

		WAITERS ARE WOKEN RATHER THAN LEFT, because a thread waiting on a job that can no longer
		be delivered would hold the shutdown open for its whole timeout.
	*/
	void Shutdown();

	/** Hands one JSON-RPC request to KIDMCPMcp::Handle on the main thread. NO SCRIPT RUNS.

		THE REQUEST TRAVELS AS A std::string TO A C++ FUNCTION, and until 2026-08-26 it did not:
		it was spliced into `app.kmcpMcp("<json>")` and executed by an ExtendScript engine. The
		justification, written here, was that the dom tool answers "what does THIS client's DOM
		have" and a real RequestContext "comes from a real script request".

		THAT LAST STEP WAS WRONG, AND MEASURING IT IS WHAT SHOWED IT. A context belongs to a script
		MANAGER, and a manager can be asked directly - QueryScriptManager -> QueryDefaultEngine ->
		GetRequestContext, which is how Adobe's own RepresentScriptProvider reaches one. Nothing has
		to be invented.

		THE MANAGER ASKED IS THE EXTENDSCRIPT ONE (client 0x15f01), the engine every script here
		runs on. See HandleMcp in the .cpp for the client labels and for the UXP leftover removed
		on 2026-09-02.

		WHAT ELSE WENT WITH THE HOP: the JSON escaping it needed on the way in, one more place a
		modal could be raised with nobody's call left to return it to, and this plug-in's dependence
		on ExtendScript in the path every request takes.

		@param request IN one JSON-RPC message, UTF-8. Nothing is escaped or parsed on the way.
		@param giveUpMs IN how long this call waits for the main thread before it gives up and says so (the work goes on, and
		       its answer rides on the caller's next one); 0 = the crossing's own 50 s (kGiveUpMs). (2026-12-02) A call that
		       asked for longer - wait_s on run_python, read_python, run_extendscript, read_extendscript - because its client
		       waits that long (a batch of another plug-in's import cases ran just past 50 s on 2026-11-26 and was answered "busy").
		       The dialog check is not moved by it: a dialog still ends the wait within seconds.
		@param keepLate IN (2026-12-13) false for a read that only adds to the answer of the call in hand (a stopped dialog's
		       words): it carries no request's number, and when it is given up on nothing of it is kept - neither for
		       wait_for until=call, which would hand it back as that call's answer, nor for the next call.
		@return the response, in fValue.
	*/
	KIDMCPCrossing::Result RunMcp(const std::string& request, unsigned long giveUpMs = 0, bool keepLate = true);

	/** How many requests are running on the main thread right now, this one included. MAIN THREAD ONLY.

		MORE THAN ONE MEANS THIS REQUEST IS RUNNING INSIDE ANOTHER ONE THAT HAS NOT COME BACK (2026-10-05).
		A request whose work put up a modal dialog stops there, and its caller is told so and stops waiting
		(THE WORK IS NOT CANCELLED). The dialog's own message loop then delivers the next request's post,
		and Drain runs it INSIDE the stopped one - with the stopped one's document still in the middle of
		whatever raised the dialog. Measured on 2026-10-03 (another plug-in's block [11]): a revert() stopped at its
		confirmation, the next run_extendscript closed the same document underneath it, and InDesign shut
		itself down three times out of three ("Document has 5 extra references"). KIDMCPMcp refuses the
		tools that change a document while this is above one; the ones that read, and the ones that answer
		the dialog, still go through.
		(2026-10-26) ONLY UNDER A DIALOG THAT HOLDS THE USER, NOW: work that pumps the queue without one - a
		progress bar - would bring such a call here just the same, and Drain keeps it waiting instead, to run
		once that work has ended (KIDMCPCrossing.cpp; the list of those tools is KIDMCPMcp::MayChangeADocument).
		0 outside the crossing (until 2026-10-11 that was app.kmcpMcp from a script, which had no stopped
		request under it; it is retired, so every request now arrives through the crossing).
	*/
	int MainThreadDepth();

	/** (2026-11-23) How many REQUESTS are running on the main thread - MainThreadDepth without the DispatchScopes it
		counts in. More than 0: whatever runs on this thread now runs inside a call that came through the door, also one
		whose caller has stopped waiting for it. KIDMCPOutside asks it: what such a call's script may not reach.
		MAIN THREAD ONLY. */
	int CallDepth();

	/** A SCRIPT EVENT THIS PLUG-IN DISPATCHES, COUNTED AS A CALL IS (2026-11-09 - InDesign shut down under it): kesAfterCommand
		goes out at an idle moment and kesAfterTextChange from a lazy notification - both outside any call - and a listener that
		throws has InDesign show its warning (CScriptEventTarget::ExecuteHandlerList -> CAlert::WarningAlertWithDontShowAgain)
		INSIDE the dispatch. Calls were run inside that dialog as at the top level; one that closed a document under the event
		ended in KIDMCPValuesTool::CallEnded on a dead object (purecall - %TEMP%\KohakuInDesignMCP-crash-report-20261109-231602.xml).
		While a DispatchScope stands, MainThreadDepth counts it: a call that may change a document waits for the dispatch to end,
		or is refused at once while a dialog holds the user (KIDMCPMcp names the listener). MAIN THREAD ONLY. */
	class DispatchScope
	{
	public:
		/** @param what IN what is being dispatched, for the refusal ("a kesAfterCommand listener") - a literal, kept by pointer. */
		explicit DispatchScope(const char* what);
		~DispatchScope();
	private:
		const char* fOuter;
		DispatchScope(const DispatchScope&);
		DispatchScope& operator=(const DispatchScope&);
	};

	/** The innermost DispatchScope's words, or nil when none stands. MAIN THREAD ONLY. */
	const char* DispatchNow();

	/** (2026-11-05) Whether cancel_script (RequestCancel) was asked while this server's call runs - app.kmcpCancelRequested. False
		again when the next call begins (the outermost Execute). WHY: UXP's JavaScript runs on a thread of its own and nothing
		outside stops it - a loop inside _.uxp tests this (kmcpCancelled(), KIDMCPRunScript)
		and ends itself. Any thread. */
	bool CancelRequested();

	/** (2026-12-15) A PRESS THROUGH THE DOOR, COUNTED UNTIL THE MAIN THREAD HAS TAKEN IT - asked by the person's switches of
		KMCP > MCP Settings (IKIDMCPInputControl::IsDoorPressPending), which do not give the client more while one is on its way.
		WHY: a switch refused only a script (IScriptUtils::IsScriptActive), and click_widget opened this plug-in's own menu-bar
		 column with a posted click and chose an item of MCP Settings by name - it turned (measured, on Verify Every Change, an
		 item until 2026-12-20). A posted press
		 reaches InDesign's menus with no script active, as a person's does.
		COUNTED UNTIL TAKEN, NOT FOR A TIME: what a call posts waits in the main thread's queue while InDesign is busy - a script
		 holds it, and its end lets the click and the keys through long after the call has answered. When the call ends, a mark
		 is posted behind them (kDoorPressMessage in the .cpp), taken after everything the call posted; until it is, the press is
		 still on its way.
		AND A LITTLE LONGER (kDoorPressGraceMs in the .cpp): send_input's real input goes to the input queue, which the main
		 thread reads after its posted messages - the mark can be taken first, and the keys a moment after.
		Any thread. */
	class DoorPressScope
	{
	public:
		/** @param on IN false: nothing is counted (one line for the tools that press and those that do not). */
		explicit DoorPressScope(bool on);
		~DoorPressScope();
	private:
		const bool fOn;
		DoorPressScope(const DoorPressScope&);
		DoorPressScope& operator=(const DoorPressScope&);
	};

	/** Is a press through the door on its way - a call that presses running, a mark of one not yet taken, or one taken a moment
		ago (DoorPressScope)? Any thread. */
	bool DoorPressPending();

	/** (2026-10-12) Since when a thread of ours has been waiting in this crossing for the main thread, as a
		GetTickCount64 value - or 0 when none is. GET /status reports it as inFlight / inFlightMs.
		ASKED OF THE CROSSING BECAUSE EVERY WAIT GOES THROUGH IT: the worker's whole call (KIDMCPHttp) and the
		 crossings the worker makes inside one call - invoke_action's steps, then_script, the label press
		 (KIDMCPMcp). Until today KIDMCPHttp marked only its own, and /status said inFlight=false while a step
		 waited. Only the worker waits here, one call at a time, so one value is the whole truth.
		Safe from any thread. */
	unsigned long long InFlightSince();

	/** (2026-10-31) Does the main thread take a message posted to it now? The ping's question when no call of this server's is
		running: a script another client started (COM, the Scripts panel), a long operation of InDesign's own - measured on
		2026-10-31, a ping 1.5 s into another client's 12 s script took 10,645 ms, because it could not know and crossed.
		ASKED BY THE ROAD A JOB TAKES (kProbeMessage in the .cpp says why a sent message cannot answer this).
		Waits at most until the oldest probe still untaken is patienceMs old, and always gives this one a moment. Safe from any
		thread but the main one, which would wait for itself; it blocks for that long, so a caller on the listening thread must
		be able to afford the limit.
		@param patienceMs IN how long a probe may go untaken before the answer is no.
		@param untakenMs OUT with false: how long the oldest probe has gone untaken.
		@return true when one was taken, or there is nothing to judge by (no window, a post that failed). */
	bool TakesPostedWork(unsigned long long patienceMs, unsigned long long& untakenMs);

	/** Asks the main thread to raise the menu-bar notification. IT WAITS FOR IT.

		THIS CONTRACT WAS THE OPPOSITE UNTIL 2026-08-30, AND THE OLD WORDS ARE WORTH QUOTING
		 BECAUSE THEY WOULD STILL BE BELIEVED: "AND RETURNS WITHOUT WAITING", "Nothing here can
		 block", "A DROPPED POST IS ACCEPTABLE". All three were true of a POSTED message and none
		 of them is true now. The message is SENT, because a posted one is never delivered while
		 ExtendScript holds the main thread (measured: 0 of 20 posted, 20 of 20 sent), and a
		 notification that arrives only after the wait it describes is not a notification.

		SO EVERY CALLER MUST BE ABLE TO AFFORD THE WAIT - up to kMenuBarSendMs, and about 25ms
		 when the far side is healthy. The callers today: NoteBusy and PokeBusy on the WORKER,
		 which is waiting anyway and is calling precisely to give the UI half a turn; the door
		 being opened or closed on the MAIN thread, where this runs inline instead; the client
		 watch's announcement on a THREAD-POOL thread (KIDMCPClientWatch.cpp, queued there for
		 this reason); and ListenLoop's failure path on the LISTENING thread - the one exception
		 below, allowed because that thread is ending and is not ending under Stop().
		DO NOT CALL IT FROM THE LISTENING THREAD WHILE IT IS SERVING. That thread's whole value
		 is that it keeps answering GET /status while the main thread does not; blocking it here
		 would make the instrument that reports a jam the jam's first casualty. The old contract
		 invited exactly that, in as many words.

		STILL ONE-WAY IN THE SENSE THAT MATTERS: nothing is brought back and no failure is
		 reported. The caller has already recorded what changed (KIDMCPMenuBar); all that is left
		 is for a thread allowed to touch a menu to act on it. If the window is gone the plug-in is
		 shutting down, and a menu bar in a closing application has no reader.

		Safe from any thread. On the main thread it does the work inline rather than sending to
		itself. */
	void RaiseMenuBarChanged();

	/** Asks whatever script is running to stop, and reports what was found and tried - the cancel_script
		tool and GET /cancel.

		IT BEGAN AS AN EXPERIMENT (2026-08-30) and was measured to work: four shapes,
		 while(true) with nothing of InDesign's inside it among them, all stopped in three to five seconds,
		 because ExtendScript checks for the cancel between statements. The full account is at kCancelMessage
		 in the .cpp.

		CALLED FROM THE LISTENING THREAD, which is the only thread still answering when a script
		 has the main thread - so the request travels by SENT message, the one kind measured to
		 arrive under those conditions.

		It blocks for up to three seconds. Do not call it from a path that must stay quick.
		@param out OUT what was surveyed and what the cancel returned; never empty.
		@param onlyTag IN 0 (cancel_script, GET /cancel): whatever script is running, anybody's. Otherwise a request
		       tag (SetRequestTag): cancel only while THAT request's job is the one running on the main thread
		       (2026-10-12, for notifications/cancelled - a client giving up on its own request must not stop a
		       script somebody else started over COM).
		@return (2026-11-05, for KIDMCPScriptStop, which asks again until it is) true when the main thread took the request -
		        whatever it then found; false when it was not delivered (one long call the main thread is inside, no crossing
		        window, the plug-in shutting down). */
	bool RequestCancel(std::string& out, unsigned long long onlyTag = 0);

	/** (2026-11-05) What is running on the main thread now, as KIDMCPScriptStop asks it before it puts up its window. */
	struct Running
	{
		Running() : fServersJob(false), fServersEngine(false) {}
		std::string	fEngine;		///< the first running engine that is not this server's ("main": the Scripts panel's); empty: none
		std::string	fFile;			///< that engine's running script's file name (UTF-8); empty when it has none (a script's text)
		bool		fServersJob;	///< one of this server's jobs is executing on the main thread now
		bool		fServersEngine;	///< this server's own engine is running a script
		std::vector<std::pair<uint32, uint32> >	fStopKeys;	///< IKIDMCPUiReader::StopScriptKeys: (VK_*, MOD_*) each
		std::vector<std::string>				fStopKeysSpelled;	///< the same keys as the Keyboard Shortcuts dialog spells them
	};

	/** (2026-11-05) Asks the main thread what runs - RequestCancel's road and its survey of every ExtendScript engine, with no
		cancel: a SENT message, which a script holding the main thread still takes between its statements (kCancelMessage in the
		.cpp). The keys "Stop the Running Script" has are read there too - shortcuts are the UI half's, read on the main thread.
		Safe from any thread but the main one; it blocks for up to timeoutMs.
		@return false when the main thread did not take the question in time (one long call it is inside) or there is no
		        crossing window; true otherwise, out.fEngine empty when no engine said it was running. */
	bool RunningScript(Running& out, unsigned long timeoutMs);

	/** (2026-10-12) Names the request the calling thread is working on, so that every crossing it makes for that
		request carries the name - 0 when it is between requests. THE HTTP WORKER ONLY, which is the one thread
		that crosses (KIDMCPHttp's WorkLoop sets it around each request). Withdraw and RequestCancel take the name,
		so a cancellation reaches only the request it was meant for, never the one after it. */
	void SetRequestTag(unsigned long long tag);

	/** (2026-10-12) Takes back the job of request `tag` if it is still waiting for the main thread - it has not
		started, and now never will - and wakes its waiter with a failed result that says so. The answer to
		notifications/cancelled for a request whose work has not begun. Safe from any thread.
		@return true when it was taken back; false when no job of that request is waiting (it is running, it has
		        finished, or it never crossed). */
	bool Withdraw(unsigned long long tag, std::string& out);

	/** (2026-10-12) The answer of a job the main thread FINISHED AFTER ITS CALLER HAD STOPPED WAITING - a dialog held it
		past the two seconds, or nothing came back in fifty - taken once, then cleared. WHY: the work is never cancelled
		when the wait gives up, and the main thread goes on to write the whole answer - the script's value and its verify
		block - into a reply nobody reads. Measured that day: alert() in a script, answered after the call had returned,
		and what the script did next was reported nowhere. Safe from any thread.
		ONE CLIENT'S, KEPT FOR THAT CLIENT (2026-11-09): a client read in its own answer the late answer of ours - an
		 invoke_action that had left the Document Setup dialog open - and ours never came back to us. Kept by the client's
		 process its request names (CallerOf), and taken only by a call of the same.
		@param caller IN the client asking now (CallerOf its request; 0 when it names none - then the late answers of no one).
		@param request OUT the JSON-RPC request it answers.
		@param response OUT its answer, as JSON-RPC.
		@param secondsAgo OUT how long ago it finished.
		@param more OUT how many other late answers were overwritten by this one since the last take.
		@return false when there is none. */
	bool TakeLateAnswer(unsigned long caller, std::string& request, std::string& response, unsigned long long& secondsAgo, int& more);

	/** The client's process a request names - "kidmcpCaller", which the HTTP door writes first into each request's object
		(KIDMCPHttp's WithCaller, 2026-11-09) - or 0 when it names none. Safe from any thread. */
	unsigned long CallerOf(const std::string& request);

	/** (2026-11-15) THE CALL A WAIT GAVE UP ON, ASKED FOR BY ITS NUMBER. Its late answer rides on the same client's next
		answer, once (TakeLateAnswer) - and a script that makes each call from a process of its own, or reads a value alone,
		never saw it: a regression's fifty-second script ended twelve seconds after its call had returned, and what it had
		made was told to nobody. The number is the request's tag (RequestTag - the answer that gave up says it); the last
		sixteen calls that stopped waiting are kept, and read as often as asked. Safe from any thread.
		@param tag IN the call's number - or 0 (2026-11-24) for the NEWEST call that stopped waiting: a caller that lost the
		       number (the ScriptUI test of that day searched 1 to 3000 for it) still gets its answer.
		@param response OUT its answer as JSON-RPC, when it has ended - empty when its crossing failed.
		@param secondsAgo OUT how long ago it ended.
		@param which OUT (optional) the number of the call answered for - the one asked, or the newest for 0.
		@return 0 no call of that number is kept (for 0: none at all), 1 it is still running or waiting to run, 2 it has ended. */
	int LateCall(unsigned long long tag, std::string& response, unsigned long long& secondsAgo, unsigned long long* which = nullptr);

	/** The tag of the request the HTTP worker is working on (SetRequestTag), 0 when none. */
	unsigned long long RequestTag();

}

#endif // __KIDMCPCrossing_h__

// End, KIDMCPCrossing.h.
