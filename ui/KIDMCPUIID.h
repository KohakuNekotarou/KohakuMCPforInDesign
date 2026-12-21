//========================================================================================
//
//  Kohaku MCP for Adobe InDesign - IDs for the UI half (KIDMCPUI).
//
//  This plug-in owns everything a person sees or presses: the menu-bar column and its items, the
//  About item, and the Blue Pencil (tool, tracker, note dialog) - plus the implementations the
//  model half queries for because they are UI work or need WidgetBin.lib (menu actions, windows,
//  trees, a long job's note). The server and every bit of state live in the model half (KIDMCP),
//  because a UI plug-in's bosses are invisible to background threads.
//  (Until 2026-10-12 this named the console dialog and its title bar - gone 2026-09-02 - and the
//  alert handler - gone 2026-10-11.)
//
//  Numbers come from this half's own band, 0x1EB700-0x1EB7FF - the second band Adobe registered to the product, on
//  2026-11-06 (two bands: the model and the UI 256 each). Until that day this half took the
//  upper half of KIDMCP's band, from 0x1EA880: every ID below moved with the prefix, its offset unchanged.
//
//========================================================================================

#ifndef __KIDMCPUIID_h__
#define __KIDMCPUIID_h__

#include "SDKDef.h"
#include "KIDMCPBoundaryID.h"	// kKIDMCPCompanyKey / kKIDMCPProductName / kKIDMCPVersion / kKIDMCPAuthor - one definition, shared with the model half

// Plug-in:
#define kKIDMCPUIPluginName	"KohakuMCPforInDesignUI"	// Internal name: the .rc InternalName. Renamed with the plug-in on 2026-08-26 - see the note on kKIDMCPPluginName in KIDMCPBoundaryID.h for what actually reads it.
#define kKIDMCPUIFileName	"KohakuMCPforInDesignUI"	// Base name of the build output: KohakuMCPforInDesignUI.pln and its "(KohakuMCPforInDesignUI Resources)" folder. MUST match the vcxproj TargetName in all four configurations, and be the model's kKIDMCPFileName followed by UI: the model half finds this half by that name (KIDMCPPlugInManager.cpp).
#define kKIDMCPUIPrefixNumber	0x1EB700		// The band Adobe registered for this half on 2026-11-06 (0x1EB700-0x1EB7FF): 256 slots in every ID space. Until then 0x1EA880, the upper half of KIDMCP's band - the ActionIDs were 2009216 + N there and are 2012928 + N here, so a keyboard shortcut given to an old number is gone.

// Plug-in Prefix: (please change kKIDMCPUIPrefixNumber above to modify the prefix.)
#define kKIDMCPUIPrefix			RezLong(kKIDMCPUIPrefixNumber)				// The unique numeric prefix for all object model IDs for this plug-in.
#define kKIDMCPUIStringPrefix	SDK_DEF_STRINGIZE(kKIDMCPUIPrefixNumber)	// The string equivalent of the unique prefix number for this plug-in.

// PluginID:
DECLARE_PMID(kPlugInIDSpace, kKIDMCPUIPluginID, kKIDMCPUIPrefix + 0)

// ClassIDs:
/** Performs the plug-in's menu actions. One boss serves every action this plug-in declares. */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIActionComponentBoss, kKIDMCPUIPrefix + 0)

// kKIDMCPUIPrefix + 1 and + 2 (ClassIDSpace) were the console dialog and the empty panel inside
//  it, removed 2026-09-02 with the feature. Retired, not reused: a ClassID that comes back under a
//  different meaning is a saved-data trap.

/** The UI half's startup/shutdown service (KIDMCPUIStartupShutdown.cpp): the menu-bar observer.
	kLazyStartupShutdownProviderImpl, NOT the main-thread one the model half uses - see the
	 comment at the top of that file for why the two halves differ. */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIStartupShutdownBoss, kKIDMCPUIPrefix + 3)
// kKIDMCPUIPrefix + 4 (ClassIDSpace) WAS kKIDMCPUIAlertHandlerBoss - the CAlert interception's handler. RETIRED,
//  NOT FREE, with the model half's alert interception in the tidy-up of 2026-10-11.
// ***** THE BLUE PENCIL (2026-09-06): the person writes back to the client on the layout. *****
//  The tool, its tracker
//  and the little dialog live HERE because a tool is UI; what they record lives in the model half
//  (IKIDMCPPencilControl, the mark ledger), because the adornments that draw it are asked of every
//  execution context.
/** The Blue Pencil in the toolbox (kGenericToolBoss subclass). KIDMCPUIPencilTool.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIPencilToolBoss, kKIDMCPUIPrefix + 5)
/** Its tracker: ITracker + IEventHandler + ISprite + IPathGeometry (the sprite draws the stroke
	while the button is down). KIDMCPUIPencilTracker.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIPencilTrackerBoss, kKIDMCPUIPrefix + 6)
/** Registers (layout widget, pencil tool) -> pencil tracker. KIDMCPUIPencilTracker.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIPencilTrackerRegisterBoss, kKIDMCPUIPrefix + 7)
/** The one-line "Blue Pencil" dialog that takes the note after a stroke (kDialogBoss). KIDMCPUIPencilDialog.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIPencilDialogBoss, kKIDMCPUIPrefix + 8)
/** The palette manager's service (kPaletteMgrService, 2026-10-29): told just before the palettes close at quit, while
	the application and the toolbox still stand - where a menu-bar column and Blue Pencil hidden by title own_ui go back.
	The UI half's Shutdown is too late for that: the application can no longer be had there, and the toolbox call it
	needs read it anyway (a crash at quit, 2026-10-29). KIDMCPUIMenuBar.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUIPaletteMgrServiceBoss, kKIDMCPUIPrefix + 9)
/** The command log's dialog (2026-11-08 - KMCP > Command Log...): kDialogBoss with our observer standing in for its stock one,
	as another plug-in's editor dialog. KIDMCPUILogDialog.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUILogDialogBoss, kKIDMCPUIPrefix + 10)
/** The log's rows panel (2026-11-08): kGenericPanelWidgetBoss + IID_IEVENTHANDLER (kKIDMCPUILogRowsEHImpl) - the wheel over the rows
	scrolls them (static texts hear no mouse; their panel does - another plug-in's code). KIDMCPUILogDialog.cpp */
DECLARE_PMID(kClassIDSpace, kKIDMCPUILogRowsBoss, kKIDMCPUIPrefix + 11)
// Repeat Last Action (2026-11-17): the component told after EVERY action is done - registered at run time as each action's
// kPostNotify while Show Last Action on Menu Bar is on (KIDMCPUIRepeat.cpp).
DECLARE_PMID(kClassIDSpace, kKIDMCPUIRepeatWatchBoss, kKIDMCPUIPrefix + 12)
// (2026-11-17) The same component given to every watched action as its kPreNotify: the front document's undo history read
//  before the action, so only an action that changed the document is recorded.
DECLARE_PMID(kClassIDSpace, kKIDMCPUIRepeatPreWatchBoss, kKIDMCPUIPrefix + 13)
// +14 and +15 were the Last Action window's boss and its list's (2026-11-17 to 2026-12-13) - retired, not reused.
// The click events' watcher (2026-12-11, KIDMCPUIClicks.cpp): an IEventWatcher of the application's event dispatcher that is its
//  own startup service - outside the scripts-only cut, which has no other startup service in this half.
DECLARE_PMID(kClassIDSpace, kKIDMCPUIClickWatchBoss, kKIDMCPUIPrefix + 16)
// InDesign's own window (2026-12-11, KIDMCPUIMainWindow.cpp): the palette manager's service - the window's place written at the
//  quit and put back at the start - and a lazy startup service for a window not shown yet at the palette manager's start. Both
//  editions.
DECLARE_PMID(kClassIDSpace, kKIDMCPUIMainWindowServiceBoss, kKIDMCPUIPrefix + 17)
DECLARE_PMID(kClassIDSpace, kKIDMCPUIMainWindowStartupBoss, kKIDMCPUIPrefix + 18)
// (2026-12-13, KIDMCPUIRepeatWatch.cpp) The recent actions' palette manager service: every action's watch taken back before the
//  palettes close at quit, and put back when they are laid out again - both editions (the menu bar's service is the MCP edition's).
DECLARE_PMID(kClassIDSpace, kKIDMCPUIRepeatPaletteServiceBoss, kKIDMCPUIPrefix + 19)
// next free ClassID: kKIDMCPUIPrefix + 20

// InterfaceIDs:
// The observer that keeps the menu-bar column up to date. It is added to kSessionBoss under an
// id of its OWN rather than IID_IOBSERVER, because the session already carries observers and a
// boss holds one implementation per id - an id of our own is how something is added to a shared
// boss without displacing what is already there.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPUIMENUBAROBSERVER, kKIDMCPUIPrefix + 0)
// The observer that hears one widget for the length of a press (KIDMCPUIPressWatch.h) - the same reason for an id of its own.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPUIPRESSWATCH, kKIDMCPUIPrefix + 1)
// Repeat Last Action (2026-11-17): the session's observer that hears the model half's kKIDMCPRepeatChangedMessage (a style a
// person applied) - an id of its own, as the menu-bar observer's.
DECLARE_PMID(kInterfaceIDSpace, IID_IKIDMCPUIREPEATOBSERVER, kKIDMCPUIPrefix + 2)
// +3 was the Last Action window's selection observer (2026-11-17 to 2026-12-13) - retired, not reused.
// next free InterfaceID: kKIDMCPUIPrefix + 4

