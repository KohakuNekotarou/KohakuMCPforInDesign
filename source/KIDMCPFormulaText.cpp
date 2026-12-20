//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - text.kesStyleEach(formula). See KIDMCPFormulaText.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IAttrReport.h"
#include "IAttributeStrand.h"			// where the formatting changes (TypeEach)
#include "IColorData.h"					// ColorArray - a colour's parts
#include "ICommand.h"
#include "ICommandSequence.h"			// IAbortableCmdSeq
#include "IDataBase.h"					// SaveRestoreModifiedState - drawing the picture leaves a clean document clean
#include "IGeometry.h"
#include "IGlobalRecompose.h"
#include "IHierarchy.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ITextAttrRealNumber.h"
#include "ITextAttrUID.h"
#include "ITOPFrameData.h"				// GetMainSplineItemUID - the path a text runs on (Ink)
#include "ITextModel.h"
#include "ITextModelCmds.h"
#include "ITextStoryThread.h"
#include "ITextScriptUtils.h"			// QueryTextModel / GetScriptTextRange - the text a script object stands for
#include "AttributeBossList.h"
#include "CJKID.h"						// kTACharRotateAngleReportBoss - a character's rotation (the attribute, whatever its name)
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "GenericID.h"					// kObjectIsLockedError - InDesign's own "Object is locked"
#include "GraphicTypes.h"				// kPMCsCalRGB, kPMCsCalCMYK
#include "K2SmartPtr.h"					// K2::scoped_ptr
#include "PersistUtils.h"				// ::GetUIDRef
#include "RangeData.h"
#include "ScriptData.h"
#include "ScriptingID.h"				// kInvalidParameterError
#include "SplineID.h"					// kSplineItemBoss - the frame above a text column (Ink)
#include "TextAttrID.h"
#include "TextID.h"						// kCharAttrStrandBoss
#include "TextIterator.h"
#include "Utils.h"

#include "KIDMCPCaret.h"				// Standings - where each character stands (line, col, v, x, y)
#include "KIDMCPColours.h"				// Unnamed - a colour by its values, made once
#include "KIDMCPFormula.h"
#include "KIDMCPFormulaPath.h"			// PointsPerUnit - a formula's length in the unit the DOM's property is in
#include "KIDMCPFormulaText.h"
#include "KIDMCPPictureRaster.h"		// a picture drawn into a raster, and what it draws over a place
#include "KIDMCPScriptingDefs.h"
#include "KIDMCPStoryLock.h"			// Held - a story locked against editing is not typed over

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <new>
#include <string>
#include <vector>

namespace
{

const int32 kMostCharacters = 100000;	///< of one call: a longer text is styled a part at a time

// What a formula may give a character, by name: the attribute it is, what one of the formula's units is in the attribute's
// own (a percent is a hundredth, a thousandth of an em a thousandth) - and, for a LENGTH, the kind of unit the DOM's own
// property is in (ScriptData::UnitType; -1 for what is no length): the formula's number is that property's number
// (KIDMCPFormulaPath::PointsPerUnit says why).
struct Measure
{
	const char*	fName;
	const char*	fAlso;		///< the DOM's own name for it, taken too ("pointSize = 12" is what one who knows the DOM writes)
	ClassID		fBoss;
	double		fUnit;
	int			fLength;
};
const Measure kMeasures[] =
{
	{ "size", "pointSize", kTextAttrPointSizeBoss, 1.0, ScriptData::kTextSizeUnits },		// pointSize
	{ "width", "horizontalScale", kTextAttrXGlyphScaleBoss, 0.01, -1 },
	{ "height", "verticalScale", kTextAttrYGlyphScaleBoss, 0.01, -1 },
	{ "rotate", "characterRotation", kTACharRotateAngleReportBoss, 1.0, -1 },
	{ "shift", "baselineShift", kTextAttrBLShiftBoss, 1.0, ScriptData::kTextUnits },			// baselineShift: the typographic unit, not the text size's
																				//  (measured 2026-11-12: Q against points told them apart)
	{ "track", "tracking", kTextAttrTrackKernBoss, 0.001, -1 },
	{ "skew", "skew", kTextAttrSkewAngleBoss, 1.0, -1 },
	{ "tint", "fillTint", kTextAttrTintBoss, 1.0, -1 },
	{ "stroke", "strokeWeight", kTextAttrOutlineBoss, 1.0, ScriptData::kLineUnits }				// strokeWeight
};
const size_t kMeasureCount = sizeof(kMeasures) / sizeof(kMeasures[0]);

// Where a character stands, by name (given after i, n, u, code, word and para): the number of its line among the lines the
// text is laid out on and how many those are; its number in that line, how many of the text's characters the line holds,
// and v - 0 at the line's first, 1 at its last; x and y, the middle of the place it takes, in the rulers' units from the
// left and UP from the bottom of the box round the text (as kesWarp's), and that box's width and height.
const char* const kPlaceNames[] = { "line", "lines", "col", "cols", "v", "x", "y", "w", "h" };
const size_t kPlaceNameCount = sizeof(kPlaceNames) / sizeof(kPlaceNames[0]);

// The three ways a colour is given, and their parts.
const char* const kRGB[3] = { "red", "green", "blue" };
const char* const kCMYK[4] = { "cyan", "magenta", "yellow", "black" };
const char* const kHSB[3] = { "hue", "sat", "bri" };

double Held(double value, double low, double high)
{
	return (value < low) ? low : (value > high) ? high : value;
}

/** One of this file's undo steps begun, named `name`. nil with `why`.
	NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h). */
IAbortableCmdSeq* Begin(const char* name, std::string& why)
{
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return nil;
	}
	IAbortableCmdSeq* const sequence = CmdUtils::BeginAbortableCmdSeq("KIDMCPFormulaText");
	if (sequence == nil)
	{
		why = "InDesign's command sequence could not be begun";
		return nil;
	}
	PMString text(name);
	text.SetTranslatable(kFalse);
	sequence->SetName(text);
	return sequence;
}

/** A colour of the document with these values - one it has already (named or not), or a new unnamed one: KIDMCPColours (shared
	since 2026-11-16 with the SVG door). @param space kPMCsCalRGB (three parts, 0 to 1) or kPMCsCalCMYK (four). */
UID Colour(IDataBase* db, int32 space, const ColorArray& parts)
{
	return KIDMCPColours::Unnamed(db, space, parts);
}

/** Hue (degrees), saturation and brightness (0 to 1) as red, green and blue (0 to 1). */
void FromHSB(double hue, double sat, double bri, double& r, double& g, double& b)
{
	hue = hue - 360.0 * std::floor(hue / 360.0);
	const double c = bri * sat, h = hue / 60.0;
	const double x = c * (1.0 - std::fabs(h - 2.0 * std::floor(h / 2.0) - 1.0)), m = bri - c;
	r = g = b = 0.0;
	if (h < 1.0)		{ r = c; g = x; }
	else if (h < 2.0)	{ r = x; g = c; }
	else if (h < 3.0)	{ g = c; b = x; }
	else if (h < 4.0)	{ g = x; b = c; }
	else if (h < 5.0)	{ r = x; b = c; }
	else				{ r = c; b = x; }
	r += m;
	g += m;
	b += m;
}

