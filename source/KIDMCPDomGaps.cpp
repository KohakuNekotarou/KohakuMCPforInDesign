//========================================================================================
//
//  KIDMCPDomGaps.cpp - see KIDMCPDomGaps.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IAssignment.h"			// GetStories / GetName - what an assignment holds
#include "IAssignmentMgr.h"			// AddToAssignmentCmd - the Assignments panel's Add to Assignment
#include "IAssignmentUtils.h"		// NormalizeTextModelRef - a frame's story (kesAddContent's export)
#include "IExtendScriptUtils.h"		// RunScriptInEngine - the DOM's own export of a story as InCopy content (ExportAsInCopy)
#include "IScriptEngine.h"			// the engine of the script that called
#include "ILinkUtils.h"				// FindLink - a story with no link is no InCopy content yet
#include "ITextModel.h"				// the story's first characters - its content file's name
#include "IBarcodeFacade.h"			// IsQRCode - InDesign's own answer, asked of the EPS item (another plug-in measured: not of its frame)
#include "IBook.h"					// GetBookFileSpec
#include "IBookContentMgr.h"		// GetContentIndex - a chapter of this book (kesSelectedBookContents written)
#include "ScriptingDefs.h"			// p_GetHomeScreenVisibility - app.homeScreenVisible (kesFrontBook written)
#include "IDocument.h"				// GetDocWorkSpace - the swatch list a colour is named in
#include "IObjectWalker.h"			// document.kesQRCodes - another plug-in's walk
#include "IRenderingObject.h"		// a Swatch given as an object is one
#include "ISwatchList.h"			// FindSwatch - a colour given by its name
#include "IBookManager.h"			// GetBookCount / GetNthBook - the open books
#include "IGeometry.h"				// a page item has one
#include "IHierarchy.h"				// a frame's one child
#include "IIndexTOCReferences.h"	// a TOC style's references: the stories made from it (story.kesAppliedTOCStyle)
#include "IKIDMCPUiReader.h"		// the Book panel and the panels - the UI half's
#include "IKIDMCPWindowQuery.h"		// PanelBox / SetPanelBox / ClosePanel - a panel's box and its close box (2026-12-08)
#include "TransformUtils.h"			// TransformInnerRectToPasteboard - a page's top-left (ItemAt)
#include "SpreadID.h"				// kPageBoss - [page, x, y] is a page (ItemAt)
#include "ITOCStyleNameTable.h"		// a document's TOC styles
#include "IPersistUIDData.h"		// IID_IQRCODEDATAUID - where a QR code's contents are kept
#include "IQRCodeMetaData.h"		// GetQRCodeColorUID
#include "IQREmailData.h"
#include "IQRHyperLinkData.h"
#include "IQRPlainTextData.h"
#include "IQRSmsData.h"				// IQRSMSData
#include "IQRvCardData.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISession.h"

// General includes:
#include "EPSID.h"					// kEPSItem, IID_IQRCODEDATAUID
#include "TextID.h"					// kTextStoryBoss
#include "TOCID.h"					// IID_ISTORYPERSISTUIDDATA - what a TOC style's reference names
#include "ErrorUtils.h"				// PMSetGlobalErrorCode - a refused add said in words
#include "FileUtils.h"				// IsEqual - the front book's file and an open book's
#include "ObjectWalkerScopeOptions.h"
#include "TextWalkerServiceProviderID.h"	// kObjectWalkerBoss
#include "CreateObject.h"			// ::CreateObject2
#include "CmdUtils.h"				// ProcessScheduledCmds - after the DOM's export (ExportAsInCopy)
#include "Command.h"				// KIDMCPSetEmperorDateCmd
#include "IBoolData.h"				// the Japanese era calendar flag the command carries
#include "ICommand.h"
#include "ITextVariable.h"			// GetEmperorDate / SetEmperorDate - a date text variable's Japanese era calendar
#include "ITextVariableTable.h"		// QueryVariable - the variable a scripting TextVariable names
#include "TextScriptID.h"			// c_DatePrefs - the options object a date variable has (AccessEmperorDate)
#include "ScriptingID.h"			// kPropertyNotApplicableError - the Japanese era calendar of a variable no longer a date variable
#include "IK2ServiceRegistry.h"		// the composers there are (kTextEngineService) - AccessDefaultComposer
#include "IK2ServiceProvider.h"		// a composer's name key ("HL Composer J")
#include "IStyleGroupManager.h"		// GetRootStyleUID - the root paragraph style, whose composer is the default composer
#include "IStyleInfo.h"
#include "IStyleUtils.h"			// CreateEditStyleCmd - the root style edited as Preferences' OK edits it
#include "ITextAttrClassID.h"		// the composer attribute's ClassID (kTextAttrComposerBoss)
#include "ITextAttributes.h"		// a style's and a workspace's attributes
#include "AttributeBossList.h"		// the root style's fonts in one edit (RootStyleTakesBasicFont)
#include "IWorkspace.h"				// the application's workspace (app.kesDefaultComposer)
#include "ICommandSequence.h"		// one undo step on a document
#include "TextAttrID.h"				// kTextAttrComposerBoss, kApplyTextAttrToWorkspaceCmdBoss
#include "IScriptUtils.h"			// the INX export client's DOM - a PDF comment's destination (CommentTarget)
#include "IScriptManager.h"
#include "IShowAlertRegistryUtils.h"	// Reset All Warning Dialogs (app.kesResetWarningDialogs)
#include "IScriptRequestHandler.h"
#include "IScriptVersionInfo.h"
#include "IApplication.h"
#include "RequestContext.h"			// EngineContext - that client's
#include "INXCoreID.h"				// kINXTraditionalExportScriptManagerBoss
#include "PDFID.h"					// kAnnotationTextDestinationBoss / PageItem / Page
#include "ITextScriptUtils.h"		// QueryTextObject - the range as a scripting Text
#include "RangeData.h"
#include "IPageList.h"
#include "IDocumentLayer.h"
#include "KIDMCPTextFoci.h"			// text_focus's pins (ToolInDom)
#include "KIDMCPKeep.h"				// keep's copies (ToolInDom)
#include "IFootnoteNumber.h"		// a footnote's or an endnote's number (NoteNumber)
#include "IOwnedItem.h"				// where its reference is in the text
#include "IFrameList.h"				// a story's first frame, on the way up to what holds it in text (OutermostStory)
#include "ITextFrameColumn.h"
#include "KIDMCPTableWhere.h"		// ComposeThrough - the story composed through the reference first
#include "IStringData.h"			// the name a TextVariable proxy carries; a hyperlink's alt text
#include "IHyperlink.h"				// a hyperlink - hyperlink.kesAltText
#include "IHyperlinkFacade.h"		// ChangeHyperlink / HyperlinkChanges - its alt text written
#include "HyperlinkID.h"			// IID_IHYPERLINKALTTEXTDATA
#include "IObjectStyleInfo.h"		// an object style's shortcut (style.kesShortcut)
#include "ITableStylesFacade.h"		// CreateEditTableStyleCmd - a table style's edit command
#include "ICellStylesFacade.h"		// CreateEditCellStyleCmd - a cell style's
#include "IShortcutUtils.h"			// a shortcut spelled and read as InDesign spells it
#include "KIDMCPShortcutText.h"		// a shortcut a script typed, read in any case and in English as well (2026-11-04)
#include "IUIDData.h"				// the object style an info edit is for
#include "VirtualKey.h"
#include "KBSCModifierDefs.h"		// kControl / kShift / kOption / kMacControl
#include "GlobalTime.h"				// the shortcut's time stamp
#include "GenericID.h"				// kEditObjectStyleCmdBoss / kEditObjectStyleInfoSubCmdBoss / IID_IDONOTIFYFLAG
#include "KIDMCPID.h"				// kKIDMCPSetEmperorDateCmdBoss / Impl
#include "TextIterator.h"
#include "KIDMCPCmdWatch.h"			// Quiet - a scroll's kUpdateDocumentUIStateCmd is not the script's work (PutView)
#include "KIDMCPTextEvents.h"		// StoryVersion / DocumentVersion - kesChangeCount (2026-11-06)
#include <algorithm>				// find - two frames of one story
#include <cstdio>					// snprintf - JsString's \uXXXX
#include <cstring>					// strlen - the keep tool's words said as kesPutBack's (ToolInDom)
#include <new>					// placement new - ZeroPaddedHyperlinkChanges
#include <set>
#include "PersistUtils.h"			// ::GetUIDRef / ::GetDataBase
#include "UIDList.h"
#include "Utils.h"
#include "WideString.h"

#include <sstream>
#include <vector>
#include <cstdlib>					// atoi - a function key's number
#include <string>
#include <windows.h>				// GetCursorPos / GetAsyncKeyState / GetForegroundWindow - the pointer and the keys now

// Project includes:
#include "KIDMCPDomGaps.h"
#include "KIDMCPClickEvents.h"		// LastClick - app.kesLastClick (2026-12-11)
#include "KIDMCPStoryLock.h"			// HeldWords - kesPutBack into a locked story, refused as InDesign does
#include "KIDMCPScriptingDefs.h"
#include "KIDMCPScriptText.h"		// ThreadTextEnd

namespace
{

ScriptData TextValue(const PMString& s)		// (Text until 2026-11-03: TextIterator.h brings a namespace Text, and the name became ambiguous)
{
	ScriptData d;
	d.SetWideString(WideString(s));
	return d;
}

ScriptData TextUtf8(const std::string& s)
{
	PMString p;
	p.SetUTF8String(s);
	p.SetTranslatable(kFalse);
	return TextValue(p);
}

ScriptData Object(const UIDRef& ref)
{
	if (ref.GetDataBase() == nil || ref.GetUID() == kInvalidUID)
		return ScriptData((IScript*) nil);
	InterfacePtr<IScript> s(ref, UseDefaultIID());
	return ScriptData(s);
}

/* The QR code's EPS item for an item - the item itself, or a frame's one child - and its data boss; an invalid UIDRef when it
   is none. Another plug-in's QREpsOf, measured there on sixteen QR codes in sixteen places: IsQRCode takes the EPS item
   and is asked of EPS items only (a facade is not safe on every item). */
UIDRef QREpsOf(const UIDRef& item, UIDRef& outData)
{
	IDataBase* const db = item.GetDataBase();
	if (db == nil || item.GetUID() == kInvalidUID || !db->IsValidUID(item.GetUID()))
		return UIDRef();
	UIDRef eps = item;
	if (db->GetClass(item.GetUID()) != kEPSItem)
	{
		InterfacePtr<IHierarchy> hier(item, UseDefaultIID());
		if (hier == nil || hier->GetChildCount() != 1)
			return UIDRef();
		eps = UIDRef(db, hier->GetChildUID(0));
		if (db->GetClass(eps.GetUID()) != kEPSItem)
			return UIDRef();
	}
	Utils<Facade::IBarcodeFacade> barcode;
	if (!barcode.Exists() || barcode->IsQRCode(eps) == kFalse)
		return UIDRef();
	InterfacePtr<IPersistUIDData> data(eps, IID_IQRCODEDATAUID);
	if (data == nil || data->GetUID() == kInvalidUID || !db->IsValidUID(data->GetUID()))
		return UIDRef();
	outData = UIDRef(db, data->GetUID());
	return eps;
}

/* A QR code's kind and contents - the contents in the order of the DOM's create...QRCode arguments, so a script can make one
   again with them (createHyperlinkQRCode(urlLink), createPlainTextQRCode(plainText), createTextMsgQRCode(cellNumber,
   textMessage), createEmailQRCode(emailAddress, subject, body), createVCardQRCode(firstName ... website)) - and its colour.
   The kind is which interface the data boss answers: no method says it. false: not a QR code. */
bool ReadQR(const UIDRef& item, std::string& kind, std::vector<PMString>& fields, UIDRef& color)
{
	UIDRef data;
	const UIDRef eps = QREpsOf(item, data);
	if (eps.GetUID() == kInvalidUID)
		return false;
	InterfacePtr<IQRHyperLinkData> web(data, UseDefaultIID());
	InterfacePtr<IQRPlainTextData> text(data, UseDefaultIID());
	InterfacePtr<IQRSMSData> sms(data, UseDefaultIID());
	InterfacePtr<IQREmailData> mail(data, UseDefaultIID());
	InterfacePtr<IQRvCardData> card(data, UseDefaultIID());
	if (web != nil)
	{
		kind = "Web";
		fields.push_back(web->GetLink());
	}
	else if (text != nil)
	{
		kind = "Text";
		fields.push_back(text->GetText());
	}
	else if (sms != nil)
	{
		kind = "SMS";
		fields.push_back(sms->GetPhoneNumber());
		fields.push_back(sms->GetMessage());
	}
	else if (mail != nil)
	{
		kind = "Email";
		fields.push_back(mail->GetAddress());
		fields.push_back(mail->GetSubject());
		fields.push_back(mail->GetMessage());
	}
	else if (card != nil)
	{
		kind = "vCard";
		fields.push_back(card->GetFirstName());
		fields.push_back(card->GetLastName());
		fields.push_back(card->GetJobTitle());
		fields.push_back(card->GetCellNo());
		fields.push_back(card->GetTelNo());
		fields.push_back(card->GetEmail());
		fields.push_back(card->GetOrganization());
		fields.push_back(card->GetStreetAddress());
		fields.push_back(card->GetCity());
		fields.push_back(card->GetState());
		fields.push_back(card->GetCountry());
		fields.push_back(card->GetZip());
		fields.push_back(card->GetWebsite());
	}
	else
		return false;
	// The colour: the data boss's metadata, else the EPS item's (which of the two carries it is not measured).
	UID swatch = kInvalidUID;
	{
		InterfacePtr<IQRCodeMetaData> meta(data, UseDefaultIID());
		if (meta != nil)
			swatch = meta->GetQRCodeColorUID();
	}
	if (swatch == kInvalidUID)
	{
		InterfacePtr<IQRCodeMetaData> meta(eps, UseDefaultIID());
		if (meta != nil)
			swatch = meta->GetQRCodeColorUID();
	}
	// NONE KEPT IS BLACK (2026-11-03, measured): a QR code made with no swatch keeps none, and InDesign treats it as [Black] - Object
	//  > Edit QR Code opened on one shows [Black] chosen on its Colour tab, and it draws as the Black one does. It read null here,
	//  which the description had given to a frame holding no QR code. The document's Black is what it is, then.
	if (swatch == kInvalidUID)
	{
		IDataBase* const db = data.GetDataBase();
		InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
		InterfacePtr<ISwatchList> swatches(doc != nil ? doc->GetDocWorkSpace() : UIDRef(), UseDefaultIID());
		if (swatches != nil)
			swatch = swatches->GetBlackSwatchUID();
	}
	if (swatch != kInvalidUID && data.GetDataBase()->IsValidUID(swatch))
		color = UIDRef(data.GetDataBase(), swatch);
	return true;
}

/* Every QR code of a document as its FRAME's UID, one each, in the order InDesign's own object search walks them: another plug-in's
   CollectFrames (another plug-in's code - measured there on sixteen QR codes in sixteen places: parent pages, the pasteboard, groups,
   inline and anchored items, a table's graphic cells, overset text, hidden and locked layers, hidden spreads). A walker of its
   own (kObjectWalkerBoss), every Include on and the Type All Frames: nothing selected, scrolled or alerted. */
void CollectQRFrames(const UIDRef& docRef, std::vector<UID>& outFrames)
{
	outFrames.clear();
	IDataBase* const db = docRef.GetDataBase();
	if (db == nil)
		return;
	InterfacePtr<IObjectWalker> walker(::CreateObject2<IObjectWalker>(kObjectWalkerBoss));
	if (walker == nil)
		return;
	ObjectWalkerScopeOptions options(kTrue, kTrue, kTrue, kTrue, kTrue, ObjectWalkerScopeOptions::kAllFrames,
		ObjectWalkerScopeOptions::kDocument);
	options.SetDocumentToBeSearched(docRef);
	walker->Initialize(options);
	std::set<UID> seen;
	for (int32 step = 0; step < 100000; ++step)		// (a guard on a walk that never ends; a frame met again is listed once)
	{
		UIDRef item;
		const IObjectWalker::WalkerState state = walker->GetNextItem(item);
		if (item.GetDataBase() == db && item.GetUID() != kInvalidUID)
		{
			UIDRef data;
			const UIDRef eps = QREpsOf(item, data);
			if (eps.GetUID() != kInvalidUID)
			{
				UID frame = item.GetUID();
				if (eps.GetUID() == item.GetUID())
				{
					InterfacePtr<IHierarchy> hier(eps, UseDefaultIID());
					frame = (hier != nil) ? hier->GetParentUID() : kInvalidUID;
				}
				if (frame != kInvalidUID && seen.insert(frame).second)
					outFrames.push_back(frame);
			}
		}
		if (state == IObjectWalker::kWalkCompleted || state == IObjectWalker::kEndOfDocumentReached)
			break;
	}
}

/* THE STORIES A TOC STYLE MADE (2026-11-03): InDesign keeps the tie on the TOC style's side - its references (IIndexTOCReferences, "the TOC style's link manager" in
   ITOCDataLinkHelper.h), each a kIndexTOCDataBoss naming its story (IID_ISTORYPERSISTUIDDATA) and its style. IDML writes it as
   Story/@AppliedTOCStyle; the scripting DOM has neither direction. Measured with a probe:
   the style a TOC was made with holds one reference to its story, a style never placed holds none. Stories still in the document
   only, each once. */
void StoriesOfTOCStyle(const UIDRef& style, std::vector<UID>& out)
{
	out.clear();
	IDataBase* const db = style.GetDataBase();
	InterfacePtr<IIndexTOCReferences> refs(db != nil ? style : UIDRef(), UseDefaultIID());
	if (refs == nil)
		return;
	for (int32 i = 0; i < refs->GetNumReferences(); ++i)
	{
		const UIDRef ref = refs->GetNthReferenceUID(i);
		if (ref.GetDataBase() != db || ref.GetUID() == kInvalidUID || !db->IsValidUID(ref.GetUID()))
			continue;
		InterfacePtr<IPersistUIDData> story(ref, IID_ISTORYPERSISTUIDDATA);
		const UID uid = (story != nil) ? story->GetUID() : kInvalidUID;
		if (uid == kInvalidUID || !db->IsValidUID(uid) || db->GetClass(uid) != kTextStoryBoss)
			continue;
		bool seen = false;
		for (size_t k = 0; k < out.size() && !seen; ++k)
			seen = (out[k] == uid);
		if (!seen)
			out.push_back(uid);
	}
}

/* The TOC style a story was made from - every TOC style of its document asked (ITOCStyleNameTable on its workspace) - or an invalid
   UIDRef: a story no table of contents made, or one whose style is gone. */
UIDRef TOCStyleOfStory(const UIDRef& story)
{
	IDataBase* const db = story.GetDataBase();
	if (db == nil || story.GetUID() == kInvalidUID)
		return UIDRef();
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	InterfacePtr<ITOCStyleNameTable> table(doc != nil ? doc->GetDocWorkSpace() : UIDRef(), UseDefaultIID());
	if (table == nil)
		return UIDRef();
	for (int32 i = 0; i < table->GetNumStyles(); ++i)
	{
		const UIDRef style(db, table->GetNthStyle(i));
		std::vector<UID> stories;
		StoriesOfTOCStyle(style, stories);
		for (size_t k = 0; k < stories.size(); ++k)
			if (stories[k] == story.GetUID())
				return style;
	}
	return UIDRef();
}

/* The open book whose file this is, or nil (not AddRef'd: IBookManager hands its books out so). */
IBook* OpenBook(const IDFile& file)
{
	InterfacePtr<IBookManager> books(GetExecutionContextSession(), UseDefaultIID());
	if (books == nil)
		return nil;
	for (int32 i = 0; i < books->GetBookCount(); ++i)
	{
		IBook* const book = books->GetNthBook(i);
		if (book != nil && FileUtils::IsEqual(book->GetBookFileSpec(), file) != kFalse)
			return book;
	}
	return nil;
}

/** The pretend pointer (SetPretendPointer): a screen point app.kesPointer reads in place of the mouse's, for one run_extendscript. */
bool	gPretendOn = false;
int32	gPretendX = 0;
int32	gPretendY = 0;

/* One of the DOM's own properties of an object, through the request handler of the calling script's client, as the script reads it
   (KIDMCPCaret's ReadDom). THE REQUEST DATA DOES NOT OUTLIVE THIS READ (one kept past it took
   InDesign down when the document closed). A refusal leaves no global error behind. */
bool ReadDom(IScriptRequestData* data, IScript* script, const ScriptID& id, ScriptData& out)
{
	InterfacePtr<IScriptEngine> engine(data->GetRequestContext().QueryScriptEngine());
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptRequestHandler> handler(utils.Exists() ? utils->QueryScriptRequestHandler(data->GetRequestContext()) : nil);
	InterfacePtr<IScriptRequestData> request(engine != nil ? engine->CreateScriptRequestData() : nil);
	if (handler == nil || request == nil)
		return false;
	request->SetRequestContext(data->GetRequestContext());
	if (handler->DoGetProperty(script, id, request) != kSuccess || request->GetNumReturnData(script) == 0
		|| request->GetNthReturnData(script, 0).GetErrorCode() != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return false;
	}
	out = request->GetNthReturnData(script, 0).GetReturnValue();
	return true;
}

}	// anonymous namespace


