//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - paths out of arithmetic, for a script. See KIDMCPFormulaPath.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ICommand.h"
#include "ICommandSequence.h"			// IAbortableCmdSeq
#include "IGeometry.h"
#include "IGraphicAttributeUtils.h"		// a shape's fill and stroke read, a part's fill and tint set (kesSolid)
#include "IGraphicStyleDescriptor.h"
#include "IHierarchy.h"					// a group's items, back to front (kesSolid)
#include "IHierarchyCmdData.h"			// a curve's back item put just behind it (kesPlot's back)
#include "INewPageItemCmdData.h"		// kDefaultGraphicAttributes - the back item made
#include "IPathUtils.h"					// CreateSpline - the back item made
#include "ISwatchUtils.h"				// GetNoneSwatchUID - a stroke of None gives the walls the fill
#include "ISwatchList.h"				// FindSwatch - kesSolid's sides given by a swatch's name
#include "IRenderingObject.h"			// a Swatch given as an object is one (kesSolid's sides)
#include "IGlobalRecompose.h"			// ForceRecompositionToComplete - a window is drawn composed (ShowNow)
#include "IMainItemTOPData.h"			// GetAbscissae / SetAbscissae - a text on a path's brackets
#include "IPathGeometry.h"
#include "IPMPointData.h"				// the brackets command's two numbers
#include "IScript.h"
#include "IScriptRequestData.h"
#include "IScriptUtils.h"				// SetScriptingTag - the door to a label's write
#include "ITOPOptionsCmdData.h"			// the text on a path's options - picked up, and applied with its flip turned over (kesTurn)
#include "TextOnPathID.h"				// kPickUpTOPAttributesCmdBoss, kApplyTOPAttributesCmdBoss
#include "CmdUtils.h"
#include "Command.h"					// the brackets command's base
#include "ErrorUtils.h"
#include "GenericID.h"					// kAddToHierarchyCmdBoss, kRemoveFromHierarchyCmdBoss - the back item's place
#include "GraphicTypes.h"				// kPMButtCap, kPMMiterJoin - the back item's stroke when the item's cannot be read
#include "GroupID.h"					// kGroupItemBoss - what kesSolid draws into
#include "LayerID.h"					// kSpreadLayerBoss - where a back item can be made (a layer, a group)
#include "PageItemScrapID.h"			// kDeleteCmdBoss - the back item taken away
#include "PathTypes.h"
#include "PersistUtils.h"				// ::GetUIDRef
#include "PMMatrix.h"
#include "PMPathPoint.h"
#include "PMPoint.h"
#include "ScriptData.h"
#include "ScriptingID.h"				// kInvalidParameterError
#include "SplineID.h"					// kSplineItemBoss, kSetSplineFramePointsCmdBoss
#include "TextID.h"						// kInlineBoss - an anchor: what is taken away from under it takes the anchor along
#include "TransformUtils.h"				// InnerToPasteboardMatrix
#include "UIDList.h"
#include "Utils.h"

#include "IKIDMCPUiReader.h"			// RedrawFrontView, FrontLayoutView - the window is the UI half's (ShowNow)
#include "KIDMCPCurveMath.h"
#include "KIDMCPEnumWords.h"			// AsWord - KesShapeName's members as the shapes' names
#include "KIDMCPFormula.h"
#include "KIDMCPGrow.h"			// IsRules - a text that is rules is not read as a formula
#include "KIDMCPPicture.h"		// Draw - what a text draws, whichever kind it is
#include "KIDMCPFormulaPath.h"
#include "KIDMCPImageExport.h"			// RecordFrame - a recording takes what kesShowNow shows
#include "KIDMCPItemSize.h"				// WhyLocked, RulersZero
#include "KIDMCPScriptingDefs.h"
#include "KIDMCPSolid.h"				// Solid - a flat shape pushed back to a solid and seen (kesSolid)
#include "KIDMCPTurn.h"					// Turn - a flat shape turned in space and seen (kesTurn)

#include <windows.h>					// GetTickCount64, Sleep (ShowNow)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>						// strtoul - the back item's UID in a label
#include <map>
#include <string>
#include <vector>

namespace
{

using KIDMCPCurveMath::Knot;
using KIDMCPCurveMath::Path;
using KIDMCPCurveMath::Paths;
using KIDMCPCurveMath::Pt;

const char* const kFormulaLabel = "kesFormula";
const char* const kBoxLabel = "kesPlotBox";
const char* const kWholeLabel = "kesWholePath";

const size_t kMostKnots = 20000;		///< of one plot: a curve that needs more is refused in words
const size_t kMostSolidParts = 2000;	///< of one solid (kesSolid): one path item each - a shape that needs more is refused in words
const double kLeastLetteredPart = 0.05;	///< points: the shortest part of a path that has text on it (kesDrawPart)
/** The most rows an answer holds (kesPointsAlong's places, kesWorkOut's table). WHY NOT MORE: every row is an array the
	script engine makes, and ExtendScript grows slow out of proportion with the arrays it holds (measured 2026-11-12, InDesign
	21.0.2: 20000 rows 0.3 to 0.4 s, 50000 rows 3.7 s, 100000 rows 22 s with InDesign not answering - and a script's own loop
	that makes 20000 arrays of three takes a second). */
const int32 kMostRows = 20000;
const double kPi = 3.14159265358979323846;

/** The page item a path method is called on: a spline item, not locked. */
bool ItemOf(IScript* script, UIDRef& item, std::string& why)
{
	item = ::GetUIDRef(script);
	IDataBase* const db = item.GetDataBase();
	InterfacePtr<IPathGeometry> path(item, UseDefaultIID());
	if (db == nil || db->GetClass(item.GetUID()) != kSplineItemBoss || path == nil)
	{
		why = "this item has no path of its own (a group, a picture inside its frame - its frame has one)";
		return false;
	}
	return true;
}

/** The item's paths, in its own coordinates; each point's kind kept as the knot's mark. */
void ReadPaths(const UIDRef& item, Paths& out)
{
	out.clear();
	InterfacePtr<IPathGeometry> geometry(item, UseDefaultIID());
	if (geometry == nil)
		return;
	const int32 paths = geometry->GetNumPaths();
	for (int32 p = 0; p < paths; ++p)
	{
		Path path;
		path.closed = geometry->IsPathClosed(p) != kFalse;
		const int32 points = geometry->GetNumPoints(p);
		path.knots.reserve(static_cast<size_t>(points));
		for (int32 n = 0; n < points; ++n)
		{
			const PMPathPoint& point = geometry->GetNthPoint(p, n);
			Knot knot;
			knot.in = Pt(::ToDouble(point.GetLeftDirPoint().X()), ::ToDouble(point.GetLeftDirPoint().Y()));
			knot.at = Pt(::ToDouble(point.GetAnchorPoint().X()), ::ToDouble(point.GetAnchorPoint().Y()));
			knot.out = Pt(::ToDouble(point.GetRightDirPoint().X()), ::ToDouble(point.GetRightDirPoint().Y()));
			knot.kind = static_cast<int>(point.GetAnchorType());
			path.knots.push_back(knot);
		}
		out.push_back(path);
	}
}

size_t Knots(const Paths& paths)
{
	size_t count = 0;
	for (size_t i = 0; i < paths.size(); ++i)
		count += paths[i].knots.size();
	return count;
}

bool Same(const Pt& a, const Pt& b)
{
	return a.x == b.x && a.y == b.y;
}

/** The kind of point a knot is: its own mark when it came from a path, read from its handles when it was made here - a
	line's point with no handle, a smooth point when its handles lie in one line through it, a corner otherwise. */
PMPathPointType KindOf(const Knot& knot)
{
	if (knot.kind == static_cast<int>(kL) || knot.kind == static_cast<int>(kCS) || knot.kind == static_cast<int>(kCK))
		return static_cast<PMPathPointType>(knot.kind);
	const bool in = !Same(knot.in, knot.at), out = !Same(knot.out, knot.at);
	if (!in && !out)
		return kL;
	if (in && out)
	{
		const double ax = knot.at.x - knot.in.x, ay = knot.at.y - knot.in.y, bx = knot.out.x - knot.at.x, by = knot.out.y - knot.at.y;
		const double la = std::sqrt(ax * ax + ay * ay), lb = std::sqrt(bx * bx + by * by);
		if (std::fabs(ax * by - ay * bx) <= 1.0e-6 * la * lb && ax * bx + ay * by > 0.0)
			return kCS;
	}
	return kCK;
}

/** `paths` made the item's path (kSetSplineFramePointsCmdBoss, the command's own IPathGeometry the new path - as
	KIDMCPSmoothPath closes its fitted path). Inside the caller's sequence. */
ErrorCode WritePaths(const UIDRef& item, const Paths& paths, std::string& why)
{
	InterfacePtr<ICommand> set(CmdUtils::CreateCommand(kSetSplineFramePointsCmdBoss));
	InterfacePtr<IPathGeometry> into(set, IID_IPATHGEOMETRY);
	if (set == nil || into == nil)
	{
		why = "InDesign's command that sets a path could not be made";
		return kFailure;
	}
	int32 made = 0;
	for (size_t p = 0; p < paths.size(); ++p)
	{
		const Path& path = paths[p];
		if (path.knots.empty())
			continue;
		const int32 index = into->AddNewPath(static_cast<int32>(path.knots.size()));
		for (size_t k = 0; k < path.knots.size(); ++k)
		{
			const Knot& knot = path.knots[k];
			into->AddPoint(index, PMPathPoint(KindOf(knot), PMPoint(knot.in.x, knot.in.y), PMPoint(knot.at.x, knot.at.y), PMPoint(knot.out.x, knot.out.y)));
		}
		if (path.closed && path.knots.size() > 1)
			into->ClosePath(index);
		++made;
	}
	if (made == 0)
	{
		why = "there is no path to set";
		return kFailure;
	}
	// THE COMMAND ASKS NOTHING OF WHERE THE PATH LIES (measured 2026-12-13: a plot at a scale of a million points, a dot a
	//  million points away, a shape seen 10000 times as large and a place warped a million points off were all written, the item
	//  left where no window shows it - and the DOM's own entirePath writes 1e9 pt): a path that would reach more than InDesign's
	//  largest page side (15552 pt) past its spread's bounds, or to what is no number, is refused (KIDMCPItemSize::
	//  PathOutOfMeasure - wider than the limit of kesX and kesPutEach: a circle thousands of points across may show its arc).
	{
		double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
		InterfacePtr<IGeometry> geometry(item, UseDefaultIID());
		bool stands = geometry != nil && KIDMCPCurveMath::Bounds(paths, left, top, right, bottom) && std::isfinite(left) && std::isfinite(top)
					  && std::isfinite(right) && std::isfinite(bottom);
		if (stands)
		{
			PMPoint corners[4] = { PMPoint(left, top), PMPoint(right, top), PMPoint(right, bottom), PMPoint(left, bottom) };
			const PMMatrix toPasteboard = ::InnerToPasteboardMatrix(geometry);
			for (int32 i = 0; i < 4; ++i)
				toPasteboard.Transform(&corners[i]);
			stands = !KIDMCPItemSize::PathOutOfMeasure(item, corners, 4);
		}
		if (!stands)
		{
			why = "the path would reach more than 15552 pt (InDesign's largest page side) past its spread, or to what is no number - nothing is changed";
			return kInvalidParameterError;
		}
	}
	set->SetItemList(UIDList(item));
	const ErrorCode result = CmdUtils::ProcessCommand(set);
	if (result != kSuccess)
		why = "InDesign did not set the path (its error " + std::to_string(static_cast<int>(result)) + ": " + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
	return result;
}

/** One of the item's labels ("" when it has none of that key). */
std::string Label(IScript* script, const char* key)
{
	if (script == nil)
		return "";
	return script->GetTag(PMString(key)).GetUTF8String();
}

/** One of the item's labels written ("" takes it away), through the scripting utilities - the door the label command's own
	header leaves open to a plug-in. Inside the caller's sequence. */
ErrorCode SetLabel(IScriptRequestData* data, IScript* script, const char* key, const std::string& value)
{
	Utils<IScriptUtils> scriptUtils;
	InterfacePtr<IScript> held(script, UseDefaultIID());
	if (!scriptUtils || held == nil)
		return kFailure;
	ScriptList list;
	list.push_back(held);
	PMString text;
	text.SetUTF8String(value);
	text.SetTranslatable(kFalse);
	return scriptUtils->SetScriptingTag(list, data->GetRequestContext(), text, PMString(key));
}

std::string Hex(uint64_t value)
{
	char text[24];
	std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(value));
	return text;
}

/** Where the text on an item's path begins and ends - its brackets, lengths along the path - and how long the path is as the
	text measures it. fHas false: the item has no text on its path. */
struct PathText
{
	bool	fHas;
	double	fStart, fEnd, fLength;
	PathText() : fHas(false), fStart(0.0), fEnd(0.0), fLength(0.0) {}
};

PathText ReadPathText(const UIDRef& item)
{
	PathText text;
	InterfacePtr<IMainItemTOPData> top(item, UseDefaultIID());
	if (top == nil || top->GetTOPSplineItemUID() == kInvalidUID)
		return text;
	PMReal start = 0, end = 0, length = 0;
	top->GetAbscissae(&start, &end, &length);
	text.fStart = ::ToDouble(start);
	text.fEnd = ::ToDouble(end);
	text.fLength = ::ToDouble(length);
	text.fHas = std::isfinite(text.fStart) && std::isfinite(text.fEnd) && std::isfinite(text.fLength);
	return text;
}

/** Why `paths` may not be given to the item: it has text on its path, and a path of one point there crashes InDesign 21.0.2
	(kesDrawPart leaves a stub for it; a shape morphed, rounded or warped into
	nearly a point is refused here). "" when they may. */
std::string WhyNotUnderText(const UIDRef& item, const Paths& paths)
{
	if (!ReadPathText(item).fHas)
		return "";
	bool point = paths.empty() || !(KIDMCPCurveMath::Length(paths[0]) >= kLeastLetteredPart / 2.0);		// (kesDrawPart's stub is kLeastLetteredPart long, give or take a rounding)
	for (size_t i = 0; i < paths.size(); ++i)
		point = point || paths[i].knots.size() < 2;
	return point ? "this item has text on its path, and the path it would be given is a single point or nearly one: InDesign cannot hold text on such a path (take the text off the path first, or give a shape that keeps some length)"
				 : "";
}

/** The text on the item's path given its brackets (kKIDMCPSetPathTextEndsCmdBoss, below) - a command UNDONE AND REDONE WITH THE
	STEP BEFORE IT (kAutoUndo): it is processed after the path's own sequence has ended (SettleText), and one Undo takes both. */
