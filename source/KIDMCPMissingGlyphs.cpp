//========================================================================================
//
//  KIDMCPMissingGlyphs.cpp - the characters, and the ruby, kenten, bullets and paragraph numbers, whose glyph is missing: see
//  KIDMCPMissingGlyphs.h for what is read and what was measured. The story is composed first (StoryToRead); the wax walk
//  (ReadWax) reads the lines set in a frame, their leaf runs and the runs' adornments.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "TextID.h"					// kFrameListBoss, kTextAdornmentRubyBoss, IID_IWAXSTRAND
#include "IDocument.h"
#include "IEndnoteSettings.h"
#include "IFootnoteSettings.h"
#include "IAttrReport.h"
#include "IComposeScanner.h"		// FindSurroundingParagraph, QueryAttributeAt - the paragraph a bullet or a number stands before
#include "IFrameList.h"
#include "IFrameListComposer.h"
#include "IItemStrand.h"			// GetOwnedItemIndex - where a footnote's reference stands
#include "IPMFont.h"
#include "IRubyStrand.h"			// IRubyAttrStrand - where a group ruby's base text begins and ends
#include "ITextAttrBoolean.h"		// kTAMojiRubyBoss - a ruby per character or a group ruby
#include "IScript.h"
#include "IScriptRequestData.h"
#include "IStoryList.h"			// OversetSetPartJs - every story of a document
#include "ITableModel.h"
#include "ITableModelList.h"		// a story's tables, a nested one too
#include "ITableTextContainer.h"	// GetAnchorTextIndex - where a table stands
#include "ITextAdornmentData.h"
#include "ITextAttrListType.h"		// bulleted or numbered - a list paragraph's kind (ReadMarks)
#include "ITextModel.h"
#include "ITextParcelList.h"		// GetIsOverset - a cell's text that does not fit
#include "ITextScriptUtils.h"
#include "ITextStoryThread.h"
#include "ITextStoryThreadDict.h"	// a cell's own text, on the table
#include "ITextUtils.h"				// IsOverset - the story's red plus
#include "IWaxGlyphs.h"
#include "IWaxIterator.h"
#include "IWaxLine.h"
#include "IWaxRenderData.h"
#include "IWaxRun.h"
#include "IWaxRunIterator.h"
#include "IWaxStrand.h"
#include "BNTextAttrID.h"			// kBNListTypeBoss
#include "CJKID.h"					// kRubyAttrStrandBoss, kTAMojiRubyBoss
#include "ConditionalTextID.h"		// kHiddenTextBoss
#include "InCopySharedID.h"			// kDeletedTextBoss, kNoteDataBoss
#include "K2SmartPtr.h"				// K2::scoped_ptr - the wax iterator is the caller's to delete
#include "PersistUtils.h"			// ::GetDataBase, ::GetClass
#include "RangeData.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"			// c_Character
#include "TCID.h"					// kBNTextAdornmentBoss - a bullet or a paragraph number as drawn
#include "TablesID.h"				// kTableModelBoss - a cell is a thread of its table's model
#include "TextChar.h"				// kTextChar_FootnoteMarker, kTextChar_EndnoteMarker
#include "TextIterator.h"
#include "IDThreading.h"			// OversetSetPartJs - main thread only
#include "Utils.h"
#include "WideString.h"

#include "KIDMCPMissingGlyphs.h"
#include "KIDMCPScriptingDefs.h"
#include "KIDMCPWordCount.h"			// IsInAFrame - a story with no frame list is refused (Answer)

#include <algorithm>
#include <cstdio>
#include <set>
#include <vector>

