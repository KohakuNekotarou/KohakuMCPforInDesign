//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP)
//
//  See KIDMCPRuby.h for what this tool is for and why the safety lives in three places rather
//  than in a check. This file is the SDK side of the line KIDMCPRubyMarkup draws: it walks
//  threads, reads paragraphs and their ruby, compares, and applies. It makes no judgements about
//  the notation - that is the other file's, and it is tested outside InDesign.
//
//  EVERY MESSAGE HERE IS ASCII. Document text passes through as UTF-8 data ([[cpp-japanese-
//   needs-bom]]: a non-ASCII literal that exists in CP932 builds cleanly and garbles at run time).
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IActiveContext.h"
#include "IAttrReport.h"			// what an attribute is applied as
#include "IClassIDData.h"		// which strand PrivateCreateStrandCmd is to make
#include "IComposeScanner.h"		// the way to an attribute's value over a range
#include "IDataBase.h"
#include "IDocument.h"
#include "IGlyphUtils.h"			// GetUnicodeName - "U+2002 EN SPACE" in a refusal (CodePointName)
#include "IRubyStrand.h"		// IRubyAttrStrand - the file is IRubyStrand.h, the class is not
#include "ISession.h"
#include "IStoryList.h"			// GetUserAccessibleStoryCount / GetNthUserAccessibleStoryUID
#include "ITableModel.h"
#include "ITextAttrBoolean.h"	// kTARubyAttrBoss / kTAMojiRubyBoss
#include "ITextAttrClassID.h"	// kTextAttrComposerBoss - which composer sets a paragraph
#include "ITextAttrWideString.h"	// kTARubyStringBoss - the reading itself
#include "ITextModel.h"
#include "ITextModelCmds.h"		// ApplyCmd - one attribute list onto one range
#include "ITextStoryThread.h"
#include "ITextStoryThreadDict.h"
#include "ITextStoryThreadDictHier.h"
#include "IUIDData.h"			// which model PrivateCreateStrandCmd is to make it on

// General includes:
#include "AttributeBossList.h"
#include "CJKID.h"				// kRubyAttrStrandBoss and the three ruby attributes
#include "CmdUtils.h"
#include "ErrorUtils.h"			// PMSetGlobalErrorCode - a refused command must not leave the next paragraph's commands under its error
#include "ICommandSequence.h"	// SetName - an unnamed sequence takes its first command's name
#include "CreateObject.h"		// CreateObject2 - how an attribute boss is made
#include "TableTypes.h"			// GridAddress, RowRange, ColRange
#include "TextChar.h"			// kTextChar_CR / kTextChar_Table / kTextChar_TableContinued
#include "TextID.h"				// kCharAttrStrandBoss, kPrivateCreateStrandCmdBoss
#include "TextAttrID.h"			// kTextAttrComposerBoss
#include "TCID.h"				// kJParagraphComposerBoss / kJSingleComposerBoss - the composers that draw ruby
#include "TextIterator.h"
#include "UIDRef.h"
#include "WideString.h"

#include <algorithm>
#include <cstdio>			// sprintf - a story's id is its UID in hex
#include <cstdlib>		// atoi - the paragraph range
#include <sstream>
#include <string>
#include <vector>

// Project includes:
#include "KIDMCPRuby.h"
#include "KIDMCPRubyMarkup.h"

using KIDMCPRubyMarkup::Run;
using KIDMCPRubyMarkup::Numbered;

