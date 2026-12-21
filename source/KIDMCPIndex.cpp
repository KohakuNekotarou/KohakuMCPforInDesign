//========================================================================================
//
//  KIDMCPIndex.cpp
//
//  See KIDMCPIndex.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KIDMCPIndex.h"
#include "KIDMCPIndexSchema.h"
#include "KIDMCPIndexNotes.h"		// the notes table - read in C++, the DOM leaving notes out (2026-12-02)
#include "KIDMCPSqlite.h"
#include "KIDMCPCmdWatch.h"			// Generation - what a command in a document moves
#include "KIDMCPHistorySeal.h"		// the undo history's seal - what an undo or a redo moves
#include "KIDMCPPythonLang.h"		// Folder - where the carried CPython, and its sqlite3.dll, is
#include "KIDMCPValuesTool.h"		// ComposeWhatEditsLeftDamaged

// Interface includes:
#include "IDataBase.h"
#include "IDocument.h"
#include "IDocumentFontUsage.h"		// the fonts table as Find Font has it (2026-12-18)
#include "IScript.h"
#include "IScriptEngine.h"
#include "IScriptInfoManager.h"		// a collection's plural name, an enumerator's name
#include "IScriptManager.h"
#include "IScriptProvider.h"			// a provider asked for all it holds, at once
#include "IScriptRequestData.h"
#include "IScriptRequestHandler.h"
#include "IScriptUtils.h"

// General includes:
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "IDFile.h"
#include "IDThreadingPrimitives.h"	// IsMainThreadDomain
#include "JavaScriptID.h"			// kJavaScriptMgrBoss
#include "PersistUtils.h"
#include "PMString.h"
#include "ScriptData.h"
#include "ScriptInfo.h"
#include "ScriptInfoDefs.h"
#include "ScriptReturnData.h"
#include "ScriptingDefs.h"			// p_Properties, en_Nothing
#include "ScriptingID.h"
#include "Utils.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <unordered_map>

namespace
{

typedef std::chrono::steady_clock		Clock;
typedef KIDMCPSqlite::Value				KValue;
typedef KIDMCPIndexSchema::Table		SchemaTable;
typedef KIDMCPIndexSchema::Column		SchemaColumn;
typedef KIDMCPIndexSchema::Step			SchemaStep;

const int		kStatementSeconds = 10;		///< a statement's own run
const int		kReadSeconds = 60;			///< a table's read: on the main thread, with a person looking at a window that does not answer
const size_t	kCheckedCells = 12;
const size_t	kCheckedParents = 5;

std::string U8(PMString s)
{
	s.SetTranslatable(kFalse);
	return s.GetUTF8String();
}

long long MsSince(const Clock::time_point& began)
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count();
}