namespace
{
/* Whether the document sets a footnote's - `endnote`: an endnote's - reference number as ruby (Footnote / Endnote Options,
   Position). */
bool NumberSetAsRuby(ITextModel* model, bool endnote)
{
	IDataBase* db = ::GetDataBase(model);
	if (db == nil)
		return false;
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	if (doc == nil)
		return false;
	if (endnote)
	{
		InterfacePtr<IEndnoteSettings> settings(doc->GetDocWorkSpace(), UseDefaultIID());
		return settings != nil && settings->GetMarkerPositioning() == IEndnoteSettings::kPositionRuby;
	}
	InterfacePtr<IFootnoteSettings> settings(doc->GetDocWorkSpace(), UseDefaultIID());
	return settings != nil && settings->GetMarkerPositioning() == IFootnoteSettings::kPositionRuby;
}

/* Whether the character at `at` is a footnote's or an endnote's marker whose number the document sets as ruby: the ruby
   adornment of its run is then the number's (NumberAsRubyMissing), not ruby on text. */
bool IsNumberAsRuby(ITextModel* model, int32 at)
{
	TextIterator character(model, at);
	const UTF32TextChar c = *character;
	return (c == kTextChar_FootnoteMarker || c == kTextChar_EndnoteMarker) && NumberSetAsRuby(model, c == kTextChar_EndnoteMarker);
}

/* The wax hands a run, and the data of its adornments, as const; querying an interface of them writes nothing. */
IPMUnknown* Queryable(const IPMUnknown* object)
{
	return const_cast<IPMUnknown*>(object);
}

/* The offsets, in what `object` covers (its IWaxGlyphs' MapGlyphsToChars), of its glyphs that are its font's notdef - what InDesign
   draws as a pink box - into `at`; empty when every glyph is there. A leaf run holds its glyphs and their font (IWaxGlyphs,
   IWaxRenderData), and so does the data of a ruby, a kenten, a bullet or a paragraph number that adorns it (measured 2026-12-13,
   a probe). */
void NotDefinedIn(IPMUnknown* object, std::vector<int32>& at, std::string* fontName = nil)
{
	at.clear();
	InterfacePtr<IWaxGlyphs> glyphs(object, UseDefaultIID());
	InterfacePtr<IWaxRenderData> render(object, UseDefaultIID());
	InterfacePtr<IPMFont> font(render != nil ? render->QueryFont() : nil);
	if (glyphs == nil || font == nil)
		return;
	const Text::GlyphID notdef = font->GetNotDefinedGlyph();
	for (int32 g = 0; g < glyphs->GetGlyphCount(); ++g)
	{
		if (glyphs->GetGlyphAt(g) != notdef)
			continue;
		int32 charOffset = 0, charCount = 0;
		glyphs->MapGlyphsToChars(g, 1, &charOffset, &charCount);
		at.push_back(charOffset);
	}
	if (fontName != nil && !at.empty())
	{
		PMString name;
		font->AppendFullName(name);
		*fontName = name.GetUTF8String();
	}
}

/* Whether the run that starts at `at` draws a footnote's or an endnote's reference number as ruby with a glyph its font lacks (2026-12-12).
   A reference number set as ruby - the position a Japanese InDesign sets by default - stands in no run: the marker's character
   holds the space glyph in its own, and the number's glyphs are those of that run's ruby adornment, whose data holds them and
   their font. The marker was in no answer with its number drawn as a pink box, and the preflight lists it (as ruby); at the
   other positions - superscript, subscript, normal - the number's glyphs stand in the run itself. Ruby on text is not read:
   it is no character of the text. A RUBY PUT BY HAND ON A MARKER IS RUBY ON TEXT: with the number at superscript and a ruby
   with a kanji on the marker's character, the marker had been answered missing in Minion Pro for the ruby's glyph. So the
   adornment is read only where the document sets that kind of note's number as ruby (NumberSetAsRuby); there it holds what
   is drawn in the number's place, a ruby put by hand included. */
bool NumberAsRubyMissing(ITextModel* model, const IWaxRun* run, int32 at)
{
	int32 count = 0;
	const ClassID* ids = nil;
	const Text::DrawPriority* priorities = nil;
	const ITextAdornmentData** data = nil;
	run->GetAdornments(&count, &ids, &priorities, &data);
	std::vector<int32> notdef;
	for (int32 i = 0; ids != nil && data != nil && i < count; ++i)
	{
		if (data[i] == nil || !(ids[i] == kTextAdornmentRubyBoss))
			continue;
		if (!IsNumberAsRuby(model, at))
			return false;
		NotDefinedIn(Queryable(data[i]), notdef);
		if (!notdef.empty())
			return true;
	}
	return false;
}

/* The characters of a leaf run whose glyph is its font's notdef, by text index, into `missing` - and a reference number set as
   ruby, at its marker (NumberAsRubyMissing). `fonts`, when given, gets the run's font's full name once when it lacks one. */
void ReadGlyphs(ITextModel* model, const IWaxRun* run, int32 runFrom, std::set<int32>& missing, std::vector<std::string>* fonts = nil)
{
	if (NumberAsRubyMissing(model, run, runFrom))
		missing.insert(runFrom);
	std::vector<int32> at;
	std::string font;
	NotDefinedIn(Queryable(run), at, (fonts != nil) ? &font : nil);
	for (size_t k = 0; k < at.size(); ++k)
		missing.insert(runFrom + at[k]);
	if (fonts != nil && !font.empty() && std::find(fonts->begin(), fonts->end(), font) == fonts->end())
		fonts->push_back(font);
}

/* One mark kesMissingMarkGlyphs answers: the text it stands on and its kind. Ordered by where it stands - a paragraph's bullet or
   number before a ruby or a kenten at the same character. */
struct Mark
{
	enum Kind { kBullet, kNumber, kRuby, kKenten };
	int32	fFrom;
	int32	fTo;
	Kind	fKind;
	bool operator<(const Mark& other) const
	{
		if (fFrom != other.fFrom)
			return fFrom < other.fFrom;
		if (fKind != other.fKind)
			return fKind < other.fKind;
		return fTo < other.fTo;
	}
};

/* The base text of the ruby whose adornment stands on the run at `at` (the header's note): a per-character ruby's is that one
   character, a group ruby's its run of the ruby strand - GetRubyRun's count runs from `at` to the run's end, as
   SnpPerformTextAttrRuby and KIDMCPRuby's ScanRubyInto read it. A missing kTAMojiRubyBoss reads as per character, InDesign's
   own default (KIDMCPRuby). */
void RubyBase(ITextModel* model, int32 at, int32& baseFrom, int32& baseTo)
{
	baseFrom = at;
	baseTo = at + 1;
	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	InterfacePtr<const IAttrReport> mojiAttr(scanner != nil ? scanner->QueryAttributeAt(at, at + 1, kTAMojiRubyBoss) : nil);
	InterfacePtr<const ITextAttrBoolean> moji(mojiAttr, UseDefaultIID());
	if (moji == nil || moji->Get() != kFalse)
		return;
	InterfacePtr<IRubyAttrStrand> strand(static_cast<IRubyAttrStrand*>(model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID)));
	int32 length = 0;
	TextIndex begin = at;
	if (strand == nil || !strand->GetRubyRun(at, &length, &begin) || length <= 0)
		return;
	baseFrom = (begin >= 0 && begin <= at) ? begin : at;
	baseTo = at + length;
}