/** What one character is given: each measure's value (in the attribute's own unit), and its colour's key. */
struct Given
{
	std::vector<double>	fValues;
	long long			fColour;	///< -1 none; otherwise the colour's parts packed (ColourOf unpacks)
	Given() : fColour(-1) {}
	bool operator==(const Given& other) const { return fColour == other.fColour && fValues == other.fValues; }
};

// What a picture draws where a character stands, by name (given after the places' names, when a picture is given): how dark
// the place shows on white paper (0 the paper's white, 1 black) and how much of it the picture draws on (0 to 1); and the
// place's colour as it shows on white paper, 0 to 255 each - picred, picgreen, picblue (red, green and blue are what a
// formula GIVES a character).
const char* const kPictureNames[] = { "dark", "cover", "picred", "picgreen", "picblue" };
const size_t kPictureNameCount = sizeof(kPictureNames) / sizeof(kPictureNames[0]);

const double kReach = 0.35;		///< of a character's place each way from its middle: the rest is left to the neighbours

/** What the picture draws over a character's place - where the character stands, or (stretch) the picture taken as lying
	over the box round the text. `reach`: how much of the place each way from its middle (0.5: all of it). */
bool SeenAt(const KIDMCPPictureRaster::Raster& raster, const KIDMCPCaret::Standing& at, bool stretch, const double box[4], double reach,
			KIDMCPPictureRaster::Seen& seen)
{
	double fx = 0.0, fy = 0.0, rx = 0.0, ry = 0.0;		// the middle, and the reach each way, as parts of the picture's box
	if (stretch)
	{
		// the picture taken as lying over the box round the text
		// (a character at the box's very edge - a space that ends a line, as wide as nothing - is in the box)
		const double textAcross = box[2] - box[0], textDown = box[3] - box[1];
		fx = std::min((at.fX - box[0]) / textAcross, 0.999999);
		fy = std::min((at.fY - box[1]) / textDown, 0.999999);
		rx = reach * at.fAcross / textAcross;
		ry = reach * at.fDown / textDown;
	}
	else
		raster.Parts(at.fX, at.fY, at.fAcross, at.fDown, reach, fx, fy, rx, ry);
	return raster.Over(fx, fy, rx, ry, seen);
}

/** The text a script object stands for: a Story itself (its own text, as story.texts[0] - not its tables' cells or its
	notes, nor the mark that ends it), or the range a text object stands for. model nil: no text. */
void OwnText(IScript* script, InterfacePtr<ITextModel>& model, TextIndex& first, int32& count)
{
	Utils<ITextScriptUtils> textScripts;
	model.reset(static_cast<ITextModel*>(script->QueryInterface(IID_ITEXTMODEL)));
	first = 0;
	count = 0;
	if (model != nil)
		count = model->GetPrimaryStoryThreadSpan() - 1;
	else if (textScripts.Exists())
	{
		model.reset(textScripts->QueryTextModel(script));
		if (model != nil)
		{
			const RangeData range = textScripts->GetScriptTextRange(script);
			first = range.Start(nil);
			count = range.End() - first;
		}
	}
}

/** The names a formula worked out once for each character of a text reads - i, n, u, code, word, para; where the character
	stands; what a picture draws there - and their values, character by character (kesStyleEach, kesTypeEach). */
class Each
{
public:
	Each() : fCount(0), fPlaced(false), fPictured(false), fStretch(false), fLines(0), fUx(1.0), fUy(1.0), fWord(0), fPara(0), fInWord(false)
	{
		fBox[0] = fBox[1] = fBox[2] = fBox[3] = 0.0;
	}

	/** How many names there are, and the names themselves in the order Give gives them (a caller's own come after). */
	static size_t Count() { return 6 + kPlaceNameCount + kPictureNameCount; }
	static void Names(std::vector<std::string>& names)
	{
		names.push_back("i");
		names.push_back("n");
		names.push_back("u");
		names.push_back("code");
		names.push_back("word");
		names.push_back("para");
		// Where the character stands - worked out only for a formula that reads one of them:
		for (size_t k = 0; k < kPlaceNameCount; ++k)
			names.push_back(kPlaceNames[k]);
		// What a picture draws there - read only when a picture is given:
		for (size_t k = 0; k < kPictureNameCount; ++k)
			names.push_back(kPictureNames[k]);
	}

	/** What the formula reads beyond a character's number, made ready: the places found (the text composed, and every
		character laid out somewhere), the picture drawn. keepClean is set when the story is composed for it - finding
		the places marks a document modified: a clean one is clean again if the call is refused afterwards (the caller lets
		go of it before it changes anything). */
	ErrorCode Prepare(KIDMCPFormula::Program& program, IScriptRequestData* data, IScript* script, ITextModel* model, TextIndex first, int32 count,
					  K2::scoped_ptr<IDataBase::SaveRestoreModifiedState>& keepClean, std::string& why)
	{
		IDataBase* const db = ::GetDataBase(model);
		fCount = count;
		bool reads = false;
		for (size_t k = 0; k < kPlaceNameCount; ++k)
			fPlaced = fPlaced || program.Uses(kPlaceNames[k]);
		for (size_t k = 0; k < kPictureNameCount; ++k)
			reads = reads || program.Uses(kPictureNames[k]);

		// The picture, when one is given: a page item of the text's own document.
		UIDRef picture(nil, kInvalidUID);
		ScriptData given;
		if (data->ExtractRequestData(p_KIDMCPColorPicture, given) == kSuccess && !given.IsEmpty())
		{
			InterfacePtr<IScript> pictureScript((given.GetType() == ScriptData::s_object) ? given.QueryObject() : nil);
			picture = (pictureScript != nil) ? ::GetUIDRef(pictureScript) : UIDRef(nil, kInvalidUID);
			InterfacePtr<IGeometry> geometry(picture, UseDefaultIID());
			if (picture.GetDataBase() != db || geometry == nil)
			{
				why = "the picture is a page item of the text's own document: a frame with an image, a shape, a group";
				return kInvalidParameterError;
			}
			fPictured = true;
		}
		if (reads && !fPictured)
		{
			why = "the formula reads what a picture draws where a character stands (dark, cover, picred, picgreen, picblue): give the picture - a page item - after the formula";
			return kInvalidParameterError;
		}
		if (fPictured && !reads)
		{
			why = "a picture is given, and the formula reads nothing of it: dark (0 the paper's white, 1 black), cover (0 to 1: how much of the place the picture draws on), picred, picgreen, picblue (0 to 255)";
			return kInvalidParameterError;
		}
		bool16 stretch = kFalse;
		ScriptData stretchData;
		if (data->ExtractRequestData(p_KIDMCPPlotStretch, stretchData) == kSuccess && !stretchData.IsEmpty())
			stretchData.GetBoolean(&stretch);
		fStretch = (stretch == kTrue);
		if (!fPlaced && !fPictured)
			return kSuccess;

		keepClean.reset(new (std::nothrow) IDataBase::SaveRestoreModifiedState(db));
		if (fPictured)
		{
			// Composed first, as print and export compose first: a story that waits for composition is drawn as it waits.
			InterfacePtr<IGlobalRecompose> recompose(db, db->GetRootUID(), UseDefaultIID());
			if (recompose != nil)
				recompose->ForceRecompositionToComplete();
			const ErrorCode drew = fRaster.Draw(picture, why);
			if (drew != kSuccess)
				return drew;
		}
		if (!KIDMCPCaret::Standings(model, first, count, fStanding, fLines, fBox, why))
			return kFailure;
		if (fPlaced)
			for (int32 i = 0; i < count; ++i)
				if (fStanding[static_cast<size_t>(i)].fLine < 0)
				{
					why = "character " + std::to_string(i) + " of the text is laid out nowhere (overset): a formula that reads where a character stands - line, lines, col, cols, v, x, y, w, h - needs every character laid out; make the frame larger, or style the part that shows";
					return kInvalidParameterError;
				}
		if (fPictured && fStretch && (!(fBox[2] - fBox[0] > 0.01) || !(fBox[3] - fBox[1] > 0.01)))
		{
			why = "the text takes no room to stretch the picture over";
			return kInvalidParameterError;
		}
		fUx = KIDMCPFormulaPath::PointsPerUnit(data, script, ScriptData::kXCoordinate);
		fUy = KIDMCPFormulaPath::PointsPerUnit(data, script, ScriptData::kYCoordinate);
		return kSuccess;
	}