std::string Lower(const std::string& s)
{
	std::string out(s);
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

std::string Num(double v)
{
	char buf[64];
	std::snprintf(buf, sizeof(buf), "%.6f", v);
	std::string s(buf);
	while (!s.empty() && s[s.size() - 1] == '0')
		s.erase(s.size() - 1);
	if (!s.empty() && s[s.size() - 1] == '.')
		s.erase(s.size() - 1);
	return (s == "-0") ? std::string("0") : s;
}

/** A value as a line shows it. */
std::string Shown(const KValue& v)
{
	switch (v.fKind)
	{
		case KValue::kInt:	return std::to_string(static_cast<long long>(v.fInt));
		case KValue::kReal:	return Num(v.fReal);
		case KValue::kText:	return v.fText;
		default:			return "null";
	}
}

/** Two values the same: reals within a relative 1e-9 - an infinity only itself, and NaN NaN (an item's bounds read both, the
	DOM's and the table's, when its points are past any number). */
bool Same(const KValue& a, const KValue& b)
{
	if (a.fKind != b.fKind)
		return false;
	switch (a.fKind)
	{
		case KValue::kInt:	return a.fInt == b.fInt;
		case KValue::kReal:
			if (!std::isfinite(a.fReal) || !std::isfinite(b.fReal))
				return a.fReal == b.fReal || (std::isnan(a.fReal) && std::isnan(b.fReal));
			return std::fabs(a.fReal - b.fReal) <= 1e-9 * (std::max)(1.0, (std::max)(std::fabs(a.fReal), std::fabs(b.fReal)));
		case KValue::kText:	return a.fText == b.fText;
		default:			return true;
	}
}

/** WHAT OPENS ANOTHER DOCUMENT WHEN IT IS READ (KIDMCPAllValues' list, measured 2026-11-07): never read. */
bool Refused(const std::string& cls, const std::string& name)
{
	return (name == "destination" && (cls == "Hyperlink" || cls == "Bookmark"))
		|| ((name == "anchorItem" || name == "anchorName") && cls == "GotoAnchorBehavior");
}

/** The document's seal: what a command or an undo in it moves (KIDMCPValuesTool's StillTrue). */
struct DocSeal
{
	uint64						fGeneration = 0;
	KIDMCPHistorySeal::Seal		fHistory;
	bool						fTaken = false;
};

DocSeal SealNow(IDocument* doc)
{
	DocSeal s;
	s.fGeneration = KIDMCPCmdWatch::Generation(::GetDataBase(doc));
	s.fHistory = KIDMCPHistorySeal::Read(doc);
	s.fTaken = true;
	return s;
}

bool StillTrue(const DocSeal& s, IDocument* doc)
{
	return s.fTaken && s.fGeneration == KIDMCPCmdWatch::Generation(::GetDataBase(doc)) && KIDMCPHistorySeal::Unchanged(s.fHistory, doc);
}


// ---- the reader: the DOM through its providers, the way KIDMCPAllValues reads (that file says why each step is so)

class IndexReader
{
public:
	IndexReader() {}

	~IndexReader()
	{
		// (What was made of the providers goes first, and the count last: that is what lets go of the cache, while the document stands.)
		fRefCache.clear();
		fScratch.clear();
		fPlans[0].clear();
		fPlans[1].clear();
		fOne.reset(nil);
		fCollection.reset(nil);
		if (fCounted && fEngine != nil)
			fEngine->DecrementActiveScriptCount();
	}

	/** @param seconds IN how long a table's read may run (kReadSeconds; the ear's own is shorter - KIDMCPIndex::TableRows). */
	bool Open(std::string& why, int seconds = kReadSeconds)
	{
		fSeconds = seconds;
		Utils<IScriptUtils> utils;
		if (!utils.Exists())
		{
			why = "the scripting DOM cannot be reached (no IScriptUtils)";
			return false;
		}
		InterfacePtr<IScriptManager> manager(utils->QueryScriptManager(kJavaScriptMgrBoss));
		if (manager == nil)
		{
			why = "the scripting DOM cannot be reached (no ExtendScript manager)";
			return false;
		}
		fEngine.reset(manager->QueryDefaultEngine());
		if (fEngine == nil)
		{
			why = "the scripting DOM cannot be reached (no ExtendScript engine)";
			return false;
		}
		// THE ENGINE IS TOLD A SCRIPT IS RUNNING FOR AS LONG AS THIS READS (KIDMCPAllValues' Open: a provider's cache left
		//  pointing into a document ended InDesign when the next script let it go).
		fEngine->IncrementActiveScriptCount();
		fCounted = true;
		fContext = fEngine->GetRequestContext();
		fHandler.reset(utils->QueryScriptRequestHandler(fContext));
		fInfo.reset(utils->QueryScriptInfoManager(fContext));
		fOne.reset(fEngine->CreateScriptRequestData());
		fCollection.reset(fEngine->CreateScriptRequestData());
		if (fHandler == nil || fInfo == nil || fOne == nil || fCollection == nil)
		{
			why = "the scripting DOM cannot be reached (no request handler)";
			return false;
		}
		fCollection->SetErrorPolicy(kIgnoreErrors);
		fDeadline = Clock::now() + std::chrono::seconds(fSeconds);
		return true;
	}

	/** One table: its objects, each column of each, and the check against the handler's way. */
	bool ReadTable(IScript* document, const SchemaTable& t, bool tamper, std::vector<std::vector<KValue> >& rows, size_t& checked,
				   std::string& disagrees, bool& planted, bool& caught, std::string& why)
	{
		// A ROW IS ASKED ITS COLUMNS' FIRST STEPS, AN OBJECT A PATH REACHES ONLY THE LATER ONES. One set for both asked every
		//  object every name of the table it has: a run's font (no UID, so asked again for every run) was asked `index` for
		//  start=index - its place among the application's fonts - and the runs table took 65 ms a row (2026-11-17: 200 runs
		//  13.0 s; start=index with the font alone 14.3 s, the font with any other column 0.05 s).
		fWantedRow.clear();
		fWantedRef.clear();
		for (size_t c = 0; c < t.fColumns.size(); ++c)
			for (size_t s = 0; s < t.fColumns[c].fSteps.size(); ++s)
				(s == 0 ? fWantedRow : fWantedRef).insert(t.fColumns[c].fSteps[s].fName);
		fPlans[0].clear();		// (a plan's requests are made for what this table wants)
		fPlans[1].clear();
		fRefCache.clear();
		std::vector<Row> objects;
		std::vector<ScriptList> keep;
		if (!Objects(document, t.fObjectSteps, objects, keep, why))
			return false;
		rows.clear();
		rows.reserve(objects.size());
		Props props;
		for (size_t r = 0; r < objects.size(); ++r)
		{
			if (Clock::now() > fDeadline)
			{
				why = "reading the table " + t.fName + " took longer than " + std::to_string(fSeconds) + " s and was stopped (" + std::to_string(r) + " of "
					+ std::to_string(objects.size()) + " rows): nothing answered from it";
				return false;
			}
			FastProps(objects[r].fObject, props);
			std::vector<KValue> row;
			row.reserve(t.fColumns.size());
			for (size_t c = 0; c < t.fColumns.size(); ++c)
				row.push_back(Eval(objects[r].fObject, &props, t.fColumns[c], objects[r].fPosition, false));
			rows.push_back(row);
		}
		Check(t, objects, rows, tamper, checked, disagrees, planted, caught);
		return true;
	}

private:
	typedef std::unordered_map<std::string, ScriptData> Props;

	struct Row
	{
		IScript*	fObject = nil;		///< kept alive by the read's lists
		IScript*	fParent = nil;
		int32		fPosition = 0;
	};
	struct Group
	{
		InterfacePtr<IScriptProvider>		fProvider;
		InterfacePtr<IScriptRequestData>	fData;
		std::vector<ScriptID>				fIds;
	};
	struct ChildPlan
	{
		const ScriptInfo::ObjectScriptElement*	fElement = nil;
		ScriptID								fId;
		InterfacePtr<IScriptProvider>			fProvider;
	};
	struct Plan
	{
		std::string											fClass;
		std::unordered_map<std::string, ScriptID>			fByName;	///< every property of the class
		std::unordered_map<uint32, std::string>				fNameOf;	///< the wanted ones, by ID
		std::unordered_map<std::string, std::unique_ptr<ChildPlan> >	fChildren;	///< by the collection's plural name
		std::vector<std::unique_ptr<Group> >				fGroups;	///< the wanted ones, by the provider that answers them
		std::vector<std::string>							fByHandler;	///< the wanted ones no group answers
	};

	/** The plan of an object's class. @param reached IN true for an object a path reached (asked the later steps' names),
		false for a row (asked the first steps'): their requests differ, their names and collections do not. */
	Plan* PlanOf(IScript* script, bool reached = false)
	{
		if (script == nil)
			return nil;
		const ScriptInfo::ObjectScriptElement* const element = script->GetObjectInfo(fContext);
		if (element == nil)
			return nil;
		const std::set<std::string>& wanted = reached ? fWantedRef : fWantedRow;
		std::unique_ptr<Plan>& slot = fPlans[reached ? 1 : 0][element];
		if (slot)
			return slot.get();
		slot.reset(new Plan);
		Plan& plan = *slot;
		// (Through its base: ObjectScriptElement hides the context's form - KIDMCPAllValues' ObjectName.)
		plan.fClass = U8(static_cast<const ScriptInfo::BaseScriptInfo*>(element)->GetFormattedName(fContext, kObjectElement));
		const ScriptInfo::PropertyProviderPacket* const all = element->FindProperty(ScriptID(p_Properties));
		std::map<uint32, Group*> byProvider;
		for (ScriptInfo::PropertyProviderIterator it = element->Properties(); it.current() != it.end(); ++it)
		{
			const ScriptInfo::PropertyScriptElement* const property = it->Element();
			if (property == nil)
				continue;
			const std::string name = U8(property->GetFormattedName(fContext, kPropertyElement));
			if (plan.fByName.find(name) != plan.fByName.end())
				continue;		// a base class's, that this class answers its own way
			const ScriptID id = property->GetScriptID();
			plan.fByName[name] = id;
			if (wanted.find(name) == wanted.end() || Refused(plan.fClass, name))
				continue;
			plan.fNameOf[id.Get()] = name;
			// THE PROVIDER THAT ANSWERS IT ON THIS CLASS: the one the handler would find.
			const ScriptInfo::PropertyProviderPacket* const packet = element->FindProperty(id);
			if (packet == nil)
			{
				plan.fByHandler.push_back(name);
				continue;
			}
			Group*& group = byProvider[packet->GetProvider().Get()];
			if (group == nil)
			{
				std::unique_ptr<Group> made(new Group);
				made->fProvider.reset(packet->QueryScriptProvider());
				made->fData.reset(fEngine->CreateScriptRequestData());
				if (made->fProvider == nil || made->fData == nil)
				{
					plan.fByHandler.push_back(name);
					continue;
				}
				made->fData->SetTargetInfo(element);
				made->fData->SetPropertyGet((all != nil) ? all->Element() : property);
				made->fData->SetErrorPolicy(kIgnoreErrors);		// OR IT STOPS AT THE FIRST PROPERTY THAT DOES NOT APPLY
				group = made.get();
				plan.fGroups.push_back(std::move(made));
			}
			group->fIds.push_back(id);
		}
		for (size_t g = 0; g < plan.fGroups.size(); ++g)
		{
			ScriptRecordData wanted;
			for (size_t i = 0; i < plan.fGroups[g]->fIds.size(); ++i)
				wanted.push_back(ScriptIDValuePair(plan.fGroups[g]->fIds[i], ScriptData()));
			plan.fGroups[g]->fData->InsertRequestData(wanted);
		}
		for (ScriptInfo::ChildProviderIterator it = element->Children(); it.current() != it.end(); ++it)
		{
			const ScriptInfo::ObjectScriptElement* const child = it->Element();
			if (child == nil)
				continue;
			// THE NAME A SCRIPT WRITES: the collection's formatted name ("Stories", "TextStyleRanges" - as KIDMCPDom finds a
			//  collection) with its first letter small. (IScriptInfoManager::FindCollectionName of the child's ID named none -
			//  measured 2026-11-17: "Document has no ... collection named stories".)
			if (!child->HasCollection())
				continue;
			std::string plural;
			const std::string formatted = U8(child->GetCollectionFormattedName());
			for (size_t c = 0; c < formatted.size(); ++c)
				if (formatted[c] != ' ')
					plural += formatted[c];
			if (!plural.empty())
				plural[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(plural[0])));
			if (plural.empty() || plan.fChildren.find(plural) != plan.fChildren.end())
				continue;
			std::unique_ptr<ChildPlan> one(new ChildPlan);
			one->fElement = child;
			one->fId = child->GetScriptID();
			one->fProvider.reset(it->QueryScriptProvider());
			if (one->fProvider != nil)
				plan.fChildren[plural] = std::move(one);
		}
		return slot.get();
	}

	/** One property through the handler, as a script asks. */
	bool HandlerGet(IScript* object, const ScriptID& id, ScriptData& out)
	{
		bool ok = false;
		fHandler->DoGetProperty(object, id, fOne);
		if (fOne->GetNumReturnData(object) > 0)
		{
			const ScriptReturnData answer = fOne->GetNthReturnData(object, 0);
			if (answer.GetErrorCode() == kSuccess)
			{
				out = answer.GetReturnValue();
				ok = true;
			}
		}
		fOne->ClearReturnData(object);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return ok;
	}

	/** What a table wants of one object, each provider asked once. @param reached IN as PlanOf takes it. */
	void FastProps(IScript* object, Props& out, bool reached = false)
	{
		out.clear();
		Plan* const plan = PlanOf(object, reached);
		if (plan == nil)
			return;
		for (size_t g = 0; g < plan->fGroups.size(); ++g)
		{
			Group& group = *plan->fGroups[g];
			group.fProvider->AccessProperties(group.fData, object);
			const ScriptReturnDataList all = group.fData->GetAllReturnData(object);
			group.fData->ClearReturnData(object);
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			// THE WHOLE REQUEST REFUSED - one answer, of the request's and of no property: each is asked by the handler.
			if (all.size() == 1 && all[0].GetErrorCode() != kSuccess && plan->fNameOf.find(all[0].GetRequestID().Get()) == plan->fNameOf.end())
			{
				for (size_t i = 0; i < group.fIds.size(); ++i)
				{
					ScriptData v;
					if (HandlerGet(object, group.fIds[i], v))
						out[plan->fNameOf[group.fIds[i].Get()]] = v;
				}
				continue;
			}
			for (size_t r = 0; r < all.size(); ++r)
			{
				const std::unordered_map<uint32, std::string>::const_iterator name = plan->fNameOf.find(all[r].GetRequestID().Get());
				if (name != plan->fNameOf.end() && all[r].GetErrorCode() == kSuccess)
					out[name->second] = all[r].GetReturnValue();
			}
		}
		for (size_t i = 0; i < plan->fByHandler.size(); ++i)
		{
			ScriptData v;
			if (HandlerGet(object, plan->fByName[plan->fByHandler[i]], v))
				out[plan->fByHandler[i]] = v;
		}
	}

	/** What a table wants of an object a path reached: once for each UID in a read. */
	const Props* RefProps(IScript* object)
	{
		const UID uid = ::GetUIDRef(object).GetUID();
		if (uid == kInvalidUID)
		{
			FastProps(object, fScratch, true);
			return &fScratch;
		}
		const std::unordered_map<uint32, Props>::iterator known = fRefCache.find(uid.Get());
		if (known != fRefCache.end())
			return &known->second;
		Props& made = fRefCache[uid.Get()];
		FastProps(object, made, true);
		return &made;
	}

	/** Whether a story stands in a frame - its textContainers not empty. Not readable: taken as none (the safe side). */
	bool HasFrames(IScript* story, const Plan& plan)
	{
		const std::unordered_map<std::string, ScriptID>::const_iterator containers = plan.fByName.find("textContainers");
		ScriptData value;
		if (containers == plan.fByName.end() || !HandlerGet(story, containers->second, value) || value.GetType() != ScriptData::s_objectlist)
			return false;
		ScriptList list;
		value.GetObjectList(list);
		return !list.empty();
	}

	/** The objects under `parent` that `step` names: a property that holds objects, or a collection by its plural name. */
	bool StepObjects(IScript* parent, const std::string& step, ScriptList& out, std::string& why)
	{
		Plan* const plan = PlanOf(parent);
		if (plan == nil)
		{
			why = "an object of the DOM with no description of itself";
			return false;
		}
		// WHAT ENDS INDESIGN WHEN IT IS ASKED (KIDMCPAllValues' EndsInDesignWhenAsked):
		//  the tracked changes of a table, a row or a column, when the table holds a graphic cell. A cell's are asked instead.
		if (step == "changes" && (plan->fClass == "Table" || plan->fClass == "Row" || plan->fClass == "Column"))
		{
			why = "the index never asks a " + plan->fClass + " for its changes - InDesign ends when a table that holds a graphic cell is asked them; ask its cells (.../cells/changes)";
			return false;
		}
		// A STORY WITH NO FRAME: a cell's contents read in its tables ends InDesign -
		//  its tables are left out of every read.
		if (step == "tables" && plan->fClass == "Story" && !HasFrames(parent, *plan))
			return true;
		const std::unordered_map<std::string, ScriptID>::const_iterator property = plan->fByName.find(step);
		if (property != plan->fByName.end())
		{
			ScriptData value;
			if (!HandlerGet(parent, property->second, value))
				return true;		// refused here: none under this one
			if (value.GetType() == ScriptData::s_objectlist)
				value.GetObjectList(out);
			else if (value.GetType() == ScriptData::s_object)
				out.push_back(InterfacePtr<IScript>(value.QueryObject()));
			return true;
		}
		const std::unordered_map<std::string, std::unique_ptr<ChildPlan> >::const_iterator child = plan->fChildren.find(step);
		if (child == plan->fChildren.end())
		{
			why = plan->fClass + " has no property and no collection named \"" + step + "\"";
			return false;
		}
		fCollection->SetTargetInfo(child->second->fElement);
		fCollection->SetGetObject(child->second->fElement, kFormAll, ScriptData());
		child->second->fProvider->GetObject(fCollection, parent);
		const bool got = fCollection->GetNumReturnData(parent) > 0 && fCollection->GetNthReturnData(parent, 0).GetErrorCode() == kSuccess;
		ScriptData value;
		if (got)
			value = fCollection->GetNthReturnData(parent, 0).GetReturnValue();
		fCollection->ClearReturnData(parent);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		if (got && !value.IsEmpty())
			value.GetObjectList(out);
		return true;
	}

	/** A table's objects: each path its steps reach, the paths ("+" between two - kid-index's UNION) read one after another
		into the one table (2026-12-21: a story's paragraphs are its body's, its cells' and its footnotes'). */
	bool Objects(IScript* document, const std::vector<std::string>& steps, std::vector<Row>& rows, std::vector<ScriptList>& keep, std::string& why)
	{
		std::vector<std::string> path;
		for (size_t s = 0; s <= steps.size(); ++s)
		{
			if (s < steps.size() && steps[s] != "+")
			{
				path.push_back(steps[s]);
				continue;
			}
			if (!path.empty() && !ObjectsOfPath(document, path, rows, keep, why))
				return false;
			path.clear();
		}
		return true;
	}

	bool ObjectsOfPath(IScript* document, const std::vector<std::string>& steps, std::vector<Row>& rows, std::vector<ScriptList>& keep, std::string& why)
	{
		std::vector<IScript*> level(1, document);
		for (size_t s = 0; s < steps.size(); ++s)
		{
			const bool last = s + 1 == steps.size();
			std::vector<IScript*> next;
			for (size_t p = 0; p < level.size(); ++p)
			{
				if (Clock::now() > fDeadline)
				{
					why = "finding the objects took longer than " + std::to_string(fSeconds) + " s and was stopped: nothing answered";
					return false;
				}
				ScriptList list;
				if (!StepObjects(level[p], steps[s], list, why))
					return false;
				for (size_t i = 0; i < list.size(); ++i)
				{
					if (list[i] == nil)
						continue;
					if (last)
					{
						Row r;
						r.fObject = list[i].get();
						r.fParent = level[p];
						r.fPosition = static_cast<int32>(i);
						rows.push_back(r);
					}
					else
						next.push_back(list[i].get());
				}
				keep.push_back(std::move(list));		// (what keeps them alive until the read ends)
			}
			level.swap(next);
		}
		return true;
	}

	/** How many the handler finds under `parent` - for a collection only (a property is asked the one way). */
	bool HandlerCount(IScript* parent, const std::string& step, size_t& count)
	{
		Plan* const plan = PlanOf(parent);
		if (plan == nil || plan->fByName.find(step) != plan->fByName.end())
			return false;
		const std::unordered_map<std::string, std::unique_ptr<ChildPlan> >::const_iterator child = plan->fChildren.find(step);
		if (child == plan->fChildren.end())
			return false;
		InterfacePtr<IScriptRequestData> data(fEngine->CreateScriptRequestData());
		if (data == nil)
			return false;
		fHandler->DoGetObject(parent, child->second->fId, kFormAll, ScriptData(), data);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		count = 0;
		if (data->GetNumReturnData(parent) == 0 || data->GetNthReturnData(parent, 0).GetErrorCode() != kSuccess)
			return true;		// none: an empty collection
		const ScriptData value = data->GetNthReturnData(parent, 0).GetReturnValue();
		ScriptList list;
		if (!value.IsEmpty() && value.GetObjectList(list) == kSuccess)
			count = list.size();
		return true;
	}

	static size_t ListSize(const ScriptData& v)
	{
		if (v.GetType() == ScriptData::s_list)
		{
			ScriptListData l;
			v.GetList(l);
			return l.size();
		}
		ScriptList l;
		v.GetObjectList(l);
		return l.size();
	}

	/** The element of a list of values a step's [n] takes (a list of objects is taken in Eval, its object held there). */
	static bool Element(const ScriptData& v, int index, ScriptData& out)
	{
		if (v.GetType() != ScriptData::s_list)
			return false;
		ScriptListData l;
		v.GetList(l);
		const int n = static_cast<int>(l.size());
		const int i = (index < 0) ? n + index : index;
		if (i < 0 || i >= n)
			return false;
		out = l[static_cast<size_t>(i)];
		return true;
	}

	/** A column's value for one row. @param handler IN every step through the handler (the check) - else the fast way. */
	KValue Eval(IScript* rowObject, const Props* rowProps, const SchemaColumn& column, int32 position, bool handler)
	{
		if (column.fPosition)
			return KValue::Int(position);
		InterfacePtr<IScript> held;		// an object a path reached, alive while it is read
		IScript* object = rowObject;
		IScript* owner = rowObject;			// whose property the value is (GetUnit asks)
		const Props* props = rowProps;
		ScriptData cur;
		bool onObject = true;
		for (size_t k = 0; k < column.fSteps.size(); ++k)
		{
			const SchemaStep& step = column.fSteps[k];
			const bool last = k + 1 == column.fSteps.size();
			if (onObject)
			{
				if (step.fName == "class")
				{
					Plan* const plan = PlanOf(object);
					return (last && !step.fHasIndex && plan != nil) ? KValue::Text(plan->fClass) : KValue::Null();
				}
				if (handler)
				{
					Plan* const plan = PlanOf(object);
					if (plan == nil || Refused(plan->fClass, step.fName))
						return KValue::Null();
					const std::unordered_map<std::string, ScriptID>::const_iterator id = plan->fByName.find(step.fName);
					if (id == plan->fByName.end() || !HandlerGet(object, id->second, cur))
						return KValue::Null();
				}
				else
				{
					if (props == nil)
						return KValue::Null();
					const Props::const_iterator found = props->find(step.fName);
					if (found == props->end())
						return KValue::Null();
					cur = found->second;
				}
				owner = object;
				onObject = false;
			}
			else
			{
				// On a value that is no object: the count of a list, or a string's name (InDesign answers "None" as a string).
				if (step.fName == "length" && (cur.GetType() == ScriptData::s_list || cur.GetType() == ScriptData::s_objectlist))
					return (last && !step.fHasIndex) ? KValue::Int(static_cast<int64_t>(ListSize(cur))) : KValue::Null();
				if (!(step.fName == "name" && cur.GetType() == ScriptData::s_string))
					return KValue::Null();
			}
			if (step.fHasIndex)
			{
				if (cur.GetType() == ScriptData::s_objectlist)
				{
					// An object of a list, held here (whether a ScriptData holds what SetObject is given is not known: not asked).
					ScriptList list;
					cur.GetObjectList(list);
					const int n = static_cast<int>(list.size());
					const int i = (step.fIndex < 0) ? n + step.fIndex : step.fIndex;
					if (i < 0 || i >= n || list[static_cast<size_t>(i)] == nil)
						return KValue::Null();
					held = list[static_cast<size_t>(i)];
					if (last)
						return Reference(held.get());
					object = held.get();
					props = handler ? nil : RefProps(object);
					onObject = true;
					continue;
				}
				const ScriptData list = cur;
				if (!Element(list, step.fIndex, cur))
					return KValue::Null();
			}
			if (!last && cur.GetType() == ScriptData::s_object)
			{
				held.reset(cur.QueryObject());
				object = held.get();
				if (object == nil)
					return KValue::Null();
				props = handler ? nil : RefProps(object);
				onObject = true;
			}
		}
		return Convert(cur, owner, 0);
	}

	KValue Reference(IScript* object)
	{
		if (object == nil)
			return KValue::Null();
		const UID uid = ::GetUIDRef(object).GetUID();
		if (uid != kInvalidUID)
			return KValue::Int(static_cast<int64_t>(uid.Get()));		// what the DOM's id is, for every object with a UID
		Plan* const plan = PlanOf(object);
		if (plan == nil)
			return KValue::Null();
		const std::unordered_map<std::string, ScriptID>::const_iterator name = plan->fByName.find("name");
		ScriptData v;
		if (name != plan->fByName.end() && HandlerGet(object, name->second, v) && v.GetType() == ScriptData::s_string)
		{
			PMString s;
			v.GetPMString(s);
			return KValue::Text(U8(s));
		}
		return KValue::Text(plan->fClass);
	}

	std::string EnumName(const ScriptID& id)
	{
		const std::unordered_map<uint32, std::string>::const_iterator known = fEnums.find(id.Get());
		if (known != fEnums.end())
			return known->second;
		std::string name = U8(fInfo->FindEnumValueName(id));
		if (name.empty())
			name = "enumerator " + std::to_string(static_cast<unsigned long long>(id.Get()));
		return fEnums[id.Get()] = name;
	}

	static std::string DateText(uint64 d)
	{
		// (The DOM's date is a FILETIME.)
		FILETIME ft;
		ft.dwLowDateTime = static_cast<DWORD>(d & 0xFFFFFFFFull);
		ft.dwHighDateTime = static_cast<DWORD>(d >> 32);
		SYSTEMTIME st;
		if (!::FileTimeToSystemTime(&ft, &st))
			return std::to_string(static_cast<unsigned long long>(d));
		char buf[32];
		std::snprintf(buf, sizeof(buf), "%04u-%02u-%02uT%02u:%02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
		return buf;
	}

	KValue Convert(const ScriptData& v, IScript* owner, int depth)
	{
		switch (v.GetType())
		{
			case ScriptData::s_boolean:
			{
				bool16 b = kFalse;
				v.GetBoolean(&b);
				return KValue::Int(b ? 1 : 0);
			}
			case ScriptData::s_string:
			{
				PMString s;
				v.GetPMString(s);
				return KValue::Text(U8(s));
			}
			case ScriptData::s_shortint:
			{
				int16 n = 0;
				v.GetInt16(&n);
				return KValue::Int(n);
			}
			case ScriptData::s_longint:
			{
				int32 n = 0;
				v.GetInt32(&n);
				return KValue::Int(n);
			}
			case ScriptData::s_longlongint:
			{
				int64 n = 0;
				v.GetInt64(&n);
				return KValue::Int(n);
			}
			case ScriptData::s_double:
			{
				PMReal r(0.0);
				v.GetPMReal(&r);
				return KValue::Real(::ToDouble(r));
			}
			case ScriptData::s_unit:
			{
				// IN POINTS, WHATEVER THE RULERS SAY (KIDMCPAllValues: GetPMReal refuses this type and leaves the number as it found it).
				PMReal r(0.0);
				if (v.GetUnit(&r, ScriptData::kPoints, owner, fContext, kTrue) != kSuccess)
				{
					ErrorUtils::PMSetGlobalErrorCode(kSuccess);
					if (v.RetrieveUnit(&r) != kSuccess)
						return KValue::Null();
				}
				return KValue::Real(::ToDouble(r));
			}
			case ScriptData::s_enumeration:
			{
				ScriptID id;
				v.GetEnumeration(&id);
				if (id.Get() == en_Nothing)
					return KValue::Null();
				return KValue::Text(EnumName(id));
			}
			case ScriptData::s_date:
			{
				uint64 d = 0;
				v.GetDate(&d);
				return KValue::Text(DateText(d));
			}
			case ScriptData::s_file:
			{
				IDFile file;
				if (v.GetFileIfFile(file, kFalse) == kSuccess)
					return KValue::Text(U8(FileUtils::SysFileToPMString(file)));
				return KValue::Null();
			}
			case ScriptData::s_object:
			{
				InterfacePtr<IScript> object(v.QueryObject());
				return Reference(object.get());
			}
			case ScriptData::s_objectlist:
			{
				ScriptList list;
				v.GetObjectList(list);
				std::string out("[");
				for (size_t i = 0; i < list.size() && i < 200; ++i)
					out += (i ? ", " : "") + Shown(Reference(list[i].get()));
				if (list.size() > 200)
					out += ", ... " + std::to_string(list.size()) + " in all";
				return KValue::Text(out + "]");
			}
			case ScriptData::s_list:
			{
				if (depth > 4)
					return KValue::Text("[...]");
				ScriptListData list;
				v.GetList(list);
				std::string out("[");
				for (size_t i = 0; i < list.size() && i < 200; ++i)
					out += (i ? ", " : "") + Shown(Convert(list[i], owner, depth + 1));
				if (list.size() > 200)
					out += ", ... " + std::to_string(list.size()) + " in all";
				return KValue::Text(out + "]");
			}
			case ScriptData::s_record:
				return KValue::Text("(a record)");
			default:
				return KValue::Null();
		}
	}

	/** THE CHECK: counts under some parents, and a dozen cells, asked again through the handler - what a script gets.
		tamper (check_tamper, the self-test): the first checked cell is changed in the table first and put back once it is compared -
		`planted` says one was changed, `caught` that the check found it; every cell after it is checked as ever. */
	void Check(const SchemaTable& t, const std::vector<Row>& objects, std::vector<std::vector<KValue> >& rows, bool tamper, size_t& checked,
			   std::string& disagrees, bool& planted, bool& caught)
	{
		checked = 0;
		disagrees.clear();
		planted = false;
		caught = false;
		// (a) counts
		std::map<IScript*, size_t> under;
		std::vector<IScript*> parents;
		for (size_t r = 0; r < objects.size(); ++r)
			if (under[objects[r].fParent]++ == 0)
				parents.push_back(objects[r].fParent);
		const std::string& step = t.fObjectSteps.back();
		for (size_t p = 0; p < parents.size() && p < kCheckedParents; ++p)
		{
			size_t count = 0;
			if (HandlerCount(parents[p], step, count) && count != under[parents[p]])
			{
				Plan* const plan = PlanOf(parents[p]);
				disagrees = t.fName + ": under one " + (plan != nil ? plan->fClass : std::string("object")) + " the DOM has " + std::to_string(count) + " " + step
					+ ", the table " + std::to_string(under[parents[p]]);
				return;
			}
		}
		// (b) cells, at random, never a position (it is the index's own)
		std::vector<std::pair<size_t, size_t> > cells;
		std::vector<size_t> columns;
		for (size_t c = 0; c < t.fColumns.size(); ++c)
			if (!t.fColumns[c].fPosition)
				columns.push_back(c);
		if (rows.empty() || columns.empty())
			return;
		std::mt19937 pick(static_cast<unsigned>(Clock::now().time_since_epoch().count()));
		for (size_t i = 0; i < kCheckedCells; ++i)
			cells.push_back(std::make_pair(pick() % rows.size(), columns[pick() % columns.size()]));
		const KValue kept = rows[cells[0].first][cells[0].second];
		if (tamper)
		{
			KValue& v = rows[cells[0].first][cells[0].second];
			v = (v.fKind == KValue::kInt) ? KValue::Int(v.fInt + 1) : KValue::Text("(changed by check_tamper)");
			planted = true;
		}
		for (size_t i = 0; i < cells.size(); ++i)
		{
			const size_t r = cells[i].first, c = cells[i].second;
			const KValue dom = Eval(objects[r].fObject, nil, t.fColumns[c], objects[r].fPosition, true);
			++checked;
			if (planted && i == 0)
			{
				// PUT BACK BEFORE ANY OTHER CELL IS COMPARED: the same cell may be drawn again, and the table is kept as read. A
				//  passing self-test leaves nothing behind it (until 2026-12-17 the changed cell stayed, and the self-test's pass was
				//  this very disagreement - the tool answered it as an error).
				caught = !Same(dom, rows[r][c]);
				rows[r][c] = kept;
			}
			if (!Same(dom, rows[r][c]))
			{
				disagrees = t.fName + "." + t.fColumns[c].fName + " of row " + std::to_string(r + 1) + " (" + t.fColumns[c].fPath + "): the table holds "
					+ Shown(rows[r][c]) + ", the DOM says " + Shown(dom);
				return;
			}
		}
	}

	InterfacePtr<IScriptEngine>			fEngine;
	EngineContext						fContext;
	InterfacePtr<IScriptRequestHandler>	fHandler;
	InterfacePtr<IScriptInfoManager>	fInfo;
	InterfacePtr<IScriptRequestData>	fOne;			///< HandlerGet's, cleared after each
	InterfacePtr<IScriptRequestData>	fCollection;	///< every collection's: told which each time
	bool								fCounted = false;
	int									fSeconds = kReadSeconds;	///< Open's: how long a table's read may run
	Clock::time_point					fDeadline;
	std::set<std::string>				fWantedRow;		///< the first step of each column: what a row is asked
	std::set<std::string>				fWantedRef;		///< every later step: what an object a path reached is asked
	std::unordered_map<const ScriptInfo::ObjectScriptElement*, std::unique_ptr<Plan> >	fPlans[2];	///< [0] rows', [1] reached objects'
	std::unordered_map<uint32, Props>	fRefCache;
	Props								fScratch;
	std::unordered_map<uint32, std::string>	fEnums;
};


// ---- the indexes

struct TableState
{
	SchemaTable			fTable;
	bool				fRead = false;
	DocSeal				fSeal;			///< the document's when its read ended
	long long			fReadMs = 0;
	size_t				fRows = 0;
	Clock::time_point	fReadAt;
	size_t				fChecked = 0;
	std::string			fDisagrees;		///< not empty: its last read disagreed with the DOM - nothing is answered from it
	bool				fPlanted = false;	///< its last read was check_tamper's: one checked cell changed first (and put back)
	bool				fCaught = false;	///< and the check found that cell
};

struct DocIndex
{
	KIDMCPSqlite::Db			fDb;
	std::vector<TableState>		fTables;
};

std::map<IDataBase*, std::unique_ptr<DocIndex> >	gIndexes;
int													gDepth = 0;		///< a read asked to read again from inside itself

std::vector<std::string> NamesOf(const SchemaTable& t)
{
	std::vector<std::string> out;
	for (size_t i = 0; i < t.fColumns.size(); ++i)
		out.push_back(t.fColumns[i].fName);
	return out;
}

std::string Literal(const std::string& s)
{
	std::string out("'");
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '\'')
			out += '\'';
		out += s[i];
	}
	return out + "'";
}

