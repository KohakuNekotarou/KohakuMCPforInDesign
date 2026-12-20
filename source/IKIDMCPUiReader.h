//========================================================================================
//
//  IKIDMCPUiReader - InDesign's own user interface READ, for the model half: the panels, a panel's or a dialog's
//  widgets, the keyboard's holder, the canvas, the Find/Change dialog, a panel's window (inspect_ui, capture panel:,
//  the panel tool and the ON SCREEN report reach these through KIDMCPUiRead, whose functions forward here) - and the
//  front layout view, for the mark tool's picture and for Copy Selection from Task Start.
//
//  ***** WHY IT IS THE UI HALF'S. ***** (2026-10-24) Each of these calls InDesign's user interface - the panel
//  manager, the dialog manager, widgets, the keyboard, the layout view. The guide's model content is code "that do[es]
//  not directly make calls to UI components" (vol1-06), and a model plug-in that reuses UI implementations meets
//  "crashes or corrupt documents" - as this plug-in did on 2026-08-29 with menu actions (IKIDMCPActionQuery.h). The
//  readings lived in the model half from 2026-08-26 on the reasoning that IPanelMgr and IControlView are pure virtual
//  and need only a Query: true of linking, and not the question. The recheck
//  that moved them.
//
//  THE SHAPE IS IKIDMCPWindowQuery's: the UI half adds the implementation to kSessionBoss through the AddIn directive
//   of its own resource (vol1-07, Object-Model Rules), and the model half queries for it and accepts nil.
//  nil IS AN ANSWER: the UI plug-in is absent, or this is not the main thread - where there is no user interface.
//  MAIN THREAD ONLY. The tools KIDMCPMcp::HandleWithoutMainThread answers never get here; the Win32 walk they use
//   stays in the model half (KIDMCPUiRead::Win32Tree).
//  APPEND ONLY: a method put in the middle moves every later one's slot, and a half built before it calls the wrong
//   one. Both halves are rebuilt together.
//
//========================================================================================

#pragma once
#ifndef __IKIDMCPUiReader__
#define __IKIDMCPUiReader__

#include "IDFile.h"			// FrontBookFile / BookSelection - a book named by its file
#include "IPMUnknown.h"
#include "KIDMCPID.h"		// IID_IKIDMCPUIREADER
#include "PMPoint.h"		// ViewLocation / ScrollView - a pasteboard point
#include "PMRect.h"
#include "UIDRef.h"			// UID

#include <windows.h>		// HWND
#include <map>
#include <string>
#include <utility>			// StopScriptKeys - a key and its modifiers
#include <vector>

class IDataBase;

/** The model half's Win32, lent to the UI half's readings (Tree, KeyFocus, SwitchTab).

	WHY FUNCTIONS AND NOT A COPY. Reading an operating-system dialog as Win32 controls has to work with no main thread
	 at all - the listening thread asks it (KIDMCPUiRead::Win32Tree) - so that walk lives in the model half, with the
	 window text it reads under a timeout and the answer to "which window is in front" (KIDMCPModals) that
	 answer_modal_dialog presses. A dialog listing that fell back to a second copy of either could read one window and
	 press another.
	A POINTER INTO THE MODEL HALF'S DLL, valid for the call it is handed in: the call comes from there. */
struct KIDMCPWin32Kit
{
	/** A dialog read as Win32 controls - the one named, or the frontmost when named is nil (KIDMCPUiRead.cpp). */
	bool		(*fDialogWalk)(std::string& out, bool evenIfDrawn, HWND named);
	/** A window's text as UTF-8, asked with a timeout (KIDMCPModals::TitleOf). */
	std::string	(*fTextOf)(HWND hwnd);
	/** A window's class name. */
	std::string	(*fClassOf)(HWND hwnd);
	/** The window answer_modal_dialog presses when no target is given (KIDMCPModals::Frontmost). */
	HWND		(*fFrontmost)();
	/** A handle as list_modal_dialogs and capture print it, turned back into a window (KIDMCPModals::Resolve). */
	HWND		(*fResolve)(const std::string& handle);

	KIDMCPWin32Kit() : fDialogWalk(nil), fTextOf(nil), fClassOf(nil), fFrontmost(nil), fResolve(nil) {}
};

/** One of the person's recent actions as a script reads it (app.kesRecentActions - 2026-12-13). */
struct KIDMCPRecentAction
{
	std::string	fName;				///< as the menu says it (no & or trailing ...), or the style's name with its group, UTF-8
	std::string	fKind;				///< "action", "paragraphStyle", "characterStyle", "objectStyle", "tableStyle", "cellStyle", "condition"
	bool		fEnabled = false;	///< whether RepeatRecentAction would do it now
	std::string	fShortcut;			///< the action's own shortcut as the menu shows it; "" for none, and for a style
	int32		fNumber = 0;		///< the row's, from 1 - kept while it is in the list
};

/** Reading InDesign's user interface for the model half. Queried from kSessionBoss; nil when the UI plug-in is absent
	or off the main thread. What each of the first eight answers, and the measurements behind it, is in KIDMCPUiRead.h -
	the model half's functions of the same names forward here, and hand the answer back unchanged. */
class IKIDMCPUiReader : public IPMUnknown
{
public:
	enum { kDefaultIID = IID_IKIDMCPUIREADER };

	/** KIDMCPUiRead::Panels. */
	virtual bool Panels(std::string& out, bool all, uint32 only) = 0;

	/** KIDMCPUiRead::ShownPanels. */
	virtual bool ShownPanels(std::map<uint32, std::string>& out) = 0;