void KIDMCPDomGaps::SetPretendPointer(bool on, int32 x, int32 y)
{
	gPretendOn = on;
	gPretendX = x;
	gPretendY = y;
}


bool KIDMCPDomGaps::Get(ScriptID propID, IScript* script, ScriptData& out, IScriptRequestData* data)
{
	switch (propID.Get())
	{
		// HAS IT CHANGED SINCE I LAST LOOKED (2026-11-06, capability catalog B-5 - and the document's dirty flag).
		//  story.kesChangeCounts: the three counters its text model keeps - characters put in, taken out or replaced; the
		//  attributes any of them may have (styles and overrides); and the rest (tables, inlines - ITextModel.h). They go BACK
		//  with an undo (the dogfood, measured) - which change, not whether.
		case p_KIDMCPStoryChangeCount:
		{
			InterfacePtr<ITextModel> model(script, UseDefaultIID());
			ScriptListData list;
			if (model != nil)
			{
				ScriptData text, attributes, other;
				text.SetInt32(static_cast<int32>(model->GetTextChangeCount()));
				attributes.SetInt32(static_cast<int32>(model->GetAttrChangeCount()));
				other.SetInt32(static_cast<int32>(model->GetOtherChangeCount()));
				list.push_back(text);
				list.push_back(attributes);
				list.push_back(other);
			}
			out = ScriptData(list);
			return true;
		}

		// kesChangeCount, of a story or a document: one number that only goes up and moves whenever it changed - a do, an undo or
		//  a redo, whoever made it (KIDMCPTextEvents::StoryVersion / DocumentVersion). NOT THE COMMAND GENERATION ITSELF ANY MORE
		//  (2026-11-06, the dogfood): an undo passes no command, and a document undone read as unchanged.
		case p_KIDMCPDocumentChangeCount:
		{
			const UIDRef ref = ::GetUIDRef(script);
			InterfacePtr<ITextModel> model(script, UseDefaultIID());
			const uint32 version = (model != nil)
				? KIDMCPTextEvents::StoryVersion(ref.GetDataBase(), ref.GetUID(), model->GetChangeCount())
				: KIDMCPTextEvents::DocumentVersion(ref.GetDataBase());
			out.SetInt32(static_cast<int32>(version & 0x7fffffff));
			return true;
		}

		case p_KIDMCPQRCodeType:
		case p_KIDMCPQRCodeContents:
		case p_KIDMCPQRCodeColor:
		{
			std::string kind;
			std::vector<PMString> fields;
			UIDRef color;
			const bool isQR = ReadQR(::GetUIDRef(script), kind, fields, color);
			if (propID.Get() == p_KIDMCPQRCodeType)
				out = TextUtf8(isQR ? kind : std::string());
			else if (propID.Get() == p_KIDMCPQRCodeContents)
			{
				ScriptListData list;
				for (size_t i = 0; i < fields.size(); ++i)
					list.push_back(TextValue(fields[i]));
				out = ScriptData(list);
			}
			else
				out = Object(color);
			return true;
		}

		case p_KIDMCPQRCodes:
		{
			std::vector<UID> frames;
			const UIDRef docRef = ::GetUIDRef(script);
			IDataBase* const db = docRef.GetDataBase();
			if (db != nil)
				CollectQRFrames(UIDRef(db, db->GetRootUID()), frames);
			ScriptListData list;
			for (size_t i = 0; i < frames.size(); ++i)
				list.push_back(Object(UIDRef(db, frames[i])));
			out = ScriptData(list);
			return true;
		}

		case p_KIDMCPLastClick:
		{
			// app.kesLastClick (2026-12-11): the last click the click events told - KIDMCPClickEvents.
			KIDMCPClickEvents::LastClick(data, out);
			return true;
		}

		case p_KIDMCPPointer:
		{
			// app.kesPointer (2026-11-03): where the mouse pointer is NOW on InDesign's layout - [page, x, y, item], x and y from that
			// page's top-left - or [] over anything else. A script cannot read the pointer at all (ScriptUI hears the mouse in its own
			// windows only). The reading is the UI half's (IKIDMCPUiReader::PointOnLayout - the layout view is a UI widget).
			// X AND Y IN THE SCRIPT'S UNITS (2026-11-03, used as a script writer would: on a millimetre document a point read in
			//  points and written back as millimetres missed) - app.scriptPreferences.measurementUnit, or the document's rulers, as
			//  geometricBounds is read: ScriptData::SetUnit, the providers' own way. Pasteboard points stay points (resolve()'s).
			ScriptListData list;
			POINT cursor = { 0, 0 };
			InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			IDataBase* db = nil;
			UID page = kInvalidUID;
			UID item = kInvalidUID;
			PMReal px = 0, py = 0;
			// (2026-11-07 late night) run_extendscript pointer= stands in for the mouse for its call (SetPretendPointer).
			const bool pretend = gPretendOn;
			if (pretend)
			{
				cursor.x = gPretendX;
				cursor.y = gPretendY;
			}
			if (ui != nil && (pretend || ::GetCursorPos(&cursor) != FALSE)
				&& (pretend ? ui->PointOnLayoutCovered(cursor.x, cursor.y, db, page, px, py, item)		// stands for a person's over InDesign
							: ui->PointOnLayout(cursor.x, cursor.y, db, page, px, py, item)))
			{
				list.push_back(Object(UIDRef(db, page)));
				ScriptData sx, sy;
				InterfacePtr<IScript> pageScript(UIDRef(db, page), UseDefaultIID());
				if (data != nil && pageScript != nil)
				{
					sx.SetUnit(px, ScriptData::kXCoordinate, pageScript, data->GetRequestContext());
					sy.SetUnit(py, ScriptData::kYCoordinate, pageScript, data->GetRequestContext());
				}
				else
				{
					sx.SetPMReal(::Round(px * 1000) / 1000);
					sy.SetPMReal(::Round(py * 1000) / 1000);
				}
				list.push_back(sx);
				list.push_back(sy);
				list.push_back(Object(UIDRef(db, item)));
			}
			out = ScriptData(list);
			return true;
		}

		case p_KIDMCPFrontBook:
		{
			InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			IDFile file;
			IBook* const book = (ui != nil && ui->FrontBookFile(file)) ? OpenBook(file) : nil;
			out = Object(book != nil ? ::GetUIDRef(book) : UIDRef());
			return true;
		}

		case p_KIDMCPSelectedBookContents:
		{
			ScriptListData list;
			InterfacePtr<IBook> book(script, UseDefaultIID());
			InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			std::vector<UID> contents;
			int32 total = 0;
			if (book != nil && ui != nil && ui->BookSelection(book->GetBookFileSpec(), contents, total))
			{
				IDataBase* const db = ::GetDataBase(book);
				for (size_t i = 0; i < contents.size(); ++i)
					list.push_back(Object(UIDRef(db, contents[i])));
			}
			out = ScriptData(list);
			return true;
		}

		case p_KIDMCPPlacement:
		case p_KIDMCPIconic:
		case p_KIDMCPClosed:
		{
			InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			std::string place;
			bool icons = false, closed = false;
			if (ui == nil || !ui->PanelPlacement(script, place, icons, closed))
				place.clear();
			if (propID.Get() == p_KIDMCPPlacement)
				out = TextUtf8(place);
			else
				out.SetBoolean((propID.Get() == p_KIDMCPIconic ? icons : closed) ? kTrue : kFalse);
			return true;
		}

		case p_KIDMCPScreenBounds:
		{
			// panel.kesScreenBounds (2026-12-08): the panel's own box in screen pixels, [top, left, bottom, right] as a window's
			//  bounds reads - and [] while the panel is not on screen: a box it does not have is not made up.
			InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			InterfacePtr<IKIDMCPWindowQuery> windows(GetExecutionContextSession(), UseDefaultIID());
			const uint32 widget = (ui != nil) ? ui->PanelWidgetOfScript(script) : 0;
			int32 box[4] = { 0, 0, 0, 0 };		// left, top, right, bottom
			std::string why;
			ScriptListData list;
			if (widget != 0 && windows != nil && windows->PanelBox(widget, box[0], box[1], box[2], box[3], why))
			{
				const int32 order[4] = { box[1], box[0], box[3], box[2] };
				for (size_t i = 0; i < 4; ++i)
				{
					ScriptData edge;
					edge.SetInt32(order[i]);
					list.push_back(edge);
				}
			}
			out = ScriptData(list);
			return true;
		}

		case p_KIDMCPAppliedTOCStyle:
			// story.kesAppliedTOCStyle (2026-11-03): the TOC style it was made from, or null (StoriesOfTOCStyle).
			out = Object(TOCStyleOfStory(::GetUIDRef(script)));
			return true;

		case p_KIDMCPTOCStories:
		{
			// tocStyle.kesStories (2026-11-03, the same request): the tables of contents made from it - [] for a style never placed.
			const UIDRef style = ::GetUIDRef(script);
			std::vector<UID> stories;
			StoriesOfTOCStyle(style, stories);
			ScriptListData list;
			for (size_t i = 0; i < stories.size(); ++i)
				list.push_back(Object(UIDRef(style.GetDataBase(), stories[i])));
			out = ScriptData(list);
			return true;
		}

		case p_KIDMCPViewCenter:
		case p_KIDMCPViewOrigin:
		{
			// layoutWindow.kesViewCenter / kesViewOrigin (2026-11-03, KohakuExtendScriptLayoutViewLocation): [x, y] in
			// pasteboard points, to a thousandth (kesPointer's rounding). The view is the UI half's (IKIDMCPUiReader::ViewLocation);
			// a window it cannot read answers [].
			InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			PMPoint at;
			ScriptListData list;
			if (ui != nil && ui->ViewLocation(script, propID.Get() == p_KIDMCPViewCenter, at))
			{
				ScriptData x, y;
				x.SetPMReal(::Round(at.X() * 1000) / 1000);
				y.SetPMReal(::Round(at.Y() * 1000) / 1000);
				list.push_back(x);
				list.push_back(y);
			}
			out = ScriptData(list);
			return true;
		}

		default:
			return false;
	}
}


/* KIDMCPSetEmperorDateCmd - the Japanese era calendar flag of the date text variable in the item list (kTextVariableDataBoss) set to IBoolData's
   (2026-11-03, dateVariablePreference.kesEmperorDate). ITextVariable's setter is persistent - measured with
   a probe: it dirtied the variable's boss, its flags read 0x10000 and its instance read
   Reiwa 8 - so inside a command's Do it is an ordinary undoable change; InDesign's own kChangeTextVariableCmdBoss takes a
   ChangeVariableInfo the SDK declares and never defines (another probe met the same wall). */