/* The ruby, kenten, bullets and paragraph numbers a leaf run carries as adornments drawn with a missing glyph, into `marks`
   (2026-12-13; the header's note). Each is an adornment of the run it stands on (IWaxRun::GetAdornments - its ClassID and its
   data): ruby on the first run of its base text (RubyBase); kenten on its characters' run, a glyph a character; a bullet or a
   paragraph number on the first run of its paragraph's first line, with no character of its own - its paragraph
   (IComposeScanner::FindSurroundingParagraph) is the answer, bulleted or numbered by the list type there. A reference number
   set as ruby is passed by: kesMissingGlyphs answers it at its marker. */
void ReadMarks(ITextModel* model, const IWaxRun* run, int32 runFrom, std::set<Mark>& marks)
{
	int32 count = 0;
	const ClassID* ids = nil;
	const Text::DrawPriority* priorities = nil;
	const ITextAdornmentData** data = nil;
	run->GetAdornments(&count, &ids, &priorities, &data);
	std::vector<int32> at;
	for (int32 i = 0; ids != nil && data != nil && i < count; ++i)
	{
		const ClassID id = ids[i];
		if (data[i] == nil || !(id == kTextAdornmentRubyBoss || id == kTextAdornmentKentenBoss || id == kBNTextAdornmentBoss))
			continue;
		NotDefinedIn(Queryable(data[i]), at);
		if (at.empty())
			continue;
		if (id == kTextAdornmentRubyBoss)
		{
			if (IsNumberAsRuby(model, runFrom))
				continue;
			int32 baseFrom = 0, baseTo = 0;
			RubyBase(model, runFrom, baseFrom, baseTo);
			marks.insert(Mark{ baseFrom, baseTo, Mark::kRuby });
		}
		else if (id == kTextAdornmentKentenBoss)
		{
			for (size_t k = 0; k < at.size(); ++k)
				marks.insert(Mark{ runFrom + at[k], runFrom + at[k] + 1, Mark::kKenten });
		}
		else
		{
			InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
			if (scanner == nil)
				continue;
			int32 length = 0;
			const TextIndex start = scanner->FindSurroundingParagraph(runFrom, &length);
			InterfacePtr<const IAttrReport> report(scanner->QueryAttributeAt(start, start + 1, kBNListTypeBoss));
			InterfacePtr<const ITextAttrListType> list(report, UseDefaultIID());
			const Mark::Kind kind = (list != nil && list->Get() == ITextAttrListType::kNumberedList) ? Mark::kNumber : Mark::kBullet;
			// A paragraph holds its end mark at least (the story's last, the story's end); a range of none would be no text.
			marks.insert(Mark{ start, start + std::max<int32>(length, 1), kind });
		}
	}
}