/** The tables an index starts with: the default ones (KIDMCPIndexSchema) and those read in C++ (2026-12-02: notes). */
const std::vector<SchemaTable>& StartingTables()
{
	static std::vector<SchemaTable> tables;
	if (tables.empty())
	{
		tables = KIDMCPIndexSchema::Defaults();
		tables.push_back(KIDMCPIndexNotes::Table());
	}
	return tables;
}

bool MakeEmpty(DocIndex& idx, const SchemaTable& t, std::string& why)
{
	const std::vector<std::string> names = NamesOf(t);
	return idx.fDb.Replace("main", t.fName, names, std::vector<std::vector<KValue> >(), why)
		&& idx.fDb.Replace("before", t.fName, names, std::vector<std::vector<KValue> >(), why);
}

long long SecondsAgo(const TableState& s)
{
	return std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - s.fReadAt).count();
}

/** meta.tables and meta.columns as the index stands. */
bool WriteMeta(DocIndex& idx, IDocument* doc, std::string& why)
{
	std::vector<std::vector<KValue> > tables, columns;
	for (size_t i = 0; i < idx.fTables.size(); ++i)
	{
		const TableState& s = idx.fTables[i];
		std::string key;
		for (size_t k = 0; k < s.fTable.fKey.size(); ++k)
			key += (k ? ", " : "") + s.fTable.fKey[k];
		std::vector<KValue> row;
		row.push_back(KValue::Text(s.fTable.fName));
		row.push_back(KValue::Text(s.fTable.fObjects));
		row.push_back(KValue::Text(key));
		row.push_back(s.fRead ? KValue::Int(static_cast<int64_t>(s.fRows)) : KValue::Null());
		row.push_back(s.fRead ? KValue::Int(s.fReadMs) : KValue::Null());
		row.push_back(s.fRead ? KValue::Int(SecondsAgo(s)) : KValue::Null());
		row.push_back(s.fRead ? KValue::Int(StillTrue(s.fSeal, doc) ? 0 : 1) : KValue::Null());
		row.push_back(s.fRead ? KValue::Int(static_cast<int64_t>(s.fChecked)) : KValue::Null());
		row.push_back(s.fDisagrees.empty() ? KValue::Null() : KValue::Text(s.fDisagrees));
		row.push_back(KValue::Text(s.fTable.fCustom ? "custom" : "default"));
		tables.push_back(row);
		for (size_t c = 0; c < s.fTable.fColumns.size(); ++c)
		{
			std::vector<KValue> col;
			col.push_back(KValue::Text(s.fTable.fName));
			col.push_back(KValue::Int(static_cast<int64_t>(c + 1)));
			col.push_back(KValue::Text(s.fTable.fColumns[c].fName));
			col.push_back(KValue::Text(s.fTable.fColumns[c].fPath));
			columns.push_back(col);
		}
	}
	static const char* const kTables[] = { "name", "objects", "key", "rows", "read_ms", "seconds_ago", "stale", "checked", "disagrees", "kind" };
	static const char* const kColumns[] = { "tbl", "position", "name", "path" };
	return idx.fDb.Replace("meta", "tables", std::vector<std::string>(kTables, kTables + 10), tables, why)
		&& idx.fDb.Replace("meta", "columns", std::vector<std::string>(kColumns, kColumns + 4), columns, why);
}