	/** KIDMCPUiRead::Tree - and w32, the model half's Win32 for a dialog read as Win32 controls. (drawnOrder 2026-11-18: a
		parameter added in its place, not a slot - the model half is this interface's one caller, built with it.) */
	virtual bool Tree(const std::string& target, bool all, const std::string& expand, const std::string& widget,
					  std::string& out, const std::string& dialogHwnd, const std::string& dialogTitle, int32 scrollTo,
					  const std::vector<int32>* selectRows, const std::string& selectIn, const std::string& find,
					  bool drawnOrder, const KIDMCPWin32Kit& w32) = 0;

	/** KIDMCPUiRead::PanelWindow. */
	virtual bool PanelWindow(const std::string& target, std::string& handle, std::string& why) = 0;

	/** KIDMCPUiRead::Canvas. */
	virtual bool Canvas(std::string& out) = 0;

	/** KIDMCPUiRead::KeyFocus - w32 names the windows the system's keyboard and the holder are in. */
	virtual bool KeyFocus(std::string& out, const KIDMCPWin32Kit& w32) = 0;

	/** KIDMCPUiRead::SwitchTab - w32 names a front dialog parked off every screen, as Tree's does. */
	virtual bool SwitchTab(const std::string& label, std::string& out, const KIDMCPWin32Kit& w32) = 0;

	/** KIDMCPUiRead::FindChangeDialog. */
	virtual bool FindChangeDialog(uint32 button, uint32 tabPanel, std::string& out) = 0;

	/** THE FRONT LAYOUT VIEW, for the mark tool's picture (KIDMCPMarkWhere::Resolve): the document it shows and the
		spread on it. ILayoutUIUtils::QueryFrontView - the layout window a person is looking at, which is not always the
		active context's (a story editor in front is neither).
		@param db OUT the shown document's database; nil when the view shows no document.
		@param spread OUT the spread the view shows.
		@param docName OUT the shown document's name, for the caller's "a different document".
		@param why OUT when false: no layout window in front, or a front view that shows no spread - in the mark
		       tool's words, the one caller.
		@return true when a layout view is in front. */
	virtual bool FrontLayoutView(IDataBase*& db, UID& spread, std::string& docName, std::string& why) = 0;

	/** A pasteboard rectangle on the front layout view, in SCREEN coordinates (ContentToWindowTransform, then
		WindowToGlobal), and the view's own rectangle on the screen (its frame's size, at ViewToGlobal of its origin) -
		unrounded, as the view gives them.
		@return false when no layout view is in front. */
	virtual bool FrontViewToScreen(const PMRect& pasteboard, PMRect& screen, PMRect& viewOnScreen) = 0;

	/** Draws the front layout view NOW (IControlView::ForceRedraw(nil, kTrue)) - a change only invalidates, and no
		paint runs inside a call, so a picture taken next would show the screen as it was.
		@return false when no layout view is in front. */
	virtual bool RedrawFrontView() = 0;

	/** The spread the ACTIVE CONTEXT's view shows (IActiveContext::GetContextView, then ILayoutControlData) - where Copy
		Selection from Task Start puts what it brings back. kInvalidUID when that view is not a layout view. */
	virtual UID ActiveViewSpread() = 0;

	// SLOTS FROM HERE ON WERE APPENDED AFTER THE FIRST BUILD (2026-10-25) - the model half calls by vtable position, so a
	//  new one goes at the end and both halves are built again.

	/** One VISIBLE widget, found by its id under a panel or the front dialog - for capture widget= (proposal T3: cut a
		picture to it), click_widget widget= (F2: press inside it) and inspect_ui boss widget= (N10: its boss).
		VISIBLE, BECAUSE THE SAME ID IS OFTEN SEVERAL WIDGETS: one per tab of a dialog (Find/Change's Find Next is six -
		 the first FindWidget meets is a hidden tab's, greyed: proposal B1), and a tree's rows share theirs. A widget is
		 visible when it and every widget above it are; of several visible ones nothing is chosen - why lists them.
		@param target IN a panel's widgetID ('0x1ea580', as inspect_ui panels prints it) or 'dialog' (the front one, as
		       inspect_ui tree target='dialog' reads it).
		@param widget IN the widget's id.
		@param left..bottom OUT its box in SCREEN pixels.
		@param classID OUT the ClassID of its boss.
		@param label OUT its label, as inspect_ui prints it (may be empty).
		@param why OUT when false: no such panel or dialog, none visible, or several.
		@return true when exactly one visible widget has the id. */
	virtual bool VisibleWidget(const std::string& target, uint32 widget, int32& left, int32& top, int32& right,
							   int32& bottom, uint32& classID, std::string& label, std::string& why,
							   const KIDMCPWin32Kit& w32) = 0;

	/** (2026-10-25, proposal N3 - another plug-in's full run: whether a width lands in PMEllipsizeString's dead band could only be
		inferred) The width and height of a string as InDesign's own UI measures it: StringUtils::PMMeasureString and
		PMMeasureStringDroverized in a panel's or a dialog's font, and the same for "..." and "", with what that means for
		PMEllipsizeString's band.
		@param font IN 'palette' (kPaletteWindowSystemScriptFontId - what panels draw in) or 'dialog'.
		@return false when the UI's fonts cannot be reached; out says why. */
	virtual bool MeasureText(const std::string& text, const std::string& font, std::string& out) = 0;

	/** (2026-10-25, the re-inspection) The handle ('0x30a12') of the dialog VisibleWidget's target='dialog' looks in - the
		front one, modeless included (Find/Change), as inspect_ui tree target='dialog' reads it. For click_widget widget=,
		which asks right before the press whether that window still owns the point (KIDMCPMcp's PointStillOwned).
		@return false when no dialog of InDesign's is in front; why says so. */
	virtual bool FrontDialogHandle(std::string& handle, std::string& why, const KIDMCPWin32Kit& w32) = 0;

