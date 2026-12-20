//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - text.kesAki (2026-12-11). What it reads and what it leaves untold: KIDMCPAki.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IAttrReport.h"
#include "IComposeScanner.h"
#include "ICompositionStyle.h"		// GetKerningMethod / GetDropCapInfo
#include "IDataBase.h"
#include "IDrawingStyle.h"
#include "IFontInstance.h"
#include "IFontMgr.h"
#include "IKinsokuTable.h"
#include "IMojikumiStyle.h"			// GetTsume / GetUseProportionalMetrics / the paragraph's mojikumi set
#include "IMojikumiTable.h"			// GetCharacterClass
#include "IPairKernDict.h"			// MultiStyleKern - the kerning method's own pair kern
#include "IPMFont.h"				// GetCIDMojikumiTsume
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISession.h"
#include "ITextAttrBoolean.h"
#include "ITextAttrRealNumber.h"
#include "ITextModel.h"
#include "IWaxGlyphs.h"
#include "IWaxIterator.h"
#include "IWaxLine.h"
#include "IWaxRenderData.h"
#include "IWaxRun.h"
#include "IWaxStrand.h"
#include "K2SmartPtr.h"				// K2::scoped_ptr - the wax iterator is the caller's to delete
#include "ScriptData.h"
#include "ScriptingDefs.h"			// en_Nothing
#include "TextIterator.h"
#include "CJKID.h"					// kTARubyAttrBoss / kTAWarichuAttrBoss / kTATatechuyokoAttrBoss
#include "FontMgrID.h"				// kDefaultPairKerningBoss - Metrics
#include "TextAttrID.h"				// kTextAttrTrackKernBoss / kTextAttrPairKernBoss
#include "TextID.h"					// kFrameListBoss / kPairKerningOffBoss

#include "KIDMCPAki.h"
#include "KIDMCPFormulaText.h"		// QueryOwnText - the text a script object stands for, as kesInk reads it
#include "KIDMCPTableWhere.h"		// ComposeThrough - a cell's own parcels composed too

#include "kid/kid_aki.h"

#include <cmath>
#include <limits>
#include <map>
#include <vector>
#include "TextChar.h"				// kTextChar_TableContinued

