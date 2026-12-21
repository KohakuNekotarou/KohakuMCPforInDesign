//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCPUI)
//
//  KIDMCPUIUiReader.cpp - InDesign's own user interface READ for the model half (IKIDMCPUiReader): the panels and where
//  they sit, a panel's or a dialog's widget tree, the keyboard's holder, the canvas of the front layout view, the
//  Find/Change dialog, a panel's window - and the front layout view for the mark tool's picture and for Copy Selection
//  from Task Start.
//
//  WHY IT IS HERE (2026-10-24). Every reading below calls the
//  user interface - the panel manager, the dialog manager, widgets, the keyboard, the layout view - and the guide puts
//  code that "directly make[s] calls to UI components" outside a model plug-in's content (vol1-06). The readings stood
//  in the model half's KIDMCPUiRead.cpp from 2026-08-26 on the reasoning that IPanelMgr and IControlView are pure
//  virtual and need nothing but a Query; three days later the model half crashed InDesign six times doing the same kind
//  of thing with menu actions, and the rule since is that a reading's place
//  follows what it calls, not whether it links. They moved LINE FOR LINE: what each one answers, and the measurements
//  behind it, is still KIDMCPUiRead.h's - the model half's functions of the same names forward here.
//
//  THE WIN32 STAYS IN THE MODEL HALF. Reading an operating-system dialog as Win32 controls has to work with no main
//  thread at all (the listening thread asks it - KIDMCPUiRead::Win32Tree), so that walk, a window's text read under a
//  timeout and "which window is in front" (KIDMCPModals) live there once; the readings here reach them through a
//  KIDMCPWin32Kit (IKIDMCPUiReader.h), never through a second copy that could answer differently.
//
//  MAIN THREAD ONLY, as all of the UI half is.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "IClassInfo.h"				// GetImplementation - which ITip a widget has (TipOf)
#include "ITip.h"					// GetTipText - what a pointer resting on a widget is told
#include "TipsID.h"					// IID_ITIP, kWidgetTipImpl
#include "IControlView.h"			// GetFrame / ViewToGlobal - a widget's own space to the screen
#include "IDialog.h"				// GetDialogPanel - the root of a dialog's widgets
#include "IDialogMgr.h"				// GetFrontmostDialogWindow / IsModalDialogOpen
#include "IObjectModel.h"			// QueryClassInfo, and GetIDName for the numbers
#include "IPanelMgr.h"				// GetPanelCount / GetNthPanelInfo / IsPanelWithWidgetIDShown
#include "PaletteRef.h"				// GetOWLControl - on Windows a palette's own HWND (PaletteRef.h:47)
#include "PaletteRefUtils.h"		// GetPaletteLabel - the caption on a panel's tab (Panels' [tab: ...])
#include "ISession.h"
#include "IWindow.h"				// the FULL type is needed: IDialogMgr.h only forward-declares
#include "IWindowList.h"			// the dialogs on screen when the dialog manager's front one is parked off it
									//  it, and an incomplete IWindow cannot be cast to IPMUnknown
									//  even though it derives from one (IWindow.h:46)
#include "IPanelControlData.h"		// a panel's children, in the order it holds them = top to bottom
#include "ITextControlData.h"		// a widget's label, or what has been typed into it
#include "ITriStateControlData.h"	// check boxes and radio buttons
#include "ICounterControlData.h"	// scroll bars, sliders, spin controls (2026-10-28)
#include "IDropDownListController.h"	// which entry of a drop-down is chosen
#include "IStringListControlData.h"	// the entries themselves
#include "ITreeViewController.h"	// how many rows of a tree are selected
#include "IKeyBoard.h"				// GetKeyFocus - who the next key press goes to (KeyFocus)
#include "IEventHandler.h"
#include "IWidgetParent.h"			// the widgets above the focus holder

// The canvas - the one place here that reads the DOCUMENT rather than the user interface:
#include "ILayoutUIUtils.h"			// QueryFrontView - which layout window a person is looking at
#include "ILayoutControlData.h"		// that view's document and the spread it is showing
#include "ISpread.h"				// GetItemsOnPage - what is on the pages in front of them
#include "IPageList.h"				// GetPageString - a page's LABEL, which is not its index
#include "IGeometry.h"				// GetStrokeBoundingBox - an item's rectangle in its own space
#include "IDocument.h"
#include "IDataBase.h"				// GetClass - what kind of thing each UID is
#include "TransformUtils.h"			// ::TransformInnerRectToPasteboard - that space to the spread's
#include "UIDList.h"
#include "Utils.h"

// General includes:
#include "CAlert.h"					// Get/SetShowAlerts - a Python script's request made as ExtendScript's (ScriptRequestBegins)
#include "PMString.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "ProgressBar.h"			// SuppressProgressBarDisplay - the same

#include <windows.h>				// IsWindow - a handle from the palette is still checked

#include <algorithm>
#include <cmath>					// std::pow - a colour's luminance (LooksWrong)
#include <cstdlib>					// ::strtoul - "0x1101" and plain decimal, from one call
#include <map>						// a book panel's rows and their chapters' names
#include <set>
#include <sstream>
#include <vector>

#include "CPMUnknown.h"
#include "IActiveContext.h"			// GetContextView - the active context's view (ActiveViewSpread)
#include "ISelectionManager.h"		// BroadcastQueuedMessages - app.kesSendSelection
// WhatIsAt:
#include "IDocumentPresentation.h"	// a layout window
#include "IDocumentUIUtils.h"		// FrontWindowsSplit - the active window and the one Windows activated
#include "IDocumentLayer.h"			// the layer an item is on
#include "IFrameUtils.h"				// IsTextFrame - kTF_Overset, for the canvas's ports
#include "IGraphicFrameData.h"		// a frame's text
#include "IHandleShape.h"			// what GetTextFrameHandlePositions is asked of
#include "IPageItemUtils.h"			// GetTextFrameHandlePositions - where InDesign draws a frame's in and out ports
#include "PMMatrix.h"				// what InnerToPasteboardMatrix gives
#include "IHierarchy.h"				// what an item is inside
#include "ILayoutControlViewHelper.h"	// the frontmost item under a point
#include "IMultiColumnTextFrame.h"	// the character under a point
#include "IPageItemName.h"
#include "IPanorama.h"				// the zoom
#include "ISpreadLayer.h"
#include "ISpreadList.h"
#include "ITextModel.h"
#include "IWindowUtils.h"			// QueryWindowUnderPoint
#include "LayoutUIID.h"				// kLayoutWidgetID, kSolidHitTestHandlerBoss
#include "TextIterator.h"
#include "IInterfaceFonts.h"		// the panel and dialog fonts (MeasureText)
#include "DrawStringUtils.h"		// StringUtils::PMMeasureString / PMMeasureStringDroverized (MeasureText)
#include "ShuksanID.h"				// kPaletteWindowSystemScriptFontId / kDialogWindowSystemScriptFontId
#include "IUIFontSpec.h"			// the font a widget names for itself (LooksWrong)
#include "IStaticTextAttributes.h"	// a label's alignment and whether InDesign shortens its words (LooksWrong)
#include "IDropDownListController.h"	// a drop-down list: its rows are drawn only when it opens (LooksWrong)

// Project includes:
#include "IKIDMCPUiReader.h"
#include "KIDMCPUIFrozenViews.h"	// HoldLayoutViews
#include "IKIDMCPTreeControl.h"		// expand, the tree rows, a dialog's tab - this half's tree work (KIDMCPUITree.cpp)
#include "ISelectableDialogSwitcher.h"	// a tabbed dialog's tabs - read here, switched through IKIDMCPTreeControl (SwitchTab)
#include "IKIDMCPWindowQuery.h"		// PalettePlace / PaletteSystemState - the palette tree (KIDMCPUIWindows.cpp)
#include "IStringData.h"			// PanelPlacement - the name a scripting Panel (kPanelScriptBoss) carries
#include "KIDMCPUIBookPanel.h"		// FrontBookFile / BookSelection - the Book panel's walk
#include "KIDMCPUIShortcuts.h"		// the Keyboard Shortcuts dialog's work (ActionShortcuts ... DeleteShortcutSet forward there)
#include "KIDMCPUIMainWindow.h"		// InDesign's own window (AppWindow ... SetAppWindowState forward there)
#include "KIDMCPUIRepeat.h"			// the person's recent actions (RecentActions ... WatchActions forward there)
#include "ILayoutViewUtils.h"		// IsSplitLayoutViewShown / ToggleSplitLayoutView - SplitView
#include "IPresentationList.h"		// a document's windows in the order opened - QueryLayoutWindowInOrder
#include "IScript.h"				// a window's scripting object - QueryLayoutWindowInOrder
#include "IUIDListControlData.h"	// the Pages panel's own list of what is selected in it - PagesPanelSelection
#include "IPathSelectionSuite.h"	// the Direct Selection tool's points - PathPointSelection / SelectPathPoints (2026-11-08)
#include "PathSelectionList.h"
#include "PathTypes.h"				// PointSelector, kAnchorPt
#include "ILinksUIUtils.h"			// GetLinksSelectedInPanel - the Links panel's own answer (LinksPanelSelection)
#include "LinksUIID.h"				// kLinksUIPanelWidgetID - is the Links panel shown
#include "PagesPanelID.h"			// kPagesPanelWidgetID
#include "IMasterSpread.h"			// a parent spread - PagesPanelSelection puts parent pages after the document's
#include "IRefPointUIUtils.h"		// GetReferencePointPosition - the Transform panel's reference point (TransformReferencePosition)
#include "KIDMCPUIID.h"				// kKIDMCPUIUiReaderImpl

// Hex, Name and kMaxRows are ALSO in the model half's KIDMCPUiRead.cpp (for the Win32 walk and Boss), word for word:
//  two DLLs cannot share a function, and a handle or an id must print the same from either half - change both or neither.
namespace
{
	std::string Hex(uint32 value)
	{
		std::ostringstream out;
		out << "0x" << std::hex << value;
		return out.str();
	}

	/** A window handle in the form click_widget's hwnd parameter takes - "0x30a12".

		THE FORM IS THE POINT. A listing that prints a handle in some other notation is a listing
		whose value has to be re-typed before it can be used, and a handle re-typed by hand is a
		handle got wrong. This is the same text action='tree' puts in its heading.
		A panel with no palette window yet reads "-" rather than "0x0": nil is not a handle, and
		 printing it as one invites a press at a window that does not exist.
	*/
	std::string HwndHex(HWND hwnd)
	{
		if (hwnd == nil)
			return "-";

		std::ostringstream out;
		out << "0x" << std::hex << reinterpret_cast<unsigned __int64>(hwnd);
		return out.str();
	}

	/** Another program's window as an answer may name it (2026-12-16, the usability round: inspect_ui action=at printed a terminal's
		title): its process number alone, as KIDMCPSendInput's DescribeWindow has since 2026-11-24 - what other programs show is not this
		server's to tell. */
	std::string OtherProgramsWindow(HWND hwnd)
	{
		DWORD pid = 0;
		::GetWindowThreadProcessId(hwnd, &pid);
		std::ostringstream out;
		out << "another program's window (pid " << pid << " - not read: what other programs show is not this server's to tell)";
		return out.str();
	}

	// PMReal.h has both halves of this: ::Round rounds to the nearest whole value and ::ToInt32
	// hands it over as an integer. (A local helper called Round would be ambiguous with the ::Round
	// that argument-dependent lookup finds for a PMReal.)
	int32 Pixels(const PMReal& value)
	{
		return ::ToInt32(::Round(value));
	}

	/** A widget's rectangle in SCREEN pixels, rounded to whole ones.

		THE TRAP THIS HIDES: GetFrame() is in the PARENT's coordinates and GetBBox() is in the
		WINDOW's (IControlView.h:193-200), so neither is a screen position. ViewToGlobal maps a
		view's OWN space to the screen, which means the SIZE comes from the frame and the POSITION
		from a ViewToGlobal of a rectangle placed at the view's own origin. No parent chain has to
		be walked and no window handle is needed. (Same conversion as a test plug-in's, which is
		where it was worked out.)
	*/
	bool ScreenRectOf(IControlView* view, int32& x1, int32& y1, int32& x2, int32& y2)
	{
		if (view == nil)
			return false;
		const PMRect frame = view->GetFrame();
		const PMRect local(0, 0, frame.Width(), frame.Height());
		const PMRect global = view->ViewToGlobal(local);
		x1 = Pixels(global.Left());
		y1 = Pixels(global.Top());
		x2 = Pixels(global.Right());
		y2 = Pixels(global.Bottom());
		return true;
	}

	/** One panel's line, kept with its id so the listing can be put in a stable order.

		THE ORDER GetNthPanelInfo HANDS THEM BACK IN IS NOT STABLE. Measured 2026-08-26: two
		identical calls a few seconds apart began with different panels. Left alone, that makes two
		answers impossible to compare, makes "the third panel" meaningless, and makes a diff of two
		listings look as though everything moved.
	*/
	struct PanelRow
	{
		uint32		fWidgetID;
		std::string	fLine;
	};

	bool ByWidgetID(const PanelRow& a, const PanelRow& b)
	{
		return a.fWidgetID < b.fWidgetID;
	}

	/** An id name when the build has one, and a mark when it has not. A Release build has none of
		them (measured 2026-08-27), so this is almost always the mark - which is why every caller
		prints the NUMBER as well and never instead. */
	std::string Name(const char* name)
	{
		return (name != nil && *name != '\0') ? std::string(name) : std::string("-");
	}

}

namespace
{
	// A panel can nest deeply. Stop before a runaway walk turns one answer into a megabyte.
	// 1000, NOT 400 (2026-11-01): Find/Change with every tab's widgets - all=true lists the hidden tabs' too - reached 400 once another plug-in's tab grew its ruby boxes, and everything after them read as
	// not there (a test's "no field" and "no row", under the line that says the tree is incomplete). About 100 KB at the ceiling, and only all=true gets near it.
	const int32 kMaxRows = 1000;

	/** A widget's label, or what has been typed into it. Empty when it carries no text.

		Translate() FIRST, AND THE ORDER IS THE WHOLE POINT. What a person reads on screen is the
		TRANSLATED string; what GetString() hands back can still be the key. Measured 2026-08-26:
		another plug-in's panel title came out as "0x1EA600kOtherPanelTitleKey", which is of no use to anybody
		trying to recognise a panel.

		AND SetTranslatable(kFalse) MUST NOT COME FIRST, which is exactly the mistake that produced
		that output. PMString.h:687 - "kTrue if translated. ALSO kTrue if IsTranslatable is kFalse".
		So switching translation off first makes Translate() do nothing AND report success. The
		first draft of this function did that, having copied the two lines from a test plug-in, where the order did not matter.
	*/
	/** A widget's words as UTF-8, a lone surrogate written out as <U+D800> - as text_focus and _.shown write one (2026-11-08): through
		GetUTF8String a lone half came out as broken bytes (x<DC00>y read "x" and three U+FFFD) or joined to the next character
		(x<D800>y read as x and one character U+2479), so a test could not tell a fixed build from a broken one. */
	std::string VisibleUtf8(const PMString& s)
	{
		int32 n = 0;
		const UTF16TextChar* const units = s.GrabUTF16Buffer(&n);
		std::string out;
		for (int32 i = 0; units != nil && i < n; ++i)
		{
			uint32 u = static_cast<uint32>(units[i]);
			if (u >= 0xD800 && u <= 0xDBFF && i + 1 < n && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF)
			{
				u = 0x10000 + ((u - 0xD800) << 10) + (static_cast<uint32>(units[i + 1]) - 0xDC00);
				++i;
			}
			else if (u >= 0xD800 && u <= 0xDFFF)
			{
				static const char kHex[] = "0123456789ABCDEF";
				out += "<U+";
				out += kHex[(u >> 12) & 0xF];
				out += kHex[(u >> 8) & 0xF];
				out += kHex[(u >> 4) & 0xF];
				out += kHex[u & 0xF];
				out += ">";
				continue;
			}
			if (u < 0x80)
				out += static_cast<char>(u);
			else if (u < 0x800)
			{
				out += static_cast<char>(0xC0 | (u >> 6));
				out += static_cast<char>(0x80 | (u & 0x3F));
			}
			else if (u < 0x10000)
			{
				out += static_cast<char>(0xE0 | (u >> 12));
				out += static_cast<char>(0x80 | ((u >> 6) & 0x3F));
				out += static_cast<char>(0x80 | (u & 0x3F));
			}
			else
			{
				out += static_cast<char>(0xF0 | (u >> 18));
				out += static_cast<char>(0x80 | ((u >> 12) & 0x3F));
				out += static_cast<char>(0x80 | ((u >> 6) & 0x3F));
				out += static_cast<char>(0x80 | (u & 0x3F));
			}
		}
		return out;
	}

	std::string OnOneLine(const std::string& raw)
	{
		// One line per widget, so a label holding a newline or a tab would break the format - written as \r \n \t
		// (2026-10-25, proposal K17-3 of another plug-in's live run: a blank stood in for each until then, and a label of two
		// lines read as one with a space in it). A label press matches either way (KIDMCPMcp's NormalisedLabel reads \r \n
		// \t, the characters and a blank alike).
		std::string out;
		out.reserve(raw.size());
		for (size_t i = 0; i < raw.size(); ++i)
		{
			if (raw[i] == '\r')
				out += "\\r";
			else if (raw[i] == '\n')
				out += "\\n";
			else if (raw[i] == '\t')
				out += "\\t";
			else
				out += raw[i];
		}
		return out;
	}

	std::string LabelOf(IControlView* view)
	{
		InterfacePtr<ITextControlData> text(view, UseDefaultIID());
		if (text == nil)
			return std::string();
		PMString label = text->GetString();
		label.Translate();
		return OnOneLine(VisibleUtf8(label));
	}

	/** What a pointer resting on a widget is told, for a widget with no words of its own (2026-11-01, used for real: the Layers panel's New Layer button read "0x4803 unchecked rsrc=256@0x16401", and which button it was could only be found by pressing it).
		ONLY THE GENERIC IMPLEMENTATION, kWidgetTipImpl: what the widget's resource says. A panel's own tip is written for a pointer resting on its widget, and asked from here the Index panel's crashes InDesign (measured: INDEX PANEL.APLN, on a sweep of
		 every panel). The generic one, measured over every widget of all 71 panels, shown or not: 785 asked, 337 named, 26 ms, nothing broke. Not asked: a panel's own, the panels' kCPanelTipImpl (765), static text's (663), the Tools panel's buttons (44).
		The point is the widget's centre in window coordinates: GetBBox's, what the SDK's tips read it by (ConditionTagTVNodeTip.cpp). */
	std::string TipOf(IControlView* view)
	{
		InterfacePtr<IObjectModel> model(GetExecutionContextSession(), UseDefaultIID());
		InterfacePtr<const IClassInfo> info((model != nil) ? model->QueryClassInfo(::GetClass(view)) : nil);
		if (info == nil || info->GetImplementation(IID_ITIP) != kWidgetTipImpl)
			return std::string();
		InterfacePtr<ITip> tip(view, IID_ITIP);
		if (tip == nil)
			return std::string();
		const PMRect box = view->GetBBox();
		PMString text = tip->GetTipText(PMPoint((box.Left() + box.Right()) / 2, (box.Top() + box.Bottom()) / 2));
		text.Translate();
		return OnOneLine(VisibleUtf8(text));
	}

	/** The tabs of a TABBED dialog (2026-10-03), one per panel the dialog's ISelectableDialogSwitcher holds, by the
		label each panel carries - which IS the tab's caption (Find/Change: Text, GREP ...). Empty for a dialog
		without tabs.
		WHY: the tab captions are drawn by one widget (kTabsWidgetBoss) that has no child per tab, so the listing
		 below has nothing at the tab strip to press - on 2026-10-03 the Find/Change tabs were found by photographing
		 the dialog and measuring the captions. The switcher is the dialog's own, official way to name and change
		 them (ISelectableDialogSwitcher.h queries it from the dialog's root widget, as done here).
		@param labels OUT when given, each tab's label, in the switcher's order. */
	int32 DialogTabs(IControlView* dialogPanel, int32& current, std::vector<std::string>* labels)
	{
		current = -1;
		InterfacePtr<ISelectableDialogSwitcher> switcher(dialogPanel, UseDefaultIID());
		if (switcher == nil)
			return 0;
		const int32 count = switcher->GetNumDialogPanels();
		current = switcher->GetCurrentPanelIndex();
		if (labels != nil)
			for (int32 i = 0; i < count; ++i)
			{
				IControlView* tab = switcher->GetDialogPanel(switcher->GetPanelWidgetID(i));
				labels->push_back(tab != nil ? LabelOf(tab) : std::string());
			}
		return count;
	}