	/** (2026-10-27, the shutdown crash) A dialog of InDesign's
		dialog manager, by its handle (shown or hidden), or the front one when dialogHwnd is empty (as Tree's target='dialog'
		reads it). With press: its default button pressed through IDialog::PressDefaultButton - answer_modal_dialog enter,
		instead of a Return posted to its window (KIDMCPMcp's EnterOnInDesignDialog says why). Without: only read -
		"open=<IDialog::IsOpen> modal=<IDialogMgr::IsModalDialogOpen> default=\"<label>\"" - for
		the look after the press: a dialog that hid but is still open is HALF-CLOSED (a press does not finish one -
		measured 2026-10-27).
		MAIN THREAD. The press returns before the dialog's loop has wound up: whether the window went is looked at by the
		 caller, off the main thread.
		@param out OUT "pressed ..." or the reading; or why not - beginning with kKIDMCPNotTheDialogManagers when the window
		       is no dialog of the dialog manager's (an alert InDesign draws, an operating-system box), which the caller then
		       answers the Win32 way.
		@return true when pressed (press) or read (no press). */
	virtual bool DialogDefault(const std::string& dialogHwnd, bool press, std::string& out, const KIDMCPWin32Kit& w32) = 0;

	/** (2026-10-28, proposal 12 of another plug-in's QR run) One VISIBLE drop-down's entries and the one chosen - VisibleWidget's widget,
		for click_widget widget= menu_item=<row>. InDesign's own drop-down opens its list in a window of its own (titled
		OS_PopupWindow - not a Windows menu, which menu_item alone chooses on), one row an entry, pressed by its place: so the
		entries are read before the press (the row exists and is not greyed) and the choice read back after it.
		@param selected OUT IDropDownListController::GetSelected (-1 when nothing is chosen).
		@param entries OUT each entry as the list shows it (translated), in order.
		@param disabled OUT the indexes of the entries that cannot be chosen (IStringListControlData::IsEnabled false).
		@param why OUT when false: VisibleWidget's words, or that the widget is not a drop-down.
		@return true when the widget is one visible drop-down. */
	virtual bool DropDownList(const std::string& target, uint32 widget, int32& selected, std::vector<std::string>& entries,
							  std::vector<int32>& disabled, std::string& why, const KIDMCPWin32Kit& w32) = 0;

	/** (2026-10-31, another plug-in's regression: a press answered "sent a click" and reached nothing) Does a parent's box leave
		out the centre of this visible widget? A press goes down through the parents' boxes, so it would not reach it.
		@param target,widget IN as VisibleWidget's.
		@param out OUT when true: that parent, its boss and its box, for the answer.
		@return true when a parent leaves the centre out; false when none does, or the widget is not one visible one. */
	virtual bool OutsideParent(const std::string& target, uint32 widget, std::string& out, const KIDMCPWin32Kit& w32) = 0;

	/** (2026-10-31) DID THE WIDGET HEAR THE PRESS: starts hearing a button's or a check box's own state, for the length of a press.
		@param target,widget IN as VisibleWidget's.
		@return false when it is not one visible widget, or has no state that says it was pressed. */
	virtual bool PressWatchBegin(const std::string& target, uint32 widget, const KIDMCPWin32Kit& w32) = 0;

	/** What it said since PressWatchBegin, in words - empty for nothing - and stops hearing it.
		@param heard OUT its words. */
	virtual void PressWatchEnd(const std::string& target, uint32 widget, std::string& heard, const KIDMCPWin32Kit& w32) = 0;

	/** (2026-10-31) WHAT IS AT THIS POINT OF THE SCREEN - the question after looking at a picture, which only
		the listings' coordinates could answer: read every row and compare. The window there (WindowFromPoint: what a press would reach), the widgets
		from the outermost in (IPanelControlData::FindWidget) - and on a layout view the page, the frontmost item under the point
		(ILayoutControlViewHelper, kSolidHitTestHandlerBoss) and the character (IMultiColumnTextFrame::HitTestFrame, not composing).
		@param x,y IN SCREEN pixels.
		@param out OUT the words.
		@return false only when nothing could be asked: a place with nothing of InDesign's there is an answer. */
	virtual bool WhatIsAt(int32 x, int32 y, std::string& out, const KIDMCPWin32Kit& w32) = 0;

	/** (2026-11-02, another plug-in's proposal of 11-01: a MODELESS window's field - Find/Change's Find what - could not be typed into without
		real keys: answer_modal_dialog type wrote to a modal dialog's Windows edit control, and an InDesign field holds one only
		while it has the keyboard - every other field's is hidden, measured on Find/Change the same day) One VISIBLE widget's text
		set as a person's typing sets it: ITextControlData::SetString with its observers told - and read back. Measured that day
		through the Windows edit control of the field that had the keyboard: Find/Change took it (app.findTextPreferences.findWhat
		followed, Find Next and Change All lit up); this sets it without the keyboard. APPENDED LAST, the vtable rule.
		@param target,widget IN as VisibleWidget's ('dialog' = the front one, modeless included, or a panel's widgetID).
		@param utf8 IN the text, any language.
		@param out OUT what the widget holds now, or why nothing was written.
		@return true when written. */
	virtual bool SetWidgetText(const std::string& target, uint32 widget, const std::string& utf8, std::string& out,
							   const KIDMCPWin32Kit& w32) = 0;

	/** (2026-11-02, app.kesFrontBook) The file of the book whose tab is IN FRONT in the Book panel: what a
		person sees. IBookManager's active book is another thing - a tab switched does not change it, only a chapter touched does
		- and the DOM's activeBook answers that one. Another plug-in's code,
		the same walk. APPENDED LAST, the vtable rule.
		@return false when no book panel is in front: folded into icons, closed, no book open. */
	virtual bool FrontBookFile(IDFile& outFile) = 0;

