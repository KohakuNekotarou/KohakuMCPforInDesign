//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (model half)
//
//  Scripting: everything this half publishes, served from ONE provider boss.
//
//  WHAT IS PUBLISHED IS THE Provider BLOCKS OF KIDMCP.fr: one Property / Method line there for each name a script sees.
//   The names are not listed here - a list kept in this comment fell behind the .fr three times.
//  THIS FILE IS THE RECEPTION. AccessProperty and HandleMethod find the module that answers a name - the include list
//   below says which module holds what - hand it the request, and throw its refusal to the script in its own words
//   (Throw / Thrown). A write to a read-only property is refused as InDesign refuses its own (RefuseWrite). What is
//   answered in this file itself is small, and private to the class: the task start's three, text.kesClearRuby and
//   kesInsertGlyph, the ruby and table-place reads, and a few of the application's properties.
//   A name retired leaves its ScriptID a grave in KIDMCPScriptingDefs.h; its code goes.
//
//  WHY THE DOM LIVES ON THE MODEL SIDE. The menu-bar column and the menu items are in the UI
//  half, and it would be shorter to publish their state from there. It would also be wrong: a UI
//  plug-in's bosses are nil - silently, with no warning - to
//  anything running on a background thread, so a property served from KIDMCPUI is a property that
//  disappears exactly when background work is what you are trying to observe. The model half is
//  reachable from everywhere, so this is where the DOM belongs.
//
//  ONE BOSS IS ENOUGH FOR MORE THAN ONE OBJECT, should this ever publish something that hangs
//  off a document or a story. A property lands on whatever Object stands BEFORE it in the .fr's
//  Provider block (guide vol1-11:1300, :1302), and the same boss may appear in several blocks
//  (:1237) - Adobe's own basicshape does it three times over kPageItemScriptProviderBoss
//  (BscShp.fr:370-404). Another plug-in split into two bosses on the opposite belief and folded them back
//  into one on 2026-08-15; there is no reason to make that mistake a second time.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IScript.h"
#include "IScriptErrorUtils.h"		// how the base class itself refuses a write to a read-only property
#include "IScriptRequestData.h"

// General includes:
#include "CScriptProvider.h"

// Project includes:
#include "KIDMCPID.h"
#include "KIDMCPScriptingDefs.h"
#include "IKIDMCPUiReader.h"			// app.kesSendSelection - the UI half sends the selection (it is the panels' side)
#include "IKIDMCPWindowQuery.h"		// app.kesShowCommandLog - the UI half opens the command log's window (windows are its side)
#include "KIDMCPClipboard.h"			// app.kesClipboardText - the clipboard tool's reading and setting
#include "KIDMCPDefaultsSize.h"		// app.kesDefaultsSize - the size of the file InDesign Defaults
#include "KIDMCPCrossing.h"			// app.kmcpCancelRequested - cancel_script asked during this server's call (2026-11-05)
#include "KIDMCPVerify.h"			// app.kmcpBlame (whether a diff names the command behind each line) / app.kesTaskStart
#include "KIDMCPRuby.h"				// text.kesClearRuby() / character.kesRubyOn / kesRubyBase
#include "KIDMCPTableWhere.h"		// cell.kesParentPage / kesParentTextFrame, and on a row
#include "KIDMCPDomGaps.h"			// QR codes, the front book and its selection, a panel's place, kesAddContent
#include "KIDMCPTrial.h"			// app.kesTrial(job)
#include "KIDMCPPythonLang.h"		// app.kesDoPython(script ...)
#include "KIDMCPTextEvents.h"		// story.kesLastChange
#include "KIDMCPImageExport.h"		// page / spread / pageItem .kesExportTIFF - a TIFF file of it
#include "KIDMCPPdfDom.h"			// app.kesPDFPageCount / kesPDFPageBoxes / kesPDFSourcePages / kesInflate
#include "KIDMCPShortcutsDom.h"		// the Keyboard Shortcuts dialog's work - menuAction.kesShortcuts, app.kesAllShortcuts ...
#include "KIDMCPLayoutWindowsDom.h"	// layoutWindow.kesSplit, document.kesLayoutWindow(n)
#include "KIDMCPSpatial.h"			// document / pageItem.kesOverlappingItems, kesNearestItems, kesItemsLeaving, kesDuplicateItems
#include "KIDMCPGeometry.h"			// pageItem.kesContains / kesOverlaps - hit tests and geometry without drawing
#include "KIDMCPMasterOverride.h"		// pageItem.kesOverride(page) - a master item overridden where InDesign's own UI puts it
#include "KIDMCPMoveInto.h"			// pageItem.kesMoveInto(into) - into a group, onto a layer, into an empty frame (2026-12-11)
#include "KIDMCPOffsetPath.h"			// pageItem.kesOffsetPath / kesOutlineStroke
#include "KIDMCPRunInStyles.h"			// text / story.kesRunInStyles - what nested, nested line and GREP styles format
#include "KIDMCPCharacterGlyph.h"		// character.kesGlyphID / kesActualFont - the glyph drawn and its font
#include "KIDMCPTransparency.h"			// spread / page / pageItem.kesUsesTransparency - what flattening deals with
#include "KIDMCPIdmlValue.h"			// app.kesIdmlValue / kesSetIdmlValue - a value by its IDML name
#include "KIDMCPLayoutGrid.h"			// page.kesUseMasterGrid / kesGridStartingPoint
#include "KIDMCPCommandEvents.h"		// app.kesWatchCommand / kesUnwatchCommand / kesWatchedCommands, document.kesLastCommand
#include "KIDMCPIndexDom.h"			// document.kesQuery / kesIndexTable (2026-11-17)
#include "KIDMCPOverrides.h"			// text / story.kesOverrides - what of a text's formatting is its own
#include "KIDMCPCaret.h"			// text.kesCaret / kesCaretLine - where a text's caret stands
#include "KIDMCPMissingGlyphs.h"	// story.kesMissingGlyphs, kesMissingMarkGlyphs
#include "KIDMCPPageReferences.h"	// story / text .kesPageReferences
#include "KIDMCPSpelling.h"		// story / document / text .kesSpellingErrors
#include "KIDMCPItemSize.h"		// pageItem.kesWidth / kesHeight
#include "KIDMCPLineViolations.h"	// line.kesHjViolation and its three siblings
#include "KIDMCPLabels.h"			// object.kesLabels
#include "KIDMCPItemFacts.h"		// image.kesPixelWidth / kesPixelHeight, pageItem.kesPathLength, pdf.kesHasTransparency / kesSpotColors
#include "KIDMCPStyleUse.h"		// paragraphStyle / characterStyle.kesUseCount (2026-11-07)
#include "KIDMCPWordCount.h"	// document / story.kesWordCount / kesTextCounts - the Info panel's counts (2026-11-07)
#include "KIDMCPLayerComps.h"	// image.kesLayerComps / kesLayerComp - a placed Photoshop file's layer comps (2026-11-08)
#include "KIDMCPMiniSave.h"		// document / app.kesMiniSaveInterval - how often recovery data is written (2026-11-08)
#include "KIDMCPPathPoints.h"	// app.kesSelectedPathPoints / pathPoint.kesSelected - the Direct Selection tool's points (2026-11-08)
#include "IDataBase.h"			// GetSysFile - document.kesName names only a document never saved (2026-11-07)
#include "IDocument.h"			// GetName - document.kesName
#include "IStringData.h"		// kSetDocNameCmdBoss carries the name here
#include "DocumentID.h"			// kSetDocNameCmdBoss
#include "DocFrameworkID.h"		// kDocumentScriptProviderBoss - document.save() handed on to InDesign's own provider
#include "KIDMCPPixelHash.h"		// page.kesPixelHash / kesPixelHashGrid (2026-11-07 evening)
#include "KIDMCPStoryLock.h"		// story.kesLocked - a story's text locked against editing (2026-11-07); Held
#include "KIDMCPStoryVertical.h"	// story.kesVertical - a story set vertically, in every language version (2026-11-12)
#include "GenericID.h"				// kObjectIsLockedError - InDesign's own "Object is locked"
#include "KIDMCPXRefState.h"		// crossReferenceSource.kesOutOfDate / kesDestinationState / kesUpdatedContents (2026-11-07)
#include "KIDMCPTableMove.h"		// row / column .kesMove / kesDuplicate (2026-11-07)
#include "KIDMCPLanguageWords.h"	// language.kesIsWordCorrect / kesSpellingSuggestions / kesSynonyms / kesAntonyms (2026-11-07)
#include "KIDMCPUnicode.h"			// app.kesUnicodeName / kesGuessEncoding (2026-11-10)
#include "KIDMCPPlugIns.h"			// app.kesPlugIns / document.kesPlugInsWithData (2026-11-10)
#include "KIDMCPRecentFiles.h"		// app.kesRecentFiles / kesAddRecentFiles / kesRemoveRecentFiles - File > Open Recent (2026-12-11)
#include "KIDMCPAppWindow.h"		// app.kesWindowBounds / kesWindowState / kesRememberWindowPlace - InDesign's own window (2026-12-11)
#include "KIDMCPRecentActions.h"	// app.kesWatchActions / kesRecentActions / kesRepeatAction - the person's recent actions (2026-12-13)
#include "KIDMCPImportProblems.h"	// app.kesImportProblems / kesImportAlert / kesCheckFile - what InDesign skipped reading an IDML or a snippet (2026-12-17)
#include "KIDMCPPlugInManager.h"	// app.kesPlugInList / kesPlugInDetails (2026-11-25)
#include "KIDMCPSvgExport.h"		// pageItem.kesExportSVG (2026-11-10)
#include "KIDMCPSvgPlace.h"		// page.kesPlaceSVG (2026-11-16)
#include "KIDMCPSmoothPath.h"		// pageItem.kesSmoothPath (2026-11-10)
#include "KIDMCPPutItems.h"			// app.kesPutEach / app.kesFall (2026-11-15)
#include "KIDMCPFormulaPath.h"		// pageItem.kesPlot / kesShape / kesDrawPart / kesPointsAlong, app.kesShowNow / kesShapes (2026-11-12)
#include "KIDMCPFormulaText.h"		// text.kesStyleEach (2026-11-12)
#include "KIDMCPAki.h"				// text.kesAki (2026-12-11)
#include "KIDMCPGlyphRuns.h"			// text.kesGlyphs / kesGlyphSubstitutions (2026-12-19)
#include "KIDMCPPictureRaster.h"
#include "KIDMCPEpubPrefs.h"		// document.kesEpubCoverAltText and its two (2026-11-10)
#include "KIDMCPInksAt.h"			// page.kesInksAt(point) - the CMYK a point prints (2026-11-07)
#include "ScriptingID.h"			// kInvalidParameterError - a PDF that cannot be counted
#include "ITextModel.h"
#include "ITextScriptUtils.h"		// QueryTextModel / GetScriptTextRange - the text a script object stands for (basicme)
#include "Utils.h"
// text.kesInsertGlyph (2026-11-02) - SnpInsertGlyph's OPTION 5:
#include "CmdUtils.h"
#include "CreateObject.h"
#include "ErrorUtils.h"
#include "ICommand.h"
#include "ICommandSequence.h"
#include "IComposeScanner.h"
#include "IDrawingStyle.h"
#include "IPMFont.h"
#include "ITextAttrSpecialGlyph.h"
#include "ITextAttrUtils.h"
#include "ITextModelCmds.h"
#include "CJKID.h"					// kTextAttrOTFeatureListBoss (SnpInsertGlyph.cpp includes it for the same)
#include "IAttrReport.h"			// the glyph read back after the commands
#include "IFontLockingData.h"		// missing glyph protection off for the one apply
#include "TextAttrID.h"				// kTextAttrSpecialGlyphBoss
#include "TextChar.h"				// kTextChar_SpecialGlyph, kTextChar_NonRomanSpecialGlyph
#include "TextID.h"					// kCharAttrStrandBoss
#include "TextIterator.h"
#include "WideString.h"
#include <boost/shared_ptr.hpp>