	/** The window a palette is drawn into, or nil. Shared by the listing and by PanelWindow, so
		that "which window is this panel" has one answer.
	*/
	HWND PaletteHwnd(IPanelMgr* panelMgr, IControlView* panel)
	{
		if (panelMgr == nil || panel == nil)
			return nil;
		const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panel);
		if (!container.IsValid())
			return nil;
		const HWND hwnd = container.GetOWLControl();
		return (hwnd != nil && ::IsWindow(hwnd) != FALSE) ? hwnd : nil;
	}

	/** Every tree under a widget, in the order the widgets are held, each once - a widget answering ITreeViewController
		(a query, free in this half, as StateOf's "tree" is). A tree's own rows are not searched for more trees. For Tree's
		line per tree (2026-10-10, IKIDMCPTreeControl::TreeRows). */
	void CollectTreeViews(IControlView* view, std::vector<IControlView*>& out, int32 depth)
	{
		if (view == nil || depth > 40)
			return;
		InterfacePtr<ITreeViewController> treeCtl(view, UseDefaultIID());
		if (treeCtl != nil)
		{
			out.push_back(view);
			return;
		}
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel == nil)
			return;
		for (int32 i = 0; i < panel->Length(); ++i)
			CollectTreeViews(panel->GetWidget(i), out, depth + 1);
	}

	/** The visible widget under `view` that carries exactly this label, or nil - a tree's row found by its words (Tree's
		find, 2026-11-14). Only what is built is there to ask, and a tree builds the rows on screen. */
	IControlView* Labelled(IControlView* view, const std::string& label, int32 depth)
	{
		if (view == nil || depth > 40)
			return nil;
		if (view->IsVisible() && LabelOf(view) == label)
			return view;
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel == nil)
			return nil;
		for (int32 i = 0; i < panel->Length(); ++i)
		{
			IControlView* const found = Labelled(panel->GetWidget(i), label, depth + 1);
			if (found != nil)
				return found;
		}
		return nil;
	}

	/** Where a tree has a row of this label, as it stands now: 0 nowhere among what is built; 1 built, with its centre
		outside the tree's own box - a row the tree built past what it shows, which a press would not reach; 2 in view. */
	int32 RowInView(IControlView* tree, const std::string& label)
	{
		IControlView* const row = Labelled(tree, label, 0);
		if (row == nil)
			return 0;
		const PMRect shown = tree->GetBBox();
		const PMRect box = row->GetBBox();
		const PMReal y = (box.Top() + box.Bottom()) / 2;
		return (y > shown.Top() && y < shown.Bottom()) ? 2 : 1;
	}

	/** Where a panel is sitting: docked in the main window, or floating in one of its own.

		WHY THIS COLUMN EXISTS. "shown" says a panel is on screen and says nothing about how
		to photograph it, and the two are not the same question: a floating panel does not appear in
		a picture of the main window at all, so a caller who read shown=1, took capture target='app'
		and saw nothing concluded the panel was not open. That happened on 2026-08-27 and cost a
		capture. Now that capture takes panel:WIDGETID the answer matters less, but where a panel
		is still explains what a picture of the app window will and will not contain.

		DECIDED BY OWNERSHIP RATHER THAN BY CLASS NAME. A floating palette's root window is
		OWNED by the main frame; the main frame owns nothing. So "has an owner" separates the two
		without this file knowing what Adobe calls its window classes - which they are free to
		change and have no reason to tell anybody about.
	*/
	const char* WhereIs(HWND panelHwnd)
	{
		if (panelHwnd == nil)
			return "no-window";
		const HWND root = ::GetAncestor(panelHwnd, GA_ROOT);
		if (root == nil)
			return "?";
		return (::GetWindow(root, GW_OWNER) != nil) ? "floating" : "docked";
	}

	/** A panel's name as a person reads it, from the key - or the PATH OF KEYS - the panel list holds.

		Translate() ON ITS OWN WAS NOT ENOUGH, AND THE REASON IS STRUCTURAL. PanelList.fh lets
		the panelName field carry a submenu in front of the name, separated by a colon
		("MyWindowSubmenu:MyPanelName"), and InDesign's menu builder splits on that colon and
		translates each half. Handed the whole composite, the string table finds no such key and
		hands it straight back - so this listing printed
		"KohakuNekotarou:0x1EA500kOtherPanelTitleKey" while the Window menu, on the same screen, said
		"Kohaku Plug-Ins > another plug-in".

		AND IT WAS NOT THE OWNING PLUG-IN'S FAULT, which is what makes it worth fixing HERE rather
		than there. Measured 2026-08-27: InDesign's own panels print exactly the same way
		("StylesSubmenu:CharStyles_Menu", "TypeSubmenu:&Paragraph_menu"), because every panel that
		lives in a submenu has a composite name. One reading was blamed on another plug-in before this was
		measured.

		@param raw IN the panelName as the panel list holds it. Taken BY VALUE because Translate()
		       rewrites the string in place and the caller still wants the key.
		@param composite OUT true when a colon was found - which is exactly when the caller should
		       also print the raw key, since a path is not something a .fr can be grepped for.
	*/
	std::string TranslatedPanelName(PMString raw, bool& composite)
	{
		const std::string whole = raw.GetUTF8String();
		composite = (whole.find(':') != std::string::npos);

		if (!composite)
		{
			raw.Translate();
			return raw.GetUTF8String();
		}

		// THE KEYS ARE ASCII, WHICH IS WHAT MAKES SPLITTING THE UTF-8 SAFE HERE: a byte equal to
		// ':' cannot be part of a multi-byte character in UTF-8, so no character can be cut in half.
		std::string out;
		size_t start = 0;
		while (start <= whole.size())
		{
			const size_t stop  = whole.find(':', start);
			const size_t count = (stop == std::string::npos) ? std::string::npos : (stop - start);

			PMString part(whole.substr(start, count).c_str());
			part.Translate();

			if (!out.empty())
				out += " > ";
			out += part.GetUTF8String();

			if (stop == std::string::npos)
				break;
			start = stop + 1;
		}
		return out;
	}

	/** What a widget says about its own state, as one field. Empty when it answers none of these,
		which most container widgets do not.

		EACH IS A SEPARATE QUERY BECAUSE ONE WIDGET CAN ANSWER SEVERAL: a check box in a tree row
		has a state AND a label; a drop-down has a selection AND the list to go with it.
	*/
	std::string StateOf(IControlView* view)
	{
		std::ostringstream state;

		InterfacePtr<ITriStateControlData> tri(view, UseDefaultIID());
		if (tri != nil)
		{
			// THE MIDDLE STATE IS NAMED kUnknown, NOT kMixed (ITriStateControlData.h:40).
			switch (tri->GetState())
			{
				case ITriStateControlData::kSelected:	state << "checked ";	break;
				case ITriStateControlData::kUnselected:	state << "unchecked ";	break;
				default:								state << "mixed ";		break;
			}
		}

		InterfacePtr<IDropDownListController> drop(view, UseDefaultIID());
		if (drop != nil)
		{
			const int32 chosen = drop->GetSelected();
			state << "selected=" << chosen;
			InterfacePtr<IStringListControlData> list(view, UseDefaultIID());
			if (list != nil)
			{
				state << "/" << list->Length();
				if (chosen >= 0 && chosen < list->Length())
				{
					PMString entry = list->GetString(chosen);
					entry.Translate();
					state << "(" << VisibleUtf8(entry) << ")";
				}
			}
			state << " ";
		}

		// THE SELECTED ROWS ARE NOT READ HERE, AND THE REASON IS THE SAME LAW THAT PUT THIS FILE
		// IN THE MODEL HALF, ONE STEP FURTHER ON. Querying ITreeViewController is free - it is a
		// pure virtual interface. Calling GetSelectedItems(NodeIDList&) is not: NodeIDList is a
		// std::vector<NodeID>, and merely destroying one needs NodeID::~NodeID, which is
		// dllimported from a library this half does not link. Measured 2026-08-26:
		//
		//    LNK2019: unresolved external "__declspec(dllimport) NodeID::~NodeID(void)"
		//             referenced in std::vector<NodeID>::~vector(void)
		//
		// SO THE RULE IS NOT "INTERFACES ARE FREE" BUT "INTERFACES ARE FREE UNTIL THEY HAND YOU A
		// VALUE CLASS". Whether a widget IS a tree still comes back for nothing, and that is what
		// a caller needs in order to know it is looking at rows rather than at controls.
		// (2026-10-24) THE PARAGRAPH ABOVE WAS WRITTEN IN THE MODEL HALF. This file is in the UI half now, which does
		//  link that library - and the selection is still not read here: Tree's line per tree asks
		//  IKIDMCPTreeControl::TreeSelection, and the move changed where these readings run, not what they answer.
		InterfacePtr<ITreeViewController> treeCtl(view, UseDefaultIID());
		if (treeCtl != nil)
			state << "tree ";

		// (2026-10-28, another plug-in's scroll bar map run) A COUNTER - a scroll bar, a slider, a spin control - says where it stands:
		//  value, its range, the page it scrolls by and its step (ICounterControlData, the getters only). Another plug-in added a probe to
		//  a test plug-in to read a document window's bars; the thumb's own rectangle is Drover's (not public) and is not read.
		InterfacePtr<ICounterControlData> counter(view, UseDefaultIID());
		if (counter != nil)
			state << "counter=" << counter->GetValue() << " in " << counter->GetMinimum() << ".." << counter->GetMaximum()
				  << " page=" << counter->GetPageSize() << " step=" << counter->GetIncrement() << " ";

		// WHICH ROW IS THE CHOSEN ONE - WITHOUT ASKING FOR A VALUE CLASS. The paragraph above
		// gives up on the selection because every way of asking hands back a NodeID. But a row that
		// is selected is also DRAWN as chosen, and being drawn as chosen is a question IControlView
		// answers by itself (IControlView.h:300, IsHilited).
		// PRINTED UNDER THE NAME OF WHAT WAS MEASURED, NOT OF WHAT IT IS BELIEVED TO MEAN. This is
		// the value IsHilited returned. Calling the column "selected" would make a claim about every
		// widget in InDesign at once, on the strength of how tree rows happen to be drawn - and a
		// column that is read as a measurement while being an interpretation is the kind of thing
		// KIDMCPUiRead has already been burned by (the depth column that named invisible ancestors).
		// WHY IT IS WORTH A COLUMN AT ALL: stepping a tree with the arrow keys had no readable
		// result before this. The run on 2026-08-27 photographed the panel after every press and
		// read the highlight with human eyes, which is the practice this whole file exists to end.
		if (view->IsHilited())
			state << "hilited ";

		// WHAT A PICTURE SHOWS (2026-10-17, another plug-in's row eye: an icon widget whose picture is set with SetRsrcID - the eyeball
		//  while a row is kept, kNoIcon while it is not). A widget with no text and no children of its own - an icon, a
		//  picture button, a tree row's expander - shows what it shows through its resource, and that was the one thing
		//  about it this listing could not say: the eye's on and off had to be read off a photograph. Printed under the
		//  name of what is read, the pair IControlView::GetRsrcID / GetRsrcPluginID: rsrc=<id>@<plug-in it is looked up in>
		//  (0 is kNoIcon - nothing drawn). Not for a widget with text (its resource is the control's own kind, not a
		//  picture) or with children (a panel's is its layout).
		{
			InterfacePtr<ITextControlData> words(view, UseDefaultIID());
			InterfacePtr<IPanelControlData> kids(view, UseDefaultIID());
			if (words == nil && kids == nil)
			{
				const RsrcID rsrc = view->GetRsrcID();
				const uint32 plugin = view->GetRsrcPluginID().Get();
				if (rsrc != 0 || plugin != 0)
					state << "rsrc=" << rsrc << "@" << Hex(plugin) << " ";
			}
		}

		std::string text = state.str();
		if (!text.empty() && text[text.size() - 1] == ' ')
			text.erase(text.size() - 1);
		return text;
	}

	/** Where the panel's own window has its top-left corner, so a widget can be named RELATIVE to
		it instead of by a screen coordinate that expires.

		WHY A SECOND SET OF NUMBERS EARNS ITS PLACE, when there is supposed to be one ruler here.
		A screen coordinate is a fact about the moment it was read: the panel is dragged, the
		application window is resized, the dock re-flows, and the number now names a point on
		something else. Measured 2026-08-27: two presses in one session were refused as stale, and
		a refusal is the GOOD outcome - the bad one is a press that lands on the wrong control and
		is reported as delivered. An offset INSIDE the window survives all three, because the thing
		it is measured from moves with the widget.
		AND THE WINDOW IS NAMED BY HANDLE, NOT RE-DERIVED. A handle stays valid across docking
		changes, it can be turned back into a rectangle by pure Win32 - so
		click_widget can resolve it WITHOUT the main thread, which is the property that whole tool
		is built on.
	*/
	struct Anchor
	{
		bool	have;
		int32	x;
		int32	y;

		Anchor() : have(false), x(0), y(0) {}
	};

	/** The heading that makes a listing's coordinates PRESSABLE: the window's handle, where its
		top-left sits, and the sentence that says to press by rel rather than by centre.

		ONE COPY, USED BY THE PANEL BRANCH AND THE DIALOG BRANCH BOTH. It belonged to the panel
		alone until 2026-09-08, and the dialog listing was the poorer for it in a way that showed:
		no handle in its heading and `-` in every row's rel column, so a caller with a dialog in
		front had nothing to press by except SCREEN coordinates - which click_widget's own
		description warns goes stale the moment anything moves. Measured while pressing rows of
		this developer's own book-comparison dialog.

		IWindow::GetSysWindow ANSWERS FOR A MODELESS DIALOG TOO, so this is not confined to the
		modal case: another plug-in puts a minimize box on its modeless dialog through exactly that call.

		Empty when there is no window or it cannot be measured, and the caller then prints what it
		had: the screen coordinates stay correct, so a listing with no anchor is worth less but is
		not wrong. */
	std::string AnchorHeading(const char* whatItIs, HWND hwnd, Anchor& anchor)
	{
		RECT box = { 0, 0, 0, 0 };
		if (hwnd == nil || ::GetWindowRect(hwnd, &box) == FALSE)
			return std::string();

		anchor.have = true;
		anchor.x    = static_cast<int32>(box.left);
		anchor.y    = static_cast<int32>(box.top);

		std::ostringstream h;
		h << whatItIs << " window: " << HwndHex(hwnd) << " with its top-left at "
		  << anchor.x << "," << anchor.y << " on screen."
		  << "\r\nTo press: click_widget widget=<id> target=panel:<its id> (or dialog), or hwnd=<that handle> rel_x rel_y from the rel column. Screen coordinates hold until something moves."
		  << "\r\n";
		return h.str();
	}

	/** THE NEAREST PARENT WHOSE BOX DOES NOT HOLD THE POINT (AddRef'd) - nil when every parent holds it.
		WHY IT IS ASKED (2026-10-31, another plug-in's face): a button stood visible and enabled in a column EVE had laid out
		 0 x 0, click_widget answered "sent a click", and nothing happened - a press goes down through the parents' boxes.
		 Its own row reads like any other button's; only the row above it says why.
		A POINT, NOT THE WIDGET'S WHOLE BOX: a box standing a pixel or two out of its parent's still takes a press. */
	IControlView* QueryParentNotHolding(IControlView* view, int32 x, int32 y)
	{
		InterfacePtr<IControlView> at(view, UseDefaultIID());
		for (int32 levels = 0; at != nil && levels < 32; ++levels)
		{
			InterfacePtr<IWidgetParent> parentOf(at, UseDefaultIID());
			IPMUnknown* const parent = (parentOf != nil) ? parentOf->GetParent() : nil;		// not counted (KeyFocus's walk)
			InterfacePtr<IControlView> up(parent, UseDefaultIID());
			if (up == nil)
				return nil;
			int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
			if (ScreenRectOf(up, x1, y1, x2, y2) && (x < x1 || x >= x2 || y < y1 || y >= y2))
				return up.forget();
			at.reset(up.forget());
		}
		return nil;
	}

	const char* const kOutsideParentMark = "outside-parent";

	/** AN ENTRY FIELD'S OWN WINDOWS EDIT (2026-11-06, proposal 12 of 2026-11-04): InDesign's text boxes are a real Edit inside
		Drover's OS_EditTextContainer - what win32_controls reads and sets by handle, and
		what a test of typing through the IME needs - but a tree row named only the widget, and the Edit had to be found by
		matching rectangles by hand. Found by place, another plug-in's CentreRubyBoxText's way: a visible Edit of this
		thread's windows standing wholly in the widget's box on screen (a pixel's slack), and as wide less 14 px at most - a
		group that only HOLDS a field is wider than it by more. The Edits are listed once for a reading (kept 300 ms). */
	struct EditWindow
	{
		HWND	hwnd;
		RECT	rect;
	};
	std::vector<EditWindow>	gEditWindows;
	ULONGLONG				gEditWindowsAt = 0;

	BOOL CALLBACK CollectEditChild(HWND child, LPARAM param)
	{
		wchar_t cls[8] = { 0 };
		if (::GetClassNameW(child, cls, 8) == 0 || ::lstrcmpiW(cls, L"Edit") != 0 || ::IsWindowVisible(child) == FALSE)
			return TRUE;
		EditWindow one;
		one.hwnd = child;
		if (::GetWindowRect(child, &one.rect) != FALSE)
			reinterpret_cast<std::vector<EditWindow>*>(param)->push_back(one);
		return TRUE;
	}

	BOOL CALLBACK CollectEditTop(HWND top, LPARAM param)
	{
		::EnumChildWindows(top, CollectEditChild, param);
		return TRUE;
	}

	/** The one Edit standing in the box - nil when none does, or more than one. MAIN THREAD (it lists this thread's windows). */
	HWND EditWindowIn(int32 x1, int32 y1, int32 x2, int32 y2)
	{
		const ULONGLONG now = ::GetTickCount64();
		if (gEditWindowsAt == 0 || now - gEditWindowsAt > 300)
		{
			gEditWindows.clear();
			::EnumThreadWindows(::GetCurrentThreadId(), CollectEditTop, reinterpret_cast<LPARAM>(&gEditWindows));
			gEditWindowsAt = now;
		}
		HWND found = nil;
		int matches = 0;
		for (size_t i = 0; i < gEditWindows.size(); ++i)
		{
			const RECT& r = gEditWindows[i].rect;
			const bool inside = r.left >= x1 - 1 && r.top >= y1 - 1 && r.right <= x2 + 1 && r.bottom <= y2 + 1;
			if (inside && (r.right - r.left) >= (x2 - x1) - 14)
			{
				found = gEditWindows[i].hwnd;
				++matches;
			}
		}
		return (matches == 1) ? found : nil;
	}

	/** A row's state, with the mark of a visible widget a press at its centre would not reach. Only a widget with a box:
		a container laid out 0 x 0 at its parent's edge is nothing to press. And an entry field's own Windows Edit, as
		edit=0x... (win32_controls' handle). */
	std::string StateWithReach(IControlView* view, bool visible)
	{
		std::string state = StateOf(view);
		int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		if (!visible || !ScreenRectOf(view, x1, y1, x2, y2) || x2 <= x1 || y2 <= y1)
			return state;
		InterfacePtr<IControlView> outside(QueryParentNotHolding(view, (x1 + x2) / 2, (y1 + y2) / 2));
		if (outside != nil)
			state += std::string(state.empty() ? "" : " ") + kOutsideParentMark;
		InterfacePtr<ITextControlData> text(view, UseDefaultIID());
		if (text != nil)
		{
			const HWND edit = EditWindowIn(x1, y1, x2, y2);
			if (edit != nil)
			{
				std::ostringstream handle;
				handle << "edit=0x" << std::hex << reinterpret_cast<uintptr_t>(edit);
				state += std::string(state.empty() ? "" : " ") + handle.str();
			}
		}
		return state;
	}

	/** One row of the tree listing - the walk below and the one-widget reading (FindWidgetRows) print the same
		columns, so a row read alone can be compared with one read in the whole listing. (Split out of WalkWidget
		on 2026-10-03, when the second caller came.) */
	std::string RowOf(IControlView* view, int32 depth, const Anchor& anchor,
					  const std::string& label, const std::string& state, bool visible, const std::string& tip = std::string())
	{
		int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		ScreenRectOf(view, x1, y1, x2, y2);

		std::ostringstream row;
		row << depth
			<< "\t" << Hex(view->GetWidgetID().Get())
			// THE BOSS CLASS, WHICH IS WHAT action='boss' TAKES. Without this column that tool
			// has no way in: a WidgetID names a widget, but the interfaces belong to its CLASS.
			<< "\t" << Hex(::GetClass(view).Get())
			<< "\t" << x1 << "," << y1 << "," << x2 << "," << y2
			<< "\t" << ((x1 + x2) / 2) << "," << ((y1 + y2) / 2);

		// THE SAME CENTRE, MEASURED FROM THE PANEL'S WINDOW - see Anchor. Printed as a dash rather
		// than as 0,0 when there is no window to measure from: a zero is a coordinate, and a caller
		// who passed it would press the panel's top-left corner and be told it worked.
		if (anchor.have)
			row << "\t" << (((x1 + x2) / 2) - anchor.x) << "," << (((y1 + y2) / 2) - anchor.y);
		else
			row << "\t-";

		row << "\t" << (visible ? 1 : 0)
			// BOTH ENABLE ANSWERS. GetEnableState is what this widget was set to; IsEnabled
			// accounts for its parents. A greyed-out button that is enabled in itself is greyed BY
			// SOMETHING ELSE, and that is a different thing to go and look at.
			<< "\t" << (view->GetEnableState() ? 1 : 0) << "/" << (view->IsEnabled() ? 1 : 0)
			<< "\t" << state
			<< "\t" << label;
		// After the label, and only when there is one: tests read a row's columns by their place, and the label as the last.
		if (!tip.empty())
			row << "\t" << tip;
		row << "\r\n";
		return row.str();
	}

	/** A line of the listing marked with the tree row it is in - "\trow=N" after every other column (2026-11-18, order=drawn:
		IKIDMCPTreeControl::BuiltRows). Only with order=drawn: a regression reads the columns of the default answer by
		their place. */
	void WithRow(std::string& line, int32 row)
	{
		std::ostringstream mark;
		mark << "\trow=" << row;
		const bool crlf = line.size() >= 2 && line.compare(line.size() - 2, 2, "\r\n") == 0;
		line.insert(crlf ? line.size() - 2 : line.size(), mark.str());
	}

	/** The row a widget is in: its own, when it is one of a tree's built rows, else the one it was walked down from (0 =
		none). For order=drawn. */
	int32 RowOfWidget(IControlView* view, const std::map<IControlView*, int32>* rowOf, int32 inRow)
	{
		if (rowOf == nil)
			return 0;
		const std::map<IControlView*, int32>::const_iterator at = rowOf->find(view);
		return (at != rowOf->end()) ? at->second : inRow;
	}

	/** The order to walk a panel's children in: as held, except that the places a tree's built rows hold are given to
		those rows sorted by their row - the order the tree draws them, top to bottom (order=drawn, 2026-11-18). Every
		other child keeps its place. */
	std::vector<int32> ChildOrder(IPanelControlData* panel, const std::map<IControlView*, int32>* rowOf)
	{
		const int32 kids = panel->Length();
		std::vector<int32> order(static_cast<size_t>(kids > 0 ? kids : 0));
		for (int32 i = 0; i < kids; ++i)
			order[i] = i;
		if (rowOf == nil)
			return order;
		std::vector<int32> places;
		std::vector<std::pair<int32, int32> > rows;		// (row, child)
		for (int32 i = 0; i < kids; ++i)
		{
			const std::map<IControlView*, int32>::const_iterator at = rowOf->find(panel->GetWidget(i));
			if (at == rowOf->end())
				continue;
			places.push_back(i);
			rows.push_back(std::make_pair(at->second, i));
		}
		std::sort(rows.begin(), rows.end());
		for (size_t p = 0; p < places.size(); ++p)
			order[places[p]] = rows[p].second;
		return order;
	}

	/** Depth-first through a panel's children, which is the order they sit in on screen.

		WHAT IS PRINTED BY DEFAULT IS WHAT CAN BE PRESSED OR CHECKED. A container with no label and
		no state is neither something to click nor something to verify, and a panel holds hundreds
		of them. THE CHILDREN ARE WALKED EITHER WAY - a bare container is exactly what holds the
		interesting widgets, so skipping its subtree would lose them.
		(This description stood above Anchor, two definitions away, until 2026-10-12.)
	*/
	void WalkWidget(IControlView* view, int32 depth, bool all, int32& budget, int32& skipped,
					std::vector<std::string>& pending, std::ostringstream& out,
					const Anchor& anchor,
					std::vector<std::string>& hiddenContainers, bool insideHidden,
					const std::map<IControlView*, std::string>* rowNames = nil,
					const std::map<IControlView*, int32>* rowOf = nil, int32 inRow = 0)
	{
		if (view == nil || budget <= 0)
			return;
		// (order=drawn, 2026-11-18: the tree row this widget is in - nil rowOf = as held, every line as it always read)
		const int32 row = RowOfWidget(view, rowOf, inRow);

		std::string label = LabelOf(view);
		// A BOOK PANEL'S ROW (2026-10-07): the chapter at its place in the book - the panel draws the name itself, so
		//  nothing above can read it (IKIDMCPTreeControl::BookPanelRowNames says how the place is found).
		if (label.empty() && rowNames != nil)
		{
			const std::map<IControlView*, std::string>::const_iterator named = rowNames->find(view);
			if (named != rowNames->end())
				label = named->second;
		}
		const bool visible = view->IsVisible() ? true : false;
		const std::string state = StateWithReach(view, visible);
		const std::string tip = (visible && label.empty()) ? TipOf(view) : std::string();
		std::string line = RowOf(view, depth, anchor, label, state, visible, tip);
		if (row > 0)
			WithRow(line, row);

		const size_t mark = pending.size();

		if (all || (visible && (!label.empty() || !state.empty() || !tip.empty())))
		{
			// PRINT THE ANCESTORS THIS LINE HANGS FROM. Measured on the toolbox 2026-08-26: the
			// first line printed was at DEPTH 4 and nothing above it had been printed, so the
			// number 4 named a parent chain the reader could not see. A depth column with no
			// ancestors is worse than no depth column, because it looks like structure.
			for (size_t i = 0; i < pending.size() && budget > 0; ++i)
			{
				--budget;
				--skipped;			// it was counted as left out; it is not being left out
				out << pending[i];
			}
			pending.clear();

			--budget;
			out << line;
		}
		else
		{
			// Held, not dropped: a bare container is exactly what holds the interesting widgets,
			// and it becomes worth printing the moment one of its descendants is.
			++skipped;
			pending.push_back(line);
		}

		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel != nil)
		{
			const int32 kids = panel->Length();

			// A HIDDEN CONTAINER TAKES ITS WHOLE SUBTREE OUT OF THE LISTING, AND SAYING SO IS
			//   WORTH A LINE (2026-09-08, found while testing another plug-in through this tool).
			//   A panel with a collapsible section - another plug-in's "Story Edits", the Links panel's "Link
			//   Info" - answers `vis=0` on the section itself when it is folded, and **the rows
			//   inside it do not exist as widgets at all** (a tree builds its row widgets when it
			//   is shown). So the listing is not merely shorter: the thing the caller came to read
			//   is absent, and the only clue was `skipped: 10`, a number that also counts every
			//   unlabelled container. Measured: reading another plug-in's list while its section was folded
			//   looked exactly like reading an empty list.
			//   => NAMED, so the caller knows to press it open (click_widget on its toggle) rather
			//     than concluding there is nothing there.
			//   **ONLY THE OUTERMOST ONE.** Everything below a hidden container is hidden too, and
			//     listing all of them would bury the one the reader can actually act on.
			if (!visible && !insideHidden && kids > 0)
				hiddenContainers.push_back(Hex(view->GetWidgetID().Get()));

			const std::vector<int32> order = ChildOrder(panel, rowOf);
			for (int32 i = 0; i < kids; ++i)
				WalkWidget(panel->GetWidget(order[i]), depth + 1, all, budget, skipped, pending, out, anchor,
						   hiddenContainers, insideHidden || !visible, rowNames, rowOf, row);
		}

		// Nothing under here earned this widget a line, so take it back off the shelf. (If a
		// descendant DID flush, pending is at or below the mark already and this does nothing.)
		if (pending.size() > mark)
			pending.resize(mark);
	}

	/** A drop-down's entries, one line each under its row (2026-10-08): "  entry <i>: <as stored>", and " = <as
		shown>" after it when Translate() makes something else of it. Why: the row's state column names the chosen
		entry only, so what a drop-down OFFERS - Find/Change's Query menu, the queries another plug-in must find by name in it - could
		not be read at all; and an entry can be stored as a key the menu shows translated ("[Custom]" read as
		"[Custom]"), which is exactly what finding one by name depends on. Only for a widget named by the caller (the
		widget argument): a whole listing would grow a line per entry of every menu on the panel. */
	void DropDownEntries(IControlView* view, std::ostringstream& out)
	{
		InterfacePtr<IDropDownListController> drop(view, UseDefaultIID());
		InterfacePtr<IStringListControlData> list(view, UseDefaultIID());
		if (drop == nil || list == nil)
			return;
		const int32 count = list->Length();
		const int32 kMaxEntries = 200;
		for (int32 i = 0; i < count && i < kMaxEntries; ++i)
		{
			const PMString stored = list->GetString(i);
			PMString shown = stored;
			shown.Translate();
			out << "  entry " << i << ": " << VisibleUtf8(stored);
			if (shown != stored)
				out << " = " << VisibleUtf8(shown);
			if (!list->IsEnabled(i))
				out << "  (disabled)";
			out << "\r\n";
		}
		if (count > kMaxEntries)
			out << "  (" << (count - kMaxEntries) << " more entries not listed)\r\n";
	}

	/** The rows of one WidgetID under view (2026-10-03, the widget argument): every widget carrying it, visible or
		not, at its real depth - a tree's rows share one ID, so more than one can come back, in walk order.
		WHY: reading one control (another plug-in's message area, a status label) took the whole panel and a search through it,
		 on every check of a live test. Hidden ones too, because the caller named the widget: whether it is shown
		 is part of the answer (the vis column), not a reason to leave it out.
		(This description stood above DropDownEntries until 2026-10-12.) */
	void FindWidgetRows(IControlView* view, int32 depth, const WidgetID& wanted, const Anchor& anchor,
						std::ostringstream& out, int32& found,
						const std::map<IControlView*, int32>* rowOf = nil, int32 inRow = 0,
						std::vector<std::pair<int32, std::string> >* collected = nil)
	{
		if (view == nil || found >= kMaxRows)
			return;
		// (order=drawn, 2026-11-18: each line found marked with its tree row, and collected to be put in that order)
		const int32 row = RowOfWidget(view, rowOf, inRow);
		if (view->GetWidgetID() == wanted)
		{
			const bool visible = view->IsVisible() ? true : false;
			const std::string label = LabelOf(view);
			std::string line = RowOf(view, depth, anchor, label, StateWithReach(view, visible), visible, (visible && label.empty()) ? TipOf(view) : std::string());
			if (row > 0)
				WithRow(line, row);
			std::ostringstream entries;
			DropDownEntries(view, entries);
			if (collected != nil)
				collected->push_back(std::make_pair(row, line + entries.str()));
			else
				out << line << entries.str();
			++found;
		}
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel == nil)
			return;
		for (int32 i = 0; i < panel->Length(); ++i)
			FindWidgetRows(panel->GetWidget(i), depth + 1, wanted, anchor, out, found, rowOf, row, collected);
	}
}

namespace
{
	/** Is any part of this window on a monitor? VISIBLE IS NOT ON SCREEN: InDesign keeps "Insert MathML"
		(Insert MathML) visible at (4000,4000) from startup on (measured 2026-10-05, a 1366x768 screen). */
	bool OnAnyScreen(HWND hwnd)
	{
		return hwnd != nil && ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL) != nil;
	}

	/** The dialog a person can see in front: of the application's windows (IWindowList) that are dialogs with
		a panel of widgets, visible and on a screen, the one highest in the Win32 z-order - nil when none is.
		WHY (2026-10-05): the dialog manager's front dialog was the parked "Insert MathML" as soon as Find/Change
		 closed, so a listing read a window nobody sees. IDialogMgr hands back that one only and lists no others;
		 the window list holds every window, and the z-order says which of them is in front. */
	IWindow* OnScreenDialogWindow(IApplication* app)
	{
		InterfacePtr<IWindowList> windows(app, IID_IWINDOWLIST);
		if (windows == nil)
			return nil;
		std::vector<std::pair<HWND, IWindow*> > candidates;
		const int32 count = windows->WindowCount();
		for (int32 i = 0; i < count; ++i)
		{
			IWindow* win = windows->GetNthWindow(i);		// borrowed - no Query in the name
			if (win == nil)
				continue;
			InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(win), UseDefaultIID());
			if (dialog == nil || dialog->GetDialogPanel() == nil)
				continue;
			const HWND hwnd = static_cast<HWND>(win->GetSysWindow());
			if (hwnd != nil && ::IsWindowVisible(hwnd) != FALSE && OnAnyScreen(hwnd))
				candidates.push_back(std::make_pair(hwnd, win));
		}
		for (HWND h = ::GetTopWindow(nil); h != nil && !candidates.empty(); h = ::GetWindow(h, GW_HWNDNEXT))
			for (size_t k = 0; k < candidates.size(); ++k)
				if (candidates[k].first == h)
					return candidates[k].second;
		return nil;
	}

	/** THE DIALOG IN FRONT - what Tree's dialog branch reads and SwitchTab switches, asked in this one place so
		the two cannot mean different windows. The dialog manager's front dialog, unless it is parked off every
		screen: then the on-screen one highest in front (OnScreenDialogWindow), or nil. outParked = a sentence
		naming the parked one, empty when the front dialog was on a screen. A borrowed pointer, like the
		dialog manager's own. */
	IWindow* FrontDialogWindow(IApplication* app, IDialogMgr* dialogMgr, std::string& outParked, const KIDMCPWin32Kit& w32)
	{
		outParked.clear();
		IWindow* window = (dialogMgr != nil) ? dialogMgr->GetFrontmostDialogWindow() : nil;
		if (window != nil && !OnAnyScreen(static_cast<HWND>(window->GetSysWindow())))
		{
			const HWND parkedHwnd = static_cast<HWND>(window->GetSysWindow());
			outParked = "the dialog manager's front dialog, " + HwndHex(parkedHwnd) + " \"" + w32.fTextOf(parkedHwnd)
				+ "\", is parked off every screen (InDesign keeps some dialogs there, built and hidden from view) "
				  "- it is not read";
			window = OnScreenDialogWindow(app);
		}
		return window;
	}

	/** THE DIALOG A CALLER NAMED (2026-10-08, proposal C - KIDMCPUiRead.h, Tree's dialogHwnd / dialogTitle): by its
		handle, or by its title as Win32TextOf reads it - the text capture target='list' prints as title=. Every dialog
		of the application's window list that has a panel of widgets is a candidate, shown or not, on a screen or not:
		a caller who names one has seen it listed, and choosing for them which of the listed ones count would be a
		second, hidden rule. A title matches exactly; failing that, a title that HOLDS the text matches when exactly
		one does (two would be a guess, and a guess here reads the wrong dialog). nil when none matches - outWhy then
		says so and lists every dialog that is standing, handle and title, which is what the caller needs to name one.
		Borrowed, as GetNthWindow's pointers are. */
	IWindow* NamedDialogWindow(IApplication* app, const std::string& hwndText, const std::string& title,
							   std::string& outWhy, const KIDMCPWin32Kit& w32)
	{
		outWhy.clear();
		InterfacePtr<IWindowList> windows(app, IID_IWINDOWLIST);
		if (windows == nil)
		{
			outWhy = "the application has no window list to look the dialog up in";
			return nil;
		}
		const unsigned __int64 wanted = hwndText.empty() ? 0 : ::_strtoui64(hwndText.c_str(), nil, 0);
		if (!hwndText.empty() && wanted == 0)
		{
			outWhy = "not a window handle: " + hwndText + " (capture target='list' prints them as hwnd=0x...)";
			return nil;
		}

		IWindow* exact = nil;
		std::vector<IWindow*> holding;
		std::ostringstream listing;
		const int32 count = windows->WindowCount();
		for (int32 i = 0; i < count; ++i)
		{
			IWindow* win = windows->GetNthWindow(i);		// borrowed - no Query in the name
			if (win == nil)
				continue;
			InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(win), UseDefaultIID());
			if (dialog == nil || dialog->GetDialogPanel() == nil)
				continue;
			const HWND hwnd = static_cast<HWND>(win->GetSysWindow());
			const std::string text = (hwnd != nil) ? w32.fTextOf(hwnd) : std::string();
			const bool shown = (hwnd != nil && ::IsWindowVisible(hwnd) != FALSE);
			listing << "\r\n  " << HwndHex(hwnd) << " \"" << text << "\" "
					<< (!shown ? "(hidden)" : OnAnyScreen(hwnd) ? "(on screen)" : "(parked off every screen)");
			if (wanted != 0)
			{
				if (reinterpret_cast<unsigned __int64>(hwnd) == wanted)
					return win;
				continue;
			}
			if (text == title)
			{
				if (exact == nil)
					exact = win;
			}
			else if (text.find(title) != std::string::npos)
				holding.push_back(win);
		}
		if (exact != nil)
			return exact;
		if (wanted == 0 && holding.size() == 1)
			return holding[0];

		std::ostringstream why;
		why << "no dialog of this application is "
			<< (wanted != 0 ? ("the window " + hwndText) : ("titled \"" + title + "\""))
			<< (holding.size() > 1 ? " - several titles hold that text, so name one of them exactly" : "")
			<< ". The dialogs standing now (handle, title):"
			<< (listing.str().empty() ? std::string(" none") : listing.str())
			<< "\r\n(A dialog the OPERATING SYSTEM built - a file box, a message box - is not one of InDesign's and is "
			   "not among them: list_modal_dialogs counts those, and target='dialog' with neither hwnd nor title "
			   "reads the one in front.)";
		outWhy = why.str();
		return nil;
	}

	/** Where a tree's selected rows are, in one phrase - "row 4 - on screen; 2 under the closed row 2"
		(IKIDMCPTreeControl::TreeSelection's three answers; Tree's line per tree). Twelve rows are named at most. */
	std::string SelectionPlaces(const std::vector<int32>& rows, int32 built, const std::vector<int32>& underClosed)
	{
		std::ostringstream o;
		if (!rows.empty())
		{
			o << (rows.size() == 1 ? "row " : "rows ");
			const size_t named = (std::min)(rows.size(), static_cast<size_t>(12));
			for (size_t i = 0; i < named; ++i)
				o << (i > 0 ? ", " : "") << rows[i];
			if (named < rows.size())
				o << ", ... (" << rows.size() << " in all)";
			const int32 out = static_cast<int32>(rows.size()) - built;
			if (out <= 0)
				o << " - on screen";
			else
				o << " - " << out << " of them scrolled out of view";
		}
		// The hidden ones, counted by the closed row they are under (underClosed is ascending, so each row's are together).
		for (size_t i = 0; i < underClosed.size(); )
		{
			size_t j = i;
			while (j < underClosed.size() && underClosed[j] == underClosed[i])
				++j;
			o << (o.tellp() > 0 ? "; " : "") << (j - i);
			if (underClosed[i] > 0)
				o << " under the closed row " << underClosed[i];
			else
				o << " under a closed row past the rows counted";
			i = j;
		}
		return o.str();
	}

	/** A Select the tree's controller did not take, in words (Tree's select line - IKIDMCPTreeControl::SelectTreeRows). */
	const char* SelectRefusal(int32 code)
	{
		switch (code)
		{
		case -3:												return "the tree allows no selection";
		case ITreeViewController::eNoSelectionAllowed:			return "the tree does not let this row be selected";
		case ITreeViewController::eSingleItemAlreadySelected:	return "the tree takes one row only";
		case ITreeViewController::eSingleParentOnly:			return "the tree takes rows of one parent only";
		case ITreeViewController::eDiscontiguousNotAllowed:		return "the tree takes a contiguous run of rows only";
		case ITreeViewController::eCantSelectHiddenRootNode:	return "the hidden root cannot be selected";
		default:												return "refused";
		}
	}
}	// anonymous namespace

namespace
{
	/** Every label a person can see under view, in widget order - a hidden widget's whole subtree is passed over (an unshown
		tab's panel is hidden, and nothing on it is on screen). For FindChangeDialog's @label lines, which the worker compares
		before and after a press: what APPEARED is what the press did to the dialog ("(Overset Text)" beside Find
		what, 2026-10-17). */
	void VisibleLabels(IControlView* view, std::vector<std::string>& out, int32 depth)
	{
		if (view == nil || depth > 40 || out.size() >= 400 || !view->IsVisible())
			return;
		const std::string label = LabelOf(view);
		if (!label.empty())
			out.push_back(label);
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel == nil)
			return;
		for (int32 i = 0; i < panel->Length(); ++i)
			VisibleLabels(panel->GetWidget(i), out, depth + 1);
	}

	/** Every widget with this id that a person can see under view, in widget order - a hidden widget's whole subtree is
		passed over, as VisibleLabels passes it (2026-10-25, proposal B1: IPanelControlData::FindWidget gives the FIRST of
		the same id, and on Find/Change that is a hidden tab's - Find Next is six widgets, one per tab, and the one found
		was the Text tab's, greyed, while the Object tab's in front was live). */
	void VisibleById(IControlView* view, const WidgetID& id, std::vector<IControlView*>& out, int32 depth)
	{
		if (view == nil || depth > 40 || out.size() >= 50 || !view->IsVisible())
			return;
		if (view->GetWidgetID() == id)
			out.push_back(view);
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel == nil)
			return;
		for (int32 i = 0; i < panel->Length(); ++i)
			VisibleById(panel->GetWidget(i), id, out, depth + 1);
	}

	/** The button a dialog's Return presses: the one visible widget with its id (VisibleById - one per tab is common), or failing that the first FindWidget meets
		(a hidden dialog's widgets may not say they are visible). nil when it has none, or several. */
	IControlView* DefaultButtonView(IDialog* dialog, IControlView* panelView)
	{
		const WidgetID id = dialog->GetDefaultButton();
		if (id == kInvalidWidgetID)
			return nil;
		std::vector<IControlView*> found;
		VisibleById(panelView, id, found, 0);
		if (found.size() == 1)
			return found[0];
		if (!found.empty())
			return nil;
		InterfacePtr<IPanelControlData> panel(panelView, UseDefaultIID());
		return (panel != nil) ? panel->FindWidget(id) : nil;
	}

	/** The first visible widget of a class under a view, top down. */
	IControlView* FirstVisibleOfClass(IControlView* view, const ClassID& cls, int32 depth)
	{
		if (view == nil || depth > 40 || !view->IsVisible())
			return nil;
		if (::GetClass(view) == cls)
			return view;
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		if (panel == nil)
			return nil;
		for (int32 i = 0; i < panel->Length(); ++i)
		{
			IControlView* const hit = FirstVisibleOfClass(panel->GetWidget(i), cls, depth + 1);
			if (hit != nil)
				return hit;
		}
		return nil;
	}

	/** One line for a dialog's listing: what Return and Escape press (2026-10-31, another plug-in's 10-28: Return on the missing-fonts window was "Replace Font...", not what closes
		it, and that could only be read off the picture). Return is the dialog manager's own answer; Escape is the dialog's cancel button, a kCancelButtonWidgetBoss. */
	std::string DialogKeysLine(IDialog* dialog, IControlView* panelView)
	{
		std::ostringstream o;
		IControlView* const enter = (dialog != nil) ? DefaultButtonView(dialog, panelView) : nil;
		o << "Return presses ";
		if (enter != nil)
			o << "\"" << LabelOf(enter) << "\" (" << Hex(enter->GetWidgetID().Get()) << ")";
		else
			o << "nothing it can name";
		IControlView* const cancel = FirstVisibleOfClass(panelView, kCancelButtonWidgetBoss, 0);
		o << ". Escape presses ";
		if (cancel != nil)
			o << "\"" << LabelOf(cancel) << "\" (" << Hex(cancel->GetWidgetID().Get()) << ")";
		else
			o << "no button of its own";
		o << ".\r\n";
		return o.str();
	}

	/** A tab's caption as the strip shows it, without the blanks InDesign pads some with ("Color " on Find/Change). */
	std::string TrimmedCaption(std::string caption)
	{
		while (!caption.empty() && caption[caption.size() - 1] == ' ')
			caption.erase(caption.size() - 1);
		return caption;
	}
}