// ImplementationIDs:
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIActionComponentImpl, kKIDMCPUIPrefix + 0)
// kKIDMCPUIPrefix + 1 (ImplementationIDSpace) was the console dialog's controller, removed 2026-09-02.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIStartupShutdownImpl, kKIDMCPUIPrefix + 2)
// kKIDMCPUIPrefix + 3 / + 4 (ImplementationIDSpace) WERE kKIDMCPUIAlertHandlerImpl / kKIDMCPUIAlertHandlerServiceImpl -
//  RETIRED, NOT FREE, with their boss (2026-10-11).
// Hears that the model half's state changed, and rebuilds the menu-bar column. See KIDMCPUIMenuBar.h.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIMenuBarObserverImpl, kKIDMCPUIPrefix + 5)
// Reads and fires menu actions for the model half, which may not do it itself: action components
// are UI components, and a model plug-in driving them is what the guide calls "reusing UI
// implementations" - measured to crash InDesign (see IKIDMCPActionQuery.h).
// Added to kSessionBoss by KIDMCPUI.fr.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIActionQueryImpl, kKIDMCPUIPrefix + 6)
// The document windows and the palette tree for the model half, which may not touch them itself
// (layout_windows, goto, a document brought forward, the panel tool): the predicates that pick out
// layout windows are WIDGET_DECL, and WidgetBin.lib is not in MODEL_PLUGIN_LINKLIST (see
// IKIDMCPWindowQuery.h). Added to kSessionBoss by KIDMCPUI.fr.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIWindowQueryImpl, kKIDMCPUIPrefix + 7)
// kKIDMCPUIPrefix + 8 WAS kKIDMCPUIProgressImpl (2026-08-31 to 2026-10-13) - how far a long job of the model
//  half had got, InDesign's progress bars held down meanwhile. RETIRED with IID_IKIDMCPPROGRESS; not to be used again.
/** Opens and closes the trees in a panel, for the model half - see IKIDMCPTreeControl.h. It is
	here for the linker's sake: NodeID's constructor lives in the widget library, which the model
	half does not link (measured 2026-09-04, LNK2019). */
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUITreeControlImpl, kKIDMCPUIPrefix + 9)
// The Blue Pencil (2026-09-06).
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilToolImpl,             kKIDMCPUIPrefix + 10)	// ITool (CTool subclass). KIDMCPUIPencilTool.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilCursorProviderImpl,   kKIDMCPUIPrefix + 11)	// ICursorProvider (CToolCursorProvider subclass): the pencil cursor. KIDMCPUIPencilTool.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilTrackerImpl,          kKIDMCPUIPrefix + 12)	// ITracker (CTracker subclass): the stroke. KIDMCPUIPencilTracker.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilTrackerEHImpl,        kKIDMCPUIPrefix + 13)	// IEventHandler (CTrackerEventHandler subclass): forwards the drag and the release
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilTrackerRegisterImpl,  kKIDMCPUIPrefix + 14)	// ITrackerRegister
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilDialogControllerImpl, kKIDMCPUIPrefix + 15)	// IDialogController (CDialogController subclass). KIDMCPUIPencilDialog.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPencilSpriteImpl,           kKIDMCPUIPrefix + 16)	// ISprite (NoHandleSprite subclass): the stroke while the button is down, at the pencil's width. KIDMCPUIPencilTracker.cpp
/** Reads InDesign's own user interface for the model half - panels, dialogs, widgets, the keyboard's holder, the
	canvas, the front layout view (IKIDMCPUiReader.h, 2026-10-24: the readings moved here from the model half's
	KIDMCPUiRead.cpp, because they call UI components). Added to kSessionBoss by KIDMCPUI.fr. KIDMCPUIUiReader.cpp */
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIUiReaderImpl, kKIDMCPUIPrefix + 17)
// The palette manager's service (2026-10-29): its provider, and the IPaletteMgrService. KIDMCPUIMenuBar.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPaletteMgrServiceProviderImpl, kKIDMCPUIPrefix + 18)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPaletteMgrServiceImpl,         kKIDMCPUIPrefix + 19)
// Hears one widget for the length of a press (2026-10-31). KIDMCPUIPressWatch.h
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIPressWatchImpl, kKIDMCPUIPrefix + 20)
// The command log's dialog observer (2026-11-08). KIDMCPUILogDialog.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUILogDialogObserverImpl, kKIDMCPUIPrefix + 21)
// ...and its rows panel's event handler - the wheel (2026-11-08, a DVHostedWidgetEH subclass). KIDMCPUILogDialog.cpp
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUILogRowsEHImpl, kKIDMCPUIPrefix + 22)
// Repeat Last Action (2026-11-17, KIDMCPUIRepeatWatch.cpp): the post-notify IActionComponent, and the session's observer.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIRepeatWatchImpl, kKIDMCPUIPrefix + 23)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIRepeatObserverImpl, kKIDMCPUIPrefix + 24)
// +25 to +29 were the Last Action windows' observers and their lists' three (2026-11-17 to 2026-12-13) - retired, not reused.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIClickWatchImpl, kKIDMCPUIPrefix + 30)		// IEventWatcher: KIDMCPUIClicks.cpp (2026-12-11)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIClickStartupImpl, kKIDMCPUIPrefix + 31)		// IStartupShutdownService: the same file
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIMainWindowServiceProviderImpl, kKIDMCPUIPrefix + 32)	// IK2ServiceProvider: KIDMCPUIMainWindow.cpp (2026-12-11)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIMainWindowServiceImpl, kKIDMCPUIPrefix + 33)		// IPaletteMgrService: the same file
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIMainWindowStartupImpl, kKIDMCPUIPrefix + 34)		// IStartupShutdownService: the same file
// (2026-12-13, KIDMCPUIRepeatWatch.cpp) ...and its provider and its service.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIRepeatPaletteServiceProviderImpl, kKIDMCPUIPrefix + 35)
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUIRepeatPaletteServiceImpl, kKIDMCPUIPrefix + 36)
// (2026-12-21, KIDMCPUISwitchMenu.cpp) IDynamicMenu on the action component: the NEW switches' pictures put in step with their
//  ticks just before MCP Settings or Preferences opens.
DECLARE_PMID(kImplementationIDSpace, kKIDMCPUISwitchMenuImpl, kKIDMCPUIPrefix + 37)
// next free ImplementationID: kKIDMCPUIPrefix + 38

// ActionIDs:
DECLARE_PMID(kActionIDSpace, kKIDMCPUIAboutActionID, kKIDMCPUIPrefix + 0)
// kKIDMCPUIPrefix + 1 (ActionIDSpace, = 2012929; 2009217 in the band left on 2026-11-06) was "open the console dialog", removed 2026-09-02.
/** Opens and closes the loopback HTTP door - the only way in now that the relay is gone.
	ITS LABEL NEVER CHANGES; the check mark carries the state. A label that read "Start" and
	then "Stop" could not be found by app.menuActions.item(name), which would break driving this
	from a script - the one thing the plug-in exists for.
	= 2012930 (2009218 until 2026-11-06). That number was recorded in memory as the way to open the door without
	 a person (app.menuActions.itemByID(2009218).invoke()) and said here never to change; it changed once, with the prefix,
	 when the UI got a band of its own. The way that names no number: app.kmcpHttp = \"start\" (the model's).
*/
DECLARE_PMID(kActionIDSpace, kKIDMCPUIHttpServerActionID, kKIDMCPUIPrefix + 2)
/** Lets the MCP client move the real pointer and send keystrokes. OFF until a person turns it on;
	since 2026-09-06 the choice is remembered across restarts (KIDMCPStartupShutdown.cpp - "OFF at
	every start" stood here until 2026-10-12). Its state shows as a check mark, like the door above.
	See IKIDMCPInputControl.h for why this is a menu item rather than an argument on the call.
*/
DECLARE_PMID(kActionIDSpace, kKIDMCPUIInputSwitchActionID, kKIDMCPUIPrefix + 3)
// kKIDMCPUIPrefix + 4 AND + 5 WERE kKIDMCPUIDiffCloneActionID / kKIDMCPUIDiffRewindActionID
//  (2026-09-01 to 2026-09-02, ActionIDs 2009220 / 2009221 - 2012932 / 2012933 in this band): the Diff Method sub-menu that chose
//  between a database copy and undo/redo as verify's "before". The undo/redo route is gone and
//  the copy is the only route, so the menu went. RETIRED, NOT FREE - a keyboard shortcut set or a
//  script that still names the numbers must not find something else behind them.
// kKIDMCPUIPrefix + 6 WAS kKIDMCPUIStartTaskActionID (2026-09-02 to 2026-12-20, ActionID 2012934 - 2009222 until 2026-11-06):
//  Start Task Now, "Clear Task Start (document, time)" while the active document held a task start. Retired on 2026-12-20: a
//  call takes its document's start in front of its first write and asks when the request changes, so the person had nothing
//  to press; and Clear Task Start let the AI's start go unasked, with what task_diff compares against. A script takes one with
//  doc.kesTaskStart() and lets it go with doc.kesTaskEnd(). RETIRED, NOT FREE.
// kKIDMCPUIPrefix + 7 WAS kKIDMCPUICompareWithKcmActionID (2026-09-02 to 2026-10-12, ActionID
//  2009223 - 2012935 in this band): "Compare with another plug-in" - the front document's task-start copy lent to
//  another plug-in as the Source of its comparison. Retired on 2026-10-12. RETIRED, NOT FREE.
// kKIDMCPUIPrefix + 8 WAS kKIDMCPUIRevertSelectionActionID (2026-09-03, one evening, ActionID
//  2009224 - 2012936 in this band): "Revert Selection to Task Start" - the selected items replaced by their task-start
//  selves in place. Measured to IDENTICAL TO THE PIXEL, then dropped in favour of the clipboard
//  form below. RETIRED, NOT FREE.
// kKIDMCPUIPrefix + 9 WAS kKIDMCPUICopyFromOriginActionID (2026-09-03 to 2026-11-06, ActionID 2012937 - 2009225 in the band
//  left on 2026-11-06): "Copy Selection from Task Start", the selection's task-start self on the clipboard (page items, or
//  text under the Type tool). + 10 WAS kKIDMCPUICopyDeletedActionID (2012938 / 2009226): "Copy Deleted Items from Task
//  Start". Both off the menu on 2026-11-06 - what a script can do is kept for scripts: the copies are the task-start DOM's
//  to give. RETIRED, NOT FREE: a shortcut a person gave
//  either would otherwise wake a stranger.
// kKIDMCPUIPrefix + 11 WAS kKIDMCPUICopyTextActionID (2026-09-03, one afternoon, ActionID
//  2009227 - 2012939 in this band): "Copy Text Selection from Task Start" as an item of its own. Folded into
//  kKIDMCPUICopyFromOriginActionID the same evening (the active tool tells the two apart).
//  RETIRED, NOT FREE.
// kKIDMCPUIPrefix + 12 WAS kKIDMCPUIHttpAtStartupActionID (2026-09-04 to 2026-11-06, ActionID 2012940 - 2009228 in the
//  band left on 2026-11-06): "Open MCP HTTP Server at Startup". It and MCP HTTP Server said the same thing twice
//  (2026-11-06) - the door's own item keeps its state for the next start now (IKIDMCPHttpControl::SetListening).
//  RETIRED, NOT FREE.