namespace
{

//----------------------------------------------------------------------------------------
//  Text encoding
//----------------------------------------------------------------------------------------

/* AppendUtf8
   One code point onto a UTF-8 string.
   ONE CODE POINT PER CHARACTER, the way InDesign counts text positions (a surrogate pair is one
   TextIndex). KIDMCPTextRead states the same rule for the same reason.
*/
void AppendUtf8(std::string& out, int32 cp)
{
	if (cp < 0x80)
	{
		out += static_cast<char>(cp);
	}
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

/* AppendWide
   A WideString onto a UTF-8 string. CharCount(), not the deprecated Length().
*/
void AppendWide(std::string& out, const WideString& w)
{
	for (int32 k = 0; k < w.CharCount(); ++k)
		AppendUtf8(out, (int32)w.GetChar(k).GetValue());
}

/* FromUtf8
   The other direction, for a reading on its way into the document.
   A MALFORMED BYTE IS SKIPPED, NOT GUESSED AT. The text arrives from an MCP client as JSON, so
    it is well-formed UTF-8 in practice; a stray byte must not turn into a character that then
    fails the comparison for a reason nobody can see.
*/
WideString FromUtf8(const std::string& utf8)
{
	WideString w;
	size_t i = 0;
	while (i < utf8.size())
	{
		const unsigned char c = (unsigned char)utf8[i];
		int32 cp = 0;
		int    n = 0;

		if (c < 0x80)					{ cp = c;			n = 1; }
		else if ((c & 0xE0) == 0xC0)	{ cp = c & 0x1F;	n = 2; }
		else if ((c & 0xF0) == 0xE0)	{ cp = c & 0x0F;	n = 3; }
		else if ((c & 0xF8) == 0xF0)	{ cp = c & 0x07;	n = 4; }
		else							{ ++i; continue; }

		if (i + (size_t)n > utf8.size())
			break;
		for (int k = 1; k < n; ++k)
			cp = (cp << 6) | ((unsigned char)utf8[i + k] & 0x3F);

		w.Append(UTF32TextChar(cp));
		i += n;
	}
	return w;
}

/* Readable
   What to put in the text for one character of the story.

   A STORY IS NOT ONLY LETTERS, and the invisible ones hold positions. They are replaced ONE FOR
   ONE rather than dropped, so that every count stays exact and no control character travels as
   JSON. Same table as KIDMCPTextRead, deliberately: the two must agree about what a paragraph
   says, or a comparison here would refuse text the story diff had just quoted.
*/
int32 Readable(int32 cp)
{
	if (cp == kTextChar_Tab)
		return cp;

	// THE INVISIBLE CHARACTERS A READER ACTUALLY MEETS GET A NAME EACH. Rendering all of them as
	// "?" hides the one thing worth knowing - WHICH invisible character stands here. Measured
	// 2026-09-03: a footnote marker came back as "?" in a listing, and telling it apart from a
	// stray control character took a second tool and a question.
	// ONE CHARACTER EACH, because each stands for exactly one position. A two-character stand-in
	//  would move every position after it.
	if (cp == kTextChar_Table)
		return '#';		// a table stands here
	if (cp == kTextChar_FootnoteMarker)
		return '*';		// a footnote hangs here - the printer's own mark for one
	if (cp == kTextChar_EndnoteMarker)
		return '+';		// an endnote: the same idea, one step further on

	if (cp < 0x20 || cp == 0x7F)
		return '?';
	return cp;
}

/* NotBodyTextName
   What InDesign is using this character FOR when it is not text at all - and nil when it is
   ordinary text that ruby may sit on.

   WHY RUBY HAS TO REFUSE THESE, THOUGH INDESIGN DOES NOT. Measured 2026-09-03: ruby put on
   a TABLE ANCHOR (kTextChar_Table) was accepted, reported as applied, and DREW NOTHING - the
   page did not change by a single pixel, and the reading stayed in the document where no reader
   can ever find it. On an ANCHORED OBJECT (U+FFFC) it was accepted and drawn, which is worse in
   a different way: furigana over a picture is a typing mistake with a result.
   => THE TOOL ALREADY REFUSES RARER MISTAKES than this (an empty <rt>, a two-character mono
     segment). Letting this one through was the imbalance, not the refusal.

   SOME CODE POINTS CARRY MORE THAN ONE MEANING, so the name given here is what the character
    can be, not what it certainly is: 0x18 is the page number, auto text AND a text variable.
    Naming all three is honest; picking one would not be.
   kTextChar_AutoText, kTextChar_Inline and kTextChar_StyleGroupPathSeparator are DELIBERATELY
    absent: each shares its value with an entry that is here, and a duplicate case would not
    compile. Adding one means finding out which of the two names it collides with.
*/
const char* NotBodyTextName(int32 cp)
{
	switch (cp)
	{
		case kTextChar_FootnoteMarker:				return "a footnote marker";
		case kTextChar_EndnoteMarker:				return "an endnote marker";
		case kTextChar_Table:						return "a table";
		// kTextChar_TableContinued (0x17) IS DELIBERATELY ABSENT, AND IT WAS HERE UNTIL THE CODE
		//  WAS READ BACK (2026-09-04). It cannot arrive: ReadParas skips that character outright,
		//  because the scripting DOM does not count it either - so fRaw never holds one and the
		//  case was a branch nothing could reach. Left in, it read as a promise ("a table's
		//  continuation is refused too") that no measurement stood behind.
		case kTextChar_PageNumber:					return "a page number, auto text or a text variable";
		case kTextChar_SectionName:					return "a section name";
		case kTextChar_ColumnBreak:					return "a column break";
		case kTextChar_PageBreak:					return "a page break";
		case kTextChar_FrameBoxBreak:				return "a frame break";
		case kTextChar_OddPageBreak:				return "an odd page break";
		case kTextChar_EvenPageBreak:				return "an even page break";
		case kTextChar_IndexMarker:					return "an index marker";
		case kTextChar_ZeroSpaceNoBreak:			return "a note anchor";
		case kTextChar_ObjectReplacementCharacter:	return "an anchored object";
		default:									break;
	}
	return nil;
}

/* NotBodyTextHarm
   What actually happens when ruby is put on one of these, in one sentence.

   THE TWO MEASURED OUTCOMES ARE OPPOSITE, which is why one sentence cannot cover both: over
   a table the ruby is INVISIBLE and permanent, over an anchored object it is DRAWN. The first
   version of this refusal recited both every time, so half of every message was about the case
   that had not happened - and it was repeated once per refused paragraph.
   ANYTHING ELSE GETS NO PROMISE. Only these two were measured (2026-09-03); a footnote marker
    is known to carry ruby attributes of its own, and the rest were never tried. Saying "nothing
    is drawn" about them would be inventing a measurement.
*/
const char* NotBodyTextHarm(int32 cp)
{
	if (cp == kTextChar_ObjectReplacementCharacter)
		return "InDesign does draw it there: furigana over a picture (measured).";
	if (cp == kTextChar_Table)		// not TableContinued - see NotBodyTextName: it cannot arrive
		return "InDesign draws NOTHING there, so the reading stays in the document where no reader "
			   "can ever find it (measured).";
	return "InDesign accepts ruby there; what it then does with it is not what anybody asked for.";
}

/* CodePointName
   A code point written the way a person can look it up: "U+0016", and its Unicode name after it when
   InDesign has one - "U+2002 EN SPACE" (2026-09-29, proposal H: the number alone still had to be
   looked up before the caller knew what to send instead). IGlyphUtils::GetUnicodeName is on kUtilsBoss,
   so the model half may ask it; a character with no name answers an empty string and only the number
   is printed.
*/
std::string CodePointName(int32 cp)
{
	static const char* const kHexDigits = "0123456789ABCDEF";

	std::string out("U+");
	const int digits = (cp > 0xFFFF) ? 6 : 4;
	for (int shift = (digits - 1) * 4; shift >= 0; shift -= 4)
		out += kHexDigits[(cp >> shift) & 0xF];

	Utils<IGlyphUtils> glyphUtils;
	if (glyphUtils && cp >= 0)
	{
		const PMString name(glyphUtils->GetUnicodeName(UTF32TextChar(static_cast<uint32>(cp))));
		if (!name.IsEmpty())
		{
			out += " ";
			out += name.GetUTF8String();
		}
	}
	return out;
}

/* CodePointAtChar
   The code point of character number charIndex in a UTF-8 string, or -1 when the string holds
   fewer characters than that (so a caller may ask about a position past the end of either side).

   WHY A REFUSAL NEEDS THIS. Measured 2026-09-03: a paragraph holding an EN SPACE (U+2002)
   was refused when the caller sent an ordinary space, and the message printed the document's
   text and the caller's - two lines that were IDENTICAL ON SCREEN. The refusal was right and
   unreadable, which is the same as being wrong: nothing in it said what to change.
   => WHEN TWO TEXTS LOOK ALIKE, THE ANSWER IS THE CODE POINT, not a longer quotation.
*/
int32 CodePointAtChar(const std::string& utf8, int charIndex)
{
	int seen = 0;
	for (size_t i = 0; i < utf8.size(); )
	{
		const unsigned char lead = (unsigned char)utf8[i];

		int len = 1;
		int32 cp = lead;
		if ((lead & 0x80) == 0)				{ len = 1; cp = lead; }
		else if ((lead & 0xE0) == 0xC0)		{ len = 2; cp = lead & 0x1F; }
		else if ((lead & 0xF0) == 0xE0)		{ len = 3; cp = lead & 0x0F; }
		else if ((lead & 0xF8) == 0xF0)		{ len = 4; cp = lead & 0x07; }
		else								{ ++i; continue; }	// a stray continuation byte

		if (i + (size_t)len > utf8.size())
			return -1;										// truncated - there is no character here
		for (int k = 1; k < len; ++k)
			cp = (cp << 6) | ((unsigned char)utf8[i + k] & 0x3F);

		if (seen == charIndex)
			return cp;
		++seen;
		i += (size_t)len;
	}
	return -1;
}

std::string Num(int n)
{
	std::ostringstream s;
	s << n;
	return s.str();
}

/* HasVisible
   Whether a reading holds anything a person could see.

   A RUBY RUN CAN CARRY A CONTROL CHARACTER AS ITS READING, AND THAT BROKE THE ROUND TRIP.
   Measured 2026-09-03 on a document nobody had hand-edited: inserting a footnote leaves
   RubyFlag="1" on the marker with RubyString="<?AID 0004?>" - InDesign's own spelling for a
   control character - inherited from the text beside it. Nothing is drawn, so a photograph of
   the page can never show it; text_attributes states it outright.
   What it cost: the reading was not empty, so it became a run, and the notation came back with
   an empty <rt></rt> - which the parser then REFUSES. Reading a paragraph and sending it
   straight back was rejected, on a document that had not been touched.
   => AN INVISIBLE READING IS NOT A READING. The SDK's own rule is that an empty RubyString means
     no ruby (IRubyStyle.h:108); this is the same rule applied to what is empty on the page.
*/
bool HasVisible(const std::string& utf8)
{
	for (size_t i = 0; i < utf8.size(); ++i)
	{
		const unsigned char c = (unsigned char)utf8[i];
		if (c >= 0x20 && c != 0x7F)
			return true;
	}
	return false;
}


//----------------------------------------------------------------------------------------
//  The document, and its stories
//----------------------------------------------------------------------------------------

/* FrontDocument
   THE ACTIVE ONE, ASKED THROUGH IActiveContext. GetNthDoc(0) is the first document in the list
    and has nothing to do with which one is in front; KIDMCP has already answered about the wrong
    document by confusing the two.
*/
IDocument* FrontDocument(std::string& why)
{
	ISession* const       session = GetExecutionContextSession();
	IActiveContext* const active  = (session != nil) ? session->GetActiveContext() : nil;
	IDocument* const      doc     = (active != nil) ? active->GetContextDocument() : nil;

	if (doc == nil)
		why = "no document is active, so there is no text to put ruby on. Open one, or click "
			  "into the document you mean - with several open, this works on the ACTIVE one.";

	return doc;
}

/* ChosenDocument
   The document the caller asked for, or the active one when they did not ask.

   WHY NAMING ONE MATTERS HERE. Reading the ruby of an OLD version beside a new one meant
   switching app.activeDocument, and switching has consequences of its own: another plug-in decides its
   comparison Target from the active document, so moving it moves what is being compared. The
   caller wanted to read a second document, not to change which one is in front - measured
   2026-09-03, where that switch was the thing that got in the way.

   THE RESOLVER IS SHARED WITH capture AND twodoc (KIDMCPSnapshot::ChooseDocument), so "1", "old"
   and "old.indd" mean the same thing in every tool that takes a document. A second spelling of
   "which document" would be a second set of rules to keep in step.

   THE EMPTY CASE STILL GOES THROUGH FrontDocument, for its message rather than its answer: it
    can say "there is no text to put ruby on", where a shared resolver can only say that nothing
    is open.
*/
IDocument* ChosenDocument(const std::string& wanted, std::string& why)
{
	if (wanted.empty())
		return FrontDocument(why);

	why = "a document is chosen by name only in the MCP edition's ruby tool";
	return nil;
}

/* QueryStoryList
   FETCHED FROM THE DATABASE ROOT, which is where it lives - the same way KIDMCPTextAttr and
    another plug-in's scans take it.
*/
IStoryList* QueryStoryList(IDocument* doc)
{
	IDataBase* const db = ::GetDataBase(doc);
	if (db == nil)
		return nil;

	InterfacePtr<IStoryList> list(db, db->GetRootUID(), UseDefaultIID());
	if (list == nil)
		return nil;

	list->AddRef();
	return list;
}

/* StoryIdOf / UidOfStoryId
   A story's id is "u" followed by its UID in hex - the snippet's own spelling, which the command
   watcher and the story diff already use. => one name for one story
   across every instrument.
*/
std::string StoryIdOf(const UID& uid)
{
	char buf[32];
	::sprintf(buf, "u%x", uid.Get());
	return std::string(buf);
}


//----------------------------------------------------------------------------------------
//  Threads: the body, every table cell, every footnote
//----------------------------------------------------------------------------------------

/** Where one cell's thread begins, and which cell it is. */
struct CellPlace
{
	TextIndex	fStart;
	int32		fTable;
	int32		fRow;
	int32		fCol;

	CellPlace() : fStart(0), fTable(0), fRow(0), fCol(0) {}
};

struct TableAt
{
	UID			fDictUID;
	TextIndex	fBlockStart;
};

bool EarlierBlock(const TableAt& a, const TableAt& b)
{
	return a.fBlockStart < b.fBlockStart;
}

bool CellEarlier(const CellPlace& a, const CellPlace& b)
{
	return a.fStart < b.fStart;
}

/* BuildCellIndex
   Where every cell of every table of this story starts.

   THE SHAPE IS SnpIterTableUseDictHier's, the one Adobe calls recommended, by way of
    another plug-in's source which has been running it. A dictionary IS a table exactly when an
    ITableModel can be got from it; the story's own dictionary is the one that cannot.

   MERGED CELLS ARE VISITED ONCE - IsAnchor says which address owns the thread. Walking the
    covered addresses would ask QueryThread for a cell that is not there.
   THE ORDER IS THE THREAD BLOCK'S, NOT THE ANCHOR'S. A nested table's anchor sits inside its
    parent's cells, past the whole body, so sorting by anchor puts it after a second top-level
    table that was written before it (ITextStoryThreadDict::GetThreadBlockTextRange states the
    rule; another plug-in learned it the hard way).
*/
bool BuildCellIndex(ITextModel* model, std::vector<CellPlace>& out)
{
	out.clear();

	InterfacePtr<ITextStoryThreadDictHier> hier(model, UseDefaultIID());
	if (hier == nil)
		return true;			// no hierarchy at all - a story with nothing but a body

	IDataBase* const db = ::GetDataBase(hier);
	if (db == nil)
		return false;

	std::vector<TableAt> tables;
	for (UID next = ::GetUIDRef(hier).GetUID(); next != kInvalidUID; next = hier->NextUID(next))
	{
		InterfacePtr<ITextStoryThreadDict> dict(db, next, UseDefaultIID());
		if (dict == nil)
			return false;

		InterfacePtr<ITableModel> table(dict, UseDefaultIID());
		if (table == nil)
			continue;			// the story's own dictionary

		TableAt at;
		at.fDictUID   = next;
		at.fBlockStart = dict->GetThreadBlockTextRange().Start(nil);
		tables.push_back(at);
	}

	std::sort(tables.begin(), tables.end(), EarlierBlock);

	for (size_t t = 0; t < tables.size(); ++t)
	{
		InterfacePtr<ITextStoryThreadDict> dict(db, tables[t].fDictUID, UseDefaultIID());
		InterfacePtr<ITableModel> table(dict, UseDefaultIID());
		if (dict == nil || table == nil)
			return false;

		// GridAddress is (row, column); RowRange/ColRange carry start and count.
		const RowRange rows = table->GetTotalRows();
		const ColRange cols = table->GetTotalCols();

		for (int32 r = rows.start; r < rows.start + rows.count; ++r)
		{
			for (int32 c = cols.start; c < cols.start + cols.count; ++c)
			{
				const GridAddress addr(r, c);
				if (!table->IsValid(addr) || !table->IsAnchor(addr))
					continue;

				InterfacePtr<ITextStoryThread> thread(dict->QueryThread(table->GetGridID(addr)));
				if (thread == nil)
					continue;

				CellPlace place;
				place.fStart = thread->GetTextStart(nil);
				place.fTable = (int32)t;
				place.fRow   = r;
				place.fCol   = c;
				out.push_back(place);
			}
		}
	}

	std::sort(out.begin(), out.end(), CellEarlier);
	return true;
}

/** One thread of a story, named the way a caller will name it back. */
struct ThreadPlace
{
	std::string	fId;		///< "u100" / "u100/t0r1c2" / "u100/fn0"
	std::string	fKind;		///< "body" / "cell r1c2 of table 0" / "footnote 0"
	TextIndex	fStart;
	int32		fSpan;

	ThreadPlace() : fStart(0), fSpan(0) {}
};

/* WalkThreads
   Every thread of one story, in TextIndex order.

   ONE LOOP FOR THE BODY, THE CELLS AND THE FOOTNOTES. QueryStoryThread hands back the thread
   containing a position together with where it starts and how long it is; stepping by
   `position + span` walks them all. The shape is SnpInspectTextModel::InspectStoryThreads', by
   way of another plug-in's source.

   THE FOOTNOTE TEST IS "NEITHER BODY NOR CELL", and it is worth saying plainly, as another plug-in does:
    a shape this walk has never met would be counted as a footnote here. The body is the thread
    that starts at zero; every other thread of a story hangs off something standing in it.
*/
bool WalkThreads(ITextModel* model, const std::string& storyId, std::vector<ThreadPlace>& out)
{
	out.clear();

	std::vector<CellPlace> cells;
	if (!BuildCellIndex(model, cells))
		return false;

	const TextIndex total = model->TotalLength();
	size_t nextCell   = 0;
	int32  nextFootnote = 0;

	TextIndex position = 0;
	while (position < total)
	{
		int32 span = 0;
		InterfacePtr<const ITextStoryThread> thread(
			model->QueryStoryThread(position, &position, &span));
		if (thread == nil || span <= 0)
			break;

		ThreadPlace place;
		place.fStart = position;
		place.fSpan  = span;

		while (nextCell < cells.size() && cells[nextCell].fStart < position)
			++nextCell;

		if (position == 0)
		{
			place.fId   = storyId;
			place.fKind = "body";
		}
		else if (nextCell < cells.size() && cells[nextCell].fStart == position)
		{
			const CellPlace& c = cells[nextCell];
			place.fId = storyId + "/t" + Num(c.fTable) + "r" + Num(c.fRow) + "c" + Num(c.fCol);
			place.fKind = "cell r" + Num(c.fRow) + "c" + Num(c.fCol)
						+ " of table " + Num(c.fTable);
			++nextCell;
		}
		else
		{
			place.fId   = storyId + "/fn" + Num(nextFootnote);
			place.fKind = "footnote " + Num(nextFootnote);
			++nextFootnote;
		}

		out.push_back(place);
		position += span;
	}

	return true;
}


//----------------------------------------------------------------------------------------
//  Paragraphs, and the ruby on them
//----------------------------------------------------------------------------------------

/** One paragraph of a thread, with the map back to the model that applying needs. */
struct ParaPlace
{
	int						fIndex;		///< its number within the thread
	std::string				fText;		///< UTF-8, DOM-visible characters, no trailing break
	std::vector<TextIndex>	fCharAt;	///< fCharAt[k] = the TextIndex of DOM character k
	std::vector<int32>		fRaw;		///< fRaw[k] = the code point of DOM character k, BEFORE
										///< Readable replaced it. @warning fText cannot answer
										///< for it: Readable maps a table anchor to '#' and every
										///< other control character to '?', so by the time text
										///< exists the story's own characters are indistinguish-
										///< able from a caller who typed '#'. This is what
										///< NotBodyTextName is asked about.

	ParaPlace() : fIndex(0) {}
};

/* ReadParas
   Every paragraph of one thread, with each DOM character's TextIndex recorded as it is read.

   TWO COUNTS ARE KEPT, AND CONFUSING THEM WAS KIDMCPTextRead'S FIRST BUG. A table writes
   kTextChar_Table into the model AND one kTextChar_TableContinued per row after the first, while
   the scripting DOM shows only the anchor. fCharAt IS the map between them: it is built by the
   walk rather than computed, so there is no second counting to get wrong.
*/
void ReadParas(ITextModel* model, const ThreadPlace& th, std::vector<ParaPlace>& out)
{
	out.clear();

	const TextIndex end = th.fStart + th.fSpan;

	ParaPlace para;
	para.fIndex = 0;

	TextIterator iter(model, th.fStart);
	for (TextIndex i = th.fStart; i < end; ++i, ++iter)
	{
		const int32 cp = (int32)((*iter).GetValue());

		// THE ONE CHARACTER THE DOM DOES NOT COUNT. Neither written nor counted - it must not
		// take a place in fCharAt, or every position after it would name the wrong character.
		if (cp == kTextChar_TableContinued)
			continue;

		if (cp == kTextChar_CR)
		{
			out.push_back(para);
			para = ParaPlace();
			para.fIndex = (int)out.size();
			continue;
		}

		AppendUtf8(para.fText, Readable(cp));
		para.fCharAt.push_back(i);
		para.fRaw.push_back(cp);	// kept alongside, never recomputed - see ParaPlace::fRaw
	}

	// The last paragraph of a thread ends at the thread's end rather than at a CR - except that
	// a well-formed thread ends WITH one, so this catches only the malformed case and the
	// remainder after the final break.
	if (!para.fText.empty() || out.empty())
		out.push_back(para);
}

/* AppendTypeWarnings
   Where the MARKUP CANNOT SAY WHAT THE DOCUMENT KNOWS, say it in words beside the line.

   WHY THIS EXISTS (2026-09-08, found while testing another plug-in through this tool). The
   markup decides mono against group by its SHAPE - one <rt> over several characters is group, one
   per character is mono - and that is deliberate: there is no type to pass and none to get wrong
   (this file's own contract, and the tool's description). **But the shape has fewer states than
   the document does.** InDesign will happily hold ONE reading over TWO characters and mark it
   MONO, and that comes back as `<ruby>XY<rt>kohaku</rt></ruby>` (two kanji, one reading) - which reads as group and is
   indistinguishable from real group ruby. A reader who trusts the markup is told the opposite of
   what the document says, and cannot find out.

   **IT IS PRINTED OUTSIDE THE LINE, NEVER INSIDE IT.** The lines are meant to be edited and sent
    back as `apply`; a note inside one would have to be stripped by the caller, and a caller who
    forgot would have their paragraph refused for not matching the text.

   IT DOES NOT TRY TO FIX ANYTHING. Sending the line back WILL make that ruby group - that is
   what the markup means - so the note says so plainly rather than pretending the round trip is
   lossless.
   ONE CASE ONLY. A one-character run cannot disagree (fGroup means nothing there, as this file's
    header says), and a mono run written as several <rt> pairs is exactly what the markup says. The
    disagreement is a WIDE run that the document calls mono.
*/
void AppendTypeWarnings(int para, const std::vector<Run>& runs, std::ostringstream& body)
{
	for (size_t i = 0; i < runs.size(); ++i)
	{
		if (runs[i].fLen <= 1 || runs[i].fGroup)
			continue;

		// THE SPELLING A READER CAN ACT ON, not just the word (2026-09-08: is MONO enough,
		//   or should it be the way IDML writes it?). Whoever reads this note is
		//   about to write a script, and RubyTypes.PER_CHARACTER_RUBY is what that script has to
		//   say - so the note carries it verbatim. The short word stays in front of it because it
		//   is what the typesetter's panels call the thing.
		body << "    [!] the ruby at character " << runs[i].fAt << " (" << runs[i].fLen
			 << " characters) is MONO in the document (RubyTypes.PER_CHARACTER_RUBY, written as"
				" RubyType=\"PerCharacterRuby\" in IDML), but one reading over several characters"
				" reads as GROUP in the markup above - the notation has no way to write it."
				" Sending this line back as apply would make it group"
				" (RubyTypes.GROUP_RUBY).\n";
	}
}

/* ScanRubyInto
   The ruby of one paragraph, in that paragraph's own character positions.

   ASKED OVER THE WHOLE RUN, not at one character. An attribute is answered for a range, and a
    range of one would answer for one base character of a group ruby - which is how two characters
    sharing one reading turn into two runs saying it twice (KIDMCPTextRead states the same).
*/
void ScanRubyInto(ITextModel* model, const ParaPlace& para, std::vector<Run>& out)
{
	out.clear();

	if (para.fCharAt.empty())
		return;

	InterfacePtr<IRubyAttrStrand> strand(
		(IRubyAttrStrand*)model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID));
	if (strand == nil)
		return;			// no ruby strand means no ruby anywhere in this story

	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	if (scanner == nil)
		return;

	int k = 0;
	while (k < (int)para.fCharAt.size())
	{
		const TextIndex at = para.fCharAt[k];

		int32     len      = 0;
		TextIndex runBegin = at;
		const bool16 on = strand->GetRubyRun(at, &len, &runBegin);
		if (len <= 0)
			break;

		if (on)
		{
			const TextIndex runEnd = at + len;

			InterfacePtr<const IAttrReport> readingAttr(
				scanner->QueryAttributeAt(at, runEnd, kTARubyStringBoss));
			InterfacePtr<ITextAttrWideString> reading(readingAttr, UseDefaultIID());

			std::string utf8;
			if (reading != nil)
				AppendWide(utf8, reading->Get());

			// NOT "is it empty" - "can it be seen". See HasVisible: a footnote marker inherits
			//  RubyFlag with a control character as its reading, and calling that a run put an
			//  unparseable <rt></rt> into the notation.
			if (HasVisible(utf8))
			{
				// WHERE THE RUN ACTUALLY BEGINS IS ANSWERED, NOT ASSUMED. GetRubyRun hands
				// back runBegin precisely because the run can have started BEFORE the position
				// asked about; KIDMCPTextRead's ScanRuby uses it for the same reason. Taking `at` as
				// the start would report a group ruby as beginning where the walk happened to
				// look, which is a reading that moves depending on where the paragraph was cut.
				int first = k;
				if (runBegin >= 0 && runBegin < at)
				{
					while (first > 0 && para.fCharAt[first - 1] >= runBegin)
						--first;
				}

				// How many of THIS paragraph's characters the run covers.
				int last = k;
				while (last + 1 < (int)para.fCharAt.size() && para.fCharAt[last + 1] < runEnd)
					++last;

				// MONO OR GROUP IS READ, NOT INFERRED. kTAMojiRubyBoss is kTrue for mono
				// (SnpRubyDataSettings::fMojiRuby). ITS ABSENCE MEANS MONO - InDesign's own
				// default - so a missing attribute must not read as group.
				InterfacePtr<const IAttrReport> mojiAttr(
					scanner->QueryAttributeAt(at, runEnd, kTAMojiRubyBoss));
				InterfacePtr<ITextAttrBoolean> moji(mojiAttr, UseDefaultIID());
				const bool group = (moji != nil) && (moji->Get() == kFalse);

				// NEVER BACK INTO A RUN ALREADY REPORTED. first can only reach behind k when the
				//  strand's run began earlier than the walk did; if something is already recorded
				//  there, the earlier record owns those characters and this one starts after it.
				if (!out.empty() && first < out.back().fAt + out.back().fLen)
					first = out.back().fAt + out.back().fLen;
				if (first > k)
					first = k;

				out.push_back(Run(first, last - first + 1, utf8, group));
				k = last + 1;
				continue;
			}
		}

		// Step past this run, in paragraph characters.
		const TextIndex runEnd = at + len;
		int next = k;
		while (next < (int)para.fCharAt.size() && para.fCharAt[next] < runEnd)
			++next;
		k = (next > k) ? next : k + 1;
	}
}


//----------------------------------------------------------------------------------------
//  Applying
//----------------------------------------------------------------------------------------

/* CreateRubyStrandIfNeeded
   REQUIRED BEFORE THE FIRST RUBY OF A STORY. The official snippet says of skipping it:
    "Resulting ruby composition will be unstable!"

   kPrivateCreateStrandCmdBoss IS CLEARED FOR EXCHANGE (2026-09-03). It is declared in
    source/public/interfaces/text/TextID.h:264, carries no internal marking, is not mentioned by
    the guide, and codesnippets uses it - a clearly safer footing than IDataBase::Clone(), which
    the guide names outright as internal. The question was raised while writing this function and
    answered the same day; it stays isolated here anyway, because a call whose licence rests on a
    judgement is worth being able to find.
   IT IS ONLY REACHED WHEN THE STORY HAS NO RUBY AT ALL; a story that has any answers from
    QueryStrand and returns before this.
*/
ErrorCode CreateRubyStrandIfNeeded(ITextModel* model)
{
	InterfacePtr<IRubyAttrStrand> existing(
		(IRubyAttrStrand*)model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID));
	if (existing != nil)
		return kSuccess;

