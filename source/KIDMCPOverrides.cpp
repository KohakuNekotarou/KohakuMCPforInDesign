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
#include "IScriptEngine.h"
#include "IScriptRequestData.h"
#include "IScriptRequestHandler.h"
#include "IScriptUtils.h"
#include "ITextModel.h"
#include "ITextScriptUtils.h"
#include "RangeData.h"
#include "RequestContext.h"
#include "ScriptData.h"
#include "ScriptInfo.h"
#include "ScriptingDefs.h"				// c_Text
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
}	// anonymous namespace


ErrorCode KIDMCPOverrides::Get(IScriptRequestData* data, IScript* script, std::string& why)
{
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