#include <algorithm>				// std::replace - a font's name in a refusal
#include <sstream>					// ClearRuby's answer
#include <string>
#include <cctype>					// tolower - "Start" is refused as "start" is


namespace
{
	/** A refusal in words: thrown to the script as "kes: <why>" under `code`, which is handed back to return.
		(Built with SetUTF8String, never the constructor from a literal: a literal is taken for a string KEY, looked up in the
		tables, and a key may come back as something else.) */
	ErrorCode Throw(ErrorCode code, const std::string& why)
	{
		PMString text;
		text.SetUTF8String(std::string("kes: ") + why);
		text.SetTranslatable(kFalse);
		ErrorUtils::PMSetGlobalErrorCode(code, &text);
		return code;
	}

	/** A module's answer handed on: a failure it gave words for is thrown in them; one without words goes as its code alone. */
	ErrorCode Thrown(ErrorCode result, const std::string& why)
	{
		return (result != kSuccess && !why.empty()) ? Throw(result, why) : result;
	}

	/** A write to a read-only property, refused. The .fr says kReadOnly, so the engine refuses an assignment before it
		reaches this provider; this is the backstop, and it refuses the way the base class refuses writes to the read-only
		properties IT owns (CScriptProvider.cpp) rather than with a bare kFailure, which says nothing and raises an assert
		(guide vol1-11).
		GUARDED: THE ARROW, NOT THE RESULT. Utils<T>::operator-> hands its interface back unchecked; Exists() is the SDK's
		 test. Without the facade there is no way to set the message at all, and the bare kFailure then still beats crashing
		 on the arrow. */
	ErrorCode RefuseWrite(IScriptRequestData* data, ScriptID propID)
	{
		Utils<IScriptErrorUtils> scriptErrorUtils;
		return scriptErrorUtils.Exists() ? scriptErrorUtils->SetReadOnlyPropertyErrorData(data, propID) : kFailure;
	}
}	// anonymous namespace


/** Extends the scripting DOM with everything the model half publishes - the Provider blocks of KIDMCP.fr.

	PROPERTIES WHEREVER A PROPERTY WILL DO, like every other Kohaku plug-in's scripting surface:
	assigning arms or disarms, reading reports. One name is easier to remember than a verb/noun
	pair, and both directions of a property cover everything a test or a person needs.
	A method is a verb with an answer rather than a state to hold (KIDMCPScriptingDefs.h).

	In the debug build, you can set a breakpoint in AccessProperty() to step through the
	interaction between the script and this plug-in.

	@ingroup KIDMCP
*/
class KIDMCPScriptProvider : public CScriptProvider
{
public:
	/** Constructor.
		@param boss interface ptr from boss object on which this interface is aggregated.
	*/
	KIDMCPScriptProvider(IPMUnknown* boss) : CScriptProvider(boss) {}

	/** Destructor. Does nothing.
	*/
	~KIDMCPScriptProvider() {}