	/** Character i's values given - the characters in their order, from the text's first. */
	void Give(KIDMCPFormula::Program& program, int32 i, const UTF32TextChar& c)
	{
		const bool space = (c == kTextChar_Space || c == kTextChar_CR || c == kTextChar_Tab || c == kTextChar_SoftCR || c == 0x3000);
		if (!space && !fInWord)
			fInWord = true;
		program.Give(0, static_cast<double>(i));
		program.Give(1, static_cast<double>(fCount));
		program.Give(2, (fCount > 1) ? static_cast<double>(i) / static_cast<double>(fCount - 1) : 0.0);
		program.Give(3, static_cast<double>(c.GetValue()));
		program.Give(4, static_cast<double>(fWord));
		program.Give(5, static_cast<double>(fPara));
		if (fPlaced)
		{
			const KIDMCPCaret::Standing& at = fStanding[static_cast<size_t>(i)];
			program.Give(6, static_cast<double>(at.fLine));
			program.Give(7, static_cast<double>(fLines));
			program.Give(8, static_cast<double>(at.fColumn));
			program.Give(9, static_cast<double>(at.fInLine));
			program.Give(10, (at.fInLine > 1) ? static_cast<double>(at.fColumn) / static_cast<double>(at.fInLine - 1) : 0.0);
			program.Give(11, (at.fX - fBox[0]) / fUx);
			program.Give(12, (fBox[3] - at.fY) / fUy);		// up from the box's bottom
			program.Give(13, (fBox[2] - fBox[0]) / fUx);
			program.Give(14, (fBox[3] - fBox[1]) / fUy);
		}
		if (fPictured)
		{
			// (a character laid out nowhere, or off the picture, stands on the paper's white: dark 0, cover 0)
			KIDMCPPictureRaster::Seen seen;
			const KIDMCPCaret::Standing& at = fStanding[static_cast<size_t>(i)];
			if (at.fLine >= 0)
				SeenAt(fRaster, at, fStretch, fBox, kReach, seen);
			const size_t from = 6 + kPlaceNameCount;
			program.Give(from, seen.fDark);
			program.Give(from + 1, seen.fCover);
			program.Give(from + 2, seen.fMean[0]);
			program.Give(from + 3, seen.fMean[1]);
			program.Give(from + 4, seen.fMean[2]);
		}
		// (the word and the paragraph the NEXT character is in)
		if (space && fInWord)
		{
			fInWord = false;
			++fWord;
		}
		if (c == kTextChar_CR)
			++fPara;
	}

private:
	int32								fCount;
	bool								fPlaced, fPictured, fStretch;
	std::vector<KIDMCPCaret::Standing>	fStanding;
	int32								fLines;
	double								fBox[4], fUx, fUy;
	KIDMCPPictureRaster::Raster			fRaster;
	int32								fWord, fPara;
	bool								fInWord;
};

}	// namespace