DocIndex* IndexOf(IDocument* doc, std::string& why)
{
	IDataBase* const db = ::GetDataBase(doc);
	if (db == nil)
	{
		why = "no document";
		return nil;
	}
	const std::map<IDataBase*, std::unique_ptr<DocIndex> >::iterator known = gIndexes.find(db);
	if (known != gIndexes.end())
		return known->second.get();
	// Both editions carry CPython beside the .pln (since 2026-12-13 the scripts-only edition too), and its sqlite3.dll is the one
	// bound: until then the scripts-only edition carried one of its own in a folder beside the .pln.
	const std::wstring folder = KIDMCPPythonLang::Folder();
	// A folder that could not be found is not taken as "" - "\\sqlite3.dll" would be looked for at the top of the current drive.
	if (folder.empty())
	{
		why = "the folder sqlite3.dll is carried in could not be found - it is not looked for anywhere else";
		return nil;
	}
	if (!KIDMCPSqlite::Load(folder + L"\\sqlite3.dll", why))
		return nil;
	std::unique_ptr<DocIndex> idx(new DocIndex);
	if (!idx->fDb.Open(why) || !idx->fDb.Exec("create table meta.changes (tbl, key, col, before, now)", why))
		return nil;
	const std::vector<SchemaTable>& defaults = StartingTables();
	for (size_t i = 0; i < defaults.size(); ++i)
	{
		TableState s;
		s.fTable = defaults[i];
		idx->fTables.push_back(s);
		if (!MakeEmpty(*idx, defaults[i], why))
			return nil;
	}
	if (!WriteMeta(*idx, doc, why))
		return nil;
	DocIndex* const out = idx.get();
	gIndexes[db] = std::move(idx);
	return out;
}

