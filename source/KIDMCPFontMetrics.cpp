//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - a font's measures on the scripting DOM's Font object (2026-11-01).
//
//  WHY: the DOM says what a font is called and whether it may be embedded, and nothing of its size: `dom find=xHeight` finds an enumerator. Text.ascent and Text.descent are of a run already composed, and x-height and cap height
//  are nowhere - a script gets them only by setting a letter, turning it to outlines and measuring (which changes a document). Fitting a size or lining up a Latin face beside a Japanese one wants them without setting anything.
//
//      font.kesXHeight, .kesCapHeight, .kesAscent, .kesDescent      numbers, in EMS: times the size in points gives points
//      font.kesEmBox, .kesIcfBox, .kesBoundingBox                    [left, top, right, bottom] from the baseline, in ems, y growing downward
//
//  IN EMS, NOT AT A SIZE: a script's pointSize is in the document's unit, so a method taking a size would inherit that trap.
//  MEASURED AGAINST THE LETTERS THEMSELVES, 2026-11-01, five fonts (OpenType CFF, TrueType, CID, Bold; a regression test): at 1000 pt the outline of an x and of an H stand where these say, to a tenth of a
//   point, and a composed line's ascent and descent are these; IPMFont's numbers are linear in the size (at 10 pt, exactly a hundredth).
//  A FONT NOT ON THIS MACHINE IS REFUSED. IFontMgr::QueryFont answers a name it does not know with what stands in for it (measured: "NoSuchFont-Regular" -> KozGoPr6N-Regular, status 18) - its numbers would be another font's, and
//   read like an answer. The header says to check nil AND the status. The Font object's IID_IPSNAMEDATA is empty for an installed font (measured) - its family (IID_ISTRINGDATA) and face (IID_ISCRIPTFACENAME) are what it holds, and
//   IFontMgr::QueryFontFromDisplayName takes them in the machine's language or in English, both to the same font.
//  NOT MEASURED: a font installed only for a document (a Document Fonts folder) lives in that document's font manager, which a Font object does not lead to here: it is refused as not available.
//
//  AND WHERE IT COMES FROM (2026-11-10, the capability catalogue's B-216): a check before a job goes out wants to know whose a font is and under what terms, and the DOM has its name, its file and what it may be embedded in.
//      font.kesVendor, .kesCopyright, .kesLicenseURL      strings from the font itself ("" where it has none)
//      font.kesFromAdobeFonts                               true: it was activated from Adobe Fonts - a package cannot carry it
//      font.kesHasColorGlyphs, .kesIsEmojiFont             true / false
//      font.kesInstallTime                                  seconds since 1970-01-01 UTC (new Date(n * 1000)); 0 when not known
//  MEASURED (a probe, InDesign 21.0.2, eight fonts): Arial "TMC " with no copyright and no licence string; Kozuka Gothic Pr6N "ADBE" with both; Segoe UI Emoji
//   an emoji font that IsColorFont answers false for (its colour is not an SVG or sbix table - the header's own words for what that asks); Bahnschrift variable (the DOM's numDesignAxes says that already).
//  AND THE UNDERLINE INDESIGN DRAWS BY ITSELF (2026-12-11): the DOM reads
//   an Auto underline's offset and weight as -9999, and outlines leave the line out - a script cannot know where the line is.
//      font.kesUnderlineOffset, .kesUnderlineWeight     numbers, in EMS - the offset down from the baseline, as Text.underlineOffset counts
//  MEASURED AGAINST INDESIGN'S OWN DRAWING (a regression test): a frame exported as PNG with the underline on
//   Auto, and with underlineOffset / underlineWeight set to these times the size, are the same bytes in every font tried (CFF, TrueType,
//   CID, a Japanese TrueType - five by hand, four kept in the suite); read as the line's centre or its top edge they are not. Only the y scale counts: Auto is these times the size
//   times the vertical scale, and the horizontal scale changes nothing (GetUnderlinePosition's xScale neither). A value typed into
//   underlineOffset is not scaled again. Horizontal text only: asked for vertical writing, Kozuka Mincho answers -0.905 - its line at
//   the side - which is not given here (a probe).
//  IPMFont::GetGlyphName IS NOT CALLED, HERE OR ANYWHERE: the probe's first shape asked four glyph names of each font and InDesign 21.0.2 raised an exception inside FONT MANAGER.RPLN and hung in its own crash handler
//   - most likely on a font whose GetNumGlyphNames is 0 (Kozuka Gothic Pr6N: 0 of 23,060), which the header says answers "".
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IFontMgr.h"
#include "IPMFont.h"
#include "IScript.h"
#include "IScriptErrorUtils.h"
#include "IScriptRequestData.h"
#include "ISession.h"
#include "IStringData.h"

