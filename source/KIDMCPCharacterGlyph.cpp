//========================================================================================
//
//  KIDMCPCharacterGlyph.cpp - character.kesGlyphID / kesActualFont: see KIDMCPCharacterGlyph.h for what is read and why.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ICompositeFont.h"				// ICompositeFont, ICompFontDataSettings
#include "IDataBase.h"
#include "IDocument.h"
#include "IFontFamily.h"
#include "IFrameList.h"
#include "IFrameListComposer.h"
#include "IPMFont.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "IStyleNameTable.h"
#include "CompositeFontMgrID.h"			// IID_ICOMPOSITEFONTLIST, IID_ICOMPOSITEFONT
#include "ITextModel.h"
#include "ITextScriptUtils.h"
#include "IWaxGlyphs.h"
#include "IWaxIterator.h"
#include "IWaxLine.h"
#include "IWaxRenderData.h"
#include "IWaxRun.h"
#include "IWaxRunIterator.h"
#include "IWaxStrand.h"
#include "K2SmartPtr.h"					// K2::scoped_ptr - the wax iterator is the caller's to delete
#include "RangeData.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"				// en_Nothing
#include "TextIterator.h"
#include "Utils.h"

#include "KIDMCPCharacterGlyph.h"
#include "KIDMCPRust.h"
#include "kid/kid_glyphs.h"
#include "KIDMCPLoc.h"						// JapaneseUI - which form of a font's name the DOM gives
#include "KIDMCPScriptingDefs.h"

#include <algorithm>
#include <vector>

namespace
{
	/** The character a script object is: its story and its place. */
	bool CharacterOf(IScript* script, InterfacePtr<ITextModel>& model, int32& at)
	{
		Utils<ITextScriptUtils> textScripts;
		if (!textScripts)
			return false;
		model.reset(textScripts->QueryTextModel(script));
		if (model == nil)
			return false;
		const RangeData range = textScripts->GetScriptTextRange(script);
		at = range.Start(nil);
		return at >= 0 && at < model->TotalLength();
	}