	/** (2026-11-02, book.kesSelectedBookContents) The chapters selected in the Book panel that shows this book, in front or not:
		their BookContent UIDs (the book's database) and the panel's row count - another plug-in's GetPanelBookSelection, the product's own
		read (IBookUIUtils::GetSelectedBookContents, AcquireCurrentBook). APPENDED LAST.
		@return false when no book panel shows the book. */
	virtual bool BookSelection(const IDFile& bookFile, std::vector<UID>& outContents, int32& outTotal) = 0;

	/** (2026-11-02, panel.kesPlacement / kesIconic / kesClosed) Where the panel a scripting Panel stands for is: the panels
		listing's place column (IKIDMCPWindowQuery::PalettePlace - dock or float@, column, group, tab), whether its column is
		folded into icons, whether its close box marked it closed (PaletteRefUtils::GetIsClosed) - which the DOM's visible cannot
		tell from a panel folded into icons or hidden with Tab. The panel is found by the name the Panel carries (kPanelScriptBoss's
		IStringData, IPanelMgr::GetPanelFromPanelName). APPENDED LAST.
		@param panelScript IN the scripting Panel, handed over unread: the boss is the UI's.
		@return false when it names no panel. */
	virtual bool PanelPlacement(IPMUnknown* panelScript, std::string& outPlace, bool& outIcons, bool& outClosed) = 0;

	/** (2026-11-03, app.kesPointer) A screen point read on InDesign's layout: the document's database, the page under the
		point - or, over the pasteboard, the page of that spread nearest to it - the point in points from that page's top-left
		(outside its box when the point is), and the frontmost page item there, the innermost (kInvalidUID for none) - WhatIsAt's
		LayoutAt, answered as values. Composes nothing. APPENDED LAST.
		@return false when the point is over no layout view of InDesign's - another application's window in front there, a
		panel, a dialog, a ruler. */
	virtual bool PointOnLayout(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem) = 0;

	/** (2026-11-03, the panel tool's target and with by name) The panels a name a caller typed
		names: compared as a person reads it - a menu's "(&T)" and "&" and a trailing "..." left out, ASCII letters in either case -
		with each panel's key, its translated name and that name's last part (the name the panels listing shows), as PanelPlacement
		finds one; a book's panel by its book's file name. Each match's widgetID and the name the listing shows. APPENDED LAST. */
	virtual void PanelsNamed(const std::string& name, std::vector<uint32>& outWidgetIDs, std::vector<std::string>& outShown) = 0;

	/** (2026-11-03, layoutWindow.kesViewCenter / kesViewOrigin - KohakuExtendScriptLayoutViewLocation) Where a layout
		window's view is looking, in pasteboard points: the point at its centre (IPanorama::GetContentLocationAtFrameCenter) or at
		its top-left (GetContentLocationAtFrameOrigin). The window's first layout view (kLayoutWidgetID - a split window's other
		view is not this one); its panorama, or its parent's for a split pane (KIDMCPUIWindows' QueryPanoramaOf). APPENDED LAST.
		@param layoutWindowScript IN the scripting LayoutWindow, handed over unread: the boss is the UI's.
		@return false when it holds no layout view. */
	virtual bool ViewLocation(IPMUnknown* layoutWindowScript, bool centre, PMPoint& out) = 0;

	/** (2026-11-03, the same properties, written) Scrolls that view so `to` is at its centre (ScrollContentLocationToFrameCenter)
		or its top-left (ScrollContentLocationToFrameOrigin), in one move, and reads where it ended up: neither call answers, and a
		view does not scroll past the pasteboard's edge (measured for layout_windows goto, 2026-09-01). Moves no model data.
		APPENDED LAST. @return false when it holds no layout view. */
	virtual bool ScrollView(IPMUnknown* layoutWindowScript, bool centre, const PMPoint& to, PMPoint& outEnded) = 0;

	/** (2026-11-03, layoutWindow.kesItemAt - KohakuExtendScriptQueryHitTestPageItemOnVisibleSpreads) The page item at
		a pasteboard point of this window's first layout view, as the selection tool's solid rule finds it - the frontmost, the
		innermost (ILayoutControlViewHelper::QueryHitTestPageItemOnVisibleSpreadsNew): kSolidHitTestHandlerBoss, PointOnLayout's;
		with locked, kSolidLLHitTestHandlerBoss, which takes a locked item too (measured: a locked rectangle answered by LL only).
		Spreads the view shows only. APPENDED LAST.
		@return false when the window holds no layout view; true with outItem kInvalidUID when nothing is there. */
	virtual bool ItemAt(IPMUnknown* layoutWindowScript, const PMPoint& where, bool locked, IDataBase*& outDb, UID& outItem) = 0;

	// ---- THE KEYBOARD SHORTCUTS DIALOG'S WORK (2026-11-03, KESShortcut and the dialog read with KIDMCP: the DOM has
	//  applyShortcutSet and nothing else). IShortcutManager is the actions plug-in's and IKBSCSetsManager the shortcut editor
	//  dialog's - both the user interface's. The keys are spelled as the dialog spells them, IShortcutUtils
	//  translated (Shift+Ctrl+Alt+F11 - untranslated a function key reads #Keyboard_F11, measured); a context is named as the
	//  shortcut manager names it (DefaultContext), and taken by that name or by the dialog's (translated) one.
	//  Measured first with a probe.
	//  APPENDED LAST, all of them.

	/** (menuAction.kesShortcuts - the dialog's Current Shortcuts) An action's shortcuts in the set in use: each one's context and
		keys (IShortcutManager::GetNthShortcutForAction). @return false when there is no shortcut manager. */
	virtual bool ActionShortcuts(int32 actionID, std::vector<std::string>& outContexts, std::vector<std::string>& outKeys) = 0;