ErrorCode SetPathText(const UIDRef& item, double start, double end)
{
	InterfacePtr<ICommand> set(CmdUtils::CreateCommand(kKIDMCPSetPathTextEndsCmdBoss));
	InterfacePtr<IPMPointData> ends(set, UseDefaultIID());
	if (set == nil || ends == nil)
		return kFailure;
	ends->Set(PMPoint(start, end));
	set->SetItemList(UIDList(item));
	set->SetUndoability(ICommand::kAutoUndo);
	return CmdUtils::ProcessCommand(set);
}

/** The brackets the text is to have on a path that took an older one's place, so that the text keeps its place: `text` is
	where it stood on the old path, `low` and `high` the stretch of the old path (fractions of its length) the new path is -
	0 and 1 for another curve altogether, where the brackets stand as far along in proportion - and `length` the new path's
	length as the text measures it. A text that began at the stretch's beginning begins at the new path's; one that reached
	its end reaches the new path's end; when none of the text's stretch lies on the new path it is given a place too short
	to hold a letter, at the end the text will come in by. */
void Brackets(const PathText& text, double low, double high, double length, double& start, double& end)
{
	// A TEXT THAT RUNS ACROSS A CLOSED PATH'S SEAM (2026-11-16): InDesign holds a closed path's text from its start bracket round past
	//  the seam to its end bracket - the start AFTER the end (an oval's own text path: 314.1 and 0.1 on a path 314.2 long, the whole
	//  loop). Put on a whole new path, both stand where they stood in proportion, the start still after the end. Until this day they
	//  were put in order below, which is the loop's short way round: measured on an oval turned and on one rounded, all five letters
	//  were overset - and with the start kept after the end, all five stood.
	if (text.fStart > text.fEnd && low <= 0.0 && high >= 1.0 && text.fLength > 0.0)
	{
		const double k = length / text.fLength;
		start = std::max(0.0, std::min(length, text.fStart * k));
		end = std::max(0.0, std::min(length, text.fEnd * k));
		return;
	}
	const double span = (high - low) * text.fLength;
	double from = std::max(0.0, std::min(text.fStart, text.fLength)), to = std::max(0.0, std::min(text.fEnd, text.fLength));
	if (to < from)
		std::swap(from, to);
	const bool fromBeginning = (from <= low * text.fLength + 0.01), toEnd = (to >= high * text.fLength - 0.01);
	const double k = (span > 0.0) ? length / span : 0.0;
	start = fromBeginning ? 0.0 : std::max(0.0, std::min(length, (from - low * text.fLength) * k));
	end = toEnd ? length : std::max(0.0, std::min(length, (to - low * text.fLength) * k));
	if (end - start < 0.01)
	{
		start = (start >= length - 0.01) ? std::max(0.0, length - 0.01) : start;
		end = std::min(length, start + 0.01);
	}
}

/** The text on the item's path put where it belongs, AFTER the sequence that gave the item its new path has ended.
	WHY AFTER, AND NOT INSIDE THE SEQUENCE (measured 2026-11-12, InDesign 21.0.2, with a probe):
	 the text takes the new path only when the OUTERMOST sequence ends - not when the command that set the
	 path ends, not when an inner sequence does. Until then its length of the path is the old one's, and brackets set are places
	 on the OLD path: they came out a call behind on a path that grew, at 0 when the end was past the path, and a third and
	 three quarters of the way round a closed one. After it, InDesign has brought them in as it does - an end past the path to
	 the end, both past it to the whole path - and they are set once more, in its own measure of the new path.
	@param exact the brackets as they were (kesDrawPart's whole path put back), not worked out. */
void SettleText(const UIDRef& item, const PathText& text, double low, double high, bool exact)
{
	if (!text.fHas || !(text.fLength > 0.0))
		return;
	const PathText after = ReadPathText(item);
	if (!after.fHas || !(after.fLength > 0.0))
		return;
	double start = text.fStart, end = text.fEnd;
	if (!exact)
		Brackets(text, low, high, after.fLength, start, end);
	if (std::fabs(start - after.fStart) < 0.005 && std::fabs(end - after.fEnd) < 0.005)
		return;		// InDesign left them where they belong
	SetPathText(item, start, end);
}

/** The whole path kesDrawPart keeps for the item - when the item's path (`now`) is still the part made from it - and the
	brackets the text on the whole path had. */
// The box an item's last plot was fitted into - while the item's path is still what that plot left, or what a door that
// kept the box left (kesRoundPath and kesWarp of the item's own paths): the label holds a hash of the path as InDesign
// held it then. A path changed by anything else has no box but its own.
bool RememberedBox(IScript* script, const Paths& standing, double& left, double& top, double& right, double& bottom)
{
	const std::string label = Label(script, kBoxLabel);
	double l = 0.0, t = 0.0, r = 0.0, b = 0.0;
	unsigned long long hash = 0;
	if (label.empty() || std::sscanf(label.c_str(), "1 %lf %lf %lf %lf %16llx", &l, &t, &r, &b, &hash) != 5
		|| hash != KIDMCPCurveMath::Hash(standing) || !std::isfinite(l) || !std::isfinite(t) || !std::isfinite(r) || !std::isfinite(b) || !(r >= l) || !(b >= t))
		return false;
	left = l;
	top = t;
	right = r;
	bottom = b;
	return true;
}

// That box written with a hash of the item's path as InDesign holds it now.
ErrorCode RememberBox(IScriptRequestData* data, IScript* script, const UIDRef& item, double left, double top, double right, double bottom)
{
	Paths written;
	ReadPaths(item, written);
	char box[160];
	std::snprintf(box, sizeof(box), "1 %.17g %.17g %.17g %.17g ", left, top, right, bottom);
	return SetLabel(data, script, kBoxLabel, std::string(box) + Hex(KIDMCPCurveMath::Hash(written)));
}

bool WholeOf(IScript* script, const Paths& now, Paths& whole, PathText* text = nullptr)
{
	const std::string label = Label(script, kWholeLabel);
	unsigned long long hash = 0;
	double start = 0.0, end = 0.0, length = 0.0;
	int used = 0;
	if (label.size() < 20 || std::sscanf(label.c_str(), "1 %16llx %lf %lf %lf %n", &hash, &start, &end, &length, &used) != 4 || used <= 0
		|| static_cast<size_t>(used) >= label.size())
		return false;
	if (hash != KIDMCPCurveMath::Hash(now))
		return false;		// the path was edited since: it is its own whole
	if (!KIDMCPCurveMath::Unpack(label.substr(static_cast<size_t>(used)), whole) || Knots(whole) == 0)
	{
		whole.clear();
		return false;
	}
	if (text != nullptr)
	{
		text->fHas = (length >= 0.0);		// (-1 for an item that had no text on its path)
		text->fStart = start;
		text->fEnd = end;
		text->fLength = length;
	}
	return true;
}

/** An optional true or false of the request. */
bool Flag(IScriptRequestData* data, const ScriptID& id)
{
	ScriptData given;
	bool16 value = kFalse;
	if (data->ExtractRequestData(id, given) == kSuccess && !given.IsEmpty())
		given.GetBoolean(&value);
	return value != kFalse;
}

/** A string of the request, as UTF-8. false when it is not given (or is no string). */
bool Text(IScriptRequestData* data, const ScriptID& id, std::string& out)
{
	ScriptData given;
	PMString text;
	if (data->ExtractRequestData(id, given) != kSuccess || given.IsEmpty() || given.GetPMString(text) != kSuccess)
		return false;
	out = text.GetUTF8String();
	return true;
}

/** Text, for an argument that takes a member of `table` too - the member as its word (KIDMCPEnumWords::AsWord). */
bool TextOrMember(IScriptRequestData* data, const ScriptID& id, const KIDMCPEnumWords::Table& table, std::string& out)
{
	ScriptData given;
	PMString text;
	if (data->ExtractRequestData(id, given) != kSuccess || given.IsEmpty())
		return false;
	KIDMCPEnumWords::AsWord(given, table);
	if (given.GetPMString(text) != kSuccess)
		return false;
	out = text.GetUTF8String();
	return true;
}

/** How many points of the item's own one unit of the formula is, across and down, for a curve `fw` by `fh` in a box `w` by
	`h`: the scale when one is given; the box filled both ways with `stretch`; otherwise the larger that fits both ways. A
	side of no length (a flat curve, a box that is a line) is not asked. */
void Scales(bool hasScale, double scale, bool stretch, double w, double h, double fw, double fh, double& kx, double& ky)
{
	if (hasScale)
	{
		kx = ky = scale;
		return;
	}
	const double sx = (fw > 0.0 && w > 0.0) ? w / fw : 0.0, sy = (fh > 0.0 && h > 0.0) ? h / fh : 0.0;
	if (stretch)
	{
		kx = (sx > 0.0) ? sx : sy;
		ky = (sy > 0.0) ? sy : sx;
	}
	else
		kx = ky = (sx > 0.0 && sy > 0.0) ? std::min(sx, sy) : std::max(sx, sy);
	if (!(kx > 0.0) || !(ky > 0.0))
		kx = ky = 1.0;
}

PMString Name(const char* text)
{
	PMString name(text);
	name.SetTranslatable(kFalse);
	return name;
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
	IAbortableCmdSeq* const sequence = CmdUtils::BeginAbortableCmdSeq("KIDMCPFormulaPath");
	if (sequence == nil)
	{
		why = "InDesign's command sequence could not be begun";
		return nil;
	}
	sequence->SetName(Name(name));
	return sequence;
}

double gLastShown = 0.0;		///< when ShowNow last began to draw (Clock); 0 before the first

/** Milliseconds, to a fraction of one (GetTickCount64 steps by 10 to 16). */
double Clock()
{
	static LARGE_INTEGER frequency = { 0 };
	if (frequency.QuadPart == 0)
		::QueryPerformanceFrequency(&frequency);
	LARGE_INTEGER now;
	::QueryPerformanceCounter(&now);
	return static_cast<double>(now.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
}

/** Waits `milliseconds`, to the millisecond. NOT Sleep ALONE: it wakes on the system timer's tick, 15.6 ms apart unless some
	program has asked for finer, so a wait of 35 ms lasted up to 50 (measured 2026-11-12: 25 frames of 40 ms took 1.4 s). A
	high-resolution waitable timer (Windows 10 1803 on) is not held to the tick; where there is none, Sleep it is. */
void Wait(double milliseconds)
{
	if (!(milliseconds > 0.0))
		return;
	static const HANDLE timer = ::CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
	if (timer != nullptr)
	{
		LARGE_INTEGER due;
		due.QuadPart = -static_cast<LONGLONG>(milliseconds * 10000.0);		// relative, in 100 ns
		if (::SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) && ::WaitForSingleObject(timer, static_cast<DWORD>(milliseconds) + 200) == WAIT_OBJECT_0)
			return;
	}
	::Sleep(static_cast<DWORD>(milliseconds));
}

}	// namespace


//----------------------------------------------------------------------------------------
// A text on a path's brackets set: the item in the item list, where the text begins and where it ends - lengths along the
// item's path - in IPMPointData (x, y). IMainItemTOPData::SetAbscissae is the SDK's one public way to move them; the command
// InDesign's own bracket handles use is not in it. WHY THEY ARE MOVED AT ALL: a path made shorter takes the end bracket in
// with it, and made longer again leaves it where it was (measured 2026-11-12: a spiral cut to a fifth and grown back kept
// 111 of its 468 characters) - a path that grows would not grow its text. Composed anew by InDesign itself (measured: the
// story's lines and overset changed with the brackets, no call of ours).
// (Not in the unnamed namespace: CREATE_PMINTERFACE's factory is found by its name at link time.)
//----------------------------------------------------------------------------------------
class KIDMCPSetPathTextEndsCmd : public Command
{
public:
	KIDMCPSetPathTextEndsCmd(IPMUnknown* boss) : Command(boss) {}
	virtual ~KIDMCPSetPathTextEndsCmd() {}
	bool16 LowMemIsOK() const { return kFalse; }

protected:
	void Do()
	{
		InterfacePtr<const IPMPointData> ends(this, UseDefaultIID());
		InterfacePtr<IMainItemTOPData> top((fItemList.Length() > 0) ? fItemList.GetRef(0) : UIDRef(nil, kInvalidUID), UseDefaultIID());
		if (ends == nil || top == nil || top->GetTOPSplineItemUID() == kInvalidUID)
		{
			ErrorUtils::PMSetGlobalErrorCode(kFailure);
			return;
		}
		::PreDirty(top);
		top->SetAbscissae(ends->GetPMPoint().X(), ends->GetPMPoint().Y());
	}

	PMString* CreateName()
	{
		PMString* const name = new PMString("Set Text on Path Ends");
		name->SetTranslatable(kFalse);
		return name;
	}
};

CREATE_PMINTERFACE(KIDMCPSetPathTextEndsCmd, kKIDMCPSetPathTextEndsCmdImpl)