namespace
{

const int32 kMostCharacters = 100000;		///< of one reading (kesInk's)
const double kUntold = std::numeric_limits<double>::quiet_NaN();
/** A pair kern attribute at or past this is "auto": the kerning method's (1e8 measured 2026-12-10). */
const double kAutoKern = 1.0e7;

/** An attribute's real value in force at a position, or `otherwise` where none answers. */
double RealAttr(IComposeScanner* scanner, TextIndex at, ClassID attr, double otherwise)
{
	InterfacePtr<const IAttrReport> report(scanner->QueryAttributeAt(at, at + 1, attr));
	InterfacePtr<const ITextAttrRealNumber> real(report, UseDefaultIID());
	return (real != nil) ? ::ToDouble(real->Get()) : otherwise;
}

/** An on/off attribute in force at a position (off where none answers). */
bool FlagAttr(IComposeScanner* scanner, TextIndex at, ClassID attr)
{
	InterfacePtr<const IAttrReport> report(scanner->QueryAttributeAt(at, at + 1, attr));
	InterfacePtr<const ITextAttrBoolean> flag(report, UseDefaultIID());
	return flag != nil && flag->GetFlag();
}

/** A character drawn as no glyph of its own: a line's or a paragraph's end, a tab, a mark InDesign keeps a place by. */
bool Unspaced(const UTF32TextChar& c)
{
	const uint32 value = static_cast<uint32>(c.GetValue());
	return value < 0x20 || value == 0x7F || value == 0xFEFF || value == 0xFFFC || value == 0x2028 || value == 0x2029;
}

/** One glyph of a composed line: the characters it stands for and where it is in its run. */
struct Drawn
{
	TextIndex		fAt = 0;		///< the first character it stands for
	int32			fChars = 0;		///< how many
	Text::GlyphID	fGlyph = 0;
};

/** What a line's glyphs need of the kerning method in force, made once for each method met. */
class KernDicts
{
public:
	IPairKernDict* Of(const ClassID& method)
	{
		for (size_t k = 0; k < fMethods.size(); ++k)
			if (fMethods[k] == method)
				return fDicts[k].get();
		fMethods.push_back(method);
		fDicts.push_back(InterfacePtr<IPairKernDict>(::CreateObject2<IPairKernDict>(method)));
		return fDicts.back().get();
	}
private:
	std::vector<ClassID>						fMethods;
	std::vector<InterfacePtr<IPairKernDict> >	fDicts;
};

/** One composed line's glyphs into `glyphs`, in order, with `at` the character each stands for alone (-1: a glyph of more
	than one character, or one of a character drawn as more than one glyph). */
void ReadLine(IWaxLine* line, ITextModel* model, IComposeScanner* scanner, IFontMgr* fontMgr, KernDicts& dicts,
			  std::vector<KidAkiGlyph>& glyphs, std::vector<TextIndex>& at)
{
	glyphs.clear();
	at.clear();
	const int32 runCount = line->GetRunCount();
	// The glyphs first, each with its characters - and how many glyphs each character is drawn as.
	std::vector<Drawn> drawn;
	std::map<TextIndex, int32> glyphsOf;
	for (int32 r = 0; r < runCount; ++r)
	{
		InterfacePtr<IWaxRun> run(line->QueryRun(r));
		InterfacePtr<IWaxGlyphs> wax(run, UseDefaultIID());
		if (run == nil || wax == nil)
			continue;
		for (int32 g = 0; g < wax->GetGlyphCount(); ++g)
		{
			int32 c0 = 0, cl = 0;
			wax->MapGlyphsToChars(g, 1, &c0, &cl);
			Drawn one;
			one.fAt = run->TextOrigin() + c0;
			one.fChars = cl;
			one.fGlyph = wax->GetGlyphAt(g);
			drawn.push_back(one);
			for (int32 c = 0; c < cl; ++c)
				++glyphsOf[one.fAt + c];
		}
	}
	glyphs.assign(drawn.size(), KidAkiGlyph());
	at.assign(drawn.size(), -1);
	const TextIndex total = model->TotalLength();
	size_t k = 0;
	for (int32 r = 0; r < runCount; ++r)
	{
		InterfacePtr<IWaxRun> run(line->QueryRun(r));
		InterfacePtr<IWaxGlyphs> wax(run, UseDefaultIID());
		if (run == nil || wax == nil)
			continue;
		InterfacePtr<IWaxRenderData> render(run, UseDefaultIID());
		const PMMatrix matrix = (render != nil) ? render->GetFontMatrix() : PMMatrix();
		InterfacePtr<IPMFont> font(render != nil ? render->QueryFont() : nil);
		const bool vertical = run->IsVerticalWritingMode() != kFalse;
		// The font as the line runs: a vertical line's instance gives the vertical advance, ink and em (2026-12-11).
		InterfacePtr<IFontInstance> instance((fontMgr != nil && font != nil)
			? fontMgr->QueryFontInstance(font, matrix, vertical ? IFontMgr::kWD_TopToBottom : IFontMgr::kWD_LeftToRight) : nil);
		const double em = std::fabs(::ToDouble(vertical ? matrix.GetYScale() : matrix.GetXScale()));
		for (int32 g = 0; g < wax->GetGlyphCount() && k < drawn.size(); ++g, ++k)
		{
			const Drawn& d = drawn[k];
			KidAkiGlyph& one = glyphs[k];
			one.selection = ::ToDouble(wax->GetWidthAt(g));
			one.offset = static_cast<double>(wax->GetXOffsetAt(g));
			one.em = em;
			const bool single = d.fChars == 1 && glyphsOf[d.fAt] == 1 && d.fAt >= 0 && d.fAt < total;
			if (single)
				at[k] = d.fAt;
			if (d.fAt < 0 || d.fAt >= total)
				continue;		// a glyph standing for no character of the story: nothing of it is read (told stays 0)
			bool told = single && instance != nil && font != nil && em > 0.0;
			UTF32TextChar ch(0);
			{
				TextIterator it(model, d.fAt);
				ch = *it;
			}
			if (Unspaced(ch))
				told = false;

			// The styles in force: the character's, the paragraph's (its mojikumi set, its drop cap).
			IDrawingStyle* style = nil;
			TextIterator place = scanner->QueryDataAt(d.fAt, &style, nil);
			InterfacePtr<IDrawingStyle> styleHeld(style);
			InterfacePtr<IMojikumiStyle> mojikumi(style, UseDefaultIID());
			InterfacePtr<ICompositionStyle> composition(style, UseDefaultIID());
			TextIndex paragraphStart = d.fAt;
			IDrawingStyle* paragraph = scanner->GetParagraphStyleAt(d.fAt, nil, &paragraphStart);	// not AddRef'd
			InterfacePtr<IMojikumiStyle> paragraphMojikumi(paragraph, UseDefaultIID());
			InterfacePtr<IMojikumiTable> table(paragraphMojikumi != nil ? paragraphMojikumi->QueryMojikumiTable() : nil);
			InterfacePtr<IKinsokuTable> kinsoku(paragraphMojikumi != nil ? paragraphMojikumi->QueryKinsokuTable() : nil);
			InterfacePtr<ICompositionStyle> paragraphComposition(paragraph, UseDefaultIID());

			const int32 cls = (table != nil) ? static_cast<int32>(table->GetCharacterClass(ch, vertical ? kTrue : kFalse, kinsoku, d.fGlyph, font)) : -1;
			// A mark drawn as no glyph of its own (a return, a tab, the story's end) is no Japanese character beside a Roman one
			// either: Metrics kerning against it leaves the Roman side told, as at a line's end.
			one.roman = (Unspaced(ch) || (cls >= 0 && kid_aki_is_roman_class(cls) != 0)) ? 1 : 0;
			// A Roman character turned on its side in vertical text: its advance along the line was never measured.
			if (vertical && one.roman != 0)
				told = false;

			// The body: the font's CID tsume data where it has them, else the class's (for a full-width glyph).
			PMReal leftTsume = 0, rightTsume = 0;
			if (font != nil && font->GetCIDMojikumiTsume(d.fGlyph, vertical ? kTrue : kFalse, leftTsume, rightTsume))
			{
				one.empty_before = -::ToDouble(leftTsume);
				one.empty_after = -::ToDouble(rightTsume);
			}
			else if (cls >= 0)
				kid_aki_body(cls, &one.empty_before, &one.empty_after);
			else
				told = false;
			if (instance != nil)
			{
				one.advance = ::ToDouble(instance->GetGlyphWidth(d.fGlyph));
				const PMRect ink = instance->GetGlyphBBox(d.fGlyph);
				one.ink_from = ::ToDouble(vertical ? ink.Top() : ink.Left());
				one.ink_to = ::ToDouble(vertical ? ink.Bottom() : ink.Right());
			}
			// An empty part of the advance is a full-width glyph's: on a glyph whose advance is not an em it is no body.
			if (one.empty_before + one.empty_after > 0.0 && std::fabs(one.advance - em) > 0.01 * em)
				told = false;

			if (mojikumi != nil)
			{
				one.tsume = ::ToDouble(mojikumi->GetTsume());
				if (mojikumi->GetUseProportionalMetrics())
					told = false;
			}
			if (FlagAttr(scanner, d.fAt, kTARubyAttrBoss) || FlagAttr(scanner, d.fAt, kTAWarichuAttrBoss)
				|| FlagAttr(scanner, d.fAt, kTATatechuyokoAttrBoss))
				told = false;
			if (paragraphComposition != nil)
			{
				int16 dropCharacters = 0, dropLines = 0;
				paragraphComposition->GetDropCapInfo(&dropCharacters, &dropLines);
				if (dropLines > 0 && d.fAt - paragraphStart < dropCharacters)
					told = false;
			}

			// Tracking after the glyph, and kerning: a pair kern set by hand, else the kerning method's with the next glyph.
			one.track = RealAttr(scanner, d.fAt, kTextAttrTrackKernBoss, 0.0) * em;
			const double manual = RealAttr(scanner, d.fAt, kTextAttrPairKernBoss, 1.0e8);
			const ClassID method = (composition != nil) ? composition->GetKerningMethod() : kInvalidClass;
			one.metrics = (method == kDefaultPairKerningBoss) ? 1 : 0;
			if (std::fabs(manual) < kAutoKern)
				one.kern = manual * em;
			else if (method == kPairKerningOffBoss || k + 1 >= drawn.size())
				one.kern = 0.0;
			else
			{
				one.kern = kUntold;
				const Drawn& next = drawn[k + 1];
				IDrawingStyle* nextStyle = nil;
				if (next.fAt >= 0 && next.fAt < total)
					scanner->QueryDataAt(next.fAt, &nextStyle, nil);
				InterfacePtr<IDrawingStyle> nextHeld(nextStyle);
				IPairKernDict* dict = (method != kInvalidClass) ? dicts.Of(method) : nil;
				if (dict != nil && nextStyle != nil)
				{
					PMReal xk = 0, yk = 0;
					if (!dict->MultiStyleKern(vertical ? kTrue : kFalse, style, d.fGlyph, nextStyle, next.fGlyph, &xk, &yk))
						one.kern = 0.0;
					else if (!vertical)
						one.kern = ::ToDouble(xk);
					else if (xk == 0 && yk == 0)
						one.kern = 0.0;		// (a vertical pair kern that is not 0 was never measured: left untold)
				}
			}
			one.told = told ? 1 : 0;
		}
	}
}

/** A side as the DOM gives it: a number, or NothingEnum.NOTHING. */
ScriptData Side(double percent)
{
	ScriptData one;
	if (std::isnan(percent))
		one.SetEnumeration(ScriptID(en_Nothing));
	else
		one.SetPMReal(PMReal(percent));
	return one;
}

}	// namespace