/** InDesign's user interface, read for the model half (IKIDMCPUiReader.h says why here). Added to kSessionBoss by
	KIDMCPUI.fr. */
class KIDMCPUIUiReader : public CPMUnknown<IKIDMCPUiReader>
{
public:
	KIDMCPUIUiReader(IPMUnknown* boss) : CPMUnknown<IKIDMCPUiReader>(boss) {}
	virtual ~KIDMCPUIUiReader() {}

	virtual bool Panels(std::string& out, bool all, uint32 only);
	virtual bool ShownPanels(std::map<uint32, std::string>& out);
	virtual bool Tree(const std::string& target, bool all, const std::string& expand, const std::string& widget,
					  std::string& out, const std::string& dialogHwnd, const std::string& dialogTitle, int32 scrollTo,
					  const std::vector<int32>* selectRows, const std::string& selectIn, const std::string& find,
					  bool drawnOrder, const KIDMCPWin32Kit& w32);
	virtual bool PanelWindow(const std::string& target, std::string& handle, std::string& why);
	virtual bool Canvas(std::string& out);
	virtual bool KeyFocus(std::string& out, const KIDMCPWin32Kit& w32);
	virtual bool SwitchTab(const std::string& label, std::string& out, const KIDMCPWin32Kit& w32);
	virtual bool FindChangeDialog(uint32 button, uint32 tabPanel, std::string& out);
	virtual bool FrontLayoutView(IDataBase*& db, UID& spread, std::string& docName, std::string& why);
	virtual bool FrontViewToScreen(const PMRect& pasteboard, PMRect& screen, PMRect& viewOnScreen);
	virtual bool RedrawFrontView();
	virtual UID ActiveViewSpread();
	virtual bool VisibleWidget(const std::string& target, uint32 widget, int32& left, int32& top, int32& right,
							   int32& bottom, uint32& classID, std::string& label, std::string& why,
							   const KIDMCPWin32Kit& w32);
	virtual bool MeasureText(const std::string& text, const std::string& font, std::string& out);
	virtual bool FrontDialogHandle(std::string& handle, std::string& why, const KIDMCPWin32Kit& w32);
	virtual bool DialogDefault(const std::string& dialogHwnd, bool press, std::string& out, const KIDMCPWin32Kit& w32);
	virtual bool DropDownList(const std::string& target, uint32 widget, int32& selected, std::vector<std::string>& entries,
							  std::vector<int32>& disabled, std::string& why, const KIDMCPWin32Kit& w32);
	virtual bool OutsideParent(const std::string& target, uint32 widget, std::string& out, const KIDMCPWin32Kit& w32);
	virtual bool PressWatchBegin(const std::string& target, uint32 widget, const KIDMCPWin32Kit& w32);
	virtual void PressWatchEnd(const std::string& target, uint32 widget, std::string& heard, const KIDMCPWin32Kit& w32);
	virtual bool WhatIsAt(int32 x, int32 y, std::string& out, const KIDMCPWin32Kit& w32);
	virtual bool SetWidgetText(const std::string& target, uint32 widget, const std::string& utf8, std::string& out,
							   const KIDMCPWin32Kit& w32);
	virtual bool FrontBookFile(IDFile& outFile);
	virtual bool BookSelection(const IDFile& bookFile, std::vector<UID>& outContents, int32& outTotal);
	virtual bool PanelPlacement(IPMUnknown* panelScript, std::string& outPlace, bool& outIcons, bool& outClosed);
	virtual bool PointOnLayout(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem);
	virtual void PanelsNamed(const std::string& name, std::vector<uint32>& outWidgetIDs, std::vector<std::string>& outShown);
	virtual bool ViewLocation(IPMUnknown* layoutWindowScript, bool centre, PMPoint& out);
	virtual bool ScrollView(IPMUnknown* layoutWindowScript, bool centre, const PMPoint& to, PMPoint& outEnded);
	virtual bool ItemAt(IPMUnknown* layoutWindowScript, const PMPoint& where, bool locked, IDataBase*& outDb, UID& outItem);
	virtual bool ActionShortcuts(int32 actionID, std::vector<std::string>& outContexts, std::vector<std::string>& outKeys);
	virtual bool ChangeShortcut(int32 actionID, bool add, const std::string& keys, const std::string& context, std::string& outSpelled,
								bool& outSaved, std::string& why);
	virtual bool ActionForShortcut(const std::string& keys, const std::string& context, int32& outActionID, std::string& outSpelled,
								   std::string& why);
	virtual void ShortcutContexts(std::vector<std::string>& outNames, std::vector<std::string>& outShown);
	virtual void AllShortcuts(std::vector<int32>& outActions, std::vector<std::string>& outAreas, std::vector<std::string>& outNames,
							  std::vector<std::string>& outContexts, std::vector<std::string>& outKeys);
	virtual bool ShortcutSets(std::vector<std::string>& outNames, std::vector<int32>& outFlags, std::string& why);
	virtual bool NewShortcutSet(const std::string& name, const std::string& basedOn, std::string& why);
	virtual bool DeleteShortcutSet(const std::string& name, std::string& why);
	virtual bool SplitView(IPMUnknown* layoutWindowScript, int32 set, bool& outSplit);
	virtual IPMUnknown* QueryLayoutWindowInOrder(IDataBase* db, int32 n, int32& outCount);
	virtual bool PagesPanelSelection(IDataBase* db, std::vector<UID>& outPages);
	virtual bool TransformReferencePosition(IDataBase* db, int32& outPosition);
	virtual void StopScriptKeys(std::vector<std::pair<uint32, uint32> >& outKeys, std::vector<std::string>& outSpelled);
	virtual bool LinksPanelSelection(IDataBase* db, std::vector<UID>& outLinks);
	virtual bool SelectLinksInPanel(IDataBase* db, const std::vector<UID>& links, std::string& why);
	virtual bool SendSelection(std::string& why);
	virtual bool PointOnLayoutCovered(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem);
	virtual bool PathPointSelection(IDataBase*& outDb, std::vector<UID>& outItems, std::vector<int32>& outPaths, std::vector<int32>& outPoints,
		std::string& why);
	virtual bool SelectPathPoints(IDataBase* db, const std::vector<UID>& items, const std::vector<int32>& paths, const std::vector<int32>& points,
		int32 mode, std::string& why);
	virtual bool LooksWrong(const std::string& target, const unsigned char* bgrx, int32 width, int32 height, int32 screenLeft,
		int32 screenTop, std::string& out, int32& checked, const KIDMCPWin32Kit& w32);
	virtual bool SetPanelIconic(IPMUnknown* panelScript, bool iconic, std::string& why);
	virtual bool BringBookToFront(const IDFile& bookFile, std::string& why);
	virtual bool SelectBookContents(const IDFile& bookFile, const std::vector<UID>& contents, std::string& why);
	virtual bool SelectPagesInPanel(IDataBase* db, const std::vector<UID>& pages, std::string& why);
	virtual void* ScriptRequestBegins(bool showAlerts, bool showDialogs);
	virtual void ScriptRequestDone(void* begun);
	virtual int32 HoldLayoutViews(bool hold);
	virtual bool FrontWindowsSplit(std::string& out);
	virtual bool FrontViewPlace(std::string& handle, int32& left, int32& top, int32& right, int32& bottom, std::string& why);
	virtual uint32 PanelWidgetOfScript(IPMUnknown* panelScript);
	virtual bool AppWindow(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why);
	virtual bool SetAppWindowBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why);
	virtual bool SetAppWindowState(int32 state, std::string& why);
	virtual void RecentActions(std::vector<KIDMCPRecentAction>& out);
	virtual bool RepeatRecentAction(int32 number, std::string& why);
	virtual bool WatchActions(bool on, std::string& why);
	virtual void ShowImportProblems(const std::string& text);
	virtual bool ActivateDocument(IDataBase* db, std::string& why);

private:
	/** PointOnLayout's reading; `covered` - a pretend pointer's - skips the question of whose window is in front. */
	bool PointOnLayoutAsked(int32 x, int32 y, bool covered, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem);
};

CREATE_PMINTERFACE(KIDMCPUIUiReader, kKIDMCPUIUiReaderImpl)


bool KIDMCPUIUiReader::KeyFocus(std::string& out, const KIDMCPWin32Kit& w32)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IKeyBoard> keyBoard(app, UseDefaultIID());
	if (keyBoard == nil)
	{
		out = "the keyboard could not be asked: no IKeyBoard on the application boss.";
		return false;
	}

	// NOT COUNTED - GetKeyFocus hands the holder over without an AddRef (IKeyBoard.h), so it is used inside this
	//  call and nowhere else; everything taken from it below is a counted InterfacePtr.
	IEventHandler* const focus = keyBoard->GetKeyFocus();
	if (focus == nil)
	{
		out = "key focus: NOBODY - no event handler holds the keyboard, so a key press goes to InDesign's own "
			  "shortcuts and to nothing else.\r\n";
		return true;
	}

	IObjectModel* om = ::GetObjectModelInstance();
	const ClassID focusClass = ::GetClass(focus);
	std::ostringstream text;
	text << "key focus: boss " << Hex(focusClass.Get());
	if (om != nil)
		text << Name(om->GetIDName(focusClass));
	text << "\r\n";

	InterfacePtr<IControlView> view(focus, UseDefaultIID());
	if (view == nil)
	{
		text << "  not a widget (no IControlView) - a handler of an editor or a tool, not a control on a panel.\r\n";
		out = text.str();
		return true;
	}

	int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	text << "  widget " << Hex(view->GetWidgetID().Get())
		 << "  label [" << LabelOf(view) << "]  state [" << StateOf(view) << "]"
		 << "  shown=" << (view->IsVisible() ? 1 : 0) << " enabled=" << (view->IsEnabled() ? 1 : 0);
	if (ScreenRectOf(view, x1, y1, x2, y2))
		text << "  screen " << x1 << "," << y1 << " - " << x2 << "," << y2;
	text << "\r\n";

	// WHERE IT SITS: the widgets above it, nearest first, each by WidgetID and boss - a panel's own widget is among
	//  them when the holder is on a panel (inspect_ui panels names those ids). And whether one of them is the front
	//  layout view, which is the place a key goes when it has gone to the document.
	// GUARDED, as Canvas guards it: Utils<>'s arrow is not checked.
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> frontView(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	bool inFrontLayout = (frontView != nil && frontView.get() == view.get());
	text << "  inside (nearest first):";
	InterfacePtr<IControlView> at(view.get(), UseDefaultIID());
	int32 levels = 0;
	while (at != nil && levels < 24)
	{
		InterfacePtr<IWidgetParent> parentOf(at, UseDefaultIID());
		IPMUnknown* const parent = (parentOf != nil) ? parentOf->GetParent() : nil;		// not counted, as above
		InterfacePtr<IControlView> up(parent, UseDefaultIID());
		if (up == nil)
			break;
		text << " " << Hex(up->GetWidgetID().Get()) << "/" << Hex(::GetClass(up).Get());
		if (frontView != nil && up.get() == frontView.get())
			inFrontLayout = true;
		at.reset(up.forget());
		++levels;
	}
	if (levels == 0)
		text << " (nothing - a top-level widget)";
	text << "\r\n";
	text << "  in the front layout view: " << (inFrontLayout ? "YES - keys go to the document" : "no") << "\r\n";

	// WHERE WINDOWS SENDS THE NEXT KEY - NOT ALWAYS THE HOLDER'S WINDOW (2026-10-10, another plug-in's live test). A click on a
	//  dialog's TITLE BAR - Find/Change's - makes that window the system's keyboard window and leaves InDesign's keyboard
	//  where it was: this reading named another plug-in's result list, send_input require_focus passed on it, and the down arrow went
	//  to Find/Change, which handed it to the layout and moved the selected page item (another plug-in's red-obj-arrow-dialog-first).
	//  So the root of ::GetFocus() - this is the main thread, whose focus it is - is set beside the root of the holder's
	//  window: the palette it sits in (PaletteHwnd, the panels listing's own answer), else the window under its centre (a
	//  dialog's control, the layout view - another window lying over it would answer for it there).
	const HWND systemFocus = ::GetFocus();
	const HWND systemRoot = (systemFocus != nil) ? ::GetAncestor(systemFocus, GA_ROOT) : nil;
	HWND holderRoot = nil;
	const char* holderHow = "";
	{
		InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
		InterfacePtr<IControlView> walk(view.get(), UseDefaultIID());
		for (int32 up = 0; walk != nil && panelMgr != nil && up < 24; ++up)
		{
			// Only a registered panel is asked for its palette - the panel manager's own answer for that WidgetID.
			if (panelMgr->GetPanelFromWidgetID(walk->GetWidgetID()) == walk.get())
			{
				const HWND palette = PaletteHwnd(panelMgr, walk);
				if (palette != nil)
				{
					holderRoot = ::GetAncestor(palette, GA_ROOT);
					holderHow = "the palette it sits in";
				}
				break;
			}
			InterfacePtr<IWidgetParent> parentOf(walk, UseDefaultIID());
			IPMUnknown* const parent = (parentOf != nil) ? parentOf->GetParent() : nil;		// not counted, as above
			InterfacePtr<IControlView> up2(parent, UseDefaultIID());
			walk.reset(up2.forget());
		}
		if (holderRoot == nil && ScreenRectOf(view, x1, y1, x2, y2))
		{
			const POINT centre = { (x1 + x2) / 2, (y1 + y2) / 2 };
			const HWND under = ::WindowFromPoint(centre);
			if (under != nil)
			{
				holderRoot = ::GetAncestor(under, GA_ROOT);
				holderHow = "the window under its centre";
			}
		}
	}
	text << "  the system sends keys to: "
		 << (systemRoot != nil ? HwndHex(systemRoot) + " '" + w32.fTextOf(systemRoot) + "' [" + w32.fClassOf(systemRoot) + "]"
							   : std::string("no window of InDesign's - another application has the keyboard")) << "\r\n";
	if (holderRoot != nil)
	{
		DWORD holderPid = 0;
		::GetWindowThreadProcessId(holderRoot, &holderPid);
		text << "  the holder's window (" << holderHow << "): "
			 << (holderPid == ::GetCurrentProcessId() ? HwndHex(holderRoot) + " '" + w32.fTextOf(holderRoot) + "' [" + w32.fClassOf(holderRoot) + "]"
													  : OtherProgramsWindow(holderRoot))
			 << "\r\n";
	}
	else
		text << "  the holder's window: cannot be told (in no palette, and not on screen)\r\n";
	text << "  keys reach the holder: ";
	if (systemRoot == nil)
		text << "NO - InDesign does not have the system's keyboard";
	else if (holderRoot == nil)
		text << "cannot be told";
	else if (holderRoot == systemRoot)
		text << "yes";
	else
		text << "NO - Windows sends them to the system's keyboard window above, not to the holder's";
	text << "\r\n";

	out = text.str();
	return true;
}

bool KIDMCPUIUiReader::Tree(const std::string& target, bool all, const std::string& expand,
						const std::string& widget, std::string& out,
						const std::string& dialogHwnd, const std::string& dialogTitle, int32 scrollTo,
							const std::vector<int32>* selectRows, const std::string& selectIn, const std::string& find,
							bool drawnOrder, const KIDMCPWin32Kit& w32)
{
	IControlView* panelView = nil;
	std::string heading;
	Anchor anchor;					// filled in for a panel; a dialog keeps the screen ruler only

	// (2026-10-19) A DIALOG READ AS WIN32 HAS NO TREE TO SELECT IN: said, and the answer an error, rather than the select
	//  dropped without a word.
	const auto win32Read = [&](bool read) -> bool
	{
		if (read && selectRows != nil)
		{
			out = "select: NOTHING SELECTED - this dialog is read as Win32 controls below, and has no tree view.\r\n" + out;
			return false;
		}
		return read;
	};

	if (target == "dialog")
	{
		// THE DIALOG IS NOT A PANEL AND DOES NOT COME FROM THE PANEL MANAGER. Its root is reached
		// through IDialogMgr instead, which is the whole reason this is a separate branch.
		//
		// GetFrontmostDialogWindow HANDS BACK A BORROWED POINTER - there is no "Query" in the
		// name - so it must not be released. (A test plug-in recorded the same, having found out the hard way.)
		//
		// NO IsModalDialogOpen() GUARD, DELIBERATELY. A test plug-in tests it because a test plug-in only ever wanted
		// modal dialogs. Whether a MODELESS one - Find/Change is the case that matters - comes back
		// from this call is a thing to measure, not to rule out in advance. The answer says which
		// kind was found, so a caller can tell "no dialog" from "a dialog this cannot reach".
		InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
		if (app == nil)
		{
			out = "no application";
			return false;
		}
		InterfacePtr<IDialogMgr> dialogMgr(app, UseDefaultIID());
		if (dialogMgr == nil)
		{
			out = "no dialog manager";
			return false;
		}

		const bool modal = dialogMgr->IsModalDialogOpen() ? true : false;
		// A DIALOG THE CALLER NAMED (2026-10-08, proposal C) is read whatever stands in front of it - and nothing
		//  else is: none of that name is a refusal that lists the ones there are (NamedDialogWindow), never a quiet
		//  fall back to the dialog in front, which would read a different window under the name asked for.
		const bool named = !dialogHwnd.empty() || !dialogTitle.empty();
		// A FRONT DIALOG PARKED OFF EVERY SCREEN IS NOT THE ONE IN FRONT (2026-10-05): InDesign keeps "Insert
		//  MathML" at (4000,4000), and the dialog manager answered it the moment Find/Change closed. The dialog a
		//  person can see is read instead, or none - and the answer names the parked one (FrontDialogWindow).
		std::string parked;
		IWindow* window = nil;
		if (named)
		{
			window = NamedDialogWindow(app, dialogHwnd, dialogTitle, out, w32);
			if (window == nil)
			{
				// (2026-10-22, proposal KFC19-1) A DIALOG THE OPERATING SYSTEM BUILT, NAMED BY ITS HANDLE - a file box, a
				//  message box: not one of InDesign's, so not in its window list, but a window of this process that
				//  list_modal_dialogs names. Read as Win32 - the walk target='dialog' gives the one in front - so with a
				//  plug-in's modeless dialog and an OS box both standing, the OS box is read without having to be in front
				//  (another plug-in's Save Order..., block 19). A title is still looked up among InDesign's dialogs only.
				const HWND osDialog = dialogHwnd.empty() ? nil : w32.fResolve(dialogHwnd);
				std::string osRead;
				if (osDialog != nil && w32.fDialogWalk(osRead, true, osDialog))
				{
					out = osRead;
					return win32Read(true);
				}
				return false;
			}
		}
		else
			window = FrontDialogWindow(app, dialogMgr, parked, w32);
		if (window == nil)
		{
			// BEFORE GIVING UP, TRY WIN32. The dialog manager knowing nothing about a dialog
			// is not evidence that there is no dialog - it is evidence that this one is not
			// InDesign's. See Win32Dialog: the file open and save dialogs are the operating
			// system's, and they are the ones a test is most likely to be stopped by.
			// (2026-10-28) PARKED OR NOT: the parked check used to come first and answer "no dialog on screen" without this
			//  walk - with "Insert MathML" parked from startup, InDesign's own painted revert question stood in front, and
			//  inspect_ui tree target=dialog and answer_modal_dialog label= (which reads through it) both refused it (KIDMCP's
			//  GREEN run of 2026-10-28; the RED run's InDesign, started otherwise, had nothing parked and read it).
			if (w32.fDialogWalk(out, true, nil))
				return win32Read(true);
			if (!parked.empty())
			{
				out = "no dialog on screen: " + parked + ". (list_modal_dialogs counts the modal ones without the "
					  "main thread.)";
				return false;
			}

			out = modal
				? "a modal dialog is open, the dialog manager has no widgets for it, and no window "
				  "of this process looks like a dialog either - which should not happen. Try the "
				  "list_modal_dialogs tool, which counts windows rather than asking anybody."
				: "no dialog is frontmost. A modeless window that is merely on screen may not count "
				  "as frontmost here - bring it forward, or use the list_modal_dialogs tool, which counts "
				  "windows rather than asking the dialog manager.";
			return false;
		}

		// THE SAME DIALOG answer_modal_dialog WOULD PRESS, OR NONE (2026-09-25). The dialog manager
		//  knows only InDesign's dialogs, so with an alert or an OS box standing IN FRONT of one it
		//  hands back the one behind - and a listing of that, followed by a press with no target
		//  (which goes to KIDMCPModals::Frontmost), would read one window and press another. So when
		//  the two disagree, the window in front is the one read, and the answer says what is behind.
		// (A NAMED dialog is not swapped for the window in front: the caller chose it - see above.)
		const HWND windowHwnd = static_cast<HWND>(window->GetSysWindow());
		const HWND frontHwnd  = w32.fFrontmost();
		if (!named && frontHwnd != nil && windowHwnd != nil
				&& ::GetAncestor(frontHwnd, GA_ROOT) != ::GetAncestor(windowHwnd, GA_ROOT))
		{
			std::string front;
			if (w32.fDialogWalk(front, true, frontHwnd))
			{
				std::ostringstream o;
				o << "[i] the window in front (" << HwndHex(frontHwnd) << ") is not the dialog manager's "
					 "front dialog, so it is read as Win32 below - it is the one answer_modal_dialog presses "
					 "when no target is given. The dialog manager's (" << HwndHex(windowHwnd) << ") is behind "
					 "it and is read as widgets once this one is answered.\r\n" << front;
				out = o.str();
				return win32Read(true);
			}
		}

		// static_cast<IPMUnknown*> IS REQUIRED: an IWindow* does not convert to InterfacePtr's
		// parameter on its own (C2665).
		InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(window), UseDefaultIID());
		panelView = (dialog != nil) ? dialog->GetDialogPanel() : nil;
		if (panelView == nil)
		{
			// WIN32 IS STILL AN ANSWER. Before 2026-09-25 these two cases ended with "photograph it";
			//  the Win32 walk at least prints the dialog's text and its size.
			if (w32.fDialogWalk(out, true, nil))
				return win32Read(true);
			out = (dialog == nil)
				? "the frontmost dialog window does not answer IDialog, so it has no widget tree to walk. "
				  "Photograph it with capture instead."
				: "the dialog has no panel of widgets (its contents may be drawn rather than built)";
			return false;
		}

		// THE DIALOG'S WINDOW IS ALREADY IN HAND - GetFrontmostDialogWindow returned it - so the
		// listing can be anchored on exactly the terms a panel's is. Added 2026-09-08; until then
		// this branch printed one line and left every rel column empty.
		std::ostringstream h;
		if (named)
			h << "the dialog named (" << (dialogHwnd.empty() ? ("title \"" + dialogTitle + "\"") : ("hwnd " + dialogHwnd))
			  << ") - \"" << w32.fTextOf(windowHwnd) << "\", read whatever stands in front of it; modal dialog open="
			  << (modal ? 1 : 0) << "\r\n";
		else
			h << "front dialog, modal=" << (modal ? 1 : 0) << "\r\n";
		if (!parked.empty())
			h << "[i] " << parked << "; the dialog on screen highest in front is read instead.\r\n";
		h << AnchorHeading("dialog", static_cast<HWND>(window->GetSysWindow()), anchor);
		h << DialogKeysLine(dialog, panelView);
		// THE TABS, when the dialog has them (2026-10-03) - see DialogTabs. Its captions have no row below.
		{
			int32 current = -1;
			std::vector<std::string> labels;
			const int32 count = DialogTabs(panelView, current, &labels);
			if (count > 0)
			{
				h << "tabs (answer_modal_dialog action='tab' label=<caption or number> switches; * = shown):";
				for (int32 i = 0; i < count; ++i)
					h << " " << i << "=" << labels[i] << (i == current ? "*" : "") << (i + 1 < count ? "," : "");
				h << "\r\n";
			}
		}
		heading = h.str();
	}
	else
	{
		// Accepts what the panels listing prints ("0x1101"), plain decimal too, and click_widget's and capture's word for a panel ("panel:0x1101": refused until 2026-11-01, used for real).
		const uint32 raw = static_cast<uint32>(::strtoul(target.c_str() + (target.compare(0, 6, "panel:") == 0 ? 6 : 0), nil, 0));
		if (raw == 0)
		{
			out = "not a widget id: " + target + " (or the word 'dialog' for the front dialog)";
			return false;
		}

		InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
		if (app == nil)
		{
			out = "no application";
			return false;
		}
		InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
		if (panelMgr == nil)
		{
			out = "no panel manager - IPanelMgr is not reachable from this plug-in half";
			return false;
		}

		const WidgetID widgetID(raw);

		// GetVisiblePanel RATHER THAN GetPanelFromWidgetID, on the panel manager's own instruction:
		// "It is not safe to hand out pointers to panels that are not shown, PanelMgr may purge them
		// and their contents" (IPanelMgr.h:118). Not owned - no "Query" in the name.
		panelView = panelMgr->GetVisiblePanel(widgetID);
		if (panelView == nil)
		{
			// TWO DIFFERENT ANSWERS, BECAUSE THEY CALL FOR DIFFERENT THINGS TO BE DONE.
			if (panelMgr->GetPanelFromWidgetID(widgetID) != nil)
				out = "that panel is registered but is not on screen, so it cannot be walked - and "
					  "nothing in it could be clicked either. panel action=show target=" + target + " brings it "
					  "out (a minimised InDesign, panels hidden as a whole, a column folded into icons, "
					  "a closed panel) and says what it changed; inspect_ui action=panels has a shown "
					  "column. NOTE a panel opened moments ago may not be reported as shown yet - the "
					  "palette layout is not synchronous - so try again in a later call.";
			else
				out = "no panel has widget id " + target;
			return false;
		}

		// THE WINDOW THE WHOLE PANEL IS DRAWN INTO, so every row below can also be given as an
		// offset inside it - see Anchor for why that is worth a column. Failing to find it is not
		// an error here: the screen coordinates are still correct, so the listing goes out with the
		// rel column reading "-" rather than not going out at all.
		const HWND panelHwnd = PaletteHwnd(panelMgr, panelView);
		heading = AnchorHeading("panel", panelHwnd, anchor);
	}

	std::ostringstream text;
	text << heading;

	// (2026-10-19) THE TREE select MEANS, chosen before anything is expanded or selected - a refusal here changes
	//  nothing. One tree under the target, or the one select_in names by its widgetID (the trees' lines print it).
	IControlView* selectTree = nil;
	if (selectRows != nil)
	{
		std::vector<IControlView*> candidates;
		CollectTreeViews(panelView, candidates, 0);
		const uint32 wantId = static_cast<uint32>(::strtoul(selectIn.c_str(), nil, 0));
		std::vector<IControlView*> named;
		for (size_t t = 0; t < candidates.size(); ++t)
			if (selectIn.empty() || candidates[t]->GetWidgetID().Get() == wantId)
				named.push_back(candidates[t]);
		if (named.size() != 1)
		{
			std::ostringstream why;
			why << "select: NOTHING SELECTED - ";
			if (candidates.empty())
				why << "there is no tree view under this target";
			else if (named.empty())
				why << "no tree " << selectIn << " under this target";
			else
				why << named.size() << (selectIn.empty() ? " trees are under this target - select_in names one"
														 : " trees carry this widgetID");
			if (!candidates.empty())
			{
				why << " (the trees here:";
				for (size_t t = 0; t < candidates.size(); ++t)
					why << " " << Hex(candidates[t]->GetWidgetID().Get());
				why << ")";
			}
			why << ". Nothing was expanded, scrolled or selected.";
			out = why.str();
			return false;
		}
		selectTree = named[0];
	}

	// THE EXPANSION HAPPENS BEFORE THE WALK, so the listing is of what was asked for rather
	// than of what happened to be open. Doing it afterwards would report the old shape and leave
	// the panel in the new one - the worst of both.
	// THE WORK ITSELF IS IKIDMCPTreeControl'S (KIDMCPUITree.cpp), and was the UI half's when this reading stood in the
	//  model half (until 2026-10-24): ITreeViewMgr::ExpandNode takes a NodeID whose constructor is in the widget
	//  library, which the model half does not link. Both are in the UI half now; the call is unchanged. Writing
	//  it here compiled cleanly and failed at LINK time, taking the .pln with it - the whole
	//  story is in IKIDMCPTreeControl.h.
	if (!expand.empty())
	{
		InterfacePtr<IKIDMCPTreeControl> trees(GetExecutionContextSession(), UseDefaultIID());
		if (trees == nil)
		{
			// Worth saying rather than silently reading the panel unchanged: a caller who asked to
			// expand and got the old shape would read the answer as "there was nothing to open".
			text << "the UI half could not be reached, so nothing was expanded or collapsed - the "
					"listing below is the panel as it already stood.\r\n";
		}
		else
		{
			// NODES, NOT TREES, SINCE 2026-09-25: every node is opened on its own now (see
			//  IKIDMCPTreeControl.h for why the one-call form left another plug-in's chapters shut), and the
			//  number that says whether the rows below are ALL the rows is how many nodes moved.
			const bool wantOpen = (expand == "all");
			int32 nodes = 0;
			bool  ceiling = false;
			const int32 found = trees->ExpandTrees(panelView, wantOpen, &nodes, &ceiling);
			if (found == 0)
				text << "there is no tree here, so nothing was " << (wantOpen ? "expanded" : "collapsed");
			else
				text << (wantOpen ? "expanded " : "collapsed ") << nodes << " node(s) in " << found
					 << " tree(s) before reading"
					 << (nodes == 0 ? (wantOpen ? " - every node was open already"
												: " - every node was closed already") : "");
			if (ceiling)
				text << " - STOPPED AT THE CEILING OF NODES VISITED, SO SOME ARE STILL "
					 << (wantOpen ? "CLOSED" : "OPEN");
			text << ".\r\n";
		}
	}

	// ROWS SELECTED BY NUMBER (2026-10-19, another plug-in's block 9 live round: nine cases select rows with Ctrl+click, which a
	//  posted click cannot carry) - IKIDMCPTreeControl::SelectTreeRows says how, and that a row's click handler is not run.
	//  After the expansion, so the rows are counted as the trees' lines count them, and before those lines, whose
	//  selected= then says what the tree holds. A row not there, or one the tree refuses, makes the answer an error.
	bool selectFailed = false;
	if (selectTree != nil)
	{
		InterfacePtr<IKIDMCPTreeControl> trees(GetExecutionContextSession(), UseDefaultIID());
		const std::string treeName = "tree " + Hex(selectTree->GetWidgetID().Get());
		std::vector<int32> codes;
		int32 rows = 0;
		if (trees == nil || !trees->SelectTreeRows(selectTree, *selectRows, codes, rows))
		{
			text << "select: NOTHING SELECTED - "
				 << (trees == nil ? std::string("the UI half could not be reached") : treeName + " has no controller")
				 << ".\r\n";
			selectFailed = true;
		}
		else
		{
			std::ostringstream taken, missing, refused;
			int32 nTaken = 0, nMissing = 0, nRefused = 0;
			for (size_t r = 0; r < codes.size(); ++r)
			{
				const int32 row = (*selectRows)[r];
				if (codes[r] == -1)
					missing << (nMissing++ > 0 ? ", " : "") << row;
				else if (codes[r] == ITreeViewController::eSuccess)
					taken << (nTaken++ > 0 ? ", " : "") << row;
				else if (codes[r] != -2)
					refused << (nRefused++ > 0 ? "; " : "") << "row " << row << " (" << SelectRefusal(codes[r]) << ")";
			}
			if (selectRows->empty())
				text << "select: every row of " << treeName << " deselected through its controller (announced).\r\n";
			else if (nMissing > 0)
			{
				text << "select: NOTHING CHANGED - " << (nMissing == 1 ? "row " : "rows ") << missing.str()
					 << (nMissing == 1 ? " is" : " are") << " not there: " << treeName << " has " << rows
					 << " row(s) through its open nodes (expand=all opens the closed ones).\r\n";
				selectFailed = true;
			}
			else if (nTaken == 0)
			{
				text << "select: NOTHING SELECTED in " << treeName << " - " << refused.str()
					 << "; the selection is as it was.\r\n";
				selectFailed = true;
			}
			else
			{
				text << "select: " << (nTaken == 1 ? "row " : "rows ") << taken.str() << " of " << treeName
					 << " selected through its controller, in that order - each Select announced, as each Ctrl+click is; "
						"the rows' own click handlers are not run";
				if (nRefused > 0)
				{
					text << " - REFUSED: " << refused.str();
					selectFailed = true;
				}
				text << ".\r\n";
			}
		}
	}

	// A ROW FOUND BY ITS LABEL (2026-11-14 - KIDMCPUiRead.h, find). A label is on a row's widget and a tree builds widgets
	//  for the rows on screen only, so each tree is looked at as it stands and then stepped through from its first row -
	//  the row asked for brought into view (IKIDMCPTreeControl::TreeRows, the road scroll_to takes), the built widgets
	//  asked for the label - until one carries it. The tree is left there, and the listing below has the row. After the
	//  expansion and the selection, before the trees' lines: they then say which run is built.
	//  THE NEXT ROW ASKED FOR is the first one not yet built - or, when the tree showed that it puts a row it is asked
	//   for at the END of what it builds (the row asked for is the last one built and not the first), a whole run further:
	//   no row is passed over either way, and a long tree is not walked a row at a time.
	bool findFailed = false;
	if (!find.empty())
	{
		std::vector<IControlView*> treeViews;
		CollectTreeViews(panelView, treeViews, 0);
		InterfacePtr<IKIDMCPTreeControl> trees(GetExecutionContextSession(), UseDefaultIID());
		IControlView* holder = nil;
		bool atTheEdge = false;		// the row is built, and the tree would not bring it inside its own box
		int32 looked = 0;
		for (size_t t = 0; trees != nil && holder == nil && t < treeViews.size(); ++t)
		{
			IControlView* const tree = treeViews[t];
			int32 rows = 0, built = 0, firstBuilt = 0, lastBuilt = 0;
			bool scrolled = false, ceiling = false;
			if (!trees->TreeRows(tree, 0, rows, built, firstBuilt, lastBuilt, scrolled, ceiling))
				continue;
			looked += rows;
			if (RowInView(tree, find) == 2)
			{
				holder = tree;		// in view as it stands: nothing is scrolled
				break;
			}
			// (A row built past what the tree shows is not taken yet: the steps below bring it inside, and it is taken
			//  as it is only when they never do.)
			int32 seenAt = 0;		// the row asked for when the label was first seen built, outside the tree's box
			int32 target = 1;
			for (int32 steps = 0; rows > 0 && steps <= rows + 1; ++steps)
			{
				if (!trees->TreeRows(tree, target, rows, built, firstBuilt, lastBuilt, scrolled, ceiling) || !scrolled)
					break;
				const int32 where = RowInView(tree, find);
				if (where == 2)
				{
					holder = tree;
					break;
				}
				if (where == 1 && seenAt == 0)
					seenAt = target;
				if (lastBuilt >= rows || lastBuilt < target)
					break;			// its last rows were read - or the row asked for was not built
				const int32 run = lastBuilt - firstBuilt + 1;
				target = (lastBuilt == target && firstBuilt < target) ? lastBuilt + run : lastBuilt + 1;
				if (target > rows)
					target = rows;
			}
			// Seen built and never inside the box: the tree is put back where it was seen, so the listing has the row.
			if (holder == nil && seenAt > 0
				&& trees->TreeRows(tree, seenAt, rows, built, firstBuilt, lastBuilt, scrolled, ceiling) && RowInView(tree, find) != 0)
			{
				holder = tree;
				atTheEdge = true;
			}
			// Not in this tree: it is put back at its first row, not left wherever the search ended.
			if (holder == nil && rows > 0)
				trees->TreeRows(tree, 1, rows, built, firstBuilt, lastBuilt, scrolled, ceiling);
		}
		if (trees == nil)
		{
			text << "find: the UI half could not be reached, so no tree was looked through.\r\n";
			findFailed = true;
		}
		else if (holder != nil)
			text << "find: \"" << find << "\" is a row of tree " << Hex(holder->GetWidgetID().Get())
				 << (atTheEdge ? ", built but at the edge of what the tree shows (a press may not reach it)" : ", in view now")
				 << " - its line is in the listing below.\r\n";
		else
		{
			text << "find: NO ROW IS LABELLED \"" << find << "\" - ";
			if (treeViews.empty())
				text << "there is no tree view under this target";
			else
				text << looked << " row(s) of " << treeViews.size() << " tree(s) were looked at, through their open nodes (a row "
						"under a closed node has no widget: expand=all opens them first), and each tree is back at its first row";
			text << ". The label is compared whole, as the listing's label column prints it.\r\n";
			findFailed = true;
		}
	}

	// THE ROWS EACH TREE HAS, AND WHICH OF THEM ARE BUILT (2026-10-10 - proposal 1 of another plug-in's live test of 10-09). A tree
	//  view builds widgets for the rows on screen only, so the listing below has those rows and no others: one scrolled
	//  out of sight was not there to read, and nothing said there were more. Each tree under the target gets a line - how
	//  many rows it has through its open nodes, and which run of them is built - and scroll_to brings a row into view
	//  first, so the listing has it. Counted by the UI half (IKIDMCPTreeControl::TreeRows), for ExpandTrees' reason.
	{
		std::vector<IControlView*> treeViews;
		CollectTreeViews(panelView, treeViews, 0);
		InterfacePtr<IKIDMCPTreeControl> trees(GetExecutionContextSession(), UseDefaultIID());
		if (!treeViews.empty() && trees == nil)
			text << "the UI half could not be reached, so the trees' rows were not counted"
				 << (scrollTo > 0 ? " and nothing was scrolled" : "") << ".\r\n";
		for (size_t t = 0; trees != nil && t < treeViews.size(); ++t)
		{
			int32 rows = 0, built = 0, firstBuilt = 0, lastBuilt = 0;
			bool scrolled = false, ceiling = false;
			if (!trees->TreeRows(treeViews[t], scrollTo, rows, built, firstBuilt, lastBuilt, scrolled, ceiling))
				continue;
			text << "tree " << Hex(treeViews[t]->GetWidgetID().Get()) << ": rows=" << rows
				 << (ceiling ? " (STOPPED AT THE CEILING - there are more)" : "") << " built=" << built;
			if (built > 0)
				text << " (rows " << firstBuilt << "-" << lastBuilt << ")";
			if (scrollTo > 0)
				text << (scrolled ? " - scrolled to row " : " - NOT scrolled: it has no row ") << scrollTo;
			if (built < rows)
				text << " - only the built rows are listed below; scroll_to=N brings row N into view";
			// WHERE THE SELECTION IS (2026-10-13, another plug-in's test of that evening): the rows below say "hilited" for the built
			//  ones only - a selected row under a closed row, or scrolled out of view, was there and unseen
			//  (IKIDMCPTreeControl::TreeSelection). Said when anything is selected; nothing is opened or scrolled for it.
			int32 selected = 0, selectedBuilt = 0;
			std::vector<int32> selectedRows, underClosed;
			if (trees->TreeSelection(treeViews[t], selected, selectedRows, selectedBuilt, underClosed) && selected > 0)
				text << ". selected=" << selected << " (" << SelectionPlaces(selectedRows, selectedBuilt, underClosed) << ")";
			text << ".\r\n";
		}
	}

	// A BOOK PANEL'S ROWS, NAMED (2026-10-07). The Book panel draws each chapter's name itself, so its rows came out
	//  with no label and a test could pick one by its place only; the UI half names each row with the book's chapter at
	//  that place (IKIDMCPTreeControl::BookPanelRowNames). Said once here, because the name is the book's, not read off
	//  the screen.
	std::map<IControlView*, std::string> bookRows;
	{
		InterfacePtr<IKIDMCPTreeControl> trees(GetExecutionContextSession(), UseDefaultIID());
		std::vector<std::pair<IControlView*, std::string> > named;
		if (trees != nil && trees->BookPanelRowNames(panelView, named) > 0)
		{
			for (size_t i = 0; i < named.size(); ++i)
				bookRows[named[i].first] = named[i].second;
			text << "book panel: " << named.size() << " row(s) labelled with the book's chapter at their place in the "
					"list (the panel draws the name itself, which no public interface reads).\r\n";
		}
	}

	// EACH TREE'S BUILT ROWS IN THE ORDER IT DRAWS THEM (2026-11-18 - order=drawn): the walk below
	//  follows the widgets as the tree holds them, and a tree builds widgets for the rows on screen only and uses them
	//  again, so rows built while the panel was small came first and rows built after it grew after them, whatever their
	//  place. Asked after the scrolling, the selection and find above: they change which rows are built. Each built row's
	//  widget is placed by its row (IKIDMCPTreeControl::BuiltRows) and every line inside one is marked row=N.
	std::map<IControlView*, int32> rowOf;
	if (drawnOrder)
	{
		std::vector<IControlView*> treeViews;
		CollectTreeViews(panelView, treeViews, 0);
		InterfacePtr<IKIDMCPTreeControl> trees(GetExecutionContextSession(), UseDefaultIID());
		size_t placed = 0;
		for (size_t t = 0; trees != nil && t < treeViews.size(); ++t)
		{
			std::vector<std::pair<IControlView*, int32> > built;
			if (!trees->BuiltRows(treeViews[t], built))
				continue;
			for (size_t b = 0; b < built.size(); ++b)
				rowOf[built[b].first] = built[b].second;
			placed += built.size();
		}
		if (treeViews.empty())
			text << "order=drawn: there is no tree view under this target - listed as held.\r\n";
		else if (trees == nil)
			text << "order=drawn: the UI half could not be reached, so the rows are listed as held.\r\n";
		else
			text << "order=drawn: " << placed << " built row(s) of " << treeViews.size() << " tree(s) listed as each tree draws them, "
					"top to bottom - every line inside one ends with row=N, counted as rows= counts them.\r\n";
	}

	text << "depth\twidgetID\tboss\tscreen(x1,y1,x2,y2)\tcentre\trel(in panel)\tvis\ten(self/effective)\tstate\tlabel\ttip"
		 << (drawnOrder ? "\trow=" : "") << "\r\n";

	// ONE WIDGET (2026-10-03) - see FindWidgetRows. The heading above stays: its handle and anchor are what make the
	//  row's rel column pressable.
	if (!widget.empty())
	{
		// SEVERAL IDS, COMMA-SEPARATED (2026-12-02): "0x760c,0x7610" reads both fields of a panel in one call - the
		//  Transform panel's W and H after a selection had taken two calls, or a whole tree (a probe, 2026-11-21).
		std::vector<uint32> wanted;
		std::vector<std::string> wantedText;
		{
			size_t from = 0;
			while (from <= widget.size())
			{
				size_t comma = widget.find(',', from);
				if (comma == std::string::npos)
					comma = widget.size();
				std::string one = widget.substr(from, comma - from);
				while (!one.empty() && one[0] == ' ')
					one.erase(0, 1);
				while (!one.empty() && one[one.size() - 1] == ' ')
					one.erase(one.size() - 1);
				const uint32 raw = static_cast<uint32>(::strtoul(one.c_str(), nil, 0));
				if (raw == 0)
				{
					out = "not a widget id: " + (one.empty() ? widget : one) + " (as the tree listing prints them, '0x1ea681', "
						  "or several comma-separated: '0x760c,0x7610')";
					return false;
				}
				wanted.push_back(raw);
				wantedText.push_back(one);
				from = comma + 1;
			}
		}
		int32 found = 0;
		std::vector<std::string> missing;
		std::vector<std::pair<int32, std::string> > collected;
		for (size_t w = 0; w < wanted.size(); ++w)
		{
			const int32 before = found;
			if (!drawnOrder)
				FindWidgetRows(panelView, 0, WidgetID(wanted[w]), anchor, text, found);
			else
				FindWidgetRows(panelView, 0, WidgetID(wanted[w]), anchor, text, found, &rowOf, 0, &collected);
			if (found == before)
				missing.push_back(wantedText[w]);
		}
		if (drawnOrder)
		{
			// In the tree's order: the rows' lines by their row, then the lines in no row, as walked.
			std::stable_sort(collected.begin(), collected.end(),
							 [](const std::pair<int32, std::string>& a, const std::pair<int32, std::string>& b)
							 { return (a.first > 0 && b.first > 0) ? a.first < b.first : (a.first > 0 && b.first <= 0); });
			for (size_t c = 0; c < collected.size(); ++c)
				text << collected[c].second;
		}
		for (size_t m = 0; m < missing.size(); ++m)
			text << "no widget " << missing[m] << " under this target - not built (a folded section or a tree row "
					"scrolled out of view builds no widget), or another panel's. The listing without widget shows "
					"what is there.\r\n";
		if (found > 0)
			text << "printed: " << found << " row(s) of widget " << widget
				 << (found > static_cast<int32>(wanted.size()) - static_cast<int32>(missing.size())
						? " (several widgets carry one ID - a tree's rows, or one part repeated, such as one per "
						  "tab of a dialog; the vis and position columns tell them apart where they can)" : "")
				 << (found >= kMaxRows ? " - STOPPED AT THE CEILING" : "") << "\r\n";
		out = text.str();
		return found > 0 && missing.empty() && !selectFailed;
	}

	int32 budget = kMaxRows;
	int32 skipped = 0;
	std::vector<std::string> pending;	// ancestors not yet worth printing - see WalkWidget
	std::vector<std::string> hiddenContainers;	// folded sections - see the note in WalkWidget
	WalkWidget(panelView, 0, all, budget, skipped, pending, text, anchor, hiddenContainers, false,
			   bookRows.empty() ? nil : &bookRows, drawnOrder ? &rowOf : nil);

	// SAY WHAT WAS LEFT OUT. A listing that stops without saying so reads as "that is all there
	// is" - the shape this plug-in has already had to correct three times in three places, where a
	// ceiling nobody reported switched an instrument off exactly when the job got big.
	const int32 printed = kMaxRows - budget;
	text << "printed: " << printed;
	if (!all)
		text << "\tskipped (no label, no state, or not visible): " << skipped
			 << "\tpass all=true for every widget";
	if (budget <= 0)
		text << "\tSTOPPED AT THE CEILING OF " << kMaxRows << " - THIS TREE IS INCOMPLETE";
	text << "\r\n";
	// (Said only when a row has it: what the mark means, where it is read.)
	if (text.str().find(kOutsideParentMark) != std::string::npos)
		text << "[!] " << kOutsideParentMark << ": the widget's centre stands outside a parent's box - a press there does not reach it, "
				"though its row reads visible and enabled (measured 2026-10-31: a button in a column laid out 0 x 0 took no click).\r\n";

	// WHAT IS FOLDED AWAY, by name - see the note in WalkWidget. Printed after the count because
	//   it explains a listing that looks complete and is not: the widgets inside a folded section
	//   are not merely unlisted, they have not been built.
	if (!hiddenContainers.empty())
	{
		// ASCII ONLY IN THE STRING ITSELF. A non-ASCII literal that CP932 does not hold reaches the
		//   reader as mojibake; the arrows and stars live in the
		//   comments, where they cost nothing.
		text << "[!] FOLDED AWAY - these containers are hidden, so nothing inside them is listed (a "
				"collapsed section builds no rows at all): ";
		for (size_t i = 0; i < hiddenContainers.size(); ++i)
			text << (i ? ", " : "") << hiddenContainers[i];
		text << "\r\n   Press the section's own toggle with click_widget to open it; expand='all' "
				"opens TREES and does not touch these.\r\n";
	}

	out = text.str();
	// (The listing goes out either way - an error only says the select did not all happen, or that find found no row.)
	return !selectFailed && !findFailed;
}