	/** The glyph drawn for the character at `at` and the font it is drawn in, from the composed line holding it (the story composed
		first where an edit left it damaged - KIDMCPMissingGlyphs' walk). False when no composed line holds it. */
	bool Drawn(ITextModel* model, int32 at, Text::GlyphID& glyph, InterfacePtr<IPMFont>& font)
	{
		InterfacePtr<IWaxStrand> strand(static_cast<IWaxStrand*>(model->QueryStrand(kFrameListBoss, IID_IWAXSTRAND)));
		IDataBase* const db = ::GetDataBase(model);
		if (strand == nil || db == nil)
			return false;
		// COMPOSING DIRTIES THE DOCUMENT: a read leaves a clean document clean (KIDMCPTableWhere's rule).
		IDataBase::SaveRestoreModifiedState keepClean(db);
		InterfacePtr<IFrameList> frames(strand, UseDefaultIID());
		// Asked whatever the frame list says of its damage: inside an abortable step it says none after a frame was resized
		// (KIDMCPMissingGlyphs.cpp, StoryToRead).
		if (frames != nil)
		{
			InterfacePtr<IFrameListComposer> composer(frames, UseDefaultIID());
			if (composer != nil)
				composer->RecomposeThruLastFrame();
		}
		K2::scoped_ptr<IWaxIterator> iter(strand->NewWaxIterator());
		if (iter == nil)
			return false;
		int32 offset = 0;
		IWaxLine* const line = iter->GetFirstWaxLine(at, &offset);
		// An overset line holds no glyphs (KIDMCPMissingGlyphs: its parcel key invalid, its run count 0). Nor does the damaged line
		// past the first overset one: it can still name a frame and hold runs, an older composition's - another character's glyph.
		if (line == nil || !line->GetParcelKey().IsValid() || line->IsDamaged() || line->GetRunCount() == 0)
			return false;
		const int32 lineFrom = line->TextOrigin();
		if (at < lineFrom || at >= lineFrom + line->GetTextSpan())
			return false;
		// The leaf runs: warichu and tate-chu-yoko stand in the line as one run with no glyphs of its own, their text runs under it -
		// the line's own runs passed them over, and a character composed in either read as not drawn (2026-12-12; KIDMCPMissingGlyphs'
		// ReadWax). A run of the iterator's is not reference counted and stands until the next is asked for (IWaxRunIterator.h).
		K2::scoped_ptr<IWaxRunIterator> leaves(line->QueryWaxRunIterator());
		for (IWaxRun* run = (leaves != nil) ? leaves->GetFirstRun() : nil; run != nil; run = leaves->GetNextRun())
		{
			InterfacePtr<IWaxGlyphs> glyphs(run, UseDefaultIID());
			InterfacePtr<IWaxRenderData> render(run, UseDefaultIID());
			if (glyphs == nil)
				continue;
			const int32 runFrom = line->TextOrigin(run);
			if (at < runFrom || at >= runFrom + glyphs->GetCharCount())
				continue;
			int32 first = 0, count = 0;
			glyphs->MapCharsToGlyphs(at - runFrom, 1, &first, &count);
			if (count <= 0 || first < 0 || first >= glyphs->GetGlyphCount())
				return false;
			glyph = glyphs->GetGlyphAt(first);
			font.reset(render != nil ? render->QueryFont() : nil);
			// A ligature's glyph stands at its first character; the characters after it keep the font's space glyph in their
			// places, the ligature's width split among them (measured 2026-11-08, a probe: "fi" in Kozuka Mincho
			// Pr6N - 112 at f, 1 at i; ligatures off - f 71, i 74, a space 1). Such a place reads the ligature's glyph.
			// Which places those are is rust/kid-glyphs' to say, as for text.kesGlyphs (kid_glyphs_clusters): white space the font
			// draws with its space glyph - a tab, an em space it has no glyph of its own for - is no part of the ligature before
			// it and reads the glyph it is drawn with (2026-12-19: "fi" and a tab in Minion Pro read 277, 277, 277).
			if (font != nil)
			{
				const Text::GlyphID space = font->GetGlyphID(UTF32TextChar(0x20));
				const int32 glyphCount = glyphs->GetGlyphCount(), charCount = glyphs->GetCharCount();
				TextIterator asked(model, at);
				if (glyph == space && font->GetGlyphID(*asked) != space && first > 0 && charCount > 0 && charCount <= model->TotalLength() - runFrom)
				{
					const size_t glyphTotal = static_cast<size_t>(glyphCount), charTotal = static_cast<size_t>(charCount);
					std::vector<int32_t> ids(glyphTotal), own(charTotal), ownVertical(charTotal);
					std::vector<uint32_t> from(glyphTotal), count(glyphTotal), chars(charTotal);
					TextIterator character(model, runFrom);
					for (size_t c = 0; c < charTotal; ++c, ++character)
					{
						chars[c] = (*character).GetValue();
						own[c] = static_cast<int32_t>(font->GetGlyphID(*character));
						ownVertical[c] = static_cast<int32_t>(font->GetGlyphID(*character, kTrue));
					}
					for (int32 g = 0; g < glyphCount; ++g)
					{
						int32 charOffset = 0, mapped = 0;
						glyphs->MapGlyphsToChars(g, 1, &charOffset, &mapped);
						charOffset = std::max<int32>(0, std::min(charOffset, charCount));
						mapped = std::max<int32>(0, std::min(mapped, charCount - charOffset));
						ids[static_cast<size_t>(g)] = static_cast<int32_t>(glyphs->GetGlyphAt(g));
						from[static_cast<size_t>(g)] = static_cast<uint32_t>(charOffset);
						count[static_cast<size_t>(g)] = static_cast<uint32_t>(mapped);
					}
					KIDMCPRust::Answer places(::kid_glyphs_clusters(&ids[0], &from[0], &count[0], glyphTotal, &chars[0], &own[0], &ownVertical[0],
						charTotal, static_cast<int32_t>(space)));
					const int64 place = at - runFrom;
					while (places.Ok() && places.IntsLeft() >= 4)
					{
						const int64 charFrom = places.NextInt(), charSpan = places.NextInt(), glyphFrom = places.NextInt(), glyphSpan = places.NextInt();
						if (place < charFrom || place >= charFrom + charSpan)
							continue;
						if (place > charFrom && glyphSpan > 0 && glyphFrom >= 0 && glyphFrom < glyphCount)
							glyph = glyphs->GetGlyphAt(static_cast<int32>(glyphFrom));
						break;
					}
				}
			}
			return true;
		}
		return false;
	}