class KIDMCPSetEmperorDateCmd : public Command
{
public:
	KIDMCPSetEmperorDateCmd(IPMUnknown* boss) : Command(boss) {}
	virtual ~KIDMCPSetEmperorDateCmd() {}
	bool16 LowMemIsOK() const { return kFalse; }

protected:
	void Do()
	{
		InterfacePtr<const IBoolData> flag(this, UseDefaultIID());
		InterfacePtr<ITextVariable> variable((fItemList.Length() > 0) ? fItemList.GetRef(0) : UIDRef(nil, kInvalidUID), UseDefaultIID());
		if (flag == nil || variable == nil)
		{
			ErrorUtils::PMSetGlobalErrorCode(kFailure);
			return;
		}
		variable->SetEmperorDate(flag->GetBool());
	}

	PMString* CreateName()
	{
		PMString* const name = new PMString("Set Japanese Era Date");
		name->SetTranslatable(kFalse);
		return name;
	}
};

CREATE_PMINTERFACE(KIDMCPSetEmperorDateCmd, kKIDMCPSetEmperorDateCmdImpl)


namespace
{
/* The text variable a scripting TextVariable - or one of its preference objects, which stand under it - stands for, addref'd, or
   nil. THE DOM'S TextVariable IS A PROXY (measured on the first run, 2026-11-03: the parent's UIDRef named nothing): it is
   kTextVariableProxyScriptBoss, carrying the variable's NAME in IStringData, and the variable itself (kTextVariableDataBoss) has no
   IScript. So: up the scripting parents, the names they carry, and the database of the
   first that is in one (the document); the first name the document's ITextVariableTable knows is the variable. */
ITextVariable* QueryVariableOf(IScriptRequestData* data, IScript* script)
{
	if (data == nil || script == nil)
		return nil;
	std::vector<PMString> names;
	IDataBase* db = nil;
	InterfacePtr<IScript> at(script, UseDefaultIID());		// a reference of its own, so the walk can let go of each step
	for (int32 step = 0; at != nil && step < 5; ++step)
	{
		InterfacePtr<IStringData> name(at, UseDefaultIID());
		if (name != nil && !name->GetString().IsEmpty())
			names.push_back(name->GetString());
		if (db == nil)
			db = ::GetDataBase(at);
		InterfacePtr<IScript> up(static_cast<IScript*>(at->QueryParent(IID_ISCRIPT, data->GetRequestContext())));
		at = up;
	}
	InterfacePtr<IDocument> doc(db != nil ? UIDRef(db, db->GetRootUID()) : UIDRef(nil, kInvalidUID), UseDefaultIID());
	InterfacePtr<ITextVariableTable> table(doc != nil ? doc->GetDocWorkSpace() : UIDRef(nil, kInvalidUID), UseDefaultIID());
	for (size_t i = 0; table != nil && i < names.size(); ++i)
	{
		ITextVariable* const found = table->QueryVariable(WideString(names[i]));
		if (found != nil)
			return found;
	}
	return nil;
}
}	// anonymous namespace

ErrorCode KIDMCPDomGaps::AccessEmperorDate(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextVariable> variable(QueryVariableOf(data, script));
	if (variable == nil)
	{
		why = "the date variable this belongs to could not be had";
		return kFailure;
	}
	// ONLY WHILE IT IS A DATE VARIABLE (2026-11-03, the re-check, measured): variableOptions hands a DateVariablePreference only to
	//  a creation, modification or output date variable, but one held across `variable.variableType = CUSTOM_TEXT_TYPE` still
	//  answers - InDesign's own format read 1852796517 ('none') there, and this read false and WROTE the flag onto the custom text
	//  variable (an undo step "Set Japanese Era Date"). Asked of the options object the DOM gives the variable now.
	if (variable->GetTextVariableOptionsScriptID(data->GetRequestContext()).Get() != c_DatePrefs)
	{
		why = "this variable is no date variable now (its type was changed after these options were taken) - take its variableOptions again";
		return kPropertyNotApplicableError;
	}
	const UIDRef varRef = ::GetUIDRef(variable);
	if (data->IsPropertyGet())
	{
		ScriptData out;
		out.SetBoolean(variable->GetEmperorDate() ? kTrue : kFalse);
		data->AppendReturnData(script, ScriptID(p_KIDMCPEmperorDate), out);
		return kSuccess;
	}
	if (!data->IsPropertyPut())
		return kFailure;
	ScriptData value;
	bool16 flag = kFalse;
	if (data->ExtractRequestData(p_KIDMCPEmperorDate, value) != kSuccess || value.GetBoolean(&flag) != kSuccess)
	{
		why = "give true or false";
		return kInvalidParameterError;
	}
	if ((variable->GetEmperorDate() != kFalse) == (flag != kFalse))
		return kSuccess;		// as it is: no undo step for nothing
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	InterfacePtr<ICommand> cmd(CmdUtils::CreateCommand(kKIDMCPSetEmperorDateCmdBoss));
	InterfacePtr<IBoolData> carried(cmd, UseDefaultIID());
	if (cmd == nil || carried == nil)
	{
		why = "the command could not be made";
		return kFailure;
	}
	carried->Set(flag);
	cmd->SetItemList(UIDList(varRef));
	const ErrorCode result = CmdUtils::ProcessCommand(cmd);
	if (result != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		why = "InDesign did not take it (error " + std::to_string(result) + ")";
		return result;
	}
	return kSuccess;
}


namespace
{
/* A composer InDesign has: its ClassID, its name key ("HL Composer J") and the name shown ("Adobe Japanese Paragraph Composer" in English - what the
   DOM's composer property reads). */
struct ComposerName
{
	ClassID		fClass;
	std::string	fKey;
	std::string	fShown;
};

/* Every composer of kTextEngineService - the six Preferences > Advanced Type > Default Composer lists, in its order (measured
   2026-11-03 with a probe: Optyca single and paragraph, J single and paragraph, Roman paragraph
   and single). The dialog builds its list from the same registry, so a composer a plug-in adds is here too. */
std::vector<ComposerName> Composers()
{
	std::vector<ComposerName> out;
	InterfacePtr<IK2ServiceRegistry> registry(GetExecutionContextSession(), UseDefaultIID());
	const int32 count = (registry != nil) ? registry->GetServiceProviderCount(kTextEngineService) : 0;
	for (int32 i = 0; i < count; ++i)
	{
		InterfacePtr<IK2ServiceProvider> provider(registry->QueryNthServiceProvider(kTextEngineService, i));
		if (provider == nil)
			continue;
		PMString key;
		provider->GetName(&key);
		PMString shown(key);
		shown.SetTranslatable(kTrue);
		shown.Translate();
		shown.SetTranslatable(kFalse);
		key.SetTranslatable(kFalse);
		ComposerName one;
		one.fClass = ::GetClass(provider);
		one.fKey = key.GetUTF8String().c_str();
		one.fShown = shown.GetUTF8String().c_str();
		out.push_back(one);
	}
	return out;
}

/* The composer an attribute list holds as its own - a style's, a workspace's text defaults' - or kInvalidClass. */
ClassID ComposerHeldBy(const UIDRef& owner)
{
	InterfacePtr<const ITextAttributes> attributes(owner, UseDefaultIID());
	InterfacePtr<const ITextAttrClassID> composer(attributes != nil
		? static_cast<const ITextAttrClassID*>(attributes->QueryByClassID(kTextAttrComposerBoss, ITextAttrClassID::kDefaultIID)) : nil);
	return (composer != nil) ? composer->GetClassData() : kInvalidClass;
}
}	// anonymous namespace

namespace
{
/* No key at all - what a style without a shortcut holds, and what ParseShortcutString leaves for a string it cannot read. */
bool NoKey(const VirtualKey& key)
{
	return key.GetChar() == 0 && key.GetDVKeyCode() == 0;
}
}	// anonymous namespace