namespace
{

bool NumberOf(const ScriptData& value, double& out);
bool NumbersOf(const ScriptData& value, size_t count, double* out);
bool SwatchOf(const ScriptData& value, IDataBase* db, UID& swatch, std::string& why);
bool Pasteboard(const UIDRef& item, bool toPasteboard, Paths& paths);

// ---- A curve in space's back in another colour (2026-11-16 night - kesPlot's and kesShape's back argument): the runs behind the
//      curve's own upright axis (KIDMCPPicture) drawn by a second path item just behind the item - or, in steps, the depth in
//      levels, each farther level an item of its own just behind the nearer one, its tint a step lighter (a gradient by depth:
//      InDesign has none along a stroke). Made by the first plot that asks for them, found again by their label by the plots
//      after (an animation makes no item after its first picture), taken away by a plot with the back off - only for an item that
//      stands on a layer or in a group (MakeBackItem says why), and a back item that is locked is refused as the item is. The item names its
//      back items by UID, nearest first, and each names the item: a copy of the item names back items that name another, and
//      makes its own.

const char* const kBackLabel = "kesPlotBack";			///< on the item: its back items' UIDs, nearest first, parted by commas
const char* const kBackOfLabel = "kesPlotBackOf";		///< on a back item: its item's UID
const double kBackTint = 35.0;							///< the back's tint when it is only turned on
const int kMostSteps = 16;								///< the most steps a gradient by depth is drawn in

/** What a script asked of the back. */
struct BackAsked
{
	bool	on = false;
	bool	paint = false;			///< a tint, a swatch or steps were given: the back items painted so every time (true alone keeps their look)
	double	tint = kBackTint;		///< the farthest level's
	int		steps = 2;				///< the levels, the item's own the nearest
	UID		swatch = kInvalidUID;	///< kInvalidUID: the item's own stroke colour
};

/** The back argument read: false or left out (off), true, a tint from 0 to 100, a swatch or its name, or [the farthest tint, steps]. */
bool BackOf(IScriptRequestData* data, IDataBase* db, BackAsked& back, std::string& why)
{
	ScriptData given;
	if (data->ExtractRequestData(p_KIDMCPPlotBack, given) != kSuccess || given.IsEmpty())
		return true;
	bool16 flag = kFalse;
	double number = 0.0;
	if (given.GetType() == ScriptData::s_boolean)
	{
		if (given.GetBoolean(&flag) != kSuccess)
			return false;
		back.on = (flag != kFalse);
		return true;
	}
	if (given.GetType() == ScriptData::s_list)
	{
		double pair[2] = { 0.0, 0.0 };
		if (!NumbersOf(given, 2, pair) || !(pair[0] >= 0.0 && pair[0] <= 100.0) || !(pair[1] >= 2.0 && pair[1] <= kMostSteps) || pair[1] != std::floor(pair[1]))
		{
			why = "back in steps is [the farthest tint, how many steps]: a tint from 0 to 100 and a whole number from 2 to " + std::to_string(kMostSteps) + " - [20, 8]";
			return false;
		}
		back.on = back.paint = true;
		back.tint = pair[0];
		back.steps = static_cast<int>(pair[1]);
		return true;
	}
	if (given.GetType() != ScriptData::s_string && given.GetType() != ScriptData::s_object && NumberOf(given, number))
	{
		if (!(number >= 0.0 && number <= 100.0))
		{
			why = "back is the far part's tint, from 0 to 100 - or true (35), false (off), or a swatch";
			return false;
		}
		back.on = back.paint = true;
		back.tint = number;
		return true;
	}
	std::string said;
	if (!SwatchOf(given, db, back.swatch, said))
	{
		why = "back is true, false, a tint from 0 to 100, [the farthest tint, steps], or a swatch of this document or its name: " + said;
		return false;
	}
	back.on = back.paint = true;
	back.tint = 100.0;
	return true;
}

/** Whether taking `candidate` away would take the item with it: the item itself, something the item stands in, or what hangs
	from an anchor the item stands in - an anchor's item taken away takes the anchor and all it holds (measured 2026-12-13:
	a back item made beside an anchored item, then taken away, took the item too, and the label written to it next brought
	InDesign down). */
bool TakesItemAlong(const UIDRef& item, const UIDRef& candidate)
{
	IDataBase* const db = item.GetDataBase();
	if (KIDMCPItemSize::StandsIn(item, candidate.GetUID()))
		return true;
	InterfacePtr<IHierarchy> hierarchy(candidate, UseDefaultIID());
	const UID parent = (hierarchy != nil) ? hierarchy->GetParentUID() : kInvalidUID;
	return parent != kInvalidUID && db->GetClass(parent) == kInlineBoss && KIDMCPItemSize::StandsIn(item, parent);
}

/** The back items the item names, nearest first - each while it is there and names the item, a nil UIDRef where it is not.
	THE LABELS ARE A SCRIPT'S TO WRITE TOO: what they name is a back item only when it is a path item of its own (ItemOf's
	rule) that holds nothing, and taking it away leaves the item standing (TakesItemAlong). */
std::vector<UIDRef> BackItemsOf(IScript* script, const UIDRef& item)
{
	std::vector<UIDRef> found;
	IDataBase* const db = item.GetDataBase();
	const std::string named = Label(script, kBackLabel);
	for (size_t at = 0; db != nil && at < named.size();)
	{
		const size_t comma = named.find(',', at);
		const std::string one = named.substr(at, (comma == std::string::npos) ? std::string::npos : comma - at);
		at = (comma == std::string::npos) ? named.size() : comma + 1;
		UIDRef back(nil, kInvalidUID);
		char* end = nullptr;
		const unsigned long uid = std::strtoul(one.c_str(), &end, 10);
		if (end != one.c_str() && *end == '\0' && uid != 0 && db->IsValidUID(UID(static_cast<uint32>(uid))) != kFalse)
		{
			const UIDRef candidate(db, UID(static_cast<uint32>(uid)));
			InterfacePtr<IScript> backScript(candidate, UseDefaultIID());
			InterfacePtr<IPathGeometry> path(candidate, UseDefaultIID());
			InterfacePtr<IHierarchy> holds(candidate, UseDefaultIID());
			// (holds nothing: a back item someone has since put text or a picture into is theirs, and is not taken away)
			if (backScript != nil && path != nil && holds != nil && holds->GetChildCount() == 0
				&& db->GetClass(candidate.GetUID()) == kSplineItemBoss && !TakesItemAlong(item, candidate)
				&& Label(backScript, kBackOfLabel) == std::to_string(item.GetUID().Get()))
				back = candidate;
		}
		found.push_back(back);
	}
	return found;
}

/** A command made by IGraphicAttributeUtils run, and given back. */
ErrorCode RunAttr(ICommand* command)
{
	InterfacePtr<ICommand> owned(command);
	return (owned != nil) ? CmdUtils::ProcessCommand(owned) : kFailure;
}

/** The back item's stroke: `swatch` - kInvalidUID for the item's own stroke colour (its fill's when its stroke is None, black when
	both are) - at `tint`. Inside the caller's sequence. */
ErrorCode PaintBack(const UIDRef& item, const UIDRef& back, UID swatch, double tint)
{
	Utils<IGraphicAttributeUtils> attrs;
	Utils<ISwatchUtils> swatches;
	if (!attrs.Exists() || !swatches.Exists())
		return kFailure;
	IDataBase* const db = item.GetDataBase();
	const UID none = swatches->GetNoneSwatchUID(db);
	if (swatch == kInvalidUID)
	{
		InterfacePtr<IGraphicStyleDescriptor> style(item, IID_IGRAPHICSTYLE_DESCRIPTOR);
		if (style != nil && (attrs->GetStrokeRenderingUID(swatch, style) != kSuccess || swatch == none))
			swatch = (attrs->GetFillRenderingUID(swatch, style) == kSuccess) ? swatch : kInvalidUID;
		if (swatch == kInvalidUID || swatch == none)
		{
			InterfacePtr<ISwatchList> list(swatches->QuerySwatchList(db));
			swatch = (list != nil) ? list->GetBlackSwatchUID() : kInvalidUID;
		}
	}
	const UIDList items(back);
	ErrorCode result = RunAttr(attrs->CreateStrokeRenderingCommand(swatch, &items, kTrue, kTrue));
	if (result == kSuccess)
		result = RunAttr(attrs->CreateStrokeTintCommand(PMReal(tint), &items, kTrue, kTrue));
	return result;
}

/** A new back item for `item`: a path of `onPasteboard`'s first path made in `behind`'s own parent (a layer, a group) and put just
	behind it - `behind` the item, or the back item of the level before; no fill, and a stroke of the item's weight, cap, join and
	miter limit. Inside the caller's sequence. */
UIDRef MakeBackItem(const UIDRef& item, const UIDRef& behind, const Paths& onPasteboard, std::string& why)
{
	const UIDRef none(nil, kInvalidUID);
	IDataBase* const db = item.GetDataBase();
	InterfacePtr<IHierarchy> itemHierarchy(behind, UseDefaultIID());
	const UID parentUID = (itemHierarchy != nil) ? itemHierarchy->GetParentUID() : kInvalidUID;
	InterfacePtr<IHierarchy> parentHierarchy(db, parentUID, UseDefaultIID());
	if (parentHierarchy == nil || onPasteboard.empty() || onPasteboard[0].knots.size() < 2)
	{
		why = "the item's place among the others could not be read - its back item is not made";
		return none;
	}
	// MADE ON A LAYER OR IN A GROUP, AND NOWHERE ELSE (measured 2026-12-13, InDesign 21.0.2): beside an item anchored in text it
	//  was a second item under the anchor - the story then listed no anchored item at all, and taking the back item away took the
	//  anchor and the item with it (a crash on the next label written); beside an item inside a frame it was a second item in a
	//  frame, which the DOM itself never makes.
	const ClassID parentClass = db->GetClass(parentUID);
	if (parentClass != kSpreadLayerBoss && parentClass != kGroupItemBoss)
	{
		why = "the back is drawn by a second item just behind this one, and one can be put only behind an item that stands on a page or in a "
			  "group - not one anchored in text or inside a frame: back false here";
		return none;
	}
	const UIDRef parent(db, parentUID);
	PMPathPointList first;
	for (size_t k = 0; k < onPasteboard[0].knots.size(); ++k)
		first.push_back(KIDMCPFormulaPath::PointOf(onPasteboard[0].knots[k]));
	Utils<IPathUtils> pathUtils;
	const UIDRef made = pathUtils.Exists() ? pathUtils->CreateSpline(parent, first, INewPageItemCmdData::kDefaultGraphicAttributes, kFalse,
																   onPasteboard[0].closed, Transform::PasteboardCoordinates())
										   : none;
	if (made.GetDataBase() == nil || made.GetUID() == kInvalidUID)
	{
		why = "InDesign did not make the back item";
		return none;
	}
	// Just behind `behind`: at its index (IHierarchy's first child is the back), `behind` one further in front.
	const int32 index = parentHierarchy->GetChildIndex(itemHierarchy);
	InterfacePtr<ICommand> remove(CmdUtils::CreateCommand(kRemoveFromHierarchyCmdBoss));
	InterfacePtr<ICommand> add(CmdUtils::CreateCommand(kAddToHierarchyCmdBoss));
	InterfacePtr<IHierarchyCmdData> addData(add, UseDefaultIID());
	if (index < 0 || remove == nil || add == nil || addData == nil)
	{
		why = "the back item could not be put behind the item";
		return none;
	}
	remove->SetItemList(UIDList(made));
	if (CmdUtils::ProcessCommand(remove) != kSuccess)
	{
		why = "the back item could not be put behind the item";
		return none;
	}
	K2Vector<int32> indexes;
	indexes.push_back(index);
	addData->SetParent(UIDList(parent));
	addData->SetIndexInParent(indexes);
	add->SetItemList(UIDList(made));
	if (CmdUtils::ProcessCommand(add) != kSuccess)
	{
		why = "the back item could not be put behind the item";
		return none;
	}
	// The stroke's look; no fill.
	Utils<IGraphicAttributeUtils> attrs;
	Utils<ISwatchUtils> swatches;
	InterfacePtr<IGraphicStyleDescriptor> style(item, IID_IGRAPHICSTYLE_DESCRIPTOR);
	PMReal weight(1.0), miter(4.0);
	int32 cap = kPMButtCap, join = kPMMiterJoin;
	if (attrs.Exists() && style != nil)
	{
		attrs->GetStrokeWeight(weight, style);
		attrs->GetLineCap(cap, style);
		attrs->GetJoinType(join, style);
		attrs->GetMiterLimit(miter, style);
	}
	const UIDList items(made);
	ErrorCode result = (attrs.Exists() && swatches.Exists()) ? RunAttr(attrs->CreateFillRenderingCommand(swatches->GetNoneSwatchUID(db), &items, kTrue, kTrue)) : kFailure;
	if (result == kSuccess)
		result = RunAttr(attrs->CreateStrokeWeightCommand(weight, &items, kTrue, kTrue));
	if (result == kSuccess)
		result = RunAttr(attrs->CreateLineCapCommand(cap, &items, kTrue, kTrue));
	if (result == kSuccess)
		result = RunAttr(attrs->CreateJoinTypeCommand(join, &items, kTrue, kTrue));
	if (result == kSuccess)
		result = RunAttr(attrs->CreateMiterLimitCommand(miter, &items, kTrue, kTrue));
	if (result != kSuccess)
	{
		why = "InDesign did not give the back item its stroke";
		return none;
	}
	return made;
}

/** The back, as asked: on - `levels` (the levels behind the item's own, nearest first, in the item's own coordinates; an empty one
	a path of no area at (dotX, dotY)) written to the back items, each made first when it is not there, the farthest at the tint
	asked and those between a step apart; off - the back items taken away. Inside the caller's sequence. */
ErrorCode PlotBack(IScriptRequestData* data, IScript* script, const UIDRef& item, const BackAsked& back, const std::vector<UIDRef>& existing,
				   std::vector<Paths> levels, double dotX, double dotY, std::string& why)
{
	const size_t wanted = back.on ? levels.size() : 0;
	for (size_t i = wanted; i < existing.size(); ++i)
	{
		if (existing[i].GetDataBase() == nil)
			continue;
		InterfacePtr<ICommand> remove(CmdUtils::CreateCommand(kDeleteCmdBoss));
		if (remove == nil)
			return kFailure;
		remove->SetItemList(UIDList(existing[i]));
		if (CmdUtils::ProcessCommand(remove) != kSuccess)
		{
			why = "InDesign did not take a back item away";
			return kFailure;
		}
	}
	if (wanted == 0)
		return Label(script, kBackLabel).empty() ? kSuccess : SetLabel(data, script, kBackLabel, "");

	std::string names;
	UIDRef nearer = item;
	for (size_t i = 0; i < wanted; ++i)
	{
		Paths onPasteboard = levels[i];
		if (onPasteboard.empty())
		{
			Path dot;
			Knot knot;
			knot.in = knot.at = knot.out = Pt(dotX, dotY);
			dot.knots.push_back(knot);
			dot.knots.push_back(knot);
			onPasteboard.push_back(dot);
		}
		if (!Pasteboard(item, true, onPasteboard))
		{
			why = "the item could not be measured where it stands";
			return kFailure;
		}
		UIDRef level = (i < existing.size()) ? existing[i] : UIDRef(nil, kInvalidUID);
		const bool made = (level.GetDataBase() == nil);
		if (made)
		{
			level = MakeBackItem(item, nearer, onPasteboard, why);
			if (level.GetDataBase() == nil)
				return kFailure;
		}
		Paths own = onPasteboard;
		if (!Pasteboard(level, false, own))
		{
			why = "a back item could not be measured where it stands";
			return kFailure;
		}
		ErrorCode result = WritePaths(level, own, why);
		// the farthest level at the tint asked, the nearer ones a step apart from the item's full colour
		const double tint = 100.0 + (back.tint - 100.0) * static_cast<double>(i + 1) / static_cast<double>(wanted);
		if (result == kSuccess && (made || back.paint) && (result = PaintBack(item, level, back.swatch, tint)) != kSuccess)
			why = "InDesign did not paint a back item";
		if (result == kSuccess && made)
		{
			InterfacePtr<IScript> levelScript(level, UseDefaultIID());
			result = (levelScript != nil) ? SetLabel(data, levelScript, kBackOfLabel, std::to_string(item.GetUID().Get())) : kFailure;
			if (result != kSuccess)
				why = "the label that ties a back item to its item could not be written";
		}
		if (result != kSuccess)
			return result;
		names += (i > 0 ? "," : "") + std::to_string(level.GetUID().Get());
		nearer = level;
	}
	if (Label(script, kBackLabel) == names)
		return kSuccess;
	const ErrorCode result = SetLabel(data, script, kBackLabel, names);
	if (result != kSuccess)
		why = "the label that names the item's back items could not be written";
	return result;
}

}	// namespace


