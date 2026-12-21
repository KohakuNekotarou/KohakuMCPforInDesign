//========================================================================================
//
//  Kohaku MCP for Adobe InDesign - IDs for the MODEL half (KIDMCP).
//
//  This plug-in is the non-UI side of Kohaku MCP for Adobe InDesign, and it is where nearly everything is:
//  the HTTP door, every tool behind it, the scripting DOM (app.kes*) and the instruments. The UI
//  half (KIDMCPUI) holds only what needs a person in front of it - the menu-bar column and its
//  items, the blue pencil, and the few implementations that need WidgetBin.lib.
//
//  WHY THERE ARE TWO PLUG-INS AT ALL: a UI plug-in's bosses are invisible - nil, with no
//  warning - to work running on a background thread, and a model plug-in must not drive UI.
//  This server's state is
//  written from threads that are not the main one - the listening thread, the worker, the pipe's
//  thread, an asynchronous PDF export's - so it lives on the model side; menus, widgets and
//  actions live in KIDMCPUI. Dependency runs one way: KIDMCPUI -> KIDMCP.
//
//========================================================================================

#ifndef __KIDMCPID_h__
#define __KIDMCPID_h__

#include "SDKDef.h"

#include "KIDMCPBoundaryID.h"	// kKIDMCPCompanyKey / kKIDMCPProductName / kKIDMCPVersion / kKIDMCPAuthor / kKIDMCPPluginName / kKIDMCPPrefix / kKIDMCPPluginID - shared with KIDMCPUI

// Plug-in:
#define kKIDMCPFileName		"KohakuMCPforInDesign"		// Base name of the build output: KohakuMCPforInDesign.pln and its "(KohakuMCPforInDesign Resources)" folder. MUST match the vcxproj TargetName in all four configurations - the SDK's stock TargetName would append ".sdk", and leaving that in place means two plug-ins on disk fighting over one set of IDs.



// ClassIDs:
/** Starts and retires what this half runs, on the main thread only: a startup/shutdown service in
	a MODEL plug-in is called on the startup and shutdown of EVERY background thread unless it says
	otherwise, and the saying-otherwise is kCMainThreadStartupShutdownProviderImpl, in the resource,
	not a guard inside Shutdown().
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPStartupShutdownBoss, kKIDMCPPrefix + 0)
/** Serves what this half publishes to scripting, through the Provider blocks of KIDMCP.fr that name
	it (Caption Setup and a font's measures have providers of their own). Derives from
	kBaseScriptProviderBoss in KIDMCP.fr - a script provider gets its
	dispatch machinery from that parent, the same way an action component gets its from
	kBaseActionComponentBoss. With kInvalidClass instead everything loads, the object can even be
	created, and no work is ever handed to it.
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPScriptProviderBoss, kKIDMCPPrefix + 1)
// kKIDMCPPrefix + 2 WAS kKIDMCPAlertStateBoss (2026-08-25 to 2026-10-11). RETIRED, NOT FREE.
/** Lets KIDMCPUI open and close the HTTP door: the listener is model-side (it must keep working with no UI
	at all), the menu item that toggles it is UI-side, and two DLLs cannot share a function. UI -> model only.
	No parent class, and that is right here: this boss is asked for one interface of ours by
	name rather than handed work by a manager, so there is nothing for a parent to supply
	(unlike an action component or a script provider - see kKIDMCPScriptProviderBoss above).
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPHttpControlBoss, kKIDMCPPrefix + 3)
// kKIDMCPPrefix + 4 WAS kKIDMCPDeferIdleTaskBoss (2026-08-25 to 2026-10-11). RETIRED, NOT FREE. (What it measured: an
//  idle task runs BETWEEN THE STATEMENTS of an executing script, so it is the wrong shape for a thread crossing.)

/** The command watcher (KIDMCPCmdWatch.h). Holds Adobe's IID_ICOMMANDINTERCEPTOR and nothing of
    our own, because the command processor asks for that interface by name and never for a boss.
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPCmdWatchBoss, kKIDMCPPrefix + 5)

/** The document/lifecycle watcher (KIDMCPDocWatch.h). Holds Adobe's IID_IK2SERVICEPROVIDER and
    IID_IRESPONDER, the pair every signal responder needs - the provider names which signals this
    boss answers, the responder answers them.
    WHY A SECOND WATCHER AT ALL, next to kKIDMCPCmdWatchBoss. A command interceptor is handed
    commands, and a document being created is not reported as one: measured 2026-08-27, a single
    documents.add() ran 351 commands, all of them building the CONTENTS, none of them naming the
    document that had just come into being. An interceptor runs BEFORE each command, so it cannot
    name what that command is about to create. Signals fire after the fact and carry the document.
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPDocWatchBoss, kKIDMCPPrefix + 6)
/** Lets KIDMCPUI turn the real-input switch on and off. Same arrangement as kKIDMCPHttpControlBoss
	and for the same reason: the state has to live model-side because the TOOL runs there, the menu
	item that toggles it is UI-side, and two DLLs cannot share a variable. UI -> model only.
	kInvalidClass, again because KIDMCPUI creates this BY NAME and asks for one interface of ours.
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPInputControlBoss, kKIDMCPPrefix + 7)
/** The database dirty watcher (KIDMCPDirtyWatch.h): it names the pages a change recomposed, and is
	the hand-driven probe behind app.kmcpDirty.
	kInvalidClass, like the command watcher and for the same reason: we create it by name and hand
	the interface straight to IDataBase::AttachDataObserver. Nothing looks it up, so it inherits
	nothing.
	IT HOLDS AN IID OF OURS RATHER THAN ADOBE'S, unlike kKIDMCPCmdWatchBoss which holds
	IID_ICOMMANDINTERCEPTOR. There is no IID for IDatabaseObserver anywhere in the SDK - the whole
	interface has no id and no usage example - so the boss needs a name of our own to be asked for.
*/
DECLARE_PMID(kClassIDSpace, kKIDMCPDirtyWatchBoss, kKIDMCPPrefix + 8)
// kKIDMCPPrefix + 9 WAS kKIDMCPDiffMethodBoss (2026-09-01 to 2026-09-02). RETIRED, NOT FREE: a saved
//  workspace or a script that still names the number must not find something else behind it.
/** Lets KIDMCPUI move the task-start copy to now, from a menu item. Same arrangement as
	kKIDMCPHttpControlBoss: the copy is model-side, the menu is UI. See IKIDMCPTaskControl.h. */
DECLARE_PMID(kClassIDSpace, kKIDMCPTaskControlBoss, kKIDMCPPrefix + 10)
/** The mark tool's global text adornment, BACKGROUND pass: the wash under the characters. A boss
	names one draw priority, so the wash (under the glyphs) and everything else (over them) are two
	bosses on one implementation, which tells them apart by ::GetClass. See KIDMCPMarkTextAdornment.cpp. */
DECLARE_PMID(kClassIDSpace, kKIDMCPMarkTextBackBoss, kKIDMCPPrefix + 11)
/** The same adornment, FOREGROUND pass: wavy / strike / caret, the badge and the label. */
DECLARE_PMID(kClassIDSpace, kKIDMCPMarkTextFrontBoss, kKIDMCPPrefix + 12)
/** The mark tool's global page item adornment: boxes around items and rectangles, drawn once per
	spread. Registered on the session's IID_IGLOBALPAGEITEMADORNMENTLIST, so it is attached to nothing
	in the document. See KIDMCPMarkPageAdornment.cpp. */
DECLARE_PMID(kClassIDSpace, kKIDMCPMarkPageAdornmentBoss, kKIDMCPPrefix + 13)
/** Registers the boss above once per execution context (kCStartupShutdownProviderImpl, NOT the
	main-thread-only provider kKIDMCPStartupShutdownBoss uses): the registration does not cross
	threads, and a plain provider is what runs on every thread. */
DECLARE_PMID(kClassIDSpace, kKIDMCPMarkPageAdornmentStartupBoss, kKIDMCPPrefix + 14)
/** What the UI half's blue pencil hands its strokes to (IKIDMCPPencilControl.h, 2026-09-06). The
	same arrangement as kKIDMCPHttpControlBoss: an interface on a model boss, created by name. */
DECLARE_PMID(kClassIDSpace, kKIDMCPPencilControlBoss, kKIDMCPPrefix + 15)
/** The one command behind the Blue Pencil's Undo/Redo (KIDMCPPencilUndo.cpp): a stroke's number
	enters the document's alive set (IIntData = the number, IBoolData = true) or leaves it (false).
	Holds Adobe's IID_ICOMMAND and the two stock data interfaces; nothing of our own to name. */
DECLARE_PMID(kClassIDSpace, kKIDMCPPencilAliveCmdBoss, kKIDMCPPrefix + 16)
/** A text_focus mark's text focus (KIDMCPTextFocus.cpp, 2026-10-28): kTextFocusBoss with IID_ITEXTFOCUS replaced - another plug-in's code
	and another plug-in's code, the same shape - so the person's Undo and Redo put it back. Never
	persisted: a focus lives in memory only. */
DECLARE_PMID(kClassIDSpace, kKIDMCPTextFocusBoss, kKIDMCPPrefix + 18)
/** A keep store (KIDMCPKeep.cpp, 2026-10-28): a data exchange controller of our own whose scrap database holds one kept
	copy - kKIDMCPTaskStoreBoss's shape, one store a copy. Created by name with CreateObject2,
	never registered with the clipboard or a drag. */