	InterfacePtr<ICommand> cmd(CmdUtils::CreateCommand(kPrivateCreateStrandCmdBoss));
	if (cmd == nil)
		return kFailure;

	InterfacePtr<IUIDData> modelData(cmd, UseDefaultIID());
	if (modelData == nil)
		return kFailure;
	modelData->Set(model);

	InterfacePtr<IClassIDData> strandData(cmd, UseDefaultIID());
	if (strandData == nil)
		return kFailure;
	strandData->Set(kRubyAttrStrandBoss);

	return CmdUtils::ProcessCommand(cmd);
}

/* ApplyOneRun
   Puts one reading onto one range.

   THREE ATTRIBUTES, NOT THIRTY. SnpPerformTextAttrRuby::ApplyRuby writes all thirty because
   it is a demonstration of them; this writes only what a reading IS. The other twenty-seven -
   font, size, position, colour, overhang - are the LOOK of the ruby, which the person has set and
   which putting a reading on must not overwrite. (The look is left out of
   this tool's remit entirely.)

   kTAMojiRubyBoss IS SKIPPED FOR A ONE-CHARACTER RUN. Over one parent character mono and group
   compose identically, so the notation cannot tell them apart - but the attribute still differs
   and the story diff reports a difference in it. Writing it would make reading a document and
   writing it straight back report a change nobody made. See KIDMCPRubyMarkup.h.

   @param setMoji false leaves the document's own value alone.
*/
ErrorCode ApplyOneRun(ITextModel* model, TextIndex at, int32 len,
					  const std::string& readingUtf8, bool setMoji, bool group)
{
	boost::shared_ptr<AttributeBossList> attrs(new AttributeBossList);
	if (attrs.get() == nil)
		return kFailure;

	{
		InterfacePtr<ITextAttrBoolean> on(
			::CreateObject2<ITextAttrBoolean>(kTARubyAttrBoss));
		if (on == nil)
			return kFailure;
		on->Set(readingUtf8.empty() ? kFalse : kTrue);
		InterfacePtr<IAttrReport> report(on, UseDefaultIID());
		attrs->ApplyAttribute(report);
	}
	{
		InterfacePtr<ITextAttrWideString> reading(
			::CreateObject2<ITextAttrWideString>(kTARubyStringBoss));
		if (reading == nil)
			return kFailure;
		reading->Set(FromUtf8(readingUtf8));
		InterfacePtr<IAttrReport> report(reading, UseDefaultIID());
		attrs->ApplyAttribute(report);
	}
	if (setMoji)
	{
		InterfacePtr<ITextAttrBoolean> moji(
			::CreateObject2<ITextAttrBoolean>(kTAMojiRubyBoss));
		if (moji == nil)
			return kFailure;
		moji->Set(group ? kFalse : kTrue);		// kTrue IS MONO
		InterfacePtr<IAttrReport> report(moji, UseDefaultIID());
		attrs->ApplyAttribute(report);
	}

	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	if (cmds == nil)
		return kFailure;

	RangeData range(at, at + len);
	InterfacePtr<ICommand> apply(cmds->ApplyCmd(range, attrs, kCharAttrStrandBoss));
	if (apply == nil)
		return kFailure;

	return CmdUtils::ProcessCommand(apply);
}