// kKIDMCPUIPrefix + 13 WAS kKIDMCPUIVerifyEveryChangeActionID (2026-09-04 to 2026-12-20): "Verify Every Change", a person's
//  switch over whether a script's call was reported at all. A call always reports what it touched now, and every value is
//  compared at the job's end (task_diff) - a test build alone can stop the report (KIDMCPDiag.h's no-call-report).
//  RETIRED, NOT FREE.
/** The Blue Pencil's tool-select shortcut, named by its ToolDef. No ActionDef: the toolbox
	framework supplies a tool's own selection action (another plug-in's code works the same way). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPencilToolActionID, kKIDMCPUIPrefix + 14)
/** "Stop the Running Script" (2026-11-05) - a slot for a KEY, not a command: the person gives it one in Edit > Keyboard Shortcuts
	(Palette Menus, "Kohaku MCP for Adobe InDesign: Stop the Running Script"; the person registers it - none ships),
	and the model half's stop window (KIDMCPScriptStop) takes that key from Windows while a runaway script holds the main thread
	(IKIDMCPUiReader::StopScriptKeys). NO MENU ITEM: InDesign runs an action only when its main thread is free, which is when no
	script runs - from a menu it would be an item that does nothing. DoAction does nothing for that reason, and a press that
	reached InDesign anyway (the hot key refused by Windows) runs it harmlessly once the script has stopped. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIStopScriptActionID, kKIDMCPUIPrefix + 15)
// kKIDMCPUIPrefix + 16 WAS kKIDMCPUIUndoJobActionID (2026-11-05 to 2026-11-08, ActionID 2012944 - 2009232 until 2026-11-06):
//  "Undo to Task Start" - every undo step above the task start, taken back in one go. + 17 WAS kKIDMCPUIRedoJobActionID (2012945
//  / 2009233): "Redo to Task End". Both off the menu on 2026-11-08: the task start is a step of the undo history now, "Start Task
//  (hh:mm:ss)" in InDesign 2026's History panel, which takes the document back to it (KIDMCPTaskStartUndo.h); the MCP side keeps
//  the job's undo (verify action=undo job=true). RETIRED, NOT FREE: a shortcut a person gave either would otherwise wake a stranger.
/** THE SAMPLE SCRIPTS (2026-11-07 - menu items that do, with the properties and methods this plug-in adds, what could not be
	done or was hard before; each usable as an action, without making a document from scratch) - KMCP > ExtendScript Samples.
	Each runs one of docs/samples/*.jsx on the FRONT DOCUMENT as it is - nothing is made to show it off - in an engine of its own
	(KIDMCPUISamples.cpp). Each is an action, so Edit > Keyboard Shortcuts gives it a key (Palette Menus, "Kohaku MCP for Adobe InDesign:
	<name>") - which Inks Under the Pointer needs: from a menu, the pointer is on the menu. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplePressCheckActionID,		kKIDMCPUIPrefix + 18)	// press-check.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleNoBreakActionID,		kKIDMCPUIPrefix + 19)	// mark-no-break-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleClearMarksActionID,		kKIDMCPUIPrefix + 20)	// clear-sample-marks.jsx
// kKIDMCPUIPrefix + 21 AND + 22 WERE "Remember How the Pages Look" and "Show Pages That Look Different" (2026-11-07, one evening):
//  taken off the menu; the Page Looks demo shows the hashes instead. Retired, not reused.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleInksActionID,			kKIDMCPUIPrefix + 23)	// inks-under-the-pointer.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleLookUpWordActionID,		kKIDMCPUIPrefix + 24)	// words-for-the-selection.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplePathLengthActionID,		kKIDMCPUIPrefix + 25)	// path-lengths.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleCopyAddressesActionID,	kKIDMCPUIPrefix + 26)	// copy-link-addresses.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleSortRowsActionID,		kKIDMCPUIPrefix + 27)	// sort-table-rows.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleDuplicateRowActionID,	kKIDMCPUIPrefix + 28)	// duplicate-row-below.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleLockStoriesActionID,	kKIDMCPUIPrefix + 29)	// lock-selected-stories.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplePlacePdfActionID,		kKIDMCPUIPrefix + 30)	// place-every-pdf-page.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleUnusedStylesActionID,	kKIDMCPUIPrefix + 31)	// delete-unused-paragraph-styles.jsx
// THE SEPARATORS ARE ACTIONIDS TOO: "to add a separator, append a "-" to the full path ... and pass a valid ActionID ... (but not
//  one that's registered with the IActionManager)" (IMenuManager.h) - so these have a MenuDef and no ActionDef.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplesColumnSeparatorActionID,	kKIDMCPUIPrefix + 32)	// on the column, above the sub-menu
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplesSeparator1ActionID,	kKIDMCPUIPrefix + 33)	// in it: after the screen-only marks
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplesSeparator2ActionID,	kKIDMCPUIPrefix + 34)	// before the ones that change the document
/** THE DEMOS (2026-11-07 - the scripts used as actions in one sub-menu, and samples that make a document from scratch so
	their effect is seen at a glance in another) - KMCP > ExtendScript Samples > Demos. Each makes a new document holding
	what one of the Actions works on and shows what it does; three then run that Action on it (KIDMCPUISamples.cpp's fThen).
	Not in Keyboard Shortcuts: a demo is chosen once, not pressed. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoPressCheckActionID,		kKIDMCPUIPrefix + 35)	// demo-press-check.jsx, then press-check.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoNoBreakActionID,			kKIDMCPUIPrefix + 36)	// demo-no-break-text.jsx, then mark-no-break-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoPageLooksActionID,		kKIDMCPUIPrefix + 37)	// demo-page-looks.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoInksActionID,				kKIDMCPUIPrefix + 38)	// demo-inks.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoLookUpWordActionID,		kKIDMCPUIPrefix + 39)	// demo-look-up-word.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoPathLengthsActionID,		kKIDMCPUIPrefix + 40)	// demo-path-lengths.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoClipboardActionID,		kKIDMCPUIPrefix + 41)	// demo-clipboard.jsx
// kKIDMCPUIPrefix + 42 AND + 43 WERE "Table Sort Demo" and "Row Duplicate Demo" (2026-11-07, one evening): taken off the
//  menu; the Actions Sort Table Rows and Duplicate Table Row Below stay. Retired, not reused.
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoLockStoriesActionID,		kKIDMCPUIPrefix + 44)	// demo-lock-stories.jsx
// kKIDMCPUIPrefix + 45 WAS "PDF Pages Demo" (2026-11-07, one evening): taken off the menu; the Action Place Every Page of a
//  PDF stays. Retired, not reused.
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoUnusedStylesActionID,		kKIDMCPUIPrefix + 46)	// demo-unused-styles.jsx, then delete-unused-paragraph-styles.jsx
// Four more demos (2026-11-07 - more of KIDMCP's script additions shown off).
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoFontMetricsActionID,		kKIDMCPUIPrefix + 47)	// demo-font-metrics.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoLineCheckActionID,		kKIDMCPUIPrefix + 48)	// demo-line-check.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoShapesTouchActionID,		kKIDMCPUIPrefix + 49)	// demo-shapes-touch.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoWhatIfActionID,		kKIDMCPUIPrefix + 50)	// demo-what-if.jsx
// Actions > How to Use (2026-11-07 - at the bottom of the Actions menu, each one explained very briefly), after a separator of
// its own.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleHowToActionID,		kKIDMCPUIPrefix + 51)	// actions-how-to.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplesSeparator3ActionID,	kKIDMCPUIPrefix + 52)	// in Actions: before How to Use
// ExtendScript Samples > Save Scripts to the Scripts Panel (2026-11-07 - for a person who wants to see the scripts' code once the
// plug-in is on Exchange; named "Copy ..." first, then "Save" - the IDs keep "Copy"): the compiled-in scripts written
// where the Scripts panel shows them, after a separator of its own.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplesCopyActionID,		kKIDMCPUIPrefix + 53)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplesCopySeparatorActionID,	kKIDMCPUIPrefix + 54)
// Four more Actions (2026-11-07, three of eight ideas): Check Link Alt Text, the Pocket (keep / put), Unlock Item
// Under the Pointer.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleCheckAltTextActionID,		kKIDMCPUIPrefix + 55)	// check-link-alt-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplePocketKeepActionID,		kKIDMCPUIPrefix + 56)	// pocket-keep.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplePocketPutActionID,		kKIDMCPUIPrefix + 57)	// pocket-put.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleUnlockActionID,		kKIDMCPUIPrefix + 58)	// unlock-item-under-pointer.jsx
// Count Words (2026-11-07 late night - document.kesWordCount / kesTextCounts)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleCountWordsActionID,	kKIDMCPUIPrefix + 59)	// count-words.jsx
/** Save Debug Info on This PC (2026-11-07, for Exchange: whatever this plug-in writes to the PC, only while it is chosen
	on the menu - IKIDMCPFileSwitch.h). A switch like the input switch: a fixed label, the check mark carries the
	state, a script cannot turn it (RefusedToAScript). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIFileSwitchActionID,	kKIDMCPUIPrefix + 60)
/** Command Log... (2026-11-08 - a log, as a dialog): opens the log dialog (KIDMCPUILogDialog.cpp). Not a switch -
	a script may open it as a person may (the suite does). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUICommandLogActionID,	kKIDMCPUIPrefix + 61)
// Apply Layer Comp to Selected Images... (2026-11-08 - image.kesLayerComps / kesLayerComp)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleLayerCompActionID,	kKIDMCPUIPrefix + 62)	// apply-layer-comp.jsx
// Offset Path... and Outline Stroke (2026-11-08 - pageItem.kesOffsetPath / kesOutlineStroke)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleOffsetPathActionID,	kKIDMCPUIPrefix + 63)	// offset-path.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleOutlineStrokeActionID,	kKIDMCPUIPrefix + 64)	// outline-stroke.jsx
/** "History: Go to Start Task (hh:mm:ss)" (2026-11-08) - the document moved to its task start's step in the undo history, as a
	click on that step in InDesign 2026's History panel moves it (the panel's interfaces are not in the SDK; ICmdHistory's Undo /
	Redo are, and the panel shows the history they move - KIDMCPTaskStartUndo::GoToStart). kCustomEnabling: named and greyed by
	whether the active document has such a step. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIHistoryTaskStartActionID,	kKIDMCPUIPrefix + 65)
/** "History: Redo All (n)" (2026-11-09) - every step of the active document's redo side redone, one at a time, until it holds none
	(KIDMCPTaskStartUndo::RedoAll). kCustomEnabling: named with the count and greyed when there is none. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIHistoryRedoAllActionID,	kKIDMCPUIPrefix + 66)
/** Print Blue Pencil Marks (2026-11-10): while ticked, what the person drew with the Blue Pencil and the client's marks are
	drawn into what is printed and exported too (IKIDMCPPencilControl::SetPrintsMarks). A fixed label, the check mark
	carries the state. NOT kept for the next start: it is off at every start, so a proof's notes cannot reach a later
	export by being forgotten. A SCRIPT MAY TURN IT, unlike the other four items of MCP Settings (same day): a test of the
	marks in a PDF has to, and a script can make marks that print anyway (kmcpMark's kmcpPrints). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPrintPencilActionID,	kKIDMCPUIPrefix + 67)
/** "Properties and Methods Added to Scripts..." (2026-11-10; named "Script Reference on the Web..." until 2026-11-16, when the name
	was made to say what the page is): opens the page that lists what this plug-in adds to scripting - its properties, methods and
	events, with samples - in the person's browser (kKIDMCPUIScriptReferenceURL below). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIScriptReferenceActionID,	kKIDMCPUIPrefix + 68)
// The DOM of 2026-11-12 in the menus (text coloured from a picture and by formulas, a story's direction, the formula
// paths' demos): four Actions and thirteen Demos.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleColorFromActionID,	kKIDMCPUIPrefix + 69)	// color-text-from-picture.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleRainbowTextActionID,	kKIDMCPUIPrefix + 70)	// rainbow-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleStoryLeftwardActionID,	kKIDMCPUIPrefix + 71)	// story-right-to-left.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleStoryVerticalActionID,	kKIDMCPUIPrefix + 72)	// story-vertical.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoCanLabelActionID,	kKIDMCPUIPrefix + 73)	// demo-can-label.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoDigitalRainActionID,	kKIDMCPUIPrefix + 74)	// demo-digital-rain.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoDrawPathActionID,	kKIDMCPUIPrefix + 75)	// demo-draw-a-path.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoFormulaShapesActionID,	kKIDMCPUIPrefix + 76)	// demo-formula-shapes.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoLensActionID,	kKIDMCPUIPrefix + 77)	// demo-lens-over-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoLettersFormulaActionID,	kKIDMCPUIPrefix + 78)	// demo-letters-by-formula.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoLightsActionID,	kKIDMCPUIPrefix + 79)	// demo-lights-along-a-path.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoMassGameActionID,	kKIDMCPUIPrefix + 80)	// demo-mass-game.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoMorphShapesActionID,	kKIDMCPUIPrefix + 81)	// demo-morph-shapes.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoPictureInTextActionID,	kKIDMCPUIPrefix + 82)	// demo-picture-in-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoRipplesActionID,	kKIDMCPUIPrefix + 83)	// demo-ripples-in-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoSoftenedLettersActionID,	kKIDMCPUIPrefix + 84)	// demo-soft-letters.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoStoryDirectionActionID,	kKIDMCPUIPrefix + 85)	// demo-story-direction.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoFiguresWordsActionID,	kKIDMCPUIPrefix + 86)	// demo-figures-into-words.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleAsciiArtActionID,	kKIDMCPUIPrefix + 87)	// ascii-art-from-picture.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleBlendShapesActionID,	kKIDMCPUIPrefix + 88)	// blend-two-shapes.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleHalftoneDotsActionID,	kKIDMCPUIPrefix + 89)	// halftone-dots-from-picture.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISamplePictureTableActionID,	kKIDMCPUIPrefix + 90)	// picture-as-a-table.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleRepeatAlongActionID,	kKIDMCPUIPrefix + 91)	// repeat-along-path.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleShadeByPictureActionID,	kKIDMCPUIPrefix + 92)	// shade-text-by-picture.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleTaperLinesActionID,	kKIDMCPUIPrefix + 93)	// taper-selected-lines.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleWaveLinesActionID,	kKIDMCPUIPrefix + 94)	// wave-lines-from-picture.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoAsciiArtActionID,	kKIDMCPUIPrefix + 95)	// demo-ascii-art.jsx
/** THE PYTHON SAMPLES (2026-11-14) - KMCP > Python Samples: what only Python brings to a script of InDesign's - charts with
	statistics' figures, a DLL of InDesign's own called through ctypes, the Unicode table, the calendar in the person's
	language. Nothing here repeats an ExtendScript sample, or what InDesign does itself. Each runs a docs/samples .py through
	the Python runner (KIDMCPUISamples.cpp), as one undo step under the item's own words; the three charts are one script
	given its argument. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyBarChartActionID,		kKIDMCPUIPrefix + 96)	// chart-from-table.py bar
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyLineChartActionID,		kKIDMCPUIPrefix + 97)	// chart-from-table.py line
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyPieChartActionID,		kKIDMCPUIPrefix + 98)	// chart-from-table.py pie
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyNameCharactersActionID,	kKIDMCPUIPrefix + 99)	// name-characters.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPySortParagraphsActionID,	kKIDMCPUIPrefix + 100)	// sort-paragraphs.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyDemoCalendarActionID,	kKIDMCPUIPrefix + 101)	// demo-calendar.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyDemoChartsActionID,		kKIDMCPUIPrefix + 102)	// demo-charts.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyDemoIcuActionID,		kKIDMCPUIPrefix + 103)	// demo-icu.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyDemoFirstStepsActionID,	kKIDMCPUIPrefix + 104)	// python-first-steps.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPySamplesCopyActionID,	kKIDMCPUIPrefix + 105)	// Save Scripts to the Scripts Panel (the .py ones)
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPySamplesCopySeparatorActionID,	kKIDMCPUIPrefix + 106)
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPySamplesSeparator1ActionID,	kKIDMCPUIPrefix + 107)	// in its Actions: after the charts
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyHowToActionID,			kKIDMCPUIPrefix + 108)	// python-actions-how-to.py
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPySamplesSeparator2ActionID,	kKIDMCPUIPrefix + 109)	// in its Actions: before How to Use
/** OPEN WITH... (2026-11-15) - on InDesign's own Scripts panel's two menus, under the panel's own Edit Script: Windows' "Open
	with" chooser for the script selected in the panel, of whatever language (KIDMCPUIScriptsPanel.h says why). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIOpenScriptWithActionID,	kKIDMCPUIPrefix + 110)
/** THE FORMULA PICTURES THAT MOVE (2026-11-15) - Demos in ExtendScript: grass grown from rules swaying in a wind, Koch's
	snowflake changing its shape, text round it, and one line of text folded into Sierpinski's triangle (pageItem.kesPlot's
	rules, kesRoundPath, kesDrawPart, app.kesShowNow). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoKochSnowflakeActionID,	kKIDMCPUIPrefix + 111)	// demo-koch-snowflake.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoGrassWindActionID,	kKIDMCPUIPrefix + 112)	// demo-grass-in-the-wind.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoSierpinskiTextActionID,	kKIDMCPUIPrefix + 113)	// demo-sierpinski-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoSnowflakeTextActionID,	kKIDMCPUIPrefix + 114)	// demo-snowflake-text.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoGrassWordsActionID,	kKIDMCPUIPrefix + 115)	// demo-words-in-the-grass.jsx
/** "Using Python in InDesign..." (2026-11-16): opens the page that explains this plug-in's Python - a first script for one new to
	Python, and for a Python programmer how it runs inside InDesign and what KIDMCP adds - in the person's browser
	(kKIDMCPUIPythonGuideURL below), as the item above it opens the list of what it adds to scripting. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPythonGuideActionID,	kKIDMCPUIPrefix + 116)
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoTurningShapesActionID,	kKIDMCPUIPrefix + 117)	// demo-turning-shapes.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoSolidLettersActionID,	kKIDMCPUIPrefix + 118)	// demo-solid-letters.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleConvertSvgActionID,	kKIDMCPUIPrefix + 119)	// convert-svg-to-paths.jsx (2026-11-16)
DECLARE_PMID(kActionIDSpace, kKIDMCPUIDemoHelixActionID,	kKIDMCPUIPrefix + 120)	// demo-helix.jsx (2026-11-16)
// kKIDMCPUIPrefix + 121 to +135 were Repeat Last Action's (2026-11-17 to 2026-12-13): Show Last Action Window (+121), Repeat Last
//  Action (+122), the rows 1 to 10 (+123 to +132; +133 the Last column's separator, registered nowhere), Show Recent Actions Window
//  (+134), Translucent Windows (+135) - retired with the windows (the recent actions are a script's now: app.kesRecentActions), not
//  reused. A shortcut a person gave one went with it.
// (2026-11-17, back 2026-11-18) Remember KIDMCP Dialogs - on the KMCP column: the command log's place kept for the next start -
//  default off (the Last Action windows' places too, until 2026-12-13).
DECLARE_PMID(kActionIDSpace, kKIDMCPUIRememberPlacesActionID,	kKIDMCPUIPrefix + 136)
// (2026-11-18) Six Actions of a sweep of feature requests, run for real before they went on the menu (each with its NEW mark).
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleCheckAccessibilityActionID,	kKIDMCPUIPrefix + 137)	// check-accessibility.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleMarkOverriddenActionID,		kKIDMCPUIPrefix + 138)	// mark-overridden-parent-items.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleShowLineNumbersActionID,		kKIDMCPUIPrefix + 139)	// show-line-numbers.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleStyleOverridesActionID,		kKIDMCPUIPrefix + 140)	// mark-style-overrides.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleExportSelectedPagesActionID,	kKIDMCPUIPrefix + 141)	// export-selected-pages.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleJsonTableActionID,			kKIDMCPUIPrefix + 142)	// json-to-table.jsx
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleInspectPlugInsActionID,		kKIDMCPUIPrefix + 144)	// inspect-plug-ins.jsx (2026-11-25 as Manage Plug-Ins, read-only since 2026-12-11; +143 is Allow Screen Capture's, retired - never reused)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISampleMarkKinsokuActionID,		kKIDMCPUIPrefix + 145)	// mark-kinsoku-lines.jsx (2026-12-10)
// (kKIDMCPUIPrefix + 143 was Allow Screen Capture - 2026-11-23 to 11-24, retired with the screen copy: the screen is never
//  copied now. Not given again: a keyboard shortcut set may still name it.)
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPyDllFunctionsActionID,	kKIDMCPUIPrefix + 146)	// list-dll-functions.py (2026-12-13)
/** Tell Me About New Versions (2026-12-16), under Preferences (under MCP Settings for its first evening): while ticked, GitHub is asked - when it is ticked, then at a start
	a day or more after the last time - whether the public repository offers a version above this one (KIDMCPVersionCheck.h, the
	model half). A fixed label, the check mark carries the state. A PERSON'S SWITCH: turning it on is refused to a script and to a
	press through the door, as the switches that give more are. Kept for the next start. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIVersionNoticeActionID,	kKIDMCPUIPrefix + 147)
/** The new version's item (2026-12-16): the column's first, there only while the switch is on and a release above this one is
	known, with the NEW mark. Its name is set as the menu opens - "New Version 0.3.5 Is Out - Open the Download Page..." - and it
	opens that release's page in the browser, which takes the title's " New" away (the item stays). A person's: a script and a
	press through the door are refused (it would take New away unseen). */