DECLARE_PMID(kClassIDSpace, kKIDMCPKeepStoreBoss, kKIDMCPPrefix + 19)
/** Caption Setup in the DOM (2026-11-01, KIDMCPCaptionPrefs.cpp): the preferences object's provider, the lines' provider, and a line's proxy object. */
DECLARE_PMID(kClassIDSpace, kKIDMCPCaptionPrefsProviderBoss, kKIDMCPPrefix + 20)
DECLARE_PMID(kClassIDSpace, kKIDMCPCaptionLinesProviderBoss, kKIDMCPPrefix + 21)
DECLARE_PMID(kClassIDSpace, kKIDMCPCaptionLineScriptBoss, kKIDMCPPrefix + 22)
DECLARE_PMID(kClassIDSpace, kKIDMCPSetCaptionPrefsCmdBoss, kKIDMCPPrefix + 23)
DECLARE_PMID(kClassIDSpace, kKIDMCPFontMetricsProviderBoss, kKIDMCPPrefix + 24)
// The text edits seen as they are made (2026-11-03, KIDMCPTextEvents.cpp) - a post-process service of the text commands.
DECLARE_PMID(kClassIDSpace, kKIDMCPTextEditRecorderBoss, kKIDMCPPrefix + 25)
// A date text variable's Japanese era calendar set in a command of this plug-in's own (2026-11-03, dateVariablePreference.kesEmperorDate):
// InDesign's own change command takes a ChangeVariableInfo, whose definition is not in the SDK.
DECLARE_PMID(kClassIDSpace, kKIDMCPSetEmperorDateCmdBoss, kKIDMCPPrefix + 26)
// A placed Photoshop file's applied layer comp recorded in a command of this plug-in's own (2026-11-08, image.kesLayerComp -
// KIDMCPLayerComps.cpp): InDesign's kChangeVisibleLayersCmdBoss shows a comp's layers but does not record which comp it is.
DECLARE_PMID(kClassIDSpace, kKIDMCPSetLayerCompCmdBoss, kKIDMCPPrefix + 27)
// The task start as a step of the undo history (2026-11-08, KIDMCPTaskStartUndo.cpp): "Start Task (hh:mm:ss)" in Edit > Undo and
// InDesign 2026's History panel - the document's task-start number in a snapshot on kDocBoss.
DECLARE_PMID(kClassIDSpace, kKIDMCPTaskStartCmdBoss, kKIDMCPPrefix + 28)
// Which database an execution context exports a PDF from (2026-11-10, KIDMCPMarkPageAdornment.cpp): the marks that print
// are found for an asynchronous export's clone through it.
DECLARE_PMID(kClassIDSpace, kKIDMCPMarkExportSetupBoss, kKIDMCPPrefix + 29)
// A text on a path's brackets set (2026-11-12, KIDMCPFormulaPath.cpp): the SDK has IMainItemTOPData::SetAbscissae and no command
// that calls it - a path that grows (pageItem.kesDrawPart) takes its text along through this one.
DECLARE_PMID(kClassIDSpace, kKIDMCPSetPathTextEndsCmdBoss, kKIDMCPPrefix + 30)
// Python as one of InDesign's scripting languages (2026-11-13, KIDMCPPythonLang.cpp): the language's script manager, its one
// engine and its runner - a .py in the Scripts panel is run by it.
DECLARE_PMID(kClassIDSpace, kKIDMCPPythonMgrBoss, kKIDMCPPrefix + 31)
// A function of a Python script's, as InDesign holds one (2026-11-14, KIDMCPPythonLang.cpp): an event's listener is called back
// through it - each of InDesign's own languages has such a boss.
DECLARE_PMID(kClassIDSpace, kKIDMCPPythonFunctorBoss, kKIDMCPPrefix + 32)
// A kesOnCommand job as InDesign holds its listener's function (2026-11-16, KIDMCPCommandEvents.cpp): a functor of this plug-in's
// own whose context is the Python language's engine, so InDesign calls this plug-in's runner, which calls the person's function
// only for the commands the job named.
DECLARE_PMID(kClassIDSpace, kKIDMCPCommandJobBoss, kKIDMCPPrefix + 33)
// Repeat Last Action's model half (2026-11-17): the switch's kept state and the last style a person applied, for the UI half -
// IKIDMCPRepeatControl.h.
DECLARE_PMID(kClassIDSpace, kKIDMCPRepeatControlBoss, kKIDMCPPrefix + 34)
// The click events (2026-12-11): the UI half's door to kesAfterDoubleClick / kesAfterMiddleClick - IKIDMCPClickControl.h. Both
// editions have the events, so it stands outside the scripts-only cut.
DECLARE_PMID(kClassIDSpace, kKIDMCPClickControlBoss, kKIDMCPPrefix + 35)
// What InDesign skipped reading an IDML or a snippet (2026-12-17): the INX manager's error handler - KIDMCPImportProblems.cpp.
// Both editions.
DECLARE_PMID(kClassIDSpace, kKIDMCPINXErrorHandlerBoss, kKIDMCPPrefix + 36)
// next free ClassID: kKIDMCPPrefix + 37

// InterfaceIDs:
// kKIDMCPPrefix + 0 WAS IID_IKIDMCPALERTSTATE - RETIRED, NOT FREE (2026-10-11, with kKIDMCPAlertStateBoss).
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPHTTPCONTROL, kKIDMCPPrefix + 1)
// What the menu-bar column should currently be called, and the PROTOCOL the UI half observes to
// hear that it changed. Both roles, one id: ISubject::Change takes a protocol PMIID, and using
// the interface's own id is how an observer says "tell me about THIS, not about everything else
// on the session". See IKIDMCPMenuBarState.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPMENUBARSTATE, kKIDMCPPrefix + 2)
// Whether this server may move the real pointer and synthesise keystrokes. OFF unless a person
// turns it on from the menu. See IKIDMCPInputControl.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPINPUTCONTROL, kKIDMCPPrefix + 3)
// Reading and firing MENU ACTIONS, which is UI work and therefore lives in the UI half - added to
// kSessionBoss from there, queried from here, and nil when the UI plug-in is absent or when the
// asking thread is a background one. THE ID IS THE MODEL HALF'S even though the implementation is
// the UI half's, and that is the same shape as IID_IKIDMCPMENUBARSTATE in reverse: the id belongs
// to whoever has to NAME it in order to ask. See IKIDMCPActionQuery.h for what asking it cost to
// learn (six crashes, 2026-08-29).
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPACTIONQUERY, kKIDMCPPrefix + 4)
// The name kKIDMCPDirtyWatchBoss is asked for by. IT NAMES NO HEADER OF OURS, which is unusual
// and correct: what comes back is Adobe's IDatabaseObserver, an interface that has no IID of its
// own anywhere in the SDK. The id is ours because somebody has to name it in order to ask, exactly
// like IID_IKIDMCPACTIONQUERY above whose implementation is the other plug-in's.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPDIRTYWATCH, kKIDMCPPrefix + 5)
// The document windows and the palette tree for the model half - layout_windows, goto, a document
// brought forward, the panel tool (IKIDMCPWindowQuery.h has the list).
// THE SAME ARRANGEMENT AS IID_IKIDMCPACTIONQUERY ABOVE, and for a reason of the same kind: the
// predicates that pick out layout windows are WIDGET_DECL, so the work has to happen where
// WidgetBin.lib is linked - the UI half - while the id belongs here because this half is the one
// that has to name it in order to ask. See IKIDMCPWindowQuery.h for what was measured first.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPWINDOWQUERY, kKIDMCPPrefix + 6)
// kKIDMCPPrefix + 7 WAS IID_IKIDMCPPROGRESS (2026-08-31 to 2026-10-13) and + 8 IID_IKIDMCPDIFFMETHOD
//  (2026-09-01 to 2026-09-02). RETIRED, NOT FREE.
// "The task starts now", said by a person from the menu. See IKIDMCPTaskControl.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPTASKCONTROL, kKIDMCPPrefix + 9)
/** Opening and closing the trees in a panel - implemented in the UI half (IKIDMCPTreeControl.h).

	THE SAME ARRANGEMENT AND THE SAME REASON AS IID_IKIDMCPWINDOWQUERY: it is the linker. NodeID,
	which ITreeViewMgr::ExpandNode takes, has its constructor in the widget library, and that
	library is not in MODEL_PLUGIN_LINKLIST. Measured 2026-09-04 by writing it in the model half
	and watching LNK2019 - and the failed link removed the model's .pln, so InDesign came up with
	the UI half alone and refused to load it. */
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPTREECONTROL, kKIDMCPPrefix + 10)