	/** Called when a provider can handle a property.
		@param propID identifies the ID of the property to handle.
		@param data identifies an interface pointer used to extract data.
		@param script identifies an interface pointer on the script object the request is against.
	*/
	virtual ErrorCode AccessProperty(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** Called when a provider can handle a method.
		@param methodID identifies the method to handle.
		@param data identifies an interface pointer used to extract data.
		@param script identifies the script object the request is against.
	*/
	virtual ErrorCode HandleMethod(ScriptID methodID, IScriptRequestData* data, IScript* script);

	/** Rows' and columns' kesMove / kesDuplicate on a LIST (KIDMCPTableMove::MoveList - all in one command); every other method
		is the base class's loop (HandleMethod one by one). (story.remove() of an internal story, here 2026-11-06 to 2026-11-07, was
		taken out with the internal stories.) */
	virtual void HandleMethodOnObjects(ScriptID methodID, IScriptRequestData* data, const ScriptList& scriptList);

private:

	/** text.kesClearRuby() - every ruby attribute off the text this object stands for (any text object: text,
		character, word, line, paragraph - the provider names kTextObjectScriptElement, as basictextadornment's
		does). Returns what was cleared, or why nothing was. */
	ErrorCode ClearRuby(IScriptRequestData* data, IScript* script);

	/** text.kesInsertGlyph(glyph) - a glyph of the font applied there put in before this text, a glyph with no character of its
		own too (2026-11-02, another plug-in's M9 proposal: changeGlyph cannot make one). Returns what was put in, or why not. */
	ErrorCode InsertGlyph(IScriptRequestData* data, IScript* script);

	/** character.kesRubyOn / character.kesRubyBase - READ ONLY: whether a ruby a reader would see sits on this
		character, and the base text its run covers (KIDMCPRuby::RubyAt). */
	ErrorCode AccessRuby(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** cell.kesParentPage / kesParentTextFrame, and the same on a row - READ ONLY: where it is laid out
		(KIDMCPTableWhere::Locate), null when it is nowhere. */
	ErrorCode AccessTableWhere(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** What the DOM cannot read and the user interface can - a QR code's kind, contents and colour, the book in front in the
		Book panel and a book's selected chapters, where a panel is - READ ONLY (KIDMCPDomGaps::Get). */
	ErrorCode AccessDomGap(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** assignment.kesAddContent(items) - page items into an InCopy assignment (KIDMCPDomGaps::AddContent). */
	ErrorCode AddContent(IScriptRequestData* data, IScript* script);

	/** app.kesTrial(job): run it, throw its step away, hand back its value (KIDMCPTrial::RunForScript). */
	ErrorCode Trial(IScriptRequestData* data, IScript* script);
	/** app.kesDoPython(script[, withArguments][, undoMode][, undoName]) - a Python script run from a script of another
		language (KIDMCPPythonLang::RunForScript). */
	ErrorCode DoPython(IScriptRequestData* data, IScript* script);

	/** app.kesClipboardText (2026-11-06): the clipboard's text, read or set (KIDMCPClipboard::ScriptReadText / ScriptSetText);
		what cannot be done is thrown in words, nothing done. */
	ErrorCode AccessClipboardText(ScriptID propID, IScriptRequestData* data, IScript* script);
	/** app.kesDefaultsSize (2026-11-24): how many bytes the file InDesign Defaults is now (KIDMCPDefaultsSize::Bytes). */
	ErrorCode AccessDefaultsSize(ScriptID propID, IScriptRequestData* data, IScript* script);

};

/* CREATE_PMINTERFACE
   Binds the C++ implementation class onto its ImplementationID.
*/
CREATE_PMINTERFACE(KIDMCPScriptProvider, kKIDMCPScriptProviderImpl)


/* AccessProperty
*/
ErrorCode KIDMCPScriptProvider::AccessProperty(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	// ANYTHING NOT OURS GOES TO THE BASE CLASS, and that matters more than it looks: a provider
	// that answers kFailure for an ID it does not know breaks scripting on the object it is
	// attached to - and this one is attached to the application. The guide is blunt about the
	// value itself, too: "If it returns kFailure, you will get an assert" (vol1-11:456).
	//
	// NO nil CHECK ON data OR script. The framework touches both before it can reach us -
	// CScriptProvider::AccessProperties reads data->GetRequestInfo() and returns early on a nil
	// script (CScriptProvider.cpp:262-265) - so a check here is unreachable code whose only
	// possible return is the one value the guide singles out. Measured for another plug-in on 2026-08-18
	// and the same machinery serves this.
	switch (propID.Get())
	{
		case p_KIDMCPClipboardText:
			return this->AccessClipboardText(propID, data, script);
		case p_KIDMCPDefaultsSize:
			return this->AccessDefaultsSize(propID, data, script);

		case p_KIDMCPRubyOn:
		case p_KIDMCPRubyBase:
			return this->AccessRuby(propID, data, script);

		case p_KIDMCPParentPage:
		case p_KIDMCPParentTextFrame:
			return this->AccessTableWhere(propID, data, script);

		case p_KIDMCPGeometricBounds:
		{
			// cell.kesGeometricBounds (2026-11-05 - KIDMCPTableWhere::RulerBox): the cell's box as geometricBounds gives a
			// rectangle's, in the script's units; [] for a cell laid out nowhere. Read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptListData sides;
			PMRect box;
			if (KIDMCPTableWhere::RulerBox(script, box))
			{
				const PMReal values[4] = { box.Top(), box.Left(), box.Bottom(), box.Right() };
				for (int32 i = 0; i < 4; ++i)
				{
					ScriptData side;
					side.SetUnit(values[i], (i % 2 == 0) ? ScriptData::kYCoordinate : ScriptData::kXCoordinate, script, data->GetRequestContext());
					sides.push_back(side);
				}
			}
			data->AppendReturnData(script, propID, ScriptData(sides));
			return kSuccess;
		}

		case p_KIDMCPLastChange:
		{
			// story.kesLastChange - what kesAfterTextChange told last (KIDMCPTextEvents.cpp). Read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KIDMCPTextEvents::LastChange(script, out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPLastClick:			// app.kesLastClick (2026-12-11) - read-only
		case p_KIDMCPPointer:
		case p_KIDMCPQRCodes:
		case p_KIDMCPQRCodeType:
		case p_KIDMCPQRCodeContents:
		case p_KIDMCPQRCodeColor:
		case p_KIDMCPFrontBook:
		case p_KIDMCPSelectedBookContents:
		case p_KIDMCPPlacement:
		case p_KIDMCPIconic:
		case p_KIDMCPClosed:
		case p_KIDMCPScreenBounds:
		case p_KIDMCPAppliedTOCStyle:
		case p_KIDMCPTOCStories:
		case p_KIDMCPViewCenter:
		case p_KIDMCPViewOrigin:
		case p_KIDMCPStoryChangeCount:		// story.kesChangeCounts / document.kesChangeCount (2026-11-06) - read-only
		case p_KIDMCPDocumentChangeCount:
			return this->AccessDomGap(propID, data, script);

		case p_KIDMCPNoteNumber:
		case p_KIDMCPNoteNumberText:
		case p_KIDMCPNoteNumberInNote:
		{
			// footnote/endnote.kesNumber / kesNumberText / kesNoteNumberText (2026-11-03) - read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPDomGaps::NoteNumber(propID, data, script, why);
			return Thrown(result, why);
		}


		case p_KIDMCPPins:
		case p_KIDMCPKept:
		{
			// app.kesPins / app.kesKept (2026-11-03) - the names of the pins and of the copies; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			return KIDMCPDomGaps::ToolInDom(propID, data, script, why);
		}

		case p_KIDMCPAltText:
		case p_KIDMCPShortcut:
		{
			// hyperlink.kesAltText and style.kesShortcut (2026-11-03, KohakuExtendScriptHyperlinkAltText and
			// KohakuExtendScriptStyleShortcut) - read and written by KIDMCPDomGaps, which appends the value; what it cannot take is
			// thrown in words.
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPAltText) ? KIDMCPDomGaps::AccessHyperlinkAltText(data, script, why)
																	   : KIDMCPDomGaps::AccessStyleShortcut(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPCommentText:
		case p_KIDMCPCommentTarget:
		{
			// pdfComment.kesText / kesTarget (2026-11-03) - read-only; KIDMCPDomGaps appends what the comment
			// is on, or null.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPDomGaps::CommentTarget(data, script, propID.Get() == p_KIDMCPCommentText, why);
			return Thrown(result, why);
		}

		case p_KIDMCPEmperorDate:
		case p_KIDMCPDefaultComposer:
		{
			// dateVariablePreference.kesEmperorDate and app/document.kesDefaultComposer (2026-11-03) - read and written by
			// KIDMCPDomGaps, which appends the value; what it cannot take is thrown in words.
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPEmperorDate) ? KIDMCPDomGaps::AccessEmperorDate(data, script, why)
																		   : KIDMCPDomGaps::AccessDefaultComposer(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPMissingGlyphs:
		{
			// story.kesMissingGlyphs (2026-11-04 - KIDMCPMissingGlyphs); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPMissingGlyphs::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPMissingMarkGlyphs:
		{
			// story.kesMissingMarkGlyphs (2026-12-13 - KIDMCPMissingGlyphs: the glyphs of ruby, kenten, bullets and paragraph numbers); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPMissingGlyphs::GetMarks(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPPageReferences:
		{
			// story / text .kesPageReferences (2026-12-11 - KIDMCPPageReferences: from an index marker to its page reference); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPPageReferences::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPSpellingErrors:
		{
			// story / document / text .kesSpellingErrors (2026-11-06 - KIDMCPSpelling: the words InDesign's spelling record marks); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPSpelling::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPWidth:
		case p_KIDMCPHeight:
		case p_KIDMCPX:
		case p_KIDMCPY:
		{
			// pageItem.kesWidth / kesHeight (2026-11-04 - KIDMCPItemSize): the Transform panel's W and H;
			// and kesX / kesY (2026-11-05): its X and Y, where its reference point is. Written too (2026-11-10), as those
			// fields are typed in (KIDMCPItemSize::Set / SetXY).
			std::string why;
			const bool location = (propID.Get() == p_KIDMCPX || propID.Get() == p_KIDMCPY);
			const bool second = (propID.Get() == p_KIDMCPY || propID.Get() == p_KIDMCPHeight);
			const bool put = data->IsPropertyPut() ? true : false;
			const ErrorCode result = location ? (put ? KIDMCPItemSize::SetXY(data, script, second, why) : KIDMCPItemSize::GetXY(data, script, second, why))
											  : (put ? KIDMCPItemSize::Set(data, script, second, why) : KIDMCPItemSize::Get(data, script, second, why));
			return Thrown(result, why);
		}

		case p_KIDMCPHJViolation:
		case p_KIDMCPHyphenationViolation:
		case p_KIDMCPKeepsViolation:
		case p_KIDMCPTightness:
		case p_KIDMCPEndsWithHyphen:
		case p_KIDMCPKinsoku:
		case p_KIDMCPOverhang:
		{
			// line.kesHjViolation and its three siblings (2026-11-04 - KIDMCPLineViolations), and
			// kesEndsWithHyphen (2026-11-05): what the composer said of the line; kesKinsoku and kesOverhang (2026-12-10): what kinsoku
			// did to it and how far it stands outside its column; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPLineViolations::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		case p_KIDMCPCaret:
		case p_KIDMCPCaretLine:
		case p_KIDMCPLineBoxes:
		{
			// text.kesCaret / kesCaretLine (2026-11-06 - KIDMCPCaret): where the caret stands - the Info
			// panel's X and Y there, and the caret as InDesign draws it; text.kesLineBoxes (2026-11-08): the boxes selecting the
			// text highlights, line by line; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPCaret) ? KIDMCPCaret::InfoPosition(data, script, why)
									 : (propID.Get() == p_KIDMCPLineBoxes) ? KIDMCPCaret::LineBoxes(data, script, why)
									 : KIDMCPCaret::Line(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPPixelWidth:
		case p_KIDMCPPixelHeight:
		case p_KIDMCPPathLength:
		case p_KIDMCPHasTransparency:
		case p_KIDMCPSpotColors:
		case p_KIDMCPSpotChannels:
		case p_KIDMCPGraphicFonts:		// (2026-11-18) document.kesGraphicFonts - read-only too
		case p_KIDMCPMissingFonts:		// (2026-12-18) document.kesMissingFonts - read-only too
		{
			// image.kesPixelWidth / kesPixelHeight and pageItem.kesPathLength (2026-11-05 - KIDMCPItemFacts), a placed PDF's
			// kesHasTransparency / kesSpotColors (2026-11-07, capability catalogue B-217) and a placed image's kesSpotChannels
			// (2026-11-08); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPItemFacts::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		case p_KIDMCPDocName:
		{
			// document.kesName (2026-11-07 - the demos' documents named after each demo): the name; set, an unsaved
			// document's, through kSetDocNameCmdBoss (IDocument.h: "Third Party Developers should use a command (such as
			// kSetDocNameCmdBoss)" - another plug-in named its copies so from 2026-09-15 to 2026-10-26). One undo step.
			const UIDRef docRef = ::GetUIDRef(script);
			InterfacePtr<IDocument> doc(docRef, UseDefaultIID());
			IDataBase* const db = docRef.GetDataBase();
			if (doc == nil || db == nil)
				return kFailure;
			if (!data->IsPropertyPut())
			{
				PMString name;
				doc->GetName(name);
				name.SetTranslatable(kFalse);
				ScriptData out;
				out.SetPMString(name);
				data->AppendReturnData(script, propID, out);
				return kSuccess;
			}
			std::string why;
			ScriptData given;
			PMString name;
			if (data->ExtractRequestData(propID, given) != kSuccess || given.GetPMString(name) != kSuccess || name.IsEmpty())
				why = "kesName is a name - words, not empty";
			else if (db->GetSysFile() != nil)
				why = "a saved document's name is its file's - save it under another name to rename it";
			else
			{
				InterfacePtr<ICommand> cmd(CmdUtils::CreateCommand(kSetDocNameCmdBoss));
				InterfacePtr<IStringData> named(cmd, IID_ISTRINGDATA);
				if (cmd == nil || named == nil)
					why = "InDesign's command that names a document could not be made";
				else
				{
					cmd->SetItemList(UIDList(docRef));
					name.SetTranslatable(kFalse);
					named->Set(name);
					if (CmdUtils::ProcessCommand(cmd) != kSuccess)
						why = "InDesign did not name the document";
				}
			}
			return why.empty() ? kSuccess : Throw(kInvalidParameterError, why);
		}

		case p_KIDMCPUseCount:
		case p_KIDMCPWordCount:
		case p_KIDMCPTextCounts:
		{
			// paragraphStyle / characterStyle.kesUseCount (2026-11-07 - KIDMCPStyleUse): how many paragraphs or
			// characters of the document's text have the style; and document / story.kesWordCount / kesTextCounts (2026-11-07 - KIDMCPWordCount): the Info panel's counts. Read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPUseCount) ? KIDMCPStyleUse::Get(data, script, propID, why)
																		 : KIDMCPWordCount::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		case p_KIDMCPLayerComps:
		case p_KIDMCPLayerComp:
		{
			// image.kesLayerComps / kesLayerComp (2026-11-08 - KIDMCPLayerComps): a placed Photoshop file's
			// layer comps, and the one it shows. The list is read-only.
			std::string why;
			ErrorCode result = kFailure;
			if (propID.Get() == p_KIDMCPLayerComps)
			{
				if (data->IsPropertyPut())
					return RefuseWrite(data, propID);
				result = KIDMCPLayerComps::GetComps(data, script, why);
			}
			else
				result = data->IsPropertyPut() ? KIDMCPLayerComps::SetApplied(data, script, why)
											   : KIDMCPLayerComps::GetApplied(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPMiniSaveInterval:
		case p_KIDMCPSelectedPathPoints:
		case p_KIDMCPPathPointSelected:
		{
			// document / app.kesMiniSaveInterval (2026-11-08 - KIDMCPMiniSave): how often the recovery data is written; and
			// app.kesSelectedPathPoints / pathPoint.kesSelected (KIDMCPPathPoints): the Direct Selection tool's points. All three
			// read and written; what cannot be done is thrown in words.
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPMiniSaveInterval) ? KIDMCPMiniSave::Access(data, script, why)
								   : (propID.Get() == p_KIDMCPSelectedPathPoints) ? KIDMCPPathPoints::AccessSelectedPoints(data, script, why)
																					: KIDMCPPathPoints::AccessPointSelected(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPUsesTransparency:
		{
			// spread / page / pageItem.kesUsesTransparency (2026-11-08 - KIDMCPTransparency), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPTransparency::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPPlugIns:
		case p_KIDMCPPlugInsWithData:
		{
			// app.kesPlugIns / document.kesPlugInsWithData (2026-11-10 - KIDMCPPlugIns), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			if (propID.Get() == p_KIDMCPPlugIns)
				KIDMCPPlugIns::All(out);
			else
			{
				std::string why;
				if (!KIDMCPPlugIns::WithData(script, out, why))
					return Throw(kFailure, why);
			}
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPPlugInList:
		{
			// app.kesPlugInList (2026-11-25 - KIDMCPPlugInManager: every plug-in, those left out at the next start too), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KIDMCPPlugInManager::List(out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPWatchActions:
		case p_KIDMCPRecentActions:
		{
			// app.kesWatchActions / kesRecentActions (2026-12-13 - KIDMCPRecentActions: the person's recent actions; the recording is
			//  the UI half's).
			if (propID.Get() == p_KIDMCPRecentActions && data->IsPropertyPut())
				return RefuseWrite(data, propID);
			if (!data->IsPropertyGet() && !data->IsPropertyPut())
				return CScriptProvider::AccessProperty(propID, data, script);
			std::string why;
			const ErrorCode result = KIDMCPRecentActions::Access(propID, data, script, why);
			if (result != kSuccess && !why.empty())
			{
				PMString text;
				text.SetUTF8String(std::string("kes: ") + why);
				text.SetTranslatable(kFalse);
				ErrorUtils::PMSetGlobalErrorCode(result, &text);
			}
			return result;
		}


		case p_KIDMCPImportProblems:
		case p_KIDMCPImportAlert:
		case p_KIDMCPImportMessages:
		case p_KIDMCPImportAlertHarmless:
		{
			// app.kesImportProblems / kesImportAlert (2026-12-17 - KIDMCPImportProblems: what InDesign skipped reading an IDML or a
			//  snippet; a person's warning after an open or a placing by hand), kesImportMessages / kesImportAlertHarmless (2026-12-18 -
			//  what is harmless, kept and said when asked for).
			if ((propID.Get() == p_KIDMCPImportProblems || propID.Get() == p_KIDMCPImportMessages) && data->IsPropertyPut())
				return RefuseWrite(data, propID);
			if (!data->IsPropertyGet() && !data->IsPropertyPut())
				return CScriptProvider::AccessProperty(propID, data, script);
			std::string why;
			const ErrorCode result = KIDMCPImportProblems::Access(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPWindowBounds:
		case p_KIDMCPWindowState:
		case p_KIDMCPRememberWindowPlace:
		{
			// app.kesWindowBounds / kesWindowState / kesRememberWindowPlace (2026-12-11 - KIDMCPAppWindow: InDesign's own window).
			if (!data->IsPropertyGet() && !data->IsPropertyPut())
				return CScriptProvider::AccessProperty(propID, data, script);
			std::string why;
			const ErrorCode result = KIDMCPAppWindow::Access(propID, data, script, why);
			if (result != kSuccess && !why.empty())
			{
				PMString text;
				text.SetUTF8String(std::string("kes: ") + why);
				text.SetTranslatable(kFalse);
				ErrorUtils::PMSetGlobalErrorCode(result, &text);
			}
			return result;
		}

		case p_KIDMCPRecentFiles:
		{
			// app.kesRecentFiles (2026-12-11 - KIDMCPRecentFiles: the list behind File > Open Recent), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KIDMCPRecentFiles::List(out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPObjectCounts:
		{
			// document.kesObjectCounts (2026-11-21 - KIDMCPPlugIns: every object of its database, by class and owner), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			std::string why;
			if (!KIDMCPPlugIns::ObjectCounts(script, out, why))
				return Throw(kFailure, why);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPShapes:
		{
			// app.kesShapes (2026-11-12 - KIDMCPFormulaPath), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KIDMCPFormulaPath::Shapes(out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPWatchedCommands:
		case p_KIDMCPLastCommand:
		{
			// app.kesWatchedCommands / document.kesLastCommand (2026-11-09 - KIDMCPCommandEvents), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			if (propID.Get() == p_KIDMCPWatchedCommands)
				KIDMCPCommandEvents::Watched(out);
			else
				KIDMCPCommandEvents::LastCommand(data, script, out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KIDMCPEpubCoverAltText:
		case p_KIDMCPEpubPageBreakSource:
		case p_KIDMCPEpubPageBreakSourceText:
		{
			// document.kesEpubCoverAltText / kesEpubPageBreakSource / kesEpubPageBreakSourceText (2026-11-10 - KIDMCPEpubPrefs), read
			// and written; what is refused is thrown in words.
			std::string why;
			const ErrorCode result = KIDMCPEpubPrefs::Access(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPUseMasterGrid:
		case p_KIDMCPGridStartingPoint:
		{
			// page.kesUseMasterGrid / kesGridStartingPoint (2026-11-09 - KIDMCPLayoutGrid), read and written; what is refused is
			// thrown in words.
			std::string why;
			const ErrorCode result = KIDMCPLayoutGrid::Access(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPCharGlyphID:
		case p_KIDMCPActualFont:
		{
			// character.kesGlyphID / kesActualFont (2026-11-08 - KIDMCPCharacterGlyph), read-only: the glyph drawn and its font.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPCharGlyphID) ? KIDMCPCharacterGlyph::GetGlyphID(data, script, why)
																	   : KIDMCPCharacterGlyph::GetActualFont(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPRunInStyles:
		case p_KIDMCPOverrides:
		{
			// text / story.kesRunInStyles (2026-11-08 - KIDMCPRunInStyles), read-only: the runs a paragraph's nested, nested line
			// and GREP styles format; kesOverrides (KIDMCPOverrides): what of its formatting is its own. What cannot be read is
			// thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPRunInStyles) ? KIDMCPRunInStyles::Get(data, script, why)
																		   : KIDMCPOverrides::Get(data, script, why);
			return Thrown(result, why);
		}


		case p_KIDMCPLabels:
		case p_KIDMCPSelectedPages:
		case p_KIDMCPSelectedLinks:
		{
			// The feature-request forum's scripting category's asks (2026-11-05): object.kesLabels (KIDMCPLabels, read-only) and
			// document.kesSelectedPages (KIDMCPLayoutWindowsDom). What cannot be read is thrown in words. document.kesSelectedLinks
			// (2026-11-06) and kesSelectedPages (2026-11-10) are written too: links and pages selected in their panels.
			if (data->IsPropertyPut() && propID.Get() != p_KIDMCPSelectedLinks && propID.Get() != p_KIDMCPSelectedPages)
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPLabels) ? KIDMCPLabels::Get(data, script, why)
								   : (propID.Get() == p_KIDMCPSelectedLinks) ? KIDMCPLayoutWindowsDom::SelectedLinks(data, script, why)
																		   : KIDMCPLayoutWindowsDom::SelectedPages(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPActionShortcuts:
		case p_KIDMCPShortcutContexts:
		case p_KIDMCPAllShortcuts:
		case p_KIDMCPShortcutSets:
		case p_KIDMCPSplit:
		{
			// The Keyboard Shortcuts dialog's lists (2026-11-03 - KIDMCPShortcutsDom; read-only) and layoutWindow.kesSplit (read and
			// written - KIDMCPLayoutWindowsDom); what cannot be read or done is thrown in words.
			const bool split = (propID.Get() == p_KIDMCPSplit);
			if (!split && data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = split ? KIDMCPLayoutWindowsDom::AccessSplit(data, script, why)
										   : KIDMCPShortcutsDom::Get(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPLocked:
		{
			// story.kesLocked (2026-11-07, capability catalogue B-226 - KIDMCPStoryLock): read and written; what cannot be done is
			// thrown in words.
			std::string why;
			const ErrorCode result = KIDMCPStoryLock::Access(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPInk:
		{
			// text.kesInk (2026-11-12 - KIDMCPFormulaText): read-only; what cannot be read is thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPFormulaText::Ink(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPAki:
		{
			// text.kesAki (2026-12-11 - KIDMCPAki): read-only; what cannot be read is thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPAki::Read(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPGlyphs:
		case p_KIDMCPGlyphSubstitutions:
		{
			// text.kesGlyphs / kesGlyphSubstitutions (2026-12-19 - KIDMCPGlyphRuns): read-only; what cannot be read is thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KIDMCPGlyphs) ? KIDMCPGlyphRuns::Glyphs(propID, data, script, why) : KIDMCPGlyphRuns::Substitutions(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPVertical:
		{
			// story.kesVertical (2026-11-12 - KIDMCPStoryVertical): read and written; what cannot be done is thrown in words.
			std::string why;
			const ErrorCode result = KIDMCPStoryVertical::Access(data, script, why);
			return Thrown(result, why);
		}

		case p_KIDMCPOutOfDate:
		case p_KIDMCPDestinationState:
		case p_KIDMCPUpdatedContents:
		{
			// crossReferenceSource.kesOutOfDate / kesDestinationState / kesUpdatedContents (2026-11-07, capability catalogue
			// B-208 - KIDMCPXRefState); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KIDMCPXRefState::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		default:
			return CScriptProvider::AccessProperty(propID, data, script);
	}
}


/* AccessDefaultsSize
	app.kesDefaultsSize (2026-11-24), read only: the file's bytes now, as a real number (a whole number past 32 bits is no
	value ExtendScript takes). 0 while the file is not there.
*/
ErrorCode KIDMCPScriptProvider::AccessDefaultsSize(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	if (!data->IsPropertyGet())
		return CScriptProvider::AccessProperty(propID, data, script);
	long long bytes = 0;
	if (!KIDMCPDefaultsSize::Bytes(bytes))
		return Throw(kFailure, "the folder InDesign keeps its Defaults in was not found when InDesign started, so the file cannot be measured");
	ScriptData outputData;
	outputData.SetPMReal(static_cast<PMReal>(static_cast<double>(bytes)));
	data->AppendReturnData(script, propID, outputData);
	return kSuccess;
}


/* AccessClipboardText
	app.kesClipboardText (2026-11-06). Read: the clipboard's text in full, "" when it holds none. Set: the text put on it.
*/
ErrorCode KIDMCPScriptProvider::AccessClipboardText(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	std::string why;
	ErrorCode result = kSuccess;
	if (data->IsPropertyPut())
	{
		ScriptData value;
		PMString text;
		if (data->ExtractRequestData(propID, value) != kSuccess || value.GetPMString(text) != kSuccess)
		{
			why = "give the text to put on the clipboard, as a string";
			result = kInvalidParameterError;
		}
		else
		{
			text.SetTranslatable(kFalse);
			if (!KIDMCPClipboard::ScriptSetText(text.GetUTF8String(), why))
				result = kFailure;
		}
	}
	else if (data->IsPropertyGet())
	{
		std::string utf8;
		bool had = false;
		if (!KIDMCPClipboard::ScriptReadText(utf8, had, why))
			result = kFailure;
		else
		{
			PMString out;
			out.SetUTF8String(utf8);
			out.SetTranslatable(kFalse);
			ScriptData outputData;
			outputData.SetWideString(WideString(out));
			data->AppendReturnData(script, propID, outputData);
		}
	}
	else
		return CScriptProvider::AccessProperty(propID, data, script);
	if (result != kSuccess)
		return Throw(result, why);
	return result;
}



/* HandleMethod
*/
void KIDMCPScriptProvider::HandleMethodOnObjects(ScriptID methodID, IScriptRequestData* data, const ScriptList& scriptList)
{
	if (methodID.Get() == e_KIDMCPMove || methodID.Get() == e_KIDMCPDuplicate)
	{
		// row / column .kesMove / kesDuplicate (2026-11-07, capability catalogue B-221 - KIDMCPTableMove): ALL OF THEM IN ONE
		//  COMMAND - one by one, each later object would still name the place it had before the first one moved. It answers each
		//  object itself, and says what it refuses in words.
		KIDMCPTableMove::MoveList(methodID, data, scriptList);
		return;
	}
	// (story.remove() of an internal story was taken here 2026-11-06 to 2026-11-07 - taken out with the internal stories.)
	if (methodID.Get() == e_Save)
	{
		// document.save() (2026-12-20, KIDMCPTrial::RefusesSaveCall): refused while a trial's or a read's step is open - the Save As
		//  dialog of a document never saved stands before any command the step could refuse. Otherwise InDesign's own provider
		//  answers, as it always did.
		if (KIDMCPTrial::RefusesSaveCall())
		{
			for (size_t i = 0; i < scriptList.size(); ++i)
				data->AppendReturnData(scriptList[i], methodID, kFailure);
			return;
		}
		InterfacePtr<IScriptProvider> native(::CreateObject2<IScriptProvider>(kDocumentScriptProviderBoss));
		if (native != nil)
		{
			native->HandleMethodOnObjects(methodID, data, scriptList);
			return;
		}
	}
	CScriptProvider::HandleMethodOnObjects(methodID, data, scriptList);
}

ErrorCode KIDMCPScriptProvider::HandleMethod(ScriptID methodID, IScriptRequestData* data, IScript* script)
{
	// Anything not ours goes to the base class, for the same reason AccessProperty does it: a
	// provider attached to the application object that refuses an unknown ID breaks scripting on
	// the application itself.
	if (methodID.Get() == e_KIDMCPOverride)
	{
		// pageItem.kesOverride(page) (2026-11-07 - KIDMCPMasterOverride); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPMasterOverride::Override(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPMoveInto)
	{
		// pageItem.kesMoveInto(into) (2026-12-11 - KIDMCPMoveInto); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPMoveInto::MoveInto(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPAddRecentFiles || methodID.Get() == e_KIDMCPRemoveRecentFiles)
	{
		// app.kesAddRecentFiles(files) / kesRemoveRecentFiles(files) (2026-12-11 - KIDMCPRecentFiles); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPAddRecentFiles) ? KIDMCPRecentFiles::Add(data, why) : KIDMCPRecentFiles::Remove(data, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPOffsetPath || methodID.Get() == e_KIDMCPOutlineStroke)
	{
		// pageItem.kesOffsetPath(offset[, joins][, miterLimit]) / kesOutlineStroke() (2026-11-08 - KIDMCPOffsetPath); what is
		// refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPOffsetPath) ? KIDMCPOffsetPath::Offset(data, script, why)
																		: KIDMCPOffsetPath::Outline(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPExportTIFF || methodID.Get() == e_KIDMCPExportWebP)
	{
		// page / spread / pageItem .kesExportTIFF(to, [options], [colorSpace]) and .kesExportWebP(to, [options], [quality],
		// [lossless]) (2026-11-10 - KIDMCPImageExport). What is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPImageExport::Export(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPResetWarningDialogs || methodID.Get() == e_KIDMCPIsWordCorrect || methodID.Get() == e_KIDMCPSpellingSuggestions
		|| methodID.Get() == e_KIDMCPSynonyms || methodID.Get() == e_KIDMCPAntonyms || methodID.Get() == e_KIDMCPHyphenate || methodID.Get() == e_KIDMCPInksAt
		|| methodID.Get() == e_KIDMCPPixelHash || methodID.Get() == e_KIDMCPPixelHashGrid)
	{
		// The capability catalogue's picks of 2026-11-07: app.kesResetWarningDialogs() (D-17 - KIDMCPDomGaps), a language's words
		// (B-249, B-250 - KIDMCPLanguageWords) and page.kesInksAt(point) (B-252 - KIDMCPInksAt). What is refused is thrown in words.
		std::string why;
		ErrorCode result = kFailure;
		if (methodID.Get() == e_KIDMCPResetWarningDialogs)
			result = KIDMCPDomGaps::ResetWarningDialogs(why);
		else if (methodID.Get() == e_KIDMCPInksAt)
			result = KIDMCPInksAt::At(data, script, why);
		else if (methodID.Get() == e_KIDMCPPixelHash || methodID.Get() == e_KIDMCPPixelHashGrid)
			result = KIDMCPPixelHash::Hash(methodID, data, script, why);
		else
			result = KIDMCPLanguageWords::Ask(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPExportSVG || methodID.Get() == e_KIDMCPSmoothPath)
	{
		// pageItem.kesExportSVG(to[, with][, flatten]) / kesSmoothPath(...) (2026-11-10 - KIDMCPSvgExport, KIDMCPSmoothPath); what is
		// refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPExportSVG) ? KIDMCPSvgExport::Export(methodID, data, script, why)
																		: KIDMCPSmoothPath::Smooth(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPTypeEach || methodID.Get() == e_KIDMCPColorsAt)
	{
		// text.kesTypeEach(characters, formula[, picture[, stretch]]) (KIDMCPFormulaText) / pageItem.kesColorsAt(places)
		// (KIDMCPPictureRaster) (2026-11-12); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPTypeEach) ? KIDMCPFormulaText::TypeEach(methodID, data, script, why)
																	  : KIDMCPPictureRaster::ColorsAt(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPStyleEach || methodID.Get() == e_KIDMCPColorFrom)
	{
		// text.kesStyleEach(formula) / kesColorFrom(picture[, shades]) (2026-11-12 - KIDMCPFormulaText); what is refused is
		// thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPStyleEach) ? KIDMCPFormulaText::StyleEach(methodID, data, script, why)
																		 : KIDMCPFormulaText::ColorFrom(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPRecordWebP || methodID.Get() == e_KIDMCPRecordEnd)
	{
		// x.kesRecordWebP(to...) / app.kesRecordEnd() (2026-11-12 - KIDMCPImageExport): an animated WebP of what kesShowNow
		// shows; what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPRecordWebP) ? KIDMCPImageExport::Record(methodID, data, script, why)
																		 : KIDMCPImageExport::RecordEnd(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPDots)
	{
		// pageItem.kesDots(places) (2026-11-12 - KIDMCPFormulaPath); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPFormulaPath::Dots(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPTaper)
	{
		// pageItem.kesTaper(formula[, of]) (2026-11-12 - KIDMCPFormulaPath); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPFormulaPath::Taper(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPWarp)
	{
		// pageItem.kesWarp(formula[, of]) (2026-11-12 - KIDMCPFormulaPath); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPFormulaPath::Warp(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPMorph || methodID.Get() == e_KIDMCPWorkOut || methodID.Get() == e_KIDMCPRoundPath || methodID.Get() == e_KIDMCPTurn
		|| methodID.Get() == e_KIDMCPSolid)
	{
		// pageItem.kesMorph(from, to, amount) / kesRoundPath(radius[, of]) / app.kesWorkOut(formula[, count]) (2026-11-12 -
		// KIDMCPFormulaPath), pageItem.kesTurn(angles[, zoom[, of[, distance]]]) and group.kesSolid(of, thickness, angles[, zoom[,
		// distance[, sides[, light[, tints]]]]]) (2026-11-16); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPMorph) ? KIDMCPFormulaPath::Morph(methodID, data, script, why)
								 : (methodID.Get() == e_KIDMCPRoundPath) ? KIDMCPFormulaPath::RoundPath(methodID, data, script, why)
								 : (methodID.Get() == e_KIDMCPTurn) ? KIDMCPFormulaPath::Turn(methodID, data, script, why)
								 : (methodID.Get() == e_KIDMCPSolid) ? KIDMCPFormulaPath::Solid(methodID, data, script, why)
																	  : KIDMCPFormulaPath::WorkOut(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPPlaceSvg || methodID.Get() == e_KIDMCPConvertSvg)
	{
		// page.kesPlaceSVG(source[, origin]) and svg.kesConvertToPaths() (2026-11-16 - KIDMCPSvgPlace): an SVG made InDesign's
		// own paths; what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPPlaceSvg) ? KIDMCPSvgPlace::Place(methodID, data, script, why)
																	  : KIDMCPSvgPlace::Convert(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPPlot || methodID.Get() == e_KIDMCPShape || methodID.Get() == e_KIDMCPDrawPart
		|| methodID.Get() == e_KIDMCPPointsAlong || methodID.Get() == e_KIDMCPShowNow)
	{
		// pageItem.kesPlot(formula...) / kesShape(name...) / kesDrawPart(from, to...) / kesPointsAlong(count) and
		// app.kesShowNow([milliseconds]) (2026-11-12 - KIDMCPFormulaPath); what is refused is thrown in words.
		std::string why;
		ErrorCode result = kFailure;
		if (methodID.Get() == e_KIDMCPDrawPart)
			result = KIDMCPFormulaPath::DrawPart(methodID, data, script, why);
		else if (methodID.Get() == e_KIDMCPPointsAlong)
			result = KIDMCPFormulaPath::PointsAlong(methodID, data, script, why);
		else if (methodID.Get() == e_KIDMCPShowNow)
			result = KIDMCPFormulaPath::ShowNow(methodID, data, script, why);
		else
			result = KIDMCPFormulaPath::Plot(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPPutEach || methodID.Get() == e_KIDMCPFall)
	{
		// app.kesPutEach(items, places) / app.kesFall(items, formula, seconds) (2026-11-15 - KIDMCPPutItems); what is refused
		// is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPPutEach) ? KIDMCPPutItems::PutEach(methodID, data, script, why)
								 : KIDMCPPutItems::Fall(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPUnicodeName || methodID.Get() == e_KIDMCPGuessEncoding)
	{
		// app.kesUnicodeName(character) / kesGuessEncoding(file) (2026-11-10 - KIDMCPUnicode); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPUnicodeName) ? KIDMCPUnicode::Name(methodID, data, script, why)
																		  : KIDMCPUnicode::GuessEncoding(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPListObjects)
	{
		// document.kesListObjects([kind][, includeDeleted]) (2026-11-21 - KIDMCPPlugIns: the database's objects one by one, ids
		// only); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPPlugIns::ListObjects(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPPlugInDetails)
	{
		// app.kesPlugInDetails(name) (2026-11-25 - KIDMCPPlugInManager): a name no plug-in has is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPPlugInManager::Details(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPQuery || methodID.Get() == e_KIDMCPIndexTable || methodID.Get() == e_KIDMCPXPath)
	{
		// document.kesQuery(sql[, parameters]) / kesIndexTable(table[, objects][, columns]) (2026-11-17 - KIDMCPIndex: the
		// document's numbers as SQL tables) / kesXPath(expression) (2026-12-09 - its tables asked in XPath, as the tool xpath
		// does); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPQuery)		? KIDMCPIndexDom::Query(methodID, data, script, why)
							   : (methodID.Get() == e_KIDMCPIndexTable) ? KIDMCPIndexDom::IndexTable(methodID, data, script, why)
																		: KIDMCPIndexDom::XPath(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPOnCommand)
	{
		// app.kesOnCommand(names, function) (2026-11-16 - KIDMCPCommandEvents): the watch and the listener in one call; what is
		// refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPCommandEvents::OnCommand(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPWatchCommand || methodID.Get() == e_KIDMCPUnwatchCommand)
	{
		// app.kesWatchCommand(names) / kesUnwatchCommand(names) (2026-11-09 - KIDMCPCommandEvents); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPCommandEvents::Watch(data, methodID.Get() == e_KIDMCPWatchCommand, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPIdmlValue || methodID.Get() == e_KIDMCPSetIdmlValue)
	{
		// app.kesIdmlValue(object, name) / kesSetIdmlValue(object, name, value) (2026-11-09 - KIDMCPIdmlValue): a value by its
		// IDML name through InDesign's own IDML export / import DOM; what cannot be read or written is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPIdmlValue) ? KIDMCPIdmlValue::Get(data, script, why)
																		 : KIDMCPIdmlValue::Set(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPContains || methodID.Get() == e_KIDMCPOverlaps)
	{
		// pageItem.kesContains(point[, part]) / kesOverlaps(other) (2026-11-06) - KIDMCPGeometry; what
		// cannot be answered is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPContains) ? KIDMCPGeometry::Contains(data, script, why)
																	  : KIDMCPGeometry::Overlaps(data, script, why);
		return Thrown(result, why);
	}


	if (methodID.Get() == e_KIDMCPClearRuby)
		return this->ClearRuby(data, script);

	if (methodID.Get() == e_KIDMCPInsertGlyph)
		return this->InsertGlyph(data, script);

	if (methodID.Get() == e_KIDMCPAddContent)
		return this->AddContent(data, script);

	if (methodID.Get() == e_KIDMCPTrial)
		return this->Trial(data, script);

	if (methodID.Get() == e_KIDMCPDoPython)
		return this->DoPython(data, script);

	if (methodID.Get() == e_KIDMCPItemAt || methodID.Get() == e_KIDMCPStyleForShortcut)
	{
		// layoutWindow.kesItemAt(point[, locked]) and document.kesStyleForShortcut(shortcut) (2026-11-03 - KIDMCPDomGaps::ItemAt,
		// StyleForShortcut); what they cannot take is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPItemAt) ? KIDMCPDomGaps::ItemAt(data, script, why)
																	: KIDMCPDomGaps::StyleForShortcut(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPPin || methodID.Get() == e_KIDMCPPinned || methodID.Get() == e_KIDMCPUnpin
		|| methodID.Get() == e_KIDMCPKeep || methodID.Get() == e_KIDMCPPutBack || methodID.Get() == e_KIDMCPDropKept)
	{
		// The tools' pins and copies as the DOM (2026-11-03 - KIDMCPDomGaps::ToolInDom); what it cannot take is thrown in words.
		std::string why;
		const ErrorCode result = KIDMCPDomGaps::ToolInDom(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPAddShortcut || methodID.Get() == e_KIDMCPRemoveShortcut || methodID.Get() == e_KIDMCPActionIDForShortcut
		|| methodID.Get() == e_KIDMCPNewShortcutSet || methodID.Get() == e_KIDMCPDeleteShortcutSet || methodID.Get() == e_KIDMCPLayoutWindow)
	{
		// The Keyboard Shortcuts dialog's Assign, Remove, Currently Assigned to, New Set and Delete Set (2026-11-03 -
		// KIDMCPShortcutsDom) and document.kesLayoutWindow(n) (KIDMCPLayoutWindowsDom); what cannot be done is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KIDMCPLayoutWindow) ? KIDMCPLayoutWindowsDom::LayoutWindowInOrder(data, script, why)
																		 : KIDMCPShortcutsDom::Call(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPKeyDown)
	{
		// app.kesKeyDown(key) - held now (KIDMCPDomGaps::KeyDown); a name that names no key is thrown in words.
		bool down = false;
		std::string why;
		const ErrorCode result = KIDMCPDomGaps::KeyDown(data, down, why);
		if (result != kSuccess)
			return Throw(result, why);
		ScriptData out;
		out.SetBoolean(down ? kTrue : kFalse);
		data->AppendReturnData(script, methodID, out);
		return kSuccess;
	}

	if (methodID.Get() == e_KIDMCPSendSelection)
	{
		// app.kesSendSelection() (2026-11-06): the selection's queued messages sent now, so a panel read in this same script
		//  follows the selection it made (the Links panel did not till the call ended - suite linkspanel). The UI half does it
		//  (IKIDMCPUiReader::SendSelection): it is the panels' side, and the model half must not drive the UI.
		InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
		if (ui == nil)
			return Throw(kFailure, "the UI half (KohakuMCPforInDesignUI) is not loaded - there are no panels to send the selection to");
		std::string why;
		if (!ui->SendSelection(why))
			return Throw(kFailure, why);
		return kSuccess;
	}

	if (methodID.Get() == e_KIDMCPCheckFile)
	{
		// app.kesCheckFile(file) (2026-12-17 - KIDMCPImportProblems): the file read as InDesign reads it, nothing kept; the lines
		//  of what was skipped returned.
		std::string why;
		const ErrorCode result = KIDMCPImportProblems::Check(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPRepeatAction)
	{
		// app.kesRepeatAction([number]) (2026-12-13 - KIDMCPRecentActions): a row of the person's recent actions done again by the UI
		//  half, as a press of its row did. false, not an error, for a row that cannot be done: a key's script would warn each time.
		std::string why;
		const ErrorCode result = KIDMCPRecentActions::Repeat(data, script, why);
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("the recent action could not be asked for") : why);
		return kSuccess;
	}

	if (methodID.Get() == e_KIDMCPShowCommandLog)
	{
		// app.kesShowCommandLog() (2026-12-13): the command log's window opened, or brought to the front - from a script, as the
		//  MCP edition's menu item opens it. The UI half opens it (IKIDMCPWindowQuery::OpenCommandLog): windows are its side, and
		//  the model half must not drive the UI.
		InterfacePtr<IKIDMCPWindowQuery> windows(GetExecutionContextSession(), UseDefaultIID());
		if (windows == nil)
			return Throw(kFailure, "the UI half (KohakuMCPforInDesignUI) is not loaded - there is no window to show the command log in");
		std::string why;
		if (!windows->OpenCommandLog(why))
			return Throw(kFailure, why.empty() ? std::string("the command log's window could not be opened") : why);
		return kSuccess;
	}

	if (methodID.Get() == e_KIDMCPPDFPageCount || methodID.Get() == e_KIDMCPInflate || methodID.Get() == e_KIDMCPPDFPageBoxes
		|| methodID.Get() == e_KIDMCPPDFSourcePages)
	{
		// app.kesPDFPageCount(file) / kesPDFPageBoxes(file, page) / kesPDFSourcePages(file) / kesInflate(file, to[, at][, length])
		// (2026-11-12 - KIDMCPPdfDom: the file's own bytes, read with no importer and no document); what is refused is thrown in words.
		std::string why;
		ErrorCode result;
		if (methodID.Get() == e_KIDMCPPDFPageCount)
			result = KIDMCPPdfDom::PageCount(methodID, data, script, why);
		else if (methodID.Get() == e_KIDMCPPDFPageBoxes)
			result = KIDMCPPdfDom::PageBoxes(methodID, data, script, why);
		else if (methodID.Get() == e_KIDMCPPDFSourcePages)
			result = KIDMCPPdfDom::SourcePages(methodID, data, script, why);
		else
			result = KIDMCPPdfDom::Inflate(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KIDMCPOverlappingItems || methodID.Get() == e_KIDMCPNearestItems || methodID.Get() == e_KIDMCPItemsLeaving
		|| methodID.Get() == e_KIDMCPDuplicateItems)
	{
		// Where page items stand, asked of many at once (2026-11-28 - KIDMCPSpatial); what is refused is thrown in words.
		std::string why;
		ErrorCode result;
		if (methodID.Get() == e_KIDMCPOverlappingItems)
			result = KIDMCPSpatial::OverlappingItems(methodID, data, script, why);
		else if (methodID.Get() == e_KIDMCPNearestItems)
			result = KIDMCPSpatial::NearestItems(methodID, data, script, why);
		else if (methodID.Get() == e_KIDMCPItemsLeaving)
			result = KIDMCPSpatial::ItemsLeaving(methodID, data, script, why);
		else
			result = KIDMCPSpatial::DuplicateItems(methodID, data, script, why);
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("it could not be asked") : why);
		return result;
	}

	if (methodID.Get() == e_KIDMCPWithViewsHeld)
	{
		// app.kesWithViewsHeld(job, undoName) (2026-11-28): the layout windows told not to draw while the job runs, put back
		//  where they were looking and drawn once after it (2026-12-02). The UI half holds them (IKIDMCPUiReader::HoldLayoutViews
		//  - windows are its side); the job runs here, as one undo step, in the engine of the script that called
		//  (KIDMCPTrial::RunPlain).
		ScriptData job;
		ErrorCode result = data->ExtractRequestData(p_KIDMCPJob, job);
		if (result != kSuccess)
		{
			Utils<IScriptErrorUtils> scriptErrorUtils;
			return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, p_KIDMCPJob) : result;
		}
		// (2026-12-02) the one undo step the function's changes make, named as app.doScript's (InDesign's own parameter, as
		//  kesDoPython takes it); "Script" as there when none is given.
		ScriptData nameData;
		PMString undoName;
		if (data->ExtractRequestData(p_UndoName, nameData) == kSuccess && !nameData.IsEmpty())
			(void)nameData.GetPMString(undoName);
		if (undoName.IsEmpty())
			undoName = PMString("Script");
		undoName.SetTranslatable(kFalse);
		InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
		std::string why;
		ScriptData value;
		if (ui == nil)
		{
			why = "the UI half (KohakuMCPforInDesignUI) is not loaded - there are no windows to hold";
			result = kFailure;
		}
		else
		{
			// Let go whatever happens: an exception out of the job's run is caught by the crossing, past this scope. LET GO =
			//  PUT BACK (2026-12-02): each layout window open now is shown again where it was looking (HoldLayoutViews says how).
			struct Held
			{
				IKIDMCPUiReader* const fUi;
				explicit Held(IKIDMCPUiReader* ui) : fUi(ui) { fUi->HoldLayoutViews(true); }
				~Held() { fUi->HoldLayoutViews(false); }
			};
			const Held held(ui);
			result = KIDMCPTrial::RunPlain(data, job, undoName, value, why);
		}
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("the function could not be run") : why);
		data->AppendReturnData(script, methodID, value);
		return kSuccess;
	}

	return CScriptProvider::HandleMethod(methodID, data, script);
}




/* Trial
   app.kesTrial(job) - the job run and its step thrown away (KIDMCPTrial::RunForScript). The job's value is the answer;
   what went wrong is thrown, in words, with the code (the way a refused QR write is said - AccessDomGap).
*/
ErrorCode KIDMCPScriptProvider::Trial(IScriptRequestData* data, IScript* script)
{
	ScriptData job;
	ErrorCode result = data->ExtractRequestData(p_KIDMCPJob, job);
	if (result != kSuccess)
	{
		Utils<IScriptErrorUtils> scriptErrorUtils;
		return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, p_KIDMCPJob) : result;
	}
	ScriptData value;
	std::string why;
	result = KIDMCPTrial::RunForScript(data, job, value, why);
	if (result != kSuccess)
		return Throw(result, why.empty() ? std::string("the trial failed") : why);
	data->AppendReturnData(script, e_KIDMCPTrial, value);
	return kSuccess;
}


/* DoPython
   app.kesDoPython(script[, withArguments][, undoMode][, undoName]) - a Python script run from a script of another
   language (KIDMCPPythonLang::RunForScript): app.doScript's own arguments but the language. The script's value is the
   answer; what went wrong is thrown, in words, with the code (the way a trial that failed is said - Trial).
*/
ErrorCode KIDMCPScriptProvider::DoPython(IScriptRequestData* data, IScript* script)
{
	ScriptData what;
	ErrorCode result = data->ExtractRequestData(p_KIDMCPDoPythonScript, what);
	if (result != kSuccess)
	{
		Utils<IScriptErrorUtils> scriptErrorUtils;
		return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, p_KIDMCPDoPythonScript) : result;
	}
	ScriptData arguments, mode, name;
	const bool handed = data->ExtractRequestData(p_WithArguments, arguments) == kSuccess && !arguments.IsEmpty();
	unsigned long undoMode = en_UndoScriptRequest;
	ScriptID asked;
	if (data->ExtractRequestData(p_UndoMode, mode) == kSuccess && !mode.IsEmpty() && mode.GetEnumeration(&asked) == kSuccess)
		undoMode = asked.Get();
	PMString undoName;
	if (data->ExtractRequestData(p_UndoName, name) == kSuccess && !name.IsEmpty())
		(void)name.GetPMString(undoName);
	undoName.SetTranslatable(kFalse);
	ScriptData value;
	bool hasValue = false;
	std::string why;
	result = static_cast<ErrorCode>(KIDMCPPythonLang::RunForScript(data, what, handed ? &arguments : nullptr, undoMode, undoName.GetUTF8String(), value, hasValue, why));
	if (result != kSuccess)
		return Throw(result, why.empty() ? std::string("the Python script failed") : why);
	data->AppendReturnData(script, e_KIDMCPDoPython, hasValue ? value : ScriptData());
	return kSuccess;
}




/* ClearRuby
   text.kesClearRuby() - the thirty ruby attributes off this text object's range (KIDMCPRuby::ClearRuby - the
   ruby tool's own clearing, ClearOverridesCmd). The object's text and range are the official pair basicme reads
   (BscMEScriptProvider.cpp: ITextScriptUtils::QueryTextModel / GetScriptTextRange). Success and refusal both come
   back as the text, as app.kesTaskStart's do.
*/
ErrorCode KIDMCPScriptProvider::ClearRuby(IScriptRequestData* data, IScript* script)
{
	std::string out;
	Utils<ITextScriptUtils> textScripts;
	InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
	if (model == nil)
		out = "nothing cleared: this object is not text (call it on text - app.selection[0] when text is selected, or a character, word, line or paragraph)";
	else
	{
		const RangeData range = textScripts->GetScriptTextRange(script);
		const TextIndex at = range.Start(nil);
		const int32 len = range.Length();
		if (len <= 0)
			out = "nothing cleared: the range is empty (an insertion point)";
		else if (KIDMCPRuby::ClearRuby(model, at, len) != kSuccess)
			out = "not cleared: InDesign refused to remove the ruby attributes (nothing was changed)";
		else
		{
			std::ostringstream o;
			o << "cleared every ruby attribute from " << len << " character(s)";
			out = o.str();
		}
	}

	PMString text;
	text.SetUTF8String(out);
	text.SetTranslatable(kFalse);
	ScriptData outputData;
	outputData.SetWideString(WideString(text));
	data->AppendReturnData(script, e_KIDMCPClearRuby, outputData);
	return kSuccess;
}


/* InsertGlyph
   text.kesInsertGlyph(glyph) - the official snippet's OPTION 5 (SnpInsertGlyph.cpp), the last resort it falls to for a glyph with
   no character of its own, as the Glyphs panel puts one in: the place holder put in - kTextChar_SpecialGlyph (U+FFFD) for a Roman
   font, kTextChar_NonRomanSpecialGlyph (U+001A) for another - the OpenType feature list cleared on it ("so that the composer doesn't
   get confused", the snippet's words) and kTextAttrSpecialGlyphBoss applied, naming the glyph by its ID and, when the font has
   names, by its name. One command sequence, so one undo step; a command that fails rolls all of it back.
   WHY A METHOD (2026-11-02, another plug-in's M9 round): changeGlyph cannot make such a glyph - Minion Pro's glyph 277 came in as the
    character fi and the rest were refused as an invalid glyph substitution - and a bare U+FFFD put in through the DOM is dropped.
    another plug-in's test material for special glyphs was written in C++.
*/
ErrorCode KIDMCPScriptProvider::InsertGlyph(IScriptRequestData* data, IScript* script)
{
	std::string out;
	ErrorCode refused = kSuccess;		// the code a refusal is thrown under, in `out`'s words
	do
	{
		ScriptData argument;
		int32 glyph = -1;
		if (data->ExtractRequestData(p_KIDMCPGlyphID, argument) != kSuccess || argument.GetInt32(&glyph) != kSuccess || glyph < 0)
		{
			out = "nothing put in: give the glyph's ID, a whole number from 0";
			refused = kInvalidParameterError;
			break;
		}
		Utils<ITextScriptUtils> textScripts;
		InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
		if (model == nil)
		{
			out = "nothing put in: this object is not text (an insertion point, a character, a word, a paragraph ...)";
			refused = kInvalidParameterError;
			break;
		}
		// LOCKED TEXT IS REFUSED (2026-11-07): the glyph's insert went through story.kesLocked (measured).
		if (KIDMCPStoryLock::Held(::GetUIDRef(model)))
		{
			out = std::string("nothing put in: ") + KIDMCPStoryLock::HeldWords();
			refused = kObjectIsLockedError;
			break;
		}
		const RangeData range = textScripts->GetScriptTextRange(script);
		const TextIndex at = range.Start(nil);

		// The font the composer draws with there - the one the glyph ID is of.
		InterfacePtr<IPMFont> font;
		{
			InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
			IDrawingStyle* style = nil;
			if (scanner != nil)
			{
				TextIterator place = scanner->QueryDataAt(at, &style, nil);
				if (style != nil)
				{
					font.reset(style->QueryFont());
					style->Release();		// QueryDataAt hands it AddRef'd (SnpInsertGlyph.cpp)
				}
			}
		}
		if (font == nil)
		{
			out = "nothing put in: the font applied there could not be read";
			refused = kFailure;
			break;
		}
		PMString fontName;
		fontName.SetTranslatable(kFalse);
		font->AppendFontName(fontName);
		const int32 glyphs = font->GetNumGlyphs();
		if (glyph >= glyphs)
		{
			std::ostringstream o;
			o << "nothing put in: " << fontName.GetUTF8String() << " has glyphs 0 to " << (glyphs - 1) << ", and " << glyph << " is past them";
			out = o.str();
			refused = kInvalidParameterError;
			break;
		}
		// A COMPOSITE FONT'S GLYPH IS ONE OF AN ENTRY'S FONT (measured 2026-12-12): a composite font numbers a glyph by the
		//  entry that draws it - the entry's index (0 the kanji) times 65536, plus the glyph's ID in that entry's font - and its
		//  GetNumGlyphs() is the last entry's end, so a number between two entries' glyphs passed the check above. A glyph put
		//  in by such a number is drawn by that entry's font (34 by the kanji font, 4 x 65536 + 34 by the roman one - the
		//  widths in the composed line said so). Asked where the entry's font is on this computer.
		KIDMCPCharacterGlyph::ComponentGlyph component;
		if (KIDMCPCharacterGlyph::ComponentOf(::GetDataBase(model), font, glyph, component, true)
			&& component.glyphs >= 0 && component.glyph >= component.glyphs)
		{
			std::string entryFont = component.font.GetUTF8String();
			std::replace(entryFont.begin(), entryFont.end(), '\t', ' ');
			std::ostringstream o;
			o << "nothing put in: " << fontName.GetUTF8String() << " is a composite font - a glyph of it is its entry's index x 65536 + the glyph's ID "
			  << "in that entry's font. Entry " << component.setting << " draws with " << entryFont << ", which has glyphs 0 to "
			  << (component.glyphs - 1) << ", and " << component.glyph;
			if (component.glyph != glyph)
				o << " (of " << glyph << ")";
			o << " is past them";
			out = o.str();
			refused = kInvalidParameterError;
			break;
		}

		const bool roman = (font->GetWritingScript() == 0);
		boost::shared_ptr<WideString> holder(new WideString);
		holder->Append(UTF32TextChar(roman ? kTextChar_SpecialGlyph : kTextChar_NonRomanSpecialGlyph));

		InterfacePtr<ITextAttrSpecialGlyph> attr(::CreateObject2<ITextAttrSpecialGlyph>(kTextAttrSpecialGlyphBoss));
		if (attr == nil)
		{
			out = "nothing put in: the special glyph attribute could not be made";
			refused = kFailure;
			break;
		}
		attr->Set(nil);
		attr->SetGlyphID(static_cast<Text::GlyphID>(glyph));
		// A NAME ONLY WHERE THE FONT HAS ONE FOR THIS GLYPH. IPMFont::GetGlyphName reads the name it is handed without looking
		//  whether one came - it killed InDesign 21.0.2 on a font with no glyph names (2026-11-10). A CID-keyed font has none
		//  (Kozuka Mincho and Gothic Pr6N: 0 names of 23,060 glyphs), nor has a composite font; the ten fonts with names
		//  measured 2026-12-12 had as many as glyphs. The snippet asks GetNumGlyphNames() > 0; this asks for the glyph itself.
		std::string glyphName;
		if (glyph < font->GetNumGlyphNames())
		{
			glyphName = font->GetGlyphName(static_cast<Text::GlyphID>(glyph));
			if (!glyphName.empty())
				attr->Set(glyphName.c_str());
		}

		ErrorCode status = kFailure;
		const int32 kNotRead = -2;
		int32 readBack = kNotRead;		// the glyph the character holds after the commands, when they all succeeded
		{
			CmdUtils::SequencePtr sequence;
			PMString stepName("Insert Glyph");
			stepName.SetTranslatable(kFalse);
			sequence->SetName(stepName);
			InterfacePtr<ITextModelCmds> modelCmds(model, UseDefaultIID());
			InterfacePtr<ICommand> insertCmd(modelCmds != nil ? modelCmds->InsertCmd(at, holder) : nil);
			status = (insertCmd != nil) ? CmdUtils::ProcessCommand(insertCmd) : kFailure;
			if (status == kSuccess)
			{
				InterfacePtr<ICommand> clearCmd(Utils<ITextAttrUtils>()->BuildClearTextAttrCmd(model, at, 1, kTextAttrOTFeatureListBoss,
																							   kCharAttrStrandBoss));
				status = (clearCmd != nil) ? CmdUtils::ProcessCommand(clearCmd) : kFailure;
			}
			if (status == kSuccess)
			{
				InterfacePtr<ICommand> attrCmd(Utils<ITextAttrUtils>()->BuildApplyTextAttrCmd(model, at, 1, attr, kCharAttrStrandBoss));
				// MISSING GLYPH PROTECTION OFF FOR THIS ONE COMMAND (2026-11-02): the apply carries IFontLockingData at
				//  kAllowFontLockingWithOverride, and with Preferences' "protect when changing fonts" on (the default) it judged the
				//  placeholder - a U+001A, no glyph of its own in a Japanese font - missing: it put up the alert that missing glyph
				//  protection is on, left the glyph at 0 and still returned kSuccess (measured with a probe:
				//  Kozuka Mincho glyph 100 went in at kTurnOffFontLocking, no alert; U+FFFD in Minion Pro was
				//  never stopped). The glyph is one the font has - checked above - so this is the per-command form of the Ctrl+Alt
				//  override the alert offers a person. The person's preferences are not touched.
				InterfacePtr<IFontLockingData> locking(attrCmd, UseDefaultIID());
				if (locking != nil)
					locking->SetFontLockingLevel(IFontLockingData::kTurnOffFontLocking);
				status = (attrCmd != nil) ? CmdUtils::ProcessCommand(attrCmd) : kFailure;
			}
			// WHAT IS THERE, NOT WHAT THE COMMANDS SAID: a refusal that returns kSuccess answered "put in" over a glyph 0 once. The
			//  character is read back, and anything but the glyph asked for rolls the whole of it back.
			if (status == kSuccess)
			{
				InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
				InterfacePtr<const IAttrReport> report(scanner != nil ? scanner->QueryAttributeAt(at, at + 1, kTextAttrSpecialGlyphBoss) : nil);
				InterfacePtr<const ITextAttrSpecialGlyph> placed(report, UseDefaultIID());
				readBack = (placed != nil) ? static_cast<int32>(placed->GetGlyphID()) : -1;
				if (readBack != glyph)
					status = kFailure;
			}
			// A failure the commands did not set as the global error would let the sequence commit half of it: set, so it rolls back.
			if (status != kSuccess && ErrorUtils::PMGetGlobalErrorCode() == kSuccess)
				ErrorUtils::PMSetGlobalErrorCode(status);
		}
		if (status != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);		// rolled back; the script hears it as the answer
			refused = kFailure;
			if (readBack != kNotRead)
			{
				std::ostringstream o;
				o << "nothing put in: the commands ran, but the character held ";
				if (readBack >= 0)
					o << "glyph " << readBack;
				else
					o << "no special glyph";
				o << " after them, not glyph " << glyph << " - InDesign kept it from taking, and all of it was rolled back";
				out = o.str();
			}
			else
				out = "nothing put in: InDesign refused the commands, and what they began was rolled back";
			break;
		}
		std::ostringstream o;
		o << "put in glyph " << glyph << (glyphName.empty() ? std::string() : " (" + glyphName + ")") << " of " << fontName.GetUTF8String()
		  << " at index " << at << " - a " << (roman ? "U+FFFD" : "U+001A") << " that draws it; one undo step, \"Insert Glyph\"";
		out = o.str();
	} while (false);

	// NOTHING PUT IN IS THROWN (2026-11-03, the DOM dogfood): a glyph ID past the font's last came back as the value "nothing put
	//  in: ...", and a script putting glyphs in a loop went on as if it had been - kmcpMark, kesTrial and the QR setters refuse
	//  by throwing, and that is how a script hears a refusal. What was put in is still the answer.
	if (refused != kSuccess)
		return Throw(refused, out);

	PMString text;
	text.SetUTF8String(out);
	text.SetTranslatable(kFalse);
	ScriptData outputData;
	outputData.SetWideString(WideString(text));
	data->AppendReturnData(script, e_KIDMCPInsertGlyph, outputData);
	return kSuccess;
}


/* AccessRuby
   character.kesRubyOn / character.kesRubyBase - READ ONLY. The character's place is its own range's start
   (ITextScriptUtils, as ClearRuby reads it); the answer is KIDMCPRuby::RubyAt's - a ruby a reader would see, not
   rubyFlag (which InDesign sets on a footnote marker by itself).
*/
ErrorCode KIDMCPScriptProvider::AccessRuby(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	if (data->IsPropertyPut())
		return RefuseWrite(data, propID);
	if (!data->IsPropertyGet())
		return CScriptProvider::AccessProperty(propID, data, script);

	bool visible = false;
	std::string base;
	Utils<ITextScriptUtils> textScripts;
	InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
	if (model != nil)
	{
		const RangeData range = textScripts->GetScriptTextRange(script);
		visible = KIDMCPRuby::RubyAt(model, range.Start(nil), base);
	}

	ScriptData outputData;
	if (propID.Get() == p_KIDMCPRubyOn)
		outputData.SetBoolean(visible ? kTrue : kFalse);
	else
	{
		PMString text;
		text.SetUTF8String(visible ? base : std::string());
		text.SetTranslatable(kFalse);
		outputData.SetWideString(WideString(text));
	}
	data->AppendReturnData(script, propID, outputData);
	return kSuccess;
}


/* AccessTableWhere
   cell.kesParentPage / kesParentTextFrame, and the same on a row - READ ONLY (KIDMCPTableWhere.h says how it is found).
   Nowhere is null, as InDesign's own parentPage answers for an item on the pasteboard - the shape basicshape returns its
   parentStory in (BscShpScriptProvider.cpp, AccessParentStory: ScriptData of a nil IScript).
*/
ErrorCode KIDMCPScriptProvider::AccessTableWhere(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	if (data->IsPropertyPut())
		return RefuseWrite(data, propID);
	if (!data->IsPropertyGet())
		return CScriptProvider::AccessProperty(propID, data, script);

	UIDRef frame, page;
	KIDMCPTableWhere::Locate(script, frame, page);
	const UIDRef& which = (propID.Get() == p_KIDMCPParentPage) ? page : frame;
	if (which.GetDataBase() != nil && which.GetUID() != kInvalidUID)
	{
		InterfacePtr<IScript> answer(which, UseDefaultIID());
		data->AppendReturnData(script, propID, ScriptData(answer));
	}
	else
		data->AppendReturnData(script, propID, ScriptData((IScript*) nil));
	return kSuccess;
}


/* AccessDomGap
   Read; written only where named below (a QR code's, a view's, the Book panel's and a panel's column), the rest refused as
   AccessRuby refuses; a property KIDMCPDomGaps does not answer goes to the base class.
*/
ErrorCode KIDMCPScriptProvider::AccessDomGap(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	// A QR CODE'S CONTENTS AND COLOUR ARE WRITTEN TOO (2026-11-02 - hard to get wrong): made again in its frame
	//  with the same kind (KIDMCPDomGaps::PutQR). A value it cannot take is refused as an invalid value of that property - the
	//  standard message; what it takes is in the property's help text.
	// AND WHERE A LAYOUT WINDOW'S VIEW LOOKS (2026-11-03, layoutWindow.kesViewCenter / kesViewOrigin - KIDMCPDomGaps::PutView).
	// AND THE BOOK PANEL'S FRONT TAB AND CHAPTERS, A PANEL'S COLUMN IN ICONS (2026-11-10 - KIDMCPDomGaps::PutPanels).
	// AND A PANEL'S CLOSE BOX AND ITS BOX ON SCREEN (2026-12-08 - the same).
	const bool viewPut = (propID.Get() == p_KIDMCPViewCenter || propID.Get() == p_KIDMCPViewOrigin);
	const bool panelPut = (propID.Get() == p_KIDMCPFrontBook || propID.Get() == p_KIDMCPSelectedBookContents || propID.Get() == p_KIDMCPIconic
						   || propID.Get() == p_KIDMCPClosed || propID.Get() == p_KIDMCPScreenBounds);
	if (data->IsPropertyPut() && (propID.Get() == p_KIDMCPQRCodeContents || propID.Get() == p_KIDMCPQRCodeColor || viewPut || panelPut))
	{
		ScriptData value;
		ErrorCode result = data->ExtractRequestData(propID, value);
		if (result != kSuccess)
			return result;
		std::string why;
		result = viewPut ? KIDMCPDomGaps::PutView(propID, value, script, why)
			   : panelPut ? KIDMCPDomGaps::PutPanels(propID, value, data, script, why)
						  : KIDMCPDomGaps::PutQR(propID, value, script, why);
		// THE REASON IN WORDS (2026-11-02, measured): IScriptErrorUtils' invalid-value message named the value - "expected
		//  Swatch or String, received 'Black'" for a frame with no QR code, "expected Array of Strings" for one string too
		//  many - which sends a reader to the wrong place. The global error with its string is thrown instead.
		return Thrown(result, why);
	}
	if (data->IsPropertyPut())
		return RefuseWrite(data, propID);
	ScriptData out;
	if (!data->IsPropertyGet() || !KIDMCPDomGaps::Get(propID, script, out, data))
		return CScriptProvider::AccessProperty(propID, data, script);
	data->AppendReturnData(script, propID, out);
	return kSuccess;
}


/* AddContent
   The answer is a sentence, as kesInsertGlyph's is: what was added and what the assignment holds then, or why nothing was.
*/
ErrorCode KIDMCPScriptProvider::AddContent(IScriptRequestData* data, IScript* script)
{
	std::string said;
	const ErrorCode result = KIDMCPDomGaps::AddContent(data, script, said);
	PMString text;
	text.SetUTF8String(said);
	text.SetTranslatable(kFalse);
	ScriptData out;
	out.SetWideString(WideString(text));
	data->AppendReturnData(script, e_KIDMCPAddContent, out);
	return result;
}


// End, KIDMCPScriptProvider.cpp.