/* ClearRubyOn
   Takes ruby off a range by REMOVING the attributes, not by writing empty ones.

   THE DIFFERENCE IS WHAT IS LEFT BEHIND. Applying an empty reading leaves the attributes
   sitting on the range as overrides - "this text overrides ruby, to nothing" - which the snippet
   then carries, the story diff reports, and the next reader has to interpret. ClearOverridesCmd
   removes the overrides, so the text inherits from its style again, which is what "no ruby here"
   actually means.
   THE OFFICIAL RemoveRuby DOES LESS: SnpPerformTextAttrRuby.cpp:533 only turns kTARubyAttrBoss
    off and leaves the string in place. This is a step cleaner, and it is the step taken after a
    leftover was seen on a footnote marker.
   THE LIST NAMES WHICH ATTRIBUTES TO CLEAR. The values put in it are not applied - only the
    class IDs matter (ITextModelCmds.h:181).
*/
ErrorCode ClearRubyOn(ITextModel* model, TextIndex at, int32 len)
{
	// ALL THIRTY, NOT THE THREE THIS TOOL WRITES. The three are all it ever sets, but a
	// document is not written only by this tool: a person who set the ruby's font, size, colour
	// or offset by hand leaves those overrides on the text, and taking the reading away while
	// leaving them is not "no ruby here" - it is "no ruby here, and a set of instructions for
	// ruby that is not there". The list is CJKID.h's own (kCJKPrefix + 44..70 and 177..179), and
	// it matches what SnpPerformTextAttrRuby::ApplyRuby writes.
	// AN EARLIER PLUG-IN DID EXACTLY THIS, and pointed the way here: ClearRubyAttribute
	//  clears all thirty.
	// ONLY THE CLASS ID MATTERS in this list - ClearOverridesCmd removes the overrides NAMED by
	//  it and never reads a value (ITextModelCmds.h:181), which is why these are created straight
	//  as IAttrReport with nothing set on them.
	static const ClassID kRubyAttrs[] =
	{
		kTARubyAttrBoss,			kTARubyStringBoss,			kTAMojiRubyBoss,
		kTARubyOTProBoss,			kTARubyPointSizeBoss,		kTARubyRelativeSizeBoss,
		kTARubyAlignmentBoss,		kTARubyFontUIDBoss,			kTARubyFontStyleBoss,
		kTARubyAdjustParentBoss,	kTARubyXScaleBoss,			kTARubyYScaleBoss,
		kTARubyXOffsetBoss,			kTARubyYOffsetBoss,			kTARubyPositionBoss,
		kTARubyEdgeSpaceBoss,		kTARubyOverhangBoss,		kTARubyOverhangFlagBoss,
		kTARubyAutoScalingBoss,		kTARubyAutoScaleMinBoss,	kTARubyColorBoss,
		kTARubyTintBoss,			kTARubyOverprintBoss,		kTARubyStrokeColorBoss,
		kTARubyStrokeTintBoss,		kTARubyStrokeOverprintBoss,	kTARubyOutlineBoss,
		kTARubyAutoTCYNumDigitsBoss,kTARubyAutoTCYIncludeRomanBoss,
		kTARubyAutoTCYAutoScaleBoss
	};

	boost::shared_ptr<AttributeBossList> attrs(new AttributeBossList);
	if (attrs.get() == nil)
		return kFailure;

	const int kWanted = (int)(sizeof(kRubyAttrs) / sizeof(kRubyAttrs[0]));

	int named = 0;
	for (size_t i = 0; i < sizeof(kRubyAttrs) / sizeof(kRubyAttrs[0]); ++i)
	{
		InterfacePtr<IAttrReport> report(::CreateObject2<IAttrReport>(kRubyAttrs[i]));
		if (report == nil)
			continue;
		attrs->ApplyAttribute(report);
		++named;
	}

	// ALL OF THEM, OR NONE. Skipping a boss that cannot be created would quietly narrow what
	//  "clear the ruby" means - the call would still report success, and one kind of leftover
	//  would survive every removal from then on, on every document. A failure that is said is
	//  worth more than a removal that is almost complete.
	// THE LIST IS CHECKED AGAINST THE OFFICIAL ONE MECHANICALLY, not by eye: the thirty here and
	//  the thirty SnpPerformTextAttrRuby::ApplyRuby writes match in both directions (2026-09-03).
	//  The other nine ruby ClassIDs in CJKID.h are a command, a strand, a paste piece, a disk
	//  page, a VOS object, one marked OBSOLETE, and three older bosses with no user anywhere in
	//  the SDK - none of them an attribute.
	if (named != kWanted)
		return kFailure;

	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	if (cmds == nil)
		return kFailure;

	InterfacePtr<ICommand> clear(cmds->ClearOverridesCmd(at, len, attrs, kCharAttrStrandBoss));
	if (clear == nil)
		return kFailure;

	return CmdUtils::ProcessCommand(clear);
}