DECLARE_PMID(kActionIDSpace, kKIDMCPUINewVersionActionID,	kKIDMCPUIPrefix + 148)
/** Warn When IDML Reading Skips Things (2026-12-18), under Preferences: app.kesImportAlert's choice - the warning after a person
	opened an IDML or placed a snippet that had things skipped (KIDMCPImportProblems.h). Anyone's: a script may turn it already. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIImportAlertActionID,	kKIDMCPUIPrefix + 149)
/** Warn Even About Harmless Skips (2026-12-18), under Preferences: app.kesImportAlertHarmless's choice - the warning lists what
	is harmless too, marked. Anyone's, as the one above. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIImportHarmlessActionID,	kKIDMCPUIPrefix + 150)
/** Save a Copy at Each Task Start (2026-12-18), under MCP Settings: a copy of each document beside it at each task start
	(IKIDMCPCopySwitch.h). A person's - a script and the door's own press are refused, either way. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopySwitchActionID,	kKIDMCPUIPrefix + 151)
DECLARE_PMID(kActionIDSpace, kKIDMCPUITakeBackJobActionID,	kKIDMCPUIPrefix + 152)	// (2026-12-19) History: Take Back the Job (N documents)...
/** Task Start Copies to Keep (2026-12-19), a sub-menu of MCP Settings: how many copies a document's task starts keep - 1 to 10,
	the tick on the number kept (IKIDMCPCopySwitch.h). TEN IDs IN A ROW: the number is the ID less the first, plus one. A
	person's, as the switch above. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept1ActionID,	kKIDMCPUIPrefix + 153)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept2ActionID,	kKIDMCPUIPrefix + 154)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept3ActionID,	kKIDMCPUIPrefix + 155)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept4ActionID,	kKIDMCPUIPrefix + 156)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept5ActionID,	kKIDMCPUIPrefix + 157)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept6ActionID,	kKIDMCPUIPrefix + 158)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept7ActionID,	kKIDMCPUIPrefix + 159)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept8ActionID,	kKIDMCPUIPrefix + 160)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept9ActionID,	kKIDMCPUIPrefix + 161)
DECLARE_PMID(kActionIDSpace, kKIDMCPUICopiesKept10ActionID,	kKIDMCPUIPrefix + 162)
/** Let the AI Keep Helper Scripts (2026-12-19), under MCP Settings: whether a script that came through the door may keep
	Python functions as files in the person's Scripts Panel folder and use the ones kept (IKIDMCPHelperSwitch.h). A person's -
	a script's invoke is refused, and the door's own press that would turn it on. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIHelperSwitchActionID,	kKIDMCPUIPrefix + 163)
/** List Kept Helper Scripts... (2026-12-19), under MCP Settings: an alert with the helpers in use - when each was kept, by
	which client, how often it ran - and where the files and their list are, a button away from Explorer. Anyone's: it turns
	nothing. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUIHelperListActionID,	kKIDMCPUIPrefix + 164)
/** Sound When a Job Ends (2026-12-21), a sub-menu of MCP Settings: the sound this PC makes when task_diff lets a job go
	(IKIDMCPSoundSwitch.h) - the voices, a separator, the times; the ticks on the voice and the times chosen. IN ROWS: the
	voice is the ID less the first (0 None to 5 Windows Sound), the times the ID less Once's, plus one. A person's - a
	script's invoke is refused, and the door's own press. */
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundNoneActionID,	kKIDMCPUIPrefix + 165)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundChimeActionID,	kKIDMCPUIPrefix + 166)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundBellsActionID,	kKIDMCPUIPrefix + 167)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundGlassActionID,	kKIDMCPUIPrefix + 168)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundIronActionID,	kKIDMCPUIPrefix + 169)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundWindowsActionID,	kKIDMCPUIPrefix + 170)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundSeparatorActionID,	kKIDMCPUIPrefix + 171)	// a separator: nothing registers it
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundOnceActionID,	kKIDMCPUIPrefix + 172)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundTwiceActionID,	kKIDMCPUIPrefix + 173)
DECLARE_PMID(kActionIDSpace, kKIDMCPUISoundThreeTimesActionID,	kKIDMCPUIPrefix + 174)
// (2026-12-21) The dynamic item of each of MCP Settings and Preferences: never shown - InDesign shows no dynamic item - and never
//  chosen; it has InDesign call IDynamicMenu::RebuildMenu just before its sub-menu opens (KIDMCPUISwitchMenu.cpp), as the
//  placeholder of the SDK's dynamicmenu sample does.
DECLARE_PMID(kActionIDSpace, kKIDMCPUISettingsPicturesActionID,	kKIDMCPUIPrefix + 175)
DECLARE_PMID(kActionIDSpace, kKIDMCPUIPreferencesPicturesActionID,	kKIDMCPUIPrefix + 176)
// next free ActionID: kKIDMCPUIPrefix + 177