size_t Find(const DocIndex& idx, const std::string& name)
{
	const std::string lower = Lower(name);
	for (size_t i = 0; i < idx.fTables.size(); ++i)
		if (Lower(idx.fTables[i].fTable.fName) == lower)
			return i;
	return std::string::npos;
}

/** One table read again into the index: the old version kept as before.<table>, the differences into meta.changes. */
/** THE FONTS TABLE AS FIND FONT HAS IT (2026-12-18, a tryout): document.fonts leaves out a font of a style this computer has not got
	and lists a stand-in in its place - Myriad Pro Regular, twice, for a style's Myriad Pro Semibold - so a query for the fonts not
	installed said none. One row a name, and each missing font Find Font lists (IDocumentFontUsage, as document.kesMissingFonts
	reads it) with status NOT_AVAILABLE, its type and location null. */
void FontsAsFindFontHasThem(IDocument* doc, const SchemaTable& t, std::vector<std::vector<KValue> >& rows)
{
	const std::vector<std::string> names = NamesOf(t);
	const size_t none = static_cast<size_t>(-1);
	size_t nameAt = none, familyAt = none, styleAt = none, statusAt = none;
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (names[i] == "name")
			nameAt = i;
		else if (names[i] == "family")
			familyAt = i;
		else if (names[i] == "style")
			styleAt = i;
		else if (names[i] == "status")
			statusAt = i;
	}
	if (nameAt == none)
		return;
	std::set<std::string> seen;
	std::vector<std::vector<KValue> > kept;
	kept.reserve(rows.size());
	for (size_t r = 0; r < rows.size(); ++r)
		if (nameAt < rows[r].size() && seen.insert(Shown(rows[r][nameAt])).second)
			kept.push_back(rows[r]);
	rows.swap(kept);
	InterfacePtr<IDocumentFontUsage> usage(doc, UseDefaultIID());
	if (usage == nil)
		return;
	usage->UpdateFontList();
	for (int32 i = 0; i < usage->GetNumMissingFonts(); ++i)
	{
		// Find Font's whole name has its style in it ("Myriad Pro Semibold", style "Semibold"): the family is what stands before it,
		// and the name is written as document.fonts writes one - the family, a tab, the style.
		const std::string whole = U8(usage->GetNthMissingFontString(i));
		const std::string style = U8(usage->GetNthMissingFontFaceString(i));
		std::string family = whole;
		if (!style.empty() && family.size() > style.size() + 1 && family.compare(family.size() - style.size(), style.size(), style) == 0
			&& family[family.size() - style.size() - 1] == ' ')
			family.erase(family.size() - style.size() - 1);
		const std::string name = style.empty() ? whole : family + "\t" + style;
		if (!seen.insert(name).second)
			continue;
		std::vector<KValue> row(names.size(), KValue::Null());
		row[nameAt] = KValue::Text(name);
		if (familyAt != none)
			row[familyAt] = KValue::Text(family);
		if (styleAt != none)
			row[styleAt] = KValue::Text(style);
		if (statusAt != none)
			row[statusAt] = KValue::Text("NOT_AVAILABLE");
		rows.push_back(row);
	}
}

