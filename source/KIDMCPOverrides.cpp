//========================================================================================
//
//  KIDMCPOverrides.cpp - text / story .kesOverrides: see KIDMCPOverrides.h for what is read and why.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "AttributeBossList.h"
#include "DataWrapper.h"
#include "ErrorUtils.h"					// PMSetGlobalErrorCode - a property refused leaves nothing behind
#include "IAttributeStrand.h"
#include "IScript.h"
#include "IScriptCellRef.h"				// the table and the cells a Table or a Cell scripting object stands for
#include "IScriptEngine.h"
#include "IScriptRequestData.h"
#include "IScriptRequestHandler.h"
#include "IScriptUtils.h"
#include "ITableAttrAccessor.h"			// QueryTableOverrides / QueryRowOverrides / QueryCellOverrides / GetElementStroke*
#include "ITableAttributes.h"
#include "ITableModel.h"
#include "ITableUtils.h"				// CreateCellScriptObject / CreateRowScriptObject / CreateColumnScriptObject
#include "ITextModel.h"
#include "ITextScriptUtils.h"
#include "PersistUtils.h"				// ::GetClass
#include "RangeData.h"
#include "RequestContext.h"
#include "ScriptData.h"
#include "ScriptInfo.h"
#include "ScriptingDefs.h"				// c_Text, p_TopEdgeStrokeWeight...
#include "TablesID.h"					// kScriptTableRefBoss / kScriptCellRefBoss
#include "TableTypes.h"					// Tables::ECellEdge
#include "TextID.h"						// kCharAttrStrandBoss / kParaAttrStrandBoss / IID_IATTRIBUTESTRAND
#include "Utils.h"

#include "KIDMCPOverrides.h"
#include "KIDMCPScriptText.h"		// StoryAndRange - the story and the range a script object stands for
#include "KIDMCPScriptingDefs.h"

#include <algorithm>
#include <set>
#include <vector>

namespace
{
	/** One strand's local overrides at a position - their attributes' classes added to `out` - and how far its run goes from there. */
	int32 OverridesAt(ITextModel* model, ClassID strandClass, TextIndex at, std::vector<ClassID>& out)
	{
		InterfacePtr<IAttributeStrand> strand(static_cast<IAttributeStrand*>(model->QueryStrand(strandClass, IID_IATTRIBUTESTRAND)));
		if (strand == nil)
			return 0;
		int32 count = 0;
		TextIndex begin = 0;
		DataWrapper<AttributeBossList> list = strand->GetLocalOverrides(at, &count, &begin);
		const AttributeBossList* const attributes = list.get();
		for (int32 i = 0; attributes != nil && i < attributes->CountBosses(); ++i)
			out.push_back(attributes->GetClassN(i));
		return count;
	}

	/** One property of the object, read as the script reads it (KIDMCPCaret's ReadDom - the request does not outlive this read).
		A property refused leaves no global error behind. */
	bool ReadDom(IScriptRequestData* data, IScript* script, const ScriptID& id, ScriptData& out)
	{
		InterfacePtr<IScriptEngine> engine(data->GetRequestContext().QueryScriptEngine());
		Utils<IScriptUtils> utils;
		InterfacePtr<IScriptRequestHandler> handler(utils.Exists() ? utils->QueryScriptRequestHandler(data->GetRequestContext()) : nil);
		InterfacePtr<IScriptRequestData> request(engine != nil ? engine->CreateScriptRequestData() : nil);
		if (handler == nil || request == nil)
			return false;
		request->SetRequestContext(data->GetRequestContext());
		if (handler->DoGetProperty(script, id, request) != kSuccess || request->GetNumReturnData(script) == 0
			|| request->GetNthReturnData(script, 0).GetErrorCode() != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			return false;
		}
		out = request->GetNthReturnData(script, 0).GetReturnValue();
		return true;
	}