// WidgetIDs:
// kKIDMCPUIPrefix + 0 and + 1 (WidgetIDSpace) were the console dialog and its body, removed 2026-09-02.
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUIPencilToolWidgetID,   kKIDMCPUIPrefix + 2)	// the toolbox slot (CTool::InitWidget)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUIPencilDialogWidgetID, kKIDMCPUIPrefix + 3)	// the note dialog
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUIPencilEditWidgetID,   kKIDMCPUIPrefix + 4)	// its one edit box
// The command log's dialog (2026-11-08 - KIDMCPUILogDialog.cpp): the dialog, its five Show: boxes, the log and its scroll bar,
// the four buttons and the count of lines.
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogDialogWidgetID,    kKIDMCPUIPrefix + 5)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogCommandsWidgetID,  kKIDMCPUIPrefix + 6)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogToolsWidgetID,     kKIDMCPUIPrefix + 7)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogScriptsWidgetID,   kKIDMCPUIPrefix + 8)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogPersonWidgetID,    kKIDMCPUIPrefix + 9)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogInnerWidgetID,     kKIDMCPUIPrefix + 10)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogTextWidgetID,      kKIDMCPUIPrefix + 11)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogScrollBarWidgetID, kKIDMCPUIPrefix + 12)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogPauseWidgetID,     kKIDMCPUIPrefix + 13)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogClearWidgetID,     kKIDMCPUIPrefix + 14)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogCopyWidgetID,      kKIDMCPUIPrefix + 15)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogSaveWidgetID,      kKIDMCPUIPrefix + 16)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogCountWidgetID,     kKIDMCPUIPrefix + 17)
// The log's rows (one line each - KIDMCPUI.fr's KIDMCPUI_LOG_ROW): ONE id for all of them, found by their place in the log's panel,
// not by id (a widget id needs to be unique only where it is looked up).
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogRowWidgetID,       kKIDMCPUIPrefix + 18)
// The Translucent box (2026-11-08) - faint while the pointer is elsewhere, as another plug-in's Find/Change dialog (KIDMCPUILogDialog.cpp).
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogTranslucentWidgetID, kKIDMCPUIPrefix + 19)
// The Output and Answers boxes (2026-11-15): what a script printed where nobody was reading, and what each tools/call answered.
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogOutputWidgetID,    kKIDMCPUIPrefix + 20)
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogAnswersWidgetID,   kKIDMCPUIPrefix + 21)
// The line of Python under the log (2026-11-15): Enter runs it, and what it gave is the log's output.
DECLARE_PMID(kWidgetIDSpace, kKIDMCPUILogLineWidgetID,      kKIDMCPUIPrefix + 22)
// +23 to +27, +34 and +35 were the Last Action and Recent Actions windows, their lists and their rows (2026-11-17 to 2026-12-13;
//  +28 to +33 were free since that evening) - retired, not reused.
// next free WidgetID: kKIDMCPUIPrefix + 36

// Menu positions:
#define kKIDMCPUIAboutMenuItemPosition		1.0
// Where the commands sit within the plug-in's own menu-bar column (below). They are written
// TWICE - once in KIDMCPUI.fr, which declares the column at startup, and once in
// KIDMCPUIMenuBar.cpp, which puts the children back every time the column is rebuilt under a new
// title. Both spellings are these constants, so they cannot drift into a menu whose items swap
// places on the first rebuild. But the LIST of items is written twice too, and nothing ties those
// together: two items were in the .fr and not in the rebuild from 2026-09-04 to 2026-10-12.
#define kKIDMCPUINewVersionMenuItemPosition	0.5	// (2026-12-16) above all, while a newer release is known - added by the rebuild alone
// (1.0 was Start Task Now, 2026-09-02 to 2026-12-20 - retired with its ActionID.)
// (1.1 and 1.2 were Undo to Task Start / Redo to Task End, 2026-11-05 to 2026-11-08 - retired with their ActionIDs.)
#define kKIDMCPUIHistoryTaskStartMenuItemPosition	1.1	// (2026-11-08) first since 2026-12-20: back (or forward) to the task start
#define kKIDMCPUIHistoryRedoAllMenuItemPosition		1.2	// (2026-11-09) and every step of the redo side redone
#define kKIDMCPUITakeBackJobMenuItemPosition		1.15	// (2026-12-19) every document of the job back to its own task start
#define kKIDMCPUICommandLogMenuItemPosition	1.6	// (2026-11-08) the log of the job and everything else - with the task's items
// (1.5 was Compare with another plug-in's slot, retired on 2026-10-12.)
// (1.7, 1.75 and 1.8 were the Copy ... from Task Start items' slots, off the menu on 2026-11-06.)
// THE MCP SETTINGS SUB-MENU (2026-11-10): the switches gathered under one item of the column. EACH IS UNTICKED UNTIL A PERSON
//  TICKS IT.
#define kKIDMCPUISettingsMenuPosition		5.0
// THE PREFERENCES SUB-MENU (2026-12-16): what is the plug-in's own and not the MCP side's - under MCP Settings, above the
//  separator. Tell Me About New Versions stood under MCP Settings for its first evening; the person moved it here, it not being
//  the MCP side's. Remember KIDMCP Dialogs came here from the column on 2026-12-18 (the person's word): it is the plug-in's
//  own too - where its window opens.
#define kKIDMCPUIPreferencesMenuPosition	6.0
// Within it, IN THE ALPHABETICAL ORDER OF THE NAMES THE MENU SHOWS (2026-12-19) - a new item goes where its name puts it:
#define kKIDMCPUIRememberPlacesMenuItemPosition		1.0	// (2026-12-18) Remember KIDMCP Dialogs - on the column at 1.8 before
#define kKIDMCPUIVersionNoticeMenuItemPosition	2.0	// (2026-12-16) Tell Me About New Versions
// THE TWO Warn... ARE A PAIR, NOT PLACED BY NAME BETWEEN THEMSELVES: the second widens the first, so it stands under it.
#define kKIDMCPUIImportAlertMenuItemPosition	3.0	// (2026-12-18) Warn When IDML Reading Skips Things
#define kKIDMCPUIImportHarmlessMenuItemPosition	3.1	// (2026-12-18) Warn Even About Harmless Skips - under the one it widens
// Within MCP Settings:
// MCP HTTP SERVER STANDS FIRST - the one item that is not placed by its name: the door is what the menu is for.
#define kKIDMCPUIHttpServerMenuItemPosition	2.0
// (2.5 was Open MCP HTTP Server at Startup's slot, off the menu on 2026-11-06 - the door's item keeps its state.)
// AFTER THE DOOR, IN THE ALPHABETICAL ORDER OF THE NAMES THE MENU SHOWS: Allow..., Let..., Print..., Save..., Sound..., Task Start...
//  A new item goes where its name puts it.
#define kKIDMCPUIInputSwitchMenuItemPosition	3.0	// Allow Keyboard and Mouse Input
#define kKIDMCPUIHelperSwitchMenuItemPosition	3.2	// (2026-12-19) Let the AI Keep Helper Scripts - by name, after Allow Keyboard and Mouse Input
#define kKIDMCPUIHelperListMenuItemPosition	3.3	// (2026-12-19) List Kept Helper Scripts... - by name, after Let the AI Keep Helper Scripts
#define kKIDMCPUIPrintPencilMenuItemPosition	3.5	// (2026-11-10) the marks into print and PDF - the one of the six that is not kept
#define kKIDMCPUICopySwitchMenuItemPosition	3.6	// (2026-12-18) a copy of each document at each task start - by name, before Save Debug Info
#define kKIDMCPUIFileSwitchMenuItemPosition	3.7	// (2026-11-07) files of this plug-in's own on the PC
#define kKIDMCPUIJobSoundMenuPosition		3.75	// (2026-12-21) Sound When a Job Ends, a sub-menu - by name, after Save Debug Info; voices at 1 to 6, the separator 7, times 8 to 10
#define kKIDMCPUICopiesKeptMenuPosition		3.8	// (2026-12-19) Task Start Copies to Keep, a sub-menu - last by name; its ten items stand at 1 to 10
// (1.8 on the column was Remember KIDMCP Dialogs' from 2026-11-18 to 2026-12-18 - under Preferences since, above; 1.7 was the
//  Last Action sub-menu's, 2026-11-17 to 2026-12-13.)
// Position 4.0 was the Diff Method sub-menu (retired 2026-09-02, see the ActionIDs above), then Verify Every Change's
//  (2026-09-04 to 2026-12-20).
// (2026-11-10) Last, under ExtendScript Samples (10.0, below): the two items about scripting stand together under the separator.
#define kKIDMCPUIScriptReferenceMenuItemPosition	10.5
#define kKIDMCPUIPythonGuideMenuItemPosition		10.6	// (2026-11-16) and the page on Python, under it
// The ExtendScript Samples sub-menu (2026-11-07): below everything else, after a separator - the column's own items are its job; these
// are what a person tries it for. Its items' positions are KIDMCPUISamples.cpp's table, the .fr's MenuDef says the same numbers.
#define kKIDMCPUISamplesColumnSeparatorPosition	9.0
#define kKIDMCPUISamplesMenuPosition			10.0
// The Python Samples sub-menu (2026-11-14): under the ExtendScript ones, above Script Reference. The same two sub-menus
// and the same Save item in it; its items in the alphabetical order of their names, the three charts first.
#define kKIDMCPUIPySamplesMenuPosition			10.2
#define kKIDMCPUIPyBarChartPosition				1.0		// Bar Chart from the Selected Table
#define kKIDMCPUIPyLineChartPosition			2.0		// Line Chart from the Selected Table
#define kKIDMCPUIPyPieChartPosition				3.0		// Pie Chart from the Selected Table
#define kKIDMCPUIPySamplesSeparator1Position	3.5
#define kKIDMCPUIPyNameCharactersPosition		5.0		// Name the Selected Characters
#define kKIDMCPUIPySortParagraphsPosition		6.0		// Sort Selected Paragraphs in Dictionary Order
#define kKIDMCPUIPyDllFunctionsPosition			7.0		// List Functions in DLLs... (2026-12-13)
#define kKIDMCPUIPySamplesSeparator2Position	8.5
#define kKIDMCPUIPyHowToPosition				9.0		// How to Use - last, as in the ExtendScript Actions
#define kKIDMCPUIPyDemoCalendarPosition			1.0		// Calendar Demo
#define kKIDMCPUIPyDemoChartsPosition			2.0		// Charts Demo
#define kKIDMCPUIPyDemoIcuPosition				3.0		// DLL Demo (InDesign's Own ICU)
#define kKIDMCPUIPyDemoFirstStepsPosition		4.0		// First Steps Demo
// Open With... on InDesign's own Scripts panel's menus. Their names as the Menu Manager knows them - the row's menu and the
// panel menu (app.findKeyStrings of each menu's shown name answers $ID/RtMenuScriptPanel and $ID/ScriptPanelPopup). The item
// stands after the panel's own Edit Script (kScriptPanelEditMenuPosition 1200.0) and before the separator under it (2000.0 -
// AdobeMenuPositions.h).
#define kKIDMCPUIScriptsPanelRowMenuName		"RtMenuScriptPanel"
#define kKIDMCPUIScriptsPanelMenuName			"ScriptPanelPopup"
#define kKIDMCPUIOpenScriptWithPosition			1250.0
// Within it, two sub-menus: Actions (on the front document) and Demos (each makes a document of its own).
#define kKIDMCPUISamplesActionsMenuPosition		1.0
#define kKIDMCPUISamplesDemosMenuPosition		2.0
#define kKIDMCPUISamplesCopySeparatorPosition	2.5
#define kKIDMCPUISamplesCopyPosition			3.0
// Within Actions: marks on the screen only, then what reads and looks, then what changes the document - each group between its
// separators in the alphabetical order of the names the menu shows (KIDMCPUI_enUS.fr; 2026-11-08). A new item goes into its group
// at its name's place in the alphabet.
#define kKIDMCPUISampleCheckAltTextPosition		1.0		// Check Link Alt Text
#define kKIDMCPUISampleClearMarksPosition		2.0		// Clear Sample Marks
#define kKIDMCPUISamplePressCheckPosition		3.0		// Press Check
#define kKIDMCPUISampleNoBreakPosition			3.2		// Show No Break Text
#define kKIDMCPUISamplesSeparator1Position		3.5
#define kKIDMCPUISampleCopyAddressesPosition	5.0		// Copy All Web Addresses
#define kKIDMCPUISampleCountWordsPosition		6.0		// Count Words
#define kKIDMCPUISampleInksPosition				7.0		// Inks Under the Pointer
#define kKIDMCPUISamplePathLengthPosition		8.0		// Length of Selected Paths
#define kKIDMCPUISampleLookUpWordPosition		9.0		// Look Up the Selected Word
#define kKIDMCPUISamplesSeparator2Position		9.5
#define kKIDMCPUISampleLayerCompPosition		10.0	// Apply Layer Comp to Selected Images...
#define kKIDMCPUISampleUnusedStylesPosition		11.0	// Delete Unused Paragraph Styles...
#define kKIDMCPUISampleDuplicateRowPosition		12.0	// Duplicate Table Row Below
#define kKIDMCPUISamplePocketKeepPosition		13.0	// Keep Selected Items in the Pocket
#define kKIDMCPUISampleLockStoriesPosition		14.0	// Lock or Unlock Selected Stories
#define kKIDMCPUISampleOffsetPathPosition		15.0	// Offset Path...
#define kKIDMCPUISampleOutlineStrokePosition	16.0	// Outline Stroke
#define kKIDMCPUISamplePlacePdfPosition			17.0	// Place Every Page of a PDF...
#define kKIDMCPUISamplePocketPutPosition		18.0	// Put Kept Items Here
#define kKIDMCPUISampleSortRowsPosition			19.0	// Sort Table Rows
#define kKIDMCPUISampleUnlockPosition			19.2	// Unlock Item Under the Pointer
#define kKIDMCPUISampleColorFromPosition		10.5	// Color Text from Picture
#define kKIDMCPUISampleConvertSvgPosition		10.7	// Convert Selected SVGs to Paths
#define kKIDMCPUISampleRainbowTextPosition		18.5	// Rainbow Text
#define kKIDMCPUISampleStoryLeftwardPosition		19.05	// Story Right to Left
#define kKIDMCPUISampleStoryVerticalPosition		19.1	// Story Vertical
#define kKIDMCPUISampleAsciiArtPosition		10.2	// ASCII Art from Picture...
#define kKIDMCPUISampleBlendShapesPosition		10.3	// Blend Two Shapes
#define kKIDMCPUISampleHalftoneDotsPosition		12.5	// Halftone Dots from Picture
#define kKIDMCPUISamplePictureTablePosition		16.5	// Picture as a Table
#define kKIDMCPUISampleRepeatAlongPosition		18.7	// Repeat Along Path
#define kKIDMCPUISampleShadeByPicturePosition		18.8	// Shade Text by Picture
#define kKIDMCPUISampleTaperLinesPosition		19.15	// Taper Lines
#define kKIDMCPUISampleWaveLinesPosition		19.3	// Wave Lines from Picture
// (2026-11-18) Each in its group, by its name: the marks', the readers', the changers'.
#define kKIDMCPUISampleCheckAccessibilityPosition	0.8		// Check Accessibility
#define kKIDMCPUISampleMarkOverriddenPosition		2.4		// Mark Overridden Parent Items
#define kKIDMCPUISampleStyleOverridesPosition		2.6		// Mark Style Overrides
#define kKIDMCPUISampleShowLineNumbersPosition		3.1		// Show Line Numbers
#define kKIDMCPUISampleExportSelectedPagesPosition	6.5		// Export Selected Pages...
#define kKIDMCPUISampleJsonTablePosition			12.7	// JSON to Table...
#define kKIDMCPUISampleInspectPlugInsPosition		7.5		// Inspect Plug-Ins... (2026-12-11 - it only reads: among the items that change nothing, between Inks Under the Pointer and Length of Selected Paths, as the names go)
#define kKIDMCPUISampleMarkKinsokuPosition		2.2		// Mark Kinsoku Lines (2026-12-10 - between Clear Sample Marks and Mark Overridden Parent Items, as the names go)
#define kKIDMCPUISamplesSeparator3Position		19.5
#define kKIDMCPUISampleHowToPosition			20.0	// How to Use
// Within Demos: the alphabetical order of their names too (2026-11-08).
#define kKIDMCPUIDemoClipboardPosition			1.0		// Clipboard Demo
#define kKIDMCPUIDemoFontMetricsPosition		2.0		// Font Metrics Demo
#define kKIDMCPUIDemoInksPosition				3.0		// Inks Demo
#define kKIDMCPUIDemoLineCheckPosition			4.0		// Line Check Demo
#define kKIDMCPUIDemoNoBreakPosition			5.0		// No Break Text Demo
#define kKIDMCPUIDemoPageLooksPosition			6.0		// Page Looks Demo
#define kKIDMCPUIDemoPathLengthsPosition		7.0		// Path Lengths Demo
#define kKIDMCPUIDemoPressCheckPosition			8.0		// Press Check Demo
#define kKIDMCPUIDemoShapesTouchPosition		9.0		// Shapes Touch Demo
#define kKIDMCPUIDemoLockStoriesPosition		10.0	// Story Lock Demo
#define kKIDMCPUIDemoUnusedStylesPosition		11.0	// Unused Styles Demo
#define kKIDMCPUIDemoWhatIfPosition				12.0	// What-If Demo
#define kKIDMCPUIDemoLookUpWordPosition			13.0	// Word Look-Up Demo
#define kKIDMCPUIDemoFiguresWordsPosition		1.8	// Figures into Words Demo
#define kKIDMCPUIDemoCanLabelPosition		0.5	// Can Label Demo
#define kKIDMCPUIDemoDigitalRainPosition		1.3	// Digital Rain Demo
#define kKIDMCPUIDemoDrawPathPosition		1.6	// Draw a Path Demo
#define kKIDMCPUIDemoFormulaShapesPosition		2.5	// Formula Shapes Demo
#define kKIDMCPUIDemoLensPosition		3.3	// Lens over Text Demo
#define kKIDMCPUIDemoLettersFormulaPosition		3.6	// Letters by Formula Demo
#define kKIDMCPUIDemoLightsPosition		3.8	// Lights along a Path Demo
#define kKIDMCPUIDemoMassGamePosition		4.3	// Mass Game Demo
#define kKIDMCPUIDemoMorphShapesPosition		4.6	// Morph Shapes Demo
#define kKIDMCPUIDemoPictureInTextPosition		7.5	// Picture in Text Demo
#define kKIDMCPUIDemoRipplesPosition		8.5	// Ripples in Text Demo
#define kKIDMCPUIDemoSoftenedLettersPosition		9.3	// Soft Letters Demo
#define kKIDMCPUIDemoStoryDirectionPosition		9.6	// Story Direction Demo
#define kKIDMCPUIDemoAsciiArtPosition		0.3	// ASCII Art Demo
#define kKIDMCPUIDemoGrassWindPosition		2.7	// Grass in the Wind Demo
#define kKIDMCPUIDemoKochSnowflakePosition		3.1	// Koch Snowflake Demo
#define kKIDMCPUIDemoSierpinskiTextPosition		9.1	// Sierpinski Text Demo
#define kKIDMCPUIDemoSnowflakeTextPosition		9.2	// Snowflake Text Demo
#define kKIDMCPUIDemoGrassWordsPosition		13.5	// Words in the Grass Demo
#define kKIDMCPUIDemoTurningShapesPosition		10.5	// Turning Shapes Demo
#define kKIDMCPUIDemoSolidLettersPosition		9.4	// Solid Letters Demo
#define kKIDMCPUIDemoHelixPosition		2.8	// Helix Demo