bool ReadInto(DocIndex& idx, IDocument* doc, IScript* script, TableState& s, bool tamper, const std::string& reason, std::vector<std::string>& lines, std::string& why,
			  int seconds = kReadSeconds)
{
	// What InDesign does after a command, done first, and stories an edit left damaged composed - else the read would compose
	// them and run commands of its own in the middle (KIDMCPValuesTool's SealOf).
	CmdUtils::ProcessScheduledCmds();
	KIDMCPValuesTool::ComposeWhatEditsLeftDamaged(doc);
	const DocSeal before = SealNow(doc);
	IDataBase* const db = ::GetDataBase(doc);
	std::vector<std::vector<KValue> > rows;
	size_t checked = 0;
	std::string disagrees;
	bool planted = false, caught = false;
	const Clock::time_point began = Clock::now();
	{
		IDataBase::SaveRestoreModifiedState keepClean(db);		// a read must not leave it modified
		if (s.fTable.fNative)
		{
			// (2026-12-02) Read in C++ from the text itself - nothing of the DOM to check it against (the DOM is what leaves its
			//  rows out): checked stays 0, and the line says so.
			if (!KIDMCPIndexNotes::Read(doc, rows, why))
				return false;
		}
		else
		{
			IndexReader reader;
			if (!reader.Open(why, seconds) || !reader.ReadTable(script, s.fTable, tamper, rows, checked, disagrees, planted, caught, why))
				return false;
			if (s.fTable.fName == "fonts")
				FontsAsFindFontHasThem(doc, s.fTable, rows);
		}
	}
	const long long ms = MsSince(began);
	const DocSeal after = SealNow(doc);
	const std::vector<std::string> names = NamesOf(s.fTable);
	if (s.fRead && !idx.fDb.Exec(KIDMCPIndexSchema::KeepAsBeforeSql(s.fTable), why))
		return false;
	if (!idx.fDb.Replace("main", s.fTable.fName, names, rows, why))
		return false;
	if (s.fRead)
	{
		const std::vector<std::string> changes = KIDMCPIndexSchema::ChangesSql(s.fTable);
		for (size_t i = 0; i < changes.size(); ++i)
			if (!idx.fDb.Exec(changes[i], why))
				return false;
	}
	s.fRead = true;
	s.fSeal = after;
	s.fReadMs = ms;
	s.fRows = rows.size();
	s.fReadAt = Clock::now();
	s.fChecked = checked;
	s.fDisagrees = disagrees;
	s.fPlanted = planted;
	s.fCaught = caught;
	lines.push_back(s.fTable.fName + ": " + reason + " - " + std::to_string(rows.size()) + " row(s) in " + std::to_string(ms) + " ms, "
		+ (s.fTable.fNative ? std::string("read from the text itself (the DOM leaves these rows out - none to check against)")
							  : std::to_string(checked) + " value(s) checked against the DOM")
		+ (!planted ? std::string() : caught ? std::string(" (check_tamper: the cell it changed was caught, and put back)")
										   : std::string(" (check_tamper: the cell it changed was NOT caught; put back)"))
		+ (disagrees.empty() ? std::string() : std::string(": DISAGREES"))
		+ (after.fGeneration != before.fGeneration ? std::string(" (!) reading it ran a command - a fault of what it reads") : std::string()));
	return true;
}