/* The wax of every line set in a frame, as StoryToRead left it composed: every glyph that is its run's font's notdef, by the text
   index of its character (`missing` - ReadGlyphs), and every ruby, kenten, bullet and paragraph number drawn with one (`marks` -
   ReadMarks); either may be nil, and so may `fonts` - the full names of the fonts lacking a glyph, each once. Text drawn nowhere - a note's, hidden conditional text, text deleted with Track Changes on - has
   no line set in a frame and is not read. */
void ReadWax(ITextModel* model, std::set<int32>* missing, std::set<Mark>* marks, std::vector<std::string>* fonts = nil)
{
	InterfacePtr<IWaxStrand> strand(static_cast<IWaxStrand*>(model->QueryStrand(kFrameListBoss, IID_IWAXSTRAND)));
	if (strand == nil)
		return;		// never composed: no line holds any of it
	K2::scoped_ptr<IWaxIterator> iter(strand->NewWaxIterator());
	if (iter == nil)
		return;
	int32 offset = 0;
	for (IWaxLine* line = iter->GetFirstWaxLine(0, &offset); line != nil; line = iter->GetNextWaxLine())
	{
		// ONLY A LINE SET IN A FRAME IS READ. An overset line holds no glyphs (measured 2026-11-04: its parcel key invalid - IWaxLine.h:
		//  overset == !ParcelKey.IsValid() - and its run count 0), and the overset text past its first lines can stand as one damaged
		//  line to the story's end, its parcel key valid at times and its runs an older composition's
		//  - glyphs of text that may no longer be there. StoryToRead recomposed the damaged frames; a
		//  damaged line left is one recomposing does not mend. Text that is not set is not judged (the header's note). KIDMCPCaret and
		//  KIDMCPAki skip such a line the same way.
		if (!line->GetParcelKey().IsValid() || line->IsDamaged() || line->GetRunCount() == 0)
			continue;
		// THE LEAF RUNS, NOT THE LINE'S OWN (2026-12-12): warichu and tate-chu-yoko stand in the line as one run with no glyphs of its
		//  own, their text runs under it (a warichu set, its lines, the text runs; a tate-chu-yoko line, the text runs). The line's
		//  own runs had been walked, and a missing glyph composed in either was read nowhere while the preflight lists it.
		//  IWaxLine::QueryWaxRunIterator "only iterates the leaf waxRuns"; a run of its is not reference counted and stands until
		//  the next is asked for (IWaxRunIterator.h). Ruby, kenten, a bullet and a paragraph number are no part of the hierarchy
		//  (IWaxRun::GetOwner): they are the adornments of a leaf run (ReadMarks).
		K2::scoped_ptr<IWaxRunIterator> leaves(line->QueryWaxRunIterator());
		for (IWaxRun* run = (leaves != nil) ? leaves->GetFirstRun() : nil; run != nil; run = leaves->GetNextRun())
		{
			const int32 runFrom = line->TextOrigin(run);
			if (missing != nil)
				ReadGlyphs(model, run, runFrom, *missing, fonts);
			if (marks != nil)
				ReadMarks(model, run, runFrom, *marks);
		}
	}
}

/* Whether the character at `at` stands in text the page does not set - hidden by a condition, deleted with Track Changes on, a
   note's - itself or through the anchor of what holds it, a cell's table or a footnote's reference (KIDMCPIndexNotes' PlaceOf's
   climb, bounded against a model that loops). */
