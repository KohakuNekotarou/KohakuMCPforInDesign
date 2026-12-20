//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - text.kesGlyphs and text.kesGlyphSubstitutions; font.kesGlyphAccess and
//  font.kesGlyphsOf (KIDMCPGlyphRuns.h).
//
//  A line's leaf runs are read one by one: each glyph with the characters the wax maps it to, in the font that draws it.
//  rust/kid-glyphs gathers a run's glyphs into places (kid_glyphs_clusters: a ligature of a run that keeps one glyph for one
//  character takes in the space glyphs standing for its other characters) and says what a place is (kid_glyphs_classify)
//  from what the font answers: each character's own glyph, the character a glyph is the own glyph of, and the characters
//  and features that reach a glyph.
//
//  THE FONT IS ASKED ONLY WHERE A PLACE IS NOT PLAIN, and only once for a glyph (Face): GetAllOTGlyphAccess walks the font's
//   substitution tables.
//  A FONT IS ASKED ABOUT A GLYPH ONLY WHEN IT IS ON THIS COMPUTER AND THE GLYPH IS ONE OF ITS OWN (IsDefinedAndValidGlyph).
//  A COMPOSITE FONT'S RUN IS READ SETTING BY SETTING: its glyph numbers carry the setting that draws each
//   (KIDMCPCharacterGlyph.h), and the own glyphs, the space glyph and the features are that setting's font's.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDataBase.h"
#include "IGlyphUtils.h"
#include "IPMFont.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ITextModel.h"
#include "ITextScriptUtils.h"
#include "IWaxGlyphs.h"
#include "IWaxIterator.h"
#include "IWaxLine.h"
#include "IWaxRenderData.h"
#include "IWaxRun.h"
#include "IWaxRunIterator.h"
#include "IWaxStrand.h"
#include "K2SmartPtr.h"				// K2::scoped_ptr - the wax iterators are the caller's to delete
#include "OTFeature.h"
#include "RangeData.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"			// en_Nothing, c_Text
#include "TextChar.h"				// kTextChar_TableContinued
#include "TextID.h"					// kFrameListBoss
#include "TextIterator.h"
#include "Utils.h"