/* SameRun
   Whether what the document holds and what the caller sent are the same ruby.
   fGroup IS NOT COMPARED AT LENGTH 1, for the reason ApplyOneRun does not write it there.
*/
bool SameRun(const Run& a, const Run& b)
{
	if (a.fAt != b.fAt || a.fLen != b.fLen || a.fReading != b.fReading)
		return false;
	if (a.fLen == 1)
		return true;
	return a.fGroup == b.fGroup;
}

}	// anonymous namespace


namespace KIDMCPRuby
{

/* ThreadIds
*/
bool ThreadIds(ITextModel* model, const std::string& storyId, std::vector<std::string>& ids)
{
	ids.clear();
	std::vector<ThreadPlace> threads;
	if (model == nil || !WalkThreads(model, storyId, threads))
		return false;
	for (size_t t = 0; t < threads.size(); ++t)
		ids.push_back(threads[t].fId);
	return true;
}

/* List
*/
bool List(const std::string& document, std::string& out)
{
	out.clear();

	std::string why;
	IDocument* const doc = ChosenDocument(document, why);
	if (doc == nil)
	{
		out = why;
		return false;
	}

	InterfacePtr<IStoryList> stories(QueryStoryList(doc));
	if (stories == nil)
	{
		out = "this document has no story list, which should not happen - nothing can be read.";
		return false;
	}

	std::ostringstream s;
	int threadCount = 0;
	std::ostringstream rows;

	const int32 n = stories->GetUserAccessibleStoryCount();
	for (int32 i = 0; i < n; ++i)
	{
		// IT HANDS BACK A UIDRef, THOUGH THE NAME SAYS UID. IStoryList.h:82 says so outright -
		//  "@return UIDRef to Nth user accessible story" - and taking it as a UID does not
		//  compile, which is the lucky case: a name that lies usually costs more than a build.
		const UIDRef storyRef = stories->GetNthUserAccessibleStoryUID(i);
		if (storyRef.GetUID() == kInvalidUID)
			continue;

		InterfacePtr<ITextModel> model(storyRef, UseDefaultIID());
		if (model == nil)
			continue;

		const std::string storyId = StoryIdOf(storyRef.GetUID());

		std::vector<ThreadPlace> threads;
		if (!WalkThreads(model, storyId, threads))
			continue;

		for (size_t t = 0; t < threads.size(); ++t)
		{
			std::vector<ParaPlace> paras;
			ReadParas(model, threads[t], paras);

			int withRuby = 0;
			std::string preview;
			for (size_t p = 0; p < paras.size(); ++p)
			{
				std::vector<Run> runs;
				ScanRubyInto(model, paras[p], runs);
				if (!runs.empty())
					++withRuby;
				if (preview.empty() && !paras[p].fText.empty())
					preview = paras[p].fText;
			}

			// THE PREVIEW IS CUT ON A CHARACTER BOUNDARY. Cutting UTF-8 by bytes would put half
			// a character into an answer that travels as JSON.
			if (KIDMCPRubyMarkup::CountChars(preview) > 24)
			{
				std::string cut;
				int taken = 0;
				for (size_t b = 0; b < preview.size(); ++b)
				{
					if (((unsigned char)preview[b] & 0xC0) != 0x80)
					{
						if (taken == 24)
							break;
						++taken;
					}
					cut += preview[b];
				}
				preview = cut + "...";
			}

			rows << "  " << threads[t].fId
				 << "  " << threads[t].fKind;
			// AN EMPTY THREAD IS SAID TO BE EMPTY (2026-12-16, a tester): "1 paragraph(s)" for an empty cell, whose DOM paragraphs
			//  hold none (Cell.paragraphs[0] is an IndexError). It still takes [0] - the one place there is to put text.
			if (paras.size() == 1 && paras[0].fText.empty())
				rows << "  empty - no text (its DOM paragraphs hold 0)";
			else
				rows << "  " << paras.size() << " paragraph(s), " << withRuby << " with ruby";
			if (!preview.empty())
				rows << "  \"" << preview << "\"";
			rows << "\n";
			++threadCount;
		}
	}

	if (threadCount == 0)
	{
		out = "this document holds no text at all.";
		return true;
	}

	// IT USED TO SAY "in the active document", AND THAT BECAME A LIE THE HOUR document ARRIVED
	//  (2026-09-04, caught in the first live test of the argument): reading a document that is NOT
	//  in front printed a heading claiming it was. => NAME THE DOCUMENT INSTEAD OF DESCRIBING ITS
	//  POSITION - the name is true whichever one was asked for, and it is also what the caller
	//  hands back as `document` next time.
	PMString docNamePM;
	doc->GetName(docNamePM);
	docNamePM.SetTranslatable(kFalse);

	s << threadCount << " thread(s) of text in \"" << docNamePM.GetUTF8String() << "\"."
	  << " Every id below can be handed straight back as the id argument.\n" << rows.str();
	out = s.str();
	return true;
}


namespace
{

/* FindThread
   The thread an id names, together with its model. Returns false with a reason when it names
   nothing - never the nearest match: putting ruby on "the story that looks like the one you
   meant" is exactly the failure this tool exists to make impossible.
*/
bool FindThread(const std::string& idAsAsked, const std::string& document,
				InterfacePtr<ITextModel>& modelOut, ThreadPlace& out, std::string& why)
{
	// A script's story.id is decimal, and the listing's u109 is hex (2026-11-01, used for real: the id a script had just answered was "no thread").
	std::string id = idAsAsked;
	if (!id.empty() && id.find_first_not_of("0123456789") == std::string::npos)
	{
		char hex[32];
		std::snprintf(hex, sizeof(hex), "u%lx", std::strtoul(id.c_str(), nil, 10));
		id = hex;
	}

	// AND "u" WITH A SCRIPT'S DECIMAL id (2026-12-17, a tryout: "u235" for the story.id 235 was "no thread", and only
	//  "ueb" went) - tried as it is first, as hex, then as the decimal it looks like.
	std::string alsoId;
	if (idAsAsked.size() > 1 && idAsAsked[0] == 'u' && idAsAsked.find_first_not_of("0123456789", 1) == std::string::npos)
	{
		char hex[32];
		std::snprintf(hex, sizeof(hex), "u%lx", std::strtoul(idAsAsked.c_str() + 1, nil, 10));
		if (id != hex)
			alsoId = hex;
	}

	IDocument* const doc = ChosenDocument(document, why);
	if (doc == nil)
		return false;

	InterfacePtr<IStoryList> stories(QueryStoryList(doc));
	if (stories == nil)
	{
		why = "this document has no story list.";
		return false;
	}

	const int32 n = stories->GetUserAccessibleStoryCount();
	for (int32 i = 0; i < n; ++i)
	{
		// A UIDRef, not a UID - see the note in List.
		const UIDRef storyRef = stories->GetNthUserAccessibleStoryUID(i);
		if (storyRef.GetUID() == kInvalidUID)
			continue;

		InterfacePtr<ITextModel> model(storyRef, UseDefaultIID());
		if (model == nil)
			continue;

		const std::string storyId = StoryIdOf(storyRef.GetUID());
		if (id.compare(0, storyId.size(), storyId) != 0 && (alsoId.empty() || alsoId.compare(0, storyId.size(), storyId) != 0))
			continue;

		std::vector<ThreadPlace> threads;
		if (!WalkThreads(model, storyId, threads))
			continue;

		for (size_t t = 0; t < threads.size(); ++t)
		{
			if (threads[t].fId == id || (!alsoId.empty() && threads[t].fId == alsoId))
			{
				out = threads[t];
				modelOut = model;
				modelOut->AddRef();
				return true;
			}
		}
	}

	// SAME CORRECTION AS THE LISTING'S HEADING: with a document argument, "the active document"
	//  is the wrong thing to name when the caller asked about another one. And the id being
	//  missing is exactly the case where knowing WHICH document was searched matters most.
	PMString missNamePM;
	doc->GetName(missNamePM);
	missNamePM.SetTranslatable(kFalse);

	why = "no thread is called \"" + idAsAsked + "\" in \"" + missNamePM.GetUTF8String()
		  + "\". Call this tool with no id (and the same document) to list the ids it does have.";
	return false;
}

/* ParseRange
   "3-7", "3", or empty for everything. Both ends are included.

   "ruby" DOES NOT REACH HERE - Read answers it before asking, because a set of paragraphs that
    is not contiguous cannot be said as a range.
*/
bool ParseRange(const std::string& spec, int count, int& from, int& to, std::string& why)
{
	from = 0;
	to   = count - 1;

	if (spec.empty())
		return true;

	// ATOI TURNS WHAT IT CANNOT READ INTO 0. Without this, a misspelling - "rubi", "all",
	//  "first" - would quietly become paragraph 0 and be reported as a SUCCESSFUL read of a
	//  paragraph nobody asked for. The wrong answer would look exactly like a right one, which is
	//  the failure this whole tool is built to make impossible.
	for (size_t i = 0; i < spec.size(); ++i)
	{
		if ((spec[i] >= '0' && spec[i] <= '9') || spec[i] == '-')
			continue;

		why = "\"" + spec + "\" is not a range of paragraphs. Give one number (\"3\"), two with a "
			  "dash (\"3-7\"), \"ruby\" for only the paragraphs that carry ruby, or leave it out "
			  "for the whole thread.";
		return false;
	}

	const size_t dash = spec.find('-');
	if (dash == std::string::npos)
	{
		from = to = ::atoi(spec.c_str());
	}
	else
	{
		from = ::atoi(spec.substr(0, dash).c_str());
		to   = ::atoi(spec.substr(dash + 1).c_str());
	}

	if (from > to)
	{
		why = "the range \"" + spec + "\" runs backwards.";
		return false;
	}
	if (from >= count)
	{
		why = "this thread has " + Num(count) + " paragraph(s), numbered 0 to "
			  + Num(count - 1) + "; the range \"" + spec + "\" starts past the end.";
		return false;
	}
	if (to >= count)
		to = count - 1;

	return true;
}

}	// anonymous namespace


/* Read
*/
bool Read(const std::string& id, const std::string& paras, const std::string& document, std::string& out)
{
	out.clear();

	InterfacePtr<ITextModel> model;
	ThreadPlace thread;
	std::string why;
	if (!FindThread(id, document, model, thread, why))
	{
		out = why;
		return false;
	}

	std::vector<ParaPlace> all;
	ReadParas(model, thread, all);

	// paras="ruby" - THE ONE THING THE LISTING COUNTED BUT COULD NOT SHOW. It says "n paragraphs,
	// m with ruby" and then the only way to find those m was to read the lot: in a story of 200
	// paragraphs, locating the ruby was the work. The count proves the positions are already known.
	const bool rubyOnly = (paras == "ruby");

	int from = 0, to = (int)all.size() - 1;
	if (!rubyOnly && !ParseRange(paras, (int)all.size(), from, to, why))
	{
		out = why;
		return false;
	}

	std::ostringstream body;
	int shown = 0;
	int notDrawn = 0;		// paragraphs carrying ruby their composer does not draw
	for (int p = from; p <= to; ++p)
	{
		std::vector<Run> runs;
		ScanRubyInto(model, all[p], runs);

		if (rubyOnly && runs.empty())
			continue;

		body << "[" << p << "] " << KIDMCPRubyMarkup::Build(all[p].fText, runs) << "\n";
		AppendTypeWarnings(p, runs, body);
		std::string composer;
		if (!runs.empty() && !all[p].fCharAt.empty() && !KIDMCPRuby::DrawsRubyAndKenten(model, all[p].fCharAt[0], &composer))
		{
			body << "    ^ NOT DRAWN: set with " << composer << "\n";
			++notDrawn;
		}

		++shown;
	}

	std::ostringstream s;
	if (rubyOnly && shown == 0)
	{
		// ONE SENTENCE, NOT TWO. Saying "the 0 paragraph(s) carrying ruby" and then "no paragraph
		// carries ruby" underneath is the same answer twice, and the first half reads like a
		// heading for a list that never comes.
		s << id << " " << thread.fKind << ": none of its " << all.size()
		  << " paragraph(s) carries ruby.\n";
	}
	else if (rubyOnly)
	{
		// THE NUMBERS PRINTED ARE STILL THE THREAD'S OWN, not 0..shown-1. They are what Apply
		//  takes, so renumbering them would break the one property the whole design rests on:
		//  a number that was copied cannot be miscounted.
		s << id << " " << thread.fKind << ", the " << shown << " paragraph(s) carrying ruby, of "
		  << all.size() << ". The numbers are the thread's own - send them back as they are.\n\n";
	}
	else
	{
		s << id << " " << thread.fKind << ", paragraphs " << from << "-" << to
		  << " of " << all.size() << ".\n\n";
	}

	if (notDrawn > 0)
		s << "[!] " << notDrawn << " of these paragraph(s) carry ruby InDesign DOES NOT DRAW (marked ^ NOT DRAWN): "
		  << KIDMCPRuby::kNotDrawnWhy << "\n\n";
	s << body.str();

	out = s.str();
	return true;
}


/* Apply
*/
bool Apply(const std::string& id, const std::string& payload, const std::string& document,
		   const std::string& undoName,
		   std::string& out)
{
	out.clear();

	InterfacePtr<ITextModel> model;
	ThreadPlace thread;
	std::string why;
	if (!FindThread(id, document, model, thread, why))
	{
		out = why;
		return false;
	}

	std::vector<Numbered> wanted;
	if (!KIDMCPRubyMarkup::SplitNumbered(payload, wanted, why))
	{
		out = why;
		return false;
	}
	if (wanted.empty())
	{
		out = "nothing to apply - the payload names no paragraphs.";
		return false;
	}

	std::vector<ParaPlace> all;
	ReadParas(model, thread, all);

	int applied = 0;
	int refused = 0;
	int notDrawn = 0;		// applied, in a paragraph whose composer draws no ruby
	int partial = 0;		// refused after some of its changes had gone in - re-read below like the applied ones

	// THE CONSEQUENCE OF A NON-TEXT BASE IS SPELLED OUT ONCE PER KIND, not once per paragraph.
	// Twenty refused paragraphs used to carry twenty copies of the same three lines; a reader
	// needs the sentence once, and then only to be told which character it was.
	// PER KIND, NOT ONCE ALTOGETHER: a table and an anchored object do OPPOSITE things, so
	//  suppressing the second would hide the outcome that actually applies to it.
	std::vector<int32> explained;
	std::ostringstream report;

	// ONE CALL IS ONE UNDO STEP. Every paragraph, and every run inside every paragraph, goes
	// into this one sequence, so a result that is not wanted goes back with a single Ctrl+Z -
	// which is what KIDMCPRuby.h promises the caller. Without it a call that set eight readings
	// would leave eight steps behind and that sentence would be a lie.
	// RAII - the sequence ends when this leaves scope, including on an early return or a throw.
	CmdUtils::SequencePtr sequence;

	// AND IT IS NAMED, which the sequence above cannot do for itself: an unnamed sequence
	//  takes the name of its FIRST command, and the first command here is the one that creates
	//  the strand. See Apply in the header for what that put in the Edit menu.
	// SetUTF8String, NOT THE PMString(const char*) CONSTRUCTOR. The caller's name reaches
	//  here as UTF-8 and is routinely Japanese on this machine; the plain constructor would read
	//  those bytes in the platform encoding and hang mojibake in the user's Edit menu.
	// SetTranslatable(kFalse) FIRST - a name that came from outside must not be looked up in
	//  a string table (the same rule another plug-in writes on its cell data).
	{
		PMString name;
		name.SetTranslatable(kFalse);
		name.SetUTF8String(undoName.empty() ? "Ruby" : undoName.c_str());
		sequence->SetName(name);
	}

	for (size_t w = 0; w < wanted.size(); ++w)
	{
		const int index = wanted[w].fIndex;
		report << "  [" << index << "] ";

		if (index < 0 || index >= (int)all.size())
		{
			report << "REFUSED  this thread has " << all.size() << " paragraph(s), numbered 0 to "
				   << (int)all.size() - 1 << "\n";
			++refused;
			continue;
		}

		std::string sentText;
		std::vector<Run> sentRuns;
		std::string parseError;
		if (!KIDMCPRubyMarkup::Parse(wanted[w].fMarkup, sentText, sentRuns, parseError))
		{
			report << "REFUSED  " << parseError << "\n";
			++refused;
			continue;
		}

		const ParaPlace& para = all[index];

		// THE COMPARISON. This is what makes it impossible for this tool to write body text:
		// it carries none, and a paragraph whose text is not already what was sent is left alone.
		if (sentText != para.fText)
		{
			// Where they part, counted in characters so the number means something to a reader.
			int atChar = 0;
			size_t b = 0;
			while (b < sentText.size() && b < para.fText.size() && sentText[b] == para.fText[b])
			{
				if (((unsigned char)sentText[b] & 0xC0) != 0x80)
					++atChar;
				++b;
			}
			// NO -1 HERE. atChar counted the characters that MATCHED, so it is already the index
			//  of the first one that does not - subtracting made it point at the last character
			//  that was still fine. Measured 2026-09-03: sending two three-kanji words alike but for the last reported
			//  "character 1" when the two part at character 2. The wrong number was printed in
			//  front of me during the live test and read straight past.

			report << "REFUSED  the text differs at character " << atChar << "\n"
				   << "           document: \"" << para.fText << "\"\n"
				   << "           you sent : \"" << sentText << "\"\n";

			// THE TWO LINES ABOVE CAN BE IDENTICAL ON SCREEN. An en space against an
			//  ordinary space, a note anchor against nothing at all: the quotation proves the
			//  texts differ and says nothing about how. Name the characters.
			{
				const int32 docCp = CodePointAtChar(para.fText, atChar);
				const int32 sentCp = CodePointAtChar(sentText, atChar);

				report << "           at character " << atChar << " the document has "
					   << (docCp < 0 ? std::string("nothing - its text ends here") : CodePointName(docCp))
					   << ", you sent "
					   << (sentCp < 0 ? std::string("nothing - your text ends here") : CodePointName(sentCp))
					   << "\n";

				// AND SAY SO WHEN THE DOCUMENT'S CHARACTER IS NOT WHAT IT LOOKS LIKE. Readable
				// stands one character in for another so that every position stays exact, which
				// means a '#' in the quotation above may be a table. Nobody can guess that.
				if (atChar >= 0 && atChar < (int)para.fRaw.size() && para.fRaw[atChar] != docCp)
				{
					const char* const what = NotBodyTextName(para.fRaw[atChar]);
					report << "           that character of the document is really "
						   << CodePointName(para.fRaw[atChar]);
					if (what != nil)
						report << " - " << what;
					report << " - shown as one stand-in character so the positions stay exact,\n"
						   << "           which is why it cannot be sent back as typed. Leave that paragraph alone,\n"
						   << "           or send it with the stand-in exactly as it was printed.\n";
				}
			}

			// A MISCOUNTED NUMBER COSTS ONE MORE CALL, NOT A WRONG EDIT. If the text that was
			// sent is somewhere else in this thread, say where.
			for (size_t k = 0; k < all.size(); ++k)
			{
				if ((int)k != index && all[k].fText == sentText)
				{
					report << "           that text is paragraph [" << k << "] - send it under that number (the numbers start at 0)\n";
					break;
				}
			}

			++refused;
			continue;
		}

		// RUBY GOES ON TEXT, AND NOT EVERYTHING A STORY HOLDS IS TEXT. The comparison above
		// passed, so these base characters are known to be the document's own - and any of them
		// may be a table, an anchored object or a note anchor rather than a letter.
		// THE CHECK READS fRaw, NOT THE TEXT. See ParaPlace::fRaw: once there is text, a table
		//  anchor and a '#' somebody typed are the same character, and refusing on the text would
		//  refuse ruby on the word "C#".
		{
			bool notText = false;
			for (size_t k = 0; k < sentRuns.size() && !notText; ++k)
			{
				for (int c = 0; c < sentRuns[k].fLen; ++c)
				{
					const int at = sentRuns[k].fAt + c;
					if (at < 0 || at >= (int)para.fRaw.size())
						continue;		// Parse has already refused a run reaching past the text

					const char* const what = NotBodyTextName(para.fRaw[at]);
					if (what == nil)
						continue;

					report << "REFUSED  <ruby> covers character " << at
						   << ", which is not text but " << what
						   << " (" << CodePointName(para.fRaw[at]) << ")\n";

					bool told = false;
					for (size_t e = 0; e < explained.size(); ++e)
						if (explained[e] == para.fRaw[at])
							told = true;
					if (!told)
					{
						report << "           " << NotBodyTextHarm(para.fRaw[at]) << "\n"
							   << "           Close the </ruby> before that character and open another after it.\n";
						explained.push_back(para.fRaw[at]);
					}
					notText = true;
					break;
				}
			}
			if (notText)
			{
				++refused;
				continue;
			}
		}

		// The ruby the document holds now, to change only what differs.
		std::vector<Run> have;
		ScanRubyInto(model, para, have);

		// ONLY WHEN SOMETHING IS BEING PUT ON. Creating the strand runs a COMMAND, so doing it
		//  for a paragraph that merely takes ruby OFF would add something to a document that was
		//  meant to end up with one thing fewer - and the verification would report it, on a call
		//  whose whole purpose was removal.
		if (!sentRuns.empty() && CreateRubyStrandIfNeeded(model) != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);		// see the note at `failed` below
			report << "REFUSED  this story has no ruby strand and one could not be made\n";
			++refused;
			continue;
		}

		int set = 0, cleared = 0, unchanged = 0;
		bool failed = false;

		// Take off what is no longer wanted.
		for (size_t h = 0; h < have.size() && !failed; ++h)
		{
			bool keep = false;
			for (size_t k = 0; k < sentRuns.size(); ++k)
				if (SameRun(have[h], sentRuns[k]))
					keep = true;
			if (keep)
				continue;

			bool replaced = false;
			for (size_t k = 0; k < sentRuns.size(); ++k)
				if (sentRuns[k].fAt == have[h].fAt && sentRuns[k].fLen == have[h].fLen)
					replaced = true;
			if (replaced)
				continue;		// ApplyOneRun below will overwrite it

			// THE BOUNDS CHECK THE OTHER LOOP ALREADY HAD. These runs come from ScanRubyInto so
			//  they ought to be in range - and "ought to be" is the one thing an index into a
			//  vector must never rest on. The asymmetry was the bug: one loop guarded, one not.
			if (have[h].fAt < 0 || have[h].fAt + have[h].fLen > (int)para.fCharAt.size())
			{
				failed = true;
				break;
			}

			const TextIndex at = para.fCharAt[have[h].fAt];
			const int32 len = (int32)(para.fCharAt[have[h].fAt + have[h].fLen - 1] - at + 1);
			if (ClearRubyOn(model, at, len) != kSuccess)
				failed = true;
			else
				++cleared;
		}

		// Put on what is wanted.
		for (size_t k = 0; k < sentRuns.size() && !failed; ++k)
		{
			const Run& r = sentRuns[k];

			bool already = false;
			for (size_t h = 0; h < have.size(); ++h)
				if (SameRun(have[h], r))
					already = true;
			if (already)
			{
				++unchanged;
				continue;
			}

			if (r.fAt < 0 || r.fAt + r.fLen > (int)para.fCharAt.size())
			{
				failed = true;
				break;
			}

			const TextIndex at = para.fCharAt[r.fAt];
			const int32 len = (int32)(para.fCharAt[r.fAt + r.fLen - 1] - at + 1);

			// setMoji IS FALSE AT LENGTH 1 - see ApplyOneRun.
			if (ApplyOneRun(model, at, len, r.fReading, r.fLen > 1, r.fGroup) != kSuccess)
				failed = true;
			else
				++set;
		}

		if (failed)
		{
			// THE GLOBAL ERROR IS CLEARED HERE (2026-10-12). A refused command leaves it set, and
			//  until now the loop went straight on to the next paragraph's commands under it - "if you
			//  continue to process commands while the global error code is set then protective
			//  shutdown will occur" (CmdUtils.h, ProcessCommand) - and the sequence, ending with it
			//  set, would have rolled back the paragraphs that DID apply while this report counted
			//  them as applied. KIDMCPRevert's import routes clear it the same way.
			// WHAT THIS PARAGRAPH HAD ALREADY CHANGED STAYS, so it is said and re-read below rather
			//  than reported as untouched.
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			report << "REFUSED  the ruby could not be applied - the document refused the command";
			if (set + cleared > 0)
			{
				report << ", after " << (set + cleared) << " change(s) to this paragraph had gone in"
						  " (see what the document says now, below)";
				++partial;
			}
			report << "\n";
			++refused;
			continue;
		}

		report << "ok       " << set << " set, " << cleared << " removed, "
			   << unchanged << " unchanged\n";
		{
			// SET IS NOT SEEN: under a composer that draws no ruby the commands above went in and nothing shows (2026-12-16 -
			//  a tester applied ruby, was told ok, and no page or PDF had it)
			std::string composer;
			if (!sentRuns.empty() && !para.fCharAt.empty() && !KIDMCPRuby::DrawsRubyAndKenten(model, para.fCharAt[0], &composer))
			{
				report << "           [!] NOT DRAWN: this paragraph is set with " << composer << "\n";
				++notDrawn;
			}
		}
		++applied;
	}