ErrorCode KIDMCPDomGaps::AccessStyleShortcut(IScriptRequestData* data, IScript* script, std::string& why)
{
	// A paragraph, character, table or cell style has IStyleInfo; an object style has IObjectStyleInfo only.
	InterfacePtr<IStyleInfo> info(script, UseDefaultIID());
	InterfacePtr<IObjectStyleInfo> objectInfo(script, UseDefaultIID());
	Utils<IShortcutUtils> shortcuts;
	if ((info == nil && objectInfo == nil) || !shortcuts)
	{
		why = "this is no style that has a shortcut";
		return kFailure;
	}
	int16 nowMods = 0;
	const VirtualKey nowKey = (info != nil) ? info->GetKeyboardShortcut(&nowMods) : objectInfo->GetKeyboardShortcut(&nowMods);
	if (data->IsPropertyGet())
	{
		// INDESIGN'S SPELLING, as the Keyboard Shortcuts editor and the style options show it (another plug-in's code
		//  measured why: a table of our own would have to be right about every key of every keyboard).
		PMString spelled;
		if (!NoKey(nowKey))
			spelled = shortcuts->GetShortcutString(nowKey, nowMods);
		spelled.SetTranslatable(kFalse);
		data->AppendReturnData(script, ScriptID(p_KIDMCPShortcut), ScriptData(spelled));
		return kSuccess;
	}
	if (!data->IsPropertyPut())
		return kFailure;
	ScriptData value;
	PMString typed;
	if (data->ExtractRequestData(p_KIDMCPShortcut, value) != kSuccess || value.GetPMString(typed) != kSuccess)
	{
		why = "give the shortcut as a string, spelled as InDesign spells it (Ctrl+Num 1, Shift+Alt+Z, Shift+F1) - an empty one clears it";
		return kInvalidParameterError;
	}
	typed.SetTranslatable(kFalse);
	// Spaces around it are the writer's (2026-11-03: " Ctrl+Num 2 " pasted from elsewhere was refused); inside, "Num 1" has its own.
	typed.StripWhiteSpace(PMString::kLeadingAndTrailingWhiteSpace);
	const bool clearing = typed.IsEmpty();
	VirtualKey key;
	int16 mods = 0;
	if (!clearing)
	{
		// READ AS THE MENU ACTIONS' KEYS ARE (2026-11-04, KIDMCPShortcutText.h): any case, spaces around "+", Space for this InDesign's
		//  own word for the space bar - ParseShortcutString alone read only the dialog's own spelling, case included.
		std::string spelled;
		if (!KIDMCPShortcutText::Read(static_cast<IShortcutUtils*>(shortcuts), typed.GetUTF8String().c_str(), key, mods, spelled, why))
		{
			why += " (an empty string clears it)";
			return kInvalidParameterError;
		}
		if ((mods & (kControl | kShift | kOption | kMacControl)) == 0)
		{
			why = "a style's shortcut needs Ctrl, Alt or Shift - a key alone is what typing types";
			return kInvalidParameterError;
		}
	}
	// A ROOT STYLE TAKES NONE: the style options do not open for [No Paragraph Style], [None] or [No Table Style], and InDesign's own
	//  IDML provider leaves an object style [None]'s untouched (measured). A root is the style based on nothing. One a root holds
	//  all the same (an IDML, another plug-in writing the style directly) can be cleared (2026-11-03, the re-check: it could not).
	if (!clearing && ((info != nil) ? info->GetBasedOn() : objectInfo->GetBasedOn()) == kInvalidUID)
	{
		why = "a root style ([No Paragraph Style], [None], [No Table Style]) takes no shortcut - its style options do not open";
		return kInvalidParameterError;
	}
	if (key == nowKey && mods == nowMods)
		return kSuccess;		// as it is: no undo step for nothing
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	const UIDRef ref = ::GetUIDRef(script);
	GlobalTime now;
	now.CurrentTime();
	// THE ONE SET LAST APPLIES, EVEN TWO WITHIN ONE SCRIPT (2026-11-03, measured: a paragraph style and then a character style given
	//  one shortcut a few milliseconds apart got the same time stamp - the clock steps coarser than that - and InDesign then applied
	//  the first; given a second apart, the later one of any two kinds applied): the time stamp is made later than that of the style
	//  the key applies now (IShortcutUtils::FindShortcutStyle - kesStyleForShortcut's answer).
	if (!clearing)
	{
		IDataBase* const db = ref.GetDataBase();
		InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
		InterfacePtr<IWorkspace> workspace(doc != nil ? doc->GetDocWorkSpace() : UIDRef(db, db->GetRootUID()), UseDefaultIID());
		ClassID strand = kInvalidClass;
		const UID holder = (workspace != nil) ? shortcuts->FindShortcutStyle(workspace, key, mods, &strand) : kInvalidUID;
		if (holder != kInvalidUID && holder != ref.GetUID())
		{
			InterfacePtr<IStyleInfo> holderText(db, holder, UseDefaultIID());
			InterfacePtr<IObjectStyleInfo> holderObject(db, holder, UseDefaultIID());
			const uint64 held = (holderText != nil) ? holderText->GetKeyboardShortcutTimeStamp().GetTime()
							  : (holderObject != nil) ? holderObject->GetKeyboardShortcutTimeStamp().GetTime() : 0;
			if (now.GetTime() <= held)
				now.SetTime(held + 1);
		}
	}
	InterfacePtr<ICommand> cmd;
	if (info != nil)
	{
		// The edit command made from the style - its IStyleInfo a copy of the style's - with the shortcut changed on it, as the
		// table and cell style facades take a shortcut and its time (SnpManipulateTableStyle.cpp passes them).
		const IStyleInfo::StyleType type = info->GetStyleType();
		if (type == IStyleInfo::kTableStyle)
		{
			Utils<Facade::ITableStylesFacade> tableStyles;
			if (tableStyles)
				cmd.reset(tableStyles->CreateEditTableStyleCmd(ref));
		}
		else if (type == IStyleInfo::kCellStyle)
		{
			Utils<Facade::ICellStylesFacade> cellStyles;
			if (cellStyles)
				cmd.reset(cellStyles->CreateEditCellStyleCmd(ref));
		}
		else
		{
			Utils<IStyleUtils> styleUtils;
			if (styleUtils)
				cmd.reset(styleUtils->CreateEditStyleCmd(info));
		}
		InterfacePtr<IStyleInfo> carried(cmd, UseDefaultIID());
		if (cmd == nil || carried == nil)
		{
			why = "the style's edit command could not be made";
			return kFailure;
		}
		carried->SetKeyboardShortcut(key, mods);
		if (!clearing)
			carried->SetKeyboardShortcutTimeStamp(now);
	}
	else
	{
		// AN OBJECT STYLE: the info part of Edit Object Style alone (kEditObjectStyleInfoSubCmdBoss - the style's info as it is to be,
		//  the style, notify). A sub command is kAutoUndo - undone with whatever step came before it (measured: it joined the step
		//  that made the style) - so it is made a step of its own, named as Edit Object Style is.
		//  NOT kEditObjectStyleCmdBoss with no attributes' target: that took InDesign down (2026-11-03, GENERIC PAGE ITEM.RPLN).
		PMString stepName;
		{
			InterfacePtr<ICommand> named(CmdUtils::CreateCommand(kEditObjectStyleCmdBoss));
			if (named != nil)
				named->GetName(&stepName);
		}
		cmd.reset(CmdUtils::CreateCommand(kEditObjectStyleInfoSubCmdBoss));
		InterfacePtr<IObjectStyleInfo> carried(cmd, UseDefaultIID());
		InterfacePtr<IUIDData> target(cmd, UseDefaultIID());
		InterfacePtr<IBoolData> notify(cmd, IID_IDONOTIFYFLAG);
		if (cmd == nil || carried == nil || target == nil)
		{
			why = "the object style's edit command could not be made";
			return kFailure;
		}
		const PMString name(objectInfo->GetName());
		carried->SetName(name, name.IsTranslatable());		// a built-in's translated name kept as it is (measured)
		carried->SetBasedOn(objectInfo->GetBasedOn());
		carried->SetBasedOnStyleName(objectInfo->GetBasedOnStyleName());
		carried->SetKeyboardShortcut(key, mods);
		carried->SetKeyboardShortcutTimeStamp(clearing ? objectInfo->GetKeyboardShortcutTimeStamp() : now);
		target->Set(ref);
		if (notify != nil)
			notify->Set(kTrue);
		cmd->SetItemList(UIDList(ref));
		cmd->SetUndoability(ICommand::kRegularUndo);
		if (!stepName.IsEmpty())
			cmd->SetName(stepName);
	}
	const ErrorCode result = CmdUtils::ProcessCommand(cmd);
	if (result != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		why = "InDesign did not take it (error " + std::to_string(result) + ")";
		return result;
	}
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::StyleForShortcut(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	InterfacePtr<IWorkspace> workspace(doc != nil ? doc->GetDocWorkSpace() : UIDRef(nil, kInvalidUID), UseDefaultIID());
	Utils<IShortcutUtils> shortcuts;
	if (workspace == nil || !shortcuts)
	{
		why = "this document's styles could not be had";
		return kFailure;
	}
	ScriptData value;
	PMString typed;
	if (data->ExtractRequestData(p_KIDMCPShortcutKeys, value) != kSuccess || value.GetPMString(typed) != kSuccess)
	{
		why = "give the shortcut as a string, spelled as kesShortcut reads it (Ctrl+Num 1, Shift+Alt+Z)";
		return kInvalidParameterError;
	}
	typed.SetTranslatable(kFalse);
	typed.StripWhiteSpace(PMString::kLeadingAndTrailingWhiteSpace);
	VirtualKey key;
	int16 mods = 0;
	std::string spelled;
	if (!KIDMCPShortcutText::Read(static_cast<IShortcutUtils*>(shortcuts), typed.GetUTF8String().c_str(), key, mods, spelled, why))
		return kInvalidParameterError;		// read as kesShortcut is written (KIDMCPShortcutText.h)
	// InDesign's own choice: the style of any of the five kinds holding this key with the newest time stamp (measured 2026-11-03 with
	// a probe: A then B finds B, A again finds A, a character style then an object style finds
	// the object style).
	ClassID strand = kInvalidClass;
	const UID found = shortcuts->FindShortcutStyle(workspace, key, mods, &strand);
	data->AppendReturnData(script, ScriptID(e_KIDMCPStyleForShortcut), Object(UIDRef(::GetDataBase(doc), found)));
	return kSuccess;
}


namespace
{

/** A HyperlinkChanges IN ZEROED ROOM WITH SPACE TO SPARE - never one on the stack.

	InDesign's own HyperlinkChanges has grown past the SDK 21.0 header's 240 bytes: 21.6.1's IHyperlinkFacade::ChangeHyperlink
	reads a flag at byte 240 and, when it is set, hands what lies at byte 248 to the hyperlink's data (measured 2026-12-17 in the
	machine code of HYPERLINKS.RPLN; bytes 0-168 read as this header lays them out). A struct on the stack left that flag to
	whatever the stack held there, so now and then InDesign copied garbage into the hyperlink, and a later INX export of it or
	the document's close freed what it had copied: heap corruption, 0xc0000374, after long runs only. Every "change" flag the
	struct has defaults to false, so zeroed bytes past the end read "no change" for each field a later InDesign adds. */
class ZeroPaddedHyperlinkChanges
{
public:
	ZeroPaddedHyperlinkChanges() : fRoom() { fChanges = new (fRoom) HyperlinkChanges(); }
	~ZeroPaddedHyperlinkChanges() { fChanges->~HyperlinkChanges(); }
	HyperlinkChanges& Changes() { return *fChanges; }
private:
	ZeroPaddedHyperlinkChanges(const ZeroPaddedHyperlinkChanges&) = delete;
	ZeroPaddedHyperlinkChanges& operator=(const ZeroPaddedHyperlinkChanges&) = delete;
	alignas(16) unsigned char fRoom[sizeof(HyperlinkChanges) + 1024];
	HyperlinkChanges* fChanges;
};


} // namespace


ErrorCode KIDMCPDomGaps::AccessHyperlinkAltText(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IHyperlink> link(script, UseDefaultIID());
	InterfacePtr<IStringData> alt(link, IID_IHYPERLINKALTTEXTDATA);
	if (link == nil || alt == nil)
	{
		why = "this is no hyperlink that has an alt text";
		return kFailure;
	}
	if (data->IsPropertyGet())
	{
		PMString now(alt->GetString());
		now.SetTranslatable(kFalse);
		data->AppendReturnData(script, ScriptID(p_KIDMCPAltText), ScriptData(now));
		return kSuccess;
	}
	if (!data->IsPropertyPut())
		return kFailure;
	ScriptData value;
	PMString text;
	if (data->ExtractRequestData(p_KIDMCPAltText, value) != kSuccess || value.GetPMString(text) != kSuccess)
	{
		why = "give the alt text as a string (an empty one clears it)";
		return kInvalidParameterError;
	}
	text.SetTranslatable(kFalse);
	if (text == alt->GetString())
		return kSuccess;		// as it is: no undo step for nothing
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	ZeroPaddedHyperlinkChanges room;			// not a HyperlinkChanges on the stack - see ZeroPaddedHyperlinkChanges
	HyperlinkChanges& changes = room.Changes();
	changes.changeHyperlinkAltText = kTrue;
	changes.hyperlinkAltText = text;
	Utils<Facade::IHyperlinkFacade> facade;
	const ErrorCode result = facade.Exists() ? facade->ChangeHyperlink(::GetUIDRef(link), changes) : kFailure;
	if (result != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		why = "InDesign did not take it (error " + std::to_string(result) + ")";
		return result;
	}
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::AccessDefaultComposer(IScriptRequestData* data, IScript* script, std::string& why)
{
	// The workspace: a document's (document.kesDefaultComposer), or the application's - its defaults, what a new document starts from.
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	UIDRef workspace = (doc != nil) ? doc->GetDocWorkSpace() : UIDRef();
	if (doc == nil)
	{
		InterfacePtr<IWorkspace> appWorkspace(GetExecutionContextSession()->QueryWorkspace());
		workspace = ::GetUIDRef(appWorkspace);
	}
	InterfacePtr<IStyleGroupManager> paragraphStyles(workspace.GetDataBase() != nil ? workspace : UIDRef(), IID_IPARASTYLEGROUPMANAGER);
	const UIDRef root(workspace.GetDataBase(), paragraphStyles != nil ? paragraphStyles->GetRootStyleUID() : kInvalidUID);
	if (root.GetUID() == kInvalidUID)
	{
		why = "the paragraph styles here could not be had";
		return kFailure;
	}
	const std::vector<ComposerName> composers = Composers();
	const ClassID now = ComposerHeldBy(root);

	if (data->IsPropertyGet())
	{
		std::string shown;
		for (size_t i = 0; i < composers.size() && shown.empty(); ++i)
			if (composers[i].fClass == now)
				shown = composers[i].fShown;
		if (shown.empty())
		{
			std::ostringstream o;
			o << "the root paragraph style holds a composer InDesign does not list (ClassID 0x" << std::hex << now.Get() << ")";
			why = o.str();
			return kFailure;
		}
		PMString text;
		text.SetTranslatable(kFalse);
		text.SetUTF8String(shown);
		data->AppendReturnData(script, ScriptID(p_KIDMCPDefaultComposer), TextValue(text));
		return kSuccess;
	}
	if (!data->IsPropertyPut())
		return kFailure;

	// The name: as the DOM's composer property takes it - the name shown, or its key with or without "$ID/".
	ScriptData value;
	PMString given;
	if (data->ExtractRequestData(p_KIDMCPDefaultComposer, value) != kSuccess || value.GetPMString(given) != kSuccess)
	{
		why = "give a composer's name, as the composer property reads it";
		return kInvalidParameterError;
	}
	given.SetTranslatable(kFalse);
	std::string name = given.GetUTF8String().c_str();
	if (name.compare(0, 4, "$ID/") == 0)
		name = name.substr(4);
	ClassID wanted = kInvalidClass;
	std::string names;
	for (size_t i = 0; i < composers.size(); ++i)
	{
		if (name == composers[i].fKey || name == composers[i].fShown)
			wanted = composers[i].fClass;
		// WITH ITS KEY (2026-11-03, used as a script writer would): a script written for the English InDesign names "Adobe Paragraph
		//  Composer", which the Japanese one does not call it - the key is the name every language takes.
		names += (i > 0 ? ", \"" : "\"") + composers[i].fShown + "\" ($ID/" + composers[i].fKey + ")";
	}
	if (wanted == kInvalidClass)
	{
		why = "no composer is called \"" + std::string(given.GetUTF8String().c_str()) + "\" - one of " + names
			+ "; the $ID/ key is taken in every language";
		return kInvalidParameterError;
	}
	if (now == wanted && ComposerHeldBy(workspace) == wanted)
		return kSuccess;		// as it is: no command, no undo step
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}

	// AS THE DIALOG'S OK WRITES IT (measured 2026-11-03 with verify watch/touched): kEditTextStyleCmdBoss on the root style, then
	//  kApplyTextAttrToWorkspaceCmdBoss on the workspace - afterwards the dialog shows it, [Basic Paragraph] (which holds none of its own) and
	//  textDefaults read it. A script's textDefaults.composer or [Basic Paragraph].composer leaves the dialog where it was.
	//  On a document one undo step, named; the application's defaults have no undo.
	ICommandSequence* const sequence = (doc != nil) ? CmdUtils::BeginCommandSequence() : nil;
	if (sequence != nil)
	{
		PMString stepName("Set Default Composer");
		stepName.SetTranslatable(kFalse);
		sequence->SetName(stepName);
	}
	InterfacePtr<ITextAttrClassID> attribute(static_cast<ITextAttrClassID*>(::CreateObject(kTextAttrComposerBoss, ITextAttrClassID::kDefaultIID)));
	InterfacePtr<IStyleInfo> rootInfo(root, UseDefaultIID());
	Utils<IStyleUtils> styleUtils;
	ErrorCode result = kFailure;
	if (attribute != nil && rootInfo != nil && styleUtils.Exists())
	{
		attribute->SetClassData(wanted);
		InterfacePtr<ICommand> edit(styleUtils->CreateEditStyleCmd(rootInfo, attribute));
		result = (edit != nil) ? CmdUtils::ProcessCommand(edit) : kFailure;
		if (result == kSuccess)
		{
			InterfacePtr<ICommand> apply(CmdUtils::CreateCommand(kApplyTextAttrToWorkspaceCmdBoss));
			InterfacePtr<ITextAttributes> applied(apply, UseDefaultIID());
			result = kFailure;
			if (apply != nil && applied != nil)
			{
				applied->ApplyAttribute(attribute);
				apply->SetItemList(UIDList(workspace));
				result = CmdUtils::ProcessCommand(apply);
			}
		}
	}
	if (sequence != nil)
	{
		// A command that failed leaves its error set, and the sequence ends with it (a document's change is not left half made).
		if (result != kSuccess && ErrorUtils::PMGetGlobalErrorCode() == kSuccess)
			ErrorUtils::PMSetGlobalErrorCode(result);
		CmdUtils::EndCommandSequence(sequence);
	}
	if (result != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		why = "InDesign did not take it (error " + std::to_string(result) + ")";
		return result;
	}
	return kSuccess;
}

/* document new font= (2026-12-17, a tryout's second point): the root paragraph style given the font [Basic Paragraph] holds.
   paragraphStyles.add() with no basedOn bases a style on the root, [No Paragraph Style], which kept the application's Minion
   Pro under a document made in Kozuka Mincho - the Japanese set in such a style showed as pink boxes. A script may not edit
   the root style (error 516, "Invalid request on a root style"); edited as AccessDefaultComposer edits it, through
   IStyleUtils::CreateEditStyleCmd. [Basic Paragraph] found by its key, as IEndnoteSettings.h finds it. */
ErrorCode KIDMCPDomGaps::RootStyleTakesBasicFont(IDocument* doc, std::string& why)
{
	const UIDRef workspace = (doc != nil) ? doc->GetDocWorkSpace() : UIDRef();
	IDataBase* const db = workspace.GetDataBase();
	InterfacePtr<IStyleGroupManager> paragraphStyles(db != nil ? workspace : UIDRef(), IID_IPARASTYLEGROUPMANAGER);
	// THE KEY AS IEndnoteSettings.h PASSES IT - a translatable PMString: FindByName answers [Basic Paragraph] for it and nothing for
	//  the same key made not translatable (measured 2026-12-17, a probe).
	const PMString basicKey("NormalParagraphStyle");
	const UID rootUID = (paragraphStyles != nil) ? paragraphStyles->GetRootStyleUID() : kInvalidUID;
	const UID basicUID = (paragraphStyles != nil) ? paragraphStyles->FindByName(basicKey) : kInvalidUID;
	if (rootUID == kInvalidUID || basicUID == kInvalidUID)
	{
		why = "its paragraph styles could not be had";
		return kFailure;
	}
	InterfacePtr<ITextAttributes> basic(db, basicUID, UseDefaultIID());
	InterfacePtr<const IPMUnknown> family((basic != nil) ? basic->QueryByClassID(kTextAttrFontUIDBoss, IID_IUNKNOWN) : nil);
	InterfacePtr<const IPMUnknown> face((basic != nil) ? basic->QueryByClassID(kTextAttrFontStyleBoss, IID_IUNKNOWN) : nil);
	if (family == nil || face == nil)
	{
		why = "[Basic Paragraph] holds no font of its own";
		return kFailure;
	}
	InterfacePtr<IStyleInfo> rootInfo(db, rootUID, UseDefaultIID());
	Utils<IStyleUtils> styleUtils;
	if (rootInfo == nil || !styleUtils.Exists())
	{
		why = "the root paragraph style could not be had";
		return kFailure;
	}
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	// The family and its face together, one command: a style's attributes are shared, not copied (AttributeBossList.h).
	AddAttributeList fonts(new AttributeBossList);
	fonts->ApplyAttribute(family, kTextAttrFontUIDBoss);
	fonts->ApplyAttribute(face, kTextAttrFontStyleBoss);
	InterfacePtr<ICommand> edit(styleUtils->CreateEditStyleCmd(rootInfo, fonts, RemoveAttributeList()));
	const ErrorCode result = (edit != nil) ? CmdUtils::ProcessCommand(edit) : kFailure;
	if (result != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		why = "InDesign did not take it (error " + std::to_string(result) + ")";
	}
	return result;
}


namespace
{
/* One property of a scripting object as the INX export client's DOM has it, by its name there, read through that client's request
   handler with a request data of the calling script's engine set to that client (2026-11-03, measured with
   a probe). false - the global error cleared - when it has no such property or it
   answers nothing (an orphan comment's CommentDestination). */
bool ReadInINX(IScript* object, const char* name, const EngineContext& inx, IScriptRequestHandler* handler, IScriptEngine* engine,
			   ScriptData& out)
{
	const ScriptInfo::ObjectScriptElement* const element = (object != nil) ? object->GetObjectInfo(inx) : nil;
	if (element == nil)
		return false;
	for (ScriptInfo::PropertyProviderIterator it = element->Properties(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::PropertyScriptElement* const property = it->Element();
		if (property == nil)
			continue;
		PMString formatted = property->GetFormattedName(inx, kPropertyElement);
		formatted.SetTranslatable(kFalse);
		if (std::string(formatted.GetUTF8String().c_str()) != name)
			continue;
		// THE REQUEST DATA DOES NOT OUTLIVE THIS READ (one kept past it took InDesign down when the
		//  document closed).
		InterfacePtr<IScriptRequestData> request(engine->CreateScriptRequestData());
		if (request == nil)
			return false;
		request->SetRequestContext(inx);
		if (handler->DoGetProperty(object, property->GetScriptID(), request) != kSuccess || request->GetNumReturnData(object) == 0
			|| request->GetNthReturnData(object, 0).GetErrorCode() != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			return false;
		}
		out = request->GetNthReturnData(object, 0).GetReturnValue();
		return true;
	}
	return false;
}

/* An object a destination's property names, by its UIDRef - the calling script's DOM takes it from there. */
UIDRef ObjectRefIn(const ScriptData& value)
{
	InterfacePtr<IScript> object(value.GetType() == ScriptData::s_object ? value.QueryObject() : nil);
	return (object != nil) ? ::GetUIDRef(object) : UIDRef(nil, kInvalidUID);
}
}	// anonymous namespace

ErrorCode KIDMCPDomGaps::CommentTarget(IScriptRequestData* data, IScript* script, bool textOnly, std::string& why)
{
	const ScriptID propID(textOnly ? p_KIDMCPCommentText : p_KIDMCPCommentTarget);
	// THE DESTINATION, AS THE INX DOM HAS IT (2026-11-03): the ExtendScript DOM's PDFComment has no destination; the INX export
	//  client's has CommentDestination - a PDFCommentTextDestination (CommentTextDestinationStory, StartIndex, EndIndex), a
	//  PDFCommentPageItemDestination (...PageItem) or a PDFCommentPageDestination (...Page) - and an orphan answers none. Measured: the
	//  range followed the text as it was edited. (IAnnotationUtils::GetListOfAnnotUIDOnTextRange answers the DESTINATIONS' UIDs,
	//  with the story's own first - not the comments' - and its header includes ITextRangeList.h, which the SDK does not ship.)
	InterfacePtr<IScriptEngine> engine(data->GetRequestContext().QueryScriptEngine());
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptManager> inxManager(utils.Exists() ? utils->QueryScriptManager(kINXTraditionalExportScriptManagerBoss) : nil);
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IScriptVersionInfo> versions(app, UseDefaultIID());
	if (engine == nil || inxManager == nil || versions == nil)
	{
		why = "the INX client's DOM, where a comment's destination is, could not be reached";
		return kFailure;
	}
	const EngineContext inx(inxManager, versions->GetCurrentScriptDOMVersion(), data->GetRequestContext().GetLocale(), nil);
	InterfacePtr<IScriptRequestHandler> handler(utils->QueryScriptRequestHandler(inx));
	if (handler == nil)
	{
		why = "the INX client's request handler could not be had";
		return kFailure;
	}

	ScriptData out((IScript*) nil);
	ScriptData value;
	InterfacePtr<IScript> destination(ReadInINX(script, "CommentDestination", inx, handler, engine, value)
		&& value.GetType() == ScriptData::s_object ? value.QueryObject() : nil);
	const ClassID kind = (destination != nil) ? ::GetClass(destination) : kInvalidClass;
	if (kind == kAnnotationTextDestinationBoss)
	{
		ScriptData story, start, end;
		int32 from = 0, to = 0;
		const UIDRef storyRef = ReadInINX(destination, "CommentTextDestinationStory", inx, handler, engine, story) ? ObjectRefIn(story) : UIDRef(nil, kInvalidUID);
		InterfacePtr<ITextModel> model(storyRef.GetDataBase() != nil ? storyRef : UIDRef(nil, kInvalidUID), UseDefaultIID());
		Utils<ITextScriptUtils> textScripts;
		if (model != nil && textScripts.Exists()
			&& ReadInINX(destination, "CommentTextDestinationStartIndex", inx, handler, engine, start) && start.GetInt32(&from) == kSuccess
			&& ReadInINX(destination, "CommentTextDestinationEndIndex", inx, handler, engine, end) && end.GetInt32(&to) == kSuccess
			&& 0 <= from && from <= to && to <= model->TotalLength())
		{
			// NOT THE STORY'S LAST CHARACTER (2026-11-06, the 11-03 re-check's point 2): it is the story's end, no text a script
			//  is given (text_focus's pins stop before it for the same reason) - a range reaching it ends before it. (Not met in
			//  InDesign's own comment destinations so far; read, not measured.)
			// (2026-12-19: the end of ITS THREAD - the body's end stands before the cells' and footnotes' text in a story that
			//  has any, and a range holding it is one no script can read; kesOverrides answered such a range, measured.)
			const int32 last = KIDMCPScriptText::ThreadTextEnd(model, std::max<int32>(0, std::min<int32>(from, model->TotalLength() - 1)));
			if (to > last)
				to = last;
			if (from > to)
				from = to;
			// An empty range (what the comment was on deleted) as an insertion point: RangeData(a, a) is "incorrect" (RangeData.h -
			// Debug asserts, Release takes it silently); the lean form is the one for no width (2026-11-03, the re-check).
			InterfacePtr<IScript> text(textScripts->QueryTextObject(data->GetRequestContext(), model,
				(from == to) ? RangeData(from, RangeData::kLeanForward) : RangeData(from, to), kInvalidScriptID));
			if (text != nil)
				out = ScriptData(text);
		}
	}
	else if (!textOnly && kind == kAnnotationPageItemDestinationBoss && ReadInINX(destination, "CommentPageItemDestinationPageItem", inx, handler, engine, value))
		out = Object(ObjectRefIn(value));
	else if (!textOnly && kind == kAnnotationPageDestinationBoss && ReadInINX(destination, "CommentPageDestinationPage", inx, handler, engine, value))
		out = Object(ObjectRefIn(value));
	data->AppendReturnData(script, propID, out);
	return kSuccess;
}


namespace
{
/* A method's string argument, as UTF-8 ("" when it was not given). */
std::string StringArgument(IScriptRequestData* data, ScriptID id, bool& given)
{
	ScriptData value;
	PMString text;
	given = (data->ExtractRequestData(id, value) == kSuccess && value.GetPMString(text) == kSuccess);
	text.SetTranslatable(kFalse);
	return given ? std::string(text.GetUTF8String().c_str()) : std::string();
}

/* A story's id as the tools write it ("u" and hex - KIDMCPTextAttr::ListedStories). */
std::string StoryIdOf(UID story)
{
	std::ostringstream o;
	o << "u" << std::hex << story.Get();
	return o.str();
}

ScriptData NameList(const std::vector<std::string>& names)
{
	ScriptListData list;
	for (size_t i = 0; i < names.size(); ++i)
	{
		PMString text;
		text.SetTranslatable(kFalse);
		text.SetUTF8String(names[i]);
		list.push_back(TextValue(text));
	}
	return ScriptData(list);
}
}	// anonymous namespace

ErrorCode KIDMCPDomGaps::ToolInDom(const ScriptID& id, IScriptRequestData* data, IScript* script, std::string& why)
{
	Utils<ITextScriptUtils> textScripts;
	bool given = false;
	const std::string name = StringArgument(data, ScriptID(p_KIDMCPToolName), given);

	switch (id.Get())
	{
		// ---- text_focus's pins
		case e_KIDMCPPin:
		{
			// text.kesPin(name): this text's range, followed through edits, Undo and Redo, under the name.
			InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
			if (model == nil)
			{
				why = "kesPin is called on text - a character, a word, a paragraph, an insertion point, app.selection[0]";
				return kInvalidParameterError;
			}
			const RangeData range = textScripts->GetScriptTextRange(script);
			if (!KIDMCPTextFoci::PinRange(::GetUIDRef(model), range.Start(nil), range.End(), name, why))
				return kInvalidParameterError;
			return kSuccess;
		}
		case e_KIDMCPPinned:
		{
			// app.kesPinned(name): the text the pin covers now, or null when there is no such pin (or its story or document went).
			UIDRef story(nil, kInvalidUID);
			int32 start = 0, end = 0;
			bool lost = false;
			ScriptData out((IScript*) nil);
			if (KIDMCPTextFoci::Where(name, story, start, end, lost))
			{
				if (lost)
				{
					why = "the pin \"" + name + "\" is LOST - an Undo or a Redo of an edit older than the pin came, and where it stopped is "
						  "not to be trusted: app.kesUnpin(\"" + name + "\") and pin the text again";
					return kFailure;
				}
				InterfacePtr<ITextModel> model(story, UseDefaultIID());
				InterfacePtr<IScript> text(model != nil && textScripts.Exists()
					? textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(start, end, RangeData::kLeanForward), kInvalidScriptID) : nil);
				if (text != nil)
					out = ScriptData(text);
			}
			data->AppendReturnData(script, id, out);
			return kSuccess;
		}
		case e_KIDMCPUnpin:
		{
			// AN EMPTY NAME GIVEN IS NOT "NO NAME" (2026-11-03, the re-check: kesUnpin("") let go of every pin - a script's variable
			//  that happened to be empty would do it). Every pin is let go only when no name is given.
			if (given && name.empty())
			{
				why = "an empty name names no pin - leave the name out to let go of every pin";
				return kInvalidParameterError;
			}
			ScriptData out;
			out.SetInt32(KIDMCPTextFoci::Unpin(name));
			data->AppendReturnData(script, id, out);
			return kSuccess;
		}
		case p_KIDMCPPins:
		{
			std::vector<std::string> names;
			KIDMCPTextFoci::Names(names);
			data->AppendReturnData(script, id, NameList(names));
			return kSuccess;
		}

		// ---- keep's copies
		case e_KIDMCPKeep:
		{
			// app.kesKeep(name, what): page items (one or an array) or text, of any open document, copied aside.
			// THE DOCUMENT IS WHAT'S GIVEN'S (2026-11-03, used as a script writer would: a document held by name and not in front was
			//  refused - "item 0 is not one of its page items" - while the script had handed the very items over).
			ScriptData what;
			if (data->ExtractRequestData(p_KIDMCPKeepWhat, what) != kSuccess)
			{
				why = "give what to keep - a page item, an array of them, or text";
				return kInvalidParameterError;
			}
			KIDMCPKeep::Request request;
			request.action = "take";
			request.name = name;
			// One object (a page item, or text), or an array of page items - which the engine hands over as a list of objects or as a
			// list of values: ScriptData::GetObjectList reads both, a nil object in the array staying nil (measured 2026-12-12).
			std::vector<UIDRef> items;
			InterfacePtr<IScript> one(what.GetType() == ScriptData::s_object ? what.QueryObject() : nil);
			InterfacePtr<ITextModel> model(one != nil && textScripts.Exists() ? textScripts->QueryTextModel(one) : nil);
			if (one != nil && model == nil)
				items.push_back(::GetUIDRef(one));
			else if (what.GetType() != ScriptData::s_object)
			{
				ScriptList list;
				if (what.GetObjectList(list) == kSuccess)
					for (size_t i = 0; i < list.size(); ++i)
						items.push_back(list[i] != nil ? ::GetUIDRef(list[i]) : UIDRef(nil, kInvalidUID));
			}
			if (model != nil)
			{
				const RangeData range = textScripts->GetScriptTextRange(one);
				// In the DOM's words (2026-11-03, the re-check: an insertion point was refused in the tool's - "range is 'from-to'
				// ... as text_attributes chars= prints them").
				if (range.Start(nil) >= range.End())
				{
					why = "an insertion point holds no text to keep - give characters (a word, a paragraph, a text range)";
					return kInvalidParameterError;
				}
				std::ostringstream r;
				r << range.Start(nil) << "-" << range.End();
				request.story = StoryIdOf(::GetUID(model));
				request.storyRef = ::GetUIDRef(model);
				request.range = r.str();
			}
			else
			{
				if (items.empty())
				{
					why = "give what to keep - a page item, an array of them, or text";
					return kInvalidParameterError;
				}
				// All of one document - the first one's.
				IDataBase* const db = items[0].GetDataBase();
				std::ostringstream ids;
				for (size_t i = 0; i < items.size(); ++i)
				{
					InterfacePtr<IGeometry> item(db != nil && items[i].GetDataBase() == db ? items[i] : UIDRef(nil, kInvalidUID), UseDefaultIID());
					if (item == nil)
					{
						why = (items[i].GetDataBase() != nil && items[i].GetDataBase() != db)
							? "what is kept together is of one document - item " + std::to_string(i) + " is of another than item 0"
							: "what is kept is page items, or text - item " + std::to_string(i) + " is not a page item";
						return kInvalidParameterError;
					}
					ids << (i > 0 ? "," : "") << items[i].GetUID().Get();
				}
				request.items = ids.str();
				request.db = db;
			}
			// THE SAME NAME AGAIN REPLACES IT (the DOM's way; the tool refuses instead): the new copy is taken under a name of its
			//  own first and the old one goes after, so a take that fails leaves the old copy kept.
			std::vector<std::string> names;
			KIDMCPKeep::Names(names);
			const bool had = std::find(names.begin(), names.end(), name) != names.end();
			if (had)
			{
				request.name = "\x01replacing";
				request.replacing = true;		// with twenty kept, the new one stands beside the old for the moment
			}
			std::string said;
			if (!KIDMCPKeep::Run(request, said))
			{
				why = said;
				return kInvalidParameterError;
			}
			if (had)
			{
				KIDMCPKeep::Request drop;
				drop.action = "drop";
				drop.name = name;
				KIDMCPKeep::Run(drop, said);
				KIDMCPKeep::Rename(request.name, name);
			}
			return kSuccess;
		}
		case e_KIDMCPPutBack:
		{
			// app.kesPutBack(name[, to][, layer]): into the document of to - page items onto a page, text at an insertion point - or,
			// with no to, into the active document (page items onto the page they were taken from); in one undo step; what it placed
			// comes back. (2026-11-03: to of a document not in front was refused; to says the document itself.)
			{
				std::vector<std::string> names;
				KIDMCPKeep::Names(names);
				if (std::find(names.begin(), names.end(), name) == names.end())
				{
					why = "nothing is kept as \"" + name + "\" - app.kesKept lists the copies";
					return kInvalidParameterError;
				}
			}
			KIDMCPKeep::Request request;
			request.action = "put_back";
			request.name = name;
			ScriptData to;
			if (data->ExtractRequestData(p_KIDMCPPutTo, to) == kSuccess)
			{
				InterfacePtr<IScript> target(to.GetType() == ScriptData::s_object ? to.QueryObject() : nil);
				InterfacePtr<ITextModel> model(target != nil && textScripts.Exists() ? textScripts->QueryTextModel(target) : nil);
				const UIDRef ref = (target != nil) ? ::GetUIDRef(target) : UIDRef(nil, kInvalidUID);
				IDataBase* const db = ref.GetDataBase();
				InterfacePtr<IDocument> doc(db != nil ? UIDRef(db, db->GetRootUID()) : UIDRef(nil, kInvalidUID), UseDefaultIID());
				InterfacePtr<IPageList> pages(doc, UseDefaultIID());
				if (model != nil)
				{
					request.story = StoryIdOf(::GetUID(model));
					request.storyRef = ::GetUIDRef(model);
					request.at = textScripts->GetScriptTextRange(target).Start(nil);
					request.hasAt = true;
				}
				else if (pages != nil && pages->GetPageIndex(ref.GetUID()) >= 0)
				{
					request.page = pages->GetPageIndex(ref.GetUID()) + 1;
					request.hasPage = true;
					request.db = db;
				}
				else
				{
					why = "to is a page, or text (an insertion point), of an open document";
					return kInvalidParameterError;
				}
			}
			ScriptData layer;
			if (data->ExtractRequestData(p_KIDMCPPutLayer, layer) == kSuccess)
			{
				PMString layerName;
				InterfacePtr<IScript> layerObject(layer.GetType() == ScriptData::s_object ? layer.QueryObject() : nil);
				InterfacePtr<IDocumentLayer> docLayer(layerObject, UseDefaultIID());
				if (docLayer != nil)
					layerName = docLayer->GetName();
				else if (layer.GetPMString(layerName) != kSuccess)
				{
					why = "layer is a Layer or a layer's name";
					return kInvalidParameterError;
				}
				layerName.SetTranslatable(kFalse);
				request.layer = layerName.GetUTF8String().c_str();
			}
			KIDMCPKeep::Placed placed;
			std::string said;
			if (!KIDMCPKeep::Run(request, said, &placed))
			{
				// The tool's words for its arguments, said as this method's (used as a script writer would, 2026-11-03).
				const char* const kTool[][2] = {
					{ "page and layer are for page items - this copy is text (story and at). Nothing was put back.",
					  "this copy is text - to is where to insert it (an insertion point, or text), and layer is for page items" },
					{ "story and at are for text - this copy is page items (page and layer). Nothing was put back.",
					  "this copy is page items - to is the page to put them on" },
					{ "give layer= (a layer's name)", "give layer (a Layer, or a layer's name)" },
					// (2026-11-03, the re-check: a text copy with no to was answered in the tool's words)
					{ "put_back of text needs story (the story to insert into) and at (the text index) - nothing was put back",
					  "this copy is text - give to, where to insert it (an insertion point, or text). Nothing was put back." },
				};
				for (size_t k = 0; k < sizeof(kTool) / sizeof(kTool[0]); ++k)
				{
					const std::string::size_type at = said.find(kTool[k][0]);
					if (at != std::string::npos)
						said.replace(at, std::strlen(kTool[k][0]), kTool[k][1]);
				}
				why = said;
				return (said.find(KIDMCPStoryLock::HeldWords()) != std::string::npos) ? kObjectIsLockedError : kInvalidParameterError;
			}
			ScriptData out((IScript*) nil);
			if (placed.story != kInvalidUID)
			{
				InterfacePtr<ITextModel> model(placed.db, placed.story, UseDefaultIID());
				InterfacePtr<IScript> text(model != nil
					? textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(placed.at, placed.at + placed.length), kInvalidScriptID) : nil);
				if (text != nil)
					out = ScriptData(text);
			}
			else
			{
				ScriptListData items;
				for (size_t i = 0; i < placed.items.size(); ++i)
					items.push_back(Object(UIDRef(placed.db, placed.items[i])));
				out = ScriptData(items);
			}
			data->AppendReturnData(script, id, out);
			return kSuccess;
		}
		case e_KIDMCPDropKept:
		{
			// The same as kesUnpin's: an empty name given names no copy (kesDropKept("") let go of every copy).
			if (given && name.empty())
			{
				why = "an empty name names no copy - leave the name out to let go of every copy";
				return kInvalidParameterError;
			}
			std::vector<std::string> names;
			KIDMCPKeep::Names(names);
			KIDMCPKeep::Request drop;
			drop.action = given ? "drop" : "drop_all";
			drop.name = name;
			std::string said;
			const bool dropped = KIDMCPKeep::Run(drop, said);
			ScriptData out;
			out.SetInt32(drop.action == "drop_all" ? static_cast<int32>(names.size()) : (dropped ? 1 : 0));
			data->AppendReturnData(script, id, out);
			return kSuccess;
		}
		case p_KIDMCPKept:
		{
			std::vector<std::string> names;
			KIDMCPKeep::Names(names);
			data->AppendReturnData(script, id, NameList(names));
			return kSuccess;
		}
		default:
			return kFailure;
	}
}