#include "KIDMCPCharacterGlyph.h"	// QuerySettingFace
#include "KIDMCPFormulaText.h"		// QueryOwnText
#include "KIDMCPGlyphRuns.h"
#include "KIDMCPRust.h"
#include "KIDMCPTableWhere.h"		// ComposeThrough
#include "KIDMCPWordCount.h"		// IsInAFrame
#include "kid/kid_glyphs.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{
	const int32 kMostCharacters = 100000;	///< of a text in one reading, as text.kesAki
	const size_t kMostPlaces = 20000;		///< rows of one answer: an ExtendScript array much longer is slow to hand over
	const size_t kMostAccesses = 64;		///< ways to a glyph that are kept

	// The lists handed to rust/kid-glyphs are in its own number types (int32_t, uint32_t): the SDK's int32 is a long.

	ScriptData Nothing()
	{
		ScriptData out;
		out.SetEnumeration(ScriptID(en_Nothing));
		return out;
	}

	/** Code points as a string a script reads; what is no character of its own (half a surrogate pair) as U+FFFD. */
	ScriptData Characters(const std::vector<uint32_t>& chars)
	{
		WideString wide;
		for (size_t i = 0; i < chars.size(); ++i)
		{
			const uint32 c = chars[i];
			wide.Append(UTF32TextChar((c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) ? 0xFFFD : c));
		}
		ScriptData out;
		out.SetWideString(wide);
		return out;
	}

	ScriptData Numbers(const std::vector<int32_t>& numbers)
	{
		ScriptListData list;
		for (size_t i = 0; i < numbers.size(); ++i)
			list.push_back(ScriptData(static_cast<int32>(numbers[i])));
		return ScriptData(list);
	}

	ScriptData Words(const std::vector<std::string>& words)
	{
		ScriptListData list;
		for (size_t i = 0; i < words.size(); ++i)
		{
			PMString word;
			word.SetUTF8String(words[i]);
			word.SetTranslatable(kFalse);
			list.push_back(ScriptData(word));
		}
		return ScriptData(list);
	}

	/** An OpenType feature as a script reads it: its tag, and its choice where that is not the first ("aalt:2"). */
	std::string Feature(const OneOTFeature& feature)
	{
		const char* const tag = reinterpret_cast<const char*>(&feature.fFeature);
		std::string out;
		for (int32 i = 0; i < 4; ++i)
			out += (tag[i] > 32 && tag[i] < 127) ? tag[i] : '?';
		if (feature.fChoice != 1)
			out += ":" + std::to_string(feature.fChoice);
		return out;
	}

	/** One way a font reaches a glyph. */
	struct Access
	{
		std::vector<uint32_t>			chars;
		std::vector<std::string>	features;
		bool						aalt;		// only the aalt feature leads there
	};

	/** What a font says of one of its glyphs. */
	struct GlyphFacts
	{
		GlyphFacts() : read(false), asked(false), valid(false), owner(0) {}
		bool				read, asked, valid;
		uint32				owner;				// the character it is the own glyph of; 0: none
		std::vector<Access>	accesses;
	};

	/** A font that draws glyphs, and what it was asked so far. */
	class Face
	{
	public:
		/** Takes the caller's reference of font (nil: no font to ask). */
		explicit Face(IPMFont* font) : fFont(font), fSpace(-1)
		{
			fInstalled = fFont != nil && fFont->GetFontStatus() == IPMFont::kFontInstalled;
			if (fInstalled)
				fSpace = static_cast<int32>(fFont->GetGlyphID(UTF32TextChar(0x20)));
		}

		bool Installed() const { return fInstalled; }
		int32 Space() const { return fSpace; }
		IPMFont* Font() const { return fFont; }

		/** The character's own glyph; -1 where the font cannot be asked. */
		int32 Own(uint32 c, bool vertical)
		{
			std::map<uint32, int32>& known = vertical ? fOwnVertical : fOwn;
			const std::map<uint32, int32>::const_iterator found = known.find(c);
			if (found != known.end())
				return found->second;
			const int32 glyph = (fInstalled && c <= 0x10FFFF) ? static_cast<int32>(fFont->GetGlyphID(UTF32TextChar(c), vertical ? kTrue : kFalse)) : -1;
			known[c] = glyph;
			return glyph;
		}

		/** What the font says of a glyph; the ways to it are asked only with withAccess. */
		const GlyphFacts& Glyph(int32 glyph, bool withAccess)
		{
			GlyphFacts& facts = fGlyphs[glyph];
			if (!facts.read)
			{
				facts.read = true;
				facts.valid = fInstalled && glyph >= 0 && glyph < fFont->GetNumGlyphs() && fFont->IsDefinedAndValidGlyph(glyph);
				Utils<IGlyphUtils> glyphUtils;
				if (facts.valid && glyphUtils.Exists())
				{
					// A ligature answers its first character here (measured): an owner is a character whose own glyph this is.
					const uint32 c = glyphUtils->GetUnicodeForGlyphID(fFont, glyph).GetValue();
					if (c != 0 && (Own(c, false) == glyph || Own(c, true) == glyph))
						facts.owner = c;
				}
			}
			if (withAccess && !facts.asked)
			{
				facts.asked = true;
				K2Vector<GlyphAccessData> all;
				if (facts.valid && fFont->GetAllOTGlyphAccess(glyph, all))
				{
					for (int32 a = 0; a < all.size() && facts.accesses.size() < kMostAccesses; ++a)
					{
						Access access;
						for (int32 c = 0; c < all[a].fTextChars.CharCount(); ++c)
							access.chars.push_back(all[a].fTextChars.GetChar(c).GetValue());
						access.aalt = all[a].fFeatureList.size() > 0;
						for (int32 f = 0; f < all[a].fFeatureList.size(); ++f)
						{
							access.features.push_back(Feature(all[a].fFeatureList[f]));
							if (access.features.back().compare(0, 4, "aalt") != 0)
								access.aalt = false;
						}
						if (!access.chars.empty())
							facts.accesses.push_back(access);
					}
				}
			}
			return facts;
		}

	private:
		Face(const Face&);
		Face& operator=(const Face&);

		InterfacePtr<IPMFont>			fFont;
		bool							fInstalled;
		int32							fSpace;
		std::map<uint32, int32>			fOwn, fOwnVertical;
		std::map<int32, GlyphFacts>		fGlyphs;
	};

	/** The faces the runs of one reading are drawn with. */
	class Faces
	{
	public:
		explicit Faces(IDataBase* db) : fDB(db) {}
		~Faces()
		{
			for (size_t i = 0; i < fAll.size(); ++i)
				delete fAll[i];
			for (size_t i = 0; i < fHeld.size(); ++i)
				fHeld[i]->Release();
		}

		/** The face that draws a glyph of a run in runFont, and the glyph's ID in it written back to glyph. */
		Face* Of(IPMFont* runFont, int32& glyph)
		{
			RunFont& run = fRuns[runFont];
			if (!run.read)
			{
				run.read = true;
				if (runFont != nil)
				{
					runFont->AddRef();				// the key stays this font's for as long as the reading lasts
					fHeld.push_back(runFont);
				}
				bool composite = false;
				IPMFont* const first = KIDMCPCharacterGlyph::QuerySettingFace(fDB, runFont, 0, composite);
				run.composite = composite;
				if (composite)
					run.settings[0] = Keep(first);
				else
				{
					if (first != nil)
						first->Release();
					if (runFont != nil)
						runFont->AddRef();
					run.self = Keep(runFont);
				}
			}
			if (!run.composite)
				return run.self;
			const int32 setting = (glyph > 0) ? (glyph >> 16) : 0;
			if (glyph > 0)
				glyph &= 0xFFFF;
			const std::map<int32, Face*>::const_iterator found = run.settings.find(setting);
			if (found != run.settings.end())
				return found->second;
			bool composite = false;
			Face* const face = Keep(KIDMCPCharacterGlyph::QuerySettingFace(fDB, runFont, setting, composite));
			run.settings[setting] = face;
			return face;
		}

		/** A font asked by itself (font.kesGlyphAccess). */
		Face* Alone(IPMFont* font)
		{
			if (font != nil)
				font->AddRef();
			return Keep(font);
		}

	private:
		struct RunFont
		{
			RunFont() : read(false), composite(false), self(nil) {}
			bool					read, composite;
			Face*					self;
			std::map<int32, Face*>	settings;
		};

		Face* Keep(IPMFont* adopted)
		{
			fAll.push_back(new Face(adopted));
			return fAll.back();
		}

		Faces(const Faces&);
		Faces& operator=(const Faces&);

		IDataBase*					fDB;
		std::map<IPMFont*, RunFont>	fRuns;
		std::vector<Face*>			fAll;
		std::vector<IPMFont*>		fHeld;
	};

	/** What is drawn for characters of the story: glyphs (in face) for count characters from at. */
	struct Place
	{
		Place() : at(0), count(0), added(0), face(nil) {}
		TextIndex				at;
		int32					count;
		std::vector<uint32_t>		chars;
		std::vector<int32_t>		glyphs;
		int32					added;		// of glyphs, the last ones the line break put there: its hyphen
		Face*					face;
	};

	/** The places of one composed line, in the order of its runs. */
	void ReadLine(IWaxLine* line, ITextModel* model, Faces& faces, std::vector<Place>& places)
	{
		const size_t before = places.size();
		K2::scoped_ptr<IWaxRunIterator> leaves(line->QueryWaxRunIterator());
		for (IWaxRun* run = (leaves != nil) ? leaves->GetFirstRun() : nil; run != nil; run = leaves->GetNextRun())
		{
			InterfacePtr<IWaxGlyphs> glyphs(run, UseDefaultIID());
			InterfacePtr<IWaxRenderData> render(run, UseDefaultIID());
			if (glyphs == nil)
				continue;
			const int32 glyphCount = glyphs->GetGlyphCount(), charCount = glyphs->GetCharCount();
			const TextIndex runFrom = line->TextOrigin(run);
			if (glyphCount < 1 || charCount < 1 || runFrom < 0 || charCount > model->TotalLength() - runFrom)
				continue;
			std::vector<uint32_t> chars;
			chars.reserve(static_cast<size_t>(charCount));
			TextIterator character(model, runFrom);
			for (int32 c = 0; c < charCount; ++c, ++character)
				chars.push_back((*character).GetValue());

			InterfacePtr<IPMFont> font((render != nil) ? render->QueryFont() : nil);
			const size_t n = static_cast<size_t>(glyphCount);
			std::vector<int32_t> ids(n);
			std::vector<uint32_t> from(n), count(n);
			std::vector<Face*> face(n);
			for (int32 g = 0; g < glyphCount; ++g)
			{
				int32 charOffset = 0, mapped = 0;
				glyphs->MapGlyphsToChars(g, 1, &charOffset, &mapped);
				charOffset = std::max<int32>(0, std::min(charOffset, charCount));
				mapped = std::max<int32>(0, std::min(mapped, charCount - charOffset));
				int32 id = static_cast<int32>(glyphs->GetGlyphAt(g));
				face[static_cast<size_t>(g)] = faces.Of(font, id);
				ids[static_cast<size_t>(g)] = id;
				from[static_cast<size_t>(g)] = static_cast<uint32_t>(charOffset);
				count[static_cast<size_t>(g)] = static_cast<uint32_t>(mapped);
			}

			// Face by face (a composite font's settings): the own glyphs and the space glyph are the face's.
			for (size_t g0 = 0; g0 < n;)
			{
				size_t g1 = g0 + 1;
				while (g1 < n && face[g1] == face[g0])
					++g1;
				Face* const drawnBy = face[g0];
				uint32_t low = from[g0], high = from[g0] + count[g0];
				for (size_t g = g0; g < g1; ++g)
				{
					low = std::min(low, from[g]);
					high = std::max(high, from[g] + count[g]);
				}
				std::vector<uint32_t> partFrom(g1 - g0);
				for (size_t g = g0; g < g1; ++g)
					partFrom[g - g0] = from[g] - low;
				std::vector<int32_t> own, ownVertical;
				for (uint32_t c = low; c < high; ++c)
				{
					own.push_back(drawnBy->Own(chars[c], false));
					ownVertical.push_back(drawnBy->Own(chars[c], true));
				}
				KIDMCPRust::Answer answer(::kid_glyphs_clusters(&ids[g0], &partFrom[0], &count[g0], g1 - g0,
					(high > low) ? &chars[low] : nullptr, own.empty() ? nullptr : &own[0], ownVertical.empty() ? nullptr : &ownVertical[0],
					static_cast<size_t>(high - low), static_cast<int32_t>(drawnBy->Space())));
				while (answer.Ok() && answer.IntsLeft() >= 4)
				{
					const size_t charFrom = static_cast<size_t>(answer.NextInt()) + low, charSpan = static_cast<size_t>(answer.NextInt());
					const size_t glyphFrom = static_cast<size_t>(answer.NextInt()) + g0, glyphSpan = static_cast<size_t>(answer.NextInt());
					if (charFrom + charSpan > chars.size() || glyphFrom + glyphSpan > n)
						continue;
					Place place;
					place.at = runFrom + static_cast<int32>(charFrom);
					place.count = static_cast<int32>(charSpan);
					place.chars.assign(chars.begin() + charFrom, chars.begin() + charFrom + charSpan);
					place.glyphs.assign(ids.begin() + glyphFrom, ids.begin() + glyphFrom + glyphSpan);
					place.face = drawnBy;
					places.push_back(place);
				}
				g0 = g1;
			}
		}
		// A word broken at the line's end: the hyphen InDesign draws there is no character of the story, and stands in the wax
		// with the character before the break (measured 2026-12-19: "interna-" in Minion Pro - the a's glyphs 66 and 14).
		if (line->LineEndsWithHyphen() && places.size() > before)
		{
			size_t last = before;
			for (size_t p = before + 1; p < places.size(); ++p)
				if (places[p].at + places[p].count >= places[last].at + places[last].count)
					last = p;
			Place& place = places[last];
			if (place.glyphs.size() > 1 && place.face != nil && !place.chars.empty())
			{
				const int32_t end = place.glyphs.back();
				const bool hyphen = end > 0 && (end == place.face->Own(0x2D, false) || end == place.face->Own(0x2010, false));
				if (hyphen && end != place.face->Own(place.chars.back(), false))
					place.added = 1;
			}
		}
	}

	/** The places of every laid-out line that reaches into [first, end), composed first where an edit left the story; the
		document is not marked changed. False with why when the story was never composed. */
	bool ReadText(ITextModel* model, TextIndex first, TextIndex end, Faces& faces, std::vector<Place>& places, std::string& why)
	{
		IDataBase::SaveRestoreModifiedState keepClean(::GetDataBase(model));
		KIDMCPTableWhere::ComposeThrough(model, std::min<TextIndex>(end, model->TotalLength() - 1));
		InterfacePtr<IWaxStrand> strand(static_cast<IWaxStrand*>(model->QueryStrand(kFrameListBoss, IID_IWAXSTRAND)));
		K2::scoped_ptr<IWaxIterator> iterator(strand != nil ? strand->NewWaxIterator() : nil);
		if (iterator == nil)
		{
			why = "this story has never been composed";
			return false;
		}
		int32 offset = 0;
		for (IWaxLine* line = iterator->GetFirstWaxLine(first, &offset); line != nil; line = iterator->GetNextWaxLine())
		{
			const TextIndex lineFrom = line->TextOrigin(), lineTo = lineFrom + line->GetTextSpan();
			if (lineFrom >= end)
				break;
			// Laid out nowhere, or the damaged rest past the first overset line - an older composition's glyphs (text.kesAki
			// reads the same lines: KIDMCPAki.cpp).
			if (!line->GetParcelKey().IsValid() || line->IsDamaged() || lineTo <= first)
				continue;
			ReadLine(line, model, faces, places);
			if (lineTo >= end)
				break;
		}
		return true;
	}

	/** The text a script object stands for, with what a reading refuses. everyThread: a Story is read with its tables' cells
		and its footnotes - every story thread of its text model - and not its own text alone. */
	bool OwnText(IScript* script, const char* name, bool everyThread, InterfacePtr<ITextModel>& model, TextIndex& first, int32& count, std::string& why)
	{
		int32 from = 0;
		model.reset(KIDMCPFormulaText::QueryOwnText(script, from, count));
		first = from;
		// A Story itself: its cells' and footnotes' text stands in its text model after its own.
		InterfacePtr<ITextModel> story(script, UseDefaultIID());
		if (everyThread && story != nil && model != nil)
		{
			first = 0;
			count = model->TotalLength();
		}
		if (model == nil || ::GetDataBase(model) == nil || first < 0 || count < 0 || count > model->TotalLength() - first)
		{
			why = std::string(name) + " is read of text - a story, a story's texts[0], a paragraph, a line, a cell's text, a run of characters";
			return false;
		}
		// The XML backing store's stories stand in no frame, and have no wax to read (KIDMCPWordCount.h).
		if (!KIDMCPWordCount::IsInAFrame(model))
		{
			why = std::string("this text is in no text frame (an XML story not placed yet, for one) - ") + name + " reads text that is laid out";
			return false;
		}
		if (count > kMostCharacters)
		{
			why = "the text has " + std::to_string(count) + " characters: " + std::to_string(kMostCharacters) + " at the most in one reading - a part of it at a time";
			return false;
		}
		return true;
	}

	/** The decomposition of code points - canonical (NormalizationD) or compatibility (NormalizationKD); themselves where
		Windows cannot normalize them. */
	void Decomposed(const std::vector<uint32_t>& in, std::vector<uint32_t>& out, NORM_FORM form)
	{
		out = in;
		std::wstring wide;
		for (size_t i = 0; i < in.size(); ++i)
		{
			const uint32 c = in[i];
			if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
				return;
			if (c >= 0x10000)
			{
				wide += static_cast<wchar_t>(0xD800 + ((c - 0x10000) >> 10));
				wide += static_cast<wchar_t>(0xDC00 + ((c - 0x10000) & 0x3FF));
			}
			else
				wide += static_cast<wchar_t>(c);
		}
		if (wide.empty())
			return;
		const int need = ::NormalizeString(form, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0);
		if (need <= 0)
			return;
		std::vector<wchar_t> buffer(static_cast<size_t>(need) + 8);
		const int got = ::NormalizeString(form, wide.c_str(), static_cast<int>(wide.size()), &buffer[0], static_cast<int>(buffer.size()));
		if (got <= 0)
			return;
		out.clear();
		for (int i = 0; i < got; ++i)
		{
			const uint32 unit = static_cast<uint16>(buffer[static_cast<size_t>(i)]);
			if (unit >= 0xD800 && unit <= 0xDBFF && i + 1 < got)
			{
				const uint32 next = static_cast<uint16>(buffer[static_cast<size_t>(i) + 1]);
				if (next >= 0xDC00 && next <= 0xDFFF)
				{
					out.push_back(0x10000 + ((unit - 0xD800) << 10) + (next - 0xDC00));
					++i;
					continue;
				}
			}
			out.push_back(unit);
		}
	}

	/** One row of text.kesGlyphSubstitutions. */
	struct Row
	{
		TextIndex					at;
		int32						count;
		int32						kind;
		std::vector<int32_t>			glyphs;
		std::vector<std::string>	features;
		std::vector<uint32_t>			owners;		// empty where a glyph is no character's own
		Face*						face;
	};

	const char* KindName(int32 kind)
	{
		switch (kind)
		{
			case KID_GLYPH_LIGATURE:		return "ligature";
			case KID_GLYPH_ALTERNATE:		return "alternate";
			case KID_GLYPH_CASE:			return "case";
			case KID_GLYPH_ID:				return "glyph ID";
			case KID_GLYPH_VARIATION:		return "variation";
			case KID_GLYPH_OTHER_CHARACTER:	return "other character";
			case KID_GLYPH_COMPOSED:		return "composed";
			default:						return "unexplained";
		}
	}

	template <typename T> const T* Data(const std::vector<T>& list)
	{
		return list.empty() ? nullptr : &list[0];
	}

	/** What a place is; false for one with nothing to tell (its characters' own glyphs, white space, nothing drawn), and
		for one whose font cannot be asked. */
	bool Explain(const Place& place, Row& row)
	{
		Face* const face = place.face;
		if (face == nil || !face->Installed() || place.count < 1 || place.added < 0 || place.glyphs.size() <= static_cast<size_t>(place.added))
			return false;
		// Judged without what the line break added.
		const std::vector<int32_t> drawn(place.glyphs.begin(), place.glyphs.end() - place.added);
		std::vector<int32_t> own, ownVertical;
		for (size_t c = 0; c < place.chars.size(); ++c)
		{
			own.push_back(face->Own(place.chars[c], false));
			ownVertical.push_back(face->Own(place.chars[c], true));
		}
		if (::kid_glyphs_is_plain(Data(place.chars), Data(own), Data(ownVertical), place.chars.size(), Data(drawn), drawn.size()) != 0)
			return false;

		std::vector<uint32_t> owners, ownersDecomposed, charsDecomposed, accessChars, accessLengths;
		std::vector<uint8_t> accessAalt;
		bool owned = true;
		for (size_t g = 0; g < drawn.size(); ++g)
		{
			owners.push_back(face->Glyph(drawn[g], false).owner);
			owned = owned && owners.back() != 0;
		}
		Decomposed(place.chars, charsDecomposed, NormalizationKD);
		bool canonical = false;
		if (owned)
		{
			Decomposed(owners, ownersDecomposed, NormalizationKD);
			std::vector<uint32_t> charsCanonical, ownersCanonical;
			Decomposed(place.chars, charsCanonical, NormalizationD);
			Decomposed(owners, ownersCanonical, NormalizationD);
			canonical = charsCanonical == ownersCanonical;
		}
		const std::vector<Access>* accesses = nil;
		if (drawn.size() == 1)
		{
			accesses = &face->Glyph(drawn[0], true).accesses;
			for (size_t a = 0; a < accesses->size(); ++a)
			{
				const Access& access = (*accesses)[a];
				accessChars.insert(accessChars.end(), access.chars.begin(), access.chars.end());
				accessLengths.push_back(static_cast<uint32_t>(access.chars.size()));
				accessAalt.push_back(access.aalt ? 1 : 0);
			}
		}
		KidGlyphPlace asked;
		asked.chars = Data(place.chars);
		asked.char_count = place.chars.size();
		asked.chars_kd = Data(charsDecomposed);
		asked.chars_kd_count = charsDecomposed.size();
		asked.glyphs = Data(drawn);
		asked.glyph_count = drawn.size();
		asked.own = Data(own);
		asked.own_vertical = Data(ownVertical);
		asked.owners = Data(owners);
		asked.owners_kd = Data(ownersDecomposed);
		asked.owners_kd_count = ownersDecomposed.size();
		asked.access_chars = Data(accessChars);
		asked.access_lengths = Data(accessLengths);
		asked.access_aalt = Data(accessAalt);
		asked.access_count = accessLengths.size();
		asked.canonical = canonical ? 1 : 0;
		int32_t picked = -1;
		const int32 kind = ::kid_glyphs_classify(&asked, &picked);
		if (kind <= KID_GLYPH_OWN)
			return false;
		row.at = place.at;
		row.count = place.count;
		row.kind = kind;
		row.glyphs = drawn;
		row.features.clear();
		// Every way the font names for these characters - the one picked and its like: a superior a is the ordinal's glyph too,
		// and the font cannot say which of the two the text asked for.
		if (accesses != nil && picked >= 0 && static_cast<size_t>(picked) < accesses->size())
		{
			const Access& said = (*accesses)[static_cast<size_t>(picked)];
			for (size_t a = 0; a < accesses->size(); ++a)
			{
				const Access& other = (*accesses)[a];
				if (other.aalt != said.aalt || other.chars != said.chars)
					continue;
				for (size_t f = 0; f < other.features.size(); ++f)
					if (std::find(row.features.begin(), row.features.end(), other.features[f]) == row.features.end())
						row.features.push_back(other.features[f]);
			}
		}
		row.owners = owned ? owners : std::vector<uint32_t>();
		row.face = face;
		return true;
	}
}	// anonymous namespace