	/** (menuAction.kesAddShortcut / kesRemoveShortcut - the dialog's Assign and Remove) add: `keys` in `context` (empty:
		DefaultContext) given to the action - refused while another action holds them there; remove: taken from the action in
		`context`, or (empty) in every context where the action has them - refused when it has them nowhere. SAVED AT ONCE in a set
		of the person's own (IShortcutManager::SaveCurrentShortcutSetFile - AddShortcut alone writes no file and marks nothing dirty,
		measured; a failed save undoes the change); a set InDesign ships is not written (the dialog will not edit one either) - the
		change lasts until InDesign quits (measured 2026-11-04: a key given to [Default] was gone after a restart, no file written).
		@param outSpelled the keys as the dialog spells them. @param outSaved whether the set's file was written.
		@return false with why when it cannot. */
	virtual bool ChangeShortcut(int32 actionID, bool add, const std::string& keys, const std::string& context, std::string& outSpelled,
								bool& outSaved, std::string& why) = 0;

	/** (app.kesActionIDForShortcut - the dialog's Currently Assigned to) The action keys run: in `context`, or (empty) as they would
		run now - the current context, then the ones it falls back to (IShortcutManager::GetActionIDInContextChain from
		IShortcutUtils::QueryCurrentContext). 0 for none. @return false with why when the keys are no shortcut or no context has that
		name. */
	virtual bool ActionForShortcut(const std::string& keys, const std::string& context, int32& outActionID, std::string& outSpelled,
								   std::string& why) = 0;

	/** (app.kesShortcutContexts - the dialog's Context list) Each context as the shortcut manager names it and as the dialog shows
		it. */
	virtual void ShortcutContexts(std::vector<std::string>& outNames, std::vector<std::string>& outShown) = 0;

	/** (app.kesAllShortcuts - the dialog's Show Set) Every shortcut of the set in use, action by action in the action manager's
		order: the ActionID, the action's area and name as the dialog shows them, the context, the keys. */
	virtual void AllShortcuts(std::vector<int32>& outActions, std::vector<std::string>& outAreas, std::vector<std::string>& outNames,
							  std::vector<std::string>& outContexts, std::vector<std::string>& outKeys) = 0;

	/** (app.kesShortcutSets - the dialog's Set list) The sets, InDesign's own first, each with its flags: kKIDMCPSetEditable (a
		person's own; InDesign's cannot be changed) and kKIDMCPSetInUse (IShortcutManager's set). IKBSCSetsManager - deprecated in the
		SDK with nothing to replace it for this; its list is empty until ReadSetFiles (measured). @return false with why when this
		InDesign has none. */
	virtual bool ShortcutSets(std::vector<std::string>& outNames, std::vector<int32>& outFlags, std::string& why) = 0;

	/** (app.kesNewShortcutSet - the dialog's New Set) A set of the person's own named `name`, a copy of `basedOn` (empty: the set
		in use) - IKBSCSetsManager::DuplicateSet, which writes the copy's file (measured). Not made the set in use: that is the DOM's
		app.applyShortcutSet (the dialog's own command, kKBSCSetCurrentSetCmdBoss, has no header for its data).
		@return false with why. */
	virtual bool NewShortcutSet(const std::string& name, const std::string& basedOn, std::string& why) = 0;

	/** (app.kesDeleteShortcutSet - the dialog's Delete Set) A set of the person's own, its file gone (IKBSCSetsManager::DeleteSet).
		Refused for InDesign's own sets and for the set in use (apply another first). @return false with why. */
	virtual bool DeleteShortcutSet(const std::string& name, std::string& why) = 0;

	/** (2026-11-03, layoutWindow.kesSplit - KES isSplitLayoutViewShown / toggleSplitLayout) Whether a layout window is
		split (ILayoutViewUtils::IsSplitLayoutViewShown), with set 0 or 1 made so first (ToggleSplitLayoutView when it is the other
		way). APPENDED LAST. @return false when it is no layout window (a story editor, a galley). */
	virtual bool SplitView(IPMUnknown* layoutWindowScript, int32 set, bool& outSplit) = 0;

	/** (2026-11-03, document.kesLayoutWindow(n) - KES queryNthLayout) The document's n-th layout window in the order
		they were opened (IPresentationList, a story editor's or a galley's left out), as its scripting object, addref'd - nil when
		there is no n-th. The DOM's layoutWindows reorders as another window or document comes to the front (measured).
		outCount the number of its layout windows. APPENDED LAST. */
	virtual IPMUnknown* QueryLayoutWindowInOrder(IDataBase* db, int32 n, int32& outCount) = 0;

	// ---- THE FEATURE REQUESTS A SCRIPT CANNOT DO (2026-11-05). APPENDED LAST.

	/** (document.kesSelectedPages) The
		pages selected in the Pages panel while it shows this document: the panel's own list (IUIDListControlData of
		kPagesPanelWidgetBoss: ILayoutUIUtils::GetSelectedPages answers the current page
		when no page is selected or the panel is hidden, and its contract does not say so), the [None] row (kInvalidUID) left out, a
		spread taken as its pages, each page once, the document's pages in their order and then parent pages in the panel's.
		@return false when the panel is not shown or shows another document - no pages are selected in it then. */
	virtual bool PagesPanelSelection(IDataBase* db, std::vector<UID>& outPages) = 0;

	/** (2026-11-05, pageItem.kesX / kesY - the Transform panel's X and Y) The Transform panel's reference point (the nine-square
		proxy) of a layout window of this document - the front view when it is of this document, else its first
		(ILayoutViewUtils::GetAllLayoutViews): IRefPointUIUtils::GetReferencePointPosition, 0 top-left .. 8 bottom-right
		(IReferencePointData::ReferencePointPosition). APPENDED LAST.
		@return false when the document has no layout window - the caller takes the top-left then. */
	virtual bool TransformReferencePosition(IDataBase* db, int32& outPosition) = 0;

	// ---- THE SCRIPT STOP WINDOW (2026-11-05, KIDMCPScriptStop). APPENDED LAST.