	/** [object, {property: value, ...}] added to `list` when the object has any of the properties: those the DOM declares as reading
		one of `classes` (FindProperties), then the ids in `more`, each read as a script reads it. */
	void AddEntry(IScriptRequestData* data, IScript* object, const std::vector<ClassID>& classes, const std::vector<ScriptID>& more,
				  ScriptListData& list)
	{
		const ScriptInfo::ObjectScriptElement* const element = (object != nil) ? object->GetObjectInfo(data->GetRequestContext()) : nil;
		if (element == nil)
			return;
		ScriptRecordData record;
		std::set<int32> taken;
		for (size_t c = 0; c < classes.size(); ++c)
			for (ScriptInfo::PropertyProviderIterator it = element->FindProperties(classes[c]); it.current() != it.end(); ++it)
			{
				const ScriptID id = it->Element()->GetScriptID();
				if (!taken.insert(id.Get()).second)
					continue;
				ScriptData value;
				if (ReadDom(data, object, id, value))
					record.push_back(ScriptIDValuePair(id, value));
			}
		for (size_t m = 0; m < more.size(); ++m)
		{
			if (!taken.insert(more[m].Get()).second)
				continue;
			ScriptData value;
			if (ReadDom(data, object, more[m], value))
				record.push_back(ScriptIDValuePair(more[m], value));
		}
		if (record.empty())
			return;
		ScriptListData pair;
		pair.push_back(ScriptData(object));
		pair.push_back(ScriptData(record));
		list.push_back(ScriptData(pair));
	}

	void AddClasses(const AttributeBossList* attributes, std::vector<ClassID>& out)
	{
		for (int32 i = 0; attributes != nil && i < attributes->CountBosses(); ++i)
			out.push_back(attributes->GetClassN(i));
	}