ErrorCode KIDMCPGlyphRuns::Glyphs(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	TextIndex first = 0;
	int32 count = 0;
	if (!OwnText(script, "kesGlyphs", false, model, first, count, why))
		return kInvalidParameterError;
	ScriptListData all;
	if (count > 0)
	{
		const TextIndex end = first + count;
		std::vector<Place> places;
		Faces faces(::GetDataBase(model));
		if (!ReadText(model, first, end, faces, places, why))
			return kFailure;
		// 0: laid out nowhere; 1: drawn with these glyphs (none: inside a ligature, or nothing drawn).
		std::vector<char> told(static_cast<size_t>(count), 0);
		std::vector<std::vector<int32_t> > drawn(static_cast<size_t>(count));
		for (size_t p = 0; p < places.size(); ++p)
		{
			const Place& place = places[p];
			for (int32 c = 0; c < place.count; ++c)
			{
				const TextIndex at = place.at + c;
				if (at < first || at >= end)
					continue;
				told[static_cast<size_t>(at - first)] = 1;
				if (c == 0)
					for (size_t g = 0; g < place.glyphs.size(); ++g)
						if (place.glyphs[g] >= 0)
							drawn[static_cast<size_t>(at - first)].push_back(place.glyphs[g]);
			}
		}
		// As text.characters counts: a table stands in its story as an anchor and one more character a further row, and
		// the DOM shows the anchor alone.
		TextIterator character(model, first);
		for (int32 i = 0; i < count; ++i, ++character)
		{
			if ((*character).GetValue() == static_cast<uint32>(kTextChar_TableContinued))
				continue;
			all.push_back(told[static_cast<size_t>(i)] ? Numbers(drawn[static_cast<size_t>(i)]) : Nothing());
		}
	}
	data->AppendReturnData(script, propID, ScriptData(all));
	return kSuccess;
}