// "About Plug-ins" sub-menu:
#define kKIDMCPUIAboutMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIAboutMenuKey"
#define kKIDMCPUIAboutMenuPath			kSDKDefStandardAboutMenuPath kKIDMCPCompanyKey

// kKIDMCPUIPluginsMenuKey stood here: the console item's label (the product's name). Removed
//  2026-09-02 with the console. The lesson its comment carried survives in one line: a MenuDef path
//  names the menu that HOLDS the item; the item's own name comes from the ActionDef's string.
// (kKIDMCPUIStartTaskMenuKey - "Start Task Now" - stood here, 2026-09-02 to 2026-12-20.)
// (kKIDMCPUIUndoJobMenuKey / kKIDMCPUIRedoJobMenuKey - "Undo to Task Start" / "Redo to Task End" - stood here, 2026-11-05 to 2026-11-08.)
// (kKIDMCPUICopyTextMenuKey went with its item on 2026-09-03, kKIDMCPUICompareWithKcmMenuKey on 2026-10-12, and
//  kKIDMCPUICopyFromOriginMenuKey, kKIDMCPUICopyDeletedMenuKey and kKIDMCPUIHttpAtStartupMenuKey on 2026-11-06; a string
//  key reserves nothing.)
#define kKIDMCPUIHttpServerMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIHttpServerMenuKey"
#define kKIDMCPUIInputSwitchMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIInputSwitchMenuKey"
#define kKIDMCPUIFileSwitchMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIFileSwitchMenuKey"
#define kKIDMCPUICopySwitchMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUICopySwitchMenuKey"	// (2026-12-18) the key check: no other key
#define kKIDMCPUIHelperSwitchMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIHelperSwitchMenuKey"	// (2026-12-19) the key check: no other key
#define kKIDMCPUIHelperListMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIHelperListMenuKey"	// (2026-12-19) the key check: no other key
// (2026-12-21) The names of the two dynamic items (kKIDMCPUISettingsPicturesActionID) - read only by a script, in app.menuActions.
//  the key check: no other key for either.
#define kKIDMCPUISettingsPicturesKey	kKIDMCPUIStringPrefix "kKIDMCPUISettingsPicturesKey"
#define kKIDMCPUIPreferencesPicturesKey	kKIDMCPUIStringPrefix "kKIDMCPUIPreferencesPicturesKey"
// (2026-12-19) "Task Start Copies to Keep" - a sub-menu of MCP Settings (A PATH COMPONENT, built translated in KIDMCPUIMenuBar.cpp)
//  and its items "1" to "10". The key check: no other key for any of the eleven (kKIDMCPUICopiesKeptMenuKey would have
//  shared kKIDMCPUISampleInksMenuKey's length and character sum).
#define kKIDMCPUICopiesToKeepMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesToKeepMenuKey"
#define kKIDMCPUICopiesKept1MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept1MenuKey"
#define kKIDMCPUICopiesKept2MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept2MenuKey"
#define kKIDMCPUICopiesKept3MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept3MenuKey"
#define kKIDMCPUICopiesKept4MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept4MenuKey"
#define kKIDMCPUICopiesKept5MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept5MenuKey"
#define kKIDMCPUICopiesKept6MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept6MenuKey"
#define kKIDMCPUICopiesKept7MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept7MenuKey"
#define kKIDMCPUICopiesKept8MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept8MenuKey"
#define kKIDMCPUICopiesKept9MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept9MenuKey"
#define kKIDMCPUICopiesKept10MenuKey	kKIDMCPUIStringPrefix "kKIDMCPUICopiesKept10MenuKey"
// (2026-12-21) "Sound When a Job Ends" - a sub-menu of MCP Settings (A PATH COMPONENT, built translated in KIDMCPUIMenuBar.cpp),
//  its six voices and its three times. The key check: no other key for any of the ten.
#define kKIDMCPUIJobSoundMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIJobSoundMenuKey"
#define kKIDMCPUISoundNoneMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundNoneMenuKey"
#define kKIDMCPUISoundChimeMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundChimeMenuKey"
#define kKIDMCPUISoundBellsMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundBellsMenuKey"
#define kKIDMCPUISoundGlassMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundGlassMenuKey"
#define kKIDMCPUISoundIronMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundIronMenuKey"
#define kKIDMCPUISoundWindowsMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundWindowsMenuKey"
#define kKIDMCPUISoundOnceMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundOnceMenuKey"
#define kKIDMCPUISoundTwiceMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundTwiceMenuKey"
#define kKIDMCPUISoundThreeTimesMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISoundThreeTimesMenuKey"
// (2026-11-24) The door's first alert: the button that copies the line registering an MCP client (KIDMCPDoorPass.h). Its length
//  and character sum are no other own key's (the key check).
#define kKIDMCPUICopyConnectLineKey		kKIDMCPUIStringPrefix "kKIDMCPUICopyConnectLineKey"
// (2026-11-24) The switches' alert: the button that shows the settings file in Explorer. No other own key shares its length and
//  character sum (the key check).
#define kKIDMCPUIShowSettingsFileKey	kKIDMCPUIStringPrefix "kKIDMCPUIShowSettingsFileKey"
// (2026-12-19, stage 2 Task 4) History: Go to Start Task's question for a start the AI took - its Go Back and Show Where buttons.
#define kKIDMCPUIGoBackButtonKey		kKIDMCPUIStringPrefix "kKIDMCPUIGoBackButtonKey"
#define kKIDMCPUIShowWhereButtonKey		kKIDMCPUIStringPrefix "kKIDMCPUIShowWhereButtonKey"
#define kKIDMCPUITakeBackJobMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUITakeBackJobMenuKey"	// (2026-12-19, stage 2 Task 7)
#define kKIDMCPUITakeBackButtonKey		kKIDMCPUIStringPrefix "kKIDMCPUITakeBackButtonKey"
// (2026-11-10) "Print Blue Pencil Marks" - its length and character sum are no other own key's (the key check).
#define kKIDMCPUIPrintPencilMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIPrintPencilMenuKey"
// (2026-12-16) Tell Me About New Versions, and the new version's item (its name as Edit > Keyboard Shortcuts lists it; the menu
//  shows the version, set at run time). Their lengths and character sums are no other own key's (the key check).
#define kKIDMCPUIVersionNoticeMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIVersionNoticeMenuKey"
#define kKIDMCPUINewVersionMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUINewVersionMenuKey"
// (2026-12-18) Warn When IDML Reading Skips Things / Warn Even About Harmless Skips - no other own key's length and character
//  sum (the key check, measured that day).
#define kKIDMCPUIImportAlertMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIImportAlertMenuKey"
#define kKIDMCPUIImportHarmlessMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIImportHarmlessMenuKey"
// Repeat Last Action's keys (2026-11-17 to 2026-12-13: its switches, its sub-menu, the windows' titles, "Repeat Last Action"
//  and its 2 to 10, "Recent Action") are retired with the windows - not reused.
// (2026-11-17, back 2026-11-18) "Remember KIDMCP Dialogs" ("Remember Window Places" until the small hours of 2026-11-18 - the key
//  kept) - the key it had that evening; no other own key shares its length and character sum (the key check, 2026-11-18).
#define kKIDMCPUIRememberPlacesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIRememberPlacesMenuKey"
// (2026-11-10) "MCP Settings" - the sub-menu of the five switches. A PATH COMPONENT, as the ExtendScript Samples sub-menu's key is:
//  KIDMCPUIMenuBar.cpp builds it translated. Neither key shares its length and character sum with an own key (the key check).
#define kKIDMCPUISettingsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISettingsMenuKey"
// (2026-12-16) "Preferences" - the sub-menu of what is not the MCP side's. A PATH COMPONENT too, built translated. No other own key
//  shares its length and character sum (the key check: 35, 3048).
#define kKIDMCPUIPreferencesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIPreferencesMenuKey"
// (2026-11-10) "Properties and Methods Added to Scripts..." (named "Script Reference on the Web..." until 2026-11-16 - the key kept)
// and the page it opens: what this plug-in adds to scripting, with samples.
#define kKIDMCPUIScriptReferenceMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIScriptReferenceMenuKey"
#define kKIDMCPUIScriptReferenceURL		"https://kohakunekotarou.github.io/KohakuMCPforInDesign/"	// (2026-12-13) the public repository's page
// (2026-11-16) "Using Python in InDesign..." and the page it opens: this plug-in's Python, from a first script to what KIDMCP adds.
//  NOT "...PythonGuideMenuKey": that one shares its length and character sum (35, 3046) with kKIDMCPUISamplesCopyMenuKey, and one
//   of the two would show its internal name (the key check; this one: 35, 3070, no other key).
#define kKIDMCPUIUsingPythonMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIUsingPythonMenuKey"
#define kKIDMCPUIPythonGuideURL			"https://kohakunekotarou.github.io/KohakuMCPforInDesign/python.html"	// (2026-12-14) the public repository's Python page
#define kKIDMCPUIStopScriptMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIStopScriptMenuKey"	// the action's name in Keyboard Shortcuts (2026-11-05)
#define kKIDMCPUICommandLogMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUICommandLogMenuKey"	// "Command Log..." (2026-11-08)
// (2026-11-08) "History: Go to Start Task" - shares its length and character sum with no own plug-in's key
//  (the key check; the sample generator checks every KIDMCP key).
#define kKIDMCPUIHistoryTaskStartMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUIHistoryTaskStartMenuKey"
// (2026-11-09) "History: Redo All" - shares its length and character sum with no own plug-in's key (the key check).
#define kKIDMCPUIHistoryRedoAllMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIHistoryRedoAllMenuKey"
// The ExtendScript Samples sub-menu and its items (2026-11-07). The sub-menu's key is a PATH COMPONENT: KIDMCPUIMenuBar.cpp builds it
//  translated (PMString(key, kTranslateDuringCall)), or the raw key would show on screen.
#define kKIDMCPUISamplesMenuKey					kKIDMCPUIStringPrefix "kKIDMCPUISamplesMenuKey"
#define kKIDMCPUISamplesActionsMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISamplesActionsMenuKey"		// a path component too
#define kKIDMCPUISamplesDemosMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISamplesDemosMenuKey"		// a path component too
#define kKIDMCPUISamplesCopyMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUISamplesCopyMenuKey"
// The Python Samples sub-menu and its items (2026-11-14). The sub-menu's key is a path component, as the one above.
#define kKIDMCPUIPySamplesMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIPySamplesMenuKey"
#define kKIDMCPUIPySamplesCopyMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIPySamplesCopyMenuKey"
#define kKIDMCPUIPyBarChartMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIPyBarChartMenuKey"
#define kKIDMCPUIPyLineChartMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIPyLineChartMenuKey"
#define kKIDMCPUIPyPieChartMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIPyPieChartMenuKey"
#define kKIDMCPUIPyNameCharactersMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIPyNameCharactersMenuKey"
#define kKIDMCPUIPyDictionarySortMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIPyDictionarySortMenuKey"
#define kKIDMCPUIPyDllFunctionsMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIPyDllFunctionsMenuKey"
#define kKIDMCPUIPyHowToMenuKey					kKIDMCPUIStringPrefix "kKIDMCPUIPyHowToMenuKey"
#define kKIDMCPUIPyDemoCalendarMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIPyDemoCalendarMenuKey"
#define kKIDMCPUIPyDemoChartsMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIPyDemoChartsMenuKey"
#define kKIDMCPUIPyDemoIcuMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIPyDemoIcuMenuKey"
#define kKIDMCPUIPyDemoFirstStepsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIPyDemoFirstStepsMenuKey"
// (2026-11-15) "Open With..." - on the Scripts panel's menus.
#define kKIDMCPUIOpenScriptWithMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIOpenScriptWithMenuKey"
#define kKIDMCPUIDemoPressCheckMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIDemoPressCheckMenuKey"
#define kKIDMCPUIDemoNoBreakMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIDemoNoBreakMenuKey"
#define kKIDMCPUIDemoPageLooksMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIDemoPageLooksMenuKey"
#define kKIDMCPUIDemoInksMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUIDemoInksMenuKey"
#define kKIDMCPUIDemoLookUpWordMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIDemoLookUpWordMenuKey"
#define kKIDMCPUIDemoPathLengthsMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIDemoPathLengthsMenuKey"
#define kKIDMCPUIDemoClipboardMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoClipboardMenuKey"
#define kKIDMCPUIDemoLockStoriesMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUIDemoLockStoriesMenuKey"
#define kKIDMCPUIDemoUnusedStylesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoUnusedStylesMenuKey"
#define kKIDMCPUIDemoFontMetricsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoFontMetricsMenuKey"
#define kKIDMCPUIDemoLineCheckMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoLineCheckMenuKey"
#define kKIDMCPUIDemoShapesTouchMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoShapesTouchMenuKey"
#define kKIDMCPUIDemoWhatIfMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoWhatIfMenuKey"
#define kKIDMCPUIDemoFiguresWordsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoFiguresWordsMenuKey"
#define kKIDMCPUIDemoAsciiArtMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoAsciiArtMenuKey"
#define kKIDMCPUIDemoGrassWindMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoGrassWindMenuKey"
#define kKIDMCPUIDemoKochFlakeMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoKochFlakeMenuKey"
#define kKIDMCPUIDemoSierpinskiTextMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoSierpinskiTextMenuKey"
#define kKIDMCPUIDemoFlakeTextMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoFlakeTextMenuKey"
#define kKIDMCPUIDemoGrassWordsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoGrassWordsMenuKey"
#define kKIDMCPUIDemoTurningShapesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoTurningShapesMenuKey"
#define kKIDMCPUIDemoSolidLettersMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoSolidLettersMenuKey"
#define kKIDMCPUIDemoHelixMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoHelixMenuKey"
#define kKIDMCPUISampleColorFromMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleColorFromMenuKey"
#define kKIDMCPUISampleConvertSvgMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleConvertSvgMenuKey"
#define kKIDMCPUISampleRainbowTextMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleRainbowTextMenuKey"
#define kKIDMCPUISampleAsciiArtMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleAsciiArtMenuKey"
#define kKIDMCPUISampleBlendShapesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleBlendShapesMenuKey"
#define kKIDMCPUISampleHalftoneDotsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleHalftoneDotsMenuKey"
#define kKIDMCPUISamplePictureTableMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISamplePictureTableMenuKey"
#define kKIDMCPUISampleRepeatAlongMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleRepeatAlongMenuKey"
#define kKIDMCPUISampleShadeByPictureMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleShadeByPictureMenuKey"
#define kKIDMCPUISampleTaperLinesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleTaperLinesMenuKey"
#define kKIDMCPUISampleWaveLinesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleWaveLinesMenuKey"
#define kKIDMCPUISampleStoryLeftwardMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleStoryLeftwardMenuKey"
#define kKIDMCPUISampleStoryVerticalMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleStoryVerticalMenuKey"
#define kKIDMCPUIDemoCanLabelMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoCanLabelMenuKey"
#define kKIDMCPUIDemoDigitalRainMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoDigitalRainMenuKey"
#define kKIDMCPUIDemoDrawPathMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoDrawPathMenuKey"
#define kKIDMCPUIDemoFormulaShapesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoFormulaShapesMenuKey"
#define kKIDMCPUIDemoLensMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoLensMenuKey"
#define kKIDMCPUIDemoLettersFormulaMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoLettersFormulaMenuKey"
#define kKIDMCPUIDemoLightsMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoLightsMenuKey"
#define kKIDMCPUIDemoMassGameMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoMassGameMenuKey"
#define kKIDMCPUIDemoMorphShapesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoMorphShapesMenuKey"
#define kKIDMCPUIDemoPictureInTextMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoPictureInTextMenuKey"
#define kKIDMCPUIDemoRipplesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoRipplesMenuKey"
#define kKIDMCPUIDemoSoftenedLettersMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoSoftenedLettersMenuKey"
#define kKIDMCPUIDemoStoryDirectionMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUIDemoStoryDirectionMenuKey"
#define kKIDMCPUISamplePressCheckMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISamplePressCheckMenuKey"
#define kKIDMCPUISampleNoBreakMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISampleNoBreakMenuKey"
#define kKIDMCPUISampleClearMarksMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleClearMarksMenuKey"
#define kKIDMCPUISampleInksMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUISampleInksMenuKey"
#define kKIDMCPUISampleLookUpWordMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleLookUpWordMenuKey"
#define kKIDMCPUISamplePathLengthMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISamplePathLengthMenuKey"
#define kKIDMCPUISampleCopyAddressesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleCopyAddressesMenuKey"
#define kKIDMCPUISampleSortRowsMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISampleSortRowsMenuKey"
#define kKIDMCPUISampleDuplicateRowMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleDuplicateRowMenuKey"
#define kKIDMCPUISampleLockStoriesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleLockStoriesMenuKey"
#define kKIDMCPUISamplePlacePdfMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISamplePlacePdfMenuKey"
#define kKIDMCPUISampleUnusedStylesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleUnusedStylesMenuKey"
#define kKIDMCPUISampleHowToMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUISampleHowToMenuKey"
#define kKIDMCPUISampleCheckAltTextMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleCheckAltTextMenuKey"
// (2026-11-18) The six Actions of a sweep of feature requests. Two names were changed before they were written: ...LineNumbersMenuKey and
//  ...ExportPagesMenuKey had the length and character sum of ...VerifyEveryChangeMenuKey and ...LockStoriesMenuKey (the key check).
#define kKIDMCPUISampleCheckAccessibilityMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISampleCheckAccessibilityMenuKey"
#define kKIDMCPUISampleMarkOverriddenMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleMarkOverriddenMenuKey"
#define kKIDMCPUISampleShowLineNumbersMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleShowLineNumbersMenuKey"
#define kKIDMCPUISampleStyleOverridesMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleStyleOverridesMenuKey"
#define kKIDMCPUISampleExportSelectedPagesMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISampleExportSelectedPagesMenuKey"
#define kKIDMCPUISampleJsonTableMenuKey				kKIDMCPUIStringPrefix "kKIDMCPUISampleJsonTableMenuKey"
#define kKIDMCPUISampleInspectPlugInsMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISampleInspectPlugInsMenuKey"	// KEYSUM
#define kKIDMCPUISampleMarkKinsokuMenuKey			kKIDMCPUIStringPrefix "kKIDMCPUISampleMarkKinsokuMenuKey"
// (2026-11-09) Renamed from kKIDMCPUISamplePocketKeepMenuKey: that key had the length and character sum of
//  kKIDMCPUISamplePressCheckMenuKey (the sample generator checks every KIDMCP key against every own plug-in's).
#define kKIDMCPUISampleKeepInPocketMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleKeepInPocketMenuKey"
#define kKIDMCPUISamplePocketPutMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISamplePocketPutMenuKey"
#define kKIDMCPUISampleUnlockMenuKey		kKIDMCPUIStringPrefix "kKIDMCPUISampleUnlockMenuKey"
#define kKIDMCPUISampleCountWordsMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISampleCountWordsMenuKey"
#define kKIDMCPUISampleLayerCompMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISampleLayerCompMenuKey"
#define kKIDMCPUISampleOffsetPathMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISampleOffsetPathMenuKey"
#define kKIDMCPUISampleOutlineStrokeMenuKey	kKIDMCPUIStringPrefix "kKIDMCPUISampleOutlineStrokeMenuKey"