bool IsSetAside(ITextModel* model, TextIndex at)
{
	IDataBase* const db = ::GetDataBase(model);
	for (int32 climb = 0; db != nil && at >= 0 && climb < 16; ++climb)
	{
		InterfacePtr<ITextStoryThread> thread(model->QueryStoryThread(at, nil, nil));
		if (thread == nil)
			return false;
		const ClassID kind = ::GetClass(thread);
		if (kind == kHiddenTextBoss || kind == kDeletedTextBoss || kind == kNoteDataBoss)
			return true;
		const UID dict = thread->GetDictUID();
		const ClassID owner = (dict != kInvalidUID && db->IsValidUID(dict)) ? db->GetClass(dict) : kInvalidClass;
		if (owner == kFootnoteReferenceBoss)
		{
			InterfacePtr<IItemStrand> owned(static_cast<IItemStrand*>(model->QueryStrand(kOwnedItemStrandBoss, IItemStrand::kDefaultIID)));
			at = (owned != nil) ? owned->GetOwnedItemIndex(kFootnoteReferenceBoss, dict) : kInvalidTextIndex;
		}
		else if (owner == kTableModelBoss)
		{
			InterfacePtr<ITableTextContainer> table(db, dict, UseDefaultIID());
			at = (table != nil) ? table->GetAnchorTextIndex() : kInvalidTextIndex;
		}
		else
			return false;
	}
	return false;
}

/* What of a story's text does not fit, in words - empty when all of it is set: overset text past the last frame (the red plus -
   ITextUtils::IsOverset), a table cell's (the red dot: a cell is a thread of its own in the story's text model, the frame
   list's IsOverset does not see it, its own parcel list's GetIsOverset does; only the anchor cell of a merged cell has a
   thread, and a table nested in a cell is in the story's list - KIDMCPPageWatch's ReadOversetCells), or a footnote or other
   content that does not fit where it is placed (ITextParcelList::GetParcelContainsOversetContent - "Tables and Footnotes ... can
   be overset without this TextParcelList itself being overset"). Read after StoryToRead composed the story. A table that
   stands in text the page does not set - hidden by a condition, deleted with Track Changes on - is passed by: its cells are
   drawn nowhere, and a script does not meet them in the story (story.tables leaves the table out while it is hidden - it
   stands in story.hiddenTexts, where its cell still says overflows; measured). */
std::string NotSet(ITextModel* model, IFrameList* frames)
{
	Utils<ITextUtils> textUtils;
	if (frames == nil || !textUtils.Exists())
		return std::string();
	if (textUtils->IsOverset(frames))
		return "this story has overset text";
	InterfacePtr<ITableModelList> tables(model, UseDefaultIID());
	for (int32 t = 0; tables != nil && t < tables->GetModelCount(); ++t)
	{
		InterfacePtr<ITableModel> table(tables->QueryNthModel(t));
		InterfacePtr<ITextStoryThreadDict> dict(table, UseDefaultIID());
		InterfacePtr<ITableTextContainer> container(table, UseDefaultIID());
		if (table == nil || dict == nil || container == nil || IsSetAside(model, container->GetAnchorTextIndex()))
			continue;
		for (ITableModel::const_iterator it(table->begin()), end(table->end()); it != end; ++it)
		{
			const GridAddress at = *it;
			if (!table->IsAnchor(at))
				continue;
			InterfacePtr<ITextStoryThread> thread(dict->QueryThread(table->GetGridID(at)));
			if (thread == nil)
				continue;
			InterfacePtr<ITextParcelList> cellParcels(model->QueryTextParcelList(thread->GetTextStart()));
			if (cellParcels != nil && cellParcels->GetIsOverset())
				return "a table cell of this story has overset text";
		}
	}
	InterfacePtr<ITextParcelList> parcels(model->QueryTextParcelList(0));
	int32 guard = 0;
	for (ParcelKey key = (parcels != nil) ? parcels->GetFirstLogicalParcelKey() : ParcelKey(); key.IsValid() && guard < 10000;
		 key = parcels->GetNextLogicalParcelKey(key), ++guard)
		if (parcels->GetParcelContainsOversetContent(key) != kFalse)
			return "a footnote or other content of this story does not fit where it is placed";
	return std::string();
}

/* The story the property is asked of - a Story is its text model - laid out, composed and with all of its text set; or why it is
   not read, in words naming the property (`name`). A story in no frame - document.xmlStories, XML content not placed yet - is
   refused, as kesWordCount refuses it: an empty array would say none of it is missing, and it is not drawn at all. A story with
   text that does not fit is refused: an answer is the whole story's (NotSet; the header's note). */