	ScriptData Nothing()
	{
		ScriptData out;
		out.SetEnumeration(ScriptID(en_Nothing));
		return out;
	}

}	// anonymous namespace


/* ComponentOf
   The composite font is found among the document's by the run's font's family name - the run's own font is the composite font
   itself (measured 2026-11-08: "GL-Comp" and an empty style, for an A and a U+3042 alike). The setting is the one the glyph's
   number names: what the composer drew with, whatever the character - a special glyph's character is a place holder, of no
   setting's range. How a composite font is listed and its settings read: SnpPerformCompFont.cpp.
*/
bool KIDMCPCharacterGlyph::ComponentOf(IDataBase* db, IPMFont* drawn, int32 glyph, ComponentGlyph& out, bool askGlyphs)
{
	if (db == nil || drawn == nil)
		return false;
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	InterfacePtr<IStyleNameTable> composites(doc != nil ? doc->GetDocWorkSpace() : UIDRef(nil, kInvalidUID), IID_ICOMPOSITEFONTLIST);
	if (composites == nil)
		return false;
	PMString family;
	drawn->AppendFamilyNameNative(family);
	for (int32 i = 0; i < composites->GetNumStyles(); ++i)
	{
		InterfacePtr<ICompositeFont> composite(db, composites->GetNthStyle(i), IID_ICOMPOSITEFONT);
		if (composite == nil || (composite->GetNativeFontFamilyName() != family && composite->GetFontFamilyName() != family))
			continue;
		const int32 index = (glyph > 0) ? (glyph >> 16) : 0;
		if (index >= composite->GetCharClassLength())
			return false;
		// The setting comes with a reference of its own (SnpPerformCompFont.cpp takes each into an InterfacePtr).
		InterfacePtr<ICompFontDataSettings> setting(composite->GetCharClass(index));
		const UID fontUID = (setting != nil) ? setting->GetFontUID() : kInvalidUID;
		if (fontUID == kInvalidUID || !db->IsValidUID(fontUID))
			return false;
		// The font of a setting is in the composite font's own database (SnpPerformCompFont.cpp ReportCompFontData).
		InterfacePtr<IFontFamily> font(db, fontUID, UseDefaultIID());
		if (font == nil)
			return false;
		const PMString style = setting->GetFontStyle();
		out.setting = index;
		out.glyph = (glyph > 0) ? (glyph & 0xFFFF) : glyph;
		// (IFontFamily::QueryFace: "check for nil and FontStatus() == IPMFont::kFontInstalled to see if the font is installed".)
		InterfacePtr<IPMFont> face(font->QueryFace(style));
		const bool installed = (face != nil && face->GetFontStatus() == IPMFont::kFontInstalled);
		// Font.name's form IN THE INTERFACE'S LANGUAGE, as GetActualFont names a plain font (2026-12-19: an English InDesign
		// answered a Japanese font's native family name here - app.fonts takes that name, but the Font it gives back is named
		// by its roman name, as appliedFont.name is; the plain font's name had been put right on 2026-12-17, this one not).
		const bool native = KIDMCPLoc::JapaneseUI();
		PMString family, styleName;
		if (installed)
		{
			if (native)
			{
				face->AppendFamilyNameNative(family);
				face->AppendStyleNameNative(styleName);
			}
			else
			{
				face->AppendFamilyName(family);
				face->AppendStyleName(styleName);
			}
		}
		if (family.empty())
			family = native ? font->GetFamilyNameNative() : font->GetFamilyName();
		if (styleName.empty())
			styleName = style;
		out.font = family;
		out.font.Append(PMString("\t"));
		out.font.Append(styleName);
		out.glyphs = (askGlyphs && installed) ? face->GetNumGlyphs() : -1;
		return true;
	}
	return false;
}