// The Keyboard Shortcuts editor's Product Areas for this plug-in's commands (2026-09-03 - the menu items made
// shortcut-assignable). The KEY goes in the area field of each ActionDef, and the string table resolves it to the
// VALUE. AREAS OF THEIR OWN, AS A MENU-BAR COLUMN'S (2026-11-17): until then the column's commands were filed under
// "Palette Menus" as "Kohaku MCP for Adobe InDesign: <name>" - another plug-in's shape, a panel's - though KMCP is no panel. InDesign files
// each menu-bar column's commands under an area of its own ("KBSCE Object menu", "KBSCE Scripts menu" - ActionDefs.h),
// and ActionDefs.h lets a third party make a new one (Adobe's own: SDKDef.h's kSDKPluginActionArea, "KBSCE SDK
// Plug-Ins"). So: KMCP's commands under "KIDMCP Menu", and the Last column's under "Last Action Menu". A value with no
// colon gives the names no prefix (the editor takes what follows the FIRST colon as one).
// The keys' length and character sum match no own plug-in's key (the key check's
// scan, 2026-11-17). No default shortcut ships; the person assigns them. A shortcut a person gave stays with its action:
// only the area it is listed under moved.
#define kKIDMCPUIMenuActionArea		"KBSCE KIDMCP menu"
#define kKIDMCPUIMenuActionAreaValue	"KIDMCP Menu"
// "KBSCE Last Action menu" ("Last Action") was Repeat Last Action's area, 2026-11-17 to 2026-12-13 - retired with its actions.
// kKIDMCPUIPluginsMenuPath is gone (2026-08-27): both commands moved to the plug-in's own
//  menu-bar column below, so nothing built that path any more. The keys above are still used -
//  they name the ITEMS, wherever those items happen to hang.