	std::ostringstream s;
	s << "applied " << applied << " of " << wanted.size() << " paragraph(s)";
	if (refused > 0)
		s << ", refused " << refused;
	s << ".\n";
	if (notDrawn > 0)
		s << "[!] THE RUBY IS SET BUT NOT DRAWN in " << notDrawn << " of them (marked NOT DRAWN below): " << KIDMCPRuby::kNotDrawnWhy << "\n";
	s << report.str();

	// WHAT THE DOCUMENT SAYS NOW, NOT WHAT WAS ASKED FOR. "4 set" is a report of the REQUEST;
	// re-reading the paragraphs is a report of the RESULT, and only the second can show that
	// something ELSE is there - which is exactly how this feature's worst bug was found (a footnote
	// marker carrying an invisible reading, seen only once the text was read back). The caller then
	// never has to reach for a second tool to learn whether the round trip closed: send this back
	// unchanged and nothing happens, which is the promise being kept in front of them.
	// RE-READ, NOT REMEMBERED. Printing the markup that was sent would only prove the parser
	//  agrees with itself; these paragraphs are walked again, out of the document, after the
	//  commands ran.
	if (applied > 0 || partial > 0)
	{
		std::vector<ParaPlace> after;
		ReadParas(model, thread, after);

		// ONLY WHAT DIFFERS FROM WHAT WAS SENT IS WRITTEN OUT (2026-12-20, a tryout: sixteen paragraphs applied, and the answer
		//  carried the whole document's markup back - every line of it the line just sent). The re-reading is done for every
		//  paragraph all the same; one that reads back character for character as sent, with no note of its own, is counted.
		//  A paragraph sent in another spelling of the same ruby (group for mono) does not compare equal and is written out,
		//  as before: the safe side.
		std::ostringstream differing;
		int same = 0, read = 0;
		for (size_t w = 0; w < wanted.size(); ++w)
		{
			const int index = wanted[w].fIndex;
			if (index < 0 || index >= (int)after.size())
				continue;

			std::vector<Run> runs;
			ScanRubyInto(model, after[index], runs);
			const std::string now = KIDMCPRubyMarkup::Build(after[index].fText, runs);
			// THE SAME NOTE HERE, and it earns its place: this block exists to show what the
			//   document says NOW, and a wide mono run is precisely the case where that differs
			//   from what the line above can express.
			std::ostringstream notes;
			AppendTypeWarnings(index, runs, notes);
			++read;
			std::string sent = wanted[w].fMarkup;
			while (!sent.empty() && (sent[sent.size() - 1] == '\r' || sent[sent.size() - 1] == '\n' || sent[sent.size() - 1] == ' '))
				sent.erase(sent.size() - 1);
			if (now == sent && notes.str().empty())
			{
				++same;
				continue;
			}
			differing << "[" << index << "] " << now << "\n" << notes.str();
		}
		s << "\n---- what the document says now ----\n";
		if (same > 0)
			s << same << " of " << read << " paragraph(s) read back from the document exactly as sent - not repeated here"
			  << (same == read ? "." : "; the other(s):") << "\n";
		s << differing.str();
	}