/* Plot
*/
ErrorCode KIDMCPFormulaPath::Plot(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;

	// The formula: given, or a named shape's.
	std::string formula;
	if (methodID.Get() == e_KIDMCPShape)
	{
		std::string name, values;
		if (!TextOrMember(data, p_KIDMCPShapeName, KIDMCPEnumWords::kShapeName, name))
		{
			why = "give the shape - KesShapeName.ROSE, or its name: \"rose\", \"spirograph\", \"heart\"; app.kesShapes lists them all";
			return kInvalidParameterError;
		}
		Text(data, p_KIDMCPShapeValues, values);
		if (!KIDMCPFormula::ShapeFormula(name, values, formula, why))
			return kInvalidParameterError;
	}
	else if (!Text(data, p_KIDMCPPlotFormula, formula))
	{
		why = "give the formula as a string - \"x = cos(3*t); y = sin(2*t)\", \"r = cos(4*t)\", \"y = sin(x)\"";
		return kInvalidParameterError;
	}

	bool hasScale = false;
	double scale = 0.0;
	ScriptData scaleData;
	if (data->ExtractRequestData(p_KIDMCPPlotScale, scaleData) == kSuccess && !scaleData.IsEmpty())
	{
		PMReal length = 0;
		if (scaleData.GetUnit(&length, ScriptData::kXCoordinate, script, data->GetRequestContext()) != kSuccess
			|| !(::ToDouble(length) > 0.0 && ::ToDouble(length) <= 1.0e6))		// "inside": NaN is refused too
		{
			why = "scale is how long one unit of the formula is - a length above 0 in the script's units (or a string such as \"10mm\")";
			return kInvalidParameterError;
		}
		hasScale = true;
		scale = ::ToDouble(length);
	}
	const bool stretch = Flag(data, p_KIDMCPPlotStretch);
	if (hasScale && stretch)
	{
		why = "scale and stretch both say how large the curve is drawn: one of them";
		return kInvalidParameterError;
	}
	BackAsked back;
	if (!BackOf(data, item.GetDataBase(), back, why))
		return kInvalidParameterError;

	// Read before anything is asked of the item: a text that cannot be read is refused for that, whatever the item. (A
	// formula or an equation is read here and again by KIDMCPPicture::Draw; rules are read when they are grown.)
	if (!KIDMCPGrow::IsRules(formula))
	{
		KIDMCPFormula::Program program;
		if (!program.Compile(formula, why))
			return kInvalidParameterError;
	}

	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}
	// Its back items are written to, or taken away, with it: one that is locked is refused as the item is (measured 2026-12-13:
	// a locked back item was redrawn, and deleted by a plot with the back off - the DOM's own remove() refuses a locked item).
	const std::vector<UIDRef> backItems = BackItemsOf(script, item);
	for (size_t i = 0; i < backItems.size(); ++i)
	{
		const std::string backLocked = (backItems[i].GetDataBase() != nil) ? KIDMCPItemSize::WhyLocked(backItems[i]) : std::string();
		if (!backLocked.empty())
		{
			why = "this item's back item is not changed: " + backLocked;
			return kInvalidParameterError;
		}
	}

	// The box the curve goes into: the one the last plot was fitted into while the path is still that plot's (or a part of it
	// that kesDrawPart made), the path's own box otherwise.
	Paths now, whole;
	ReadPaths(item, now);
	PathText text;		// the text on the path as it stands - on the whole path, when the item's is a part of one
	const bool parted = WholeOf(script, now, whole, &text);
	if (!parted)
		text = ReadPathText(item);
	const Paths& standing = parted ? whole : now;
	if (back.on && text.fHas)
	{
		why = "this item has text on its path: its back is not drawn apart (the text would stay on the front part alone) - back false, or take the text off the path";
		return kInvalidParameterError;
	}
	double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
	const bool remembered = RememberedBox(script, standing, left, top, right, bottom);
	if (!remembered && !KIDMCPCurveMath::Bounds(standing, left, top, right, bottom))
	{
		why = "this item has no path to take a box from";
		return kInvalidParameterError;
	}
	const double width = right - left, height = bottom - top;
	if (!hasScale && !(width > 1.0e-6) && !(height > 1.0e-6))
	{
		why = "this item has no size to fit the curve into: give it a width and a height first (its geometricBounds), or give the scale";
		return kInvalidParameterError;
	}

	// What the text draws, in its own units: a formula's curves, an equation's lines or a picture grown by rules, with its
	// fold and mirror (KIDMCPPicture - 2026-11-15; a formula's curves were measured and fitted here until then).
	// How near a fit keeps is asked once what is drawn has been measured: one unit of the text in points says it - 4
	// parts in 100,000 of the picture's size on the page, between 0.002 and 0.05 pt; exactly, below, once the fitted
	// picture's own box is known.
	double kx = 1.0, ky = 1.0;
	if (hasScale)
		kx = ky = scale;
	Paths fitted;
	const KIDMCPPicture::Tolerance tolerance = [&](double pictureWidth, double pictureHeight)
	{
		Scales(hasScale, scale, stretch, width, height, pictureWidth, pictureHeight, kx, ky);
		const double size = std::max(pictureWidth * kx, pictureHeight * ky);
		return std::max(0.002, std::min(0.05, 4.0e-5 * size)) / std::max(kx, ky);
	};
	// (2026-11-16 night) With the back on, a curve in space's depth in levels: the item's own the nearest, the others its back
	// items' (two levels: before the curve's upright axis and behind it).
	std::vector<Paths> levels(back.on ? static_cast<size_t>(back.steps) : 1);
	if (!KIDMCPPicture::Draw(formula, tolerance, kMostKnots, levels, why))
		return kInvalidParameterError;
	fitted = levels[0];
	std::vector<Paths> behind(levels.begin() + 1, levels.end());

	// Into the box: the fitted curve's own box - its back levels' with it - onto it, middle on middle; or, with a scale, the formula's
	// 0, 0 on the middle. The formula's y goes up, the page's down.
	double bl = 0.0, bt = 0.0, br = 0.0, bb = 0.0;
	Paths both = fitted;
	for (size_t l = 0; l < behind.size(); ++l)
		both.insert(both.end(), behind[l].begin(), behind[l].end());
	if (!KIDMCPCurveMath::Bounds(both, bl, bt, br, bb))
	{
		why = "the formula left no curve";
		return kFailure;
	}
	if (!hasScale)
		Scales(false, 0.0, stretch, width, height, br - bl, bb - bt, kx, ky);
	const double cx = (left + right) / 2.0, cy = (top + bottom) / 2.0;
	const double ox = hasScale ? 0.0 : (bl + br) / 2.0, oy = hasScale ? 0.0 : (bt + bb) / 2.0;
	for (size_t lot = 0; lot <= behind.size(); ++lot)
	{
		Paths& paths = (lot == 0) ? fitted : behind[lot - 1];
		for (size_t p = 0; p < paths.size(); ++p)
			for (size_t k = 0; k < paths[p].knots.size(); ++k)
			{
				Knot& knot = paths[p].knots[k];
				Pt* const points[3] = { &knot.in, &knot.at, &knot.out };
				for (int i = 0; i < 3; ++i)
				{
					points[i]->x = cx + kx * (points[i]->x - ox);
					points[i]->y = cy - ky * (points[i]->y - oy);
				}
			}
	}
	if (fitted.empty())
	{
		// all of it behind: the item keeps a path of no area at the middle, the back item draws the curve
		Path dot;
		Knot knot;
		knot.in = knot.at = knot.out = Pt(cx, cy);
		dot.knots.push_back(knot);
		dot.knots.push_back(knot);
		fitted.push_back(dot);
	}

	{
		const std::string under = WhyNotUnderText(item, fitted);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Plot Formula", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, fitted, why);
	if (result == kSuccess)
		result = PlotBack(data, script, item, back, backItems, behind, cx, cy, why);		// the back items made, written, or taken away
	if (result == kSuccess)
	{
		// What the item remembers: the box, with a hash of the path as InDesign holds it now; the formula; and no whole path -
		// the path is whole again.
		result = RememberBox(data, script, item, left, top, right, bottom);
		if (result == kSuccess)
			result = SetLabel(data, script, kFormulaLabel, formula);
		if (result == kSuccess && !Label(script, kWholeLabel).empty())
			result = SetLabel(data, script, kWholeLabel, "");
		if (result != kSuccess)
			why = "the item's labels could not be written (InDesign's error " + std::to_string(static_cast<int>(result)) + ")";
	}
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	SettleText(item, text, 0.0, 1.0, false);		// the text on the path, on the new path (after the sequence: see SettleText)

	ScriptData count;
	count.SetInt32(static_cast<int32>(Knots(fitted)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* Shapes
*/
void KIDMCPFormulaPath::Shapes(ScriptData& out)
{
	const std::vector<KIDMCPFormula::Shape>& shapes = KIDMCPFormula::Shapes();
	ScriptListData all;
	for (size_t i = 0; i < shapes.size(); ++i)
	{
		const char* const fields[4] = { shapes[i].name, shapes[i].values, shapes[i].body, shapes[i].what };
		ScriptListData one;
		for (int f = 0; f < 4; ++f)
		{
			PMString text(fields[f]);
			text.SetTranslatable(kFalse);
			ScriptData value;
			value.SetPMString(text);
			one.push_back(value);
		}
		all.push_back(ScriptData(one));
	}
	out = ScriptData(all);
}


/* DrawPart
*/
ErrorCode KIDMCPFormulaPath::DrawPart(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;

	double ends[2] = { 0.0, 1.0 };
	const ScriptID ids[2] = { ScriptID(p_KIDMCPPartFrom), ScriptID(p_KIDMCPPartTo) };
	for (int i = 0; i < 2; ++i)
	{
		ScriptData given;
		PMReal value = 0;
		if (data->ExtractRequestData(ids[i], given) != kSuccess || given.IsEmpty() || given.GetPMReal(&value) != kSuccess
			|| !(std::fabs(::ToDouble(value)) <= 1.0e6))		// "inside": NaN is refused too
		{
			why = "give the part as two fractions of the path's length, from and to - 0 its beginning, 1 its end, so (0, 0.5) is its first half";
			return kInvalidParameterError;
		}
		ends[i] = ::ToDouble(value);
	}
	const bool together = Flag(data, p_KIDMCPPartTogether);

	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}

	// The whole: the one kept for the item while its path is still the part last made from it, the path as it stands otherwise.
	Paths now, kept;
	ReadPaths(item, now);
	PathText text;		// the text on the WHOLE path: its brackets are kept with the whole, and every part is given its share
	const bool keeping = WholeOf(script, now, kept, &text);
	if (!keeping)
		text = ReadPathText(item);
	const Paths& whole = keeping ? kept : now;
	if (keeping && !text.fHas && ReadPathText(item).fHas)
	{
		// Text put on the path while it was a part: it runs the whole of the whole path.
		text.fHas = true;
		text.fStart = 0.0;
		text.fEnd = text.fLength = KIDMCPCurveMath::Length(whole);
	}
	if (Knots(whole) == 0)
	{
		why = "this item has no path";
		return kInvalidParameterError;
	}
	if (!(KIDMCPCurveMath::Length(whole) > 0.0))
	{
		why = "this item's path has no length: there is no part of it to take";
		return kInvalidParameterError;
	}

	// AN ITEM WITH TEXT ON ITS PATH IS NEVER GIVEN A PATH OF ONE POINT: InDesign 21.0.2 crashes on it (TOPPathGeometry::SetPath,
	//  GENERIC PAGE ITEM.RPLN - measured 2026-11-12 with a script alone: textPaths.add, then entirePath = [[100, 100]]).
	//  A part of no length is a stub a twentieth of a point long there (two points that far apart did not crash), which holds
	//  no text - so a loop that begins at (0, 0) runs.
	const bool lettered = text.fHas || ReadPathText(item).fHas;
	if (lettered)
	{
		const double length = KIDMCPCurveMath::Length(whole);
		const double least = std::min(1.0, kLeastLetteredPart / length);
		double& low = (ends[0] <= ends[1]) ? ends[0] : ends[1];
		double& high = (ends[0] <= ends[1]) ? ends[1] : ends[0];
		const bool round = (whole.size() == 1 && whole[0].closed);
		if (!round)
		{
			low = std::max(0.0, std::min(1.0, low));
			high = std::max(0.0, std::min(1.0, high));
		}
		if (high - low < least)
		{
			high = low + least;
			if (!round && high > 1.0)
			{
				high = 1.0;
				low = 1.0 - least;
			}
		}
	}

	Paths part;
	KIDMCPCurveMath::Part(whole, ends[0], ends[1], together, part);
	if (Knots(part) == 0)
	{
		why = "no part of the path was found";
		return kFailure;
	}
	const bool all = (KIDMCPCurveMath::Hash(part) == KIDMCPCurveMath::Hash(whole));

	{
		const std::string under = (all && !keeping) ? std::string() : WhyNotUnderText(item, part);		// (asked only of a path that is written)
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Draw Part of Path", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = (all && !keeping) ? kSuccess : WritePaths(item, part, why);		// (all of a path that is whole: nothing to do)
	if (result == kSuccess)
	{
		if (all)
		{
			if (!Label(script, kWholeLabel).empty())
				result = SetLabel(data, script, kWholeLabel, "");
		}
		else
		{
			Paths written;
			ReadPaths(item, written);
			char brackets[120];
			std::snprintf(brackets, sizeof(brackets), " %.17g %.17g %.17g ", text.fHas ? text.fStart : -1.0, text.fHas ? text.fEnd : -1.0, text.fHas ? text.fLength : -1.0);
			result = SetLabel(data, script, kWholeLabel, "1 " + Hex(KIDMCPCurveMath::Hash(written)) + brackets + KIDMCPCurveMath::Pack(whole));
		}
		if (result != kSuccess)
			why = "the item's label could not be written (InDesign's error " + std::to_string(static_cast<int>(result)) + ")";
	}
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	if (whole.size() == 1 && !(all && !keeping))
	{
		// The text on the path, with the part. Its brackets are places on the WHOLE path: the part carries what of the text's
		// stretch lies on it, from the part's beginning - so a line that grows from its beginning grows its text, and a text set
		// further along comes when the line reaches it. All of the path: the brackets as they were. (After the sequence: see
		// SettleText.)
		const double low = std::min(ends[0], ends[1]), high = std::max(ends[0], ends[1]);
		const bool across = whole[0].closed && (low < 0.0 || high > 1.0);		// across where a closed path begins: the text runs along all of the part
		SettleText(item, text, across ? 0.0 : std::max(0.0, std::min(1.0, low)), across ? 1.0 : std::max(0.0, std::min(1.0, high)), all);
	}

	ScriptData count;
	count.SetInt32(static_cast<int32>(all ? Knots(whole) : Knots(part)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* PointsAlong
*/
ErrorCode KIDMCPFormulaPath::PointsAlong(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;

	ScriptData given;
	int32 count = 0;
	if (data->ExtractRequestData(p_KIDMCPAlongCount, given) != kSuccess || given.IsEmpty() || given.GetInt32(&count) != kSuccess || count < 1 || count > kMostRows)
	{
		why = "give how many places - a whole number, 1 to " + std::to_string(kMostRows);
		return kInvalidParameterError;
	}

	Paths now;
	ReadPaths(item, now);
	if (Knots(now) == 0)
	{
		why = "this item has no path";
		return kInvalidParameterError;
	}
	std::vector<KIDMCPCurveMath::Place> places;
	KIDMCPCurveMath::PointsAlong(now, static_cast<size_t>(count), places);

	// As the rulers give them: the item's own coordinates to the pasteboard's, less where the rulers' zero stands.
	PMPoint zero;
	if (!KIDMCPItemSize::RulersZero(item, zero, why))
		return kFailure;
	InterfacePtr<IGeometry> shape(item, UseDefaultIID());
	if (shape == nil)
	{
		why = "this item has no geometry";
		return kFailure;
	}
	const PMMatrix toPasteboard = ::InnerToPasteboardMatrix(shape);
	ScriptListData all;
	for (size_t i = 0; i < places.size(); ++i)
	{
		// The way it goes, turned with the item: a step along it, carried over with the place.
		const double radians = places[i].angle * kPi / 180.0;
		PMPoint at(places[i].x, places[i].y), ahead(places[i].x + std::cos(radians), places[i].y - std::sin(radians));
		toPasteboard.Transform(&at);
		toPasteboard.Transform(&ahead);
		const double dx = ::ToDouble(ahead.X()) - ::ToDouble(at.X()), dy = ::ToDouble(ahead.Y()) - ::ToDouble(at.Y());
		const double angle = (dx != 0.0 || dy != 0.0) ? std::atan2(-dy, dx) * 180.0 / kPi : 0.0;

		ScriptData x, y, way;
		x.SetUnit(at.X() - zero.X(), ScriptData::kXCoordinate, script, data->GetRequestContext());
		y.SetUnit(at.Y() - zero.Y(), ScriptData::kYCoordinate, script, data->GetRequestContext());
		way.SetPMReal(PMReal(std::floor(angle * 1.0e6 + 0.5) / 1.0e6));
		ScriptListData one;
		one.push_back(x);
		one.push_back(y);
		one.push_back(way);
		all.push_back(ScriptData(one));
	}
	data->AppendReturnData(script, methodID, ScriptData(all));
	return kSuccess;
}


namespace
{

/** A page item handed over as an argument: a spline item of `db`. */
bool OtherItem(IScriptRequestData* data, const ScriptID& id, IDataBase* db, UIDRef& item)
{
	ScriptData given;
	if (data->ExtractRequestData(id, given) != kSuccess || given.GetType() != ScriptData::s_object)
		return false;
	InterfacePtr<IScript> one(given.QueryObject());
	if (one == nil)
		return false;
	item = ::GetUIDRef(one);
	InterfacePtr<IPathGeometry> path(item, UseDefaultIID());
	return item.GetDataBase() == db && db != nil && db->GetClass(item.GetUID()) == kSplineItemBoss && path != nil;
}

/** `paths`, in `from`'s own coordinates, carried into `into`'s: through the pasteboard, where both stand. */
bool Carry(const UIDRef& from, const UIDRef& into, Paths& paths)
{
	if (from.GetUID() == into.GetUID())
		return true;
	KIDMCPItemSize::ComposeAnchor(from);		// an item anchored in text stands where its text was last composed
	KIDMCPItemSize::ComposeAnchor(into);
	InterfacePtr<IGeometry> a(from, UseDefaultIID()), b(into, UseDefaultIID());
	if (a == nil || b == nil)
		return false;
	PMMatrix matrix = ::InnerToPasteboardMatrix(a);
	const PMMatrix back = ::InnerToPasteboardMatrix(b);
	if (back.IsSingular())
		return false;
	matrix.PostConcat(back.Inverse());
	for (size_t p = 0; p < paths.size(); ++p)
		for (size_t k = 0; k < paths[p].knots.size(); ++k)
		{
			Knot& knot = paths[p].knots[k];
			Pt* const points[3] = { &knot.in, &knot.at, &knot.out };
			for (int i = 0; i < 3; ++i)
			{
				PMPoint point(points[i]->x, points[i]->y);
				matrix.Transform(&point);
				points[i]->x = ::ToDouble(point.X());
				points[i]->y = ::ToDouble(point.Y());
			}
		}
	return true;
}

}	// namespace


/* Morph
*/
ErrorCode KIDMCPFormulaPath::Morph(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;
	UIDRef from, to;
	if (!OtherItem(data, p_KIDMCPMorphFrom, item.GetDataBase(), from) || !OtherItem(data, p_KIDMCPMorphTo, item.GetDataBase(), to))
	{
		why = "give the two shapes - page items of this document that have a path of their own: item.kesMorph(first, second, 0.5)";
		return kInvalidParameterError;
	}
	ScriptData given;
	PMReal value = 0;
	if (data->ExtractRequestData(p_KIDMCPMorphAmount, given) != kSuccess || given.IsEmpty() || given.GetPMReal(&value) != kSuccess
		|| !(::ToDouble(value) >= -1.0 && ::ToDouble(value) <= 2.0))		// "inside": NaN is refused too
	{
		why = "give how far from the first shape to the second: 0 the first, 1 the second, 0.5 halfway (-1 to 2: past either end the change carries on)";
		return kInvalidParameterError;
	}
	const double amount = ::ToDouble(value);
	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}

	// The two shapes, where they stand, in this item's own coordinates. A shape that is a part (kesDrawPart) is its part.
	Paths first, second;
	ReadPaths(from, first);
	ReadPaths(to, second);
	if (Knots(first) == 0 || Knots(second) == 0)
	{
		why = "each of the two shapes needs a path";
		return kInvalidParameterError;
	}
	if (!Carry(from, item, first) || !Carry(to, item, second))
	{
		why = "the shapes could not be measured where they stand";
		return kFailure;
	}

	// One path against one, or several against several - a letter and its holes, a word (KIDMCPCurveMath::Morph).
	Paths fitted;
	if (!KIDMCPCurveMath::Morph(first, second, amount, kMostKnots, fitted, why))
		return kInvalidParameterError;

	Paths now, whole;
	ReadPaths(item, now);
	PathText text;
	if (!WholeOf(script, now, whole, &text))
		text = ReadPathText(item);

	{
		const std::string under = WhyNotUnderText(item, fitted);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Morph Path", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, fitted, why);
	// The path is neither a formula's nor a part any more: what the item remembered of those is let go.
	const char* const labels[3] = { kFormulaLabel, kBoxLabel, kWholeLabel };
	for (int i = 0; i < 3 && result == kSuccess; ++i)
		if (!Label(script, labels[i]).empty())
			result = SetLabel(data, script, labels[i], "");
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	SettleText(item, text, 0.0, 1.0, false);

	ScriptData count;
	count.SetInt32(static_cast<int32>(Knots(fitted)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* RoundPath
*/
ErrorCode KIDMCPFormulaPath::RoundPath(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;
	ScriptData given;
	PMReal length = 0;
	if (data->ExtractRequestData(p_KIDMCPRoundRadius, given) != kSuccess || given.IsEmpty()
		|| given.GetUnit(&length, ScriptData::kXCoordinate, script, data->GetRequestContext()) != kSuccess
		|| !(::ToDouble(length) >= 0.0 && ::ToDouble(length) <= 10000.0))		// "inside": NaN is refused too
	{
		why = "give the radius - about how round a corner becomes, a length of 0 or more in the script's units (or a string such as \"2mm\")";
		return kInvalidParameterError;
	}
	const double radius = ::ToDouble(length);

	// What is rounded: another item's paths where they stand (so a radius that grows from call to call rounds the SAME shape
	// more and more, not a shape already rounded), or the item's own.
	UIDRef source = item;
	ScriptData of;
	if (data->ExtractRequestData(p_KIDMCPRoundOf, of) == kSuccess && !of.IsEmpty() && !OtherItem(data, p_KIDMCPRoundOf, item.GetDataBase(), source))
	{
		why = "the shape to round is a page item of this document with a path of its own (left out: the item itself)";
		return kInvalidParameterError;
	}
	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}
	Paths shape;
	ReadPaths(source, shape);
	if (Knots(shape) == 0 || !Carry(source, item, shape))
	{
		why = "the shape to round has no path";
		return kInvalidParameterError;
	}
	double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
	KIDMCPCurveMath::Bounds(shape, left, top, right, bottom);
	const double tolerance = std::max(0.002, std::min(0.05, 4.0e-5 * std::max(right - left, bottom - top)));
	Paths rounded;
	if (radius == 0.0)
		rounded = shape;
	else if (!KIDMCPCurveMath::Round(shape, radius, tolerance, kMostKnots, rounded, why))
		return kInvalidParameterError;

	Paths now, whole;
	ReadPaths(item, now);
	PathText text;
	const bool parted = WholeOf(script, now, whole, &text);
	if (!parted)
		text = ReadPathText(item);
	// The item's own paths: the box its last plot was fitted into stays the item's, so that a plot that follows goes
	// where the last one went (plotted, rounded and plotted again - every picture of an animation - it stands still).
	double keptLeft = 0.0, keptTop = 0.0, keptRight = 0.0, keptBottom = 0.0;
	const bool kept = source == item && RememberedBox(script, parted ? whole : now, keptLeft, keptTop, keptRight, keptBottom);

	{
		const std::string under = WhyNotUnderText(item, rounded);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Round Path", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, rounded, why);
	const char* const labels[3] = { kFormulaLabel, kBoxLabel, kWholeLabel };
	for (int i = 0; i < 3 && result == kSuccess; ++i)
		if (!Label(script, labels[i]).empty() && !(kept && labels[i] == kBoxLabel))
			result = SetLabel(data, script, labels[i], "");
	if (result == kSuccess && kept)
		result = RememberBox(data, script, item, keptLeft, keptTop, keptRight, keptBottom);
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	SettleText(item, text, 0.0, 1.0, false);

	ScriptData count;
	count.SetInt32(static_cast<int32>(Knots(rounded)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


namespace
{

const char* const kFlatLabel = "kesFlatPath";

/** The flat shape kesTurn keeps for the item - while the item's path is still the one the last turn wrote (the label holds a
	hash of it): "2 <hash> <the flip of the text on the flat shape's path, 0 or 1> <the flat paths, packed>" ("1 <hash> <paths>"
	before 2026-11-16 - flatFlip -1 then). A path changed since by anything else is its own flat shape. */
bool FlatOf(IScript* script, const Paths& now, Paths& flat, int& flatFlip)
{
	const std::string label = Label(script, kFlatLabel);
	unsigned long long hash = 0;
	int used = 0, flip = 0;
	flatFlip = -1;
	if (label.size() >= 22 && std::sscanf(label.c_str(), "2 %16llx %d %n", &hash, &flip, &used) == 2 && used > 0)
		flatFlip = (flip != 0) ? 1 : 0;
	else if (label.size() < 20 || std::sscanf(label.c_str(), "1 %16llx %n", &hash, &used) != 1 || used <= 0)
		return false;
	if (static_cast<size_t>(used) >= label.size())
		return false;
	if (hash != KIDMCPCurveMath::Hash(now))
		return false;
	if (!KIDMCPCurveMath::Unpack(label.substr(static_cast<size_t>(used)), flat) || Knots(flat) == 0)
	{
		flat.clear();
		return false;
	}
	return true;
}

/** A number of the request (a whole number too); false for what is none, and for a number that is not finite. */
bool NumberOf(const ScriptData& value, double& out)
{
	PMReal number = 0;
	if (value.GetPMReal(&number) != kSuccess)
		return false;
	out = ::ToDouble(number);
	return std::isfinite(out);
}

/** An angle of whole turns: one that leaves the shape as it lies. */
bool WholeTurns(double degrees)
{
	return std::fmod(degrees, 360.0) == 0.0;
}

/** The signed area the paths' closed parts enclose, by their anchors: its sign is which way round they run. */
double Winding(const Paths& paths)
{
	double area = 0.0;
	for (size_t p = 0; p < paths.size(); ++p)
	{
		const std::vector<KIDMCPCurveMath::Knot>& knots = paths[p].knots;
		if (!paths[p].closed || knots.size() < 3)
			continue;
		for (size_t i = 0; i < knots.size(); ++i)
		{
			const KIDMCPCurveMath::Pt& a = knots[i].at;
			const KIDMCPCurveMath::Pt& b = knots[(i + 1) % knots.size()].at;
			area += a.x * b.y - b.x * a.y;
		}
	}
	return area / 2.0;
}

/** Whether `shape` - the flat shape turned - is seen from behind: its closed paths run the other way round from the flat shape's.
	Seen nearly edge-on (an area below a millionth of the flat shape's) it counts as seen from the front. */
bool SeenFromBehind(const Paths& flat, const Paths& shape)
{
	const double base = Winding(flat), seen = Winding(shape);
	return base != 0.0 && std::fabs(seen) > 1.0e-6 * std::fabs(base) && ((seen < 0.0) != (base < 0.0));
}

/** The options of the text on an item's path, as InDesign's own pick-up command reads them: TOPOptionsData, what IMainItemTOPData
	holds, is not public (2026-11-16). */
struct PathTextOptions
{
	TextAlignType	fTextAlign;
	PathAlignType	fPathAlign;
	EffectType		fEffect;
	int16			fOverlap;
	bool			fFlip;
	PathTextOptions() : fTextAlign(), fPathAlign(), fEffect(), fOverlap(0), fFlip(false) {}
};

/** The item's text on its path's options, picked up with kPickUpTOPAttributesCmdBoss into its ITOPOptionsCmdData - inside the turn's
	sequence (alone, the pick-up is an undo step of its own: "Pick Up Type on a Path Attributes"). */
bool ReadPathTextOptions(const UIDRef& item, PathTextOptions& out)
{
	InterfacePtr<ICommand> pick(CmdUtils::CreateCommand(kPickUpTOPAttributesCmdBoss));
	InterfacePtr<ITOPOptionsCmdData> picked(pick, UseDefaultIID());
	if (pick == nil || picked == nil)
		return false;
	pick->SetItemList(UIDList(item));
	if (CmdUtils::ProcessCommand(pick) != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return false;
	}
	out.fTextAlign = picked->GetTextAlign();
	out.fPathAlign = picked->GetPathAlign();
	out.fEffect = picked->GetTypeEffect();
	out.fOverlap = picked->GetOverlapOffset();
	out.fFlip = picked->GetFlip() != kFalse;
	return true;
}

/** The item's text on its path turned over - the options as they were, the flip as given - by kApplyTOPAttributesCmdBoss, UNDONE AND
	REDONE WITH THE STEP BEFORE IT (kAutoUndo), as SetPathText. InDesign's flip swaps the text's ends as well (measured 2026-11-16:
	flipped alone, a ring seen from behind still held none of its 68 letters; flipped and its ends put back, all 68) - SettleText puts
	them back after it. */
ErrorCode SetPathTextFlip(const UIDRef& item, const PathTextOptions& options, bool flip)
{
	InterfacePtr<ICommand> apply(CmdUtils::CreateCommand(kApplyTOPAttributesCmdBoss));
	InterfacePtr<ITOPOptionsCmdData> set(apply, UseDefaultIID());
	if (apply == nil || set == nil)
		return kFailure;
	set->Set(options.fTextAlign, options.fPathAlign, options.fEffect, options.fOverlap, flip ? kTrue : kFalse);
	apply->SetItemList(UIDList(item));
	apply->SetUndoability(ICommand::kAutoUndo);
	return CmdUtils::ProcessCommand(apply);
}

/** The pose kesTurn and kesSolid read alike: the angles ([spin, tip, roll], one to three numbers, or the spin alone), the zoom
	and the eye's distance. False with `why` - kesTurn's own words since its first day. */
bool ReadPose(IScriptRequestData* data, IScript* script, KIDMCPTurn::Pose& pose, std::string& why)
{
	{
		static const char* const kAngles = "give the angles in degrees: [spin, tip, roll] - spin turns the shape round its upright axis (at 90 it is "
										   "seen edge-on), tip round its level axis (its top goes away), roll in its own plane - one, two or three "
										   "numbers, or the spin alone";
		ScriptData given;
		double angles[3] = { 0.0, 0.0, 0.0 };
		bool read = data->ExtractRequestData(p_KIDMCPTurnAngles, given) == kSuccess && !given.IsEmpty();
		if (read && given.GetType() == ScriptData::s_list)
		{
			ScriptListData list;
			given.GetList(list);
			read = !list.empty() && list.size() <= 3;
			for (size_t i = 0; read && i < list.size(); ++i)
				read = NumberOf(list[i], angles[i]);
		}
		else if (read)
			read = NumberOf(given, angles[0]);
		if (!read)
		{
			why = kAngles;
			return false;
		}
		pose.spin = angles[0];
		pose.tip = angles[1];
		pose.roll = angles[2];
	}
	{
		ScriptData given;
		if (data->ExtractRequestData(p_KIDMCPTurnScale, given) == kSuccess && !given.IsEmpty())
		{
			double zoom = 0.0;
			if (!NumberOf(given, zoom) || zoom == 0.0 || !(std::fabs(zoom) <= 1.0e4))
			{
				why = "zoom is how many times as large the shape is seen: a number that is not 0 (below 0 it is turned through its middle as well)";
				return false;
			}
			pose.scale = zoom;
		}
	}
	{
		ScriptData given;
		if (data->ExtractRequestData(p_KIDMCPTurnDistance, given) == kSuccess && !given.IsEmpty())
		{
			PMReal length = 0;
			if (given.GetUnit(&length, ScriptData::kXCoordinate, script, data->GetRequestContext()) != kSuccess
				|| !(::ToDouble(length) >= 0.0 && ::ToDouble(length) <= 1.0e6))		// "inside": NaN is refused too
			{
				why = "distance is how far the eye is from the shape's middle: 0 (from endlessly far - the default) or a length above it in the "
					  "script's units (or a string such as \"300mm\")";
				return false;
			}
			pose.distance = ::ToDouble(length);
		}
	}
	return true;
}

/** Every point of `paths` through `matrix`. */
void Apply(const PMMatrix& matrix, Paths& paths)
{
	for (size_t p = 0; p < paths.size(); ++p)
		for (size_t k = 0; k < paths[p].knots.size(); ++k)
		{
			Knot& knot = paths[p].knots[k];
			Pt* const points[3] = { &knot.in, &knot.at, &knot.out };
			for (int i = 0; i < 3; ++i)
			{
				PMPoint point(points[i]->x, points[i]->y);
				matrix.Transform(&point);
				points[i]->x = ::ToDouble(point.X());
				points[i]->y = ::ToDouble(point.Y());
			}
		}
}

/** `paths`, in `item`'s own coordinates, taken to the pasteboard's (`toPasteboard`) or the other way. */
bool Pasteboard(const UIDRef& item, bool toPasteboard, Paths& paths)
{
	KIDMCPItemSize::ComposeAnchor(item);		// an item anchored in text stands where its text was last composed
	InterfacePtr<IGeometry> geometry(item, UseDefaultIID());
	if (geometry == nil)
		return false;
	const PMMatrix matrix = ::InnerToPasteboardMatrix(geometry);
	if (toPasteboard)
		Apply(matrix, paths);
	else
	{
		if (matrix.IsSingular())
			return false;
		Apply(matrix.Inverse(), paths);
	}
	return true;
}

/** A colour a script gave (kesSolid's sides): a Swatch of the document `db` holds, or the name of one - as kesQRCodeColor takes one
	(KIDMCPDomGaps). False with `why` when it is neither. */
bool SwatchOf(const ScriptData& value, IDataBase* db, UID& swatch, std::string& why)
{
	UIDRef chosen;
	PMString asked;
	if (value.GetType() == ScriptData::s_object)
	{
		InterfacePtr<IScript> object(value.QueryObject());
		chosen = (object != nil) ? ::GetUIDRef(object) : UIDRef();
		InterfacePtr<IRenderingObject> rendering(chosen.GetDataBase() == db ? chosen : UIDRef(), UseDefaultIID());
		if (rendering == nil)
			chosen = UIDRef();
	}
	else
	{
		Utils<ISwatchUtils> swatches;
		InterfacePtr<ISwatchList> list(swatches.Exists() ? swatches->QuerySwatchList(db) : nil);
		if (value.GetPMString(asked) == kSuccess && list != nil)
			chosen = list->FindSwatch(asked);
	}
	if (chosen.GetDataBase() != db || chosen.GetUID() == kInvalidUID)
	{
		why = asked.IsEmpty() ? std::string("the sides are coloured with a swatch of this document, or its name")
							  : "\"" + std::string(asked.GetUTF8String()) + "\" is no swatch of this document";
		return false;
	}
	swatch = chosen.GetUID();
	return true;
}

/** Numbers a script gave as an array of exactly `count` (kesSolid's light and tints). False when it is not one. */
bool NumbersOf(const ScriptData& value, size_t count, double* out)
{
	if (value.GetType() != ScriptData::s_list)
		return false;
	ScriptListData list;
	value.GetList(list);
	if (list.size() != count)
		return false;
	for (size_t i = 0; i < count; ++i)
		if (!NumberOf(list[i], out[i]))
			return false;
	return true;
}

/** `items` filled with `fill` (a rendering UID: a swatch) - one command, IGraphicAttributeUtils' own. Inside the caller's sequence. */
ErrorCode FillWith(UID fill, const UIDList& items)
{
	Utils<IGraphicAttributeUtils> attrs;
	if (!attrs.Exists())
		return kFailure;
	if (items.Length() == 0)
		return kSuccess;
	InterfacePtr<ICommand> command(attrs->CreateFillRenderingCommand(fill, &items, kTrue, kTrue));
	return (command != nil) ? CmdUtils::ProcessCommand(command) : kFailure;
}

/** `items`' fill at `tint` percent - one command. Inside the caller's sequence. */
ErrorCode TintTo(double tint, const UIDList& items)
{
	Utils<IGraphicAttributeUtils> attrs;
	if (!attrs.Exists())
		return kFailure;
	if (items.Length() == 0)
		return kSuccess;
	InterfacePtr<ICommand> command(attrs->CreateFillTintCommand(PMReal(tint), &items, kTrue, kTrue));
	return (command != nil) ? CmdUtils::ProcessCommand(command) : kFailure;
}

}	// namespace


/* Turn (2026-11-16)
   See KIDMCPFormulaPath.h. The arithmetic is KIDMCPTurn's (tested outside InDesign); this is the request read, the flat shape
   found and kept, and the path written - kesRoundPath's way, one undo step. */
ErrorCode KIDMCPFormulaPath::Turn(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;

	// The angles ([spin, tip, roll], one to three numbers, or the spin alone), the zoom and the eye's distance.
	KIDMCPTurn::Pose pose;
	if (!ReadPose(data, script, pose, why))
		return kInvalidParameterError;

	// What is turned: another item's shape where it stands, or the item's own flat shape - the one kept since its last turn while
	// its path is still what that turn wrote, else its path as it stands.
	UIDRef source = item;
	ScriptData of;
	if (data->ExtractRequestData(p_KIDMCPRoundOf, of) == kSuccess && !of.IsEmpty() && !OtherItem(data, p_KIDMCPRoundOf, item.GetDataBase(), source))
	{
		why = "the shape to turn is a page item of this document with a path of its own (left out: the item's own shape)";
		return kInvalidParameterError;
	}
	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}
	Paths now, flat;
	int flatFlip = -1;		// the flip of the text on the flat shape's path, as the label kept it (-1: not kept)
	ReadPaths(item, now);
	if (source == item)
	{
		if (!FlatOf(script, now, flat, flatFlip))
			flat = now;
	}
	else
	{
		ReadPaths(source, flat);
		if (Knots(flat) > 0 && !Carry(source, item, flat))
		{
			why = "the shape to turn could not be measured where it stands";
			return kFailure;
		}
	}
	if (Knots(flat) == 0)
	{
		why = "the shape to turn has no path";
		return kInvalidParameterError;
	}

	// Held as it lies - whole turns, zoom 1, from any distance (it lies in the plane the eye looks at): the flat shape itself, to the
	// last bit, and the item forgets it. Otherwise turned about the middle of its box.
	const bool asItLies = WholeTurns(pose.spin) && WholeTurns(pose.tip) && WholeTurns(pose.roll) && pose.scale == 1.0;
	Paths turned;
	if (asItLies)
		turned = flat;
	else
	{
		double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
		KIDMCPCurveMath::Bounds(flat, left, top, right, bottom);
		const double tolerance = std::max(0.002, std::min(0.05, 4.0e-5 * std::max(right - left, bottom - top)));
		if (!KIDMCPTurn::Turn(flat, (left + right) / 2.0, (top + bottom) / 2.0, pose, tolerance, kMostKnots, turned, why))
			return kInvalidParameterError;
	}

	Paths whole;
	PathText text;
	if (!WholeOf(script, now, whole, &text))
		text = ReadPathText(item);
	double keptLeft = 0.0, keptTop = 0.0, keptRight = 0.0, keptBottom = 0.0;
	const bool kept = source == item && RememberedBox(script, now, keptLeft, keptTop, keptRight, keptBottom);
	{
		const std::string under = WhyNotUnderText(item, turned);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Turn Path", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, turned, why);
	// What the item kept of a part (kesDrawPart) is let go - the path is no part any more; the box its last plot was fitted into is
	// kept, as kesRoundPath keeps it; the formula it was drawn from stays the flat shape's.
	if (result == kSuccess && !Label(script, kWholeLabel).empty())
		result = SetLabel(data, script, kWholeLabel, "");
	if (result == kSuccess && kept)
		result = RememberBox(data, script, item, keptLeft, keptTop, keptRight, keptBottom);
	// THE TEXT ON THE PATH, SEEN FROM BEHIND (2026-11-16 - the letters vanished as the ring turned its back): a shape
	//  seen from behind runs the other way round, and InDesign then holds none of a closed path's text where it held all of it - every
	//  letter overset from 90 to 270 degrees of spin. Turned over with the shape - its flip the flat shape's while the shape shows its
	//  front, the other way while it shows its back - the text stays on it (measured on a ring at 150 degrees: all 68 letters). The
	//  flat shape's own flip is kept in the label, and the flat shape's winding decides, not the last turn's: a shape seen edge-on has
	//  none to go by.
	PathTextOptions options;
	const bool hasOptions = result == kSuccess && text.fHas && ReadPathTextOptions(item, options);
	const bool baseFlip = (flatFlip >= 0) ? (flatFlip == 1) : (hasOptions && (options.fFlip != SeenFromBehind(flat, now)));
	const bool flipTo = baseFlip != SeenFromBehind(flat, turned);
	const bool flipIt = hasOptions && flipTo != options.fFlip;
	if (result == kSuccess)
	{
		if (asItLies || source != item)
		{
			if (!Label(script, kFlatLabel).empty())
				result = SetLabel(data, script, kFlatLabel, "");
		}
		else
		{
			// The flat shape kept with a hash of the path as InDesign holds it now, which the next turn compares, and its text's flip.
			Paths written;
			ReadPaths(item, written);
			result = SetLabel(data, script, kFlatLabel, "2 " + Hex(KIDMCPCurveMath::Hash(written)) + (baseFlip ? " 1 " : " 0 ") + KIDMCPCurveMath::Pack(flat));
		}
	}
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	// Turned over after the sequence, as the brackets are set (SettleText): InDesign's flip swaps the text's ends, and SettleText
	// puts them where they belong.
	if (flipIt && SetPathTextFlip(item, options, flipTo) != kSuccess)
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	SettleText(item, text, 0.0, 1.0, false);

	ScriptData count;
	count.SetInt32(static_cast<int32>(Knots(turned)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* Solid (2026-11-16)
   See KIDMCPFormulaPath.h. The arithmetic is KIDMCPSolid's (tested outside InDesign); this is the request read, the parts worked out
   where the eye sees them - in the pasteboard's coordinates - and written into the group's own path items, back to front, with
   their paint: one undo step. No item is made or reordered, so an animation's frame is one path command a part and one tint
   command a shade. */
ErrorCode KIDMCPFormulaPath::Solid(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	// The group, and its path items back to front (IHierarchy's own order: the first child is the back).
	const UIDRef group = ::GetUIDRef(script);
	IDataBase* const db = group.GetDataBase();
	InterfacePtr<IHierarchy> hierarchy(group, UseDefaultIID());
	if (db == nil || hierarchy == nil || db->GetClass(group.GetUID()) != kGroupItemBoss)
	{
		why = "kesSolid draws into a group's own path items: call it on a group, one path item for every part (the walls and the face)";
		return kInvalidParameterError;
	}
	std::vector<UIDRef> items;
	for (int32 i = 0; i < hierarchy->GetChildCount(); ++i)
	{
		const UID child = hierarchy->GetChildUID(i);
		InterfacePtr<IPathGeometry> path(db, child, UseDefaultIID());
		if (db->GetClass(child) == kSplineItemBoss && path != nil)
			items.push_back(UIDRef(db, child));
	}

	// The shape: another page item of the document, outside the group - the group's own items take the parts.
	UIDRef source;
	if (!OtherItem(data, p_KIDMCPRoundOf, db, source))
	{
		why = "the shape to make solid is a page item of this document with a path of its own (letters made into outlines, a polygon)";
		return kInvalidParameterError;
	}
	if (std::find(items.begin(), items.end(), source) != items.end())
	{
		why = "the shape to make solid stands outside the group - the group's own items take the solid's parts";
		return kInvalidParameterError;
	}

	// The thickness: a length in the script's units, 0 or more. The pose: kesTurn's.
	double thick = 0.0;
	{
		ScriptData given;
		PMReal length = 0;
		if (data->ExtractRequestData(p_KIDMCPSolidThickness, given) != kSuccess || given.IsEmpty()
			|| given.GetUnit(&length, ScriptData::kXCoordinate, script, data->GetRequestContext()) != kSuccess
			|| !(::ToDouble(length) >= 0.0 && ::ToDouble(length) <= 1.0e5))		// "inside": NaN is refused too
		{
			why = "the thickness is how far the shape is pushed back: 0 or more, in the script's units (or a string such as \"5mm\")";
			return kInvalidParameterError;
		}
		thick = ::ToDouble(length);
	}
	KIDMCPTurn::Pose pose;
	if (!ReadPose(data, script, pose, why))
		return kInvalidParameterError;
	// The look (2026-11-16 evening): the sides' colour, where the light comes from, and the walls' tints from no light to facing it -
	// each left out as before: the shape's stroke colour, the upper left before the page, 100 to 30.
	UID sides = kInvalidUID;
	{
		ScriptData given;
		if (data->ExtractRequestData(p_KIDMCPSolidSides, given) == kSuccess && !given.IsEmpty() && !SwatchOf(given, db, sides, why))
			return kInvalidParameterError;
	}
	KIDMCPSolid::Light light;
	{
		ScriptData given;
		double xyz[3] = { 0.0, 0.0, 0.0 };
		if (data->ExtractRequestData(p_KIDMCPSolidLight, given) == kSuccess && !given.IsEmpty())
		{
			if (!NumbersOf(given, 3, xyz) || (xyz[0] == 0.0 && xyz[1] == 0.0 && xyz[2] == 0.0))
			{
				why = "the light is the way it comes from: [x, y, z] - x to the right, y up, z toward the eye ([-1, 1, 1]: from the upper left, "
					  "before the page) - three numbers, not all 0";
				return kInvalidParameterError;
			}
			light.x = xyz[0];
			light.y = xyz[1];
			light.z = xyz[2];
		}
	}
	double dark = 100.0, lit = 30.0;
	{
		ScriptData given;
		double ends[2] = { 0.0, 0.0 };
		if (data->ExtractRequestData(p_KIDMCPSolidTints, given) == kSuccess && !given.IsEmpty())
		{
			if (!NumbersOf(given, 2, ends) || !(ends[0] >= 0.0 && ends[0] <= 100.0 && ends[1] >= 0.0 && ends[1] <= 100.0))
			{
				why = "the tints are the walls' in percent: [with no light, facing the light] - two numbers from 0 to 100 ([100, 30] when left out)";
				return kInvalidParameterError;
			}
			dark = ends[0];
			lit = ends[1];
		}
	}
	{
		std::string locked = KIDMCPItemSize::WhyLocked(group);
		for (size_t i = 0; locked.empty() && i < items.size(); ++i)
			locked = KIDMCPItemSize::WhyLocked(items[i]);
		if (!locked.empty())
		{
			why = "the group's items are not changed: " + locked;
			return kInvalidParameterError;
		}
	}

	// The parts, where the eye sees them: the shape in the pasteboard's coordinates, about the middle of its box.
	Paths flat;
	ReadPaths(source, flat);
	if (Knots(flat) == 0 || !Pasteboard(source, true, flat))
	{
		why = "the shape to make solid has no path that could be measured where it stands";
		return kInvalidParameterError;
	}
	double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
	KIDMCPCurveMath::Bounds(flat, left, top, right, bottom);
	const double middleX = (left + right) / 2.0, middleY = (top + bottom) / 2.0;
	const double tolerance = std::max(0.002, std::min(0.05, 4.0e-5 * std::max(right - left, bottom - top)));
	std::vector<KIDMCPSolid::Part> parts;
	if (!KIDMCPSolid::Solid(flat, middleX, middleY, pose, thick, light, tolerance, kMostSolidParts, parts, why))
		return kInvalidParameterError;
	if (parts.size() > items.size())
	{
		why = "the solid has " + std::to_string(parts.size()) + " parts and this group " + std::to_string(items.size()) + " path items: give the group "
			  + std::to_string(parts.size()) + " or more (duplicate one of them) - each part is drawn into one of its items, back to front";
		return kInvalidParameterError;
	}

	// What each item is given, in its own coordinates: its part, or - left over - a path of no area at the middle.
	std::vector<Paths> given(items.size());
	for (size_t i = 0; i < items.size(); ++i)
	{
		if (i < parts.size())
			given[i] = parts[i].paths;
		else
		{
			Path dot;
			dot.closed = false;
			Knot knot;
			knot.in = knot.at = knot.out = Pt(middleX, middleY);
			dot.knots.push_back(knot);
			dot.knots.push_back(knot);
			given[i].push_back(dot);
		}
		if (!Pasteboard(items[i], false, given[i]))
		{
			why = "an item of the group could not be measured where it stands";
			return kFailure;
		}
		const std::string under = WhyNotUnderText(items[i], given[i]);
		if (!under.empty())
		{
			why = "an item of the group: " + under;
			return kInvalidParameterError;
		}
	}

	// The paint: the face as the shape is filled, its tint too; the walls in the sides' colour - the shape's stroke colour when none was
	// given, its fill's when it has none - at a tint from their light, the walls of one tint in one command.
	UID fill = kInvalidUID, stroke = kInvalidUID;
	double faceTint = 100.0;
	{
		InterfacePtr<IGraphicStyleDescriptor> style(source, IID_IGRAPHICSTYLE_DESCRIPTOR);
		Utils<IGraphicAttributeUtils> attrs;
		Utils<ISwatchUtils> swatches;
		if (style == nil || !attrs.Exists() || !swatches.Exists() || attrs->GetFillRenderingUID(fill, style) != kSuccess || fill == kInvalidUID)
		{
			why = "the shape's fill could not be read";
			return kFailure;
		}
		PMReal tint = 0;
		if (attrs->GetFillTint(tint, style) == kSuccess && ::ToDouble(tint) >= 0.0 && ::ToDouble(tint) <= 100.0)
			faceTint = ::ToDouble(tint);		// none of its own (kInvalidTintPercent): the swatch's whole, 100
		if (attrs->GetStrokeRenderingUID(stroke, style) != kSuccess || stroke == kInvalidUID || stroke == swatches->GetNoneSwatchUID(db))
			stroke = fill;
		if (sides != kInvalidUID)
			stroke = sides;
	}
	UIDList walls(db), faces(db);
	std::map<double, UIDList> byTint;
	for (size_t i = 0; i < parts.size(); ++i)
	{
		if (parts[i].face)
		{
			faces.Append(items[i].GetUID());
			continue;
		}
		walls.Append(items[i].GetUID());
		const double tint = KIDMCPSolid::Tint(parts[i].shade, dark, lit);
		std::map<double, UIDList>::iterator at = byTint.find(tint);
		if (at == byTint.end())
			at = byTint.insert(std::make_pair(tint, UIDList(db))).first;
		at->second.Append(items[i].GetUID());
	}

	IAbortableCmdSeq* const sequence = Begin("Solid", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = kSuccess;
	for (size_t i = 0; result == kSuccess && i < items.size(); ++i)
		result = WritePaths(items[i], given[i], why);
	if (result == kSuccess)
		result = FillWith(stroke, walls);
	for (std::map<double, UIDList>::const_iterator at = byTint.begin(); result == kSuccess && at != byTint.end(); ++at)
		result = TintTo(at->first, at->second);
	if (result == kSuccess)
		result = FillWith(fill, faces);
	if (result == kSuccess)
		result = TintTo(faceTint, faces);
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the solid (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);

	ScriptData count;
	count.SetInt32(static_cast<int32>(parts.size()));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* Warp
*/
ErrorCode KIDMCPFormulaPath::Warp(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;
	std::string formula;
	if (!Text(data, p_KIDMCPPlotFormula, formula))
	{
		why = "give the formula as a string - how far each place of the path moves, across (dx) and up (dy): \"dy = -20*sin(pi*x/w)\" hangs the middle down";
		return kInvalidParameterError;
	}
	std::vector<std::string> names;
	names.push_back("x");
	names.push_back("y");
	names.push_back("u");
	names.push_back("w");
	names.push_back("h");
	names.push_back("p");
	KIDMCPFormula::Program program;
	if (!program.CompileValues(formula, names, why))
		return kInvalidParameterError;
	const bool across = program.Gives("dx"), up = program.Gives("dy");
	if (!across && !up)
	{
		why = "the formula gives neither dx nor dy - how far a place moves across and up, in the rulers' units, from x and y (where it is in the shape's box, from its bottom left), u (how far along its path, 0 to 1), w and h (the box's size) and p (its path's number) - \"dy = -30*sin(pi*x/w)\" lifts the middle into an arch";
		return kInvalidParameterError;
	}

	UIDRef source = item;
	ScriptData of;
	if (data->ExtractRequestData(p_KIDMCPRoundOf, of) == kSuccess && !of.IsEmpty() && !OtherItem(data, p_KIDMCPRoundOf, item.GetDataBase(), source))
	{
		why = "the shape to warp is a page item of this document with a path of its own (left out: the item itself)";
		return kInvalidParameterError;
	}
	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}
	Paths shape;
	ReadPaths(source, shape);
	double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
	if (Knots(shape) == 0 || !Carry(source, item, shape) || !KIDMCPCurveMath::Bounds(shape, left, top, right, bottom))
	{
		why = "the shape to warp has no path";
		return kInvalidParameterError;
	}

	// The formula's x goes right from the box's left and its y UP from the box's bottom, as kesPlot's does; the path's own y
	// goes down. Its lengths - x, y, w, h and the dx, dy it gives - are in the rulers' units, as the DOM's own coordinates.
	const double width = right - left, height = bottom - top;
	const double ux = PointsPerUnit(data, script, ScriptData::kXCoordinate), uy = PointsPerUnit(data, script, ScriptData::kYCoordinate);
	const KIDMCPCurveMath::Mover move = [&program, across, up, left, bottom, width, height, ux, uy](double x, double y, double u, size_t path, Pt& moved)
	{
		program.Give(0, (x - left) / ux);
		program.Give(1, (bottom - y) / uy);
		program.Give(2, u);
		program.Give(3, width / ux);
		program.Give(4, height / uy);
		program.Give(5, static_cast<double>(path));
		program.Work();
		const double dx = (across ? program.Value("dx") : 0.0) * ux, dy = (up ? program.Value("dy") : 0.0) * uy;
		if (!(std::fabs(dx) <= 1.0e6) || !(std::fabs(dy) <= 1.0e6))		// NaN fails both
			return false;
		moved = Pt(x + dx, y - dy);
		return true;
	};
	const double tolerance = std::max(0.002, std::min(0.05, 4.0e-5 * std::max(width, height)));
	Paths warped;
	if (!KIDMCPCurveMath::Warp(shape, move, tolerance, kMostKnots, warped, why))
		return kInvalidParameterError;

	Paths now, whole;
	ReadPaths(item, now);
	PathText text;
	const bool parted = WholeOf(script, now, whole, &text);
	if (!parted)
		text = ReadPathText(item);
	// The item's own paths: the box its last plot was fitted into stays the item's, so that a plot that follows goes
	// where the last one went (plotted, warped and plotted again - every picture of an animation - it stands still).
	double keptLeft = 0.0, keptTop = 0.0, keptRight = 0.0, keptBottom = 0.0;
	const bool kept = source == item && RememberedBox(script, parted ? whole : now, keptLeft, keptTop, keptRight, keptBottom);

	{
		const std::string under = WhyNotUnderText(item, warped);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Warp Path", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, warped, why);
	const char* const labels[3] = { kFormulaLabel, kBoxLabel, kWholeLabel };
	for (int i = 0; i < 3 && result == kSuccess; ++i)
		if (!Label(script, labels[i]).empty() && !(kept && labels[i] == kBoxLabel))
			result = SetLabel(data, script, labels[i], "");
	if (result == kSuccess && kept)
		result = RememberBox(data, script, item, keptLeft, keptTop, keptRight, keptBottom);
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	SettleText(item, text, 0.0, 1.0, false);

	ScriptData count;
	count.SetInt32(static_cast<int32>(Knots(warped)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* Taper
*/
ErrorCode KIDMCPFormulaPath::Taper(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;
	std::string formula;
	if (!Text(data, p_KIDMCPPlotFormula, formula))
	{
		why = "give the formula as a string - how wide the line is at each place along the path: \"width = 8*sin(pi*u)\" swells in the middle and ends in two points";
		return kInvalidParameterError;
	}
	std::vector<std::string> names;
	names.push_back("u");
	names.push_back("s");
	names.push_back("len");
	names.push_back("p");
	KIDMCPFormula::Program program;
	if (!program.CompileValues(formula, names, why))
		return kInvalidParameterError;
	if (!program.Gives("width"))
	{
		why = "the formula gives no width - how wide the line is at a place, in the unit a stroke's weight is in, from u (how far along its path the place is, 0 to 1), s (the length up to it) and len (the path's whole length), both in the rulers' units, and p (its path's number) - \"width = 8*sin(pi*u)\" swells in the middle and comes to a point at both ends";
		return kInvalidParameterError;
	}

	UIDRef source = item;
	ScriptData of;
	if (data->ExtractRequestData(p_KIDMCPRoundOf, of) == kSuccess && !of.IsEmpty() && !OtherItem(data, p_KIDMCPRoundOf, item.GetDataBase(), source))
	{
		why = "the line to follow is a page item of this document with a path of its own (left out: the item itself)";
		return kInvalidParameterError;
	}
	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}
	Paths line;
	ReadPaths(source, line);
	double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
	if (Knots(line) == 0 || !Carry(source, item, line) || !KIDMCPCurveMath::Bounds(line, left, top, right, bottom))
	{
		why = "the line to follow has no path";
		return kInvalidParameterError;
	}

	// The formula's lengths: s and len in the rulers' units, as the DOM's own coordinates; width in the unit a stroke's
	// weight is in (strokeWeight's number).
	const double ux = PointsPerUnit(data, script, ScriptData::kXCoordinate), uw = PointsPerUnit(data, script, ScriptData::kLineUnits);
	std::vector<double> lengths(line.size(), 0.0);
	for (size_t p = 0; p < line.size(); ++p)
		lengths[p] = KIDMCPCurveMath::Length(line[p]);
	const KIDMCPCurveMath::Width wide = [&program, &lengths, ux, uw](double u, double s, size_t path, double& width)
	{
		program.Give(0, u);
		program.Give(1, s / ux);
		program.Give(2, lengths[path] / ux);
		program.Give(3, static_cast<double>(path));
		program.Work();
		width = program.Value("width") * uw;
		return std::fabs(width) <= 1.0e6;		// (what is no number fails)
	};
	const double tolerance = std::max(0.002, std::min(0.05, 4.0e-5 * std::max(right - left, bottom - top)));
	Paths outline;
	if (!KIDMCPCurveMath::Taper(line, wide, tolerance, kMostKnots, outline, why))
		return kInvalidParameterError;

	Paths now, whole;
	ReadPaths(item, now);
	PathText text;
	if (!WholeOf(script, now, whole, &text))
		text = ReadPathText(item);

	{
		const std::string under = WhyNotUnderText(item, outline);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Taper Line", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, outline, why);
	const char* const labels[3] = { kFormulaLabel, kBoxLabel, kWholeLabel };
	for (int i = 0; i < 3 && result == kSuccess; ++i)
		if (!Label(script, labels[i]).empty())
			result = SetLabel(data, script, labels[i], "");
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	SettleText(item, text, 0.0, 1.0, false);

	ScriptData count;
	count.SetInt32(static_cast<int32>(Knots(outline)));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* Dots
*/
ErrorCode KIDMCPFormulaPath::Dots(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const size_t kMostDots = 20000;
	UIDRef item;
	if (!ItemOf(script, item, why))
		return kInvalidParameterError;
	ScriptData given;
	ScriptListData list;
	if (data->ExtractRequestData(p_KIDMCPColorsPlaces, given) != kSuccess || given.GetType() != ScriptData::s_list || given.GetList(list) != kSuccess || list.empty())
	{
		why = "give the dots as an array - [[x, y, diameter], ...]: each dot's middle as the rulers give it, and how wide it is";
		return kInvalidParameterError;
	}
	if (list.size() > kMostDots)
	{
		why = std::to_string(list.size()) + " dots: " + std::to_string(kMostDots) + " at the most in one call";
		return kInvalidParameterError;
	}
	const std::string locked = KIDMCPItemSize::WhyLocked(item);
	if (!locked.empty())
	{
		why = "this item's path is not changed: " + locked;
		return kInvalidParameterError;
	}

	// A dot is drawn round on the pasteboard and brought into the item's own coordinates point by point: on an item that
	// is turned or scaled it is round all the same.
	PMPoint zero;
	if (!KIDMCPItemSize::RulersZero(item, zero, why))
		return kFailure;
	InterfacePtr<IGeometry> shape(item, UseDefaultIID());
	const PMMatrix toPasteboard = (shape != nil) ? ::InnerToPasteboardMatrix(shape) : PMMatrix();
	if (shape == nil || !(std::fabs(::ToDouble(toPasteboard.Determinant())) > 1.0e-12))
	{
		why = "this item has no size to draw the dots in";
		return kInvalidParameterError;
	}
	const PMMatrix toInner = toPasteboard.Inverse();
	// (a plain number is in the rulers' unit, worked out once for all the dots; what comes with a unit of its own is asked)
	const double ux = PointsPerUnit(data, script, ScriptData::kXCoordinate), uy = PointsPerUnit(data, script, ScriptData::kYCoordinate);
	const double kKappa = 0.5522847498307936;		// a quarter of a circle as one Bezier: its handles this much of the radius
	Paths dots;
	dots.reserve(list.size());
	for (size_t k = 0; k < list.size(); ++k)
	{
		ScriptListData one;
		if (list[k].GetType() != ScriptData::s_list || list[k].GetList(one) != kSuccess || one.size() != 3)
		{
			why = "dot " + std::to_string(k) + " is not [x, y, diameter]";
			return kInvalidParameterError;
		}
		double v[3] = { 0.0, 0.0, 0.0 };
		for (size_t n = 0; n < 3; ++n)
		{
			if (!Points(one[n], (n == 1) ? uy : ux, (n == 1) ? ScriptData::kYCoordinate : ScriptData::kXCoordinate, data, script, v[n]))
			{
				why = "dot " + std::to_string(k) + " holds what is no number";
				return kInvalidParameterError;
			}
			// (as the other paths of this file take numbers: within a million points - a number far past any pasteboard is not
			//  written into a path)
			if (!(std::fabs(v[n]) <= 1.0e6))
			{
				why = "dot " + std::to_string(k) + " lies, or is wide, over a million points - no place on a pasteboard";
				return kInvalidParameterError;
			}
		}
		const double cx = v[0] + ::ToDouble(zero.X()), cy = v[1] + ::ToDouble(zero.Y()), r = v[2] / 2.0, c = kKappa * r;
		if (!(r > 0.0))
			continue;		// no width: no dot
		// Round the dot from its right, down, left and up (y grows downward): each knot's handle in, itself, its handle out.
		const double round[4][6] =
		{
			{ cx + r, cy - c, cx + r, cy, cx + r, cy + c },
			{ cx + c, cy + r, cx, cy + r, cx - c, cy + r },
			{ cx - r, cy + c, cx - r, cy, cx - r, cy - c },
			{ cx - c, cy - r, cx, cy - r, cx + c, cy - r }
		};
		KIDMCPCurveMath::Path dot;
		dot.closed = true;
		dot.knots.resize(4);
		for (int q = 0; q < 4; ++q)
		{
			PMPoint in(round[q][0], round[q][1]), at(round[q][2], round[q][3]), out(round[q][4], round[q][5]);
			toInner.Transform(&in);
			toInner.Transform(&at);
			toInner.Transform(&out);
			dot.knots[q].in = Pt(::ToDouble(in.X()), ::ToDouble(in.Y()));
			dot.knots[q].at = Pt(::ToDouble(at.X()), ::ToDouble(at.Y()));
			dot.knots[q].out = Pt(::ToDouble(out.X()), ::ToDouble(out.Y()));
		}
		dots.push_back(dot);
	}
	if (dots.empty())
	{
		why = "no dot has a width: [x, y, diameter], the diameter over 0";
		return kInvalidParameterError;
	}

	Paths now, whole;
	ReadPaths(item, now);
	PathText text;
	if (!WholeOf(script, now, whole, &text))
		text = ReadPathText(item);
	{
		const std::string under = WhyNotUnderText(item, dots);
		if (!under.empty())
		{
			why = under;
			return kInvalidParameterError;
		}
	}
	IAbortableCmdSeq* const sequence = Begin("Dots", why);
	if (sequence == nil)
		return kFailure;
	ErrorCode result = WritePaths(item, dots, why);
	const char* const labels[3] = { kFormulaLabel, kBoxLabel, kWholeLabel };
	for (int i = 0; i < 3 && result == kSuccess; ++i)
		if (!Label(script, labels[i]).empty())
			result = SetLabel(data, script, labels[i], "");
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);
	SettleText(item, text, 0.0, 1.0, false);

	ScriptData count;
	count.SetInt32(static_cast<int32>(dots.size()));
	data->AppendReturnData(script, methodID, count);
	return kSuccess;
}


/* PointsPerUnit
*/
double KIDMCPFormulaPath::PointsPerUnit(IScriptRequestData* data, IScript* script, int unitType)
{
	ScriptData one;
	one.SetPMReal(PMReal(1.0));
	PMReal points = 1.0;
	if (data == nil || one.GetUnit(&points, static_cast<ScriptData::UnitType>(unitType), script, data->GetRequestContext()) != kSuccess)
		return 1.0;
	const double value = ::ToDouble(points);
	return (std::isfinite(value) && value > 0.0) ? value : 1.0;
}


/* Points
*/
bool KIDMCPFormulaPath::Points(const ScriptData& value, double perUnit, int unitType, IScriptRequestData* data, IScript* script, double& points)
{
	PMReal length = 0;
	bool read = false;
	const ScriptData::ScriptDataType type = value.GetType();
	if (type == ScriptData::s_double || type == ScriptData::s_longint || type == ScriptData::s_shortint || type == ScriptData::s_longlongint)
	{
		read = (value.GetPMReal(&length) == kSuccess);
		length = length * PMReal(perUnit);
	}
	else
		read = (data != nil && value.GetUnit(&length, static_cast<ScriptData::UnitType>(unitType), script, data->GetRequestContext()) == kSuccess);
	points = ::ToDouble(length);
	return read && std::isfinite(points);
}


/* WorkOut
*/
ErrorCode KIDMCPFormulaPath::WorkOut(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	std::string formula;
	if (!Text(data, p_KIDMCPPlotFormula, formula))
	{
		why = "give the formula as a string - \"x = 100 + 50*cos(2*pi*u); y = 200 + 50*sin(2*pi*u); turn = 360*u\"";
		return kInvalidParameterError;
	}
	int32 count = 1;
	ScriptData given;
	if (data->ExtractRequestData(p_KIDMCPAlongCount, given) == kSuccess && !given.IsEmpty()
		&& (given.GetInt32(&count) != kSuccess || count < 1 || count > kMostRows))
	{
		why = "count is how many times the formula is worked out - a whole number, 1 to " + std::to_string(kMostRows) + " (1 when left out; a longer table is worked out a part at a time)";
		return kInvalidParameterError;
	}
	std::vector<std::string> names;
	names.push_back("i");
	names.push_back("n");
	names.push_back("u");
	KIDMCPFormula::Program program;
	if (!program.CompileValues(formula, names, why))
		return kInvalidParameterError;

	const std::vector<std::string> gives = program.Names();
	ScriptListData all, head;
	for (size_t k = 0; k < gives.size(); ++k)
	{
		PMString name(gives[k].c_str());
		name.SetTranslatable(kFalse);
		ScriptData one;
		one.SetPMString(name);
		head.push_back(one);
	}
	all.push_back(ScriptData(head));
	for (int32 i = 0; i < count; ++i)
	{
		program.Give(0, static_cast<double>(i));
		program.Give(1, static_cast<double>(count));
		program.Give(2, (count > 1) ? static_cast<double>(i) / static_cast<double>(count - 1) : 0.0);
		program.Work();
		ScriptListData row;
		for (size_t k = 0; k < gives.size(); ++k)
		{
			const double value = program.Value(gives[k]);
			if (!std::isfinite(value))
			{
				why = gives[k] + " is not a number at i = " + std::to_string(i) + ": a division by 0, a square root of a negative?";
				return kInvalidParameterError;
			}
			ScriptData one;
			one.SetPMReal(PMReal(value));
			row.push_back(one);
		}
		all.push_back(ScriptData(row));
	}
	data->AppendReturnData(script, methodID, ScriptData(all));
	return kSuccess;
}


/* ShowNow
*/
ErrorCode KIDMCPFormulaPath::ShowNow(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	double milliseconds = 0.0;
	ScriptData given;
	if (data->ExtractRequestData(p_KIDMCPShowMilliseconds, given) == kSuccess && !given.IsEmpty())
	{
		PMReal value = 0;
		if (given.GetPMReal(&value) != kSuccess || !(::ToDouble(value) >= 0.0 && ::ToDouble(value) <= 10000.0))		// "inside": NaN is refused too
		{
			why = "milliseconds is how long a frame lasts - 0 to 10000 (40 is 25 frames a second); left out, the window is drawn at once";
			return kInvalidParameterError;
		}
		milliseconds = ::ToDouble(value);
	}

	InterfacePtr<IKIDMCPUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	IDataBase* db = nil;
	UID spread = kInvalidUID;
	std::string name, none;
	if (ui == nil || !ui->FrontLayoutView(db, spread, name, none))
	{
		why = "there is no layout window in front to draw";
		return kFailure;
	}

	// The frame before this one stays up for its time: the wait comes first, the drawing after it.
	double waited = 0.0;
	const double now = Clock();
	if (gLastShown != 0.0 && milliseconds > 0.0 && now - gLastShown < milliseconds)
	{
		waited = milliseconds - (now - gLastShown);
		Wait(waited);
	}
	// THE CLOCK IS READ BEFORE THE DRAWING, NOT AFTER IT: a frame's time runs from when its drawing began, so the drawing's
	//  own time is inside the frame and not added to it (measured 2026-11-12, read after: 25 frames of 40 ms took 1.8 s).
	gLastShown = Clock();

	// Composed, then drawn: a change only marks the text for composing and the window for drawing, and neither is done before
	// a script ends.
	if (db != nil)
	{
		InterfacePtr<IGlobalRecompose> recompose(db, db->GetRootUID(), UseDefaultIID());
		if (recompose != nil)
			recompose->ForceRecompositionToComplete();
	}
	ui->RedrawFrontView();
	// A recording that is going (x.kesRecordWebP) takes what it records as it stands at this moment - a frame, shown for
	// this frame's time.
	KIDMCPImageExport::RecordFrame(milliseconds);

	ScriptData out;
	out.SetInt32(static_cast<int32>(waited + 0.5));
	data->AppendReturnData(script, methodID, out);
	return kSuccess;
}

void KIDMCPFormulaPath::ReadItemPaths(const UIDRef& item, KIDMCPCurveMath::Paths& out)
{
	ReadPaths(item, out);
}

ErrorCode KIDMCPFormulaPath::WriteItemPaths(const UIDRef& item, const KIDMCPCurveMath::Paths& paths, std::string& why)
{
	return WritePaths(item, paths, why);
}

PMPathPoint KIDMCPFormulaPath::PointOf(const KIDMCPCurveMath::Knot& knot)
{
	return PMPathPoint(KindOf(knot), PMPoint(knot.in.x, knot.in.y), PMPoint(knot.at.x, knot.at.y), PMPoint(knot.out.x, knot.out.y));
}

// End, KIDMCPFormulaPath.cpp.
