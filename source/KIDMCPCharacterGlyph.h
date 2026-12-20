//========================================================================================
//
//  KIDMCPCharacterGlyph.h - character.kesGlyphID and character.kesActualFont (2026-11-08): the glyph InDesign draws for a
//  character as composed - its GID - and the font it is drawn in, a composite font's component font for that character.
//
//  WHAT A SCRIPT HAS INSTEAD: the character's code (contents) and the font applied (appliedFont - a composite font names itself).
//   The glyph drawn - an alternate the Glyphs panel put there, an OpenType feature's substitute, a vertical form - has no
//   property: findGlyph can find a GID, but reading one means trying every GID of the font. Which of a composite font's fonts
//   draws a character, a script works out from the composite font's own entries and character sets.
//  WHAT C++ HAS: the composed lines (the wax) - each run's glyphs (IWaxGlyphs::MapCharsToGlyphs, GetGlyphAt) and the font it is
//   drawn in (IWaxRenderData::QueryFont): KIDMCPMissingGlyphs' walk (the frame list's strand, recomposed where damaged).
//   The line's leaf runs are walked (IWaxLine::QueryWaxRunIterator): warichu and tate-chu-yoko keep their text runs under a
//   run of their own, which has no glyphs. The suite's gid-warichu-tcy.
//  A character no composed line holds - overset, in hidden conditional text - has no glyph drawn: NothingEnum.NOTHING.
//
//========================================================================================

#pragma once
#ifndef __KIDMCPCharacterGlyph_h__
#define __KIDMCPCharacterGlyph_h__

#include "IPMUnknown.h"
#include "PMString.h"

#include <string>

class IDataBase;
class IPMFont;
class IScript;
class IScriptRequestData;

namespace KIDMCPCharacterGlyph
{
	/** character.kesGlyphID, read-only: the GID of the glyph drawn for the character - the number the Glyphs panel shows (GID, or
		CID for a CID font), findGlyph's glyphID and kesInsertGlyph take. Two characters drawn as one ligature give its GID both.
		In a composite font: the ID in the font that draws it (kesActualFont) - ComponentGlyph::glyph. */
	ErrorCode GetGlyphID(IScriptRequestData* data, IScript* script, std::string& why);

	/** character.kesActualFont, read-only: the font the character is drawn in as Font.name gives one - "family<tab>style" - which
		app.fonts.itemByName takes; for a composite font, the font of its that draws this character. */
	ErrorCode GetActualFont(IScriptRequestData* data, IScript* script, std::string& why);

	/** What a glyph number of one of the document's composite fonts stands for. A composite font's run holds each glyph as the
		index of the composite font's setting that draws it (its entry in the DOM's compositeFontEntries: 0 the kanji) times
		65536, plus the glyph's ID in that setting's font (measured 2026-11-08: A, U+3042 and 1 through a composite font 0x40022,
		0x1034B and 0x50012 - its roman, kana and figure settings, 4, 1 and 5; Minion Pro's own A and 1 are 34 and 18, Kozuka
		Mincho's U+3042 843). A special glyph put in by such a number is drawn the same way (2026-12-12, its width in the line). */
	struct ComponentGlyph
	{
		int32		setting;	// the index of the setting that draws it
		int32		glyph;		// the glyph's ID in that setting's font
		PMString	font;		// that font as Font.name gives one: "family<tab>style"
		int32		glyphs;		// how many glyphs that font has, where asked and the font is on this computer; else -1
	};

	/** False when `drawn` is none of the document's composite fonts, or the setting or its font cannot be read; `out` is then
		left as it was. A place with no glyph of its own (-1: a paragraph's end) reads the first setting, the composite font's
		base. `askGlyphs` asks the setting's font how many glyphs it has. */
	bool ComponentOf(IDataBase* db, IPMFont* drawn, int32 glyph, ComponentGlyph& out, bool askGlyphs = false);

	/** The font one setting of a composite font draws with (text.kesGlyphs asks it for its own glyphs and features). `composite`:
		whether `drawn` is one of the document's composite fonts at all. nil when it is none, has no such setting, or the
		setting's font cannot be read - a font not on this computer comes back with its status saying so. AddRef'd. */
	IPMFont* QuerySettingFace(IDataBase* db, IPMFont* drawn, int32 setting, bool& composite);
}

#endif // __KIDMCPCharacterGlyph_h__