	/** The edge strokes of the cell at `at` that are its own (GetElementStroke*'s isOverride), by the DOM's names. Asked apart from
		the cell's attribute list: a stroke between two cells is one edge of both, and ITableAttrAccessor keeps edge stroke overrides
		in runs of their own (IterateCellStrokeOverrides). */
	void AddEdgeStrokes(const ITableAttrAccessor* attrs, const GridAddress& at, std::vector<ScriptID>& out)
	{
		struct Edge
		{
			Tables::ECellEdge	fEdge;
			int32				fWeight, fType, fColor, fTint, fOverprint, fGapColor, fGapTint, fGapOverprint;
		};
		static const Edge kEdges[] =
		{
			{ Tables::eTop, p_TopEdgeStrokeWeight, p_TopEdgeStrokeType, p_TopEdgeStrokeColor, p_TopEdgeStrokeTint, p_TopEdgeStrokeOverprint,
			  p_TopEdgeStrokeGapColor, p_TopEdgeStrokeGapTint, p_TopEdgeStrokeGapOverprint },
			{ Tables::eLeft, p_LeftEdgeStrokeWeight, p_LeftEdgeStrokeType, p_LeftEdgeStrokeColor, p_LeftEdgeStrokeTint, p_LeftEdgeStrokeOverprint,
			  p_LeftEdgeStrokeGapColor, p_LeftEdgeStrokeGapTint, p_LeftEdgeStrokeGapOverprint },
			{ Tables::eBottom, p_BottomEdgeStrokeWeight, p_BottomEdgeStrokeType, p_BottomEdgeStrokeColor, p_BottomEdgeStrokeTint,
			  p_BottomEdgeStrokeOverprint, p_BottomEdgeStrokeGapColor, p_BottomEdgeStrokeGapTint, p_BottomEdgeStrokeGapOverprint },
			{ Tables::eRight, p_RightEdgeStrokeWeight, p_RightEdgeStrokeType, p_RightEdgeStrokeColor, p_RightEdgeStrokeTint,
			  p_RightEdgeStrokeOverprint, p_RightEdgeStrokeGapColor, p_RightEdgeStrokeGapTint, p_RightEdgeStrokeGapOverprint },
		};
		for (size_t e = 0; e < sizeof(kEdges) / sizeof(kEdges[0]); ++e)
		{
			const Edge& edge = kEdges[e];
			bool16 own = kFalse;
			attrs->GetElementStrokeWeight(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fWeight));
			own = kFalse;
			attrs->GetElementStrokeType(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fType));
			own = kFalse;
			attrs->GetElementStrokeColor(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fColor));
			own = kFalse;
			attrs->GetElementStrokeTint(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fTint));
			own = kFalse;
			attrs->GetElementStrokeOverprint(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fOverprint));
			own = kFalse;
			attrs->GetElementStrokeGapColor(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fGapColor));
			own = kFalse;
			attrs->GetElementStrokeGapTint(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fGapTint));
			own = kFalse;
			attrs->GetElementStrokeGapOverprint(at, edge.fEdge, &own);
			if (own)
				out.push_back(ScriptID(edge.fGapOverprint));
		}
	}

	/** A TABLE'S OR A CELL'S OWN SETTINGS (2026-12-21, the third benchmark: asked to make two tables look the same, an AI applied one
		table style to both, read paragraph.kesOverrides to check, and said no override remained - the second table's body cells kept a
		top edge stroke of 1 pt against the style's 0.5; nothing it had reads a cell's settings against its styles but comparing every
		property by hand). What the Table Styles and Cell Styles panels mark with a "+": the table's own attributes, each row's and
		column's, and each cell's, as ITableAttrAccessor keeps them apart from the styles. A Cell object asks of its cells only. */
	ErrorCode GetOfTable(IScriptRequestData* data, IScript* script, std::string& why)
	{
		const ClassID kind = ::GetClass(script);
		InterfacePtr<IScriptCellRef> ref(script, UseDefaultIID());
		InterfacePtr<ITableModel> table(ref != nil ? ref->QueryModel() : nil);
		InterfacePtr<ITableAttrAccessor> attrs(table, UseDefaultIID());
		Utils<ITableUtils> tableUtils;
		if (table == nil || attrs == nil || !tableUtils.Exists())
		{
			why = "kesOverrides could not reach this table";
			return kFailure;
		}
		const RequestContext& context = data->GetRequestContext();
		const int32 rows = table->GetTotalRows().count, cols = table->GetTotalCols().count;
		ScriptListData list;
		GridArea area(0, 0, rows, cols);
		if (kind == kScriptTableRefBoss)
		{
			std::vector<ClassID> classes;
			{
				InterfacePtr<const ITableAttributes> own(attrs->QueryTableOverrides());
				for (int32 i = 0; own != nil && i < own->CountBosses(); ++i)
					classes.push_back(own->GetClassN(i));
			}
			AddEntry(data, script, classes, std::vector<ScriptID>(), list);
			for (int32 r = 0; r < rows; )
			{
				int32 run = 1;
				const DataWrapper<AttributeBossList> own = attrs->QueryRowOverrides(r, &run);
				std::vector<ClassID> rowClasses;
				AddClasses(own.get(), rowClasses);
				run = std::max<int32>(run, 1);
				for (int32 k = r; !rowClasses.empty() && k < r + run && k < rows; ++k)
				{
					ScriptList made;
					if (tableUtils->CreateRowScriptObject(context, k, table, &made, script) == kSuccess && !made.empty())
						AddEntry(data, made.back(), rowClasses, std::vector<ScriptID>(), list);
				}
				r += run;
			}
			for (int32 c = 0; c < cols; )
			{
				int32 run = 1;
				const DataWrapper<AttributeBossList> own = attrs->QueryColOverrides(c, &run);
				std::vector<ClassID> colClasses;
				AddClasses(own.get(), colClasses);
				run = std::max<int32>(run, 1);
				for (int32 k = c; !colClasses.empty() && k < c + run && k < cols; ++k)
				{
					ScriptList made;
					if (tableUtils->CreateColumnScriptObject(context, k, table, &made, script) == kSuccess && !made.empty())
						AddEntry(data, made.back(), colClasses, std::vector<ScriptID>(), list);
				}
				c += run;
			}
		}
		else if (ref->GetRange(area) != kSuccess || area.IsEmpty())
		{
			why = "kesOverrides could not tell which cells this Cell object stands for";
			return kFailure;
		}
		// Cell by cell: a merged cell once, at its anchor.
		for (ITableModel::const_iterator it(table->begin(area)), end(table->end(area)); it != end; ++it)
		{
			const GridAddress at = *it;
			if (!table->IsAnchor(at))
				continue;
			std::vector<ClassID> classes;
			{
				const DataWrapper<AttributeBossList> own = attrs->QueryCellOverrides(at);
				AddClasses(own.get(), classes);
			}
			std::vector<ScriptID> strokes;
			AddEdgeStrokes(attrs, at, strokes);
			if (classes.empty() && strokes.empty())
				continue;
			ScriptList made;
			if (tableUtils->CreateCellScriptObject(context, table->GetCellArea(at), table, &made) == kSuccess && !made.empty())
				AddEntry(data, made.back(), classes, strokes, list);
		}
		data->AppendReturnData(script, ScriptID(p_KIDMCPOverrides), ScriptData(list));
		return kSuccess;
	}
}	// anonymous namespace