// General includes:
#include "CScriptProvider.h"
#include "ErrorUtils.h"
#include "FontMgrID.h"
#include "PMRect.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"			// en_Nothing - what a font not on this machine answers
#include "Utils.h"
#include "WideString.h"

#include <cmath>
#include <ctime>
#include <string>

// Project includes:
#include "KIDMCPGlyphRuns.h"
#include "KIDMCPID.h"
#include "KIDMCPScriptingDefs.h"


namespace
{

const double kEmSize = 1000.0;	///< What IPMFont is asked at: its answers are in points at a size, and these are in ems. Not 1: an answer rounded in the font engine rounds less at 1000.

/** To a millionth of an em: the font engine's numbers are single precision underneath, so 437 at 1000 pt read 0.4370000064373 (measured). Nothing is lost: a font's unit is a thousandth or a 2048th of an em. */
ScriptData Rounded(double ems)
{
	return ScriptData(PMReal(std::round(ems * 1000000.0) / 1000000.0));
}

/** One number at kEmSize, in ems. */
ScriptData Ems(const PMReal& atEmSize)
{
	return Rounded(::ToDouble(atEmSize) / kEmSize);
}

/** [left, top, right, bottom] of a box IPMFont already gives for a 1-unit em. */
ScriptData Box(const PMRect& box)
{
	ScriptListData list;
	list.push_back(Rounded(::ToDouble(box.Left())));
	list.push_back(Rounded(::ToDouble(box.Top())));
	list.push_back(Rounded(::ToDouble(box.Right())));
	list.push_back(Rounded(::ToDouble(box.Bottom())));
	return ScriptData(list);
}

}	// namespace


class KIDMCPFontMetricsProvider : public CScriptProvider
{
public:
	KIDMCPFontMetricsProvider(IPMUnknown* boss) : CScriptProvider(boss) {}