// kKIDMCPPrefix + 11 WAS IID_IKIDMCPVERIFYSWITCH (2026-09-04 to 2026-12-20): the menu's way to "verify every change", a
//  person's switch over whether a script's call was reported. A call always reports now (KIDMCPMcpCall.cpp). RETIRED, NOT FREE.
// The blue pencil's way into the ledger, for the UI half (IKIDMCPPencilControl.h).
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPPENCILCONTROL, kKIDMCPPrefix + 12)
// Which of the person's Blue Pencil strokes are alive - the snapshot interface on kDocBoss that
// puts them in Undo/Redo (IKIDMCPPencilUndo.h, 2026-09-06).
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPPENCILUNDO, kKIDMCPPrefix + 13)
// InDesign's own user interface READ - panels, dialogs, widgets, the keyboard's holder, the canvas, the front layout
// view - implemented in the UI half and queried from here (IKIDMCPUiReader.h, 2026-10-24). The same arrangement as
// IID_IKIDMCPWINDOWQUERY, and for the guide's reason rather than the linker's: these readings call UI components.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPUIREADER, kKIDMCPPrefix + 14)
// The lazy observer on a document's subject that tells kesAfterTextChange (2026-11-03, KIDMCPTextEvents.cpp) - an IID of
// our own, as another plug-in's story follow observer has: kDocBoss carries other people's IID_IOBSERVER.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPTEXTEVENTSOBSERVER, kKIDMCPPrefix + 15)
// "Save Debug Info on This PC" (2026-11-07, for Exchange: whatever this plug-in writes to the PC only when the menu
// says so - IKIDMCPFileSwitch.h). On kKIDMCPHttpControlBoss, beside the verify switch.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPFILESWITCH, kKIDMCPPrefix + 16)
// The command log (2026-11-08 - KIDMCPLog.h): what the UI half's log dialog reads it through (IKIDMCPLogReader.h). On
// kSessionBoss, where both editions' log window finds it (2026-12-13; until then on kKIDMCPHttpControlBoss).
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPLOGREADER, kKIDMCPPrefix + 17)
// The task start's step in the undo history (2026-11-08 - KIDMCPTaskStartUndo.h): a snapshot on kDocBoss, the document's
// task-start number, which Undo and Redo put back.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPTASKSTARTUNDO, kKIDMCPPrefix + 18)
// The command event (2026-11-09 - KIDMCPCommandEvents.cpp): a regular observer on the document's subject under IID_ICOMMANDMGR,
// where the CommandMgr tells each command's Before and After Do.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPCOMMANDEVENTSOBSERVER, kKIDMCPPrefix + 19)
// ... and its undo and redo (2026-11-16): a regular observer on kSessionBoss, on the command processor's subject under
// IID_ICMDHISTORY from the first document to shutdown (kesAfterTextChange asks it too - 2026-12-13).
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPHISTORYOBSERVER, kKIDMCPPrefix + 20)
// Repeat Last Action (2026-11-17): the interface the UI half asks - and the PROTOCOL of kKIDMCPRepeatChangedMessage on the
// session, the same two roles in one id as IID_IKIDMCPMENUBARSTATE. IKIDMCPRepeatControl.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPREPEATCONTROL, kKIDMCPPrefix + 21)
// (kKIDMCPPrefix + 22 was IID_IKIDMCPSCREENSWITCH, "Allow Screen Capture" - 2026-11-23 to 11-24, retired with the screen copy.
//  Not given again: a settings file or a saved state of the day may still name it.)
// The click events (2026-12-11) - IKIDMCPClickControl.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPCLICKCONTROL, kKIDMCPPrefix + 23)
// "Save a Copy at Each Task Start" (2026-12-18 - IKIDMCPCopySwitch.h). On kKIDMCPHttpControlBoss, beside the file switch.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPCOPYSWITCH, kKIDMCPPrefix + 24)
// "Let the AI Keep Helper Scripts" (2026-12-19 - IKIDMCPHelperSwitch.h). On kKIDMCPHttpControlBoss, beside the copy switch.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPHELPERSWITCH, kKIDMCPPrefix + 25)
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPSOUNDSWITCH, kKIDMCPPrefix + 26)		// (2026-12-21) Sound When a Job Ends - IKIDMCPSoundSwitch.h
// next free InterfaceID: kKIDMCPPrefix + 27

// MessageIDs:
// The one thing the model half broadcasts: "what the menu-bar column should say has changed."
// It carries no payload - a notification says THAT something changed, and the observer asks
//  WHAT through IKIDMCPMenuBarState. Putting the value in the message would give the UI half two
//  sources for the same fact, and they drift.
DECLARE_PMID(kMessageIDSpace, kKIDMCPMenuBarChangedMessage, kKIDMCPPrefix + 0)
// The second (2026-11-17): "a person applied a style Repeat Last Action recorded" - no payload either; the UI half asks
// IKIDMCPRepeatControl.
DECLARE_PMID(kMessageIDSpace, kKIDMCPRepeatChangedMessage, kKIDMCPPrefix + 1)
// The third (2026-11-17, the re-check): "a document is closing" (its kBeforeCloseDoc) - changedBy is its IDataBase*, an address
// the UI half compares and never follows: Repeat Last Action's styles of that document go at once, before the address can be
// the next document's.
DECLARE_PMID(kMessageIDSpace, kKIDMCPRepeatClosingMessage, kKIDMCPPrefix + 2)
// The fourth (2026-11-17): "a person cleared the text's overrides with a command of no action" (a style panel's Clear Overrides
// button) - no payload; the UI half asks IKIDMCPRepeatControl::LastClearStrand.
DECLARE_PMID(kMessageIDSpace, kKIDMCPRepeatClearedMessage, kKIDMCPPrefix + 3)
// next free MessageID: kKIDMCPPrefix + 4

// ImplementationIDs:
DECLARE_PMID(kImplementationIDSpace, kKIDMCPStartupShutdownImpl, kKIDMCPPrefix + 0)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPScriptProviderImpl, kKIDMCPPrefix + 1)
// kKIDMCPPrefix + 2 WAS kKIDMCPAlertStateImpl - RETIRED, NOT FREE (2026-10-11, with its boss above).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPHttpControlImpl, kKIDMCPPrefix + 3)
// kKIDMCPPrefix + 4 WAS kKIDMCPDeferIdleTaskImpl - RETIRED, NOT FREE (2026-10-11, with its boss above).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCmdWatchImpl, kKIDMCPPrefix + 5)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPDocWatchServiceProviderImpl, kKIDMCPPrefix + 6)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPDocWatchResponderImpl, kKIDMCPPrefix + 7)
// Added to kSessionBoss, so there is exactly one and it lives as long as the application.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMenuBarStateImpl, kKIDMCPPrefix + 8)
// The switch that lets send_input move the real pointer. See IKIDMCPInputControl.h.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPInputControlImpl, kKIDMCPPrefix + 9)
// The database dirty watcher. See KIDMCPDirtyWatch.h.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPDirtyWatchImpl, kKIDMCPPrefix + 10)
// kKIDMCPPrefix + 11 WAS kKIDMCPDiffMethodImpl (2026-09-01 to 2026-09-02). RETIRED with the boss.
// The menu's way to the task-start copy. See IKIDMCPTaskControl.h.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPTaskControlImpl, kKIDMCPPrefix + 12)
// kKIDMCPPrefix + 13 WAS kKIDMCPVerifySwitchImpl (2026-09-04 to 2026-12-20). RETIRED with its interface.
// The mark tool (KIDMCPMarkTextAdornment.cpp / KIDMCPMarkPageAdornment.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMarkTextBackImpl, kKIDMCPPrefix + 14)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMarkTextFrontImpl, kKIDMCPPrefix + 15)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMarkPageAdornmentImpl, kKIDMCPPrefix + 16)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMarkPageAdornmentStartupImpl, kKIDMCPPrefix + 17)
// The blue pencil's bridge (KIDMCPPencilControl.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPencilControlImpl, kKIDMCPPrefix + 18)
// The Blue Pencil in Undo/Redo (KIDMCPPencilUndo.cpp): the snapshot interface on kDocBoss, and
// the command that changes it.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPencilUndoImpl, kKIDMCPPrefix + 19)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPencilAliveCmdImpl, kKIDMCPPrefix + 20)
// A text_focus mark's IID_ITEXTFOCUS (KIDMCPTextFocus.cpp, 2026-10-28) - a CViewInterface, CREATE_VIEW_PMINTERFACE.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPTextFocusImpl, kKIDMCPPrefix + 22)
// A keep store's controller (KIDMCPKeep.cpp, 2026-10-28).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPKeepStoreImpl, kKIDMCPPrefix + 23)
// Caption Setup in the DOM (2026-11-01, KIDMCPCaptionPrefs.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCaptionPrefsProviderImpl, kKIDMCPPrefix + 24)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCaptionLinesProviderImpl, kKIDMCPPrefix + 25)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCaptionLineScriptImpl, kKIDMCPPrefix + 26)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPSetCaptionPrefsCmdImpl, kKIDMCPPrefix + 27)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPFontMetricsProviderImpl, kKIDMCPPrefix + 28)
// kesAfterTextChange (2026-11-03, KIDMCPTextEvents.cpp): the document's observer and the edits' recorder.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPTextEventsObserverImpl, kKIDMCPPrefix + 29)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPTextEditRecorderImpl, kKIDMCPPrefix + 30)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPSetEmperorDateCmdImpl, kKIDMCPPrefix + 31)
// "Save Debug Info on This PC" (2026-11-07, KIDMCPFileSwitch.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPFileSwitchImpl, kKIDMCPPrefix + 32)
// The command log's reader (2026-11-08, KIDMCPLogReader.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPLogReaderImpl, kKIDMCPPrefix + 33)
// A placed Photoshop file's applied layer comp (2026-11-08, KIDMCPLayerComps.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPSetLayerCompCmdImpl, kKIDMCPPrefix + 34)
// The task start's step in the undo history (2026-11-08, KIDMCPTaskStartUndo.cpp): the snapshot and its command.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPTaskStartUndoImpl, kKIDMCPPrefix + 35)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPTaskStartCmdImpl, kKIDMCPPrefix + 36)
// The command event's observer (2026-11-09, KIDMCPCommandEvents.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCommandEventsObserverImpl, kKIDMCPPrefix + 37)
// The PDF export setup events' receiver (2026-11-10, KIDMCPMarkPageAdornment.cpp) - IPDFExportSetupProvider.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMarkExportSetupImpl, kKIDMCPPrefix + 38)
// The marks' adornment declares transparency to the flattener while an export is on (2026-11-10) - IAdornmentFlattenerUsage.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPMarkFlattenerUsageImpl, kKIDMCPPrefix + 39)
// A text on a path's brackets set (2026-11-12, KIDMCPFormulaPath.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPSetPathTextEndsCmdImpl, kKIDMCPPrefix + 40)
// Python as a scripting language (2026-11-13, KIDMCPPythonLang.cpp) - IScriptManager, IScriptEngine, IScriptRunner.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPythonManagerImpl, kKIDMCPPrefix + 41)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPythonEngineImpl, kKIDMCPPrefix + 42)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPythonRunnerImpl, kKIDMCPPrefix + 43)
// A function of a Python script's (2026-11-14, KIDMCPPythonLang.cpp) - IScriptCoreFunctor.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPPythonFunctorImpl, kKIDMCPPrefix + 44)
// A kesOnCommand job's functor (2026-11-16, KIDMCPCommandEvents.cpp) - IScriptCoreFunctor.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCommandJobFunctorImpl, kKIDMCPPrefix + 45)
// The command event's undo and redo (2026-11-16, KIDMCPCommandEvents.cpp) - the observer of the command processor's subject.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPHistoryObserverImpl, kKIDMCPPrefix + 46)
// Repeat Last Action's model half (2026-11-17) - IKIDMCPRepeatControl.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPRepeatControlImpl, kKIDMCPPrefix + 47)
// (kKIDMCPPrefix + 48 was kKIDMCPScreenSwitchImpl - retired 2026-11-24 with the screen copy; not given again.)
// The click events (2026-12-11) - IKIDMCPClickControl, KIDMCPClickEvents.cpp.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPClickControlImpl, kKIDMCPPrefix + 49)
// What InDesign skipped reading an IDML or a snippet (2026-12-17) - IINXErrorHandler, KIDMCPImportProblems.cpp.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPINXErrorHandlerImpl, kKIDMCPPrefix + 50)
// "Save a Copy at Each Task Start" (2026-12-18, KIDMCPTaskCopy.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPCopySwitchImpl, kKIDMCPPrefix + 51)
// "Let the AI Keep Helper Scripts" (2026-12-19, KIDMCPHelpers.cpp).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPHelperSwitchImpl, kKIDMCPPrefix + 52)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPSoundSwitchImpl, kKIDMCPPrefix + 53)	// (2026-12-21) KIDMCPJobSound.cpp
// next free ImplementationID: kKIDMCPPrefix + 54