bool KIDMCPUIUiReader::Panels(std::string& out, bool all, uint32 only)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
	{
		out = "no application";
		return false;
	}

	InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
	if (panelMgr == nil)
	{
		// Reporting an empty listing here would read as "no panels are open", which is a
		// different claim and a false one.
		out = "no panel manager - IPanelMgr is not reachable from this plug-in half";
		return false;
	}

	IDataBase* panelDB = ::GetDataBase(panelMgr);
	if (panelDB == nil)
	{
		out = "no panel database";
		return false;
	}

	std::vector<PanelRow> rows;
	int32 shownCount = 0;

	// WHERE EACH PANEL SITS IN THE PALETTE TREE comes from the UI half (PaletteRefUtils is
	//  WIDGET_DECL - IKIDMCPWindowQuery::PalettePlace). nil is an answer: the column then reads "?".
	InterfacePtr<IKIDMCPWindowQuery> windowQuery(GetExecutionContextSession(), UseDefaultIID());

	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID panelUID;
		ActionID actionID;
		WidgetID widgetID;
		PMString panelName;
		if (!panelMgr->GetNthPanelInfo(i, panelUID, &actionID, &widgetID, &panelName))
			continue;

		// ONE PANEL ASKED FOR (2026-10-03): its row alone, shown or not.
		if (only != 0 && widgetID.Get() != only)
			continue;

		InterfacePtr<IControlView> panelView(panelDB, panelUID, UseDefaultIID());
		if (panelView == nil)
			continue;

		// THE PANEL MANAGER DECIDES THIS, NOT THE VIEW. IsPanelWithWidgetIDShown accounts for the
		// palette the panel sits in - a panel behind another tab, or in a minimised palette, is
		// not shown. IControlView::IsVisible() answers 1 for every panel there is (measured).
		const bool shown = panelMgr->IsPanelWithWidgetIDShown(widgetID) ? true : false;
		if (shown)
			++shownCount;

		// ONLY WHAT IS ON SCREEN, UNLESS ASKED. The count of what was left out is printed below,
		//  so a short list cannot be read as "few panels exist".
		if (!shown && !all && only == 0)
			continue;

		int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		ScreenRectOf(panelView, x1, y1, x2, y2);

		// Translate, for the reason spelled out on LabelOf: the key is not what anybody sees.
		// A PATH OF KEYS NEEDS SPLITTING FIRST - see TranslatedPanelName.
		const std::string rawName = panelName.GetUTF8String();
		bool composite = false;
		std::string name = TranslatedPanelName(panelName, composite);

		// THE RAW KEY IS KEPT FOR THE COMPOSITE ONES ONLY, and the asymmetry is deliberate. What
		// the raw form is FOR is grepping a .fr, and that is a thing done to a panel somebody is
		// hunting down - which in practice is one that lives in a submenu. Printing the key on all
		// seventy-odd rows would bury the names it is supposed to help find.
		if (composite && !name.empty())
			name += "  [key: " + rawName + "]";

		if (name.empty())
		{
			// A PANEL HAS TWO NAMES AND THE PANEL LIST CARRIES ONLY ONE OF THEM. The name in the
			// PanelList resource is the WINDOW MENU's name, and a panel that puts itself somewhere
			// else leaves it empty on purpose - another plug-in and another plug-in both do, to sit under Plug-Ins instead.
			// Their root widget still carries the name, which is where the scripting DOM's
			// Panel.name comes from too.
			//
			// MEASURED, BY FILLING IT IN (2026-08-27, on another plug-in, reverted afterwards): a panelName
			// does not ADD a Window menu entry, it MOVES the panel there - the action's area went
			// from "panel menu" to "window menu" - AND the alternate path's last component turns
			// into a SUB-MENU holding one item, because a MenuDef path names the menu that holds
			// the item while panelName names the item. So the empty field is not an oversight to
			// be corrected; it is what putting a panel under Plug-Ins costs.
			//
			// => Ask the widget, which is the half of the answer this listing was missing. A
			// listing that cannot name a panel is a listing nobody can act on.
			name = LabelOf(panelView);
		}

		// THE CAPTION ON ITS TAB, WHEN IT SAYS SOMETHING THE NAME DOES NOT (2026-10-25, proposals T2 / K13-4 / KFC19-2): a
		//  plug-in's tab can carry its state - "another plug-in - Pixel" - while this column held the menu's name, and the
		//  tab's words were read off the first line of a panel tool's answer instead. In the name column, after the name, so
		//  no column moves (scripts read this listing by position).
		{
			const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panelView);
			if (container.IsValid() && PaletteRefUtils::IsTabPanelContainer(container))
			{
				PMString caption = PaletteRefUtils::GetPaletteLabel(container);
				caption.SetTranslatable(kFalse);
				const std::string tab = caption.GetUTF8String();
				if (!tab.empty() && name.find(tab) == std::string::npos)
					name += "  [tab: " + tab + "]";
			}
		}

		// THE HANDLE IS ASKED FOR ONCE AND USED TWICE. The two columns below are both answers
		//  about the same palette window - "docked or floating" and "which window" - and asking
		//  the panel manager twice for one fact is how the two come to disagree.
		const HWND palette = PaletteHwnd(panelMgr, panelView);

		std::ostringstream line;
		line << Hex(widgetID.Get())
			 << "\t" << Hex(actionID.Get())
			 << "\t" << x1 << "," << y1 << "," << x2 << "," << y2
			 << "\t" << ((x1 + x2) / 2) << "," << ((y1 + y2) / 2)
			 << "\t" << (shown ? 1 : 0)
			 << "\t" << WhereIs(palette)
			 << "\t" << HwndHex(palette)
			 << "\t" << (windowQuery != nil ? windowQuery->PalettePlace(panelView) : std::string("?"))
			 << "\t" << name;

		PanelRow row;
		row.fWidgetID = widgetID.Get();
		row.fLine = line.str();
		rows.push_back(row);
	}

	std::sort(rows.begin(), rows.end(), ByWidgetID);

	std::ostringstream text;
	// WHAT STANDS IN FRONT OF EVERY PANEL GOES FIRST (2026-09-28). A minimised main window still
	//  lets the panel manager answer shown=1 (the toolbox did, at x=-31999), and panels hidden as a
	//  whole read like panels closed one by one - so a reader of the rows alone blames the panel.
	//  Asked of the UI half (the palette tree is WIDGET_DECL); nil there leaves the line out.
	if (windowQuery != nil)
	{
		const std::string state = windowQuery->PaletteSystemState();
		if (!state.empty())
			text << "WARNING: " << state << "\r\n";
	}
	// THE hwnd COLUMN IS WHAT MAKES THIS LISTING ACTIONABLE ON ITS OWN (2026-09-08). Every
	//  press worth making wants hwnd + rel_x/rel_y, because a screen coordinate goes stale the
	//  moment a panel is dragged and is NOT reliably refused (KIDMCPClick.h says so, measured) -
	//  and until now the handle appeared only in action='tree', so reaching a panel cost a second
	//  call whose only purpose was to learn a number this one already had in its hand.
	// THE place COLUMN (2026-09-25): which dock, column, tab group and tab - "float@0x3101e c1/1
	//  g1/1 t2/2". Panels with the same dock and group are tabs of one palette, and nothing else here
	//  could say so: a tab behind another reads shown=0 at the SAME rectangle as the one in front
	//  (measured, the Book panel tabbed into another plug-in). See IKIDMCPWindowQuery::PalettePlace.
	text << "widgetID\tactionID\tscreen(x1,y1,x2,y2)\tcentre\tshown\twhere\thwnd\tplace\tname\r\n";
	for (size_t i = 0; i < rows.size(); ++i)
		text << rows[i].fLine << "\r\n";

	if (only != 0)
	{
		if (rows.empty())
		{
			std::ostringstream none;
			none << "no panel has widget id 0x" << std::hex << only
				 << " - inspect_ui action=panels all=true lists every one there is";
			out = none.str();
			return false;
		}
		text << "(the one panel asked for, shown or not - registered: " << count << ")\r\n";
		out = text.str();
		return true;
	}

	// SAY WHAT THE NUMBERS MEAN. "73 panels" on its own reads as "73 panels are open", when most
	// of them are merely registered - the panel list holds every panel InDesign knows how to make.
	text << "registered: " << count << "\tlisted: " << static_cast<int32>(rows.size())
		 << "\tSHOWN ON SCREEN: " << shownCount
		 << (all ? "" : "   (only the shown ones are listed; all=true lists every registered panel)")
		 << "\r\n";

	out = text.str();
	return true;
}


/* ShownPanels
   THE SAME READING AS Panels(), reduced to what a comparison needs: IsPanelWithWidgetIDShown is
   the judge here too, so a panel this calls "shown" is one Panels() prints a 1 for.
*/
bool KIDMCPUIUiReader::ShownPanels(std::map<uint32, std::string>& out)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
		return false;

	InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
	if (panelMgr == nil)
		return false;

	IDataBase* panelDB = ::GetDataBase(panelMgr);
	if (panelDB == nil)
		return false;

	out.clear();

	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID panelUID;
		ActionID actionID;
		WidgetID widgetID;
		PMString panelName;
		if (!panelMgr->GetNthPanelInfo(i, panelUID, &actionID, &widgetID, &panelName))
			continue;

		if (!panelMgr->IsPanelWithWidgetIDShown(widgetID))
			continue;

		bool composite = false;
		std::string name = TranslatedPanelName(panelName, composite);
		if (name.empty())
		{
			InterfacePtr<IControlView> panelView(panelDB, panelUID, UseDefaultIID());
			if (panelView != nil)
				name = LabelOf(panelView);
		}
		if (name.empty())
			name = Hex(widgetID.Get());

		out[widgetID.Get()] = name;
	}

	return true;
}


/* PanelWindow
*/
bool KIDMCPUIUiReader::PanelWindow(const std::string& target, std::string& handle, std::string& why)
{
	handle.clear();
	why.clear();

	const uint32 wanted = static_cast<uint32>(::strtoul(target.c_str(), nil, 0));
	if (wanted == 0)
	{
		why = "\"" + target + "\" is not a widgetID. They come from inspect_ui action='panels', "
			  "in the first column, and look like 0x4820.";
		return false;
	}

	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
	{
		why = "no application";
		return false;
	}

	InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
	if (panelMgr == nil)
	{
		why = "no panel manager";
		return false;
	}

	const WidgetID widgetID(wanted);

	// ASKED BEFORE THE HANDLE IS FETCHED, because a panel that is not on screen has no window
	// and the failure would otherwise arrive as an invalid handle several steps later - where it
	// looks like a bug in capture rather than an answer to what was asked.
	if (!panelMgr->IsPanelWithWidgetIDShown(widgetID))
	{
		// (It said to open the panel through app.menuActions until 2026-10-12; the panel tool does it and says
		//  what it changed, as Tree's refusal has said since that tool came.)
		why = "that panel is not on screen, so there is no window to photograph. panel action=show "
			  "target=" + target + " brings it out and says what it changed - and note that a panel "
			  "opened a moment ago may not be reported as shown until a later call.";
		return false;
	}

	// NOT AddRef'd. IPanelMgr.h:112 - only CreatePanel hands over a reference; this and
	// GetNthWindow lend one. Wrapping it in an InterfacePtr would release something nobody retained.
	IControlView* panel = panelMgr->GetPanelFromWidgetID(widgetID);
	if (panel == nil)
	{
		why = "no panel is registered with that widgetID";
		return false;
	}

	const HWND hwnd = PaletteHwnd(panelMgr, panel);
	if (hwnd == nil)
	{
		why = "that panel is in no palette container, or the container gave back something that "
			  "is not a window";
		return false;
	}

	std::ostringstream o;
	o << "0x" << std::hex << reinterpret_cast<unsigned __int64>(hwnd);
	handle = o.str();
	return true;
}


/** A frame's text ports on the screen, for a canvas row: "\tin x,y out x,y" and " overset" when its text does not fit, "" for what has no text frame.
	(2026-10-31, another plug-in's M7: the red "+" was found by its colour, and the same mouth serves another plug-in's and another plug-in's tests.) InDesign's own question: CHandleShape's
	DrawTextFrameHandles asks IPageItemUtils for them, of IID_IPATHHANDLESHAPE when the frame has one and of itself otherwise, in the frame's inner space - the
	red "+" is drawn at the second point. */
static std::string PortsOf(IDataBase* db, UID uid, IControlView* view)
{
	InterfacePtr<IGraphicFrameData> frame(db, uid, UseDefaultIID());
	InterfacePtr<IGeometry> geometry(db, uid, UseDefaultIID());
	if (frame == nil || geometry == nil || frame->GetTextContentUID() == kInvalidUID)
		return std::string();
	InterfacePtr<IHandleShape> pathShape(db, uid, IID_IPATHHANDLESHAPE);
	InterfacePtr<IHandleShape> plainShape(db, uid, IID_IHANDLESHAPE);
	IHandleShape* const shape = (pathShape != nil) ? pathShape.get() : plainShape.get();
	Utils<IPageItemUtils> items;
	if (shape == nil || !items.Exists())
		return std::string();
	PMPoint inPort;
	PMPoint outPort;
	items->GetTextFrameHandlePositions(shape, &inPort, &outPort);
	PMMatrix toPasteboard = ::InnerToPasteboardMatrix(geometry);
	toPasteboard.Transform(&inPort);
	toPasteboard.Transform(&outPort);
	view->ContentToWindowTransform(&inPort);
	view->ContentToWindowTransform(&outPort);
	const PMPoint inOnScreen = view->WindowToGlobal(inPort);
	const PMPoint outOnScreen = view->WindowToGlobal(outPort);
	int32 flags = 0;
	Utils<IFrameUtils> frames;
	if (frames.Exists())
		frames->IsTextFrame(frame, &flags);
	std::ostringstream o;
	o << "\tin " << Pixels(inOnScreen.X()) << "," << Pixels(inOnScreen.Y()) << " out " << Pixels(outOnScreen.X()) << "," << Pixels(outOnScreen.Y());
	if ((flags & IFrameUtils::kTF_Overset) != 0)
		o << " overset";
	return o.str();
}