/** What a statement that named no such table or column is told. For a column: the columns of each table the statement names
	(2026-12-20, a tryout: "no such column: point_size" answered with the tables' names, and the caller asked meta.columns
	in a second call for what this knew). Else the tables. */
std::string NamesHint(const DocIndex& idx, const std::string& sql, const std::string& why)
{
	if (why.find("no such column") != std::string::npos)
	{
		const std::string lower = Lower(sql);
		const auto partOfAName = [](char c) { return ::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; };
		std::string out;
		for (size_t i = 0; i < idx.fTables.size(); ++i)
		{
			const SchemaTable& table = idx.fTables[i].fTable;
			const std::string name = Lower(table.fName);
			bool named = false;
			for (size_t at = lower.find(name); at != std::string::npos && !named; at = lower.find(name, at + 1))
				named = (at == 0 || !partOfAName(lower[at - 1])) && (at + name.size() >= lower.size() || !partOfAName(lower[at + name.size()]));
			if (!named)
				continue;
			out += (out.empty() ? " - the columns of " : "; of ") + table.fName + ":";
			for (size_t c = 0; c < table.fColumns.size(); ++c)
				out += (c ? ", " : " ") + table.fColumns[c].fName;
		}
		if (!out.empty())
			return out;
	}
	std::string out = " - the tables:";
	for (size_t i = 0; i < idx.fTables.size(); ++i)
		out += (i ? ", " : " ") + idx.fTables[i].fTable.fName;
	return out + " (meta.columns lists the columns of each)";
}

struct Depth
{
	Depth() { ++gDepth; }
	~Depth() { --gDepth; }
};

/** Whether every "tables" of the statement is meta's ("meta.tables", the index's list) - then the table of tables is not read
	for it. (A "tables" in a string literal counts as one that is not: the table is then read for nothing, never left stale.) */
bool TablesOnlyAsMeta(const std::string& sql)
{
	const std::string s = Lower(sql);
	size_t words = 0, meta = 0;
	for (size_t at = s.find("tables"); at != std::string::npos; at = s.find("tables", at + 6))
	{
		const bool startsWord = at == 0 || !(std::isalnum(static_cast<unsigned char>(s[at - 1])) || s[at - 1] == '_');
		const bool endsWord = at + 6 >= s.size() || !(std::isalnum(static_cast<unsigned char>(s[at + 6])) || s[at + 6] == '_');
		if (!startsWord || !endsWord)
			continue;
		++words;
		size_t b = at;
		while (b > 0 && (s[b - 1] == ' ' || s[b - 1] == '"'))
			--b;
		if (b > 0 && s[b - 1] == '.')
		{
			size_t m = b - 1;
			while (m > 0 && (s[m - 1] == ' ' || s[m - 1] == '"'))
				--m;
			if (m >= 4 && s.compare(m - 4, 4, "meta") == 0)
				++meta;
		}
	}
	return words > 0 && words == meta;
}

bool Usable(IDocument* doc, std::string& why)
{
	if (!IDThreading::IsMainThreadDomain())
	{
		why = "the index is read on InDesign's main thread only";
		return false;
	}
	if (gDepth > 0)
	{
		why = "the index is reading already (a column asked it again)";
		return false;
	}
	if (doc == nil)
	{
		why = "no document";
		return false;
	}
	return true;
}

} // anonymous namespace


bool KIDMCPIndex::Query(IDocument* doc, const std::string& sql, const std::vector<KIDMCPSqlite::Value>& parameters, size_t maxRows, bool tamper,
						Answer& out, std::string& why)
{
	out = Answer();
	if (!Usable(doc, why))
		return false;
	Depth depth;
	DocIndex* const idx = IndexOf(doc, why);
	if (idx == nil)
		return false;
	std::set<std::string> names;
	std::unique_ptr<KIDMCPSqlite::Statement> statement = idx->fDb.PrepareRead(sql, names, why);
	if (statement == nullptr)
	{
		if (why.find("no such table") != std::string::npos || why.find("no such column") != std::string::npos)
			why += NamesHint(*idx, sql, why);
		return false;
	}
	InterfacePtr<IScript> script(doc, UseDefaultIID());
	if (script == nil)
	{
		why = "the document is no object of the DOM";
		return false;
	}
	// WHAT IT NAMES IS READ AGAIN WHEN THE DOCUMENT MOVED; what looks back (before.*, meta.changes) reads again every table read before.
	if (names.count("tables") != 0 && TablesOnlyAsMeta(sql))
		names.erase("tables");
	const bool looksBack = names.count("before") != 0 || names.count("changes") != 0;
	std::vector<size_t> named;
	for (size_t i = 0; i < idx->fTables.size(); ++i)
		if (names.count(Lower(idx->fTables[i].fTable.fName)) != 0 || (looksBack && idx->fTables[i].fRead))
			named.push_back(i);
	for (size_t n = 0; n < named.size(); ++n)
	{
		TableState& s = idx->fTables[named[n]];
		if (s.fRead && s.fDisagrees.empty() && !tamper && StillTrue(s.fSeal, doc))
		{
			out.fReads.push_back(s.fTable.fName + ": as read " + std::to_string(SecondsAgo(s)) + " s ago - the document has not changed since");
			continue;
		}
		const std::string reason = !s.fRead ? "read for the first time"
			: !s.fDisagrees.empty() ? "read again (its last read disagreed with the DOM)"
			: tamper ? "read again (check_tamper)" : "read again (the document changed since its last read)";
		if (!ReadInto(*idx, doc, script, s, tamper, reason, out.fReads, why))
			return false;
	}
	std::string ignored;
	WriteMeta(*idx, doc, ignored);
	for (size_t n = 0; n < named.size(); ++n)
		if (!idx->fTables[named[n]].fDisagrees.empty())
		{
			why = "the index does not agree with the DOM - " + idx->fTables[named[n]].fDisagrees + ". Nothing answered from it (it is read again at the next statement that names it)";
			return false;
		}
	// check_tamper's verdict, table by table - the caller says it; the statement is answered as ever (the changed cell is back).
	if (tamper)
		for (size_t n = 0; n < named.size(); ++n)
		{
			const TableState& s = idx->fTables[named[n]];
			(!s.fPlanted ? out.fTamperNone : (s.fCaught ? out.fTamperCaught : out.fTamperMissed)).push_back(s.fTable.fName);
		}
	return statement->Run(parameters, kStatementSeconds, maxRows, out.fColumns, out.fRows, out.fTotal, why);
}