	/** The keys a person gave "Stop the Running Script" (the UI half's action kKIDMCPUIStopScriptActionID) in Edit > Keyboard
		Shortcuts - the person chooses them (none is given by default) - as Windows
		names them, for RegisterHotKey: the stop window takes each one from Windows while it stands and InDesign is in front, so a
		press never waits in InDesign's queue to run a shortcut once the script has stopped. Every context's shortcut of the
		action, each a virtual-key code (VK_*) and MOD_ALT / MOD_CONTROL / MOD_SHIFT; one no Windows key stands for (the Mac's
		Control) is left out. Main thread (the crossing's survey reads it).
		@param outKeys OUT one (vk, modifiers) per shortcut.
		@param outSpelled OUT each one as the Keyboard Shortcuts dialog spells it ("Ctrl+Alt+S"), in the same order. */
	virtual void StopScriptKeys(std::vector<std::pair<uint32, uint32> >& outKeys, std::vector<std::string>& outSpelled) = 0;

	// ---- THE LINKS PANEL'S SELECTION (2026-11-06 - "is it possible to know what link is selected in the Links palette?" was answered
	//  no in 2009 and again in 2024: "there's no method in the scripting API"). APPENDED LAST.

	/** (document.kesSelectedLinks) The links selected in the Links panel while it shows this document, in the panel's order: the
		panel's own answer, ILinksUIUtils::GetLinksSelectedInPanel(kTrue) - what the SDK's customdatalinkui asks for its panel menu.
		@return false when the panel is not shown or shows another document's links - none are selected in it then. */
	virtual bool LinksPanelSelection(IDataBase* db, std::vector<UID>& outLinks) = 0;

	/** (document.kesSelectedLinks = [...] - the 2024 thread asked to SELECT links in the panel by script) Selects these links in the
		Links panel, ILinksUIUtils::SelectLinksInPanel, the panel shown first when it is hidden (ShowPanelByWidgetID - what Window >
		Links does - the keyboard left where it is). The panel shows the FRONT document's links, so db must be the front document's.
		Measured 2026-11-06 (a probe): the panel took L1 and L3; the layout's selection stayed on its frame.
		APPENDED LAST.
		@return false (and why) when db is not the front document's, or the panel cannot be had. */
	virtual bool SelectLinksInPanel(IDataBase* db, const std::vector<UID>& links, std::string& why) = 0;

	/** (app.kesSendSelection(), 2026-11-06) Sends the front selection's queued messages now - ISelectionManager::
		BroadcastQueuedMessages, what InDesign does at idle - so what follows the selection (the Links panel's rows, the
		Transform panel) follows a change made in the same script call. Measured 2026-11-06 (a probe):
		the Links panel held nothing right after the selection changed, and the frame's link after this.
		APPENDED LAST.
		@return false (and why) when there is no selection to send - no document window in front. */
	virtual bool SendSelection(std::string& why) = 0;

	/** (2026-11-07 late night, run_extendscript pointer= - proposal 0o) PointOnLayout for a PRETEND pointer: the same reading,
		without asking which application's window is in front at the point - a pretend pointer stands for a person's pointer over
		InDesign, and on a machine with one screen the conversation's own window covers InDesign (measured 2026-11-07: 0 of 136
		points). APPENDED LAST. */
	virtual bool PointOnLayoutCovered(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem) = 0;

	// ---- THE DIRECT SELECTION TOOL'S POINTS (2026-11-08 - app.kesSelectedPathPoints / pathPoint.kesSelected, KIDMCPPathPoints:
	//  app.selection names the polygon, never its points). IPathSelectionSuite on the front selection - its IID is the layout UI's.
	//  APPENDED LAST.

	/** The anchor points selected in the front layout's path selection, in the suite's order: one (item, path, point) each - what
		the Direct Selection tool selects. A segment selected by itself names no point and is left out.
		@return false (and why) when there is no layout selection in front; true with none when no point is selected. */
	virtual bool PathPointSelection(IDataBase*& outDb, std::vector<UID>& outItems, std::vector<int32>& outPaths, std::vector<int32>& outPoints,
		std::string& why) = 0;

	/** Selects anchor points as the Direct Selection tool does. mode 0: they become the path selection (none given: no point stays
		selected); 1: added to it; 2: taken from it. db must be the front document's.
		@return false (and why) otherwise, or when InDesign refused. */
	virtual bool SelectPathPoints(IDataBase* db, const std::vector<UID>& items, const std::vector<int32>& paths, const std::vector<int32>& points,
		int32 mode, std::string& why) = 0;

	/** (2026-11-09, the eyes made stronger - capture glance=true) WHAT LOOKS WRONG in a panel or the front dialog, as a person sees it
		at once: each visible widget with words and no widgets of its own (a container's words are its name, never drawn), enabled
		or not - a drop-down's rows left out (drawn only when it opens) -
		  cut off   its words wider than its box in its own font (IUIFontSpec, else the panel's or the dialog's): a label InDesign
		            shortens (IStaticTextAttributes, ellipsis on) shows "..."; a check box or radio button keeps room for its box;
		            words two lines high or more wrap; an icon's words are its name and are not measured. An entry field's value
		            is measured as Windows draws it, in the Edit's own font, unless it is being typed in;
		  runs into a label InDesign does not shorten is drawn whole past its box: said when its words reach 4 px or more into
		            another widget, or out of the panel or dialog (then "cut off");
		  hidden    its centre outside a parent's box - drawn nowhere, though the tree calls it visible;
		  past edge standing out of the panel's or the dialog's own box;
		  overlap   over another such widget by a fifth of the smaller or more, neither holding the other;
		and, an enabled one, from the picture given -
		  faint     its words under 3:1 against their ground (WCAG's large-text line; 4.5:1 reads well).
		The rules were set against the pictures of 22 panels (a probe). APPENDED LAST.
		@param target IN a panel's widgetID ('0x1ea580') or 'dialog' (the front one), as VisibleWidget's.
		@param bgrx..screenTop IN the picture just taken of it - 32-bit BGRX rows, width x height, its top-left on the screen; bgrx nil
			   leaves out "faint".
		@param out OUT one line per finding (12 at most, then how many more), "" when nothing looks wrong.
		@param checked OUT how many widgets with words were looked at.
		@return false (and why, in out) when the panel or the dialog could not be read as widgets. MAIN THREAD. */
	virtual bool LooksWrong(const std::string& target, const unsigned char* bgrx, int32 width, int32 height, int32 screenLeft,
		int32 screenTop, std::string& out, int32& checked, const KIDMCPWin32Kit& w32) = 0;