bool KIDMCPUIUiReader::Canvas(std::string& out)
{
	out.clear();

	// THE QUESTION STARTS AT THE WINDOW, WHICH IS THE OPPOSITE ORDER FROM EVERYTHING ELSE IN
	// THIS FILE. A click lands on what is DRAWN, and what draws is a view; the document is then
	// read off that view rather than looked up on its own. Going the other way round - front
	// document first, then find its window - is how verify came to answer truthfully about a
	// document nobody had asked about, and here that
	// mistake would be worse: the answer is a list of coordinates, and coordinates taken from the
	// wrong window look exactly like coordinates taken from the right one.
	// GUARDED: THE ARROW, NOT THE RESULT. Utils<T>::operator-> hands fFace back unchecked
	//  (Utils.h:95); Exists() is the SDK's test (Utils.h:107). Full reasoning in KIDMCPVerify.cpp.
	//  A LAYOUT UI FACADE is absent off the main thread - which is why this reading moved out of the model half on
	//   2026-10-24, where it asked for one. The nil branch below still says the right thing if it is ever missing.
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> view(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	if (view == nil)
	{
		out = "no layout view is in front, so nothing on screen has canvas coordinates. A story "
			  "editor in front, or no document open at all, both arrive here. Open a document, or bring "
			  "its layout window forward: document action=activate name=<the document> (layout_windows "
			  "action=show when it is minimised).";
		return false;
	}

	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	if (layout == nil)
	{
		out = "the front view does not answer ILayoutControlData, so it is not showing a spread";
		return false;
	}

	IDocument* const doc = layout->GetDocument();
	IDataBase* const db  = (doc != nil) ? ::GetDataBase(doc) : nil;
	if (doc == nil || db == nil)
	{
		out = "that view has no document";
		return false;
	}

	InterfacePtr<IPageList> pages(doc, UseDefaultIID());
	InterfacePtr<ISpread> spread(layout->GetSpreadRef(), UseDefaultIID());
	if (pages == nil || spread == nil)
	{
		out = "that view is not showing a spread this can walk";
		return false;
	}

	PMString docName;
	doc->GetName(docName);
	docName.SetTranslatable(kFalse);

	// The view's own rectangle, so each item can be told whether it is actually on screen.
	int32 vx1 = 0, vy1 = 0, vx2 = 0, vy2 = 0;
	ScreenRectOf(view, vx1, vy1, vx2, vy2);

	std::ostringstream text;
	text << "canvas of \"" << docName.GetUTF8String() << "\", the spread that view is showing, "
		 << "drawn in screen(" << vx1 << "," << vy1 << "," << vx2 << "," << vy2 << ")";
	// (2026-10-31, another plug-in's M7: a point could not be turned into a place on the page without them.)
	{
		InterfacePtr<IPanorama> panorama(view, UseDefaultIID());
		if (panorama != nil)
		{
			const PMPoint centre = panorama->GetViewCenter();
			text << ", zoom " << ::ToDouble(panorama->GetXScaleFactor()) * 100.0 << "%, the view's centre at pasteboard(" << ::ToDouble(centre.X()) << ","
				 << ::ToDouble(centre.Y()) << ")";
		}
	}
	text << "\r\n";
	// (Three paragraphs of how to read this stood here until 2026-11-01, on every listing. What they said that a reader acts on is the one line.)
	text << "click_widget and send_input take these coordinates; a click selects what is on top at the point. A page's own row comes first.\r\n";
	text << "uid\tclass\tpage\tscreen(x1,y1,x2,y2)\tcentre\tin view\tports (a text frame's in and out, screen; overset when its text does not fit)\r\n";

	// A CEILING, AND IT SAYS SO WHEN IT BITES. Three instruments in this plug-in have already
	// been switched off by a limit that reported nothing (KIDMCPCmdWatch has the account); a
	// listing that simply stops reads as "that is everything on the spread".
	const int32 kMaxItems = 400;
	int32 printed = 0;
	bool  hitCeiling = false;

	// THE PASTEBOARD BELONGS TO THE SPREAD, NOT TO A PAGE. It is collected in a pass of its own
	// after the pages, and this remembers what the pages already claimed.
	std::set<uint32> seen;

	const int32 pageCount = spread->GetNumPages();
	for (int32 p = 0; p < pageCount && !hitCeiling; ++p)
	{
		// THE LABEL, NOT THE INDEX. A document with sections does not number its pages 1..n, and
		// "page 4" about a page labelled "iv" sends the reader to the wrong page - the same rule
		// verify's BuildWhere records.
		PMString label;
		const UID pageUid = spread->GetNthPageUID(p);
		pages->GetPageString(pageUid, &label,
							 kFalse /*section name*/, kFalse /*use the section's own style*/);
		label.SetTranslatable(kFalse);

		// ***** THE PAGE ITSELF, BEFORE THE ITEMS THAT SIT ON IT *****
		//
		// WITHOUT IT THERE IS NO WAY TO NAME A POINT ON A PAGE, and the cost of that was paid in
		// the document rather than here: measuring a click position on 2026-09-04 meant CREATING
		// THREE FRAMES in the user's file, because an empty page offered this listing nothing to
		// print. A read-only enquiry turned into one that writes. The page has a rectangle; it was
		// simply never asked for.
		if (printed < kMaxItems)
		{
			InterfacePtr<IGeometry> pageGeo(db, pageUid, UseDefaultIID());
			if (pageGeo != nil)
			{
				PMRect box = pageGeo->GetStrokeBoundingBox();
				::TransformInnerRectToPasteboard(pageGeo, &box);
				view->ContentToWindowTransform(&box);
				const PMRect pageOnScreen = view->WindowToGlobal(box);

				const int32 px1 = Pixels(pageOnScreen.Left());
				const int32 py1 = Pixels(pageOnScreen.Top());
				const int32 px2 = Pixels(pageOnScreen.Right());
				const int32 py2 = Pixels(pageOnScreen.Bottom());
				const int32 pcx = (px1 + px2) / 2;
				const int32 pcy = (py1 + py2) / 2;

				text << "u" << std::hex << pageUid.Get() << std::dec
					 << "\t" << Hex(db->GetClass(pageUid).Get())
					 << "\tpage " << label.GetUTF8String()
					 << "\t" << px1 << "," << py1 << "," << px2 << "," << py2
					 << "\t" << pcx << "," << pcy
					 << "\t" << ((pcx >= vx1 && pcx < vx2 && pcy >= vy1 && pcy < vy2) ? 1 : 0)
					 << "\r\n";
				++printed;
				seen.insert(pageUid.Get());
			}
		}

		// bIncludePasteboard IS kFalse, AND IT WAS kTrue UNTIL 2026-09-04. With it on, every
		// page of the spread was handed the spread's pasteboard items as well, the `seen` set gave
		// them to whichever page asked first, and SO THE PAGE COLUMN NAMED THE SPREAD'S FIRST PAGE
		// FOR EVERYTHING ON IT. Measured on a facing spread: two items, one genuinely on each page,
		// both reported as the first. The note of 2026-09-04 blamed the `seen` set; `seen` only
		// decided WHICH wrong page won. The same defect and the same cause were measured and fixed
		// in verify's BuildWhere on the same day.
		UIDList onPage(db);
		spread->GetItemsOnPage(p, &onPage, kFalse /*bIncludePage*/, kFalse /*bIncludePasteboard*/);

		for (int32 i = 0; i < onPage.Length(); ++i)
		{
			if (printed >= kMaxItems)
			{
				hitCeiling = true;
				break;
			}

			const UID uid = onPage[i];
			if (!seen.insert(uid.Get()).second)
				continue;

			InterfacePtr<IGeometry> geo(db, uid, UseDefaultIID());
			if (geo == nil)
				continue;

			// THE THREE CONVERSIONS, AND EACH IS SOMEBODY ELSE'S IDEA OF "WHERE". An item's own
			// box is in ITS space; the pasteboard is the spread's; the window is the view's; the
			// screen is the desktop's. Another plug-in's code walks the same chain in the other
			// direction to find what the mouse is over, and this is that walk reversed.
			PMRect box = geo->GetStrokeBoundingBox();
			::TransformInnerRectToPasteboard(geo, &box);
			view->ContentToWindowTransform(&box);
			const PMRect onScreen = view->WindowToGlobal(box);

			const int32 x1 = Pixels(onScreen.Left());
			const int32 y1 = Pixels(onScreen.Top());
			const int32 x2 = Pixels(onScreen.Right());
			const int32 y2 = Pixels(onScreen.Bottom());
			const int32 cx = (x1 + x2) / 2;
			const int32 cy = (y1 + y2) / 2;

			// THE CENTRE, NOT THE RECTANGLE, DECIDES THIS - because the centre is what a click
			// would be aimed at. An item half off the edge of the window is not something a press
			// can be sent to just because part of it shows.
			const bool inView = (cx >= vx1 && cx < vx2 && cy >= vy1 && cy < vy2);

			text << "u" << std::hex << uid.Get() << std::dec
				 << "\t" << Hex(db->GetClass(uid).Get())
				 << "\tpage " << label.GetUTF8String()
				 << "\t" << x1 << "," << y1 << "," << x2 << "," << y2
				 << "\t" << cx << "," << cy
				 << "\t" << (inView ? 1 : 0)
				 << PortsOf(db, uid, view)
				 << "\r\n";
			++printed;
		}
	}

	// ***** AND THE PASTEBOARD, IN A PASS OF ITS OWN *****
	//
	// WHAT NO PAGE CLAIMED IS THE PASTEBOARD, EXACTLY - so nothing is guessed at: the same call
	// with the flag on, minus everything already printed. It is a REAL place a click can land, so
	// leaving these out would be worse than the mis-labelling this replaces; what changes is that
	// the column now says where they are instead of naming a page they are not on.
	for (int32 p = 0; p < pageCount && !hitCeiling; ++p)
	{
		UIDList all(db);
		spread->GetItemsOnPage(p, &all, kFalse /*bIncludePage*/, kTrue /*bIncludePasteboard*/);

		for (int32 i = 0; i < all.Length(); ++i)
		{
			if (printed >= kMaxItems)
			{
				hitCeiling = true;
				break;
			}

			const UID uid = all[i];
			if (!seen.insert(uid.Get()).second)
				continue;

			InterfacePtr<IGeometry> geo(db, uid, UseDefaultIID());
			if (geo == nil)
				continue;

			PMRect box = geo->GetStrokeBoundingBox();
			::TransformInnerRectToPasteboard(geo, &box);
			view->ContentToWindowTransform(&box);
			const PMRect onScreen = view->WindowToGlobal(box);

			const int32 x1 = Pixels(onScreen.Left());
			const int32 y1 = Pixels(onScreen.Top());
			const int32 x2 = Pixels(onScreen.Right());
			const int32 y2 = Pixels(onScreen.Bottom());
			const int32 cx = (x1 + x2) / 2;
			const int32 cy = (y1 + y2) / 2;

			text << "u" << std::hex << uid.Get() << std::dec
				 << "\t" << Hex(db->GetClass(uid).Get())
				 << "\tpasteboard"
				 << "\t" << x1 << "," << y1 << "," << x2 << "," << y2
				 << "\t" << cx << "," << cy
				 << "\t" << ((cx >= vx1 && cx < vx2 && cy >= vy1 && cy < vy2) ? 1 : 0)
				 << PortsOf(db, uid, view)
				 << "\r\n";
			++printed;
		}
	}

	text << "printed: " << printed;
	if (hitCeiling)
		text << "\tSTOPPED AT THE CEILING OF " << kMaxItems << " - THIS SPREAD HAS MORE ON IT";
	// (It said "scroll or zoom (run_extendscript)" until 2026-10-12 - written before layout_windows goto.)
	text << "\tlayout_windows action=goto (a page, a zoom, or a point) brings an item with 'in view' 0 onto "
			"the screen before aiming at it.\r\n";

	out = text.str();
	return true;
}

bool KIDMCPUIUiReader::SwitchTab(const std::string& label, std::string& out, const KIDMCPWin32Kit& w32)
{
	// The front dialog exactly as Tree's dialog branch reaches it (FrontDialogWindow - one place), so "the dialog
	// in front" means the same thing to the listing and to the switch.
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IDialogMgr> dialogMgr(app, UseDefaultIID());
	std::string parked;
	IWindow* window = FrontDialogWindow(app, dialogMgr, parked, w32);
	InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(window), UseDefaultIID());
	IControlView* panelView = (dialog != nil) ? dialog->GetDialogPanel() : nil;
	if (panelView == nil)
	{
		out = "no InDesign dialog is in front (an operating-system dialog has no tabs of InDesign's to switch)";
		if (!parked.empty())
			out += "; " + parked;
		return false;
	}

	int32 current = -1;
	std::vector<std::string> labels;
	const int32 count = DialogTabs(panelView, current, &labels);
	if (count == 0)
	{
		out = "the dialog in front has no tabs (no ISelectableDialogSwitcher on its root widget)";
		return false;
	}

	// A number is an index; otherwise the caption, '&' and case ignored the way PressByLabel ignores them, and
	// exact before folded. Two matches are refused with the list rather than guessed at.
	int32 wanted = -1;
	const bool numeric = !label.empty() && label.find_first_not_of("0123456789") == std::string::npos;
	if (numeric)
		wanted = static_cast<int32>(::strtol(label.c_str(), nil, 10));
	else
	{
		std::string want;
		for (size_t i = 0; i < label.size(); ++i)
			if (label[i] != '&')
				want += static_cast<char>((label[i] >= 'A' && label[i] <= 'Z') ? label[i] - 'A' + 'a' : label[i]);
		int32 hits = 0;
		for (int32 i = 0; i < count; ++i)
		{
			std::string have;
			for (size_t c = 0; c < labels[i].size(); ++c)
				if (labels[i][c] != '&')
					have += static_cast<char>((labels[i][c] >= 'A' && labels[i][c] <= 'Z') ? labels[i][c] - 'A' + 'a' : labels[i][c]);
			// Trimmed: InDesign pads some captions ("Color " on Find/Change).
			while (!have.empty() && have[have.size() - 1] == ' ')
				have.erase(have.size() - 1);
			if (have == want)
			{
				wanted = i;
				++hits;
			}
		}
		if (hits > 1)
			wanted = -2;
	}

	std::ostringstream list;
	for (int32 i = 0; i < count; ++i)
		list << (i ? ", " : "") << i << "=" << labels[i] << (i == current ? "*" : "");
	if (wanted < 0 || wanted >= count)
	{
		out = std::string(wanted == -2 ? "refused: two tabs carry that caption" : "refused: no tab '" + label + "'")
			+ " - the tabs are: " + list.str() + " (* = shown). Give the caption or the number.";
		return false;
	}

	InterfacePtr<IKIDMCPTreeControl> ui(GetExecutionContextSession(), UseDefaultIID());
	if (ui == nil)
	{
		out = "the UI half could not be reached, so the tab was not switched (it is the UI half's job - "
			  "IKIDMCPTreeControl::SwitchDialogTab)";
		return false;
	}
	const int32 now = ui->SwitchDialogTab(panelView, wanted);
	// The list again, from what the switcher says NOW: built before the switch, its * marked the tab that was left.
	list.str(std::string());
	for (int32 i = 0; i < count; ++i)
		list << (i ? ", " : "") << i << "=" << labels[i] << (i == now ? "*" : "");
	std::ostringstream o;
	if (now == wanted)
		o << (current == wanted ? "already on" : "switched to") << " tab " << wanted << "=" << labels[wanted]
		  << (current == wanted ? "" : (" (was " + std::to_string(current) + "=" + (current >= 0 && current < count ? labels[current] : std::string("?")) + ")"));
	else
		o << "NOT switched: the dialog stayed on tab " << now << " - the panel being left may have refused (its "
			 "validation runs first, as when a person clicks the tab)";
	o << ". Tabs: " << list.str() << ". NOTE a dialog's tab is its own setting: on Find/Change the search mode is "
		 "another (find_change_scope says which), so read that rather than assume the two moved together.";
	out = o.str();
	return now == wanted;
}

bool KIDMCPUIUiReader::FindChangeDialog(uint32 button, uint32 tabPanel, std::string& out)
{
	out.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IWindowList> windows(app, IID_IWINDOWLIST);
	if (app == nil || windows == nil)
	{
		out = "the application's window list could not be reached, so the Find/Change dialog could not be looked for";
		return false;
	}

	// FOUND BY ITS BUTTON among the dialogs a person can see (KIDMCPUiRead.h says why not by title). Shown AND on a
	//  screen: InDesign keeps some dialogs built and hidden (OnAnyScreen), and a closed Find/Change kept that way would
	//  answer for its button.
	IWindow* window = nil;
	IControlView* panelView = nil;
	const int32 count = windows->WindowCount();
	for (int32 i = 0; i < count && window == nil; ++i)
	{
		IWindow* win = windows->GetNthWindow(i);		// borrowed - no Query in the name
		if (win == nil)
			continue;
		const HWND hwnd = static_cast<HWND>(win->GetSysWindow());
		if (hwnd == nil || ::IsWindowVisible(hwnd) == FALSE || !OnAnyScreen(hwnd))
			continue;
		InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(win), UseDefaultIID());
		IControlView* const candidate = (dialog != nil) ? dialog->GetDialogPanel() : nil;
		InterfacePtr<IPanelControlData> panel(candidate, UseDefaultIID());
		if (panel == nil || panel->FindWidget(WidgetID(button)) == nil)
			continue;
		window = win;
		panelView = candidate;
	}
	if (window == nil)
	{
		out = "@open 0\n";
		return true;
	}

	std::ostringstream o;
	o << "@open 1\n@hwnd " << HwndHex(static_cast<HWND>(window->GetSysWindow())) << "\n";

	// THE TAB BY ITS PANEL'S WIDGET ID - the id the dialog's switcher keeps each tab under - and the switch the UI half's,
	//  as answer_modal_dialog action='tab' makes it (SwitchTab above, which matches captions instead).
	int32 current = -1;
	std::vector<std::string> captions;
	const int32 tabs = DialogTabs(panelView, current, &captions);
	if (tabPanel != 0)
	{
		InterfacePtr<ISelectableDialogSwitcher> switcher(panelView, UseDefaultIID());
		int32 wanted = -1;
		for (int32 i = 0; switcher != nil && i < tabs; ++i)
			if (switcher->GetPanelWidgetID(i).Get() == tabPanel)
				wanted = i;
		if (wanted < 0)
			o << "@tabfailed the dialog holds no tab under the panel " << Hex(tabPanel) << "\n";
		else if (wanted != current)
		{
			InterfacePtr<IKIDMCPTreeControl> ui(GetExecutionContextSession(), UseDefaultIID());
			const int32 now = (ui != nil) ? ui->SwitchDialogTab(panelView, wanted) : -1;
			if (now == wanted)
			{
				o << "@switched " << ((current >= 0 && current < tabs) ? TrimmedCaption(captions[current]) : std::string("?"))
				  << "\n";
				current = now;
			}
			else if (ui == nil)
				o << "@tabfailed the UI half could not be reached, and switching a tab is its job\n";
			else
				o << "@tabfailed the dialog stayed on its tab - the panel being left may have refused, as when a person "
					 "clicks the tab\n";
		}
	}
	if (current >= 0 && current < tabs)
	{
		o << "@tab " << TrimmedCaption(captions[current]) << "\n";
		// ...and the panel it is (2026-10-28, proposal 8 of another plug-in's QR run): InDesign's own tabs are its kFindChangePrefix
		// panels, a plug-in's tab (another plug-in's QR Code) is not - and under one, InDesign's search kind stays the tab shown before.
		InterfacePtr<ISelectableDialogSwitcher> shown(panelView, UseDefaultIID());
		if (shown != nil)
			o << "@tabpanel " << Hex(shown->GetPanelWidgetID(current).Get()) << "\n";
	}

	// The button, asked for again after a switch - THE ONE A PERSON CAN SEE (2026-10-25, proposal B1). The note that stood
	// here said the four are the dialog's own, outside the tabs, and that nothing relied on it - but the lookup did: each tab
	// carries its own Find Next (measured, six widgets of id 0x4907), and FindWidget gave the hidden Text tab's, greyed,
	// so a press on the Object tab was refused as greyed out while its button was live. The first match stays the answer
	// only when no copy is visible (the dialog parked, or the button hidden).
	InterfacePtr<IPanelControlData> root(panelView, UseDefaultIID());
	std::vector<IControlView*> visibleButtons;
	VisibleById(panelView, WidgetID(button), visibleButtons, 0);
	IControlView* const buttonView = !visibleButtons.empty() ? visibleButtons[0]
									 : ((root != nil) ? root->FindWidget(WidgetID(button)) : nil);
	if (buttonView != nil)
	{
		int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		if (ScreenRectOf(buttonView, x1, y1, x2, y2))
			o << "@x " << ((x1 + x2) / 2) << "\n@y " << ((y1 + y2) / 2) << "\n";
		o << "@enabled " << (buttonView->IsEnabled() ? 1 : 0) << "\n@button " << LabelOf(buttonView) << "\n";
	}

	std::vector<std::string> labels;
	VisibleLabels(panelView, labels, 0);
	for (size_t i = 0; i < labels.size(); ++i)
		o << "@label " << labels[i] << "\n";
	out = o.str();
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//  THE FRONT LAYOUT VIEW, for the model half's mark tool and Copy Selection from Task Start (2026-10-24 - the lines came
//  from KIDMCPMarkWhere::Resolve, KIDMCPMarkTool and KIDMCPRevert's CurrentSpread, where the model half asked the view
//  itself). Utils<ILayoutUIUtils>'s arrow is not checked, so Exists() comes first.
// ---------------------------------------------------------------------------------------------------------------------