ErrorCode StoryToRead(IScript* script, const std::string& name, InterfacePtr<ITextModel>& model, std::string& why)
{
	model.reset(static_cast<ITextModel*>(script->QueryInterface(IID_ITEXTMODEL)));
	if (model == nil)
	{
		why = name + " is read of a story";
		return kFailure;
	}
	if (!KIDMCPWordCount::IsInAFrame(model))
	{
		why = "this text is in no text frame (an XML story not placed yet, for one) - " + name + " reads text that is laid out";
		return kInvalidParameterError;
	}
	// THE WAX IS THE COMPOSER'S LAST ANSWER, NOT THE TEXT NOW: an edit since it composed leaves glyphs of text that is no longer
	//  there.
	// THE COMPOSER IS ASKED WHATEVER THE FRAME LIST SAYS OF ITS DAMAGE (2026-12-12): inside an abortable step (app.kesTrial) a
	//  frame a script has just resized leaves IFrameList::GetFirstDamagedFrameIndex at -1 - and its parcel list's first damaged
	//  parcel invalid - until the composer is asked, and the wax read at once was the composition before the resize: a frame
	//  made large enough inside a trial, and its text still read as not set (after the DOM's overflows, which composes, as
	//  set). Asked with nothing to compose it returns in 1 to 40 microseconds (a story of 130,000 characters).
	InterfacePtr<IFrameList> frames(model->QueryFrameList());
	InterfacePtr<IFrameListComposer> composer(frames, UseDefaultIID());
	if (composer != nil)
		composer->RecomposeThruLastFrame();
	const std::string notSet = NotSet(model, frames);
	if (!notSet.empty())
	{
		why = notSet + " - " + name + " answers for a story whose text is all set (see overflows), so that its answer is the whole story's";
		return kInvalidParameterError;
	}
	return kSuccess;
}
}	// anonymous namespace


ErrorCode KIDMCPMissingGlyphs::Get(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	const ErrorCode refused = StoryToRead(script, "kesMissingGlyphs", model, why);
	if (refused != kSuccess)
		return refused;
	std::set<int32> missing;
	ReadWax(model, &missing, nil);
	ScriptListData list;
	Utils<ITextScriptUtils> textScripts;
	for (std::set<int32>::const_iterator it = missing.begin(); textScripts && it != missing.end(); ++it)
	{
		InterfacePtr<IScript> character(textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(*it, *it + 1),
																	 ScriptID(c_Character)));
		if (character != nil)
			list.push_back(ScriptData(character));
	}
	data->AppendReturnData(script, ScriptID(p_KIDMCPMissingGlyphs), ScriptData(list));
	return kSuccess;
}

ErrorCode KIDMCPMissingGlyphs::GetMarks(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	const ErrorCode refused = StoryToRead(script, "kesMissingMarkGlyphs", model, why);
	if (refused != kSuccess)
		return refused;
	std::set<Mark> marks;
	ReadWax(model, nil, &marks);
	// Each kind's name, and the text object it stands on: the ruby's base text, the kenten's character, the bullet's or the
	// number's paragraph (Mark::Kind's order).
	static const char* const kNames[] = { "bullet", "number", "ruby", "kenten" };
	static const ScriptID kTypes[] = { ScriptID(c_Paragraph), ScriptID(c_Paragraph), ScriptID(c_Text), ScriptID(c_Character) };
	ScriptListData list;
	Utils<ITextScriptUtils> textScripts;
	for (std::set<Mark>::const_iterator it = marks.begin(); textScripts && it != marks.end(); ++it)
	{
		InterfacePtr<IScript> text(textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(it->fFrom, it->fTo), kTypes[it->fKind]));
		if (text == nil)
			continue;
		PMString kind(kNames[it->fKind]);
		kind.SetTranslatable(kFalse);
		ScriptData name;
		name.SetWideString(WideString(kind));
		ScriptListData pair;
		pair.push_back(name);
		pair.push_back(ScriptData(text));
		list.push_back(ScriptData(pair));
	}
	data->AppendReturnData(script, ScriptID(p_KIDMCPMissingMarkGlyphs), ScriptData(list));
	return kSuccess;
}

void KIDMCPMissingGlyphs::InSetText(ITextModel* model, std::vector<int32>& at, std::vector<std::string>& fonts)
{
	at.clear();
	fonts.clear();
	if (model == nil)
		return;
	std::set<int32> missing;
	ReadWax(model, &missing, nil, &fonts);
	at.assign(missing.begin(), missing.end());
}