ErrorCode KIDMCPGlyphRuns::Substitutions(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	TextIndex first = 0;
	int32 count = 0;
	Utils<ITextScriptUtils> textScripts;
	if (!OwnText(script, "kesGlyphSubstitutions", true, model, first, count, why) || !textScripts.Exists())
		return kInvalidParameterError;
	ScriptListData all;
	if (count > 0)
	{
		const TextIndex end = first + count;
		std::vector<Place> places;
		Faces faces(::GetDataBase(model));
		if (!ReadText(model, first, end, faces, places, why))
			return kFailure;
		std::vector<Row> rows;
		int32 unseen = 0;		// unseen characters passed since the last place, straight after it
		for (size_t p = 0; p < places.size(); ++p)
		{
			const Place& place = places[p];
			if (place.at + place.count <= first || place.at >= end)
				continue;
			Row row;
			if (!Explain(place, row))
			{
				// Unseen characters straight after a place (a discretionary hyphen, a zero width space in a word of small caps)
				// do not end it: counted, and taken in when the same kind of place goes on after them.
				if (!rows.empty() && rows.back().at + rows.back().count + unseen == place.at && place.count > 0
					&& ::kid_glyphs_all_aside(Data(place.chars), place.chars.size()) != 0)
					unseen += place.count;
				else
					unseen = 0;
				continue;
			}
			// Letter after letter in the other case, or in one feature's alternates (small caps), is one place.
			Row* const before = rows.empty() ? nil : &rows.back();
			const int32 between = unseen;
			unseen = 0;
			if (before != nil && (row.kind == KID_GLYPH_CASE || row.kind == KID_GLYPH_ALTERNATE) && before->kind == row.kind && before->face == row.face
				&& before->at + before->count + between == row.at && before->features == row.features)
			{
				before->count += between + row.count;
				before->glyphs.insert(before->glyphs.end(), row.glyphs.begin(), row.glyphs.end());
				if (before->owners.empty() || row.owners.empty())
					before->owners.clear();
				else
					before->owners.insert(before->owners.end(), row.owners.begin(), row.owners.end());
				continue;
			}
			if (rows.size() >= kMostPlaces)
			{
				why = "more than " + std::to_string(kMostPlaces) + " places in this text: a part of it at a time";
				return kInvalidParameterError;
			}
			rows.push_back(row);
		}
		for (size_t r = 0; r < rows.size(); ++r)
		{
			const Row& row = rows[r];
			InterfacePtr<IScript> text(textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(row.at, row.at + row.count), ScriptID(c_Text)));
			if (text == nil)
				continue;
			PMString kind;
			kind.SetUTF8String(std::string(KindName(row.kind)));
			kind.SetTranslatable(kFalse);
			ScriptListData one;
			one.push_back(ScriptData(text));
			one.push_back(ScriptData(kind));
			one.push_back(Numbers(row.glyphs));
			one.push_back(Words(row.features));
			one.push_back(Characters(row.owners));
			all.push_back(ScriptData(one));
		}
	}
	data->AppendReturnData(script, propID, ScriptData(all));
	return kSuccess;
}