bool KIDMCPUIUiReader::FrontLayoutView(IDataBase*& db, UID& spread, std::string& docName, std::string& why)
{
	db = nil;
	spread = kInvalidUID;
	docName.clear();
	why.clear();

	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> front(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	if (front == nil)
	{
		why = "no layout window is in front, so the mark has no place on the screen to photograph. "
			  "A story editor in front, or no document window at all, both arrive here.";
		return false;
	}

	InterfacePtr<ILayoutControlData> layout(front, IID_ILAYOUTCONTROLDATA);
	if (layout == nil)
	{
		why = "the front view does not answer ILayoutControlData, so it is not showing a spread";
		return false;
	}

	IDocument* const viewDoc = layout->GetDocument();
	if (viewDoc != nil)
	{
		db = ::GetDataBase(viewDoc);
		PMString name;
		viewDoc->GetName(name);
		name.SetTranslatable(kFalse);
		docName = name.GetUTF8String();
	}
	spread = layout->GetSpreadRef().GetUID();
	return true;
}

bool KIDMCPUIUiReader::FrontViewToScreen(const PMRect& pasteboard, PMRect& screen, PMRect& viewOnScreen)
{
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> front(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	if (front == nil)
		return false;

	// PASTEBOARD -> WINDOW -> SCREEN, as the canvas listing converts an item (Canvas above).
	PMRect win = pasteboard;
	front->ContentToWindowTransform(&win);
	screen = front->WindowToGlobal(win);

	// The view's own rectangle on the screen: size from the frame, position from ViewToGlobal of a rectangle at the
	// view's origin (the conversion ScreenRectOf makes).
	const PMRect frame = front->GetFrame();
	const PMRect local(0, 0, frame.Width(), frame.Height());
	viewOnScreen = front->ViewToGlobal(local);
	return true;
}

bool KIDMCPUIUiReader::RedrawFrontView()
{
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> front(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	if (front == nil)
		return false;
	// DRAWN NOW: ForceRedraw(nil, kTrue) draws the invalid region of the view here and now (IControlView.h:281-286).
	front->ForceRedraw(nil, kTrue);
	return true;
}

UID KIDMCPUIUiReader::ActiveViewSpread()
{
	ISession* const session = GetExecutionContextSession();
	IActiveContext* const active = (session != nil) ? session->GetActiveContext() : nil;
	IControlView* const view = (active != nil) ? active->GetContextView() : nil;
	if (view == nil)
		return kInvalidUID;
	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	return (layout != nil) ? layout->GetSpreadRef().GetUID() : kInvalidUID;
}

namespace
{
/** The root widget of a panel or the front dialog - reached the way Tree reaches it: a panel through the panel manager's VISIBLE
	panel, the front dialog through FrontDialogWindow - so it is the one inspect_ui tree lists. Not owned. (Split out of
	OneVisibleWidget on 2026-11-09, when LooksWrong came to need the same root.)
	@return nil when there is none; why says so. */
IControlView* RootView(const std::string& target, std::string& why, const KIDMCPWin32Kit& w32)
{
	why.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
	{
		why = "no application";
		return nil;
	}
	IControlView* root = nil;
	if (target == "dialog")
	{
		InterfacePtr<IDialogMgr> dialogMgr(app, UseDefaultIID());
		std::string parked;
		IWindow* const window = (dialogMgr != nil) ? FrontDialogWindow(app, dialogMgr, parked, w32) : nil;
		InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(window), UseDefaultIID());
		root = (dialog != nil) ? dialog->GetDialogPanel() : nil;
		if (root == nil)
		{
			why = "no dialog of InDesign's is in front with widgets to look in" + (parked.empty() ? std::string() : (" (" + parked + ")"))
				  + " - inspect_ui action=tree target=dialog says what is there";
			return nil;
		}
	}
	else
	{
		const uint32 raw = static_cast<uint32>(::strtoul(target.c_str(), nil, 0));
		InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
		if (raw == 0 || panelMgr == nil)
		{
			why = "'" + target + "' is not a panel's widgetID (inspect_ui action=panels prints them) nor 'dialog'";
			return nil;
		}
		// Not owned - no "Query" in the name (as Tree takes it).
		root = panelMgr->GetVisiblePanel(WidgetID(raw));
		if (root == nil)
		{
			why = "panel " + target + " is not on screen - panel action=show target=" + target + " brings it out";
			return nil;
		}
	}
	return root;
}

/** The one VISIBLE widget of an id under a panel or the front dialog - VisibleWidget's and DropDownList's, so "the widget"
	is found in one place (2026-10-28), under RootView's root.
	@return nil when there is none, or several; why says which. */
IControlView* OneVisibleWidget(const std::string& target, uint32 widget, std::string& why, const KIDMCPWin32Kit& w32)
{
	IControlView* const root = RootView(target, why, w32);
	if (root == nil)
		return nil;

	std::vector<IControlView*> found;
	VisibleById(root, WidgetID(widget), found, 0);
	if (found.empty())
	{
		InterfacePtr<IPanelControlData> panel(root, UseDefaultIID());
		why = std::string("no VISIBLE widget ") + Hex(widget) + " in " + target
			  + ((panel != nil && panel->FindWidget(WidgetID(widget)) != nil)
				 ? " - it is there but hidden (another tab, a folded section): show it first"
				 : " - nothing carries that id there (inspect_ui action=tree target=" + target + " lists the ids)");
		return nil;
	}
	if (found.size() > 1)
	{
		std::ostringstream o;
		o << found.size() << " visible widgets carry " << Hex(widget) << " in " << target
		  << " (a tree's rows, or one part repeated) - nothing was chosen. Their boxes on screen:";
		for (size_t i = 0; i < found.size() && i < 12; ++i)
		{
			int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
			ScreenRectOf(found[i], x1, y1, x2, y2);
			o << " " << x1 << "," << y1 << "," << x2 << "," << y2;
		}
		o << " - give the box as screen_rect (capture) or x and y (click_widget) instead.";
		why = o.str();
		return nil;
	}
	return found[0];
}
}	// anonymous namespace

/* VisibleWidget
   See IKIDMCPUiReader::VisibleWidget - the widget OneVisibleWidget finds, its box, boss and label.
*/
bool KIDMCPUIUiReader::VisibleWidget(const std::string& target, uint32 widget, int32& left, int32& top, int32& right,
									 int32& bottom, uint32& classID, std::string& label, std::string& why,
									 const KIDMCPWin32Kit& w32)
{
	left = top = right = bottom = 0;
	classID = 0;
	label.clear();
	IControlView* const view = OneVisibleWidget(target, widget, why, w32);
	if (view == nil)
		return false;
	if (!ScreenRectOf(view, left, top, right, bottom))
	{
		why = std::string("widget ") + Hex(widget) + " has no place on the screen";
		return false;
	}
	classID = ::GetClass(view).Get();
	label = LabelOf(view);
	return true;
}

/* SetWidgetText
   See IKIDMCPUiReader::SetWidgetText - the widget OneVisibleWidget finds, its ITextControlData set with notification.
*/
bool KIDMCPUIUiReader::SetWidgetText(const std::string& target, uint32 widget, const std::string& utf8, std::string& out,
									 const KIDMCPWin32Kit& w32)
{
	out.clear();
	std::string why;
	IControlView* const view = OneVisibleWidget(target, widget, why, w32);
	if (view == nil)
	{
		out = why;
		return false;
	}
	InterfacePtr<ITextControlData> text(view, UseDefaultIID());
	if (text == nil)
	{
		out = std::string("widget ") + Hex(widget) + " (boss " + Hex(::GetClass(view).Get()) + ") holds no text to type into - "
			  "inspect_ui action=tree names the field (a drop-down's edit part is its own widget)";
		return false;
	}
	PMString value;
	value.SetTranslatable(kFalse);
	value.SetUTF8String(utf8);
	text->SetString(value, kTrue /*redraw*/, kTrue /*its observers are told, as a person's typing tells them*/);
	PMString now = text->GetString();
	now.SetTranslatable(kFalse);
	// WHEN THE DIALOG TAKES IT (measured 2026-11-02 on Find/Change): its buttons light at once, and its settings follow when one of
	//  them is pressed - app.findTextPreferences.findWhat read '' after the set, and the text once Find Next had searched for it. As
	//  with a person's typing: a dialog reads its fields when it acts.
	out = std::string("set widget ") + Hex(widget) + " (boss " + Hex(::GetClass(view).Get()) + ") through its text data, its "
		  "observers told - it holds \"" + now.GetUTF8String() + "\" now. A dialog takes a field into its settings when it acts, as "
		  "with typing: Find/Change's findWhat follows at its next press.";
	return true;
}

/* OutsideParent
   See IKIDMCPUiReader::OutsideParent - QueryParentNotHolding, at the point a press without at= takes.
*/
bool KIDMCPUIUiReader::OutsideParent(const std::string& target, uint32 widget, std::string& out, const KIDMCPWin32Kit& w32)
{
	out.clear();
	std::string why;
	IControlView* const view = OneVisibleWidget(target, widget, why, w32);
	int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	if (view == nil || !ScreenRectOf(view, x1, y1, x2, y2))
		return false;
	InterfacePtr<IControlView> outside(QueryParentNotHolding(view, (x1 + x2) / 2, (y1 + y2) / 2));
	if (outside == nil || !ScreenRectOf(outside, x1, y1, x2, y2))
		return false;
	std::ostringstream o;
	o << "parent " << Hex(outside->GetWidgetID().Get()) << " (boss " << Hex(::GetClass(outside).Get()) << ") at screen(" << x1 << ","
	  << y1 << "," << x2 << "," << y2 << ")";
	out = o.str();
	return true;
}

/* PressWatchBegin, PressWatchEnd
   See IKIDMCPUiReader::PressWatchBegin. The widget found again at the end: a press can take it away (KIDMCPUIPressWatch.h).
*/

bool KIDMCPUIUiReader::PressWatchBegin(const std::string& target, uint32 widget, const KIDMCPWin32Kit& w32)
{
	return false;		// click_widget's press watch is the MCP edition's
}

void KIDMCPUIUiReader::PressWatchEnd(const std::string& target, uint32 widget, std::string& heard, const KIDMCPWin32Kit& w32)
{
}

/* DropDownList
   See IKIDMCPUiReader::DropDownList - the entries as DropDownEntries lists them under a row (translated, as the list
   shows them), and the one chosen as StateOf names it.
*/
/* WhatIsAt
   See IKIDMCPUiReader::WhatIsAt.
*/
namespace
{
	/** A code point as UTF-8, the invisible ones spelled: the words go to a person and to a model, and a line break would break the line. */
	void AppendSeen(std::string& out, uint32 cp)
	{
		if (cp == 0x0D || cp == 0x0A)
			out += "\\r";
		else if (cp == 0x09)
			out += "\\t";
		else if (cp < 0x20 || cp == 0xFEFF || (cp >= 0x2000 && cp <= 0x200F) || (cp >= 0xD800 && cp <= 0xF8FF))
		{
			char code[16];
			::sprintf_s(code, "<U+%04X>", cp);
			out += code;
		}
		else if (cp < 0x80)
			out += static_cast<char>(cp);
		else if (cp < 0x800)
		{
			out += static_cast<char>(0xC0 | (cp >> 6));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
		else if (cp < 0x10000)
		{
			out += static_cast<char>(0xE0 | (cp >> 12));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
		else
		{
			out += static_cast<char>(0xF0 | (cp >> 18));
			out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
	}

	/** The widgets from the outermost in, the deepest last: what a press there meets. The last few: what stands above a panel's root is only the
		palette's own furniture. */
	void WidgetsAt(IControlView* deepest, std::ostringstream& text)
	{
		std::vector<std::string> lines;
		InterfacePtr<IControlView> at(deepest, UseDefaultIID());
		for (int32 levels = 0; at != nil && levels < 32; ++levels)
		{
			int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
			ScreenRectOf(at, x1, y1, x2, y2);
			std::ostringstream row;
			row << Hex(at->GetWidgetID().Get()) << "\tboss " << Hex(::GetClass(at).Get()) << "\t" << x1 << "," << y1 << "," << x2 << "," << y2
				<< "\t" << (at->IsVisible() ? "" : "hidden ") << (at->IsEnabled() ? "" : "greyed ") << StateOf(at);
			const std::string label = LabelOf(at);
			if (!label.empty())
				row << " \"" << label << "\"";
			lines.push_back(row.str());
			InterfacePtr<IWidgetParent> parentOf(at, UseDefaultIID());
			IPMUnknown* const parent = (parentOf != nil) ? parentOf->GetParent() : nil;		// not counted (KeyFocus's note)
			InterfacePtr<IControlView> up(parent, UseDefaultIID());
			at.reset(up.forget());
		}
		const size_t kShown = 8;
		const size_t shown = (lines.size() < kShown) ? lines.size() : kShown;
		text << "the widgets there, from the outermost in (widgetID, boss, box in SCREEN pixels, state and label)";
		if (lines.size() > shown)
			text << " - the " << shown << " nearest of " << lines.size();
		text << ":\r\n";
		for (size_t i = shown; i-- > 0; )
			text << "  " << lines[i] << "\r\n";
	}

	/** On a layout view: the page, the frontmost item, the character. READS ONLY, AND COMPOSES NOTHING: HitTestFrame's composeFirst is kFalse, so a frame not
		composed up to there says so rather than a question changing the document. */
	void LayoutAt(IControlView* view, int32 x, int32 y, std::ostringstream& text)
	{
		InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
		IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
		IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
		if (db == nil)
		{
			text << "a layout view with no document.\r\n";
			return;
		}
		PMPoint where((PMReal)x, (PMReal)y);
		where = view->GlobalToWindow(where);
		view->WindowToContentTransform(&where);

		PMString docName;
		doc->GetName(docName);
		docName.SetTranslatable(kFalse);
		text << "a layout view of \"" << docName.GetUTF8String() << "\", pasteboard(" << ::ToDouble(where.X()) << "," << ::ToDouble(where.Y()) << ")";
		InterfacePtr<IPanorama> panorama(view, UseDefaultIID());
		if (panorama != nil)
			text << ", zoom " << ::ToDouble(panorama->GetXScaleFactor()) * 100.0 << "%";
		text << "\r\n";

		// The page under the point, of all the spreads: the view can show several.
		InterfacePtr<IPageList> pages(doc, UseDefaultIID());
		InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
		bool onPage = false;
		const int32 spreadCount = (spreads != nil) ? spreads->GetSpreadCount() : 0;
		for (int32 s = 0; pages != nil && s < spreadCount && !onPage; ++s)
		{
			InterfacePtr<ISpread> spread(spreads->QueryNthSpread(s), UseDefaultIID());
			const int32 pageCount = (spread != nil) ? spread->GetNumPages() : 0;
			for (int32 p = 0; p < pageCount && !onPage; ++p)
			{
				const UID pageUid = spread->GetNthPageUID(p);
				InterfacePtr<IGeometry> pageGeo(db, pageUid, UseDefaultIID());
				if (pageGeo == nil)
					continue;
				PMRect box = pageGeo->GetStrokeBoundingBox();
				::TransformInnerRectToPasteboard(pageGeo, &box);
				if (!box.PointIn(where))
					continue;
				onPage = true;
				PMString label;
				pages->GetPageString(pageUid, &label, kFalse, kFalse);
				label.SetTranslatable(kFalse);
				text << "on page " << label.GetUTF8String() << " (u" << std::hex << pageUid.Get() << std::dec << "), " << ::ToDouble(where.X() - box.Left()) << "pt,"
					 << ::ToDouble(where.Y() - box.Top()) << "pt from its top-left\r\n";
			}
		}
		if (!onPage)
			text << "on no page: the pasteboard\r\n";

		// The item: what is frontmost there, as a press with the selection tool's solid rule sees it (SnpHitTestFrame).
		InterfacePtr<ILayoutControlViewHelper> helper(view, UseDefaultIID());
		InterfacePtr<IGeometry> hit(helper != nil ? static_cast<IGeometry*>(helper->QueryHitTestPageItemOnVisibleSpreadsNew(where, kSolidHitTestHandlerBoss, IGeometry::kDefaultIID)) : nil);
		if (hit == nil)
		{
			text << "no page item there.\r\n";
			return;
		}

		// From the item up to the layer it is on, and the first frame on the way.
		InterfacePtr<IGraphicFrameData> frame;
		InterfacePtr<IHierarchy> at(hit, UseDefaultIID());
		for (int32 levels = 0; at != nil && levels < 12; ++levels)
		{
			InterfacePtr<ISpreadLayer> layer(at, UseDefaultIID());
			if (layer != nil)
			{
				InterfacePtr<IDocumentLayer> docLayer(layer->QueryDocLayer());
				if (docLayer != nil)
				{
					PMString name = docLayer->GetName();
					name.SetTranslatable(kFalse);
					text << "on layer \"" << name.GetUTF8String() << "\"\r\n";
				}
				break;
			}
			const UID uid = ::GetUID(at);
			text << (levels == 0 ? "the frontmost item: u" : "  inside u") << std::hex << uid.Get() << std::dec << " (scripting id " << uid.Get() << "), class "
				 << Hex(db->GetClass(uid).Get());
			InterfacePtr<IPageItemName> itemName(at, UseDefaultIID());
			if (itemName != nil)
			{
				PMString name = itemName->GetPageItemName();
				name.SetTranslatable(kFalse);
				if (!name.IsEmpty())
					text << ", named \"" << name.GetUTF8String() << "\"";
			}
			text << "\r\n";
			if (frame == nil)
				frame.reset(static_cast<IGraphicFrameData*>(at->QueryInterface(IID_IGRAPHICFRAMEDATA)));
			InterfacePtr<IHierarchy> up(at->QueryParent());
			at.reset(up.forget());
		}

		// The character.
		if (frame == nil)
			return;
		const UID textUid = frame->GetTextContentUID();
		InterfacePtr<IMultiColumnTextFrame> columns(db, textUid, UseDefaultIID());
		InterfacePtr<ITextModel> model(columns != nil ? columns->QueryTextModel() : nil);
		if (model == nil)
			return;
		TextIndex nextLine = kInvalidTextIndex;
		const PMReal hitIndex = columns->HitTestFrame(where, kFalse /*compose nothing*/, &nextLine, kFalse /*tables and footnotes too*/);
		const TextIndex index = ::ToInt32(::Floor(hitIndex));
		const int32 total = model->TotalLength();
		const UID storyUid = ::GetUID(model);
		text << "its text: story u" << std::hex << storyUid.Get() << std::dec << " (scripting id " << storyUid.Get() << ")";
		if (index < 0 || index >= total)
		{
			text << " - no character: the frame is not composed up to here, or holds none. Nothing was composed to ask.\r\n";
			return;
		}
		const TextIndex first = (index >= 8) ? index - 8 : 0;
		const TextIndex last = (index + 9 < total) ? index + 9 : total;
		std::string before, exact, after;
		TextIterator characters(model, first);
		for (TextIndex i = first; i < last; ++i, ++characters)
			AppendSeen(i < index ? before : (i == index ? exact : after), static_cast<uint32>((*characters).GetValue()));
		const bool body = index < model->GetPrimaryStoryThreadSpan();
		text << ", the character nearest the point is index " << index << (body ? "" : " (in a table cell or a footnote of the story)") << ": [" << exact << "] in \"" << before
			 << "[" << exact << "]" << after << "\"";
		if (body)
			text << " - app.activeDocument.stories.itemByID(" << storyUid.Get() << ").characters[" << index << "]";
		text << "\r\n";
	}
}

namespace
{
	/** The window of this process highest at a point, whatever stands over it: from the top of the Z-order, then down its children. What takes no press (the title and the
		recording effects over InDesign, a floating dock's shadow, a tooltip) is passed over, as WindowFromPoint passes them. */
	HWND OwnWindowAt(const POINT& point)
	{
		const DWORD own = ::GetCurrentProcessId();
		for (HWND h = ::GetTopWindow(nil); h != nil; h = ::GetWindow(h, GW_HWNDNEXT))
		{
			DWORD pid = 0;
			::GetWindowThreadProcessId(h, &pid);
			RECT r = { 0, 0, 0, 0 };
			if (pid != own || ::IsWindowVisible(h) == FALSE || ::IsIconic(h) != FALSE || ::GetWindowRect(h, &r) == FALSE || ::PtInRect(&r, point) == FALSE
				|| (::GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0)
				continue;
			wchar_t cls[64] = { 0 };
			::GetClassNameW(h, cls, 64);
			if (::wcscmp(cls, L"OWL.ShadowView") == 0 || ::wcscmp(cls, L"tooltips_class32") == 0)
				continue;
			HWND at = h;
			for (int32 levels = 0; levels < 32; ++levels)
			{
				POINT inside = point;
				::ScreenToClient(at, &inside);
				const HWND child = ::ChildWindowFromPointEx(at, inside, CWP_SKIPINVISIBLE);
				if (child == nil || child == at)
					break;
				at = child;
			}
			return at;
		}
		return nil;
	}
}

namespace
{
/** The layout view a widget found under a point belongs to (2026-12-11): the view itself, the one inside a split window's second
	pane, or the view a widget lies inside - the type tool puts a text editor of its own (kTextEditorBoss) over the words being
	edited, so the point there named that widget, and the layout's readers (PointOnLayout - a double or middle click there was told
	nowhere - and WhatIsAt) took it for no layout. Nil for a ruler, a scroll bar, anything beside the view. */
IControlView* LayoutViewAt(IControlView* under)
{
	IControlView* at = under;
	for (int32 up = 0; at != nil && up < 8; ++up)
	{
		if (at->GetWidgetID() == kLayoutWidgetID)
			return at;
		if (at->GetWidgetID() == kLayoutSecondaryPanelWidgetID)
		{
			InterfacePtr<IPanelControlData> second(at, UseDefaultIID());
			return (second != nil) ? second->FindWidget(kLayoutWidgetID) : nil;
		}
		InterfacePtr<IWidgetParent> parentOf(at, UseDefaultIID());
		IPMUnknown* const parent = (parentOf != nil) ? parentOf->GetParent() : nil;		// not counted (IWidgetParent.h)
		InterfacePtr<IControlView> parentView(parent, UseDefaultIID());
		at = parentView.get();		// a widget of the window's, alive while the window is, as FindWidget's answers are
	}
	return nil;
}
}

bool KIDMCPUIUiReader::WhatIsAt(int32 x, int32 y, std::string& out, const KIDMCPWin32Kit& w32)
{
	std::ostringstream text;
	text << "at screen(" << x << "," << y << "): ";

	POINT point;
	point.x = x;
	point.y = y;
	// WHAT A PRESS WOULD REACH, AND WHAT INDESIGN HAS THERE, WHICH ARE TWO QUESTIONS. A picture of InDesign's window is drawn whatever stands over it, so a point read off one is
	//  asked of InDesign (the first live run: a terminal stood over the canvas, and that was all it said). What is in front is said first: a press goes to that.
	const HWND front = ::WindowFromPoint(point);
	DWORD frontPid = 0;
	if (front != nil)
		::GetWindowThreadProcessId(front, &frontPid);
	const bool covered = front != nil && frontPid != ::GetCurrentProcessId();
	if (covered)
		text << "ANOTHER PROGRAM's window stands in front here - " << OtherProgramsWindow(::GetAncestor(front, GA_ROOT))
			 << " - and a press here goes to it. Under it:\r\n";
	const HWND hit = (front != nil && !covered) ? front : OwnWindowAt(point);
	if (hit == nil)
	{
		out = text.str() + "no window of InDesign's stands there.";
		return true;
	}
	const HWND root = ::GetAncestor(hit, GA_ROOT);
	text << "InDesign's window " << HwndHex(hit) << " class=" << w32.fClassOf(hit);
	if (root != hit)
		text << ", in " << HwndHex(root) << " class=" << w32.fClassOf(root);
	text << " title=\"" << w32.fTextOf(root) << "\"\r\n";

	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
	{
		out = text.str() + "no application to ask for its widgets.";
		return true;
	}

	IControlView* start = nil;			// the panel or the dialog holding the point
	std::string pressTarget;

	// A panel: its palette holds the window there. Of several the smallest (a tab group's shown one, inside what holds it).
	InterfacePtr<IPanelMgr> panelMgr(app->QueryPanelManager());
	std::map<uint32, std::string> shown;
	if (panelMgr != nil && ShownPanels(shown))
	{
		long long bestArea = 0;
		for (std::map<uint32, std::string>::const_iterator s = shown.begin(); s != shown.end(); ++s)
		{
			IControlView* const panel = panelMgr->GetVisiblePanel(WidgetID(s->first));
			const HWND palette = PaletteHwnd(panelMgr, panel);
			if (palette == nil || (palette != hit && ::IsChild(palette, hit) == FALSE))
				continue;
			int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
			if (!ScreenRectOf(panel, x1, y1, x2, y2) || x < x1 || x >= x2 || y < y1 || y >= y2)
				continue;
			const long long area = static_cast<long long>(x2 - x1) * (y2 - y1);
			if (start == nil || area < bestArea)
			{
				start = panel;
				bestArea = area;
				pressTarget = "panel:" + Hex(s->first);
			}
		}
		if (start != nil)
			text << "in the panel \"" << shown[static_cast<uint32>(start->GetWidgetID().Get())] << "\"\r\n";
	}

	// A dialog, by the window it is drawn in.
	if (start == nil)
	{
		InterfacePtr<IWindowList> windows(app, IID_IWINDOWLIST);
		const int32 count = (windows != nil) ? windows->WindowCount() : 0;
		for (int32 i = 0; i < count && start == nil; ++i)
		{
			IWindow* const win = windows->GetNthWindow(i);		// borrowed - no Query in the name
			if (win == nil)
				continue;
			const HWND winHwnd = static_cast<HWND>(win->GetSysWindow());
			if (winHwnd == nil || ::GetAncestor(winHwnd, GA_ROOT) != root)
				continue;
			InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(win), UseDefaultIID());
			if (dialog != nil && dialog->GetDialogPanel() != nil)
			{
				start = dialog->GetDialogPanel();
				pressTarget = "dialog";
				text << "in a dialog of InDesign's\r\n";
			}
		}
	}

	// A layout window: the one under the point - which the SDK can say only of what the pointer could reach, so one covered by another application is asked of the front view.
	IControlView* layoutView = nil;
	InterfacePtr<IControlView> frontView;
	Utils<IWindowUtils> windowUtils;
	if (start == nil && covered)
	{
		Utils<ILayoutUIUtils> layoutUiUtils;
		frontView.reset(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
		int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		if (frontView != nil && ScreenRectOf(frontView, x1, y1, x2, y2) && x >= x1 && x < x2 && y >= y1 && y < y2)
			layoutView = frontView;
	}
	else if (start == nil && windowUtils.Exists())
	{
		GSysPoint global;
		global.x = x;
		global.y = y;
		InterfacePtr<IWindow> window(windowUtils->QueryWindowUnderPoint(global, kFalse));
		if (window != nil)
		{
			InterfacePtr<IDocumentPresentation> presentation(window, UseDefaultIID());
			InterfacePtr<IPanelControlData> windowPanel(presentation, UseDefaultIID());
			IControlView* const primary = (windowPanel != nil) ? windowPanel->FindWidget(kLayoutWidgetID) : nil;
			if (primary != nil)
			{
				// As another plug-in's code: the primary view converts the point, FindWidget answers which widget - the view (of either pane of a split window),
				// the second pane's panel (whose view is inside it), or a ruler or a scroll bar, which are widgets like any other.
				start = primary;
				const PMPoint inWindow = primary->GlobalToWindow(PMPoint((PMReal)x, (PMReal)y));
				SysPoint windowPoint;
				windowPoint.x = ::ToInt32(inWindow.X());
				windowPoint.y = ::ToInt32(inWindow.Y());
				IControlView* const under = windowPanel->FindWidget(windowPoint);
				if (under != nil)
				{
					layoutView = LayoutViewAt(under);
					if (layoutView == nil)
						start = under;
				}
			}
		}
	}

	if (layoutView != nil)
	{
		LayoutAt(layoutView, x, y, text);
		out = text.str();
		return true;
	}
	if (start == nil)
	{
		text << "no panel, dialog or layout view of InDesign's names this place: a menu, a tooltip, its frame or something a plug-in drew in a window of its own. "
				"Its window, when it is one of InDesign's, is photographed by its handle (capture target='list'); read_text reads its words.\r\n";
		out = text.str();
		return true;
	}

	// The deepest widget at the point.
	IControlView* deepest = start;
	InterfacePtr<IPanelControlData> panelData(start, UseDefaultIID());
	if (panelData != nil)
	{
		const PMPoint inWindow = start->GlobalToWindow(PMPoint((PMReal)x, (PMReal)y));
		SysPoint windowPoint;
		windowPoint.x = ::ToInt32(inWindow.X());
		windowPoint.y = ::ToInt32(inWindow.Y());
		IControlView* const under = panelData->FindWidget(windowPoint);
		if (under != nil)
			deepest = under;
	}
	WidgetsAt(deepest, text);
	if (!pressTarget.empty())
		text << "to press it: click_widget target='" << pressTarget << "' widget=" << Hex(deepest->GetWidgetID().Get()) << "\r\n";
	out = text.str();
	return true;
}

bool KIDMCPUIUiReader::DropDownList(const std::string& target, uint32 widget, int32& selected,
									std::vector<std::string>& entries, std::vector<int32>& disabled, std::string& why,
									const KIDMCPWin32Kit& w32)
{
	selected = -1;
	entries.clear();
	disabled.clear();
	IControlView* const view = OneVisibleWidget(target, widget, why, w32);
	if (view == nil)
		return false;
	InterfacePtr<IDropDownListController> drop(view, UseDefaultIID());
	InterfacePtr<IStringListControlData> list(view, UseDefaultIID());
	if (drop == nil || list == nil)
	{
		why = std::string("widget ") + Hex(widget) + " is not a drop-down list (no IDropDownListController with its "
			  "IStringListControlData) - menu_item with widget chooses a row of a drop-down's list";
		return false;
	}
	selected = drop->GetSelected();
	const int32 count = list->Length();
	for (int32 i = 0; i < count; ++i)
	{
		PMString shown = list->GetString(i);
		shown.Translate();
		entries.push_back(shown.GetUTF8String());
		if (!list->IsEnabled(i))
			disabled.push_back(i);
	}
	return true;
}

/* MeasureText
   See IKIDMCPUiReader::MeasureText. Measured the two ways InDesign's own UI does - the context-free PMMeasureString
   (what PMEllipsizeString measures with inside) and PMMeasureStringDroverized (what
   a DV_Draw panel draws with) - with the ampersand left as it is (no mnemonic underline), as a label shows it.
*/
bool KIDMCPUIUiReader::MeasureText(const std::string& text, const std::string& font, std::string& out)
{
	out.clear();
	if (font != "palette" && font != "dialog")
	{
		out = "font is palette (what panels draw in) or dialog - not '" + font + "'";
		return false;
	}
	InterfacePtr<IInterfaceFonts> fonts(GetExecutionContextSession(), UseDefaultIID());
	if (fonts == nil)
	{
		out = "InDesign's interface fonts could not be reached (IInterfaceFonts on the session)";
		return false;
	}
	const InterfaceFontInfo& info = fonts->GetFont(font == "palette" ? kPaletteWindowSystemScriptFontId
																	 : kDialogWindowSystemScriptFontId);
	PMString str;
	str.SetUTF8String(text);
	str.SetTranslatable(kFalse);
	PMString dots("...", PMString::kDontTranslateDuringCall);
	dots.Translate();
	const PMPoint plain = StringUtils::PMMeasureString(str, info, kFalse);
	const PMPoint drover = StringUtils::PMMeasureStringDroverized(str, info, kFalse);
	// The two PMEllipsizeString measures its band with - convertAmpersand on, as it measures them.
	const PMReal dotsW = StringUtils::PMMeasureString(dots, info, kTrue).X();
	const PMReal emptyW = StringUtils::PMMeasureString(PMString(), info, kTrue).X();

	std::ostringstream o;
	o.setf(std::ios::fixed);
	o.precision(2);
	o << "\"" << text << "\" in the " << font << " font ("
	  << (font == "palette" ? "kPaletteWindowSystemScriptFontId" : "kDialogWindowSystemScriptFontId") << "):\n"
	  << "  PMMeasureString            " << ::ToDouble(plain.X()) << " x " << ::ToDouble(plain.Y()) << "\n"
	  << "  PMMeasureStringDroverized  " << ::ToDouble(drover.X()) << " x " << ::ToDouble(drover.Y()) << "\n"
	  << "  \"...\" " << ::ToDouble(dotsW) << ", \"\" " << ::ToDouble(emptyW)
	  << " - PMEllipsizeString never returns for a width above " << ::ToDouble(dotsW) << " and below "
	  << ::ToDouble(dotsW + emptyW) << " (its loop measures the empty string as " << ::ToDouble(emptyW)
	  << "). A width with a fraction in it can land there - a whole width cannot when "
		 "these are whole.";
	out = o.str();
	return true;
}

/* FrontDialogHandle
   See IKIDMCPUiReader::FrontDialogHandle - the window VisibleWidget's target='dialog' reads, found the same way.
*/
bool KIDMCPUIUiReader::FrontDialogHandle(std::string& handle, std::string& why, const KIDMCPWin32Kit& w32)
{
	handle.clear();
	why.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IDialogMgr> dialogMgr(app, UseDefaultIID());
	std::string parked;
	IWindow* const window = (app != nil && dialogMgr != nil) ? FrontDialogWindow(app, dialogMgr, parked, w32) : nil;
	const HWND hwnd = (window != nil) ? static_cast<HWND>(window->GetSysWindow()) : nil;
	if (hwnd == nil)
	{
		why = "no dialog of InDesign's is in front" + (parked.empty() ? std::string() : (" (" + parked + ")"));
		return false;
	}
	handle = HwndHex(hwnd);
	return true;
}

/* DialogDefault
   See IKIDMCPUiReader::DialogDefault. The dialog is found the way Tree's dialog branch finds it - by its handle among
   the application's dialogs, shown or hidden (NamedDialogWindow), or the front one (FrontDialogWindow) - so that what
   answer_modal_dialog enter presses is a window a listing named.
   IDialog::PressDefaultButton IS THE DIALOG'S OWN PRESS (IDialog.h: "Press the default button, if any. If none, simply
    cancel and close the dialog") - and that second half is why a dialog with no default button is refused here rather
    than pressed: enter would CANCEL it. Measured nowhere in the SDK (no caller) - first used here (2026-10-27).
*/
bool KIDMCPUIUiReader::DialogDefault(const std::string& dialogHwnd, bool press, std::string& out, const KIDMCPWin32Kit& w32)
{
	out.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IDialogMgr> dialogMgr(app, UseDefaultIID());
	if (app == nil || dialogMgr == nil)
	{
		out = std::string(kKIDMCPNotTheDialogManagers) + ": no dialog manager to ask";
		return false;
	}

	std::string why;
	IWindow* window = nil;
	if (!dialogHwnd.empty())
		window = NamedDialogWindow(app, dialogHwnd, std::string(), why, w32);
	else
	{
		std::string parked;
		window = FrontDialogWindow(app, dialogMgr, parked, w32);
	}
	InterfacePtr<IDialog> dialog(static_cast<IPMUnknown*>(window), UseDefaultIID());
	IControlView* const panelView = (dialog != nil) ? dialog->GetDialogPanel() : nil;
	if (window == nil || dialog == nil || panelView == nil)
	{
		// NOT why's listing of every dialog: the caller answers this window another way, and says nothing of this.
		out = std::string(kKIDMCPNotTheDialogManagers) + " (no dialog of the application's with a panel of widgets is "
			  + (dialogHwnd.empty() ? std::string("in front") : ("the window " + dialogHwnd)) + ")";
		return false;
	}

	const WidgetID defaultID = dialog->GetDefaultButton();
	IControlView* const button = DefaultButtonView(dialog, panelView);
	const std::string label = (button != nil) ? LabelOf(button) : std::string();

	if (!press)
	{
		// (No count of the modal dialogs: IDialogMgr::GetModalDialogCnt sits in the header's "Internal Use" section,
		//  IDialogMgr.h - KIDMCP goes to Exchange and calls nothing marked internal. list_modal_dialogs counts them.)
		std::ostringstream o;
		o << "open=" << (dialog->IsOpen() ? 1 : 0) << " modal=" << (dialogMgr->IsModalDialogOpen() ? 1 : 0)
		  << " default=\"" << label << "\"";
		out = o.str();
		return true;
	}

	if (defaultID == kInvalidWidgetID)
	{
		out = "NOTHING PRESSED - this dialog has no default button (IDialog::GetDefaultButton), and IDialog::PressDefaultButton "
			  "would then CANCEL it. Press the button you mean by its label: answer_modal_dialog label=...";
		return false;
	}
	if (button == nil)
	{
		out = "NOTHING PRESSED - its default button (widget " + Hex(defaultID.Get()) + ") is not one widget this can find "
			  "(several visible ones, or none). Press the button you mean by its label: answer_modal_dialog label=...";
		return false;
	}
	if (!button->IsEnabled())
	{
		out = "NOTHING PRESSED - its default button \"" + label + "\" is greyed, so a person's press would do nothing either. "
			  "Fill in what the dialog needs first (inspect_ui action='tree' target='dialog').";
		return false;
	}

	dialog->PressDefaultButton();
	out = "pressed its default button \"" + label + "\" through IDialog::PressDefaultButton - the dialog manager's own press, "
		  "what Return stands for in a one-line field (not a Return posted to the window: that hid another plug-in's dialog without "
		  "closing it, 2026-10-27)";
	return true;
}


/* FrontBookFile / BookSelection (2026-11-02, app.kesFrontBook and book.kesSelectedBookContents) - KIDMCPUIBookPanel's. */
bool KIDMCPUIUiReader::FrontBookFile(IDFile& outFile)
{
	return KIDMCPUIBookPanel::FrontBookFile(outFile);
}

bool KIDMCPUIUiReader::BookSelection(const IDFile& bookFile, std::vector<UID>& outContents, int32& outTotal)
{
	return KIDMCPUIBookPanel::BookSelection(bookFile, outContents, outTotal);
}


/* PanelPlacement (2026-11-02, panel.kesPlacement / kesIconic / kesClosed)
   The scripting Panel (kPanelScriptBoss) carries the panel's name in IStringData, and the panel manager answers that name with
   the panel (GetPanelFromPanelName - not AddRef'd, as GetPanelFromWidgetID is not). The place is the panels listing's own
   (PalettePlace), so the two never disagree; the column's icon mode and the container's closed mark are asked of the palette
   tree as PalettePlace asks them, each step checked before the next (PaletteRefUtils.h says nothing of an invalid PaletteRef). */
namespace
{
/* A panel's name as a person reads it: a menu's "(&P)" and "&" and a trailing "..." or space left out - and, `folded`, ASCII letters
   in lower case (a name a caller typed: "tools" for "Tools"). PanelPlacement's and PanelsNamed's one comparison. */
std::string PlainPanelName(std::string s, bool folded)
{
	for (size_t at = s.find("(&"); at != std::string::npos && at + 3 < s.size() + 1; at = s.find("(&"))
	{
		const size_t close = s.find(')', at);
		if (close == std::string::npos || close > at + 4)
			break;
		s.erase(at, close - at + 1);
	}
	s.erase(std::remove(s.begin(), s.end(), '&'), s.end());
	while (!s.empty() && (s.back() == '.' || s.back() == ' '))
		s.pop_back();
	if (folded)
		for (size_t i = 0; i < s.size(); ++i)
			if (s[i] >= 'A' && s[i] <= 'Z')
				s[i] = static_cast<char>(s[i] - 'A' + 'a');
	return s;
}

/* The caption on the tab of the panel the list's entry stands for - "" when it has no palette. */
std::string TabLabelOf(IPanelMgr* panelMgr, const UID& uid)
{
	IDataBase* const panelDB = ::GetDataBase(panelMgr);
	if (panelDB == nil || uid == kInvalidUID)
		return std::string();
	InterfacePtr<IControlView> view(panelDB, uid, UseDefaultIID());
	const PaletteRef container = (view != nil) ? panelMgr->GetPaletteRefContainingPanel(view) : PaletteRef();
	if (!container.IsValid())
		return std::string();
	PMString label = PaletteRefUtils::GetPaletteLabel(container);
	label.SetTranslatable(kFalse);
	return label.GetUTF8String();
}

/* Every panel of the list the plain `want` names - its key as it is, translated whole, or by its last part - with the name the
   panels listing shows. */
void PanelsMatching(IPanelMgr* panelMgr, const std::string& want, bool folded, std::vector<WidgetID>& outIDs, std::vector<std::string>& outShown)
{
	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID uid;
		ActionID action;
		WidgetID widgetID;
		PMString raw;
		if (!panelMgr->GetNthPanelInfo(i, uid, &action, &widgetID, &raw))
			continue;
		bool composite = false;
		const std::string key = raw.GetUTF8String();
		// AN ENTRY WITH NO NAME (2026-12-09, measured with a C++ probe: the 13 HTML extension panels - PDF Comments, Media,
		//  Version History, CC Libraries, Learn, Home ...): the panel list holds "" for them, and their name is on their tab
		//  alone - the name the scripting Panel carries. panel.kesClosed refused them as naming no panel until this.
		const std::string shown = key.empty() ? TabLabelOf(panelMgr, uid) : TranslatedPanelName(raw, composite);
		if (shown.empty())
			continue;
		const size_t gt = shown.rfind(" > ");
		const std::string last = (gt == std::string::npos) ? shown : shown.substr(gt + 3);
		if (want == PlainPanelName(key, folded) || want == PlainPanelName(shown, folded) || want == PlainPanelName(last, folded))
		{
			outIDs.push_back(widgetID);
			outShown.push_back(shown);
		}
	}
}

/* The panel a scripting Panel (kPanelScriptBoss) stands for - PanelPlacement's and SetPanelIconic's one finding - not AddRef'd, as
   the panel manager's answers are not; nil when it names none. */
IControlView* PanelOfScript(IPMUnknown* panelScript, IPanelMgr* panelMgr)
{
	InterfacePtr<IStringData> name(panelScript, IID_ISTRINGDATA);
	if (name == nil || panelMgr == nil || name->Get().IsEmpty())
		return nil;
	IControlView* panel = panelMgr->GetPanelFromPanelName(name->Get());
	// NOT BY THAT NAME ALONE (measured 2026-11-02: every panel, the shown Tools one too, read "" so): the panel list holds
	//  untranslated keys ("StylesSubmenu:CharStyles_Menu" - TranslatedPanelName above) and the scripting Panel a translated name
	//  ("Character Styles"). So the list is walked and each key compared as it is, translated whole, and by its last part - a menu's
	//  "&" and "(&P)" and a trailing "..." left out of both sides (PanelsMatching - the panel tool's name finds them the same way).
	if (panel == nil && ::GetDataBase(panelMgr) != nil)
	{
		std::vector<WidgetID> ids;
		std::vector<std::string> shown;
		PanelsMatching(panelMgr, PlainPanelName(name->Get().GetUTF8String(), false), false, ids, shown);
		if (!ids.empty())
			panel = panelMgr->GetPanelFromWidgetID(ids.front());
	}
	// A book's panel is named for the book's file ("bookA.indb", measured): found by the book it shows.
	if (panel == nil)
		panel = KIDMCPUIBookPanel::PanelOfBookNamed(name->Get().GetUTF8String());
	return panel;
}
}	// anonymous namespace

bool KIDMCPUIUiReader::PanelPlacement(IPMUnknown* panelScript, std::string& outPlace, bool& outIcons, bool& outClosed)
{
	outPlace.clear();
	outIcons = false;
	outClosed = false;
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = PanelOfScript(panelScript, panelMgr);
	if (panel == nil)
		return false;

	InterfacePtr<IKIDMCPWindowQuery> windows(GetExecutionContextSession(), UseDefaultIID());
	outPlace = (windows != nil) ? windows->PalettePlace(panel) : std::string();

	const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panel);
	if (container.IsValid())
	{
		outClosed = PaletteRefUtils::GetIsClosed(container) ? true : false;
		const PaletteRef group = PaletteRefUtils::GetParentOfPalette(container);
		const PaletteRef column = group.IsValid() ? PaletteRefUtils::GetParentOfPalette(group) : PaletteRef();
		if (column.IsValid() && PaletteRefUtils::IsTabPane(column))
			outIcons = (PaletteRefUtils::GetTabPaneMode(column) == PaletteRefUtils::kIcon_TabPaneMode);
	}
	// THE WORDS AND THE FLAG AGREE (2026-11-02, the first run): PalettePlace says "toolbar" / "controlbar" and no more, and the
	//  Control panel, closed, read "controlbar" beside kesClosed true.
	if (outClosed && outPlace.find(" closed") == std::string::npos)
		outPlace += " closed";
	return true;
}


/* SetPanelIconic (2026-11-10, panel.kesIconic set)
   See IKIDMCPUiReader::SetPanelIconic. The column is asked as PanelPlacement asks it; the mode set as the panel tool's fold and
   show set it (KIDMCPUIWindows ShowPanel - SetTabPaneMode, then the layout run, then read back). A closed panel's column is left
   alone: its tab group may stand there with the panels of others (the closed mark is the
   group's). */
bool KIDMCPUIUiReader::SetPanelIconic(IPMUnknown* panelScript, bool iconic, std::string& why)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = PanelOfScript(panelScript, panelMgr);
	if (panel == nil)
	{
		why = "it names no panel InDesign has";
		return false;
	}
	const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panel);
	const PaletteRef group = container.IsValid() ? PaletteRefUtils::GetParentOfPalette(container) : PaletteRef();
	const PaletteRef column = group.IsValid() ? PaletteRefUtils::GetParentOfPalette(group) : PaletteRef();
	if (container.IsValid() && (PaletteRefUtils::GetIsClosed(container) || (group.IsValid() && PaletteRefUtils::GetIsClosed(group))))
	{
		why = "the panel is closed - open it first (panel.visible = true)";
		return false;
	}
	if (!column.IsValid() || !PaletteRefUtils::IsTabPane(column))
	{
		why = "the panel stands in no column that folds into icons (the Tools and Control panels have none)";
		return false;
	}
	const PaletteRefUtils::TabPaneMode want = iconic ? PaletteRefUtils::kIcon_TabPaneMode : PaletteRefUtils::kExpanded_TabPaneMode;
	if (PaletteRefUtils::GetTabPaneMode(column) != want)
	{
		PaletteRefUtils::SetTabPaneMode(column, want);
		PaletteRefUtils::ForcePaletteSystemToPerformLayout();
	}
	if (PaletteRefUtils::GetTabPaneMode(column) != want)
	{
		why = std::string("InDesign did not ") + (iconic ? "fold its column into icons" : "unfold its column");
		return false;
	}
	return true;
}

/* BringBookToFront / SelectBookContents (2026-11-10, app.kesFrontBook and book.kesSelectedBookContents set) -
   KIDMCPUIBookPanel's. */
bool KIDMCPUIUiReader::BringBookToFront(const IDFile& bookFile, std::string& why)
{
	return KIDMCPUIBookPanel::BringToFront(bookFile, why);
}

bool KIDMCPUIUiReader::SelectBookContents(const IDFile& bookFile, const std::vector<UID>& contents, std::string& why)
{
	return KIDMCPUIBookPanel::Select(bookFile, contents, why);
}


/* PointOnLayout
   See IKIDMCPUiReader::PointOnLayout. The layout view is found as WhatIsAt finds it when nothing covers the point (the
   window under it, its primary view converting the point, FindWidget answering which pane); the page and the item as
   LayoutAt reads them.
*/
bool KIDMCPUIUiReader::PointOnLayout(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem)
{
	return PointOnLayoutAsked(x, y, false, outDb, outPage, outX, outY, outItem);
}

/* PointOnLayoutCovered - see IKIDMCPUiReader::PointOnLayoutCovered (2026-11-07 late night).
*/
bool KIDMCPUIUiReader::PointOnLayoutCovered(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem)
{
	return PointOnLayoutAsked(x, y, true, outDb, outPage, outX, outY, outItem);
}

bool KIDMCPUIUiReader::PointOnLayoutAsked(int32 x, int32 y, bool covered, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY,
										  UID& outItem)
{
	outDb = nil;
	outPage = kInvalidUID;
	outItem = kInvalidUID;
	outX = 0;
	outY = 0;

	// ANOTHER APPLICATION'S WINDOW IN FRONT THERE: the pointer is over that, not over InDesign's layout. (Not asked for a pretend
	//  pointer, which stands for a person's over InDesign - PointOnLayoutCovered.)
	if (!covered)
	{
		POINT point;
		point.x = x;
		point.y = y;
		const HWND front = ::WindowFromPoint(point);
		DWORD frontPid = 0;
		if (front != nil)
			::GetWindowThreadProcessId(front, &frontPid);
		if (front == nil || frontPid != ::GetCurrentProcessId())
			return false;
	}

	Utils<IWindowUtils> windowUtils;
	if (!windowUtils.Exists())
		return false;
	GSysPoint global;
	global.x = x;
	global.y = y;
	InterfacePtr<IWindow> window(windowUtils->QueryWindowUnderPoint(global, kFalse));
	InterfacePtr<IDocumentPresentation> presentation(window, UseDefaultIID());
	InterfacePtr<IPanelControlData> windowPanel(presentation, UseDefaultIID());
	IControlView* const primary = (windowPanel != nil) ? windowPanel->FindWidget(kLayoutWidgetID) : nil;
	IControlView* view = nil;
	if (primary != nil)
	{
		const PMPoint inWindow = primary->GlobalToWindow(PMPoint((PMReal)x, (PMReal)y));
		SysPoint windowPoint;
		windowPoint.x = ::ToInt32(inWindow.X());
		windowPoint.y = ::ToInt32(inWindow.Y());
		IControlView* const under = windowPanel->FindWidget(windowPoint);
		view = (under != nil) ? LayoutViewAt(under) : nil;
	}
	// A PRETEND POINTER (covered) WHERE NO WINDOW OF INDESIGN'S IS FOUND UNDER THE POINT (2026-11-07 late night) - another
	//  application's in front there may hide it from QueryWindowUnderPoint: the front layout view, the one run_extendscript
	//  pointer= turned its point from. Not over a ruler or a scroll bar of a window that was found: that is no layout either way.
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> frontHeld((view == nil && primary == nil && covered && layoutUiUtils.Exists()) ? layoutUiUtils->QueryFrontView() : nil);
	if (view == nil)
		view = frontHeld.get();
	if (view == nil)
		return false;		// a ruler, a scroll bar: not the layout

	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
	IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
	if (db == nil)
		return false;
	PMPoint where((PMReal)x, (PMReal)y);
	where = view->GlobalToWindow(where);
	view->WindowToContentTransform(&where);

	// The page under the point; over the pasteboard, the nearest page of the spread the point is beside.
	InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
	const int32 spreadCount = (spreads != nil) ? spreads->GetSpreadCount() : 0;
	PMReal bestDistance = -1;
	PMRect bestBox;
	for (int32 s = 0; s < spreadCount; ++s)
	{
		InterfacePtr<ISpread> spread(spreads->QueryNthSpread(s), UseDefaultIID());
		const int32 pageCount = (spread != nil) ? spread->GetNumPages() : 0;
		for (int32 p = 0; p < pageCount; ++p)
		{
			const UID pageUid = spread->GetNthPageUID(p);
			InterfacePtr<IGeometry> pageGeo(db, pageUid, UseDefaultIID());
			if (pageGeo == nil)
				continue;
			PMRect box = pageGeo->GetStrokeBoundingBox();
			::TransformInnerRectToPasteboard(pageGeo, &box);
			const PMReal dx = (where.X() < box.Left()) ? box.Left() - where.X() : (where.X() > box.Right() ? where.X() - box.Right() : PMReal(0));
			const PMReal dy = (where.Y() < box.Top()) ? box.Top() - where.Y() : (where.Y() > box.Bottom() ? where.Y() - box.Bottom() : PMReal(0));
			const PMReal distance = dx * dx + dy * dy;
			if (bestDistance < 0 || distance < bestDistance)
			{
				bestDistance = distance;
				bestBox = box;
				outPage = pageUid;
			}
		}
	}
	if (outPage == kInvalidUID)
		return false;
	outDb = db;
	outX = where.X() - bestBox.Left();
	outY = where.Y() - bestBox.Top();

	// The frontmost item there, as a press with the selection tool's solid rule finds it (LayoutAt) - the innermost.
	InterfacePtr<ILayoutControlViewHelper> helper(view, UseDefaultIID());
	InterfacePtr<IGeometry> hit(helper != nil ? static_cast<IGeometry*>(helper->QueryHitTestPageItemOnVisibleSpreadsNew(where, kSolidHitTestHandlerBoss, IGeometry::kDefaultIID)) : nil);
	if (hit != nil)
		outItem = ::GetUID(hit);
	return true;
}


/* PanelsNamed (2026-11-03, the panel tool's target and with by name) - PanelPlacement's comparison (PanelsMatching), with case
   folded for a typed name, and a book's panel by its book's file name. */
void KIDMCPUIUiReader::PanelsNamed(const std::string& name, std::vector<uint32>& outWidgetIDs, std::vector<std::string>& outShown)
{
	outWidgetIDs.clear();
	outShown.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr == nil || name.empty())
		return;
	std::vector<WidgetID> ids;
	std::vector<std::string> shown;
	PanelsMatching(panelMgr, PlainPanelName(name, true), true, ids, shown);
	for (size_t i = 0; i < ids.size(); ++i)
		if (std::find(outWidgetIDs.begin(), outWidgetIDs.end(), ids[i].Get()) == outWidgetIDs.end())	// one panel, listed once
		{
			outWidgetIDs.push_back(ids[i].Get());
			outShown.push_back(shown[i]);
		}
	if (outWidgetIDs.empty())
	{
		IControlView* book = KIDMCPUIBookPanel::PanelOfBookNamed(name);
		if (book != nil)
		{
			outWidgetIDs.push_back(book->GetWidgetID().Get());
			outShown.push_back(name);
		}
	}
}


namespace
{
/* The panorama of a scripting LayoutWindow's first layout view, addref'd, or nil (2026-11-03, layoutWindow.kesViewCenter /
   kesViewOrigin). The window's IPanelControlData finds the view (kLayoutWidgetID - KESLVL's KESLVLScriptProvider.cpp, and
   PointOnLayout here, find it the same way); a split pane holds no panorama of its own and its parent does (KIDMCPUIWindows'
   QueryPanoramaOf, another plug-in's code). */
IPanorama* QueryWindowPanorama(IPMUnknown* layoutWindowScript)
{
	InterfacePtr<IPanelControlData> window(layoutWindowScript, UseDefaultIID());
	IControlView* const view = (window != nil) ? window->FindWidget(kLayoutWidgetID) : nil;
	if (view == nil)
		return nil;
	InterfacePtr<IPanorama> direct(view, UseDefaultIID());
	if (direct != nil)
	{
		direct->AddRef();
		return direct.get();
	}
	InterfacePtr<IWidgetParent> parent(view, UseDefaultIID());
	return (parent != nil) ? static_cast<IPanorama*>(parent->QueryParentFor(IID_IPANORAMA)) : nil;
}
}	// anonymous namespace

/* ViewLocation
   See IKIDMCPUiReader::ViewLocation. GetContentLocationAtFrameOrigin, not GetScrollOffset_neg: the header keeps the older one for
   old code only, with its sign error (KIDMCPUIWindows' DescribeView says the same). */
bool KIDMCPUIUiReader::ViewLocation(IPMUnknown* layoutWindowScript, bool centre, PMPoint& out)
{
	InterfacePtr<IPanorama> pano(QueryWindowPanorama(layoutWindowScript));
	if (pano == nil)
		return false;
	out = centre ? pano->GetContentLocationAtFrameCenter() : pano->GetContentLocationAtFrameOrigin();
	return true;
}

/* ScrollView
   See IKIDMCPUiReader::ScrollView. ONE MOVE FOR BOTH COORDINATES - KESLVL sets X and Y as two properties, so a script that copies
   a view moves it twice. The view is drawn again (invalidate kTrue), as layout_windows goto's PlaceInView asks. */
bool KIDMCPUIUiReader::ScrollView(IPMUnknown* layoutWindowScript, bool centre, const PMPoint& to, PMPoint& outEnded)
{
	InterfacePtr<IPanorama> pano(QueryWindowPanorama(layoutWindowScript));
	if (pano == nil)
		return false;
	const PBPMPoint target(to.X(), to.Y());
	if (centre)
		pano->ScrollContentLocationToFrameCenter(target, kTrue);
	else
		pano->ScrollContentLocationToFrameOrigin(target, kTrue);
	outEnded = centre ? pano->GetContentLocationAtFrameCenter() : pano->GetContentLocationAtFrameOrigin();
	return true;
}

/* ItemAt
   See IKIDMCPUiReader::ItemAt. The window's first layout view as QueryWindowPanorama finds it; the hit as PointOnLayout asks it
   (the handler chosen by locked - measured with a probe: kSolid... and kSolidLL... both
   answer the innermost item, a group's member, and the front one of two; only LL answers a locked item). */
bool KIDMCPUIUiReader::ItemAt(IPMUnknown* layoutWindowScript, const PMPoint& where, bool locked, IDataBase*& outDb, UID& outItem)
{
	outDb = nil;
	outItem = kInvalidUID;
	InterfacePtr<IPanelControlData> window(layoutWindowScript, UseDefaultIID());
	IControlView* const view = (window != nil) ? window->FindWidget(kLayoutWidgetID) : nil;
	InterfacePtr<ILayoutControlViewHelper> helper(view, UseDefaultIID());
	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
	if (helper == nil || doc == nil)
		return false;
	outDb = ::GetDataBase(doc);
	InterfacePtr<IGeometry> hit(static_cast<IGeometry*>(helper->QueryHitTestPageItemOnVisibleSpreadsNew(PBPMPoint(where.X(), where.Y()),
		locked ? kSolidLLHitTestHandlerBoss : kSolidHitTestHandlerBoss, IGeometry::kDefaultIID)));
	if (hit != nil)
		outItem = ::GetUID(hit);
	return true;
}


namespace
{
/* Whether a UID is a parent (master) spread's page: its spread is a kMasterPagesBoss (IMasterSpread) - the document's pages are
   in IPageList, a parent page is not. */
bool OnParentSpread(IDataBase* db, UID page)
{
	InterfacePtr<IHierarchy> hier(db, page, UseDefaultIID());
	const UID spread = (hier != nil) ? hier->GetSpreadUID() : kInvalidUID;
	InterfacePtr<IMasterSpread> master(db, spread, UseDefaultIID());
	return master != nil;
}
}	// anonymous namespace

/* PagesPanelSelection
   See IKIDMCPUiReader::PagesPanelSelection. READ ONLY: the list's ___ methods are read here and none that changes it is called -
   Sort___ sorts the panel's own list (the product's code does, a reader must not). */
bool KIDMCPUIUiReader::LinksPanelSelection(IDataBase* db, std::vector<UID>& outLinks)
{
	outLinks.clear();
	// THE PANEL SHOWN FIRST: what a hidden panel "has selected" is nobody's choice (PagesPanelSelection's lesson - the Pages panel's
	//  utility answered the current page there, and its contract did not say so). Then the panel's own answer, the SDK's way
	//  (customdatalinkui's panel menu: Utils<ILinksUIUtils>()->GetLinksSelectedInPanel()), in the order the panel shows them.
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = (panelMgr != nil) ? panelMgr->GetVisiblePanel(kLinksUIPanelWidgetID) : nil;
	Utils<ILinksUIUtils> links;
	if (panel == nil || db == nil || !links.Exists())
		return false;
	const UIDList selected = links->GetLinksSelectedInPanel(kTrue);
	if (selected.Length() > 0 && selected.GetDataBase() != db)
		return false;		// the panel shows another document's links
	for (int32 i = 0; i < selected.Length(); ++i)
		if (db->IsValidUID(selected[i]))
			outLinks.push_back(selected[i]);
	return true;
}

bool KIDMCPUIUiReader::SendSelection(std::string& why)
{
	// THE ACTIVE CONTEXT'S SELECTION - the front window's, which is what the panels show. Its queued messages go out now,
	//  as InDesign sends them at idle (ISelectionManager.h files this under "internal selection utilities"; no SDK sample calls
	//  it). nil for the timer: no time limit - measured 2026-11-06, it returns at once with the panel following.
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	ISelectionManager* const selection = (context != nil) ? context->GetContextSelection() : nil;
	if (selection == nil)
	{
		why = "there is no selection to send - no document window is in front";
		return false;
	}
	selection->BroadcastQueuedMessages(nil);
	return true;
}

bool KIDMCPUIUiReader::SelectLinksInPanel(IDataBase* db, const std::vector<UID>& links, std::string& why)
{
	// THE FRONT DOCUMENT'S ONLY: the Links panel shows the front document's links (measured 2026-11-06: another document in
	//  front, and the panel showed that one's), so another document's links cannot be selected in it.
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
	if (db == nil || front == nil || ::GetDataBase(front) != db)
	{
		why = "the Links panel shows the front document's links - bring this document to the front first";
		return false;
	}
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	Utils<ILinksUIUtils> linksUtils;
	if (panelMgr == nil || !linksUtils.Exists())
	{
		why = "the Links panel could not be had";
		return false;
	}
	// Shown first, as Window > Links shows it: what a hidden panel holds selected is nobody's to see, and it answered none
	// (2026-11-06). The keyboard is left where it is.
	if (!panelMgr->IsPanelWithWidgetIDShown(kLinksUIPanelWidgetID))
		panelMgr->ShowPanelByWidgetID(kLinksUIPanelWidgetID, kFalse);
	UIDList list(db);		// UIDList(db): appended to a default-made one, a Release build keeps nothing
	for (size_t i = 0; i < links.size(); ++i)
		list.Append(links[i]);
	linksUtils->SelectLinksInPanel(list);
	return true;
}

bool KIDMCPUIUiReader::PagesPanelSelection(IDataBase* db, std::vector<UID>& outPages)
{
	outPages.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = (panelMgr != nil) ? panelMgr->GetVisiblePanel(kPagesPanelWidgetID) : nil;
	if (panel == nil || db == nil)
		return false;
	InterfacePtr<IUIDListControlData> list(static_cast<IPMUnknown*>(panel), IID_IUIDLISTCONTROLDATA);
	if (list == nil || list->GetDataBase___() != db)
		return false;		// the panel shows another document's pages, or none
	std::vector<std::pair<int32, UID> > pages;		// (index in the document, page)
	std::vector<UID> parents;
	InterfacePtr<IPageList> pageList(db, db->GetRootUID(), UseDefaultIID());
	const auto take = [&](UID page)
	{
		for (size_t i = 0; i < pages.size(); ++i)
			if (pages[i].second == page)
				return;
		if (std::find(parents.begin(), parents.end(), page) != parents.end())
			return;
		if (OnParentSpread(db, page))
			parents.push_back(page);
		else
			pages.push_back(std::make_pair(pageList != nil ? pageList->GetPageIndex(page) : 0, page));
	};
	const int32 n = list->Length___();
	for (int32 i = 0; i < n; ++i)
	{
		const UID uid = list->GetUID___(i);
		if (uid == kInvalidUID || !db->IsValidUID(uid))
			continue;		// the [None] row
		InterfacePtr<ISpread> spread(db, uid, UseDefaultIID());
		if (spread != nil)
		{
			for (int32 p = 0; p < spread->GetNumPages(); ++p)
				take(spread->GetNthPageUID(p));
		}
		else
			take(uid);
	}
	std::stable_sort(pages.begin(), pages.end(), [](const std::pair<int32, UID>& a, const std::pair<int32, UID>& b) { return a.first < b.first; });
	for (size_t i = 0; i < pages.size(); ++i)
		outPages.push_back(pages[i].second);
	outPages.insert(outPages.end(), parents.begin(), parents.end());
	return true;
}

/* SelectPagesInPanel (2026-11-10, document.kesSelectedPages set)
   See IKIDMCPUiReader::SelectPagesInPanel. The panel's own list is the one place its selection is held;
   no SDK code writes it, so what writing it does was measured first
   (the panel photographed after each):
     - a page of a one-page spread is held as its spread (AddUID___ of page 257 left 252 in the list) - PagesPanelSelection reads
       either back as the page;
     - EVERY ADD AND THE CLEAR REDRAWN (kDoInval___): with only the last add redrawn, the first page added stayed white, and with a
       clear not redrawn, a page taken out stayed blue - while the list and the panel's buttons (its trash can greyed with every
       page selected) had the new selection;
     - told once, on the last add: the panel's buttons followed;
     - a parent page and a document page together: the panel kept the kind added last, as a click does - so refused here.
   Read back as kesSelectedPages reads it. */
bool KIDMCPUIUiReader::SelectPagesInPanel(IDataBase* db, const std::vector<UID>& pages, std::string& why)
{
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
	if (db == nil || front == nil || ::GetDataBase(front) != db)
	{
		why = "the Pages panel shows the front document's pages - bring this document to the front first";
		return false;
	}
	bool parent = false, own = false;
	for (size_t i = 0; i < pages.size(); ++i)
		(OnParentSpread(db, pages[i]) ? parent : own) = true;
	if (parent && own)
	{
		why = "give the document's pages or parent pages, not both - the Pages panel holds one kind at a time, as clicks there do";
		return false;
	}
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr == nil)
	{
		why = "the panel manager could not be reached";
		return false;
	}
	// Shown first, as Window > Pages shows it: what a hidden panel holds selected is nobody's to see (SelectLinksInPanel's way).
	if (!panelMgr->IsPanelWithWidgetIDShown(kPagesPanelWidgetID))
	{
		panelMgr->ShowPanelByWidgetID(kPagesPanelWidgetID, kFalse);
		PaletteRefUtils::ForcePaletteSystemToPerformLayout();
	}
	IControlView* const panel = panelMgr->GetVisiblePanel(kPagesPanelWidgetID);
	InterfacePtr<IUIDListControlData> list(static_cast<IPMUnknown*>(panel), IID_IUIDLISTCONTROLDATA);
	if (panel == nil || list == nil || list->GetDataBase___() != db)
	{
		why = "the Pages panel could not be had on screen showing this document (a column folded into icons hides it - panel.kesIconic = false)";
		return false;
	}
	if (pages.empty())
		list->Clear___(IUIDListControlData::kDoInval___, kTrue);
	else
	{
		list->Clear___(IUIDListControlData::kDoInval___, kFalse);
		for (size_t i = 0; i < pages.size(); ++i)
			list->AddUID___(pages[i], IUIDListControlData::kDoInval___, (i + 1 == pages.size()) ? kTrue : kFalse);
	}
	std::vector<UID> now;
	if (!PagesPanelSelection(db, now))
	{
		why = "the Pages panel's selection could not be read back";
		return false;
	}
	std::vector<UID> asked(pages);
	std::sort(asked.begin(), asked.end());
	std::sort(now.begin(), now.end());
	if (asked != now)
	{
		why = "the Pages panel holds " + std::to_string(now.size()) + " page(s) selected after, not the " + std::to_string(asked.size()) + " given";
		return false;
	}
	return true;
}