/* StyleEach
*/
ErrorCode KIDMCPFormulaText::StyleEach(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	// The text: a Story itself (its own text, as story.texts[0] - not its tables' cells or its notes, nor the mark that ends
	// it), or the range a text object stands for. (A Story is no Text in the DOM: story.kesStyleEach was "not a function"
	// until 2026-11-12 - the first thing a scripter writes.)
	InterfacePtr<ITextModel> model;
	TextIndex first = 0;
	int32 count = 0;
	OwnText(script, model, first, count);
	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	IDataBase* const db = ::GetDataBase(model);
	if (model == nil || cmds == nil || db == nil)
	{
		why = "this is no text - a story, a story's texts[0], a paragraph, a run of characters";
		return kInvalidParameterError;
	}
	if (count < 1)
	{
		why = "the text has no character to style";
		return kInvalidParameterError;
	}
	if (count > kMostCharacters)
	{
		why = "the text has " + std::to_string(count) + " characters: " + std::to_string(kMostCharacters) + " at the most in one call - a paragraph, or a run of characters, at a time";
		return kInvalidParameterError;
	}

	ScriptData given;
	PMString text;
	if (data->ExtractRequestData(p_KIDMCPPlotFormula, given) != kSuccess || given.IsEmpty() || given.GetPMString(text) != kSuccess)
	{
		why = "give the formula as a string - \"size = 10 + 6*sin(i/3)\", \"rotate = 20*sin(i/2); tint = 100 - 70*u\"";
		return kInvalidParameterError;
	}
	std::vector<std::string> names;
	Each::Names(names);
	KIDMCPFormula::Program program;
	if (!program.CompileValues(text.GetUTF8String(), names, why))
		return kInvalidParameterError;

	// Where each character stands and what a picture draws there, for a formula that reads them (Each::Prepare).
	K2::scoped_ptr<IDataBase::SaveRestoreModifiedState> keepClean;
	Each each;
	const ErrorCode prepared = each.Prepare(program, data, script, model, first, count, keepClean, why);
	if (prepared != kSuccess)
		return prepared;

	// What the formula gives.
	if (program.Gives("opacity") || program.Gives("alpha") || program.Gives("transparency"))
	{
		why = "a character has no opacity of its own in InDesign: tint (0 to 100) fades its colour towards the paper, and an item's opacity is the item's (transparencySettings)";
		return kInvalidParameterError;
	}
	std::vector<size_t> measures;
	std::vector<std::string> set, asNamed;		// (asNamed: the name the formula gives each by - the short one or the DOM's)
	for (size_t m = 0; m < kMeasureCount; ++m)
	{
		const bool shortName = program.Gives(kMeasures[m].fName), domName = std::string(kMeasures[m].fAlso) != kMeasures[m].fName && program.Gives(kMeasures[m].fAlso);
		if (shortName && domName)
		{
			why = std::string(kMeasures[m].fName) + " and " + kMeasures[m].fAlso + " are two names of one thing: one of them";
			return kInvalidParameterError;
		}
		if (shortName || domName)
		{
			measures.push_back(m);
			set.push_back(kMeasures[m].fName);
			asNamed.push_back(shortName ? kMeasures[m].fName : kMeasures[m].fAlso);
		}
	}
	bool rgb = false, cmyk = false, hsb = false;
	for (int i = 0; i < 3; ++i)
	{
		rgb = rgb || program.Gives(kRGB[i]);
		hsb = hsb || program.Gives(kHSB[i]);
	}
	for (int i = 0; i < 4; ++i)
		cmyk = cmyk || program.Gives(kCMYK[i]);
	if ((rgb ? 1 : 0) + (cmyk ? 1 : 0) + (hsb ? 1 : 0) > 1)
	{
		why = "the colour is given in more than one way: red, green and blue - or cyan, magenta, yellow and black - or hue, sat and bri";
		return kInvalidParameterError;
	}
	if (rgb || cmyk || hsb)
		set.push_back("colour");
	if (set.empty())
	{
		why = "the formula gives none of what a character can be given: size, width, height, rotate, shift, track, skew, tint, stroke (or the DOM's names for them: pointSize, horizontalScale, verticalScale, characterRotation, baselineShift, tracking, fillTint, strokeWeight), or a colour - red, green, blue; cyan, magenta, yellow, black; hue, sat, bri";
		return kInvalidParameterError;
	}

	// The limits each attribute sets itself: a value past one is held to it. And what one of the formula's units is in the
	// attribute's own - for a length, by the unit the DOM's property is in.
	std::vector<double> lows(measures.size(), -1.0e9), highs(measures.size(), 1.0e9), units(measures.size(), 1.0);
	for (size_t k = 0; k < measures.size(); ++k)
	{
		const Measure& measure = kMeasures[measures[k]];
		units[k] = measure.fUnit * ((measure.fLength >= 0) ? KIDMCPFormulaPath::PointsPerUnit(data, script, measure.fLength) : 1.0);
		InterfacePtr<ITextAttrRealNumber> number(::CreateObject2<ITextAttrRealNumber>(kMeasures[measures[k]].fBoss));
		PMReal low = 0, high = 0;
		if (number == nil)
		{
			why = std::string("InDesign has no attribute for ") + kMeasures[measures[k]].fName;
			return kFailure;
		}
		if (number->HasLimits(low, high))
		{
			lows[k] = ::ToDouble(low);
			highs[k] = ::ToDouble(high);
		}
	}

	// Every character's values.
	std::vector<Given> all(static_cast<size_t>(count));
	{
		TextIterator at(model, first);
		for (int32 i = 0; i < count; ++i, ++at)
		{
			const UTF32TextChar c = *at;
			each.Give(program, i, c);
			program.Work();

			Given& one = all[static_cast<size_t>(i)];
			one.fValues.resize(measures.size());
			for (size_t k = 0; k < measures.size(); ++k)
			{
				// ROUNDED AS IT IS GIVEN, THEN TURNED INTO POINTS - not the other way: rounded in points, "size = 12" in a
				//  document that measures text in Q came back from pointSize as 11.9999478 (measured 2026-11-12).
				const double asGiven = program.Value(asNamed[k]);
				const double value = (std::isfinite(asGiven) ? std::floor(asGiven * 1.0e4 + 0.5) / 1.0e4 : asGiven) * units[k];
				if (!std::isfinite(value))
				{
					why = asNamed[k] + " is not a number at character " + std::to_string(i) + " (i = " + std::to_string(i) + "): a division by 0, a square root of a negative?";
					return kInvalidParameterError;
				}
				one.fValues[k] = Held(value, lows[k], highs[k]);
			}
			if (rgb || hsb)
			{
				double r = 0.0, g = 0.0, b = 0.0;
				if (rgb)
				{
					r = program.Gives(kRGB[0]) ? program.Value(kRGB[0]) / 255.0 : 0.0;
					g = program.Gives(kRGB[1]) ? program.Value(kRGB[1]) / 255.0 : 0.0;
					b = program.Gives(kRGB[2]) ? program.Value(kRGB[2]) / 255.0 : 0.0;
				}
				else
				{
					const double hue = program.Gives(kHSB[0]) ? program.Value(kHSB[0]) : 0.0;
					const double sat = program.Gives(kHSB[1]) ? program.Value(kHSB[1]) / 100.0 : 1.0;
					const double bri = program.Gives(kHSB[2]) ? program.Value(kHSB[2]) / 100.0 : 1.0;
					if (!std::isfinite(hue) || !std::isfinite(sat) || !std::isfinite(bri))
					{
						why = "the colour is not made of numbers at character " + std::to_string(i);
						return kInvalidParameterError;
					}
					FromHSB(hue, Held(sat, 0.0, 1.0), Held(bri, 0.0, 1.0), r, g, b);
				}
				if (!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b))
				{
					why = "the colour is not made of numbers at character " + std::to_string(i);
					return kInvalidParameterError;
				}
				// (whole steps of 255: a colour asked for twice is the same colour)
				const long long R = static_cast<long long>(Held(r, 0.0, 1.0) * 255.0 + 0.5), G = static_cast<long long>(Held(g, 0.0, 1.0) * 255.0 + 0.5),
								B = static_cast<long long>(Held(b, 0.0, 1.0) * 255.0 + 0.5);
				one.fColour = (R << 16) | (G << 8) | B;
			}
			else if (cmyk)
			{
				long long key = 1;		// (a mark above the four parts, so it is no RGB key)
				for (int p = 0; p < 4; ++p)
				{
					const double part = program.Gives(kCMYK[p]) ? program.Value(kCMYK[p]) : 0.0;
					if (!std::isfinite(part))
					{
						why = "the colour is not made of numbers at character " + std::to_string(i);
						return kInvalidParameterError;
					}
					key = key * 1024 + static_cast<long long>(Held(part, 0.0, 100.0) * 10.0 + 0.5);		// tenths of a percent
				}
				one.fColour = key;
			}
		}
	}

	keepClean.reset();
	IAbortableCmdSeq* const sequence = Begin("Style Each Character", why);
	if (sequence == nil)
		return kFailure;

	// A run of characters given the same goes in one command.
	std::map<long long, UID> colours;
	ErrorCode result = kSuccess;
	for (int32 from = 0; from < count && result == kSuccess;)
	{
		int32 to = from + 1;
		while (to < count && all[static_cast<size_t>(to)] == all[static_cast<size_t>(from)])
			++to;
		const Given& one = all[static_cast<size_t>(from)];
		boost::shared_ptr<AttributeBossList> attrs(new AttributeBossList);
		for (size_t k = 0; k < measures.size() && result == kSuccess; ++k)
		{
			InterfacePtr<ITextAttrRealNumber> number(::CreateObject2<ITextAttrRealNumber>(kMeasures[measures[k]].fBoss));
			InterfacePtr<IAttrReport> report(number, UseDefaultIID());
			if (number == nil || report == nil)
			{
				result = kFailure;
				break;
			}
			number->Set(PMReal(one.fValues[k]));
			attrs->ApplyAttribute(report);
		}
		if (result == kSuccess && one.fColour >= 0)
		{
			UID colour = kInvalidUID;
			const std::map<long long, UID>::const_iterator had = colours.find(one.fColour);
			if (had != colours.end())
				colour = had->second;
			else
			{
				ColorArray parts;
				if (cmyk)
				{
					long long key = one.fColour;
					double four[4];
					for (int p = 3; p >= 0; --p, key /= 1024)
						four[p] = static_cast<double>(key % 1024) / 1000.0;
					for (int p = 0; p < 4; ++p)
						parts.push_back(PMReal(four[p]));
				}
				else
				{
					parts.push_back(PMReal(static_cast<double>((one.fColour >> 16) & 255) / 255.0));
					parts.push_back(PMReal(static_cast<double>((one.fColour >> 8) & 255) / 255.0));
					parts.push_back(PMReal(static_cast<double>(one.fColour & 255) / 255.0));
				}
				colour = Colour(db, cmyk ? kPMCsCalCMYK : kPMCsCalRGB, parts);
				colours[one.fColour] = colour;
			}
			InterfacePtr<ITextAttrUID> fill(::CreateObject2<ITextAttrUID>(kTextAttrColorBoss));
			InterfacePtr<IAttrReport> report(fill, UseDefaultIID());
			if (colour == kInvalidUID || fill == nil || report == nil)
			{
				why = "a colour could not be made in the document";
				result = kFailure;
			}
			else
			{
				fill->Set(colour);
				attrs->ApplyAttribute(report);
			}
		}
		if (result == kSuccess)
		{
			InterfacePtr<ICommand> apply(cmds->ApplyCmd(RangeData(first + from, first + to), attrs, kCharAttrStrandBoss));
			result = (apply != nil) ? CmdUtils::ProcessCommand(apply) : kFailure;
		}
		from = to;
	}
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the characters' values (its error " + std::to_string(static_cast<int>(result)) + ": " + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);

	ScriptListData answer;
	for (size_t i = 0; i < set.size(); ++i)
	{
		PMString one(set[i].c_str());
		one.SetTranslatable(kFalse);
		ScriptData value;
		value.SetPMString(one);
		answer.push_back(value);
	}
	data->AppendReturnData(script, methodID, ScriptData(answer));
	return kSuccess;
}

