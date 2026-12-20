//========================================================================================
//
//  KIDMCPMissingGlyphs.h - story.kesMissingGlyphs (2026-11-04; a story's alone since 2026-12-13): the characters whose
//  glyph the font lacks - the ones InDesign draws as a pink box - as Character objects. And story.kesMissingMarkGlyphs
//  (2026-12-13): the ruby, kenten, bullets and paragraph numbers drawn with such a glyph, as [kind, text] pairs.
//
//  WHAT A SCRIPT HAS INSTEAD, and why neither is enough (the request's own words): a findGlyph
//   of glyph ID 0 font by font, which misses overset text; createOutlines of one character at a time. The C++ way InDesign itself
//   takes - the pink highlight (IGlobalTextAdornment::GetCouldDraw, kTAPriMissingGlyphs) and the Missing Glyph preflight rule
//   (IPreflightWaxInfo) both look at the wax runs - is the composed glyphs against the run's font's notdef.
//
//  MEASURED FIRST (a probe, 2026-11-04, InDesign 21.0.2): Minion Pro with three kanji (one with VS17) and an
//   emoji in a frame - the composed lines' runs held glyph 0 (the font's notdef) for each of them, the variation selector
//   included. Kozuka Mincho: the emoji missing, Omega and U+2603 there. InDesign's own Missing Glyph preflight check listed the same five.
//  ONLY TEXT THAT IS SET IN A FRAME IS READ (2026-12-13): the wax of a line a frame holds is what InDesign draws, and nothing else
//   is. Overset text has wax lines with no runs (their parcel key invalid - IWaxLine.h: overset == !ParcelKey.IsValid() - and
//   run count 0) or one damaged line with an older composition's runs, and the
//   preflight lists none of it.
//  A STORY WITH TEXT THAT DOES NOT FIT IS REFUSED (2026-12-13): overset text past the last frame (ITextUtils::IsOverset), a table
//   cell's that does not fit its cell - a cell is a thread of its own, its own parcel list's GetIsOverset tells, and a
//   nested table is in the story's table list too (KIDMCPPageWatch reads the red dot the same way) - or a footnote or other
//   content that does not fit where it is placed (ITextParcelList::GetParcelContainsOversetContent). An answer is then the
//   whole story's: an empty array says that no glyph is missing, and a script writes try / catch instead of walking every
//   table, nested table and footnote for an overset cell. The answer for the part that was set (the preflight lists that
//   part) is given up for it. Not refused and not read, as it is drawn nowhere: a note's text, text deleted with Track
//   Changes on, hidden conditional text - and a table that stands in such text, an overset cell of it too (story.tables leaves
//   such a table out - it stands in story.hiddenTexts; shown again, or the deletion rejected, the story is refused).
//   Measured against the cells story.tables reaches, in 64 kinds of cell. The suite
//   "missingglyphs": overset-refused, cell-and-footnote-refused, story-kinds, hidden-table-passed-by.
//  A STORY'S, AND EVERY FRAME'S OF IT (2026-12-13): the property stood on a document and on the text objects too, and a method -
//   kesFindMissingGlyphs(layers, pasteboard, nonprinting) - gave the characters in the scope of the preflight's Include; both
//   went with 0.1.2.5. A story is what can say that all of its text is set, and a script that wants the preflight's scope
//   asks each Character's frame (parentTextFrames: its itemLayer, parentPage, nonprinting, visible). So the answer counts a
//   frame on a hidden or non-printing layer, on the pasteboard, marked Nonprinting or hidden, which the preflight lists
//   under some or no setting of its Include.
//  WHAT WAS TRIED FOR TEXT THAT IS NOT SET, AND TAKEN OUT (versions 0.1.2 to 0.1.2.5): the font's character map - not what InDesign
//   draws (Symbol's ASCII and BIZ UDPGothic's micro sign are notdef in the map and drawn in a frame); the glyphs the composer
//   makes for it (ITextUtils::GetGlyphsForOverrides) - the wax's glyph for glyph in plain text, but it took InDesign down on
//   a story with no frame list, on a footnote that stands in no frame and on overset text with a section marker or a next /
//   previous page number in it, and a tab's leader, an automatic page number, a running header and a reference number set as
//   ruby came out other than drawn; and the story set in a copy of the document's database (IDataBase::Clone), which
//   answered all of those at up to seconds a copy in a document changed much since it was opened.
//   None is to be tried again unread.
//  A SPECIAL GLYPH'S PLACE HOLDER IS JUDGED BY ITS GLYPH (2026-12-12): a glyph put in by its ID is U+FFFD, or U+001A in a non-Roman
//   font, with the glyph in its drawing style - the run holds the notdef when a font applied since has no such glyph, and it
//   is answered. The suite's special-glyph-place-holder.
//  WARICHU AND TATE-CHU-YOKO ARE READ THROUGH THE LINE'S LEAF RUNS (2026-12-12): each stands in the line as one run with no glyphs
//   of its own, its text runs under it. The line's own runs had been walked, and a missing glyph composed in either was in no
//   answer (version 0.1.2) while the preflight lists it. IWaxLine::QueryWaxRunIterator (ReadWax). The suite's
//   warichu-and-tate-chu-yoko.
//  A TAB'S LEADER, A PAGE NUMBER, A SECTION MARKER AND A TEXT VARIABLE ARE JUDGED BY THE GLYPHS THEY DRAW (2026-12-12): the wax holds
//   the leader's glyphs at the tab and the glyphs of the text a marker or a variable stands for at its character - the notdef
//   where the font has none, and the character is answered (the preflight lists a row for each leader glyph).
//  A FOOTNOTE'S AND AN ENDNOTE'S REFERENCE NUMBER (2026-12-12): at the positions superscript, subscript and normal its glyphs stand
//   at the marker in the run. Set as ruby - the position a Japanese InDesign sets by default - the marker's run holds the
//   space glyph and the number is the run's ruby adornment's: it is read for a marker (NumberAsRubyMissing; the preflight
//   lists it, as ruby). A ruby put by hand on a marker whose number is not set as ruby is ruby on text and is not read
//   (IFootnoteSettings and IEndnoteSettings tell). The suite's reference-numbers and ruby-on-a-marker.
//  TEXT WHOSE FONT IS NOT INSTALLED IS JUDGED IN THE FONT INDESIGN SETS IT IN (measured 2026-12-12, a font name no font has, put in
//   through an IDML): the wax's runs hold the substitute (Myriad Pro), so in a frame and in a table cell a kanji was missing
//   and a Latin letter was not. The preflight lists none of it under Missing Glyph - it lists the font.
//  RUBY, KENTEN, A BULLET AND A PARAGRAPH NUMBER ARE IN THE PREFLIGHT'S LIST AND NOT IN kesMissingGlyphs' ANSWER (measured
//   2026-12-12): they are no character of the text. The preflight lists them by kind and page alone - a row for ruby, for
//   kenten (one for a run), and for bullets for a bullet and a number alike - and InDesign's Find Glyph finds none of them.
//   kesMissingMarkGlyphs answers them (2026-12-13, measured first in a probe):
//   each is an adornment of a leaf run (IWaxRun::GetAdornments) whose data holds its glyphs and their font, judged as the
//   run's own glyphs are (ReadMarks). The text it answers: a ruby's base text - a per-character ruby's one character, each
//   standing on a run of its own (of three under one, the two with a missing glyph came as two marks), and a group ruby's its
//   run of the ruby strand (IRubyAttrStrand::GetRubyRun), not the adornment data's GetLength, which answered 2 for two kanji
//   on three characters; each character under a missing kenten; the paragraph a bullet or a number is drawn
//   before (its data covers no character). The suite's mark-glyphs: the answers' pages are the preflight's rows' pages.
//   Measured besides, each answered where the preflight lists a row:
//   adjacent group rubies, a group ruby over two runs, kenten over three lines (each character; a row for each line), ruby in a
//   table cell, kenten in a footnote and in warichu, a vertical frame, bullets on an empty paragraph, ruby in hidden
//   conditional text (none, as drawn nowhere).
//
//========================================================================================