namespace
{
	/** What ScriptRequestBegins found and changed, for ScriptRequestDone - ActiveScriptState's own members. */
	struct ScriptRequestState
	{
		bool16 showAlertsWas = kTrue;
		bool hadDialogMgr = false;
		bool16 suppressDialogsWas = kFalse;
		SuppressProgressBarDisplay* bars = nil;
	};

	IDialogMgr* QueryDialogMgr()
	{
		ISession* const session = GetExecutionContextSession();
		InterfacePtr<IApplication> app(session != nil ? session->QueryApplication() : nil);
		return (app != nil) ? static_cast<IDialogMgr*>(app->QueryInterface(IDialogMgr::kDefaultIID)) : nil;
	}
}

/* ScriptRequestBegins (2026-11-16)
   See IKIDMCPUiReader::ScriptRequestBegins. ActiveScriptState.h line for line, its count of active scripts left out (the
   request's engine is ExtendScript's, which runs nothing here - the Python runner counts its own) and its sign-in left out
   (IAMSPManager's door is INTERNAL USE ONLY). "We don't want to clobber the current ShowAlerts or SupressDialogs setting if
   someone else is trying to supress the UI" - what holds alerts off or dialogs suppressed already is left as it is. */
void* KIDMCPUIUiReader::ScriptRequestBegins(bool showAlerts, bool showDialogs)
{
	ScriptRequestState* const state = new ScriptRequestState;
	state->showAlertsWas = CAlert::GetShowAlerts();
	InterfacePtr<IDialogMgr> dialogMgr(QueryDialogMgr());
	if (dialogMgr != nil)
	{
		state->hadDialogMgr = true;
		state->suppressDialogsWas = dialogMgr->GetSuppressDialogs();
	}
	if (state->showAlertsWas)
		CAlert::SetShowAlerts(showAlerts ? kTrue : kFalse);
	if (dialogMgr != nil && !state->suppressDialogsWas)
		dialogMgr->SetSuppressDialogs(showDialogs ? kFalse : kTrue);
	if (!showDialogs)
		state->bars = new SuppressProgressBarDisplay();
	return state;
}

/* ScriptRequestDone - ActiveScriptState's end: the dialogs' and the alerts' settings put back as they were found, then the
   progress bars' suppression let go. */
void KIDMCPUIUiReader::ScriptRequestDone(void* begun)
{
	ScriptRequestState* const state = static_cast<ScriptRequestState*>(begun);
	if (state == nil)
		return;
	InterfacePtr<IDialogMgr> dialogMgr(state->hadDialogMgr ? QueryDialogMgr() : nil);
	if (dialogMgr != nil)
		dialogMgr->SetSuppressDialogs(state->suppressDialogsWas);
	CAlert::SetShowAlerts(state->showAlertsWas);
	delete state->bars;
	delete state;
}

/* TransformReferencePosition
   See IKIDMCPUiReader::TransformReferencePosition. The front view when it is of this document - the one a person sees the panel
   for - else the document's first layout view. */
bool KIDMCPUIUiReader::TransformReferencePosition(IDataBase* db, int32& outPosition)
{
	outPosition = IReferencePointData::kTopLeftReferencePoint;
	Utils<ILayoutViewUtils> views;
	Utils<IRefPointUIUtils> refPoints;
	if (db == nil || !views.Exists() || !refPoints.Exists())
		return false;
	IControlView* chosen = nil;
	ISession* const session = GetExecutionContextSession();
	IActiveContext* const active = (session != nil) ? session->GetActiveContext() : nil;
	IControlView* const front = (active != nil) ? active->GetContextView() : nil;
	InterfacePtr<ILayoutControlData> frontLayout(front, IID_ILAYOUTCONTROLDATA);
	if (frontLayout != nil && frontLayout->GetDocument() != nil && ::GetDataBase(frontLayout->GetDocument()) == db)
		chosen = front;
	if (chosen == nil)
	{
		K2Vector<IControlView*> all;
		views->GetAllLayoutViews(all, nil, db);
		if (!all.empty())
			chosen = all[0];
	}
	InterfacePtr<ILayoutControlData> layout(chosen, IID_ILAYOUTCONTROLDATA);
	if (layout == nil)
		return false;
	outPosition = static_cast<int32>(refPoints->GetReferencePointPosition(layout));
	return true;
}

/* StopScriptKeys
   See IKIDMCPUiReader::StopScriptKeys - this half's action "Stop the Running Script", its shortcuts as Windows names keys. */
void KIDMCPUIUiReader::StopScriptKeys(std::vector<std::pair<uint32, uint32> >& outKeys, std::vector<std::string>& outSpelled)
{
	KIDMCPUIShortcuts::WindowsKeys(kKIDMCPUIStopScriptActionID, outKeys, outSpelled);
}

/* The Keyboard Shortcuts dialog's work (2026-11-03) - KIDMCPUIShortcuts.cpp; the contracts are IKIDMCPUiReader.h's. */
bool KIDMCPUIUiReader::ActionShortcuts(int32 actionID, std::vector<std::string>& outContexts, std::vector<std::string>& outKeys)
{
	return KIDMCPUIShortcuts::ActionShortcuts(actionID, outContexts, outKeys);
}

bool KIDMCPUIUiReader::ChangeShortcut(int32 actionID, bool add, const std::string& keys, const std::string& context,
									  std::string& outSpelled, bool& outSaved, std::string& why)
{
	return KIDMCPUIShortcuts::ChangeShortcut(actionID, add, keys, context, outSpelled, outSaved, why);
}

bool KIDMCPUIUiReader::ActionForShortcut(const std::string& keys, const std::string& context, int32& outActionID,
										 std::string& outSpelled, std::string& why)
{
	return KIDMCPUIShortcuts::ActionForShortcut(keys, context, outActionID, outSpelled, why);
}

void KIDMCPUIUiReader::ShortcutContexts(std::vector<std::string>& outNames, std::vector<std::string>& outShown)
{
	KIDMCPUIShortcuts::Contexts(outNames, outShown);
}

void KIDMCPUIUiReader::AllShortcuts(std::vector<int32>& outActions, std::vector<std::string>& outAreas, std::vector<std::string>& outNames,
									std::vector<std::string>& outContexts, std::vector<std::string>& outKeys)
{
	KIDMCPUIShortcuts::All(outActions, outAreas, outNames, outContexts, outKeys);
}

bool KIDMCPUIUiReader::ShortcutSets(std::vector<std::string>& outNames, std::vector<int32>& outFlags, std::string& why)
{
	return KIDMCPUIShortcuts::Sets(outNames, outFlags, why);
}

bool KIDMCPUIUiReader::NewShortcutSet(const std::string& name, const std::string& basedOn, std::string& why)
{
	return KIDMCPUIShortcuts::NewSet(name, basedOn, why);
}

bool KIDMCPUIUiReader::DeleteShortcutSet(const std::string& name, std::string& why)
{
	return KIDMCPUIShortcuts::DeleteSet(name, why);
}

/* SplitView
   See IKIDMCPUiReader::SplitView. The scripting LayoutWindow is the presentation (kesViewCenter's QueryWindowPanorama reads its
   IPanelControlData the same way); a window with no layout view - a story editor - is not one. ILayoutViewUtils takes the
   presentation, so any window is split, not only the one in front (the menu's Split Window acts on the front one). */
bool KIDMCPUIUiReader::SplitView(IPMUnknown* layoutWindowScript, int32 set, bool& outSplit)
{
	outSplit = false;
	InterfacePtr<IDocumentPresentation> presentation(layoutWindowScript, UseDefaultIID());
	InterfacePtr<IPanelControlData> window(layoutWindowScript, UseDefaultIID());
	Utils<ILayoutViewUtils> views;
	if (presentation == nil || window == nil || window->FindWidget(kLayoutWidgetID) == nil || !views)
		return false;
	bool split = views->IsSplitLayoutViewShown(presentation) != kFalse;
	if (set >= 0 && (set != 0) != split)
	{
		views->ToggleSplitLayoutView(presentation);
		split = views->IsSplitLayoutViewShown(presentation) != kFalse;
	}
	outSplit = split;
	return true;
}

/* QueryLayoutWindowInOrder
   See IKIDMCPUiReader::QueryLayoutWindowInOrder. IPresentationList's own order - the header calls it unordered; measured, it is the
   order opened and does not move as windows come to the front (a probe, 2026-11-03). A
   presentation holding no layout view (a story editor) is not counted. */
IPMUnknown* KIDMCPUIUiReader::QueryLayoutWindowInOrder(IDataBase* db, int32 n, int32& outCount)
{
	outCount = 0;
	if (db == nil)
		return nil;
	InterfacePtr<IPresentationList> presentations(db, db->GetRootUID(), UseDefaultIID());
	if (presentations == nil)
		return nil;
	IPMUnknown* found = nil;
	for (int32 i = 0; i < presentations->Length(); ++i)
	{
		IDocumentPresentation* const presentation = presentations->At(i);
		InterfacePtr<IPanelControlData> window(presentation, UseDefaultIID());
		if (window == nil || window->FindWidget(kLayoutWidgetID) == nil)
			continue;
		if (outCount == n && found == nil)
		{
			InterfacePtr<IScript> script(presentation, UseDefaultIID());
			if (script != nil)
			{
				script->AddRef();
				found = script.get();
			}
		}
		++outCount;
	}
	return found;
}

/* ActivateDocument
   See IKIDMCPUiReader::ActivateDocument. (2026-12-20) InDesign's front held no document while a layout window stood on screen
   - after presses in the Notes panel's floating window: app.activeDocument failed (90884), app.select too (90886), and a script
   that set app.activeDocument did not bring the document back. A story editor's presentation is passed over, as in
   QueryLayoutWindowInOrder. */
bool KIDMCPUIUiReader::ActivateDocument(IDataBase* db, std::string& why)
{
	why.clear();
	if (db == nil)
	{
		why = "no such document";
		return false;
	}
	InterfacePtr<IPresentationList> presentations(db, db->GetRootUID(), UseDefaultIID());
	if (presentations != nil)
		for (int32 i = 0; i < presentations->Length(); ++i)
		{
			IDocumentPresentation* const presentation = presentations->At(i);
			InterfacePtr<IPanelControlData> window(presentation, UseDefaultIID());
			if (presentation == nil || window == nil || window->FindWidget(kLayoutWidgetID) == nil)
				continue;
			presentation->MakeActive();
			// AND THE SESSION'S CONTEXT HANDED TO IT when MakeActive left the front without it (2026-12-20, measured with
			//  a probe): after presses in the Notes panel the session's context fell back to its own no-document mapping
			//  (no document, no view, no key focus) while the presentation answered IsActive() false - MakeActive and a key focus
			//  given to the layout view changed nothing, and delegating to the presentation's context (IActiveContext.h:
			//  SetContextDelegate) brought the document back, InDesign running its own kSetFrontDocCmdBoss.
			ISession* const session = GetExecutionContextSession();
			IActiveContext* const context = (session != nil) ? session->GetActiveContext() : nil;
			IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
			if (context != nil && (front == nil || ::GetDataBase(front) != db))
			{
				InterfacePtr<IActiveContext> its(presentation, UseDefaultIID());
				if (its != nil)
					context->SetContextDelegate(its);
			}
			return true;
		}
	why = "it has no layout window (opened without one, or shown in a story editor only)";
	return false;
}