bool KIDMCPIndex::Define(IDocument* doc, const std::string& table, const std::string& objects, const std::vector<std::string>& columns,
						 std::vector<std::string>& names, std::string& why)
{
	names.clear();
	if (!Usable(doc, why))
		return false;
	Depth depth;
	DocIndex* const idx = IndexOf(doc, why);
	if (idx == nil)
		return false;
	const size_t at = Find(*idx, table);
	const std::string drop = "drop table if exists main." + KIDMCPSqlite::Quoted(table) + "; drop table if exists before." + KIDMCPSqlite::Quoted(table)
		+ "; delete from meta.changes where tbl = " + Literal(table);
	if (columns.empty())
	{
		if (at == std::string::npos || !idx->fTables[at].fTable.fCustom)
		{
			why = "\"" + table + "\" is no table of a caller's to drop (a default one is redefined, not dropped)";
			return false;
		}
		if (!idx->fDb.Exec(drop, why))
			return false;
		const std::vector<SchemaTable>& defaults = StartingTables();
		const SchemaTable* original = nil;
		for (size_t i = 0; i < defaults.size(); ++i)
			if (Lower(defaults[i].fName) == Lower(table))
				original = &defaults[i];
		if (original != nil)
		{
			idx->fTables[at] = TableState();
			idx->fTables[at].fTable = *original;
			if (!MakeEmpty(*idx, *original, why))
				return false;
			names = NamesOf(*original);
		}
		else
			idx->fTables.erase(idx->fTables.begin() + static_cast<std::ptrdiff_t>(at));
		return WriteMeta(*idx, doc, why);
	}
	SchemaTable t;
	if (!KIDMCPIndexSchema::MakeTable(table, objects, columns, t, why))
		return false;
	for (size_t c = 0; c < t.fColumns.size(); ++c)
	{
		for (size_t s = 0; s < t.fColumns[c].fSteps.size(); ++s)
		{
			const std::string& step = t.fColumns[c].fSteps[s].fName;
			if (step == "destination" || step == "anchorItem" || step == "anchorName")
			{
				why = "\"" + t.fColumns[c].fPath + "\": the index never reads " + step + " - reading it can open the document it points to, in a window";
				return false;
			}
		}
		// EVERY NAME WRITTEN BARE IN A STATEMENT (measured: group, index, order, values cannot be) - SQLite says.
		std::set<std::string> seen;
		std::string w;
		if (idx->fDb.PrepareRead("select " + t.fColumns[c].fName + " from (select 1 as " + KIDMCPSqlite::Quoted(t.fColumns[c].fName) + ")", seen, w) == nullptr)
		{
			why = "the column name \"" + t.fColumns[c].fName + "\" cannot be written bare in a statement (a word of SQL): name it - name=path";
			return false;
		}
	}
	{
		std::set<std::string> seen;
		std::string w;
		if (idx->fDb.PrepareRead("select 1 from (select 1) as " + t.fName, seen, w) == nullptr)
		{
			why = "the table name \"" + t.fName + "\" cannot be written bare in a statement (a word of SQL): choose another";
			return false;
		}
	}
	TableState s;
	s.fTable = t;
	if (at == std::string::npos)
		idx->fTables.push_back(s);
	else
		idx->fTables[at] = s;
	if (!idx->fDb.Exec(drop, why) || !MakeEmpty(*idx, t, why))
		return false;
	names = NamesOf(t);
	return WriteMeta(*idx, doc, why);
}

bool KIDMCPIndex::Describe(IDocument* doc, std::string& out, std::string& why)
{
	out.clear();
	if (!Usable(doc, why))
		return false;
	Depth depth;
	DocIndex* const idx = IndexOf(doc, why);
	if (idx == nil)
		return false;
	for (size_t i = 0; i < idx->fTables.size(); ++i)
	{
		const TableState& s = idx->fTables[i];
		std::string key;
		for (size_t k = 0; k < s.fTable.fKey.size(); ++k)
			key += (k ? ", " : "") + s.fTable.fKey[k];
		out += s.fTable.fName + " (" + s.fTable.fObjects + "; key " + key + (s.fTable.fCustom ? "; yours" : "") + "): ";
		if (!s.fRead)
			out += "not read yet";
		else
			out += std::to_string(s.fRows) + " row(s), read " + std::to_string(SecondsAgo(s)) + " s ago" + (StillTrue(s.fSeal, doc) ? "" : " - the document changed since (read again when named)")
				+ (s.fDisagrees.empty() ? "" : " - DISAGREES: " + s.fDisagrees);
		out += "\n    ";
		for (size_t c = 0; c < s.fTable.fColumns.size(); ++c)
		{
			const SchemaColumn& col = s.fTable.fColumns[c];
			out += (c ? ", " : "") + (col.fName == col.fPath ? col.fName : col.fName + "=" + col.fPath);
		}
		out += "\n";
	}
	out += "Schemas: before.<table> (as it was before its last read), meta.tables, meta.columns, meta.changes (tbl, key, col, before, now).";
	return true;
}

bool KIDMCPIndex::TableRows(IDocument* doc, const std::string& table, int maxSeconds, std::vector<std::string>& columns,
							std::vector<std::vector<KIDMCPSqlite::Value> >& rows, bool& readAgain, std::string& why)
{
	columns.clear();
	rows.clear();
	readAgain = false;
	if (!Usable(doc, why))
		return false;
	Depth depth;
	DocIndex* const idx = IndexOf(doc, why);
	if (idx == nil)
		return false;
	TableState* s = nil;
	for (size_t i = 0; i < idx->fTables.size() && s == nil; ++i)
		if (idx->fTables[i].fTable.fName == table)
			s = &idx->fTables[i];
	if (s == nil)
	{
		why = "the index has no table " + table;
		return false;
	}
	InterfacePtr<IScript> script(doc, UseDefaultIID());
	if (script == nil)
	{
		why = "the document is no object of the DOM";
		return false;
	}
	// As a statement that names it reads it (Query): again when the document moved, or when its last read disagreed.
	if (!s->fRead || !s->fDisagrees.empty() || !StillTrue(s->fSeal, doc))
	{
		std::vector<std::string> lines;
		if (!ReadInto(*idx, doc, script, *s, false, "read again (for the ear)", lines, why, maxSeconds))
			return false;
		readAgain = true;
		std::string ignored;
		WriteMeta(*idx, doc, ignored);
	}
	if (!s->fDisagrees.empty())
	{
		why = "the index does not agree with the DOM - " + s->fDisagrees;
		return false;
	}
	columns = NamesOf(s->fTable);
	return idx->fDb.Rows("select * from main." + KIDMCPSqlite::Quoted(table), rows, why);
}

void KIDMCPIndex::Forget(IDataBase* db)
{
	gIndexes.erase(db);
}

void KIDMCPIndex::Shutdown()
{
	gIndexes.clear();
}

// End, KIDMCPIndex.cpp.