	out = s.str();

	return true;
}

/* Locate
*/
bool Locate(const std::string& id, const std::string& document, int para, const std::string& text,
			int nth, int at, int length, TextPlace& out, std::string& why)
{
	out = TextPlace();
	why.clear();

	InterfacePtr<ITextModel> model;
	ThreadPlace thread;
	if (!FindThread(id, document, model, thread, why))
		return false;

	std::vector<ParaPlace> all;
	ReadParas(model, thread, all);
	if (para >= (int)all.size())
	{
		why = "this thread has " + Num((int)all.size()) + " paragraph(s), numbered 0 to "
			  + Num((int)all.size() - 1) + "; there is no paragraph " + Num(para);
		return false;
	}

	out.fStory = ::GetUID(model);

	// ---- by position ----
	if (text.empty())
	{
		if (para < 0)
		{
			why = "a position (at/length) needs para as well - which paragraph the characters are in";
			return false;
		}
		const ParaPlace& p = all[para];
		if (at < 0 || length <= 0 || at + length > (int)p.fCharAt.size())
		{
			why = "at/length fall outside paragraph " + Num(para) + ", which has "
				  + Num((int)p.fCharAt.size()) + " character(s)";
			return false;
		}
		out.fPara = para;
		out.fFrom = p.fCharAt[at];
		out.fTo   = p.fCharAt[at + length - 1] + 1;
		for (int k = at; k < at + length; ++k)
			AppendUtf8(out.fMatched, p.fRaw[k]);
		out.fHits = 1;
		return true;
	}

	// ---- by words: code points of `text` against each paragraph's raw code points ----
	const WideString want = FromUtf8(text);
	const int wantLen = want.CharCount();
	if (wantLen <= 0)
	{
		why = "text is empty once decoded";
		return false;
	}
	std::vector<int32> wantCp(wantLen, 0);
	for (int k = 0; k < wantLen; ++k)
		wantCp[k] = (int32)want.GetChar(k).GetValue();

	const int firstPara = (para < 0) ? 0 : para;
	const int lastPara  = (para < 0) ? (int)all.size() - 1 : para;
	const int wanted    = (nth <= 0) ? 1 : nth;
	int seen = 0;
	std::string hitParas;		// where the hits were, for the refusal

	for (int pi = firstPara; pi <= lastPara; ++pi)
	{
		const std::vector<int32>& raw = all[pi].fRaw;
		if ((int)raw.size() < wantLen)
			continue;
		for (size_t k = 0; k + wantLen <= raw.size(); ++k)
		{
			bool same = true;
			for (int j = 0; j < wantLen && same; ++j)
				same = (raw[k + j] == wantCp[j]);
			if (!same)
				continue;

			++out.fHits;
			++seen;
			if (!hitParas.empty()) hitParas += ", ";
			hitParas += Num(pi);
			if (seen == wanted)
			{
				out.fPara    = pi;
				out.fFrom    = all[pi].fCharAt[k];
				out.fTo      = all[pi].fCharAt[k + wantLen - 1] + 1;
				out.fMatched = text;
			}
		}
	}

	if (out.fHits == 0)
	{
		why = "\"" + text + "\" is not in " + ((para < 0) ? std::string("this thread")
													  : "paragraph " + Num(para) + " of this thread");
		if (para >= 0)
			why += " (search the whole thread by leaving para out)";
		return false;
	}
	if (seen < wanted)
	{
		why = "\"" + text + "\" occurs " + Num(out.fHits) + " time(s) (in paragraph(s) " + hitParas
			  + "), so there is no occurrence " + Num(nth);
		return false;
	}
	return true;
}