	// ---- THE PANELS' STATE WRITTEN (2026-11-10 - kesIconic, kesFrontBook, kesSelectedBookContents and kesSelectedPages set).
	//  Each the way a person's click does it, nothing else moved. APPENDED LAST.

	/** (panel.kesIconic = true / false) The column the panel stands in folded into icons, or unfolded - the WHOLE column, as its
		double arrow does (PaletteRefUtils::SetTabPaneMode, the panel tool's fold and show): nothing is closed or opened. The panel
		found as PanelPlacement finds it.
		@return false (and why) when the panel stands in no column - the Tools or Control panel, a closed one - or names none. */
	virtual bool SetPanelIconic(IPMUnknown* panelScript, bool iconic, std::string& why) = 0;

	/** (app.kesFrontBook = book) That book's tab brought to the front of its palette - IPanelMgr::ShowPanelByWidgetID, what its
		item in the Window menu does - so FrontBookFile answers it. The active book is left as it is: a tab clicked does not change
		it.
		@return false (and why) when no panel shows the book, or its column is folded into icons (FrontBookFile reads no front tab
		there - unfold it first). */
	virtual bool BringBookToFront(const IDFile& bookFile, std::string& why) = 0;

	/** (book.kesSelectedBookContents = [...]) Those chapters selected in the Book panel that shows the book, its tab in front - a
		tab behind another has no chapter list built (measured 2026-11-10) - by the list's own controller (IListBoxController::
		SetSelected, the change told as a click's is), each chapter's row its place in the book (IBookContentMgr::GetContentIndex);
		none given, none selected. Read back with BookSelection's read.
		@param contents IN BookContent UIDs of the book's database.
		@return false (and why) when no panel shows the book, its tab is not in front, its list cannot be had, or it holds other
		chapters after. */
	virtual bool SelectBookContents(const IDFile& bookFile, const std::vector<UID>& contents, std::string& why) = 0;

	/** (document.kesSelectedPages = [...]) Those pages selected in the Pages panel - its own list (IUIDListControlData, the one
		PagesPanelSelection reads and the panel's commands go by - ILayoutUIUtils::GetSelectedPages), the panel shown first as
		Window > Pages shows it. The panel shows the FRONT document's pages, so db must be the front document's.
		@param pages IN pages of db - its own or a parent spread's; none given, none selected.
		@return false (and why) when db is not the front document's, the panel cannot be had, or it holds other pages after. */
	virtual bool SelectPagesInPanel(IDataBase* db, const std::vector<UID>& pages, std::string& why) = 0;

	// ---- A REQUEST A SCRIPT IN PYTHON MAKES OF THE DOM, MADE AS EXTENDSCRIPT'S ARE (2026-11-16). APPENDED LAST.

	/** (measured 2026-11-15: with app.scriptPreferences.userInteractionLevel = INTERACT_WITH_ALERTS set from
		Python, the New Page Reference dialog of app.menuActions.itemByID(78082).invoke() stood, where ExtendScript's closed it
		with its default button) What InDesign's
		ActiveScriptState does around each request a script in ExtendScript makes, its user interface's part, for one a script
		in Python makes (KIDMCPPythonLang's AskDom): alerts shown or not (CAlert::SetShowAlerts) - left alone while something
		else holds them off; dialogs answered with their default button (IDialogMgr::SetSuppressDialogs) unless the level
		shows them - left alone while something else suppresses them; and progress bars not shown
		(SuppressProgressBarDisplay) while dialogs are not. (ActiveScriptState's fourth, the asset management system's sign-in,
		is IAMSPManager's INTERNAL USE ONLY door: not taken.)
		@param showAlerts IN the engine's IScriptEngine::GetShowAlerts (the level is not NEVER_INTERACT).
		@param showDialogs IN its GetShowDialogs (the level is INTERACT_WITH_ALL).
		@return what ScriptRequestDone puts back - handed to it once, on the main thread. */
	virtual void* ScriptRequestBegins(bool showAlerts, bool showDialogs) = 0;

	/** Puts back what ScriptRequestBegins changed, as ActiveScriptState's end does, and lets go of what it returned. */
	virtual void ScriptRequestDone(void* begun) = 0;

	// ---- THE LAYOUT WINDOWS HELD STILL (2026-11-28, app.kesWithViewsHeld). APPENDED LAST.

	/** hold true: every layout window open now and shown is told not to draw (WM_SETREDRAW - what it shows stays as it
		was), and where every layout view is looking is kept (2026-12-02); hold false: the matching end - each view kept
		by its hold is put back (its page, zoom and centre - layout_windows recall's steps) and the outermost one lets each
		window draw again and has it drawn once. Counted: a hold inside a hold ends with the outer one. Main thread only.
		ui\KIDMCPUIFrozenViews.h says why Win32.
		@return how many windows are held after the call. */
	virtual int32 HoldLayoutViews(bool hold) = 0;

	// ---- TWO FRONT WINDOWS (2026-12-02). APPENDED LAST.