	/** font.kesGlyphAccess(glyph) / font.kesGlyphsOf(characters) (2026-12-19 - KIDMCPGlyphRuns). A font not on this computer
		answers nothing, as its measures do. */
	virtual ErrorCode HandleMethod(ScriptID method, IScriptRequestData* data, IScript* script)
	{
		if (method.Get() != e_KIDMCPGlyphAccess && method.Get() != e_KIDMCPGlyphsOf)
			return CScriptProvider::HandleMethod(method, data, script);
		bool known = false;
		InterfacePtr<IPMFont> font(QueryFont(script, known));
		if (!known)
			return kFontFamilyNotAvailableError;
		const ScriptID argumentID((method.Get() == e_KIDMCPGlyphAccess) ? p_KIDMCPGlyphID : p_KIDMCPTypeCharacters);
		ScriptData argument, value;
		int32 glyph = -1;
		WideString characters;
		if (data->ExtractRequestData(argumentID, argument) != kSuccess
			|| ((method.Get() == e_KIDMCPGlyphAccess) ? argument.GetInt32(&glyph) : argument.GetWideString(characters)) != kSuccess)
		{
			Utils<IScriptErrorUtils> scriptErrorUtils;
			return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, argumentID) : kInvalidParameterError;
		}
		if (font == nil || font->GetFontStatus() != IPMFont::kFontInstalled)
			value.SetEnumeration(ScriptID(en_Nothing));
		else if (method.Get() == e_KIDMCPGlyphsOf)
			KIDMCPGlyphRuns::GlyphsOf(font, characters, value);
		else
		{
			std::string why;
			if (!KIDMCPGlyphRuns::GlyphAccess(font, glyph, value, why))
			{
				// In words, as the scripting provider refuses (built with SetUTF8String: a literal would be taken for a string key).
				PMString text;
				text.SetUTF8String(std::string("kes: ") + why);
				text.SetTranslatable(kFalse);
				ErrorUtils::PMSetGlobalErrorCode(kInvalidParameterError, &text);
				return kInvalidParameterError;
			}
		}
		data->AppendReturnData(script, method, value);
		return kSuccess;
	}

	virtual ErrorCode AccessProperty(ScriptID property, IScriptRequestData* data, IScript* script)
	{
		switch (property.Get())
		{
			case p_KIDMCPFontXHeight:
			case p_KIDMCPFontCapHeight:
			case p_KIDMCPFontAscent:
			case p_KIDMCPFontDescent:
			case p_KIDMCPFontEmBox:
			case p_KIDMCPFontIcfBox:
			case p_KIDMCPFontBoundingBox:
			case p_KIDMCPFontVendor:
			case p_KIDMCPFontCopyright:
			case p_KIDMCPFontLicenseURL:
			case p_KIDMCPFontFromAdobeFonts:
			case p_KIDMCPFontHasColorGlyphs:
			case p_KIDMCPFontIsEmoji:
			case p_KIDMCPFontInstallTime:
			case p_KIDMCPFontUnderlineOffset:
			case p_KIDMCPFontUnderlineWeight:
				break;
			default:
				return CScriptProvider::AccessProperty(property, data, script);
		}

		bool known = false;
		InterfacePtr<IPMFont> font(QueryFont(script, known));
		if (!known)
			return kFontFamilyNotAvailableError;
		if (font == nil || font->GetFontStatus() != IPMFont::kFontInstalled)
		{
			// A FONT NOT ON THIS MACHINE ANSWERS NOTHING, every one of these (2026-12-11): its measures would be another font's (what
			//  answers for it), and where it comes from is not known. A refusal stopped a whole fonts.everyItem() at the first missing
			//  font, and "" / false / 0 read as facts; font.status says which are missing.
			ScriptData unknown;
			unknown.SetEnumeration(ScriptID(en_Nothing));
			data->AppendReturnData(script, property, unknown);
			return kSuccess;
		}

		ScriptData value;
		switch (property.Get())
		{
			case p_KIDMCPFontXHeight:		value = Ems(font->GetXHeight(kEmSize));		break;
			case p_KIDMCPFontCapHeight:		value = Ems(font->GetCapHeight(kEmSize));	break;
			case p_KIDMCPFontAscent:		value = Ems(font->GetAscent(kEmSize));		break;
			case p_KIDMCPFontDescent:		value = Ems(font->GetDescent(kEmSize));		break;
			case p_KIDMCPFontEmBox:			value = Box(font->GetEmBox());				break;
			case p_KIDMCPFontIcfBox:		value = Box(font->GetICFBox());				break;
			case p_KIDMCPFontBoundingBox:	value = Box(font->GetFontBBox());			break;

			// Where it comes from (2026-11-10). A string the font does not have is "".
			case p_KIDMCPFontVendor:
			case p_KIDMCPFontCopyright:
			case p_KIDMCPFontLicenseURL:
			{
				PMString text;
				if (property.Get() == p_KIDMCPFontVendor)
					font->AppendVendorID(text);
				else if (property.Get() == p_KIDMCPFontCopyright)
					font->AppendCopyrightString(text);
				else
					font->AppendLicenseInfoURL(text);
				// The vendor is four characters, padded with spaces ("MS  ", "TMC "): given without the padding.
				std::string trimmed = text.GetUTF8String();
				while (!trimmed.empty() && trimmed[trimmed.size() - 1] == ' ')
					trimmed.erase(trimmed.size() - 1);
				PMString out;
				out.SetUTF8String(trimmed);
				out.SetTranslatable(kFalse);
				value.SetPMString(out);
				break;
			}
			case p_KIDMCPFontFromAdobeFonts:
				value.SetBoolean((font->IsTypekitDesktopFont() || !font->GetTypekitFontID().IsEmpty()) ? kTrue : kFalse);
				break;
			case p_KIDMCPFontHasColorGlyphs:	value.SetBoolean(font->IsColorFont() ? kTrue : kFalse);	break;
			case p_KIDMCPFontIsEmoji:			value.SetBoolean(font->IsEmojiFont() ? kTrue : kFalse);	break;
			case p_KIDMCPFontInstallTime:
			{
				std::time_t installed = 0;
				value = ScriptData(PMReal(font->GetFontInstallTime(installed) ? static_cast<double>(installed) : 0.0));
				break;
			}
			// The underline InDesign draws by itself (2026-12-11): down from the baseline, as Text.underlineOffset counts. Asked at
			//  kEmSize in both scales - only the y scale changes the answer (measured) - and horizontal: asked for vertical writing, a
			//  Japanese font answers a line at its side.
			case p_KIDMCPFontUnderlineOffset:
			case p_KIDMCPFontUnderlineWeight:
			{
				PMReal offset = 0.0, thickness = 0.0;
				font->GetUnderlinePosition(&offset, &thickness, kEmSize, kEmSize, kFalse, kFalse);
				value = Ems(property.Get() == p_KIDMCPFontUnderlineOffset ? offset : thickness);
				break;
			}
			default:
				return CScriptProvider::AccessProperty(property, data, script);
		}
		data->AppendReturnData(script, property, value);
		return kSuccess;
	}

private:
	/** The font a Font script object stands for. known: whether the object could be read as a font at all; nil with known
		where the font manager has no such font. AddRef'd. */
	static IPMFont* QueryFont(IScript* script, bool& known)
	{
		InterfacePtr<IStringData> family(script, IID_ISTRINGDATA);
		InterfacePtr<IStringData> face(script, IID_ISCRIPTFACENAME);
		InterfacePtr<IFontMgr> fonts(GetExecutionContextSession(), UseDefaultIID());
		known = family != nil && face != nil && fonts != nil;
		if (!known)
			return nil;
		PMString style(face->GetString());
		return fonts->QueryFontFromDisplayName(family->GetString(), style);
	}
};

CREATE_PMINTERFACE(KIDMCPFontMetricsProvider, kKIDMCPFontMetricsProviderImpl)