/* ClearRuby
   text.kesClearRuby() - the same clearing as the tool's own (ClearRubyOn above, all thirty).
*/
ErrorCode ClearRuby(ITextModel* model, TextIndex at, int32 len)
{
	if (model == nil || at < 0 || len <= 0 || at + len > model->TotalLength())
		return kFailure;
	return ClearRubyOn(model, at, len);
}

/* DrawsRubyAndKenten
   The paragraph's composer, read as SnpTextAttrHelper::GetTextAttribute reads it (IComposeScanner over the range), against
   the two SnpPerformTextAttrRuby.cpp names as "known to compose ruby attributes correctly".
*/
const char* const kNotDrawnWhy =
	"ruby and kenten are drawn only in a paragraph set with Adobe Japanese Paragraph Composer or Adobe Japanese "
	"Single-line Composer, whatever its language - under any other composer they are stored (rubyFlag, kentenKind) and "
	"nothing shows, on the page or in an export. Set the paragraph's composer - or its paragraph style's - to one of the two "
	"(paragraph.composer = \"Adobe Japanese Paragraph Composer\"); it may break its lines differently.";

bool DrawsRubyAndKenten(ITextModel* model, TextIndex at, std::string* outComposer)
{
	if (outComposer != nil)
		outComposer->clear();
	if (model == nil)
		return true;
	const int32 total = model->TotalLength();
	if (total <= 0)
		return true;
	if (at < 0)
		at = 0;
	if (at >= total)
		at = total - 1;		// the story's last return: its paragraph's
	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	if (scanner == nil)
		return true;
	int32 len = 0;
	InterfacePtr<const IAttrReport> report(scanner->QueryAttributeAt(RangeData(at, at + 1), kTextAttrComposerBoss, &len));
	InterfacePtr<const ITextAttrClassID> composer(report, UseDefaultIID());
	if (composer == nil)
		return true;		// not read: nothing claimed
	const ClassID id = composer->Get();
	if (id == kJParagraphComposerBoss || id == kJSingleComposerBoss)
		return true;
	if (outComposer != nil)
	{
		if (id == kParagraphComposerBoss)
			*outComposer = "Adobe Paragraph Composer";
		else if (id == kSingleLineComposerBoss)
			*outComposer = "Adobe Single-line Composer";
		else
			*outComposer = "a composer that is not one of the two Japanese ones";
	}
	return false;
}

/* RubyAt
   character.kesRubyOn / kesRubyBase - one character's question, answered as ScanRubyInto answers it for a
   paragraph: the run the strand reports at `at` (GetRubyRun - its begin may lie before `at`), its reading
   (kTARubyStringBoss over the run), and HasVisible on that reading.
*/
bool RubyAt(ITextModel* model, TextIndex at, std::string& outBaseUtf8)
{
	outBaseUtf8.clear();
	if (model == nil || at < 0 || at >= model->TotalLength())
		return false;
	InterfacePtr<IRubyAttrStrand> strand(
		(IRubyAttrStrand*)model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID));
	if (strand == nil)
		return false;			// no ruby strand: no ruby anywhere in this story
	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	if (scanner == nil)
		return false;

	int32     len      = 0;
	TextIndex runBegin = at;
	if (!strand->GetRubyRun(at, &len, &runBegin) || len <= 0)
		return false;
	const TextIndex runEnd = at + len;

	InterfacePtr<const IAttrReport> readingAttr(scanner->QueryAttributeAt(at, runEnd, kTARubyStringBoss));
	InterfacePtr<ITextAttrWideString> reading(readingAttr, UseDefaultIID());
	std::string utf8;
	if (reading != nil)
		AppendWide(utf8, reading->Get());
	if (!HasVisible(utf8))
		return false;
	// ON, YET NOT SEEN: rubyFlag stays on under a composer that draws no ruby (2026-12-16: kesRubyOn said true for a ruby
	//  no page showed - a reader sees none, so neither is said here)
	if (!DrawsRubyAndKenten(model, at, nil))
		return false;

	const TextIndex from = (runBegin >= 0 && runBegin <= at) ? runBegin : at;
	WideString baseText;
	TextIterator it(model, from);
	it.AppendToStringAndIncrement(&baseText, static_cast<int32>(runEnd - from));
	AppendWide(outBaseUtf8, baseText);
	return true;
}

}	// namespace KIDMCPRuby

// End, KIDMCPRuby.cpp.