namespace
{
/** One code point as it stands in a JavaScript string between double quotes: ASCII as it is, the rest as escapes. */
void AppendJsCodePoint(std::string& out, uint32 cp)
{
	char buf[16];
	if (cp == '\\' || cp == '"')
	{
		out += '\\';
		out += static_cast<char>(cp);
		return;
	}
	if (cp >= 0x20 && cp < 0x7F)
	{
		out += static_cast<char>(cp);
		return;
	}
	if (cp >= 0x10000 && cp <= 0x10FFFF)
	{
		const uint32 v = cp - 0x10000;
		::snprintf(buf, sizeof(buf), "\\u%04X\\u%04X", 0xD800 + (v >> 10), 0xDC00 + (v & 0x3FF));
	}
	else
		::snprintf(buf, sizeof(buf), "\\u%04X", (cp < 0xD800 || (cp > 0xDFFF && cp < 0x10000)) ? cp : 0xFFFD);
	out += buf;
}

/** UTF-8 as a JavaScript string's inside. */
std::string JsString(const std::string& utf8)
{
	std::string out;
	size_t i = 0;
	while (i < utf8.size())
	{
		const unsigned char lead = static_cast<unsigned char>(utf8[i]);
		size_t extra = (lead < 0x80) ? 0 : (lead >= 0xF0) ? 3 : (lead >= 0xE0) ? 2 : (lead >= 0xC0) ? 1 : 0;
		uint32 cp = (extra == 0) ? lead : (extra == 1) ? (lead & 0x1F) : (extra == 2) ? (lead & 0x0F) : (lead & 0x07);
		if (i + extra >= utf8.size() + ((extra == 0) ? 1 : 0))
			extra = 0;
		for (size_t k = 1; k <= extra; ++k)
			cp = (cp << 6) | (static_cast<unsigned char>(utf8[i + k]) & 0x3F);
		AppendJsCodePoint(out, (lead >= 0x80 && extra == 0) ? 0xFFFD : cp);
		i += extra + 1;
	}
	return out;
}
}	// anonymous namespace


std::string KIDMCPMissingGlyphs::OversetSetPartJs(IDocument* doc)
{
	if (doc == nil || !IDThreading::IsMainThreadDomain())
		return "{}";
	InterfacePtr<IStoryList> stories(doc, UseDefaultIID());
	Utils<ITextUtils> textUtils;
	if (stories == nil || !textUtils.Exists())
		return "{}";
	PMString docName;
	doc->GetName(docName);
	docName.SetTranslatable(kFalse);
	std::string js = "{doc: \"" + JsString(docName.GetUTF8String()) + "\", stories: {";
	bool first = true;
	const int32 count = stories->GetUserAccessibleStoryCount();
	for (int32 i = 0; i < count; ++i)
	{
		const UIDRef ref = stories->GetNthUserAccessibleStoryUID(i);
		InterfacePtr<ITextModel> model(ref, UseDefaultIID());
		InterfacePtr<IFrameList> frames((model != nil) ? model->QueryFrameList() : nil);
		if (frames == nil || frames->GetFrameCount() == 0)
			continue;
		InterfacePtr<IFrameListComposer> composer(frames, UseDefaultIID());
		if (composer != nil)
			composer->RecomposeThruLastFrame();
		if (!textUtils->IsOverset(frames))
			continue;
		std::vector<int32> at;
		std::vector<std::string> fonts;
		InSetText(model, at, fonts);
		std::string chars;
		std::vector<uint32> met;
		for (size_t k = 0; k < at.size(); ++k)
		{
			TextIterator it(model, at[k]);
			const uint32 value = static_cast<uint32>((*it).GetValue());
			if (std::find(met.begin(), met.end(), value) != met.end())
				continue;
			met.push_back(value);
			if (met.size() <= 12)
				AppendJsCodePoint(chars, (value < 0x20 || value == 0xFEFF) ? ' ' : value);
		}
		if (met.size() > 12)
			chars += "...";
		std::string named;
		for (size_t f = 0; f < fonts.size() && f < 3; ++f)
			named += (f > 0 ? ", " : "") + fonts[f];
		if (fonts.size() > 3)
			named += " and " + std::to_string(fonts.size() - 3) + " more";
		js += std::string(first ? "" : ", ") + "\"" + std::to_string(ref.GetUID().Get()) + "\": [" + std::to_string(at.size()) + ", \""
			  + chars + "\", \"" + JsString(named) + "\"]";
		first = false;
	}
	return js + "}}";
}

// End, KIDMCPMissingGlyphs.cpp.