// Resource IDs:
/** The icon a .py has in the Scripts panel (KIDMCP.fr; the runner's GetFileIcon): PNGA / PNGAD at 16, +kHIDPIIconOffset
	at 32, +kHIDPIIconOffset150 at 24, and SVGA / SVGAD. The only picture this half of the plug-in carries. */
#define kKIDMCPPythonFileIconRsrcID	1040

// ScriptInfoIDs:
/** app.kmcpPipe (read/write). The four-character ScriptID that goes with it is p_KIDMCPPipe in
	KIDMCPScriptingDefs.h; this number is the element's identity inside the .fr, and the two are
	needed in FOUR places for the property to appear at all: the enum, this line, the Property
	definition in KIDMCP.fr, and the Property registration inside that file's Provider block.
	Missing the fourth compiles and links cleanly and produces `undefined` in the DOM.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPipePropertyScriptElement, kKIDMCPPrefix + 0)
// kKIDMCPPrefix + 1 / + 2 WERE app.kmcpAlertAnswer / app.kmcpLastAlert, + 3 app.kmcpMcp(request), + 4
//  app.kmcpThread - all RETIRED, NOT FREE (2026-10-11). Their ScriptIDs are graves in KIDMCPScriptingDefs.h.
/** app.kmcpHttp - reports on the loopback HTTP door, and closes it ("stop", for now only). A script
	cannot open it: a person does, from the menu (IKIDMCPHttpControl.h), and InDesign keeps that
	choice for the next start (Startup() opens it then - KIDMCPStartupShutdown.cpp).

	WHY THE DOOR IS NOT OPEN BY DEFAULT, unlike the pipe: leaving a port open on every machine
	that installs this plug-in needs a better reason than convenience. It is the only transport,
	so "it will not connect" has a first suspect, and it is not a bug: nobody has opened the door.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHttpPropertyScriptElement, kKIDMCPPrefix + 5)
// kKIDMCPPrefix + 6 WAS app.kmcpDefer (to 2026-10-11) and + 7 app.kmcpUxpOut (to 2026-08-29 - a side
//  channel for a UXP script's value). RETIRED, NOT FREE.
//
// A RETIRED NUMBER IS NOT REUSED. A ScriptInfoID that once meant something else is how a document
// saved by an older build gets read as something it is not.

/** app.kmcpBlame - whether a verify diff names the COMMAND behind each changed object.

	WHO IT IS FOR, AND WHY IT IS OFF UNTIL ASKED (2026-08-30): it helps
	somebody developing a plug-in, and somewhere that only wants InDesign driven it is
	not wanted. The ClassID is what turns "this object changed" into "call this from
	C++", which is worth a great deal to one kind of caller and is noise to every other kind - and
	this plug-in is bound for Adobe Exchange, where the second kind is nearly all of them.

	A SETTING RATHER THAN A TOOL ARGUMENT, because the answer belongs to the MACHINE and not to the
	call: somebody writing a plug-in wants it on every single time, and nobody else ever wants it.
	As an argument it would have to be typed on every call by exactly the person who always wants it.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPBlamePropertyScriptElement, kKIDMCPPrefix + 8)
/** app.kmcpDirty (read/write) - arms and disarms the database dirty watch, and reports what it saw.

	AN INSTRUMENT, LIKE app.kmcpThread AND app.kmcpDefer BEFORE IT (both retired 2026-10-11), and it is published the same
	way for the same reason: the question it answers cannot be asked from a script at all. Nothing
	in the scripting DOM reports "InDesign marked this object dirty" - the notification exists only
	below the model, on IDataBase.

	OFF UNTIL ASKED, AND MORE URGENTLY SO THAN THE OTHERS. IDatabaseObserver.h calls kWatchDirties
	"expensive!" in the header itself, so this is armed around one change and disarmed immediately.
	See KIDMCPDirtyWatch.h.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDirtyPropertyScriptElement, kKIDMCPPrefix + 9)
// app.kesTaskStart() - a script takes the task-start copy, as Start Task Now on the menu does
// (2026-09-02). See KIDMCPScriptingDefs.h for why it is a method and why the server no longer
// takes one by itself.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTaskStartMethodScriptElement, kKIDMCPPrefix + 10)
/** text.kesClearRuby() - takes ruby off the text it is called on, ALL THIRTY attributes of it (any text object -
	app.selection[0] when text is selected; on app until 2026-10-05, declared there and never handled).

	WHY IT IS PUBLISHED AT ALL, when this plug-in's rule is "what a script can already do is not
	added": a script CANNOT do this. Setting rubyFlag=false and rubyString="" leaves the other
	overrides sitting on the text - measured 2026-09-03, rubyType survived that exact sequence -
	and the DOM has no way to REMOVE an override, only to write one. ClearOverridesCmd is C++ only.
	AN EARLIER PLUG-IN PUBLISHED THE SAME THING (
	ClearRubyAttribute), which is where the idea and the thirty-attribute list come from.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPClearRubyMethodScriptElement, kKIDMCPPrefix + 11)
/** character.kesRubyOn (read-only) - whether ruby is REALLY on this character.

	rubyFlag IS NOT THAT QUESTION. InDesign sets rubyFlag on a footnote marker by itself, with a
	control character as the reading - measured 2026-09-03 on a document where ruby had never been
	applied at all. A caller trusting rubyFlag counts ruby that does not exist and cannot be seen.
	This answers the question the caller meant: is there a reading here that a reader would see?
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRubyOnPropertyScriptElement, kKIDMCPPrefix + 12)
/** character.kesRubyBase (read-only) - the base characters the ruby run at this character covers.

	THE READING ALONE DOES NOT SAY WHAT IT IS THE READING OF. rubyString gives the reading ("kohaku", in kana); this
	gives the base text (the two kanji it reads), so a script can report a run without walking back to find where it started.
	Empty when no visible ruby sits here.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRubyBasePropertyScriptElement, kKIDMCPPrefix + 13)
// Caption Setup in the DOM (2026-11-01, KIDMCPCaptionPrefs.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaptionPreferencesObjectScriptElement, kKIDMCPPrefix + 14)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaptionPreferencesPropertyScriptElement, kKIDMCPPrefix + 15)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFrameOffsetPropertyScriptElement, kKIDMCPPrefix + 16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaptionParagraphStyleIDPropertyScriptElement, kKIDMCPPrefix + 17)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaptionLayerNamePropertyScriptElement, kKIDMCPPrefix + 18)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGroupCaptionWithImagePropertyScriptElement, kKIDMCPPrefix + 19)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaptionAlignmentPropertyScriptElement, kKIDMCPPrefix + 20)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGetNumInfoProvidersMethodScriptElement, kKIDMCPPrefix + 21)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGetInfoProviderDescriptionStringMethodScriptElement, kKIDMCPPrefix + 22)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaptionLineObjectScriptElement, kKIDMCPPrefix + 23)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAddCaptionLineMethodScriptElement, kKIDMCPPrefix + 24)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRemoveCaptionLineMethodScriptElement, kKIDMCPPrefix + 25)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPBeforeStringPropertyScriptElement, kKIDMCPPrefix + 26)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLinkInfoProviderNamePropertyScriptElement, kKIDMCPPrefix + 27)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAfterStringPropertyScriptElement, kKIDMCPPrefix + 28)
// A font's measures (2026-11-01, KIDMCPFontMetrics.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontXHeightPropertyScriptElement, kKIDMCPPrefix + 29)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontCapHeightPropertyScriptElement, kKIDMCPPrefix + 30)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontAscentPropertyScriptElement, kKIDMCPPrefix + 31)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontDescentPropertyScriptElement, kKIDMCPPrefix + 32)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontEmBoxPropertyScriptElement, kKIDMCPPrefix + 33)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontIcfBoxPropertyScriptElement, kKIDMCPPrefix + 34)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontBoundingBoxPropertyScriptElement, kKIDMCPPrefix + 35)
// text.kesInsertGlyph(glyph) - a glyph with no character of its own, as the Glyphs panel puts one in (2026-11-02, KIDMCPScriptProvider.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPInsertGlyphMethodScriptElement, kKIDMCPPrefix + 36)
// cell.kesParentPage / kesParentTextFrame, and the same on a row (2026-11-02, KIDMCPTableWhere.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPParentPagePropertyScriptElement, kKIDMCPPrefix + 37)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPParentTextFramePropertyScriptElement, kKIDMCPPrefix + 38)
// What the DOM cannot do and the user interface can (2026-11-02, KIDMCPDomGaps.cpp): a QR code's kind, contents and colour; the
// book in front in the Book panel and its selected chapters; where a panel is; page items into an InCopy assignment.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPQRCodeTypePropertyScriptElement, kKIDMCPPrefix + 39)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPQRCodeContentsPropertyScriptElement, kKIDMCPPrefix + 40)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPQRCodeColorPropertyScriptElement, kKIDMCPPrefix + 41)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFrontBookPropertyScriptElement, kKIDMCPPrefix + 42)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSelectedBookContentsPropertyScriptElement, kKIDMCPPrefix + 43)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlacementPropertyScriptElement, kKIDMCPPrefix + 44)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPIconicPropertyScriptElement, kKIDMCPPrefix + 45)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPClosedPropertyScriptElement, kKIDMCPPrefix + 46)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAddContentMethodScriptElement, kKIDMCPPrefix + 47)
// document.kesQRCodes - every QR code as its frame (2026-11-02, KIDMCPDomGaps.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPQRCodesPropertyScriptElement, kKIDMCPPrefix + 48)
// app.kesTrial(function) - run, then throw the step away (2026-11-02, KIDMCPTrial.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTrialMethodScriptElement, kKIDMCPPrefix + 49)
// story.kesLastChange and the event kesAfterTextChange (2026-11-03, KIDMCPTextEvents.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLastChangePropertyScriptElement, kKIDMCPPrefix + 50)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAfterTextChangeEventScriptElement, kKIDMCPPrefix + 51)
// pageItem.kmcpMark / text.kmcpMark / document.kmcpUnmark (2026-11-03, KIDMCPScriptMarks.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMarkMethodScriptElement, kKIDMCPPrefix + 52)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUnmarkMethodScriptElement, kKIDMCPPrefix + 53)
// app.kesPointer / app.kesKeyDown(key) - the mouse and the keys as they are now (2026-11-03, KIDMCPDomGaps.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPointerPropertyScriptElement, kKIDMCPPrefix + 54)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPKeyDownMethodScriptElement, kKIDMCPPrefix + 55)
// story.kesAppliedTOCStyle / tocStyle.kesStories (2026-11-03) and app.kesPDFPageCount(file).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAppliedTOCStylePropertyScriptElement, kKIDMCPPrefix + 56)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTOCStoriesPropertyScriptElement, kKIDMCPPrefix + 57)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPDFPageCountMethodScriptElement, kKIDMCPPrefix + 58)
// layoutWindow.kesViewCenter / kesViewOrigin (2026-11-03, KohakuExtendScriptLayoutViewLocation; the UI half's
// IKIDMCPUiReader::ViewLocation / ScrollView).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPViewCenterPropertyScriptElement, kKIDMCPPrefix + 59)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPViewOriginPropertyScriptElement, kKIDMCPPrefix + 60)
// dateVariablePreference.kesEmperorDate (2026-11-03 - KIDMCPDomGaps.cpp, KIDMCPSetEmperorDateCmd).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPEmperorDatePropertyScriptElement, kKIDMCPPrefix + 61)
// app.kesDefaultComposer / document.kesDefaultComposer (2026-11-03 - KIDMCPDomGaps.cpp, AccessDefaultComposer).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDefaultComposerPropertyScriptElement, kKIDMCPPrefix + 62)
// pdfComment.kesText / kesTarget (2026-11-03 - KIDMCPDomGaps.cpp, CommentTarget).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCommentTextPropertyScriptElement, kKIDMCPPrefix + 63)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCommentTargetPropertyScriptElement, kKIDMCPPrefix + 64)
// text_focus's pins and keep's copies as the DOM (2026-11-03 - KIDMCPDomGaps.cpp, ToolInDom).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPinMethodScriptElement, kKIDMCPPrefix + 65)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPinnedMethodScriptElement, kKIDMCPPrefix + 66)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUnpinMethodScriptElement, kKIDMCPPrefix + 67)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPinsPropertyScriptElement, kKIDMCPPrefix + 68)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPKeepMethodScriptElement, kKIDMCPPrefix + 69)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPutBackMethodScriptElement, kKIDMCPPrefix + 70)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDropKeptMethodScriptElement, kKIDMCPPrefix + 71)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPKeptPropertyScriptElement, kKIDMCPPrefix + 72)
// footnote/endnote.kesNumber / kesNumberText / kesNoteNumberText (2026-11-03 - KIDMCPDomGaps.cpp, NoteNumber).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPNoteNumberPropertyScriptElement, kKIDMCPPrefix + 73)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPNoteNumberTextPropertyScriptElement, kKIDMCPPrefix + 74)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPNoteNumberInNotePropertyScriptElement, kKIDMCPPrefix + 75)
// layoutWindow.kesItemAt (2026-11-03, KohakuExtendScriptQueryHitTestPageItemOnVisibleSpreads - KIDMCPDomGaps.cpp, ItemAt).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPItemAtMethodScriptElement, kKIDMCPPrefix + 76)
// hyperlink.kesAltText (2026-11-03, KohakuExtendScriptHyperlinkAltText - KIDMCPDomGaps.cpp, AccessHyperlinkAltText).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHyperlinkAltTextPropertyScriptElement, kKIDMCPPrefix + 77)
// style.kesShortcut (2026-11-03, KohakuExtendScriptStyleShortcut - KIDMCPDomGaps.cpp, AccessStyleShortcut).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPStyleShortcutPropertyScriptElement, kKIDMCPPrefix + 78)
// document.kesStyleForShortcut (2026-11-03 - KIDMCPDomGaps.cpp, StyleForShortcut).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPStyleForShortcutMethodScriptElement, kKIDMCPPrefix + 79)
// The Keyboard Shortcuts dialog's work as the DOM (2026-11-03 - KIDMCPShortcutsDom.cpp; the UI half's IKIDMCPUiReader).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPActionShortcutsPropertyScriptElement, kKIDMCPPrefix + 80)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAddShortcutMethodScriptElement, kKIDMCPPrefix + 81)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRemoveShortcutMethodScriptElement, kKIDMCPPrefix + 82)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPActionIDForShortcutMethodScriptElement, kKIDMCPPrefix + 83)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShortcutContextsPropertyScriptElement, kKIDMCPPrefix + 84)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAllShortcutsPropertyScriptElement, kKIDMCPPrefix + 85)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShortcutSetsPropertyScriptElement, kKIDMCPPrefix + 86)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPNewShortcutSetMethodScriptElement, kKIDMCPPrefix + 87)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDeleteShortcutSetMethodScriptElement, kKIDMCPPrefix + 88)
// layoutWindow.kesSplit / document.kesLayoutWindow(n) (2026-11-03 - KIDMCPLayoutWindowsDom.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSplitPropertyScriptElement, kKIDMCPPrefix + 89)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLayoutWindowMethodScriptElement, kKIDMCPPrefix + 90)
// story.kesMissingGlyphs (2026-11-04 - KIDMCPMissingGlyphs.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMissingGlyphsPropertyScriptElement, kKIDMCPPrefix + 91)
// (kKIDMCPPrefix + 92 was kKIDMCPFindMissingGlyphsMethodScriptElement, kesFindMissingGlyphs - 2026-11-04 to 2026-12-13. RETIRED, NOT FREE.)
// pageItem.kesWidth / kesHeight - the Transform panel's W and H (2026-11-04 - KIDMCPItemSize.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWidthPropertyScriptElement, kKIDMCPPrefix + 93)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHeightPropertyScriptElement, kKIDMCPPrefix + 94)
// line.kesHjViolation / kesHyphenationViolation / kesKeepsViolation / kesTightness - what the composer said of a line
// (2026-11-04 - KIDMCPLineViolations.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHJViolationPropertyScriptElement, kKIDMCPPrefix + 95)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHyphenationViolationPropertyScriptElement, kKIDMCPPrefix + 96)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPKeepsViolationPropertyScriptElement, kKIDMCPPrefix + 97)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTightnessPropertyScriptElement, kKIDMCPPrefix + 98)
// The feature-request forum's scripting category's asks a script cannot do (2026-11-05): object.kesLabels (KIDMCPLabels.cpp);
// document.kesSelectedPages (KIDMCPLayoutWindowsDom.cpp; the UI half's IKIDMCPUiReader::PagesPanelSelection).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLabelsPropertyScriptElement, kKIDMCPPrefix + 99)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSelectedPagesPropertyScriptElement, kKIDMCPPrefix + 100)
// line.kesEndsWithHyphen - the line ends in a hyphen, the composer's or the text's (2026-11-05 - KIDMCPLineViolations.cpp, IWaxLine).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPEndsWithHyphenPropertyScriptElement, kKIDMCPPrefix + 101)
// cell.kesGeometricBounds (KIDMCPTableWhere::RulerBox) and pageItem.kesX / kesY - the Transform panel's X and Y (KIDMCPItemSize)
// - "a script can do it, badly" (2026-11-05).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGeometricBoundsPropertyScriptElement, kKIDMCPPrefix + 102)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPXPropertyScriptElement, kKIDMCPPrefix + 103)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPYPropertyScriptElement, kKIDMCPPrefix + 104)
// image.kesPixelWidth / kesPixelHeight and pageItem.kesPathLength (2026-11-05 - KIDMCPItemFacts.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPixelWidthPropertyScriptElement, kKIDMCPPrefix + 105)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPixelHeightPropertyScriptElement, kKIDMCPPrefix + 106)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPathLengthPropertyScriptElement, kKIDMCPPrefix + 107)
// app.kmcpCancelRequested - cancel_script asked during this server's call: what a loop inside _.uxp tests to end itself, UXP's
// JavaScript being out of reach of any stop (2026-11-05 - KIDMCPCrossing::CancelRequested).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCancelRequestedPropertyScriptElement, kKIDMCPPrefix + 108)
// RETIRED: kKIDMCPPrefix + 109, + 110, + 111 - document.kmcpInternalStories / kmcpAddInternalStory() / kmcpRestoreInternalStories()
// (2026-11-06), taken out 2026-11-07: a script reading a table cell of a story no frame holds crashes
// InDesign, and no way was found to shut every road to it. Not to be used again.
// story.kesChangeCounts / document.kesChangeCount - has it changed since I last looked (2026-11-06, KIDMCPDomGaps).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPStoryChangeCountPropertyScriptElement, kKIDMCPPrefix + 112)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDocumentChangeCountPropertyScriptElement, kKIDMCPPrefix + 113)
// story.kesTaskStartContents - the task start's text, copied out (2026-11-06, KIDMCPTaskStartDom).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTaskStartContentsPropertyScriptElement, kKIDMCPPrefix + 114)
// pageItem.kesContains / kesOverlaps - hit tests and geometry without drawing (2026-11-06, KIDMCPGeometry).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPContainsMethodScriptElement, kKIDMCPPrefix + 115)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOverlapsMethodScriptElement, kKIDMCPPrefix + 116)
// text.kesCaret / kesCaretLine - where a text's caret stands (2026-11-06 - KIDMCPCaret).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaretPropertyScriptElement, kKIDMCPPrefix + 117)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCaretLinePropertyScriptElement, kKIDMCPPrefix + 118)
// document.kesSelectedLinks - the Links panel's selection (2026-11-06, KIDMCPLayoutWindowsDom / the UI half's LinksPanelSelection).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSelectedLinksPropertyScriptElement, kKIDMCPPrefix + 119)
// app.kesSendSelection() (2026-11-06): the selection's queued messages sent now.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSendSelectionMethodScriptElement, kKIDMCPPrefix + 120)
// app.kesClipboardText (2026-11-06): the clipboard's text, read and set.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPClipboardTextPropertyScriptElement, kKIDMCPPrefix + 121)
// story / document / text .kesSpellingErrors (2026-11-06 - KIDMCPSpelling.cpp): the words InDesign's spelling record marks.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSpellingErrorsPropertyScriptElement, kKIDMCPPrefix + 122)
// pageItem.kesOverride(page) (2026-11-07 - KIDMCPMasterOverride.cpp): a master item overridden where InDesign's own UI puts it.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOverrideMethodScriptElement, kKIDMCPPrefix + 123)
// The capability catalogue's picks of 2026-11-07 (the ones a script user would want - the third band of
//  four-character codes, I): app.kesResetWarningDialogs() (D-17, KIDMCPDomGaps); story.kesLocked (B-226, KIDMCPStoryLock);
//  crossReferenceSource.kesOutOfDate / kesDestinationState / kesUpdatedContents (B-208, KIDMCPXRefState); pdf.kesHasTransparency
//  / kesSpotColors (B-217, KIDMCPItemFacts); row / column .kesMove / kesDuplicate (B-221, KIDMCPTableMove); language
//  .kesIsWordCorrect / kesSpellingSuggestions / kesSynonyms / kesAntonyms (B-249, B-250, KIDMCPLanguageWords); page.kesInksAt
//  (B-252, KIDMCPInksAt).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPResetWarningDialogsMethodScriptElement, kKIDMCPPrefix + 124)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLockedPropertyScriptElement, kKIDMCPPrefix + 125)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOutOfDatePropertyScriptElement, kKIDMCPPrefix + 126)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDestinationStatePropertyScriptElement, kKIDMCPPrefix + 127)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUpdatedContentsPropertyScriptElement, kKIDMCPPrefix + 128)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHasTransparencyPropertyScriptElement, kKIDMCPPrefix + 129)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSpotColorsPropertyScriptElement, kKIDMCPPrefix + 130)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMoveMethodScriptElement, kKIDMCPPrefix + 131)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDuplicateMethodScriptElement, kKIDMCPPrefix + 132)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPIsWordCorrectMethodScriptElement, kKIDMCPPrefix + 133)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSpellingSuggestionsMethodScriptElement, kKIDMCPPrefix + 134)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSynonymsMethodScriptElement, kKIDMCPPrefix + 135)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAntonymsMethodScriptElement, kKIDMCPPrefix + 136)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPInksAtMethodScriptElement, kKIDMCPPrefix + 137)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPixelHashMethodScriptElement, kKIDMCPPrefix + 138)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPixelHashGridMethodScriptElement, kKIDMCPPrefix + 139)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUseCountPropertyScriptElement, kKIDMCPPrefix + 140)	// paragraph/characterStyle.kesUseCount (2026-11-07)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDocNamePropertyScriptElement, kKIDMCPPrefix + 141)	// document.kesName (2026-11-07)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWordCountPropertyScriptElement, kKIDMCPPrefix + 142)	// document / story.kesWordCount (2026-11-07)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTextCountsPropertyScriptElement, kKIDMCPPrefix + 143)	// document / story.kesTextCounts (2026-11-07)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLayerCompsPropertyScriptElement, kKIDMCPPrefix + 144)	// image.kesLayerComps (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLayerCompPropertyScriptElement, kKIDMCPPrefix + 145)	// image.kesLayerComp (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOffsetPathMethodScriptElement, kKIDMCPPrefix + 146)	// pageItem.kesOffsetPath (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOutlineStrokeMethodScriptElement, kKIDMCPPrefix + 147)	// pageItem.kesOutlineStroke (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRunInStylesPropertyScriptElement, kKIDMCPPrefix + 148)	// text / story.kesRunInStyles (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGlyphIDPropertyScriptElement, kKIDMCPPrefix + 149)	// character.kesGlyphID (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPActualFontPropertyScriptElement, kKIDMCPPrefix + 150)	// character.kesActualFont (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLineBoxesPropertyScriptElement, kKIDMCPPrefix + 151)	// text.kesLineBoxes (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUsesTransparencyPropertyScriptElement, kKIDMCPPrefix + 152)	// spread / page / pageItem.kesUsesTransparency (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPHyphenateMethodScriptElement, kKIDMCPPrefix + 153)	// language.kesHyphenate (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOverridesPropertyScriptElement, kKIDMCPPrefix + 154)	// text / story.kesOverrides (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTaskEndMethodScriptElement, kKIDMCPPrefix + 155)	// app.kesTaskEnd() (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMiniSaveIntervalPropertyScriptElement, kKIDMCPPrefix + 156)	// document / app.kesMiniSaveInterval (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSpotChannelsPropertyScriptElement, kKIDMCPPrefix + 157)	// image.kesSpotChannels (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSelectedPathPointsPropertyScriptElement, kKIDMCPPrefix + 158)	// app.kesSelectedPathPoints (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPathPointSelectedPropertyScriptElement, kKIDMCPPrefix + 159)	// pathPoint.kesSelected (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTaskChangesMethodScriptElement, kKIDMCPPrefix + 160)	// app.kesTaskChanges() (2026-11-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPIdmlValueMethodScriptElement, kKIDMCPPrefix + 161)	// app.kesIdmlValue(object, name) (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSetIdmlValueMethodScriptElement, kKIDMCPPrefix + 162)	// app.kesSetIdmlValue(object, name, value) (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUseMasterGridPropertyScriptElement, kKIDMCPPrefix + 163)	// page.kesUseMasterGrid (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGridStartingPointPropertyScriptElement, kKIDMCPPrefix + 164)	// page.kesGridStartingPoint (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAfterCommandEventScriptElement, kKIDMCPPrefix + 165)	// the event kesAfterCommand (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWatchCommandMethodScriptElement, kKIDMCPPrefix + 166)	// app.kesWatchCommand (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUnwatchCommandMethodScriptElement, kKIDMCPPrefix + 167)	// app.kesUnwatchCommand (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWatchedCommandsPropertyScriptElement, kKIDMCPPrefix + 168)	// app.kesWatchedCommands (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLastCommandPropertyScriptElement, kKIDMCPPrefix + 169)	// document.kesLastCommand (2026-11-09)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPExportTIFFMethodScriptElement, kKIDMCPPrefix + 170)	// page / spread / pageItem.kesExportTIFF (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPExportWebPMethodScriptElement, kKIDMCPPrefix + 171)	// page / spread / pageItem.kesExportWebP (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPUnicodeNameMethodScriptElement, kKIDMCPPrefix + 172)	// app.kesUnicodeName (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGuessEncodingMethodScriptElement, kKIDMCPPrefix + 173)	// app.kesGuessEncoding (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontVendorPropertyScriptElement, kKIDMCPPrefix + 174)	// font.kesVendor (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontCopyrightPropertyScriptElement, kKIDMCPPrefix + 175)	// font.kesCopyright (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontLicenseURLPropertyScriptElement, kKIDMCPPrefix + 176)	// font.kesLicenseURL (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontFromAdobeFontsPropertyScriptElement, kKIDMCPPrefix + 177)	// font.kesFromAdobeFonts (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontHasColorGlyphsPropertyScriptElement, kKIDMCPPrefix + 178)	// font.kesHasColorGlyphs (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontIsEmojiPropertyScriptElement, kKIDMCPPrefix + 179)	// font.kesIsEmojiFont (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontInstallTimePropertyScriptElement, kKIDMCPPrefix + 180)	// font.kesInstallTime (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInsPropertyScriptElement, kKIDMCPPrefix + 181)	// app.kesPlugIns (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInsWithDataPropertyScriptElement, kKIDMCPPrefix + 182)	// document.kesPlugInsWithData (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPExportSVGMethodScriptElement, kKIDMCPPrefix + 183)	// pageItem.kesExportSVG (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSmoothPathMethodScriptElement, kKIDMCPPrefix + 184)	// pageItem.kesSmoothPath (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPEpubCoverAltTextPropertyScriptElement, kKIDMCPPrefix + 185)	// document.kesEpubCoverAltText (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPEpubPageBreakSourcePropertyScriptElement, kKIDMCPPrefix + 186)	// document.kesEpubPageBreakSource (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPEpubPageBreakSourceTextPropertyScriptElement, kKIDMCPPrefix + 187)	// document.kesEpubPageBreakSourceText (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPrintMarkMethodScriptElement, kKIDMCPPrefix + 188)	// x.kmcpPrintMark (2026-11-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPInflateMethodScriptElement, kKIDMCPPrefix + 189)	// app.kesInflate (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPDFPageBoxesMethodScriptElement, kKIDMCPPrefix + 190)	// app.kesPDFPageBoxes (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPDFSourcePagesMethodScriptElement, kKIDMCPPrefix + 191)	// app.kesPDFSourcePages (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlotMethodScriptElement, kKIDMCPPrefix + 192)	// pageItem.kesPlot (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShapeMethodScriptElement, kKIDMCPPrefix + 193)	// pageItem.kesShape (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShapesPropertyScriptElement, kKIDMCPPrefix + 194)	// app.kesShapes (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDrawPartMethodScriptElement, kKIDMCPPrefix + 195)	// pageItem.kesDrawPart (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPointsAlongMethodScriptElement, kKIDMCPPrefix + 196)	// pageItem.kesPointsAlong (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShowNowMethodScriptElement, kKIDMCPPrefix + 197)	// app.kesShowNow (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPStyleEachMethodScriptElement, kKIDMCPPrefix + 198)	// text.kesStyleEach (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMorphMethodScriptElement, kKIDMCPPrefix + 199)	// pageItem.kesMorph (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWorkOutMethodScriptElement, kKIDMCPPrefix + 200)	// app.kesWorkOut (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRoundPathMethodScriptElement, kKIDMCPPrefix + 201)	// pageItem.kesRoundPath (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWarpMethodScriptElement, kKIDMCPPrefix + 202)	// pageItem.kesWarp (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPColorFromMethodScriptElement, kKIDMCPPrefix + 203)	// text.kesColorFrom (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPVerticalPropertyScriptElement, kKIDMCPPrefix + 204)	// story.kesVertical (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTypeEachMethodScriptElement, kKIDMCPPrefix + 205)	// text.kesTypeEach (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPInkPropertyScriptElement, kKIDMCPPrefix + 206)	// text.kesInk (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPColorsAtMethodScriptElement, kKIDMCPPrefix + 207)	// pageItem.kesColorsAt (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTaperMethodScriptElement, kKIDMCPPrefix + 208)	// pageItem.kesTaper (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRecordWebPMethodScriptElement, kKIDMCPPrefix + 209)	// x.kesRecordWebP (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRecordEndMethodScriptElement, kKIDMCPPrefix + 210)	// app.kesRecordEnd (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDotsMethodScriptElement, kKIDMCPPrefix + 211)	// pageItem.kesDots (2026-11-12)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDoPythonMethodScriptElement, kKIDMCPPrefix + 212)	// app.kesDoPython (2026-11-15; app.kmcpDoPython until 2026-12-13)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPutEachMethodScriptElement, kKIDMCPPrefix + 213)	// app.kesPutEach (2026-11-15)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFallMethodScriptElement, kKIDMCPPrefix + 214)	// app.kesFall (2026-11-15)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTurnMethodScriptElement, kKIDMCPPrefix + 215)	// pageItem.kesTurn (2026-11-16)
// The fixed words as enumerations (2026-11-16, KIDMCPEnumWords.cpp): KIDMCP's own types.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShapeNameEnumScriptElement, kKIDMCPPrefix + 216)	// KesShapeName (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMarkStyleEnumScriptElement, kKIDMCPPrefix + 217)	// KmcpMarkStyle (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPItemPartEnumScriptElement, kKIDMCPPrefix + 218)	// KesItemPart (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTightnessEnumScriptElement, kKIDMCPPrefix + 219)	// KesTightness (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDestinationStateEnumScriptElement, kKIDMCPPrefix + 220)	// KesDestinationState (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInStateEnumScriptElement, kKIDMCPPrefix + 221)	// KesPlugInState (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInImportanceEnumScriptElement, kKIDMCPPrefix + 222)	// KesPlugInImportance (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSpellingErrorKindEnumScriptElement, kKIDMCPPrefix + 223)	// KesSpellingErrorKind (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPEpubPageBreakSourceEnumScriptElement, kKIDMCPPrefix + 224)	// KesEpubPageBreakSource (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPSolidMethodScriptElement, kKIDMCPPrefix + 225)	// group.kesSolid (2026-11-16)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlaceSvgMethodScriptElement, kKIDMCPPrefix + 226)	// page.kesPlaceSVG (2026-11-16, KIDMCPSvgPlace)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPConvertSvgMethodScriptElement, kKIDMCPPrefix + 227)	// svg.kesConvertToPaths (2026-11-16, KIDMCPSvgPlace)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOnCommandMethodScriptElement, kKIDMCPPrefix + 228)	// app.kesOnCommand (2026-11-16, KIDMCPCommandEvents)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPQueryMethodScriptElement, kKIDMCPPrefix + 229)	// document.kesQuery (2026-11-17, KIDMCPIndex)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPIndexTableMethodScriptElement, kKIDMCPPrefix + 230)	// document.kesIndexTable (2026-11-17, KIDMCPIndex)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGraphicFontsPropertyScriptElement, kKIDMCPPrefix + 231)	// document.kesGraphicFonts (2026-11-18, KIDMCPItemFacts)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPObjectCountsPropertyScriptElement, kKIDMCPPrefix + 232)	// document.kesObjectCounts (2026-11-21, KIDMCPPlugIns)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPListObjectsMethodScriptElement, kKIDMCPPrefix + 233)	// document.kesListObjects (2026-11-21, KIDMCPPlugIns)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDefaultsSizePropertyScriptElement, kKIDMCPPrefix + 234)	// app.kesDefaultsSize (2026-11-24, KIDMCPDefaultsSize)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInListPropertyScriptElement, kKIDMCPPrefix + 235)	// app.kesPlugInList (2026-11-25, KIDMCPPlugInManager)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInDetailsMethodScriptElement, kKIDMCPPrefix + 236)	// app.kesPlugInDetails (2026-11-25, KIDMCPPlugInManager)
// +237, +238: app.kesTurnOffPlugIns and kesTurnOnPlugIns, taken out 2026-12-11 (a script edits PluginConfig.txt itself).
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPlugInKindEnumScriptElement, kKIDMCPPrefix + 239)	// KesPlugInKind (2026-11-25, KIDMCPPlugInManager)
// +240, +241: app.kesShowInExplorer and kesBackUpPlugInConfig, taken out 2026-12-11.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOverlappingItemsMethodScriptElement, kKIDMCPPrefix + 242)	// document / pageItem.kesOverlappingItems (2026-11-28, KIDMCPSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPNearestItemsMethodScriptElement, kKIDMCPPrefix + 243)	// pageItem.kesNearestItems (2026-11-28, KIDMCPSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPItemsLeavingMethodScriptElement, kKIDMCPPrefix + 244)	// document.kesItemsLeaving (2026-11-28, KIDMCPSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPDuplicateItemsMethodScriptElement, kKIDMCPPrefix + 245)	// document.kesDuplicateItems (2026-11-28, KIDMCPSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWithViewsHeldMethodScriptElement, kKIDMCPPrefix + 246)	// app.kesWithViewsHeld (2026-11-28, KIDMCPTrial::RunPlain)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPScreenBoundsPropertyScriptElement, kKIDMCPPrefix + 247)	// panel.kesScreenBounds (2026-12-08)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPXPathMethodScriptElement, kKIDMCPPrefix + 248)	// document.kesXPath (2026-12-09, KIDMCPXPathTool)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPKinsokuPropertyScriptElement, kKIDMCPPrefix + 249)	// line.kesKinsoku (2026-12-10, KIDMCPLineViolations)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPOverhangPropertyScriptElement, kKIDMCPPrefix + 250)	// line.kesOverhang (2026-12-10, KIDMCPLineViolations)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPKinsokuEnumScriptElement, kKIDMCPPrefix + 251)	// KesKinsoku (2026-12-10)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAfterDoubleClickEventScriptElement, kKIDMCPPrefix + 252)	// kesAfterDoubleClick (2026-12-11, KIDMCPClickEvents)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAfterMiddleClickEventScriptElement, kKIDMCPPrefix + 253)	// kesAfterMiddleClick (2026-12-11)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPLastClickPropertyScriptElement, kKIDMCPPrefix + 254)	// app.kesLastClick (2026-12-11)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAkiPropertyScriptElement, kKIDMCPPrefix + 255)	// text.kesAki (2026-12-11, KIDMCPAki)
// ScriptInfoIDs: this band is full (+ 255 the last) - the model's next ones are in the second band's ScriptInfoID space, below. (up to
// + 255 since 2026-11-06: KIDMCPUI moved to a band of its own, 0x1EB700, and the whole of this one is the model half's - until then
// + 127 was the last, the UI's prefix being kKIDMCPPrefix + 128)

// THE SECOND BAND'S ScriptInfoID SPACE (2026-12-11): 0x1EB700-0x1EB7FF is KIDMCP's second band, KIDMCPUI's (ui/KIDMCPUIID.h,
// kKIDMCPUIPrefixNumber - the same number), and KIDMCPUI declares no ScriptInfoID: this one space of it is the model's. The first
// band's filled with kesAki (+ 255), and a retired number is not given again. The ID band check reads the band from the #define.
#define kKIDMCPBand2PrefixNumber	0x1EB700
#define kKIDMCPBand2Prefix			RezLong(kKIDMCPBand2PrefixNumber)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontUnderlineOffsetPropertyScriptElement, kKIDMCPBand2Prefix + 0)	// font.kesUnderlineOffset (2026-12-11, KIDMCPFontMetrics)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPFontUnderlineWeightPropertyScriptElement, kKIDMCPBand2Prefix + 1)	// font.kesUnderlineWeight
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMoveIntoMethodScriptElement, kKIDMCPBand2Prefix + 2)			// pageItem.kesMoveInto (2026-12-11, KIDMCPMoveInto)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRecentFilesPropertyScriptElement, kKIDMCPBand2Prefix + 3)		// app.kesRecentFiles (2026-12-11, KIDMCPRecentFiles)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAddRecentFilesMethodScriptElement, kKIDMCPBand2Prefix + 4)		// app.kesAddRecentFiles
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRemoveRecentFilesMethodScriptElement, kKIDMCPBand2Prefix + 5)	// app.kesRemoveRecentFiles
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWindowBoundsPropertyScriptElement, kKIDMCPBand2Prefix + 6)		// app.kesWindowBounds (2026-12-11, KIDMCPAppWindow)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWindowStatePropertyScriptElement, kKIDMCPBand2Prefix + 7)		// app.kesWindowState
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWindowStateKindEnumScriptElement, kKIDMCPBand2Prefix + 8)		// KesWindowStateKind
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRememberWindowPlacePropertyScriptElement, kKIDMCPBand2Prefix + 9)	// app.kesRememberWindowPlace
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPPageReferencesPropertyScriptElement, kKIDMCPBand2Prefix + 10)	// story / text .kesPageReferences (2026-12-11, KIDMCPPageReferences)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMissingMarkGlyphsPropertyScriptElement, kKIDMCPBand2Prefix + 12)	// story.kesMissingMarkGlyphs (2026-12-13, KIDMCPMissingGlyphs)
// + 11 was two properties' in turn (font.kesMissingCharacters, then kesMissingGlyphsUnsure - 2026-12-11 to 2026-12-12). RETIRED, NOT FREE.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPShowCommandLogMethodScriptElement, kKIDMCPBand2Prefix + 13)	// app.kesShowCommandLog (2026-12-13, KIDMCPUILogDialog)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPWatchActionsPropertyScriptElement, kKIDMCPBand2Prefix + 14)	// app.kesWatchActions (2026-12-13, KIDMCPRecentActions)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRecentActionsPropertyScriptElement, kKIDMCPBand2Prefix + 15)	// app.kesRecentActions
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPRepeatActionMethodScriptElement, kKIDMCPBand2Prefix + 16)	// app.kesRepeatAction
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPAfterRecentActionsChangeEventScriptElement, kKIDMCPBand2Prefix + 17)	// the event kesAfterRecentActionsChange
// +18 to +25 are the 2026-12-14 branches' (kesImportStyles, the panel selections, kesEngrave) - not merged yet, not free.
// What InDesign skipped reading an IDML or a snippet (2026-12-17) - KIDMCPImportProblems.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPImportProblemsPropertyScriptElement, kKIDMCPBand2Prefix + 26)	// app.kesImportProblems
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPImportAlertPropertyScriptElement, kKIDMCPBand2Prefix + 27)		// app.kesImportAlert
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPCheckFileMethodScriptElement, kKIDMCPBand2Prefix + 28)		// app.kesCheckFile
// The unit type sizes cross a Python script's DOM in, for an MCP call (2026-12-18) - KIDMCPTypeUnits.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTypeUnitsPropertyScriptElement, kKIDMCPBand2Prefix + 29)		// app.kesTypeUnits
// What InDesign's reader said that is harmless (2026-12-18) - KIDMCPImportProblems.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPImportMessagesPropertyScriptElement, kKIDMCPBand2Prefix + 30)	// app.kesImportMessages
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPImportAlertHarmlessPropertyScriptElement, kKIDMCPBand2Prefix + 31)	// app.kesImportAlertHarmless
// A document's own task start (2026-12-18) - KIDMCPTaskSource.
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPTaskStartStampPropertyScriptElement, kKIDMCPBand2Prefix + 32)	// document.kesTaskStartStamp
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPMissingFontsPropertyScriptElement, kKIDMCPBand2Prefix + 33)	// document.kesMissingFonts (2026-12-18)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGlyphsPropertyScriptElement, kKIDMCPBand2Prefix + 34)			// text.kesGlyphs (2026-12-19, KIDMCPGlyphRuns)
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGlyphSubstitutionsPropertyScriptElement, kKIDMCPBand2Prefix + 35)	// text.kesGlyphSubstitutions
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGlyphAccessMethodScriptElement, kKIDMCPBand2Prefix + 36)		// font.kesGlyphAccess
DECLARE_PMID(kScriptInfoIDSpace, kKIDMCPGlyphsOfMethodScriptElement, kKIDMCPBand2Prefix + 37)			// font.kesGlyphsOf
// next free ScriptInfoID: kKIDMCPBand2Prefix + 38

// InvalHandlerIDs: none.
// kKIDMCPPencilUndoInvalHandlerID (kKIDMCPPrefix + 0) was the Blue Pencil's modified-flag inval
//  handler, removed 2026-09-06: an inval handler on a STANDALONE snapshot-only command corrupted the
//  undo steps (it took part in every transaction). The modified flag is now put right by a deferred,
//  out-of-transaction follow-up instead - see KIDMCPPencilUndo.cpp. Next free InvalHandlerID: + 0.

// ActionIDs:
// (none - a model plug-in puts up no menu)

// Initial data format version numbers
#define kKIDMCPFirstMajorFormatNumber  RezLong(1)
#define kKIDMCPFirstMinorFormatNumber  RezLong(0)

// Data format version numbers for the PluginVersion resource
#define kKIDMCPCurrentMajorFormatNumber kKIDMCPFirstMajorFormatNumber
#define kKIDMCPCurrentMinorFormatNumber kKIDMCPFirstMinorFormatNumber

#endif // __KIDMCPID_h__