ErrorCode KIDMCPOverrides::Get(IScriptRequestData* data, IScript* script, std::string& why)
{
	{
		const ClassID kind = (script != nil) ? ::GetClass(script) : kInvalidClass;
		if (kind == kScriptTableRefBoss || kind == kScriptCellRefBoss)
			return GetOfTable(data, script, why);
	}
	InterfacePtr<ITextModel> model;
	int32 from = 0, to = 0;
	Utils<ITextScriptUtils> textScripts;
	if (!KIDMCPScriptText::StoryAndRange(script, model, from, to) || !textScripts.Exists())
	{
		why = "kesOverrides is read of a story or of text (a paragraph, a word, a character, app.selection[0])";
		return kFailure;
	}
	const int32 total = model->TotalLength();
	from = std::max<int32>(from, 0);
	// NOT THE STORY'S OWN END (2026-11-10, a sample's check: a story with overrides on its first and its last word read the first
	//  only): every text model ends in a paragraph mark nobody typed, which the DOM never shows, and the last run of each strand runs
	//  on into it - a text object made of a range that holds it reads no property, and the run went with it. A story's range, and
	//  a text's that reaches the end, stop before it.
	// EVERY THREAD'S END (2026-12-19, a story with a table read whole gave texts that were "no longer there"): a cell's and a
	//  footnote's text stand after the body in the model, each ending in such a mark, and the body's is then not the model's last.
	//  A run stops before the mark of the thread it is in, and the next begins after it.
	to = std::min<int32>(to, total - 1);
	ScriptListData list;
	// Run by run: where either strand's run ends, the next begins.
	for (TextIndex at = from; at < to;)
	{
		const TextIndex threadEnd = KIDMCPScriptText::ThreadTextEnd(model, at);
		if (at >= threadEnd)
		{
			++at;
			continue;
		}
		std::vector<ClassID> classes;
		const int32 characterRun = OverridesAt(model, kCharAttrStrandBoss, at, classes);
		const int32 paragraphRun = OverridesAt(model, kParaAttrStrandBoss, at, classes);
		int32 step = std::min<int32>(to, threadEnd) - at;
		if (characterRun > 0)
			step = std::min(step, characterRun);
		if (paragraphRun > 0)
			step = std::min(step, paragraphRun);
		const TextIndex end = at + std::max<int32>(step, 1);
		if (!classes.empty())
		{
			InterfacePtr<IScript> text(textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(at, end), ScriptID(c_Text)));
			const ScriptInfo::ObjectScriptElement* const element = (text != nil) ? text->GetObjectInfo(data->GetRequestContext()) : nil;
			ScriptRecordData record;
			std::set<int32> taken;
			for (size_t c = 0; element != nil && c < classes.size(); ++c)
			{
				// The DOM's own map: the properties declared as reading this attribute (FindProperties, the .fr definitions' last ClassID).
				for (ScriptInfo::PropertyProviderIterator it = element->FindProperties(classes[c]); it.current() != it.end(); ++it)
				{
					const ScriptID id = it->Element()->GetScriptID();
					if (!taken.insert(id.Get()).second)
						continue;
					ScriptData value;
					if (ReadDom(data, text, id, value))
						record.push_back(ScriptIDValuePair(id, value));
				}
			}
			if (!record.empty())
			{
				ScriptListData pair;
				pair.push_back(ScriptData(text));
				pair.push_back(ScriptData(record));
				list.push_back(ScriptData(pair));
			}
		}
		at = end;
	}
	data->AppendReturnData(script, ScriptID(p_KIDMCPOverrides), ScriptData(list));
	return kSuccess;
}

// End, KIDMCPOverrides.cpp.