/* ColorFrom
*/
ErrorCode KIDMCPFormulaText::ColorFrom(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	// The text: a Story itself - ALL OF IT THAT IS LAID OUT, its tables' cells and its footnotes too (what shows is what a
	// picture is made of; StyleEach's story is its own text only, a formula's i counting along it) - or the range a text
	// object stands for.
	Utils<ITextScriptUtils> textScripts;
	InterfacePtr<ITextModel> model(static_cast<ITextModel*>(script->QueryInterface(IID_ITEXTMODEL)));
	TextIndex first = 0;
	int32 count = 0;
	if (model != nil)
		count = model->TotalLength();
	else if (textScripts.Exists())
	{
		model.reset(textScripts->QueryTextModel(script));
		if (model != nil)
		{
			const RangeData range = textScripts->GetScriptTextRange(script);
			first = range.Start(nil);
			count = range.End() - first;
		}
	}
	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	IDataBase* const db = ::GetDataBase(model);
	if (model == nil || cmds == nil || db == nil)
	{
		why = "this is no text - a story, a story's texts[0], a paragraph, a run of characters";
		return kInvalidParameterError;
	}
	if (count < 1 || model->TotalLength() < 2)
	{
		why = "the text has no character to colour";
		return kInvalidParameterError;
	}
	if (count > kMostCharacters)
	{
		why = "the text has " + std::to_string(count) + " characters: " + std::to_string(kMostCharacters) + " at the most in one call - a story's part at a time";
		return kInvalidParameterError;
	}

	// The picture: a page item of the text's own document.
	ScriptData given;
	InterfacePtr<IScript> pictureScript;
	if (data->ExtractRequestData(p_KIDMCPColorPicture, given) == kSuccess && given.GetType() == ScriptData::s_object)
		pictureScript.reset(given.QueryObject());
	const UIDRef picture = (pictureScript != nil) ? ::GetUIDRef(pictureScript) : UIDRef(nil, kInvalidUID);
	InterfacePtr<IGeometry> geometry(picture, UseDefaultIID());
	if (picture.GetDataBase() != db || geometry == nil)
	{
		why = "give the picture - a page item of the text's own document that stands where the text stands: a frame with an image, a shape, a group";
		return kInvalidParameterError;
	}
	int32 shades = 6;
	ScriptData shadesData;
	if (data->ExtractRequestData(p_KIDMCPColorShades, shadesData) == kSuccess && !shadesData.IsEmpty()
		&& (shadesData.GetInt32(&shades) != kSuccess || shades < 2 || shades > 16))
	{
		why = "shades is how many shades each of red, green and blue the colours are held to - a whole number, 2 to 16 (6 when left out)";
		return kInvalidParameterError;
	}
	bool16 stretch = kFalse;
	ScriptData stretchData;
	if (data->ExtractRequestData(p_KIDMCPPlotStretch, stretchData) == kSuccess && !stretchData.IsEmpty())
		stretchData.GetBoolean(&stretch);

	// Composed first, as print and export compose first (KIDMCPImageExport's Draw): a story that waits for composition is
	// drawn as it waits - a text frame a script had just made, given as the picture, drew no letter (measured 2026-11-12) -
	// and a table's cells stand where they were last composed. (Composing marks a document modified: a clean one is clean
	// again if the call is refused below - the colouring marks it for itself.)
	K2::scoped_ptr<IDataBase::SaveRestoreModifiedState> keepClean(new (std::nothrow) IDataBase::SaveRestoreModifiedState(db));
	{
		InterfacePtr<IGlobalRecompose> recompose(db, db->GetRootUID(), UseDefaultIID());
		if (recompose != nil)
			recompose->ForceRecompositionToComplete();
	}

	// The picture drawn by itself, as it prints (KIDMCPPictureRaster: where it draws nothing - the corners of a star's box, a
	// hole - a character is left as it is) - and where the characters stand, on the pasteboard.
	KIDMCPPictureRaster::Raster raster;
	const ErrorCode drew = raster.Draw(picture, why);
	if (drew != kSuccess)
		return drew;
	std::vector<KIDMCPCaret::Standing> standing;
	int32 lineCount = 0;
	double box[4] = { 0.0, 0.0, 0.0, 0.0 };
	std::vector<UID> columns;
	if (!KIDMCPCaret::Standings(model, first, count, standing, lineCount, box, why, &columns))
		return kFailure;
	// The picture may not hold the text itself - the text's own frame, a group that frame is in: the characters would be
	// drawn into the picture, and take their own colour, darkened, back (measured 2026-11-12: a frame filled red gave its
	// own text 153 51 51).
	for (size_t k = 0; k < columns.size(); ++k)
	{
		UID at = columns[k];
		for (int32 step = 0; step < 32 && at != kInvalidUID; ++step)
		{
			if (at == picture.GetUID())
			{
				why = "the picture holds the text itself (the text's own frame, or a group that frame is in), and the text would be drawn into the picture: give the fill to a shape behind the frame, and that shape as the picture";
				return kInvalidParameterError;
			}
			InterfacePtr<IHierarchy> hierarchy(db, at, UseDefaultIID());
			at = (hierarchy != nil) ? hierarchy->GetParentUID() : kInvalidUID;
		}
	}
	const double textAcross = box[2] - box[0], textDown = box[3] - box[1];
	if (stretch && (!(textAcross > 0.01) || !(textDown > 0.01)))
	{
		why = "the text takes no room to stretch the picture over";
		return kInvalidParameterError;
	}

	// Each character's colour: the mean of what the picture draws over the middle of the character's place - each pixel by
	// how much of it the picture covers - shown on white paper at the MOST the picture covers there: an edge's half-covered
	// pixels do not pale the colour (the first line of a text stretched over a red square took 255 51 51 from them), and a
	// picture at 30 % gives its pale colour. Each of red, green and blue is held to `shades` shades. -1 - the character is
	// left as it is: its middle is off the picture, the picture draws on less than half of its place, or it is laid out
	// nowhere.
	std::vector<long long> keys(static_cast<size_t>(count), -1);
	int32 coloured = 0;
	for (int32 i = 0; i < count; ++i)
	{
		const KIDMCPCaret::Standing& at = standing[static_cast<size_t>(i)];
		KIDMCPPictureRaster::Seen seen;
		if (at.fLine < 0 || !SeenAt(raster, at, stretch == kTrue, box, kReach, seen) || !seen.fOn)
			continue;
		long long key = 0;
		for (int32 part = 0; part < 3; ++part)
		{
			const long long shade = static_cast<long long>(seen.fShown[part] / 255.0 * (shades - 1) + 0.5);
			key = (key << 8) | static_cast<long long>(static_cast<double>(shade) / (shades - 1) * 255.0 + 0.5);
		}
		keys[static_cast<size_t>(i)] = key;
	}
	// The mark that ends one of the story's threads - its own text, a cell's, a footnote's - is no character to colour;
	// and so no run of one colour goes from one thread into the next.
	for (TextIndex at = first; at < first + count;)
	{
		TextIndex threadStart = 0;
		int32 threadSpan = 0;
		InterfacePtr<ITextStoryThread> thread(model->QueryStoryThread(at, &threadStart, &threadSpan));
		if (thread == nil || threadSpan < 1)
			break;
		const TextIndex last = threadStart + threadSpan - 1;
		if (last >= first && last < first + count)
			keys[static_cast<size_t>(last - first)] = -1;
		at = last + 1;
	}
	for (int32 i = 0; i < count; ++i)
		if (keys[static_cast<size_t>(i)] >= 0)
			++coloured;
	if (coloured == 0)
	{
		why = stretch ? "the picture draws nothing: is it hidden, or without a fill?"
					  : "none of the text stands on what the picture draws: put the picture where the text is (under it or over it), showing - or pass stretch true, and the picture is taken as lying over the text wherever it stands";
		return kInvalidParameterError;
	}

	keepClean.reset();
	IAbortableCmdSeq* const sequence = Begin("Colour Text from Picture", why);
	if (sequence == nil)
		return kFailure;

	// A run of characters of one colour goes in one command.
	std::map<long long, UID> colours;
	ErrorCode result = kSuccess;
	for (int32 from = 0; from < count && result == kSuccess;)
	{
		int32 to = from + 1;
		while (to < count && keys[static_cast<size_t>(to)] == keys[static_cast<size_t>(from)])
			++to;
		const long long key = keys[static_cast<size_t>(from)];
		if (key >= 0)
		{
			UID colour = kInvalidUID;
			const std::map<long long, UID>::const_iterator had = colours.find(key);
			if (had != colours.end())
				colour = had->second;
			else
			{
				ColorArray parts;
				parts.push_back(PMReal(static_cast<double>((key >> 16) & 255) / 255.0));
				parts.push_back(PMReal(static_cast<double>((key >> 8) & 255) / 255.0));
				parts.push_back(PMReal(static_cast<double>(key & 255) / 255.0));
				colour = Colour(db, kPMCsCalRGB, parts);
				colours[key] = colour;
			}
			InterfacePtr<ITextAttrUID> fill(::CreateObject2<ITextAttrUID>(kTextAttrColorBoss));
			InterfacePtr<IAttrReport> report(fill, UseDefaultIID());
			if (colour == kInvalidUID || fill == nil || report == nil)
			{
				why = "a colour could not be made in the document";
				result = kFailure;
			}
			else
			{
				fill->Set(colour);
				boost::shared_ptr<AttributeBossList> attrs(new AttributeBossList);
				attrs->ApplyAttribute(report);
				InterfacePtr<ICommand> apply(cmds->ApplyCmd(RangeData(first + from, first + to), attrs, kCharAttrStrandBoss));
				result = (apply != nil) ? CmdUtils::ProcessCommand(apply) : kFailure;
			}
		}
		from = to;
	}
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the characters' colours (its error " + std::to_string(static_cast<int>(result)) + ": " + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);

	ScriptData answer;
	answer.SetInt32(coloured);
	data->AppendReturnData(script, methodID, answer);
	return kSuccess;
}