#pragma once
#ifndef __KIDMCPMissingGlyphs_h__
#define __KIDMCPMissingGlyphs_h__

#include "IPMUnknown.h"

#include <string>
#include <vector>

class IDocument;
class IScript;
class IScriptRequestData;
class ITextModel;

namespace KIDMCPMissingGlyphs
{
	/** kesMissingGlyphs on a story: an array of Character, every frame's counted. Read-only. Refused, with why: a story in no
		frame (KIDMCPWordCount::IsInAFrame), and a story with text that does not fit - overset text, an overset table cell, a
		footnote that does not fit (the note above).
		@return kFailure with why when the object is no story. */
	ErrorCode Get(IScriptRequestData* data, IScript* script, std::string& why);

	/** kesMissingMarkGlyphs on a story (2026-12-13): the ruby, kenten, bullets and paragraph numbers drawn with a glyph their font
		lacks, as [kind, text] pairs in text order - kind "ruby" (text: the base text it is set on), "kenten" (the character
		under the missing mark), "bullet" or "number" (the paragraph). The preflight's Missing Glyph rule lists them by kind and
		page alone; none of them is a character of the text, and kesMissingGlyphs answers none. Read as kesMissingGlyphs is
		read (the wax of the lines set in a frame) and refused as it is refused. Read-only.
		@return kFailure with why when the object is no story. */
	ErrorCode GetMarks(IScriptRequestData* data, IScript* script, std::string& why);

	/** The characters of a story drawn NOW with a glyph their font lacks - the pink boxes - read off the wax as it stands,
		WITHOUT composing (2026-12-15, KIDMCPPageWatch: text a call or a person put in a font that has no glyph for it is said
		on the answer, where nothing had said it). The caller reads only a story no frame of which waits for composition
		(IFrameList::GetFirstDamagedFrameIndex): the wax is the composer's last answer, not the text now (StoryToRead's note).
		Only the lines set in a frame are read, as kesMissingGlyphs reads them; a story with text that does not fit is read for
		the part that is set - not refused, as the property refuses it: what is said is what a person sees.
		@param at OUT their text indices, in order.
		@param fonts OUT the full names of the fonts that lack them, each once, in the order met. */
	void InSetText(ITextModel* model, std::vector<int32>& at, std::vector<std::string>& fonts);

	/** (2026-12-20, an evaluation: proof said NOT CHECKED of an overset story's pink boxes while the page watch had named them) The
		pink boxes in the part of each overset story that is set - read as InSetText reads them, after the composer is asked as
		kesMissingGlyphs asks it - for proof's script, as a JavaScript object: {doc: "<its name>", stories: {"<story id>": [how
		many, "<the characters, each once>", "<the fonts>"], ...}}. "{}" off the main thread. */
	std::string OversetSetPartJs(IDocument* doc);
}

#endif // __KIDMCPMissingGlyphs_h__