	/** When InDesign's active document window (IDocumentUIUtils::GetActiveDocumentPresentation - the active context's:
		app.activeWindow, what a script and a menu command act on) is not the one Windows activated
		(GetOSActivatedDocumentPresentation - where a key goes), one line saying both; the header calls the two the same "in
		steady state". Nothing when either is none or they are one. Main thread only.
		@return true when they differ (out holds the line). */
	virtual bool FrontWindowsSplit(std::string& out) = 0;

	// ---- THE FRONT LAYOUT VIEW'S PLACE (2026-12-02, capture target=view and redraw_check). APPENDED LAST.

	/** Where the front layout view (ILayoutUIUtils::QueryFrontView) is drawn: its rectangle in SCREEN pixels and the top-level
		window that holds it - its document presentation's window (PaletteRefUtils), up to the root: the main window when the
		document is docked, its own window when it floats. Main thread only.
		@param handle OUT that window, "0x..." as capture spells a handle.
		@param why OUT when false: no layout view in front (a story editor, or no document), or no window found for it.
		@return true when both are known. */
	virtual bool FrontViewPlace(std::string& handle, int32& left, int32& top, int32& right, int32& bottom, std::string& why) = 0;

	// ---- THE PANEL A SCRIPTING PANEL STANDS FOR, BY ITS ID (2026-12-08, panel.kesScreenBounds and panel.kesClosed written).
	//      APPENDED LAST.

	/** The widgetID of the panel a scripting Panel stands for - as the panels listing prints it and IKIDMCPWindowQuery's panel
		calls take it; the panel found as PanelPlacement finds it, its id read from the panel manager's own list.
		@param panelScript IN the scripting Panel, handed over unread: the boss is the UI's.
		@return 0 when it names no panel. */
	virtual uint32 PanelWidgetOfScript(IPMUnknown* panelScript) = 0;

	// ---- INDESIGN'S OWN WINDOW (2026-12-11, app.kesWindowBounds / kesWindowState / kesRememberWindowPlace - KIDMCPAppWindow;
	//      the UI half's KIDMCPUIMainWindow). APPENDED LAST.

	/** InDesign's main window as it stands: its box in SCREEN pixels (GetWindowRect) and kKIDMCPWindowNormal / Maximized /
		Minimized. Minimized, the box is the one it comes back to (GetWindowPlacement's normal place, in screen pixels). Main
		thread only.
		@return false with `why` when no main window is found. */
	virtual bool AppWindow(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why) = 0;

	/** InDesign's main window put at a box in screen pixels, neither maximized nor minimized: from either it is restored first
		(WM_SYSCOMMAND SC_RESTORE, as the title bar's button). The caller checks the numbers; this refuses a box on none of the
		screens. Main thread only.
		@return false with `why` when it was not placed. */
	virtual bool SetAppWindowBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why) = 0;

	/** InDesign's main window maximized, minimized or restored (kKIDMCPWindowNormal / Maximized / Minimized) by WM_SYSCOMMAND, as
		the title bar's buttons do; normal from a minimized window that was maximized takes both off. Main thread only.
		@return false with `why` when the window did not come to that state. */
	virtual bool SetAppWindowState(int32 state, std::string& why) = 0;

	// ---- THE PERSON'S RECENT ACTIONS FOR SCRIPTS (2026-12-13, app.kesRecentActions / kesRepeatAction / kesWatchActions -
	//      KIDMCPRecentActions; the UI half's KIDMCPUIRepeat). APPENDED LAST.

	/** The recent ones, newest first (at most ten), each asked whether it can be done now as it is read. Empty while the watch
		is off. A closed document's styles are gone first. Main thread only. */
	virtual void RecentActions(std::vector<KIDMCPRecentAction>& out) = 0;

	/** The row of that number done again - 0: the newest - as a press of its row did, and moved to the top keeping its number.
		Main thread only.
		@return false with `why` when the watch is off, no row has that number, or it cannot be done now (nothing done). */
	virtual bool RepeatRecentAction(int32 number, std::string& why) = 0;

	/** The watch turned on or off: the choice kept (IKIDMCPRepeatControl::SetOn - the application label kesWatchActions), every
		action watched or none, the recent ones forgotten when off. Main thread only.
		@return false with `why` when the choice could not be kept - the watch has turned all the same. */
	virtual bool WatchActions(bool on, std::string& why) = 0;

	// ---- WHAT INDESIGN SKIPPED READING AN IDML OR A SNIPPET (2026-12-17, KIDMCPImportProblems; the UI half's
	//      KIDMCPUIImportAlert). APPENDED LAST.

	/** text shown to the person in a warning once InDesign is idle and no command runs - asked for in the middle of the command
		that read. Main thread. */
	virtual void ShowImportProblems(const std::string& text) = 0;

	// ---- A DOCUMENT'S WINDOW MADE THE FRONT ONE (2026-12-20, document action=activate). APPENDED LAST.

	/** The first layout window of the document in `db` (IPresentationList's order) made the active presentation -
		IDocumentPresentation::MakeActive, what a click in it does. Main thread.
		@return false with `why` when the document has no layout window. */
	virtual bool ActivateDocument(IDataBase* db, std::string& why) = 0;
};

/** ShortcutSets' flags (2026-11-03). */
const int32 kKIDMCPSetEditable = 1;		// a set of the person's own - InDesign's own sets cannot be changed
const int32 kKIDMCPSetInUse = 2;		// the set the shortcut manager uses now

/** How DialogDefault's answer begins when the window is not a dialog of InDesign's dialog manager - the one answer the
	caller does not report but answers another way (2026-10-27). */
const char* const kKIDMCPNotTheDialogManagers = "not a dialog of InDesign's dialog manager";

/** How InDesign's own window stands - AppWindow / SetAppWindowState (2026-12-11). */
const int32 kKIDMCPWindowNormal = 0;
const int32 kKIDMCPWindowMaximized = 1;
const int32 kKIDMCPWindowMinimized = 2;

#endif // __IKIDMCPUiReader__

// End, IKIDMCPUiReader.h.