bool KIDMCPGlyphRuns::GlyphAccess(IPMFont* font, int32 glyph, ScriptData& out, std::string& why)
{
	Faces faces(nil);
	Face* const face = faces.Alone(font);
	const int32 glyphs = face->Installed() ? font->GetNumGlyphs() : 0;
	const GlyphFacts* const facts = (glyph >= 0 && glyph < glyphs) ? &face->Glyph(glyph, true) : nil;
	if (facts == nil || !facts->valid)
	{
		why = "no glyph " + std::to_string(glyph) + " in this font: its glyphs are 0 to " + std::to_string(glyphs - 1);
		return false;
	}
	ScriptListData all;
	if (facts->owner != 0)
	{
		ScriptListData one;
		one.push_back(Characters(std::vector<uint32_t>(1, facts->owner)));
		one.push_back(Words(std::vector<std::string>()));
		all.push_back(ScriptData(one));
	}
	for (size_t a = 0; a < facts->accesses.size(); ++a)
	{
		ScriptListData one;
		one.push_back(Characters(facts->accesses[a].chars));
		one.push_back(Words(facts->accesses[a].features));
		all.push_back(ScriptData(one));
	}
	out = ScriptData(all);
	return true;
}


void KIDMCPGlyphRuns::GlyphsOf(IPMFont* font, const WideString& text, ScriptData& out)
{
	std::vector<int32_t> glyphs;
	for (int32 c = 0; font != nil && c < text.CharCount(); ++c)
		glyphs.push_back(static_cast<int32>(font->GetGlyphID(text.GetChar(c))));
	out = Numbers(glyphs);
}

// End, KIDMCPGlyphRuns.cpp.