ErrorCode KIDMCPDomGaps::NoteNumber(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef note = ::GetUIDRef(script);
	InterfacePtr<IFootnoteNumber> number(note.GetDataBase() != nil ? note : UIDRef(nil, kInvalidUID), UseDefaultIID());
	if (number == nil)
	{
		why = "this footnote or endnote has no number InDesign can say";
		return kFailure;
	}
	// COMPOSED THROUGH ITS REFERENCE FIRST (measured 2026-11-03): numbering that restarts every page or spread is settled where the
	//  references land, and a reference pushed to another page - or overset - by an edit is numbered again only once composed:
	//  read before, the old numbering came back. Composing is what reading where text stands does in the DOM too; a clean
	//  document is kept clean.
	InterfacePtr<IOwnedItem> owned(number, UseDefaultIID());
	InterfacePtr<ITextModel> model(owned != nil ? owned->QueryTextModel() : nil);
	if (model != nil)
	{
		IDataBase::SaveRestoreModifiedState keepClean(note.GetDataBase());
		KIDMCPTableWhere::ComposeThrough(model, owned->GetTextIndex());
	}
	ScriptData out;
	if (propID.Get() == p_KIDMCPNoteNumber)
		out.SetInt32(number->GetTheNumber(kTrue));
	else
	{
		PMString shown;
		number->GetNumberString(propID.Get() == p_KIDMCPNoteNumberText ? IFootnoteNumber::kFootnoteReferenceInText
																		: IFootnoteNumber::kFootnoteNumberInFootnote, shown);
		shown.SetTranslatable(kFalse);
		out = TextValue(shown);
	}
	data->AppendReturnData(script, propID, out);
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::PointArgument(IScriptRequestData* data, ScriptID param, PMPoint& where, IDataBase*& pageDb,
										std::string& why)
{
	// (Taken out of kesItemAt on 2026-11-06, as it was, for kesContains to read its point the same way.)
	ScriptData pointData;
	ScriptListData list;
	pageDb = nil;
	// app.kesPointer's answer is FOUR long - [page, x, y, item] - taken as it is: the item, the selection tool's, is not read.
	//  app.kesLastClick's is SIX - [page, x, y, item, how, keys] (2026-12-11) - taken the same way: how and keys are not read.
	const bool pointGiven = (data->ExtractRequestData(param, pointData) == kSuccess && pointData.GetList(list) == kSuccess);
	const bool onPage = pointGiven && list.size() >= 3 && list[0].GetType() == ScriptData::s_object;
	const bool clickGiven = onPage && list.size() == 6 && list[4].GetType() == ScriptData::s_string;
	if (!pointGiven || !(list.size() == 2 || (onPage && list.size() <= 4) || clickGiven))
	{
		why = "give the point as [x, y] in pasteboard points (as kesViewCenter reads), or [page, x, y] from the page's top-left (as "
			  "app.kesPointer or app.kesLastClick gives it - an empty one, the pointer off the layout or no click told, is no point)";
		return kInvalidParameterError;
	}
	PMReal xy[2] = { 0, 0 };
	if (onPage)
	{
		// From the page's top-left as kesPointer measures it (KIDMCPUIUiReader::PointOnLayout): the page's bounds in pasteboard
		// coordinates.
		// IN THE SCRIPT'S UNITS (2026-11-03, used as a script writer would: [page, 75, 125] on a millimetre document asked 75 POINTS
		//  and found nothing, silently) - app.scriptPreferences.measurementUnit, or the document's rulers, as geometricBounds takes
		//  them, a string with a unit ("75mm") too: ScriptData::GetUnit, the providers' own way. kesPointer answers in the same.
		InterfacePtr<IScript> pageScript(list[0].GetType() == ScriptData::s_object ? list[0].QueryObject() : nil);
		InterfacePtr<IGeometry> page(pageScript != nil ? ::GetUIDRef(pageScript) : UIDRef(nil, kInvalidUID), UseDefaultIID());
		// A PAGE, NOT ANY OBJECT WITH A GEOMETRY (2026-11-03, the re-check: [a rectangle, x, y] was taken, from the rectangle's
		//  corner, without a word) - a parent page's page is one too.
		if (page == nil || ::GetClass(page) != kPageBoss)
		{
			why = "in [page, x, y] the first is a page (as app.kesPointer gives it)";
			return kInvalidParameterError;
		}
		if (list[1].GetUnit(&xy[0], ScriptData::kXCoordinate, pageScript, data->GetRequestContext()) != kSuccess
			|| list[2].GetUnit(&xy[1], ScriptData::kYCoordinate, pageScript, data->GetRequestContext()) != kSuccess)
		{
			why = "in [page, x, y] x and y are numbers in the document's units (app.scriptPreferences.measurementUnit, or the rulers' - as "
				  "geometricBounds is written), or strings with a unit (\"75mm\")";
			return kInvalidParameterError;
		}
		PMRect box = page->GetStrokeBoundingBox();
		::TransformInnerRectToPasteboard(page, &box);
		where = PMPoint(box.Left() + xy[0], box.Top() + xy[1]);
		pageDb = ::GetDataBase(page);
	}
	else
	{
		// Pasteboard points, as resolve(..., CoordinateSpaces.PASTEBOARD_COORDINATES) gives them whatever the units (measured).
		for (size_t i = 0; i < 2; ++i)
		{
			int32 whole = 0;
			if (list[i].GetPMReal(&xy[i]) == kSuccess)
				continue;
			if (list[i].GetInt32(&whole) != kSuccess)
			{
				why = "in [x, y] x and y are numbers - pasteboard points";
				return kInvalidParameterError;
			}
			xy[i] = PMReal(whole);
		}
		where = PMPoint(xy[0], xy[1]);
	}
	// (2026-12-15) GetUnit and GetPMReal hand Infinity and NaN through: they point nowhere, so they are refused here
	//  rather than measured against every item ("inside": NaN is refused too).
	if (!(::ToDouble(where.X()) >= -1.0e9 && ::ToDouble(where.X()) <= 1.0e9 && ::ToDouble(where.Y()) >= -1.0e9 && ::ToDouble(where.Y()) <= 1.0e9))
	{
		why = "x and y are numbers - Infinity and NaN point nowhere";
		return kInvalidParameterError;
	}
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::ItemAt(IScriptRequestData* data, IScript* script, std::string& why)
{
	// The point: [x, y] in pasteboard points, or [page, x, y] from the page's top-left - app.kesPointer's answer, so
	// app.activeWindow.kesItemAt(app.kesPointer, true) asks for what is under the mouse, a locked item too.
	PMPoint where;
	IDataBase* pageDb = nil;
	const ErrorCode pointed = KIDMCPDomGaps::PointArgument(data, ScriptID(p_KIDMCPItemPoint), where, pageDb, why);
	if (pointed != kSuccess)
		return pointed;
	ScriptData lockedData;
	bool16 locked = kFalse;
	if (data->ExtractRequestData(p_KIDMCPItemLocked, lockedData) == kSuccess && lockedData.GetBoolean(&locked) != kSuccess)
	{
		why = "locked is true or false";
		return kInvalidParameterError;
	}
	InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	IDataBase* db = nil;
	UID item = kInvalidUID;
	if (ui == nil || !ui->ItemAt(script, where, locked != kFalse, db, item))
	{
		why = "this window has no layout view to look in";
		return kInvalidParameterError;
	}
	// THE PAGE IS OF THIS WINDOW'S DOCUMENT (2026-11-03, the re-check: a page of another document - app.kesPointer read over
	//  another window - was measured from in this one's view, and what stood there answered, without a word).
	if (pageDb != nil && pageDb != db)
	{
		why = "in [page, x, y] the page is of another document than this window's - ask that document's window (the pointer "
			  "was over another window when app.kesPointer read it?)";
		return kInvalidParameterError;
	}
	data->AppendReturnData(script, ScriptID(e_KIDMCPItemAt), Object(UIDRef(db, item)));
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::PutView(ScriptID propID, const ScriptData& value, IScript* script, std::string& why)
{
	ScriptListData list;
	PMReal xy[2] = { 0, 0 };
	bool numbers = (value.GetType() == ScriptData::s_list && value.GetList(list) == kSuccess && list.size() == 2);
	for (size_t i = 0; numbers && i < 2; ++i)
	{
		int32 whole = 0;
		if (list[i].GetPMReal(&xy[i]) == kSuccess)
			continue;
		numbers = (list[i].GetInt32(&whole) == kSuccess);		// a whole number, should the engine hand one over as such
		xy[i] = PMReal(whole);
	}
	if (!numbers)
	{
		why = "give [x, y] - two numbers, in pasteboard points (what kesViewCenter and kesViewOrigin read)";
		return kInvalidParameterError;
	}
	// (2026-12-15) GetPMReal hands Infinity and NaN through: a view is not scrolled to nowhere ("inside": NaN is refused too).
	if (!(::ToDouble(xy[0]) >= -1.0e9 && ::ToDouble(xy[0]) <= 1.0e9 && ::ToDouble(xy[1]) >= -1.0e9 && ::ToDouble(xy[1]) <= 1.0e9))
	{
		why = "give [x, y] - two numbers, in pasteboard points: Infinity and NaN point nowhere";
		return kInvalidParameterError;
	}
	InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	PMPoint ended;
	// QUIET WHILE IT SCROLLS (2026-11-03, measured on the first run): InDesign answers a scroll with kUpdateDocumentUIStateCmdBoss
	//  (0x1d0aa - it keeps where the window looked in the document's UI state, for a person's scrolling too; the document stays
	//  clean, another plug-in measured it 2026-08-18), and the script's answer said "1 command(s) ... (0x1d0aa)" for a script that only set
	//  where to look. Not the script's work - the same pair of recorders KIDMCPKeep quiets.
	KIDMCPCmdWatch::Quiet quietCommands;
	if (ui == nil || !ui->ScrollView(script, propID.Get() == p_KIDMCPViewCenter, PMPoint(xy[0], xy[1]), ended))
	{
		why = "this window has no layout view to scroll";
		return kInvalidParameterError;
	}
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::PutPanels(ScriptID propID, const ScriptData& value, IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	if (ui == nil)
	{
		why = "the UI half (KohakuMCPforInDesignUI) is not loaded - there is no panel to change";
		return kFailure;
	}
	switch (propID.Get())
	{
		case p_KIDMCPIconic:
		{
			bool16 iconic = kFalse;
			if (value.GetBoolean(&iconic) != kSuccess)
			{
				why = "give true to fold the panel's column into icons, false to unfold it";
				return kInvalidParameterError;
			}
			return ui->SetPanelIconic(script, iconic != kFalse, why) ? kSuccess : kFailure;
		}

		case p_KIDMCPClosed:
		case p_KIDMCPScreenBounds:
		{
			// panel.kesClosed and panel.kesScreenBounds written (2026-12-08): the panel named by its id, and the UI half's window
			//  query asked - IKIDMCPWindowQuery::ClosePanel / SetPanelBox say what each does.
			InterfacePtr<IKIDMCPWindowQuery> windows(GetExecutionContextSession(), UseDefaultIID());
			const uint32 widget = ui->PanelWidgetOfScript(script);
			if (widget == 0 || windows == nil)
			{
				why = "it names no panel InDesign has";
				return kFailure;
			}
			if (propID.Get() == p_KIDMCPClosed)
			{
				bool16 closed = kFalse;
				if (value.GetBoolean(&closed) != kSuccess)
				{
					why = "give true to close the panel as its close box does, false to open it again";
					return kInvalidParameterError;
				}
				return windows->ClosePanel(widget, closed != kFalse, why) ? kSuccess : kFailure;
			}
			ScriptListData list;
			int32 edge[4] = { 0, 0, 0, 0 };		// top, left, bottom, right
			bool numbers = (value.GetType() == ScriptData::s_list && value.GetList(list) == kSuccess && list.size() == 4);
			for (size_t i = 0; numbers && i < 4; ++i)
			{
				PMReal real = 0;
				if (list[i].GetInt32(&edge[i]) == kSuccess)
					continue;
				numbers = (list[i].GetPMReal(&real) == kSuccess);		// a number the engine hands over as a real
				edge[i] = ::ToInt32(::Round(real));
			}
			if (!numbers || edge[2] <= edge[0] || edge[3] <= edge[1])
			{
				why = "give [top, left, bottom, right] - four whole numbers in screen pixels, as kesScreenBounds reads them: bottom below top and "
					  "right beyond left";
				return kInvalidParameterError;
			}
			// WITHIN THE SCREENS (2026-12-11, a review): any int32 was taken - 50000 wide was held at 32000 px, an edge near int32's
			//  end overflowed right - left and the panel was put somewhere else, the script told it had worked. Each edge within
			//  +-32000 px (Windows' own reach for a window), at most 32000 wide and high, and some of it on the screens there are.
			const int32 kReach = 32000;
			bool within = true;
			for (size_t i = 0; i < 4; ++i)
				within = within && edge[i] >= -kReach && edge[i] <= kReach;
			const int32 screenLeft = ::GetSystemMetrics(SM_XVIRTUALSCREEN), screenTop = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
			const int32 screenRight = screenLeft + ::GetSystemMetrics(SM_CXVIRTUALSCREEN), screenBottom = screenTop + ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
			within = within && edge[3] - edge[1] <= kReach && edge[2] - edge[0] <= kReach
					 && edge[1] < screenRight && edge[3] > screenLeft && edge[0] < screenBottom && edge[2] > screenTop;
			if (!within)
			{
				std::ostringstream o;
				o << "give a box within the screens - each edge within +-32000 px, at most 32000 px wide and high, and some of it on the "
					 "screens there are (now " << screenLeft << ", " << screenTop << " to " << screenRight << ", " << screenBottom
				  << " as left, top to right, bottom)";
				why = o.str();
				return kInvalidParameterError;
			}
			return windows->SetPanelBox(widget, edge[1], edge[0], edge[3], edge[2], why) ? kSuccess : kFailure;
		}

		case p_KIDMCPFrontBook:
		{
			InterfacePtr<IScript> given(value.GetType() == ScriptData::s_object ? value.QueryObject() : nil);
			InterfacePtr<IBook> book(given, UseDefaultIID());
			if (book == nil)
			{
				why = "give an open book (app.books) - its tab comes to the front of its Book panel";
				return kInvalidParameterError;
			}
			// NOT OVER THE HOME SCREEN: while it covers the docks (a book opened as InDesign starts, the last document closed with a
			//  book open), IPanelMgr::ShowPanelByWidgetID pulled a book panel out of its dock into a floating palette at the screen's
			//  top-left (another plug-in measured 2026-10-22). Only the DOM can tell (homeScreenVisible); a
			//  read that cannot be made does not stop it.
			ScriptData home;
			bool16 homeShown = kFalse;
			if (ReadDom(data, script, ScriptID(p_GetHomeScreenVisibility), home) && home.GetBoolean(&homeShown) == kSuccess && homeShown != kFalse)
			{
				why = "InDesign's Home screen is up, over the docks - a book's tab brought to the front then is pulled out of its dock into a floating palette (measured); open or make a document first";
				return kFailure;
			}
			return ui->BringBookToFront(book->GetBookFileSpec(), why) ? kSuccess : kFailure;
		}

		case p_KIDMCPSelectedBookContents:
		{
			InterfacePtr<IBook> book(script, UseDefaultIID());
			InterfacePtr<IBookContentMgr> chapters(book, UseDefaultIID());
			ScriptListData given;
			if (book == nil || chapters == nil || value.GetList(given) != kSuccess)
			{
				why = "give an array of this book's chapters (book.bookContents) - [] selects none";
				return kInvalidParameterError;
			}
			IDataBase* const db = ::GetDataBase(book);
			std::vector<UID> uids;
			for (size_t i = 0; i < given.size(); ++i)
			{
				InterfacePtr<IScript> one(given[i].GetType() == ScriptData::s_object ? given[i].QueryObject() : nil);
				const UIDRef ref = (one != nil) ? ::GetUIDRef(one) : UIDRef(nil, kInvalidUID);
				if (ref.GetDataBase() != db || ref.GetUID() == kInvalidUID || chapters->GetContentIndex(ref.GetUID()) < 0)
				{
					why = "each one a chapter of this book (book.bookContents) - the one at " + std::to_string(i) + " (from 0) is not";
					return kInvalidParameterError;
				}
				if (std::find(uids.begin(), uids.end(), ref.GetUID()) == uids.end())
					uids.push_back(ref.GetUID());
			}
			return ui->SelectBookContents(book->GetBookFileSpec(), uids, why) ? kSuccess : kFailure;
		}

		default:
			why = "this property is not written here";
			return kFailure;
	}
}


ErrorCode KIDMCPDomGaps::PutQR(ScriptID propID, const ScriptData& value, IScript* script, std::string& why)
{
	const UIDRef item = ::GetUIDRef(script);
	IDataBase* const db = item.GetDataBase();
	std::string kind;
	std::vector<PMString> fields;
	UIDRef color;
	UIDRef data;
	const UIDRef eps = (db != nil) ? QREpsOf(item, data) : UIDRef();
	if (eps.GetUID() == kInvalidUID || !ReadQR(item, kind, fields, color))
	{
		why = "this frame holds no QR code, so there is none to change - make one with createHyperlinkQRCode() and the like";
		return kInvalidParameterError;
	}
	// The QR code is made again in its FRAME - the item itself, or the EPS's parent: the DOM's create...QRCode on a frame keeps the
	// frame and replaces the EPS in it (measured 2026-11-02: the same Rectangle id, a new EPS).
	UIDRef frame = item;
	if (item.GetUID() == eps.GetUID())
	{
		InterfacePtr<IHierarchy> hier(eps, UseDefaultIID());
		frame = UIDRef(db, (hier != nil) ? hier->GetParentUID() : kInvalidUID);
	}
	UID swatch = color.GetUID();

	if (propID.Get() == p_KIDMCPQRCodeContents)
	{
		ScriptListData given;
		if (value.GetType() != ScriptData::s_list || value.GetList(given) != kSuccess)
		{
			why = "give an array of strings";
			return kInvalidParameterError;
		}
		if (given.size() > fields.size())
		{
			std::ostringstream o;
			o << "a " << kind << " QR code has " << fields.size() << " field(s) and " << given.size() << " were given - "
			  << "kesQRCodeType says the kind, and fewer strings change only the first fields";
			why = o.str();
			return kInvalidParameterError;
		}
		for (size_t i = 0; i < given.size(); ++i)
		{
			PMString s;
			if (given[i].GetPMString(s) != kSuccess)
			{
				why = "give strings only";
				return kInvalidParameterError;
			}
			fields[i] = s;		// the fields not given stay as they are
		}
	}
	else
	{
		// A Swatch of this document, or the name of one.
		UIDRef chosen;
		PMString asked;
		if (value.GetType() == ScriptData::s_object)
		{
			InterfacePtr<IScript> object(value.QueryObject());
			chosen = (object != nil) ? ::GetUIDRef(object) : UIDRef();
			InterfacePtr<IRenderingObject> rendering(chosen.GetDataBase() == db ? chosen : UIDRef(), UseDefaultIID());
			if (rendering == nil)
				chosen = UIDRef();
		}
		else
		{
			InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
			InterfacePtr<ISwatchList> swatches(doc != nil ? doc->GetDocWorkSpace() : UIDRef(), UseDefaultIID());
			if (value.GetPMString(asked) == kSuccess && swatches != nil)
				chosen = swatches->FindSwatch(asked);
		}
		if (chosen.GetDataBase() != db || chosen.GetUID() == kInvalidUID)
		{
			why = asked.IsEmpty() ? std::string("give a swatch of this document, or its name")
								  : "\"" + std::string(asked.GetUTF8String()) + "\" is no swatch of this document";
			return kInvalidParameterError;
		}
		swatch = chosen.GetUID();
	}

	IQRCodeMetaData::ErrorLevel level = IQRCodeMetaData::kM;
	{
		InterfacePtr<IQRCodeMetaData> meta(data, UseDefaultIID());
		if (meta != nil)
			level = meta->GetErrorLevel();
	}
	Utils<Facade::IBarcodeFacade> barcode;
	if (!barcode.Exists() || frame.GetUID() == kInvalidUID)
	{
		why = "InDesign's QR code maker could not be reached";
		return kFailure;
	}
	// Nothing is begun under a set global error - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	UID made = kInvalidUID;
	if (kind == "Web")
		made = barcode->CreateQRCodeHyperLink(frame, fields[0], level, swatch);
	else if (kind == "Text")
		made = barcode->CreateQRCodeText(frame, fields[0], level, swatch);
	else if (kind == "SMS")
		made = barcode->CreateQRCodeSMS(frame, fields[0], fields[1], level, swatch);
	else if (kind == "Email")
		made = barcode->CreateQRCodeEmail(frame, fields[0], fields[1], fields[2], level, swatch);
	else if (kind == "vCard")
	{
		// The DOM's order (createVCardQRCode's arguments) into the facade's fields - State included (VCardData2).
		Facade::IBarcodeFacade::VCardData2 card;
		card.FirstName = fields[0];
		card.LastName = fields[1];
		card.JobTitle = fields[2];
		card.CellNo = fields[3];
		card.TelNo = fields[4];
		card.Email = fields[5];
		card.Org = fields[6];
		card.Street = fields[7];
		card.City = fields[8];
		card.State = fields[9];
		card.Country = fields[10];
		card.Zip = fields[11];
		card.Website = fields[12];
		made = barcode->CreateQRCodeVCard_2(frame, card, level, swatch);
	}
	if (made == kInvalidUID)
	{
		why = "InDesign did not make it again";
		return kFailure;
	}
	return kSuccess;
}


namespace
{
/* A key's name as kesKeyDown takes it, to its virtual-key code; 0 when it names none. */
int VirtualKeyOf(std::string name)
{
	for (size_t i = 0; i < name.size(); ++i)
		if (name[i] >= 'A' && name[i] <= 'Z')
			name[i] = static_cast<char>(name[i] - 'A' + 'a');
	static const struct { const char* fName; int fKey; } kNames[] = {
		{ "shift", VK_SHIFT }, { "ctrl", VK_CONTROL }, { "control", VK_CONTROL }, { "alt", VK_MENU },
		{ "escape", VK_ESCAPE }, { "esc", VK_ESCAPE }, { "space", VK_SPACE }, { "enter", VK_RETURN }, { "return", VK_RETURN },
		{ "tab", VK_TAB }, { "backspace", VK_BACK }, { "delete", VK_DELETE }, { "insert", VK_INSERT },
		{ "home", VK_HOME }, { "end", VK_END }, { "pageup", VK_PRIOR }, { "pagedown", VK_NEXT },
		{ "left", VK_LEFT }, { "right", VK_RIGHT }, { "up", VK_UP }, { "down", VK_DOWN }, { "capslock", VK_CAPITAL },
		{ "leftbutton", VK_LBUTTON }, { "rightbutton", VK_RBUTTON }, { "middlebutton", VK_MBUTTON } };
	for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i)
		if (name == kNames[i].fName)
			return kNames[i].fKey;
	if (name.size() == 1 && name[0] >= 'a' && name[0] <= 'z')
		return 'A' + (name[0] - 'a');
	if (name.size() == 1 && name[0] >= '0' && name[0] <= '9')
		return name[0];
	if (name.size() >= 2 && name.size() <= 3 && name[0] == 'f')
	{
		const int n = std::atoi(name.c_str() + 1);
		if (n >= 1 && n <= 24 && std::to_string(n) == name.substr(1))
			return VK_F1 + (n - 1);
	}
	return 0;
}
}	// anonymous namespace

ErrorCode KIDMCPDomGaps::KeyDown(IScriptRequestData* data, bool& down, std::string& why)
{
	down = false;
	ScriptData v;
	PMString s;
	if (data->ExtractRequestData(p_KIDMCPKeyName, v) != kSuccess || v.GetPMString(s) != kSuccess)
	{
		why = "give a key's name";
		return kInvalidParameterError;
	}
	const std::string name(s.GetUTF8String());
	int key = VirtualKeyOf(name);
	if (key == 0)
	{
		why = "\"" + name + "\" names no key - shift, ctrl, alt, escape, space, enter, tab, backspace, delete, insert, home, end, "
			  "pageup, pagedown, left, right, up, down, capslock, f1 to f24, a letter, a digit, leftbutton, rightbutton, middlebutton";
		return kInvalidParameterError;
	}
	// A KEY PRESSED IN ANOTHER APPLICATION IS NOT INDESIGN'S: false unless InDesign is in front.
	const HWND front = ::GetForegroundWindow();
	DWORD pid = 0;
	if (front != nil)
		::GetWindowThreadProcessId(front, &pid);
	if (pid != ::GetCurrentProcessId())
		return kSuccess;
	// The mouse's buttons as the person uses them: GetAsyncKeyState reads the physical button.
	if ((key == VK_LBUTTON || key == VK_RBUTTON) && ::GetSystemMetrics(SM_SWAPBUTTON) != 0)
		key = (key == VK_LBUTTON) ? VK_RBUTTON : VK_LBUTTON;
	down = (::GetAsyncKeyState(key) & 0x8000) != 0;
	return kSuccess;
}


namespace
{
/* A JavaScript string literal of UTF-8 text: quotes and backslashes escaped, and every character past ASCII as \uXXXX - a script's
   text handed to the engine with Japanese in it comes out garbled, and a content folder
   is "<document> Assignments" in an English InDesign, translated in others. */
std::string JsString(const std::string& utf8)
{
	std::string out = "\"";
	for (size_t i = 0; i < utf8.size();)
	{
		const unsigned char b = static_cast<unsigned char>(utf8[i]);
		uint32 v = b;
		size_t n = 1;
		if (b >= 0xF0)									{ v = b & 0x07; n = 4; }
		else if (b >= 0xE0)								{ v = b & 0x0F; n = 3; }
		else if (b >= 0xC0)								{ v = b & 0x1F; n = 2; }
		for (size_t k = 1; k < n && i + k < utf8.size(); ++k)
			v = (v << 6) | (static_cast<unsigned char>(utf8[i + k]) & 0x3F);
		i += n;
		char buf[16];
		if (v == '\\' || v == '"')
		{
			out += '\\';
			out += static_cast<char>(v);
		}
		else if (v >= 0x20 && v < 0x7F)
			out += static_cast<char>(v);
		else if (v < 0x10000)
		{
			std::snprintf(buf, sizeof(buf), "\\u%04X", static_cast<unsigned int>(v));
			out += buf;
		}
		else
		{
			v -= 0x10000;
			std::snprintf(buf, sizeof(buf), "\\u%04X\\u%04X", static_cast<unsigned int>(0xD800 + (v >> 10)), static_cast<unsigned int>(0xDC00 + (v & 0x3FF)));
			out += buf;
		}
	}
	return out + "\"";
}

/* THE STORY EXPORTED AS InCopy CONTENT BY THE SCRIPTING DOM'S OWN story.exportFile(ExportFormat.INCOPY_MARKUP, file), run in the
   engine of the script that called (2026-11-03): it writes the ICML and links the story to it (measured 2026-11-02 - such a story
   is then taken by AddToAssignmentCmd). NOT IInCopyDocUtils::ExportStoryAndCreateLink: that utility is InCopy's - Utils<
   IInCopyDocUtils> is absent in InDesign (measured with a probe; one build stood a command around
   it and every export failed) - and the public routes InDesign has for a new InCopy story are the selection suites
   (IAssignmentSelectionSuite::Assign - SnpManipulateAssignment - and ILiveEditSelectionSuite::Export), which would move the
   person's selection. kesTrial runs a job in the caller's engine the same way. With no interaction, put back after. */
bool ExportAsInCopy(IScriptRequestData* data, IDataBase* db, UID story, const IDFile& file, std::string& why)
{
	InterfacePtr<IScriptEngine> engine(data != nil ? data->GetRequestContext().QueryScriptEngine() : nil);
	Utils<IExtendScriptUtils> es;
	const IDFile* docFile = (db != nil) ? db->GetSysFile() : nil;
	if (engine == nil || !es.Exists() || docFile == nil)
	{
		why = "the engine of the script that called, or the document's file, could not be had";
		return false;
	}
	PMString docPath = FileUtils::SysFileToPMString(*docFile);
	PMString icmlPath = FileUtils::SysFileToPMString(file);
	docPath.SetTranslatable(kFalse);
	icmlPath.SetTranslatable(kFalse);
	std::ostringstream js;
	js << "(function () { var p = " << JsString(docPath.GetUTF8String().c_str()) << ", f = File(" << JsString(icmlPath.GetUTF8String().c_str())
	   << "), was = app.scriptPreferences.userInteractionLevel; app.scriptPreferences.userInteractionLevel = UserInteractionLevels.NEVER_INTERACT;"
	   << " try { for (var i = 0; i < app.documents.length; i++) { var d = app.documents[i];"
	   << " if (d.saved && d.fullName.fsName == p) { d.stories.itemByID(" << story.Get() << ").exportFile(ExportFormat.INCOPY_MARKUP, f); return \"ok\"; } }"
	   << " return \"the document was not found by its file\"; } finally { app.scriptPreferences.userInteractionLevel = was; } })()";
	PMString text;
	text.SetTranslatable(kFalse);
	text.SetUTF8String(js.str());
	ScriptData script;
	script.SetPMString(text);
	ScriptRecordData arguments;
	ScriptData result;
	PMString errorString;
	PMString undoName("Export InCopy Content");
	undoName.SetTranslatable(kFalse);
	const ErrorCode ran = es->RunScriptInEngine(engine->GetName(), script, arguments, result, errorString, kFalse /*showErrorAlert*/,
												kFalse /*invokeDebugger*/, RunScriptParams::kUndoEntireScript, undoName);
	PMString answer;
	result.GetPMString(answer);
	if (ran != kSuccess || !errorString.IsEmpty() || answer != PMString("ok"))
	{
		errorString.SetTranslatable(kFalse);
		answer.SetTranslatable(kFalse);
		why = std::string(errorString.IsEmpty() ? answer.GetUTF8String().c_str() : errorString.GetUTF8String().c_str());
		if (why.empty())
			why = "error " + std::to_string(ran);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return false;
	}
	// A COMMAND THE DOM SCHEDULED RUNS NOW, not when the outer script's request ends:
	//  the add that follows reads the link. Never under a set global error - a command processed under one ends in a protective
	//  shutdown (CmdUtils.h; 2026-11-03 re-check).
	if (ErrorUtils::PMGetGlobalErrorCode() == kSuccess)
		CmdUtils::ProcessScheduledCmds();
	return true;
}
/* The file the Assignments panel's Add to Assignment writes a story into, MEASURED 2026-11-03 (asgdoc.indd, Add to Assignment >
   New... over three stories): "<the assignment's folder>\content\<the document's name without .indd>-<the story's first 19
   characters, returns and tabs left out>.icml" - "asgdoc-story to add", "asgdoc-Chapter onetextChap" (of "Chapter one\rtext\rChap
   ..."), "asgdoc-ContentsChapter one" (of "Contents\rChapter one\t1..."). Here a character a file name cannot hold and InDesign's
   own markers are left out as well, and a name taken already gets "-1", "-2" - neither seen there (UNMEASURED). An empty story is
   named by its UID. The assignment's folder is the folder of its file: InDesign's assignments stand in "<document> Assignments"
   (translated in other languages), and that folder held the content folder; an assignment saved elsewhere was not measured. */
IDFile ContentFileFor(IAssignment* assignment, IDocument* doc, ITextModel* model, const UIDRef& story)
{
	IDFile folder;
	if (!FileUtils::GetParentDirectory(FileUtils::PMStringToSysFile(assignment->GetFile()), folder))
		return IDFile();
	PMString content("content");
	content.SetTranslatable(kFalse);
	FileUtils::AppendPath(&folder, content);

	PMString docName;
	doc->GetName(docName);
	std::string base = docName.GetUTF8String().c_str();
	const std::string::size_type dot = base.rfind('.');
	if (dot != std::string::npos && dot > 0)
		base = base.substr(0, dot);

	WideString head;
	TextIterator it(model, 0);
	const int32 total = model->TotalLength();
	for (int32 k = 0; k < total && k < 400 && head.CharCount() < 19 && !it.IsNull(); ++k, ++it)
	{
		const UTF32TextChar c = *it;
		const uint32 v = c.GetValue();
		if (v < 0x20 || v == 0x7F || (v >= 0xE000 && v <= 0xF8FF) || v == 0xFEFF || (v >= 0xFFF0 && v <= 0xFFFF))
			continue;		// returns, tabs and InDesign's markers (an anchor, a footnote, a page number)
		if (v == '\\' || v == '/' || v == ':' || v == '*' || v == '?' || v == '"' || v == '<' || v == '>' || v == '|')
			continue;		// what a Windows file name cannot hold
		head.Append(c);
	}
	PMString headText(head);
	headText.SetTranslatable(kFalse);
	std::string headUtf8 = headText.GetUTF8String().c_str();
	while (!headUtf8.empty() && (headUtf8[headUtf8.size() - 1] == ' ' || headUtf8[headUtf8.size() - 1] == '.'))
		headUtf8.erase(headUtf8.size() - 1);		// a Windows name cannot end so
	if (headUtf8.empty())
		headUtf8 = "story" + std::to_string(story.GetUID().Get());
	for (int32 n = 0; n < 1000; ++n)
	{
		PMString name;
		name.SetTranslatable(kFalse);
		name.SetUTF8String(base + "-" + headUtf8 + (n == 0 ? std::string() : "-" + std::to_string(n)) + ".icml");
		IDFile file = folder;
		FileUtils::AppendPath(&file, name);
		if (!FileUtils::DoesFileExist(file))
			return file;
	}
	return IDFile();
}

/* The story InDesign exports for this one. A story whose frame is anchored in another story's text is part of that story, and its
   own export writes the outermost one: Add to Assignment says so before it does ("the selected item is nested within one or more
   container frames ... the outermost frame and its content will be exported" - IAssignmentSelectionSuite::Assign), and a script's
   exportFile of the anchored frame's story wrote and linked the story it stands in (both measured 2026-12-12). Until that day
   the file was named after the anchored frame's words and said to be not exported, the story it stands in linked to it all the
   same; and with that story InCopy content already, the anchored one's export failed aloud. Found going up from the story's
   first frame to what holds it in text (kInlineBoss), and from there to the story the holder is in - again, for an anchor
   within an anchor. */
UIDRef OutermostStory(UIDRef story)
{
	IDataBase* const db = story.GetDataBase();
	for (int32 depth = 0; db != nil && depth < 32; ++depth)
	{
		InterfacePtr<ITextModel> model(story, UseDefaultIID());
		InterfacePtr<IFrameList> frames(model != nil ? model->QueryFrameList() : nil);
		InterfacePtr<ITextFrameColumn> first(frames != nil && frames->GetFrameCount() > 0 ? frames->QueryNthFrame(0) : nil);
		UID host = kInvalidUID;
		UID up = (first != nil) ? ::GetUID(first) : kInvalidUID;
		for (int32 steps = 0; up != kInvalidUID && db->IsValidUID(up) && steps < 64; ++steps)
		{
			if (db->GetClass(up) == kInlineBoss)
			{
				InterfacePtr<IOwnedItem> owned(db, up, UseDefaultIID());
				host = (owned != nil) ? owned->GetTextModelUID() : kInvalidUID;
				break;
			}
			InterfacePtr<IHierarchy> hierarchy(db, up, UseDefaultIID());
			up = (hierarchy != nil) ? hierarchy->GetParentUID() : kInvalidUID;
		}
		if (host == kInvalidUID || host == story.GetUID())
			break;
		story = UIDRef(db, host);
	}
	return story;
}

/* The page items AddToAssignmentCmd is given for these. A frame anchored in text is taken as the story it stands in: the command
   finds that story itself from a frame anchored one level deep, and not from an anchor within an anchor, from an anchor in overset
   text or from a frame in an anchored group - there the story was exported and linked and nothing was taken (all measured
   2026-12-12). So such a frame is handed over as the first frame of its outermost story, the frame InDesign names in its own
   warning (OutermostStory). */
UIDList ItemsToAdd(IDataBase* db, const UIDList& items)
{
	UIDList adding(db);
	Utils<IAssignmentUtils> assignmentUtils;
	for (int32 i = 0; i < items.Length(); ++i)
	{
		UID item = items[i];
		UIDRef story = items.GetRef(i);
		if (assignmentUtils.Exists())
			assignmentUtils->NormalizeTextModelRef(story);
		if (assignmentUtils.Exists() && story.GetDataBase() == db && story.GetUID() != kInvalidUID && db->GetClass(story.GetUID()) == kTextStoryBoss)
		{
			const UIDRef outer = OutermostStory(story);
			InterfacePtr<ITextModel> model(outer.GetUID() != story.GetUID() ? outer : UIDRef(), UseDefaultIID());
			InterfacePtr<IFrameList> frames(model != nil ? model->QueryFrameList() : nil);
			InterfacePtr<ITextFrameColumn> first(frames != nil && frames->GetFrameCount() > 0 ? frames->QueryNthFrame(0) : nil);
			const UID frame = (first != nil) ? assignmentUtils->TextFrameToGraphicFrame(first) : kInvalidUID;
			if (frame != kInvalidUID && db->IsValidUID(frame))
				item = frame;
		}
		if (adding.Location(item) < 0)
			adding.Append(item);
	}
	return adding;
}

/* Each given page item's story that has no link yet - not InCopy content - exported as InCopy content where the Assignments
   panel's Add to Assignment writes it (ContentFileFor) and linked (ExportAsInCopy), as the panel does before it adds (2026-11-03 -
   until then such a story was not taken, and the script was told to export it itself). A story
   linked already is left to AddToAssignmentCmd: InCopy content is taken, a story linked to another kind of file is not. */
void ExportNotYetContent(IScriptRequestData* data, IAssignment* assignment, IDataBase* db, const UIDList& items,
						 std::vector<std::string>& written, std::vector<std::string>& failed)
{
	Utils<IAssignmentUtils> assignmentUtils;
	Utils<ILinkUtils> linkUtils;
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	if (!assignmentUtils.Exists() || !linkUtils.Exists() || doc == nil || assignment->GetFile().IsEmpty())
		return;
	std::vector<UID> seen;
	bool folderMade = false;
	for (int32 i = 0; i < items.Length(); ++i)
	{
		UIDRef ref = items.GetRef(i);
		assignmentUtils->NormalizeTextModelRef(ref);
		if (ref.GetDataBase() != db || ref.GetUID() == kInvalidUID || db->GetClass(ref.GetUID()) != kTextStoryBoss)
			continue;		// a graphic frame, or what is no text frame: AddToAssignmentCmd answers for it
		ref = OutermostStory(ref);		// a frame anchored in text goes out as the story it stands in
		if (std::find(seen.begin(), seen.end(), ref.GetUID()) != seen.end())
			continue;		// two frames of one story
		seen.push_back(ref.GetUID());
		if (linkUtils->FindLink(ref) != kInvalidUID)
			continue;
		InterfacePtr<ITextModel> model(ref, UseDefaultIID());
		if (model == nil)
			continue;
		const IDFile file = ContentFileFor(assignment, doc, model, ref);
		PMString fileName;
		FileUtils::GetFileName(file, fileName);
		fileName.SetTranslatable(kFalse);
		if (fileName.IsEmpty())
		{
			failed.push_back("story " + std::to_string(ref.GetUID().Get()) + ": no file name could be made beside the assignment");
			continue;
		}
		if (!folderMade)
		{
			IDFile folder;
			if (FileUtils::GetParentDirectory(file, folder))
				FileUtils::CreateFolderIfNeeded(folder, kTrue);
			folderMade = true;
		}
		// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
		if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
		{
			failed.push_back(std::string(fileName.GetUTF8String().c_str()) + ": InDesign has an error pending from before, so nothing was run");
			break;
		}
		std::string why;
		if (ExportAsInCopy(data, db, ref.GetUID(), file, why) && FileUtils::DoesFileExist(file) && linkUtils->FindLink(ref) != kInvalidUID)
			written.push_back(fileName.GetUTF8String().c_str());
		else
			failed.push_back(std::string(fileName.GetUTF8String().c_str()) + ": " + (why.empty() ? std::string("not written, or not linked") : why));
	}
}
}	// anonymous namespace


ErrorCode KIDMCPDomGaps::AddContent(IScriptRequestData* data, IScript* script, std::string& said)
{
	InterfacePtr<IAssignment> assignment(script, UseDefaultIID());
	IDataBase* const db = ::GetDataBase(script);
	if (assignment == nil || db == nil)
	{
		said = "nothing added: this is no assignment";
		return kSuccess;
	}
	ScriptData items;
	if (data->ExtractRequestData(p_KIDMCPContentItems, items) != kSuccess)
	{
		said = "nothing added: no items were given";
		return kSuccess;
	}

	// One page item, or an array of them; anything else is counted and left out.
	UIDList pageItems(db);
	int32 refused = 0;
	const auto take = [&](IScript* object)
	{
		const UIDRef ref = (object != nil) ? ::GetUIDRef(object) : UIDRef();
		InterfacePtr<IGeometry> geometry(ref.GetDataBase() == db ? ref : UIDRef(), UseDefaultIID());
		if (geometry != nil && pageItems.Location(ref.GetUID()) < 0)
			pageItems.Append(ref.GetUID());
		else
			++refused;
	};
	// ScriptData::GetObjectList reads the one object and the engine's two shapes of an array (a list of objects, a list of values)
	// alike (measured 2026-12-12).
	ScriptList objects;
	if (items.GetObjectList(objects) == kSuccess)
		for (size_t i = 0; i < objects.size(); ++i)
			take(objects[i]);
	else
		++refused;
	if (pageItems.Length() == 0)
	{
		said = "nothing added: give a page item of this assignment's document - a text frame, a graphic frame - or an array of them";
		return kSuccess;
	}

	InterfacePtr<IAssignmentMgr> manager(GetExecutionContextSession(), UseDefaultIID());
	if (manager == nil)
	{
		said = "nothing added: the assignment manager could not be reached";
		return kSuccess;
	}
	// EXPORTED FIRST, AS THE PANEL DOES (2026-11-03): a story that is not InCopy content yet
	//  goes out as ICML beside the assignment, where InDesign's own Add to Assignment writes it, and is linked (ExportNotYetContent).
	std::vector<std::string> written, failed;
	ExportNotYetContent(data, assignment, db, pageItems, written, failed);

	const int32 before = assignment->GetStories().Length();
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h). The
	//  export above stopped on one and the add after it did not (2026-11-03, the re-check); one pending is left for the script.
	const bool pending = (ErrorUtils::PMGetGlobalErrorCode() != kSuccess);
	UIDList adding = ItemsToAdd(db, pageItems);		// a frame anchored in text: the frame of the story it stands in
	const ErrorCode added = pending ? kFailure : manager->AddToAssignmentCmd(assignment, adding);
	const int32 after = assignment->GetStories().Length();
	// SAID BY WHAT THE ASSIGNMENT HOLDS AFTERWARDS, NOT BY THE COMMAND'S ANSWER (measured 2026-11-02): a text frame whose story
	//  is not InCopy content came back kSuccess and nothing was taken.
	const std::string name = assignment->GetName().GetUTF8String();
	const int32 given = pageItems.Length();
	const int32 taken = after - before;
	std::ostringstream o;
	if (!written.empty())
	{
		o << "exported " << written.size() << " story(ies) as InCopy content into the content folder beside the assignment's file "
			 "(where Add to Assignment in the panel writes them), linked:";
		for (size_t i = 0; i < written.size(); ++i)
			o << (i > 0 ? ", \"" : " \"") << written[i] << "\"";
		o << "; ";
	}
	if (pending)
		o << "nothing taken into \"" << name << "\": InDesign has an error pending from something before this, so no command was run";
	else if (added != kSuccess)
	{
		// The command's failure is said here, and taken off the global error so the script hears these words, not a bare code.
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		o << "nothing taken into \"" << name << "\": InDesign refused it (error " << added << ")";
	}
	else if (taken <= 0)
		o << "nothing taken into \"" << name << "\": none of the " << given << " page item(s) given became part of it - an empty "
			 "graphic frame has no content to assign, a graphic frame or a group that is not InCopy content yet is not exported here "
			 "(its own exportFile as InCopy markup makes it that), a story linked to another kind of file is no InCopy content, and an "
			 "item already in this assignment is not taken twice";
	else
	{
		o << "took " << taken << " of the " << given << " page item(s) given into \"" << name << "\": it holds " << after << " now";
		if (taken < given)
			o << "; the rest were not taken - an empty graphic frame has no content to assign, a graphic frame or a group that is not "
				 "InCopy content yet is not exported here, a story linked to another kind of file is no InCopy content, an item already "
				 "here is not taken twice, two frames of one story are one, and a frame anchored in text goes with the story it stands in";
	}
	if (!failed.empty())
	{
		o << "; NOT EXPORTED:";
		for (size_t i = 0; i < failed.size(); ++i)
			o << (i > 0 ? "; " : " ") << failed[i];
	}
	if (refused > 0)
		o << "; " << refused << " given were no page item of this document (or came twice) and were left out";
	if (!written.empty())
		o << ". Save the document for InCopy users to see the stories linked (InDesign asks the same after its own export)";
	said = o.str();
	return kSuccess;
}


ErrorCode KIDMCPDomGaps::ResetWarningDialogs(std::string& why)
{
	// The Preferences button's own call: the "don't show" registry is the application workspace's (IShowAlertRegistry on
	// kWorkspaceBoss); its utilities are AppFramework's, not a user interface plug-in's - usable from this half.
	Utils<IShowAlertRegistryUtils> alerts;
	if (!alerts)
	{
		why = "InDesign's warning registry could not be had";
		return kFailure;
	}
	// Nothing is begun under a set global error - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	const ErrorCode done = alerts->DoClearAllCmd();
	if (done != kSuccess)
		why = "InDesign's reset of the warnings failed";
	return done;
}

// End, KIDMCPDomGaps.cpp.