IPMFont* KIDMCPCharacterGlyph::QuerySettingFace(IDataBase* db, IPMFont* drawn, int32 setting, bool& composite)
{
	composite = false;
	if (db == nil || drawn == nil || setting < 0)
		return nil;
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	InterfacePtr<IStyleNameTable> composites(doc != nil ? doc->GetDocWorkSpace() : UIDRef(nil, kInvalidUID), IID_ICOMPOSITEFONTLIST);
	if (composites == nil)
		return nil;
	PMString family;
	drawn->AppendFamilyNameNative(family);
	for (int32 i = 0; i < composites->GetNumStyles(); ++i)
	{
		// Found as ComponentOf finds it: by the run's font's family name.
		InterfacePtr<ICompositeFont> font(db, composites->GetNthStyle(i), IID_ICOMPOSITEFONT);
		if (font == nil || (font->GetNativeFontFamilyName() != family && font->GetFontFamilyName() != family))
			continue;
		composite = true;
		if (setting >= font->GetCharClassLength())
			return nil;
		InterfacePtr<ICompFontDataSettings> settings(font->GetCharClass(setting));
		const UID fontUID = (settings != nil) ? settings->GetFontUID() : kInvalidUID;
		if (fontUID == kInvalidUID || !db->IsValidUID(fontUID))
			return nil;
		InterfacePtr<IFontFamily> familyOfSetting(db, fontUID, UseDefaultIID());
		return (familyOfSetting != nil) ? familyOfSetting->QueryFace(settings->GetFontStyle()) : nil;
	}
	return nil;
}


ErrorCode KIDMCPCharacterGlyph::GetGlyphID(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	int32 at = 0;
	if (!CharacterOf(script, model, at))
	{
		why = "kesGlyphID is read of a character of a story";
		return kFailure;
	}
	Text::GlyphID glyph = 0;
	InterfacePtr<IPMFont> font;
	ScriptData out;
	if (Drawn(model, at, glyph, font))
	{
		// In a composite font: the ID in the font that draws it - kesActualFont's (ComponentGlyph).
		ComponentGlyph component;
		if (font != nil && glyph > 0xFFFF && ComponentOf(::GetDataBase(model), font, glyph, component))
			glyph = component.glyph;
		out.SetInt32(static_cast<int32>(glyph));
	}
	else
		out = Nothing();
	data->AppendReturnData(script, ScriptID(p_KIDMCPCharGlyphID), out);
	return kSuccess;
}


ErrorCode KIDMCPCharacterGlyph::GetActualFont(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	int32 at = 0;
	if (!CharacterOf(script, model, at))
	{
		why = "kesActualFont is read of a character of a story";
		return kFailure;
	}
	Text::GlyphID glyph = 0;
	InterfacePtr<IPMFont> font;
	ScriptData out;
	if (Drawn(model, at, glyph, font) && font != nil)
	{
		// BY THE GLYPH, NOT BY THE CHARACTER (2026-12-12): read from the character's class, a special glyph put in by the roman
		//  setting's number named the kanji font - its character is a place holder (U+001A), of no setting's range.
		ComponentGlyph component;
		PMString name;
		if (ComponentOf(::GetDataBase(model), font, glyph, component))
			name = component.font;
		if (name.empty())
		{
			// Font.name's form: the family, a tab, the style - as appliedFont.name gives them, IN THE INTERFACE'S LANGUAGE: the
			// native names on a Japanese InDesign (measured 2026-11-08: Kozuka Mincho's Japanese family name, a tab, "R" -
			// AppendFamilyName gave the English one), the roman ones on any other (2026-12-17, a tryout on an English InDesign
			// 21.6.1: appliedFont.name read "Kozuka Gothic Pr6N<tab>B", and this answered with the Japanese family name).
			PMString style;
			if (KIDMCPLoc::JapaneseUI())
			{
				font->AppendFamilyNameNative(name);
				font->AppendStyleNameNative(style);
			}
			else
			{
				font->AppendFamilyName(name);
				font->AppendStyleName(style);
			}
			// Never a tab with nothing after it: that is no font's name, and a script hands the answer back to appliedFont (an
			// appliedFont of such a name was among the last calls before InDesign stopped, 2026-11-08 - not pinned down).
			if (!style.empty())
			{
				name.Append(PMString("\t"));
				name.Append(style);
			}
		}
		name.SetTranslatable(kFalse);
		out.SetPMString(name);
	}
	else
		out = Nothing();
	data->AppendReturnData(script, ScriptID(p_KIDMCPActualFont), out);
	return kSuccess;
}

// End, KIDMCPCharacterGlyph.cpp.