// ***** THE PLUG-IN'S OWN COLUMN ON THE MENU BAR. ***** (2026-08-27)
//
//  A direct child of "Main:" is a menu-bar column, and a trailing colon is what makes an entry a
//  sub-menu container (IMenuManager.h:54-58). The commands live here rather than on the shared
//  "Kohaku Plug-Ins" menu, because this plug-in's door has to be opened by hand before anything
//  can connect, and a column is on screen at every moment - so its TITLE can say whether it is
//  open without anyone opening a menu to find out.
//
//  The title is not written here. It changes at runtime (KIDMCPUIMenuBar.cpp rebuilds the column
//   under a new token), and the tokens come from KIDMCPBoundaryID.h because the MODEL half picks
//   them - it is the half that knows whether the door is open, whether a client is connected and
//   whether the client is driving InDesign.
//
//  THE POSITION HAS TO OUT-BID "QA". Help (120.0) is the last slot Adobe reserves in
//   AdobeMenuPositions.h, but it is not the last column in practice: the AAT test plug-in adds QA
//   to the right of it, at a position that appears in NO public header. MEASURED 2026-08-27:
//   1000.0 was not enough - the column came up to QA's left - which is also the proof the sort key
//   works, so this is only a question of how high.
//   The range is not the constraint: the parameter is a PMReal and a PMReal holds a double
//    (PMReal.h:27). What matters is what is in use - 20000.0 (kControlStripCustomizeMenuPosition)
//    is the largest the application really uses, and 999999.0 is kUnAssignedMenuPosition, a
//    SENTINEL meaning "no position given" rather than a place. 32000 sits above everything genuine
//    and below the sentinel. Do not reach for 999999 to be safe: it means something else.
#define kKIDMCPUIMenuBarPath			"Main:" kKIDMCPMenuBarTitleKey
#define kKIDMCPUIMenuBarPosition		32000.0
// (2026-11-17) The Last column (Repeat Last Action's, to the right of KMCP, 32001.0) went the same evening, and the windows that
//  stood in its place went 2026-12-13 - the recent actions are a script's now (app.kesRecentActions).

// Other StringKeys:
#define kKIDMCPUIAboutBoxStringKey		kKIDMCPUIStringPrefix "kKIDMCPUIAboutBoxStringKey"
// kKIDMCPUIConsoleDialogTitleKey stood here (the console dialog's title), removed 2026-09-02.
// The Blue Pencil (2026-09-06): the tool's name (its tooltip in the toolbox), the note dialog's
// title and the label over its edit box. English in every locale, like everything else here.
#define kKIDMCPUIPencilToolStringKey	kKIDMCPUIStringPrefix "kKIDMCPUIPencilToolStringKey"
#define kKIDMCPUIPencilDialogTitleKey	kKIDMCPUIStringPrefix "kKIDMCPUIPencilDialogTitleKey"
#define kKIDMCPUIPencilDialogLabelKey	kKIDMCPUIStringPrefix "kKIDMCPUIPencilDialogLabelKey"
// The command log's dialog (2026-11-08): its title, the Show: boxes and the buttons.
#define kKIDMCPUILogDialogTitleKey		kKIDMCPUIStringPrefix "kKIDMCPUILogDialogTitleKey"
#define kKIDMCPUILogShowKey				kKIDMCPUIStringPrefix "kKIDMCPUILogShowKey"
#define kKIDMCPUILogCommandsKey			kKIDMCPUIStringPrefix "kKIDMCPUILogCommandsKey"
#define kKIDMCPUILogToolsKey			kKIDMCPUIStringPrefix "kKIDMCPUILogToolsKey"
#define kKIDMCPUILogScriptsKey			kKIDMCPUIStringPrefix "kKIDMCPUILogScriptsKey"
#define kKIDMCPUILogPersonKey			kKIDMCPUIStringPrefix "kKIDMCPUILogPersonKey"
#define kKIDMCPUILogInnerKey			kKIDMCPUIStringPrefix "kKIDMCPUILogInnerKey"
#define kKIDMCPUILogPauseKey			kKIDMCPUIStringPrefix "kKIDMCPUILogPauseKey"
#define kKIDMCPUILogResumeKey			kKIDMCPUIStringPrefix "kKIDMCPUILogResumeKey"
#define kKIDMCPUILogClearKey			kKIDMCPUIStringPrefix "kKIDMCPUILogClearKey"
#define kKIDMCPUILogCopyKey				kKIDMCPUIStringPrefix "kKIDMCPUILogCopyKey"
#define kKIDMCPUILogSaveKey				kKIDMCPUIStringPrefix "kKIDMCPUILogSaveKey"
#define kKIDMCPUILogTranslucentKey		kKIDMCPUIStringPrefix "kKIDMCPUILogTranslucentKey"	// (2026-11-08)
#define kKIDMCPUILogOutputKey			kKIDMCPUIStringPrefix "kKIDMCPUILogOutputKey"		// (2026-11-15)
#define kKIDMCPUILogAnswersKey			kKIDMCPUIStringPrefix "kKIDMCPUILogAnswersKey"		// (2026-11-15)
#define kKIDMCPUILogLineKey				kKIDMCPUIStringPrefix "kKIDMCPUILogLineKey"			// (2026-11-15)

// Resource IDs:
// 805 (the console dialog's view LocaleIndex) and Win32 icon 1000 stood here, removed 2026-09-02.
//  Retired, not reused.
// The Blue Pencil (2026-09-06). This plug-in's own resource space, so the numbers only have to be
// distinct from each other and from the retired ones above.
#define kKIDMCPUIPencilDialogRsrcID		900		// the note dialog's view: LocaleIndex + KIDMCPUIPencilDialogWidget
#define kKIDMCPUILogDialogRsrcID		910		// the command log's dialog (2026-11-08): LocaleIndex + KIDMCPUILogDialogWidget
// 920, 930, 940 were the Last Action and Recent Actions windows and their rows (2026-11-17 to 2026-12-13) - retired, not reused.
#define kKIDMCPUIPencilCursorResID		1020	// PNGC (1x / +kHIDPICrsrOffset / +kHIDPI150CrsrOffset) and HOTC {2, 29} - the pencil's tip
#define kKIDMCPUIPencilToolIconResID	1030	// PNGA / PNGAD at 32, +kHIDPIIconOffset at 64, +kHIDPIIconOffset150 (the toolbox slot)
#define kKIDMCPUINewMarkIconResID		1050	// (2026-11-16) the NEW mark of a lately added menu item: PNGA / PNGAD at 16, +kHIDPIIconOffset at
												// 32, +kHIDPIIconOffset150 at 24, SVGA / SVGAD - which items, KIDMCPUINewMark.h
#define kKIDMCPUINewMarkTickedIconResID	1051	// (2026-12-21) the same mark on a switch that is on: a tick over the tag - a menu draws an
												// item's picture where it draws the tick (KIDMCPUINewMark.h). The same sizes and kinds

// Initial data format version numbers
#define kKIDMCPUIFirstMajorFormatNumber  RezLong(1)
#define kKIDMCPUIFirstMinorFormatNumber  RezLong(0)

// Data format version numbers for the PluginVersion resource
#define kKIDMCPUICurrentMajorFormatNumber kKIDMCPUIFirstMajorFormatNumber
#define kKIDMCPUICurrentMinorFormatNumber kKIDMCPUIFirstMinorFormatNumber

#endif // __KIDMCPUIID_h__