namespace
{

const size_t kMostChoices = 10000;		///< characters to choose from, of one kesTypeEach
const size_t kMostFrames = 64;			///< frames drawn for one kesInk

/** A character that can be typed, and typed over: not a line's or a paragraph's end, a tab, or a mark InDesign keeps a
	place by (an anchored item's, a note's, a table's, a page number's). */
bool Typed(const UTF32TextChar& c)
{
	const uint32 value = static_cast<uint32>(c.GetValue());
	return value >= 0x20 && value != 0x7F && value != 0xFEFF && value != 0xFFFC;
}

}	// namespace


/* TypeEach
*/
ErrorCode KIDMCPFormulaText::TypeEach(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	// The text: as kesStyleEach's - a Story's own text, or the range a text object stands for.
	InterfacePtr<ITextModel> model;
	TextIndex first = 0;
	int32 count = 0;
	OwnText(script, model, first, count);
	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	IDataBase* const db = ::GetDataBase(model);
	if (model == nil || cmds == nil || db == nil)
	{
		why = "this is no text - a story, a story's texts[0], a paragraph, a run of characters";
		return kInvalidParameterError;
	}
	if (count < 1)
	{
		why = "the text has no character to type over";
		return kInvalidParameterError;
	}
	// A LOCKED STORY IS REFUSED IN WORDS, BEFORE ANYTHING IS WORKED OUT (2026-12-13): InDesign's replace command looks at the
	//  lock itself, and all that came back was "its error 1" with nothing a person could act on. (kesStyleEach and kesColorFrom
	//  give formatting, which the lock does not hold - a script's own pointSize goes through it too.)
	if (KIDMCPStoryLock::Held(::GetUIDRef(model)))
	{
		why = std::string("nothing typed over: ") + KIDMCPStoryLock::HeldWords();
		return kObjectIsLockedError;
	}
	if (count > kMostCharacters)
	{
		why = "the text has " + std::to_string(count) + " characters: " + std::to_string(kMostCharacters) + " at the most in one call - a paragraph, or a run of characters, at a time";
		return kInvalidParameterError;
	}

	// The characters to choose from, in the order given.
	ScriptData given;
	PMString chosen;
	if (data->ExtractRequestData(p_KIDMCPTypeCharacters, given) != kSuccess || given.IsEmpty() || given.GetPMString(chosen) != kSuccess)
	{
		why = "give the characters to choose from as a string - \" .:-=+*#%@\", \"0123456789\"";
		return kInvalidParameterError;
	}
	chosen.SetTranslatable(kFalse);
	std::vector<UTF32TextChar> choice;
	{
		const WideString wide(chosen);
		for (WideString::const_iterator at = wide.begin(); at != wide.end(); ++at)
			choice.push_back(*at);
	}
	if (choice.empty() || choice.size() > kMostChoices)
	{
		why = choice.empty() ? "there is no character to choose from: give them as a string - \" .:-=+*#%@\""
							 : std::to_string(choice.size()) + " characters to choose from: " + std::to_string(kMostChoices) + " at the most";
		return kInvalidParameterError;
	}
	for (size_t k = 0; k < choice.size(); ++k)
		if (!Typed(choice[k]))
		{
			why = "character " + std::to_string(k) + " of those to choose from cannot be typed over another: a line's end, a tab, or a mark InDesign keeps a place by";
			return kInvalidParameterError;
		}

	// The formula: kesStyleEach's names, and count - how many characters there are to choose from.
	ScriptData formula;
	PMString text;
	if (data->ExtractRequestData(p_KIDMCPPlotFormula, formula) != kSuccess || formula.IsEmpty() || formula.GetPMString(text) != kSuccess)
	{
		why = "give the formula as a string - \"pick = dark\" (0 to 1 along the characters), \"nth = i + 3\" (the number among them)";
		return kInvalidParameterError;
	}
	std::vector<std::string> names;
	Each::Names(names);
	names.push_back("count");
	KIDMCPFormula::Program program;
	if (!program.CompileValues(text.GetUTF8String(), names, why))
		return kInvalidParameterError;
	const bool byPick = program.Gives("pick"), byNth = program.Gives("nth");
	if (byPick == byNth)
	{
		why = byPick ? "pick and nth are two ways to say which character: one of them"
					 : "the formula gives neither pick (0 to 1 along the characters to choose from: 0 the first, 1 the last) nor nth (the chosen one's number among them, from 0; past the last it goes round) - \"pick = dark\", \"nth = i + 3\"";
		return kInvalidParameterError;
	}
	K2::scoped_ptr<IDataBase::SaveRestoreModifiedState> keepClean;
	Each each;
	const ErrorCode prepared = each.Prepare(program, data, script, model, first, count, keepClean, why);
	if (prepared != kSuccess)
		return prepared;

	// Each character's new one: its number among those to choose from, or -1 - it stays.
	const int32 choices = static_cast<int32>(choice.size());
	const std::string asked(byPick ? "pick" : "nth");
	std::vector<int32> picked(static_cast<size_t>(count), -1);
	int32 changed = 0;
	{
		TextIterator at(model, first);
		for (int32 i = 0; i < count; ++i, ++at)
		{
			const UTF32TextChar c = *at;
			each.Give(program, i, c);
			program.Give(Each::Count(), static_cast<double>(choices));
			program.Work();
			if (!Typed(c))
				continue;
			const double value = program.Value(asked);
			if (!std::isfinite(value))
			{
				why = asked + " is not a number at character " + std::to_string(i) + " (i = " + std::to_string(i) + "): a division by 0, a square root of a negative?";
				return kInvalidParameterError;
			}
			if (value < 0.0)
				continue;		// a negative one: the character stays
			int32 index = byPick ? static_cast<int32>(std::floor(std::min(value, 1.0) * (choices - 1) + 0.5))
								 : static_cast<int32>(std::fmod(std::floor(value + 0.5), static_cast<double>(choices)));
			index = std::max<int32>(0, std::min<int32>(choices - 1, index));
			if (choice[static_cast<size_t>(index)] != c)
			{
				picked[static_cast<size_t>(i)] = index;
				++changed;
			}
		}
	}
	if (changed == 0)
	{
		data->AppendReturnData(script, methodID, ScriptData(static_cast<int32>(0)));
		return kSuccess;
	}

	keepClean.reset();
	IAbortableCmdSeq* const sequence = Begin("Type Each Character", why);
	if (sequence == nil)
		return kFailure;

	// What takes a stretch's place takes the formatting of the stretch's first character: a stretch typed in one command
	// ends where the formatting changes, so every character keeps its own. (As many characters go in as come out: the
	// places of those after do not move.)
	InterfacePtr<IAttributeStrand> strand(static_cast<IAttributeStrand*>(model->QueryStrand(kCharAttrStrandBoss, IID_IATTRIBUTESTRAND)));
	ErrorCode result = kSuccess;
	for (int32 from = 0; from < count && result == kSuccess;)
	{
		if (picked[static_cast<size_t>(from)] < 0)
		{
			++from;
			continue;
		}
		int32 left = 1;
		if (strand != nil)
			strand->GetStyleUID(first + from, &left);
		const int32 end = std::min(count, from + std::max<int32>(left, 1));
		int32 to = from + 1;
		while (to < end && picked[static_cast<size_t>(to)] >= 0)
			++to;
		boost::shared_ptr<WideString> typed(new WideString);
		for (int32 k = from; k < to; ++k)
			typed->Append(choice[static_cast<size_t>(picked[static_cast<size_t>(k)])]);
		InterfacePtr<ICommand> replace(cmds->ReplaceCmd(first + from, to - from, typed));
		result = (replace != nil) ? CmdUtils::ProcessCommand(replace) : kFailure;
		from = to;
	}
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		why = "InDesign did not take the characters (its error " + std::to_string(static_cast<int>(result)) + ": " + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);

	data->AppendReturnData(script, methodID, ScriptData(changed));
	return kSuccess;
}