// The front selection's path selection suite (the Direct Selection tool's points), or nil with why.
static IPathSelectionSuite* QueryFrontPathSelection(IDataBase** outFrontDb, std::string& why)
{
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	ISelectionManager* const selection = (context != nil) ? context->GetContextSelection() : nil;
	IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
	if (outFrontDb != nil)
		*outFrontDb = (front != nil) ? ::GetDataBase(front) : nil;
	if (selection == nil || front == nil)
	{
		why = "there is no layout selection - no document window is in front";
		return nil;
	}
	// THE SUITE LIVES ON THE SELECTION MANAGER (IPathSelectionSuite.h) - the abstract layout selection's, which forwards to the
	//  concrete layout selection. A text, table or story editor selection in front has no layout points.
	IPathSelectionSuite* const suite = static_cast<IPathSelectionSuite*>(selection->QueryInterface(IID_IPATHSELECTION_SUITE));
	if (suite == nil)
		why = "the selection in front is not a layout's - select with the Direct Selection tool in a layout window";
	return suite;
}

bool KIDMCPUIUiReader::PathPointSelection(IDataBase*& outDb, std::vector<UID>& outItems, std::vector<int32>& outPaths,
										  std::vector<int32>& outPoints, std::string& why)
{
	outDb = nil;
	outItems.clear();
	outPaths.clear();
	outPoints.clear();
	IDataBase* frontDb = nil;
	InterfacePtr<IPathSelectionSuite> suite(QueryFrontPathSelection(&frontDb, why));
	if (suite == nil)
		return false;
	outDb = frontDb;
	if (!suite->IsPathSelectionActive() || suite->IsPathSelectionEmpty())
		return true;		// the selection is not point by point (the Selection tool's) - no point selected
	const PathSelectionList selected = suite->GetPathSelection();
	IDataBase* const db = (selected.GetDataBase() != nil) ? selected.GetDataBase() : frontDb;
	outDb = db;
	const UIDList items = selected.GetItemList();
	for (int32 i = 0; i < items.Length(); ++i)
	{
		PointSelectorList points;
		selected.GetComponentList(items.GetRef(i), points);
		for (size_t p = 0; p < points.size(); ++p)
		{
			if (points[p].Selector() != kAnchorPt)
				continue;		// a segment (or a direction handle) selected - no point of its own
			outItems.push_back(items[i]);
			outPaths.push_back(points[p].PathIndex());
			outPoints.push_back(points[p].PointIndex());
		}
	}
	return true;
}

bool KIDMCPUIUiReader::SelectPathPoints(IDataBase* db, const std::vector<UID>& items, const std::vector<int32>& paths,
										const std::vector<int32>& points, int32 mode, std::string& why)
{
	IDataBase* frontDb = nil;
	InterfacePtr<IPathSelectionSuite> suite(QueryFrontPathSelection(&frontDb, why));
	if (suite == nil)
		return false;
	if (db == nil || db != frontDb)
	{
		why = "points are selected in the front document's layout - bring this document to the front first";
		return false;
	}
	PathSelectionList list(db);
	for (size_t i = 0; i < items.size() && i < paths.size() && i < points.size(); ++i)
		list.Add(UIDRef(db, items[i]), PointSelector(paths[i], points[i], kAnchorPt));
	ErrorCode result = kSuccess;
	if (mode == 2)
	{
		if (!suite->IsPathSelectionActive())
			return true;		// none are selected point by point - nothing to take away
		result = suite->DeselectPathPoints(list, kTrue);
	}
	else if (mode == 0 && list.IsEmpty())
		result = suite->IsPathSelectionActive() ? suite->DeselectAllPaths(kTrue) : kSuccess;
	else
	{
		// POINT BY POINT FIRST: the Selection tool's selection is not a path selection, and points are selected in one.
		if (!suite->IsPathSelectionActive())
			suite->ActivatePathSelection(kTrue);
		result = (mode == 0) ? suite->ReplacePathSelection(list, kTrue) : suite->SelectPathPoints(list, kTrue);
	}
	if (result != kSuccess)
	{
		why = "InDesign did not select the points (error " + std::to_string(result) + ")";
		return false;
	}
	return true;
}

/* LooksWrong
   See IKIDMCPUiReader::LooksWrong - what a person sees at once in a panel or the front dialog (2026-11-09, the eyes made stronger).
*/
namespace
{
	/** The width a widget's words take on their widest line and one line's height, in its own font - IUIFontSpec's when it names
		one, else the panel's or the dialog's - as a label draws them (an ampersand a mnemonic). false when no font can be reached. */
	bool MeasureWords(IControlView* view, const std::string& label, bool dialog, double& widest, double& lineHeight)
	{
		widest = 0;
		lineHeight = 0;
		InterfacePtr<IInterfaceFonts> fonts(GetExecutionContextSession(), UseDefaultIID());
		if (fonts == nil)
			return false;
		int32 fontID = dialog ? kDialogWindowSystemScriptFontId : kPaletteWindowSystemScriptFontId;
		InterfacePtr<IUIFontSpec> spec(view, UseDefaultIID());
		if (spec != nil && spec->GetFontID() > 0)
			fontID = spec->GetFontID();
		const InterfaceFontInfo& info = fonts->GetFont(fontID);
		size_t from = 0;
		for (;;)
		{
			// LabelOf writes a line break as \n or \r (OnOneLine): each line is measured on its own.
			size_t at = label.find("\\n", from);
			const size_t atR = label.find("\\r", from);
			if (atR != std::string::npos && (at == std::string::npos || atR < at))
				at = atR;
			const std::string line = label.substr(from, (at == std::string::npos) ? std::string::npos : at - from);
			if (!line.empty())
			{
				PMString words;
				words.SetUTF8String(line);
				words.SetTranslatable(kFalse);
				const PMPoint size = StringUtils::PMMeasureString(words, info, kTrue);
				widest = (std::max)(widest, ::ToDouble(size.X()));
				lineHeight = (std::max)(lineHeight, ::ToDouble(size.Y()));
			}
			if (at == std::string::npos)
				break;
			from = at + 2;
		}
		return true;
	}

	/** Whether a widget's class is `a` or `b`, or a class made from one (IClassInfo::GetParentClass up the class tree). */
	bool MadeFrom(IControlView* view, const ClassID& a, const ClassID& b)
	{
		InterfacePtr<IObjectModel> model(GetExecutionContextSession(), UseDefaultIID());
		ClassID cls = ::GetClass(view);
		for (int32 up = 0; model != nil && up < 16 && cls != kInvalidClass; ++up)
		{
			if (cls == a || cls == b)
				return true;
			InterfacePtr<const IClassInfo> info(model->QueryClassInfo(cls));
			if (info == nil)
				return false;
			cls = info->GetParentClass();
		}
		return false;
	}

	/** A check box or a radio button, or a class made from one: its box and the gap after it stand before its words. */
	bool IsBoxedToggle(IControlView* view)
	{
		return MadeFrom(view, kCheckBoxWidgetBoss, kRadioButtonWidgetBoss);
	}

	/** The room a check box's or a radio button's box and gap take before its words (2026-11-09: InDesign's own sized 18 px wider than
		their words - the Effects panel's two; 16 is taken, so that a box sized without slack is not called cut). */
	const int32 kToggleBoxRoom = 16;

	/** How far a label's words, drawn past its box, must reach into another widget's box to be called drawn over it (2026-11-09: the
		Preflight panel's "Page :" (in Japanese) reached 2 px into the radio button beside it, and on screen they did not touch). */
	const int32 kRunsIntoAtLeast = 4;

	/** AN ENTRY FIELD'S VALUE CUT AT ITS EDGE (2026-11-09, the Document Setup dialog: its width field showed "595.276 p", the unit's
		last letter cut - what a person sees at once): measured as Windows draws it, in the Edit's own font (WM_GETFONT) against its
		client width less its margins (EM_GETMARGINS). Not while it is being typed in (the focus is in it: what is typed scrolls),
		and not a multi-line one. MAIN THREAD - GetFocus answers for this thread's windows.
		@return the value's width in pixels over the room it has, 0 when it fits or cannot be read; value and room OUT. */
	int32 FieldOverflow(HWND edit, std::string& value, int32& room)
	{
		value.clear();
		room = 0;
		if (edit == nil || edit == ::GetFocus() || (::GetWindowLongW(edit, GWL_STYLE) & ES_MULTILINE) != 0)
			return 0;
		wchar_t text[512] = { 0 };
		const int length = ::GetWindowTextW(edit, text, 512);
		if (length <= 0)
			return 0;
		HDC dc = ::GetDC(edit);
		if (dc == nil)
			return 0;
		HFONT font = reinterpret_cast<HFONT>(::SendMessageW(edit, WM_GETFONT, 0, 0));
		HGDIOBJ old = (font != nil) ? ::SelectObject(dc, font) : nil;
		SIZE size = { 0, 0 };
		const BOOL measured = ::GetTextExtentPoint32W(dc, text, length, &size);
		if (old != nil)
			::SelectObject(dc, old);
		::ReleaseDC(edit, dc);
		RECT client = { 0, 0, 0, 0 };
		if (!measured || !::GetClientRect(edit, &client))
			return 0;
		const DWORD margins = static_cast<DWORD>(::SendMessageW(edit, EM_GETMARGINS, 0, 0));
		room = (client.right - client.left) - LOWORD(margins) - HIWORD(margins);
		if (size.cx <= room + 1)
			return 0;
		const int bytes = ::WideCharToMultiByte(CP_UTF8, 0, text, length, nil, 0, nil, nil);
		if (bytes > 0)
		{
			value.resize(static_cast<size_t>(bytes));
			::WideCharToMultiByte(CP_UTF8, 0, text, length, &value[0], bytes, nil, nil);
		}
		return size.cx - room;
	}

	/** One visible widget with words and a box and no widgets of its own - what LooksWrong reads. WHOSE WORDS ARE DRAWN (measured
		2026-11-09 over 22 panels, a probe): a widget holding others carries a NAME in its words
		(a group's "W Width", the Info panel's "InfoPanelFillStrokeContainer") - left out; an icon's words are its name too (the
		Swatches panel's 28 x 24 "Swatches panel filter menu", in Japanese) - kept for where it stands, not for its words. */
	struct Worded
	{
		IControlView*	fView;		// not owned
		int32			fLeft;
		int32			fTop;
		int32			fRight;
		int32			fBottom;
		std::string		fLabel;
		bool			fEnabled;
		bool			fField;		// an entry field: its words are what is typed, drawn by fEdit
		HWND			fEdit;		// that field's Windows Edit (EditWindowIn)
		bool			fSecret;	// a password field: its words are never written into an answer (fLabel says what it is)
		bool			fHidden;	// its centre outside a parent's box
		bool			fStatic;	// a label (IStaticTextAttributes): fAlign and fEllipsize say how its words are drawn
		int16			fAlign;
		int32			fEllipsize;
		bool			fBoxed;		// a check box or a radio button (IsBoxedToggle)
		bool			fIconName;	// an icon's name: no label's attributes, 32 x 32 at most, and its words over three times as wide
		double			fNeed;		// its words' widest line in its font; 0 when no font could be reached
		double			fLineHeight;
	};

	/** Every visible widget under view with words, a box and no widgets of its own, in widget order - a hidden widget's subtree
		passed over, as VisibleById passes it. A DROP-DOWN LIST'S ROWS ARE LEFT OUT: it holds them as children, drawn only in the list
		when it opens (measured 2026-11-09 - the swatch drop-downs of the Paragraph and Stroke panels hold rows 220 wide, widget 0x0,
		that a survey called hidden and past the panel's edge). */
	void WordedUnder(IControlView* view, std::vector<Worded>& out, int32 depth, bool dialog)
	{
		if (view == nil || depth > 40 || out.size() >= 400 || !view->IsVisible())
			return;
		InterfacePtr<IPanelControlData> panel(view, UseDefaultIID());
		const int32 kids = (panel != nil) ? panel->Length() : 0;
		int32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		const std::string label = (depth > 0 && kids == 0) ? LabelOf(view) : std::string();
		if (!label.empty() && ScreenRectOf(view, x1, y1, x2, y2) && x2 > x1 && y2 > y1)
		{
			Worded w;
			w.fView = view;
			w.fLeft = x1;
			w.fTop = y1;
			w.fRight = x2;
			w.fBottom = y2;
			w.fLabel = label;
			w.fEnabled = (view->IsEnabled() != kFalse);
			w.fEdit = EditWindowIn(x1, y1, x2, y2);
			w.fField = (w.fEdit != nil);
			// A PASSWORD IS NOT WRITTEN INTO AN ANSWER (2026-11-09, the re-check): a password field's words are what was typed
			//  (the PDF security settings' fields), and a finding names the widget by its words - "(a password field)" instead,
			//  and its value is not measured (the field draws bullets, not those letters).
			w.fSecret = MadeFrom(view, kPasswordEditBoxWidgetBoss, kPasswordEditBoxWidgetBoss)
						|| (w.fEdit != nil && (::GetWindowLongW(w.fEdit, GWL_STYLE) & ES_PASSWORD) != 0);
			if (w.fSecret)
				w.fLabel = "(a password field)";
			InterfacePtr<IControlView> outside(QueryParentNotHolding(view, (x1 + x2) / 2, (y1 + y2) / 2));
			w.fHidden = (outside != nil);
			InterfacePtr<IStaticTextAttributes> attributes(view, UseDefaultIID());
			w.fStatic = (attributes != nil);
			w.fAlign = (attributes != nil) ? attributes->GetAlignment() : static_cast<int16>(kAlignLeft);
			w.fEllipsize = (attributes != nil) ? static_cast<int32>(attributes->GetEllipsizeStyle()) : static_cast<int32>(kEllipsizeEnd);
			w.fBoxed = !w.fStatic && IsBoxedToggle(view);
			if (!MeasureWords(view, label, dialog, w.fNeed, w.fLineHeight))
				w.fNeed = 0;
			w.fIconName = !w.fStatic && (x2 - x1) <= 32 && (y2 - y1) <= 32 && w.fNeed > 3.0 * (x2 - x1);
			out.push_back(w);
		}
		InterfacePtr<IDropDownListController> dropDown(view, UseDefaultIID());
		if (panel == nil || dropDown != nil)
			return;
		for (int32 i = 0; i < kids; ++i)
			WordedUnder(panel->GetWidget(i), out, depth + 1, dialog);
	}

	/** WCAG's relative luminance of an sRGB colour. */
	double Luminance(unsigned int r, unsigned int g, unsigned int b)
	{
		const double c[3] = { r / 255.0, g / 255.0, b / 255.0 };
		double lin[3];
		for (int i = 0; i < 3; ++i)
			lin[i] = (c[i] <= 0.03928) ? c[i] / 12.92 : std::pow((c[i] + 0.055) / 1.055, 2.4);
		return 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2];
	}

	/** The contrast of a box's words against their ground, from the picture: the ground is the box's commonest colour, the words
		its pixels farthest from it. -1 when the box is not in the picture or holds too little ink to be words. */
	double WordsContrast(const unsigned char* bgrx, int32 width, int32 height, int32 screenLeft, int32 screenTop,
						 int32 left, int32 top, int32 right, int32 bottom)
	{
		const int32 x0 = (std::max)(static_cast<int32>(0), left - screenLeft);
		const int32 y0 = (std::max)(static_cast<int32>(0), top - screenTop);
		const int32 x1 = (std::min)(width, right - screenLeft);
		const int32 y1 = (std::min)(height, bottom - screenTop);
		if (bgrx == nil || x1 - x0 < 4 || y1 - y0 < 4)
			return -1;
		std::map<uint32, int32> count;
		for (int32 y = y0; y < y1; ++y)
			for (int32 x = x0; x < x1; ++x)
			{
				const unsigned char* const p = bgrx + (static_cast<size_t>(y) * width + x) * 4;
				++count[(static_cast<uint32>(p[2]) << 16) | (static_cast<uint32>(p[1]) << 8) | p[0]];
			}
		uint32 ground = 0;
		int32 most = -1;
		for (std::map<uint32, int32>::const_iterator it = count.begin(); it != count.end(); ++it)
			if (it->second > most)
			{
				most = it->second;
				ground = it->first;
			}
		const double lg = Luminance((ground >> 16) & 0xFF, (ground >> 8) & 0xFF, ground & 0xFF);
		double best = 1.0;
		int32 ink = 0;
		for (std::map<uint32, int32>::const_iterator it = count.begin(); it != count.end(); ++it)
		{
			const double l = Luminance((it->first >> 16) & 0xFF, (it->first >> 8) & 0xFF, it->first & 0xFF);
			const double ratio = ((std::max)(l, lg) + 0.05) / ((std::min)(l, lg) + 0.05);
			if (ratio > 1.15)
				ink += it->second;
			best = (std::max)(best, ratio);
		}
		return (ink >= 5) ? best : -1;
	}

	/** A label for an answer: 40 characters at most (by UTF-8 lead bytes), in quotes. */
	std::string Quoted(const std::string& label)
	{
		size_t chars = 0;
		size_t cut = label.size();
		for (size_t i = 0; i < label.size(); ++i)
			if ((static_cast<unsigned char>(label[i]) & 0xC0) != 0x80 && ++chars > 40)
			{
				cut = i;
				break;
			}
		return "\"" + label.substr(0, cut) + (cut < label.size() ? "..." : "") + "\"";
	}

	std::string Where(const Worded& w)
	{
		std::ostringstream o;
		o << Hex(w.fView->GetWidgetID().Get()) << " " << Quoted(w.fLabel) << " screen(" << w.fLeft << "," << w.fTop << "," << w.fRight
		  << "," << w.fBottom << ")";
		return o.str();
	}
}	// anonymous namespace

bool KIDMCPUIUiReader::LooksWrong(const std::string& target, const unsigned char* bgrx, int32 width, int32 height,
								  int32 screenLeft, int32 screenTop, std::string& out, int32& checked, const KIDMCPWin32Kit& w32)
{
	out.clear();
	checked = 0;
	std::string why;
	IControlView* const root = RootView(target, why, w32);
	int32 rl = 0, rt = 0, rr = 0, rb = 0;
	if (root == nil || !ScreenRectOf(root, rl, rt, rr, rb))
	{
		out = why.empty() ? std::string("its root widget has no place on the screen") : why;
		return false;
	}
	const bool dialog = (target == "dialog");
	std::vector<Worded> walked;
	WordedUnder(root, walked, 0, dialog);
	// One thing on screen is one finding: two widgets can carry the same words in the same box (a drop-down and the text inside it).
	// The first is kept.
	std::vector<Worded> all;
	for (size_t i = 0; i < walked.size(); ++i)
	{
		bool same = false;
		for (size_t k = 0; k < all.size() && !same; ++k)
			same = all[k].fLeft == walked[i].fLeft && all[k].fTop == walked[i].fTop && all[k].fRight == walked[i].fRight
				   && all[k].fBottom == walked[i].fBottom && all[k].fLabel == walked[i].fLabel;
		if (!same)
			all.push_back(walked[i]);
	}
	checked = static_cast<int32>(all.size());
	const char* const whose = dialog ? "dialog" : "panel";

	std::vector<std::string> found;
	for (size_t i = 0; i < all.size(); ++i)
	{
		const Worded& w = all[i];
		if (w.fHidden)
		{
			found.push_back("  hidden    " + Where(w) + ": its centre is outside a parent's box - drawn nowhere, though it is called visible");
			continue;
		}
		std::ostringstream past;
		if (w.fRight - rr > 1)
			past << " " << (w.fRight - rr) << " px past the right edge";
		if (w.fBottom - rb > 1)
			past << " " << (w.fBottom - rb) << " px past the bottom";
		if (rl - w.fLeft > 1)
			past << " " << (rl - w.fLeft) << " px past the left edge";
		if (rt - w.fTop > 1)
			past << " " << (rt - w.fTop) << " px past the top";
		if (!past.str().empty())
			found.push_back("  past edge " + Where(w) + ":" + past.str() + " of the " + whose);

		// DO ITS WORDS FIT? Only drawn words: not what is typed in a field, not an icon's name. Measured 2026-11-09 against the
		//  pictures of 22 panels: a label InDesign shortens (IStaticTextAttributes, ellipsis on) shows "..." once its words are
		//  over its box by more than a pixel (in Japanese: the Pages panel's " 1 Page in 1 Spread" 158 in 139, the Links panel's
		//  "0 Links" 76 in 33 - both "..." on screen; the Info panel's "Y :" 19 in 18 whole); a label that is not shortened is
		//  drawn whole PAST its box (the Transform panel's "W :" 24 in 20, right-aligned, whole on screen) - wrong only where the
		//  words run into something or out of the panel; words two lines high or more wrap (another plug-in's 321 x 72 note).
		const int32 have = w.fRight - w.fLeft - (w.fBoxed ? kToggleBoxRoom : 0);
		if (w.fField)
		{
			std::string value;
			int32 room = 0;
			const int32 over = w.fSecret ? 0 : FieldOverflow(w.fEdit, value, room);
			if (over > 0)
			{
				std::ostringstream o;
				o << "  cut off   " << Where(w) << ": the field shows \"" << value << "\" cut at its edge - " << over << " px more than "
				  << "the " << room << " it has (measured in the field's own font)";
				found.push_back(o.str());
			}
		}
		else if (w.fIconName || w.fNeed <= 0 || w.fNeed <= have + 1)
			;
		else if (w.fLineHeight > 0 && (w.fBottom - w.fTop) >= 2 * w.fLineHeight)
		{
			const int32 lines = static_cast<int32>((w.fBottom - w.fTop) / w.fLineHeight);
			if (w.fNeed > static_cast<double>(lines) * have)
			{
				std::ostringstream o;
				o << "  cut off   " << Where(w) << ": its words need " << static_cast<int32>(w.fNeed + 0.5) << " px in its font - more "
				  << "than the " << lines << " lines of " << have << " its box holds, however they wrap";
				found.push_back(o.str());
			}
		}
		else if (w.fStatic && w.fEllipsize == static_cast<int32>(kDontEllipsize))
		{
			// Drawn whole past its box, as aligned: where do its words reach?
			const int32 need = static_cast<int32>(w.fNeed + 0.5);
			const int32 from = (w.fAlign == kAlignRight) ? w.fRight - need
							   : (w.fAlign == kAlignCenter) ? (w.fLeft + w.fRight - need) / 2 : w.fLeft;
			const int32 to = from + need;
			std::ostringstream o;
			if (to - rr > 1 || rl - from > 1)
				o << "  cut off   " << Where(w) << ": its words, " << need << " px in its font, are drawn past its box and out of the "
				  << whose << " - cut at its edge";
			for (size_t k = 0; k < all.size() && o.str().empty(); ++k)
			{
				const Worded& b = all[k];
				if (k == i || b.fHidden)
					continue;
				// How far its words reach into b beyond its own box - left of it and right of it.
				const int32 leftReach = (std::min)(w.fLeft, b.fRight) - (std::max)(from, b.fLeft);
				const int32 rightReach = (std::min)(to, b.fRight) - (std::max)(w.fRight, b.fLeft);
				const int32 oy1 = (std::max)(w.fTop, b.fTop), oy2 = (std::min)(w.fBottom, b.fBottom);
				if ((std::max)(leftReach, rightReach) >= kRunsIntoAtLeast && oy2 - oy1 >= 3)
					o << "  runs into " << Where(w) << ": its words, " << need << " px in its font, are drawn past its box over "
					  << Where(b);
			}
			if (!o.str().empty())
				found.push_back(o.str());
		}
		else
		{
			std::ostringstream o;
			o << "  cut off   " << Where(w) << ": its words need " << static_cast<int32>(w.fNeed + 0.5) << " px in its font, its box "
			  << "holds " << have << (w.fBoxed ? " beside its box" : "")
			  << (w.fStatic ? " - InDesign shortens them to \"...\"" : " - cut, or shortened to \"...\"");
			found.push_back(o.str());
		}

		if (w.fEnabled && !w.fField && !w.fIconName && bgrx != nil)
		{
			const double contrast = WordsContrast(bgrx, width, height, screenLeft, screenTop, w.fLeft, w.fTop, w.fRight, w.fBottom);
			if (contrast > 0 && contrast < 3.0)
			{
				std::ostringstream o;
				o.setf(std::ios::fixed);
				o.precision(1);
				o << "  faint     " << Where(w) << ": its words " << contrast << ":1 against their ground (3:1 is the least that "
				  << "reads, 4.5:1 reads well)";
				found.push_back(o.str());
			}
		}
	}
	for (size_t i = 0; i < all.size(); ++i)
		for (size_t k = i + 1; k < all.size(); ++k)
		{
			const Worded& a = all[i];
			const Worded& b = all[k];
			if (a.fHidden || b.fHidden)
				continue;
			const bool aHoldsB = a.fLeft <= b.fLeft && a.fTop <= b.fTop && a.fRight >= b.fRight && a.fBottom >= b.fBottom;
			const bool bHoldsA = b.fLeft <= a.fLeft && b.fTop <= a.fTop && b.fRight >= a.fRight && b.fBottom >= a.fBottom;
			if (aHoldsB || bHoldsA)
				continue;
			const int32 iw = (std::min)(a.fRight, b.fRight) - (std::max)(a.fLeft, b.fLeft);
			const int32 ih = (std::min)(a.fBottom, b.fBottom) - (std::max)(a.fTop, b.fTop);
			if (iw < 3 || ih < 3)
				continue;
			const long long shared = static_cast<long long>(iw) * ih;
			const long long smaller = (std::min)(static_cast<long long>(a.fRight - a.fLeft) * (a.fBottom - a.fTop),
												 static_cast<long long>(b.fRight - b.fLeft) * (b.fBottom - b.fTop));
			if (shared * 5 < smaller)
				continue;
			found.push_back("  overlap   " + Where(a) + " and " + Where(b));
		}

	std::ostringstream o;
	for (size_t i = 0; i < found.size() && i < 12; ++i)
		o << (i ? "\n" : "") << found[i];
	if (found.size() > 12)
		o << "\n  ... and " << (found.size() - 12) << " more";
	out = o.str();
	return true;
}

int32 KIDMCPUIUiReader::HoldLayoutViews(bool hold)
{
	return hold ? KIDMCPUIFrozenViews::Freeze() : KIDMCPUIFrozenViews::Thaw();
}

/** A document window as its tab shows it ("Untitled-3 @ 100%"); the document's name when it has no title. */
static std::string WindowTitle(IDocumentPresentation* pres)
{
	PMString title, extended, tip;
	pres->GetPresentationLabels(title, extended, tip);
	title.SetTranslatable(kFalse);
	if (title.IsEmpty())
	{
		IDocument* const doc = pres->GetDocument();
		if (doc != nil)
			doc->GetName(title);
	}
	return title.IsEmpty() ? std::string("(a window with no title)") : title.GetUTF8String();
}

bool KIDMCPUIUiReader::FrontWindowsSplit(std::string& out)
{
	out.clear();
	Utils<IDocumentUIUtils> docUI;
	if (!docUI.Exists())
		return false;
	IDocumentPresentation* const active = docUI->GetActiveDocumentPresentation();
	IDocumentPresentation* const activated = docUI->GetOSActivatedDocumentPresentation();
	if (active == nil || activated == nil || active == activated)
		return false;
	// NOT A PICTURE'S FACT: a floating window stays in front either way, and nothing on screen tells them apart - the
	//  12-01 run of another plug-in found it only by reading app.activeWindow after a test left the story editor so.
	out = "[!] TWO FRONT WINDOWS: scripts and menu commands act on \"" + WindowTitle(active)
		+ "\" (app.activeWindow); a key goes to \"" + WindowTitle(activated) + "\", the window Windows activated.";
	return true;
}

bool KIDMCPUIUiReader::FrontViewPlace(std::string& handle, int32& left, int32& top, int32& right, int32& bottom, std::string& why)
{
	handle.clear();
	why.clear();
	left = top = right = bottom = 0;
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> view(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
	if (view == nil || doc == nil)
	{
		why = "no layout view is in front - a story editor in front, or no document open, both arrive here. Bring a layout "
			  "window forward: document action=activate name=<the document> (layout_windows action=show when it is minimised).";
		return false;
	}
	if (!ScreenRectOf(view, left, top, right, bottom) || right <= left || bottom <= top)
	{
		why = "the front layout view has no rectangle on screen";
		return false;
	}
	// The window it is drawn in: the frontmost presentation of its document - the one the front view is in - and its
	//  palette's window, up to the top-level one (a docked document's tab is inside the main window).
	Utils<IDocumentUIUtils> docUI;
	IDocumentPresentation* const pres = docUI.Exists() ? docUI->GetFrontmostPresentationForDocument(::GetDataBase(doc)) : nil;
	const PaletteRef palette = (pres != nil) ? PaletteRefUtils::GetPaletteRefFromDocumentPresentation(pres) : PaletteRef();
	const HWND own = palette.IsValid() ? palette.GetOWLControl() : nil;
	const HWND root = (own != nil && ::IsWindow(own) != FALSE) ? ::GetAncestor(own, GA_ROOT) : nil;
	if (root == nil)
	{
		why = "the window the front layout view is drawn in was not found";
		return false;
	}
	handle = HwndHex(root);
	return true;
}


/* PanelWidgetOfScript (2026-12-08) - see IKIDMCPUiReader::PanelWidgetOfScript. The id is the panel manager's for that view (a
   book's panel is one of several of one kind: its view's own widget id would not tell them apart).
*/
uint32 KIDMCPUIUiReader::PanelWidgetOfScript(IPMUnknown* panelScript)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = PanelOfScript(panelScript, panelMgr);
	if (panel == nil)
	{
		// A PANEL NOT SHOWN (2026-12-09): the panel manager need not hand out a view of it (GetPanelFromWidgetID - "not safe to
		//  hand out pointers to panels that are not shown", IPanelMgr.h:118). A write needs its widget id alone (the window query
		//  finds its view by its UID in the panel database), so the id is taken from the panel list by its name.
		if (panelMgr == nil || ::GetDataBase(panelMgr) == nil)
			return 0;
		InterfacePtr<IStringData> name(panelScript, IID_ISTRINGDATA);
		if (name != nil && !name->Get().IsEmpty())
		{
			std::vector<WidgetID> ids;
			std::vector<std::string> shown;
			PanelsMatching(panelMgr, PlainPanelName(name->Get().GetUTF8String(), false), false, ids, shown);
			if (!ids.empty())
				return ids.front().Get();
		}
		return 0;
	}
	const UID wanted = ::GetUID(panel);
	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID uid;
		WidgetID widgetID;
		if (panelMgr->GetNthPanelInfo(i, uid, nil, &widgetID) && uid == wanted && wanted != kInvalidUID)
			return widgetID.Get();
	}
	return panel->GetWidgetID().Get();
}

/* InDesign's own window (2026-12-11) - KIDMCPUIMainWindow.cpp does the work. */
bool KIDMCPUIUiReader::AppWindow(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why)
{
	return KIDMCPUIMainWindow::Read(left, top, right, bottom, state, why);
}

bool KIDMCPUIUiReader::SetAppWindowBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why)
{
	return KIDMCPUIMainWindow::SetBounds(left, top, right, bottom, why);
}

bool KIDMCPUIUiReader::SetAppWindowState(int32 state, std::string& why)
{
	return KIDMCPUIMainWindow::SetState(state, why);
}

void KIDMCPUIUiReader::RecentActions(std::vector<KIDMCPRecentAction>& out)
{
	KIDMCPUIRepeat::Recent(out);
}

bool KIDMCPUIUiReader::RepeatRecentAction(int32 number, std::string& why)
{
	return KIDMCPUIRepeat::RepeatNumber(number, why);
}

bool KIDMCPUIUiReader::WatchActions(bool on, std::string& why)
{
	return KIDMCPUIRepeat::Turn(on, why);
}

/* What InDesign skipped reading an IDML or a snippet (2026-12-17) - the model half asks once InDesign is at the top of its event
   loop (KIDMCPImportProblems). */
void KIDMCPUIUiReader::ShowImportProblems(const std::string& text)
{
	PMString said;
	said.SetUTF8String(text);
	said.SetTranslatable(kFalse);
	CAlert::WarningAlert(said);
}

// End, KIDMCPUIUiReader.cpp.