/* Read
*/
ErrorCode KIDMCPAki::Read(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	int32 first = 0, count = 0;
	InterfacePtr<ITextModel> model(KIDMCPFormulaText::QueryOwnText(script, first, count));
	IDataBase* const db = ::GetDataBase(model);
	if (model == nil || db == nil)
	{
		why = "this is no text - a story, a story's texts[0], a paragraph, a line, a cell's text, a run of characters";
		return kInvalidParameterError;
	}
	if (count > kMostCharacters)
	{
		why = "the text has " + std::to_string(count) + " characters: " + std::to_string(kMostCharacters) + " at the most in one reading - a part of it at a time";
		return kInvalidParameterError;
	}
	ScriptListData all;
	if (count < 1)
	{
		data->AppendReturnData(script, propID, ScriptData(all));
		return kSuccess;
	}

	std::vector<double> before(static_cast<size_t>(count), kUntold), after(static_cast<size_t>(count), kUntold);
	{
		// Composed first where an edit left the story (a cell's own parcels too); composing leaves a clean document clean.
		IDataBase::SaveRestoreModifiedState keepClean(db);
		const TextIndex end = first + count;
		KIDMCPTableWhere::ComposeThrough(model, std::min<TextIndex>(end, model->TotalLength() - 1));
		InterfacePtr<IWaxStrand> strand(static_cast<IWaxStrand*>(model->QueryStrand(kFrameListBoss, IID_IWAXSTRAND)));
		K2::scoped_ptr<IWaxIterator> iterator(strand != nil ? strand->NewWaxIterator() : nil);
		InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
		InterfacePtr<IFontMgr> fontMgr(GetExecutionContextSession(), UseDefaultIID());
		if (iterator == nil || scanner == nil)
		{
			why = "this story has never been composed";
			return kFailure;
		}
		KernDicts dicts;
		std::vector<KidAkiGlyph> glyphs;
		std::vector<TextIndex> at;
		std::vector<double> lineBefore, lineAfter;
		int32 offset = 0;
		for (IWaxLine* line = iterator->GetFirstWaxLine(first, &offset); line != nil; line = iterator->GetNextWaxLine())
		{
			const TextIndex lineFrom = line->TextOrigin(), lineTo = lineFrom + line->GetTextSpan();
			if (lineFrom >= end)
				break;		// past the text
			// Laid out nowhere (overset), or past the first overset line: InDesign composes overset text no further than that line,
			// and the rest stays one damaged line that can still name a frame - an older composition's, its glyphs another text's.
			// Its characters stay untold. (Not the end: a later thread of the story - a
			// cell of a table that stands in a frame before - may be laid out still.)
			if (!line->GetParcelKey().IsValid() || line->IsDamaged())
				continue;
			if (lineTo <= first)
				continue;
			ReadLine(line, model, scanner, fontMgr, dicts, glyphs, at);
			lineBefore.assign(glyphs.size(), kUntold);
			lineAfter.assign(glyphs.size(), kUntold);
			if (glyphs.empty() || kid_aki_line(&glyphs[0], glyphs.size(), &lineBefore[0], &lineAfter[0]) == 0)
				continue;
			for (size_t k = 0; k < glyphs.size(); ++k)
				if (at[k] >= first && at[k] < end)
				{
					before[static_cast<size_t>(at[k] - first)] = lineBefore[k];
					after[static_cast<size_t>(at[k] - first)] = lineAfter[k];
				}
			if (lineTo >= end)
				break;
		}
	}

	// One entry for each character A SCRIPT COUNTS: a table stands in the text as its anchor and one more character for every
	// row after the first, and the DOM's characters show the anchor alone - with those in, every entry after a table stood
	// (rows - 1) off the character it is of (measured 2026-12-19: 56 entries for a story of 55 characters).
	TextIterator character(model, first);
	for (size_t i = 0; i < before.size(); ++i, ++character)
	{
		if ((*character).GetValue() == static_cast<uint32>(kTextChar_TableContinued))
			continue;
		ScriptListData pair;
		pair.push_back(Side(before[i]));
		pair.push_back(Side(after[i]));
		all.push_back(ScriptData(pair));
	}
	data->AppendReturnData(script, propID, ScriptData(all));
	return kSuccess;
}

// End, KIDMCPAki.cpp.