/* Ink
*/
ErrorCode KIDMCPFormulaText::Ink(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	TextIndex first = 0;
	int32 count = 0;
	OwnText(script, model, first, count);
	IDataBase* const db = ::GetDataBase(model);
	if (model == nil || db == nil)
	{
		why = "this is no text - a story, a story's texts[0], a paragraph, a run of characters";
		return kInvalidParameterError;
	}
	if (count > kMostCharacters)
	{
		why = "the text has " + std::to_string(count) + " characters: " + std::to_string(kMostCharacters) + " at the most in one reading";
		return kInvalidParameterError;
	}
	ScriptListData all;
	if (count < 1)
	{
		data->AppendReturnData(script, propID, ScriptData(all));
		return kSuccess;
	}

	// Composed first, as print and export compose first (a story that waits for composition is drawn as it waits); composing
	// and drawing leave a clean document clean.
	IDataBase::SaveRestoreModifiedState keepClean(db);
	{
		InterfacePtr<IGlobalRecompose> recompose(db, db->GetRootUID(), UseDefaultIID());
		if (recompose != nil)
			recompose->ForceRecompositionToComplete();
	}
	std::vector<KIDMCPCaret::Standing> standing;
	int32 lineCount = 0;
	double box[4] = { 0.0, 0.0, 0.0, 0.0 };
	std::vector<UID> columns;
	if (!KIDMCPCaret::Standings(model, first, count, standing, lineCount, box, why, &columns))
		return kFailure;

	// The frames the text stands in, each drawn by itself: from a text column up to the spline that is its frame - a text
	// frame, a path with text on it.
	std::vector<UID> frames;
	std::vector<int32> frameOf(columns.size(), -1);		// a column's frame: its number among `frames`
	for (size_t k = 0; k < columns.size(); ++k)
	{
		UID at = columns[k], frame = kInvalidUID;
		// (text on a path: the path is not above its text's column in the hierarchy - the column itself names it)
		InterfacePtr<ITOPFrameData> onPath(db, at, UseDefaultIID());
		if (onPath != nil)
			frame = onPath->GetMainSplineItemUID();
		else
			for (int32 level = 0; level < 5 && at != kInvalidUID && frame == kInvalidUID; ++level)
			{
				InterfacePtr<IHierarchy> hierarchy(db, at, UseDefaultIID());
				at = (hierarchy != nil) ? hierarchy->GetParentUID() : kInvalidUID;
				if (at != kInvalidUID && db->GetClass(at) == kSplineItemBoss)
					frame = at;
			}
		if (frame == kInvalidUID)
			continue;
		frameOf[k] = static_cast<int32>(std::find(frames.begin(), frames.end(), frame) - frames.begin());
		if (static_cast<size_t>(frameOf[k]) == frames.size())
			frames.push_back(frame);
	}
	if (frames.empty() || frames.size() > kMostFrames)
	{
		why = frames.empty() ? "the text stands in no frame of its own that can be drawn by itself (it is laid out nowhere, or in a table's cells): ink is read from text in a text frame or on a path"
							 : "the text stands in " + std::to_string(frames.size()) + " frames: " + std::to_string(kMostFrames) + " at the most in one reading - a part of it at a time";
		return kInvalidParameterError;
	}
	// Drawn fine enough that the smallest line is 48 pixels high: at 72 pixels an inch a thin stroke is drawn fatter than it
	// is, and the same letter inked a quarter of its place at 10 points and a sixth at 40 (measured 2026-11-12).
	// (a line's height is its caret's length, whichever way the caret runs: of a horizontal line set straight that is the
	//  place's height - of a frame turned 90 degrees, of vertical text and of a slanted place it is not, and those were
	//  drawn at another fineness: W read 0.147 turned 90 degrees and 0.170 set straight, measured 2026-11-13)
	double least = 1.0e9;
	for (int32 i = 0; i < count; ++i)
	{
		const KIDMCPCaret::Standing& at = standing[static_cast<size_t>(i)];
		const double high = std::hypot(at.fCorners[2] - at.fCorners[0], at.fCorners[3] - at.fCorners[1]);
		if (at.fLine >= 0 && high > 0.5)
			least = std::min(least, high);
	}
	const double finest = (least < 1.0e9) ? std::max(72.0, std::min(600.0, 72.0 * 48.0 / least)) : 72.0;

	// Each character: how much of its place - all of it - its frame draws on. One frame at a time - drawn, read, let go -
	// so that a text standing in many frames holds one frame's pixels and never all of them (a frame is up to 3000 pixels
	// a side, four bytes a pixel). A character is read from its own frame - the one its line stands in - and from no
	// other that lies over the place; the frame's picture takes in the places of its characters, which a path's box does
	// not hold (text on a path stands off the path) and a text frame's nearly always does.
	std::vector<double> ink(static_cast<size_t>(count), 0.0);
	for (size_t k = 0; k < frames.size(); ++k)
	{
		double places[4] = { 0.0, 0.0, 0.0, 0.0 };		// the box round this frame's characters, on the pasteboard
		bool any = false;
		for (int32 i = 0; i < count; ++i)
		{
			const KIDMCPCaret::Standing& at = standing[static_cast<size_t>(i)];
			if (at.fLine < 0 || at.fIn < 0 || frameOf[static_cast<size_t>(at.fIn)] != static_cast<int32>(k))
				continue;
			const double left = at.fX - at.fAcross / 2.0, top = at.fY - at.fDown / 2.0, right = at.fX + at.fAcross / 2.0, bottom = at.fY + at.fDown / 2.0;
			places[0] = any ? std::min(places[0], left) : left;
			places[1] = any ? std::min(places[1], top) : top;
			places[2] = any ? std::max(places[2], right) : right;
			places[3] = any ? std::max(places[3], bottom) : bottom;
			any = true;
		}
		if (!any)
			continue;
		KIDMCPPictureRaster::Raster raster;
		const ErrorCode drew = raster.Draw(UIDRef(db, frames[k]), why, 3000.0, finest, places);
		if (drew != kSuccess)
			return drew;
		for (int32 i = 0; i < count; ++i)
		{
			const size_t n = static_cast<size_t>(i);
			const KIDMCPCaret::Standing& at = standing[n];
			if (at.fLine < 0 || at.fIn < 0 || frameOf[static_cast<size_t>(at.fIn)] != static_cast<int32>(k))
				continue;
			KIDMCPPictureRaster::Seen seen;
			bool read = false;
			if (at.fSlanted)
			{
				// A place that stands slanted - a turned frame's character, one on a curve, skewed text - is read inside its
				// own four corners: the upright box round it holds its neighbours' ink as well (W, a full stop and @ read
				// 0.082, 0.084 and 0.082 in a frame turned 30 degrees, measured 2026-11-13).
				read = raster.OverCorners(at.fCorners, seen, 64);
			}
			else
			{
				double fx = 0.0, fy = 0.0, rx = 0.0, ry = 0.0;
				raster.Parts(at.fX, at.fY, at.fAcross, at.fDown, 0.5, fx, fy, rx, ry);
				read = raster.Over(fx, fy, rx, ry, seen, 64);
			}
			if (read)
				ink[n] = seen.fCover;
		}
	}
	// One number for each character A SCRIPT COUNTS (2026-12-19, as kesAki): a table's rows after the first each stand in the
	// text as one more character the DOM's characters do not show - with those in, every number after a table stood
	// (rows - 1) off the character it is of.
	TextIterator character(model, first);
	for (int32 i = 0; i < count; ++i, ++character)
	{
		if ((*character).GetValue() == static_cast<uint32>(kTextChar_TableContinued))
			continue;
		ScriptData one;
		one.SetPMReal(PMReal(std::floor(ink[static_cast<size_t>(i)] * 1.0e4 + 0.5) / 1.0e4));
		all.push_back(one);
	}
	data->AppendReturnData(script, propID, ScriptData(all));
	return kSuccess;
}

/* QueryOwnText
*/
ITextModel* KIDMCPFormulaText::QueryOwnText(IScript* script, int32& first, int32& count)
{
	InterfacePtr<ITextModel> model;
	TextIndex start = 0;
	OwnText(script, model, start, count);
	first = start;
	return model.forget();
}

// End, KIDMCPFormulaText.cpp.
