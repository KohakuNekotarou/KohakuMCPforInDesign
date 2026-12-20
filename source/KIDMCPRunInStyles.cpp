//========================================================================================
//
//  KIDMCPRunInStyles.cpp - text / story .kesRunInStyles: see KIDMCPRunInStyles.h for what is used and why.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDataBase.h"
#include "IDocument.h"
#include "IFrameList.h"
#include "IFrameListComposer.h"
#include "IRunInStylesUtils.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "IStyleGroupManager.h"
#include "ITextModel.h"
#include "ITextScriptUtils.h"
#include "IWaxStrand.h"
#include "RangeData.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"			// c_Text
#include "TextChar.h"				// kTextChar_CR
#include "TextID.h"					// IID_ICHARSTYLEGROUPMANAGER
#include "TextIterator.h"
#include "Utils.h"

#include "KIDMCPRunInStyles.h"
#include "KIDMCPScriptText.h"		// StoryAndRange - the story and the range a script object stands for
#include "KIDMCPScriptingDefs.h"

#include <algorithm>

namespace
{
	/** The story composed where an edit left it damaged: a nested line style's runs are counted in composed lines. */
	void ComposeIfDamaged(ITextModel* model)
	{
		InterfacePtr<IWaxStrand> strand(static_cast<IWaxStrand*>(model->QueryStrand(kFrameListBoss, IID_IWAXSTRAND)));
		InterfacePtr<IFrameList> frames(strand, UseDefaultIID());
		// Asked whatever the frame list says of its damage: inside an abortable step it says none after a frame was resized
		// (KIDMCPMissingGlyphs.cpp, StoryToRead).
		if (frames == nil)
			return;
		InterfacePtr<IFrameListComposer> composer(frames, UseDefaultIID());
		if (composer != nil)
			composer->RecomposeThruLastFrame();
	}

	/** Where the paragraph holding `at` begins: just after the return before it. */
	int32 ParagraphStart(ITextModel* model, int32 at)
	{
		if (at <= 0)
			return 0;
		TextIterator it(model, at - 1);
		for (int32 i = at - 1; i >= 0; --i, --it)
			if ((*it).GetValue() == kTextChar_CR)
				return i + 1;
		return 0;
	}

	/** Where the paragraph that begins at `start` ends: just after its return, or at the story's end. */
	int32 ParagraphEnd(ITextModel* model, int32 start, int32 total)
	{
		TextIterator it(model, start);
		for (int32 i = start; i < total; ++i, ++it)
			if ((*it).GetValue() == kTextChar_CR)
				return i + 1;
		return total;
	}

	/** [None]'s UID - the root character style a nested style may name: no style to report. */
	UID NoCharacterStyle(IDataBase* db)
	{
		InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
		if (doc == nil)
			return kInvalidUID;
		InterfacePtr<IStyleGroupManager> styles(doc->GetDocWorkSpace(), IID_ICHARSTYLEGROUPMANAGER);
		return (styles != nil) ? styles->GetRootStyleUID() : kInvalidUID;
	}
}	// anonymous namespace


ErrorCode KIDMCPRunInStyles::Get(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<ITextModel> model;
	int32 from = 0, to = 0;
	if (!KIDMCPScriptText::StoryAndRange(script, model, from, to))
	{
		why = "kesRunInStyles is read of a story or of text (a paragraph, a word, a character, app.selection[0])";
		return kFailure;
	}
	Utils<IRunInStylesUtils> utils;
	Utils<ITextScriptUtils> textScripts;
	IDataBase* const db = ::GetDataBase(model);
	if (!utils.Exists() || !textScripts.Exists() || db == nil)
	{
		why = "InDesign's run-in style utilities could not be had";
		return kFailure;
	}
	const UID none = NoCharacterStyle(db);
	// COMPOSING DIRTIES THE DOCUMENT: a read leaves a clean document clean (KIDMCPTableWhere's rule).
	IDataBase::SaveRestoreModifiedState keepClean(db);
	ComposeIfDamaged(model);
	const int32 total = model->TotalLength();
	from = std::max<int32>(from, 0);
	// NOT THE STORY'S OWN END (2026-11-10, kesOverrides's fix, made here too): the paragraph mark every text model ends in is
	//  nobody's text and the DOM never shows it - a run at the story's end is given as text up to it, not with it.
	to = std::min<int32>(to, total - 1);
	ScriptListData list;
	// Paragraph by paragraph, from the one the text begins in; each run where its paragraph puts it, clipped to the text.
	for (int32 start = ParagraphStart(model, from); start < to && start < total;)
	{
		// A run stops before the mark its story thread ends in (KIDMCPScriptText::ThreadTextEnd): the body's is the model's last
		// character only when the story has no table and no footnote (2026-12-19, a line style on the last paragraph of a story
		// with a table gave a text that was "no longer there").
		const int32 threadEnd = KIDMCPScriptText::ThreadTextEnd(model, start);
		const int32 end = ParagraphEnd(model, start, total);
		RunInStyleResults runs;
		int32 left = 0;
		utils->ParseParagraphForRunInStyles(model, start, nil, runs, &left, kFalse);
		int32 at = start;
		for (size_t i = 0; i < runs.size() && at < end; ++i)
		{
			const RunInStyleResult& run = runs[i];
			const int32 a = std::max(at, from), b = std::min(at + run.Length(), std::min(std::min(to, end), threadEnd));
			at += run.Length();
			if (a >= b)
				continue;
			ScriptListData styles;
			for (size_t k = 0; k < run.CharStyles().size(); ++k)
			{
				const UID style = run.CharStyles()[k];
				if (style == kInvalidUID || style == none)
					continue;
				InterfacePtr<IScript> styleScript(UIDRef(db, style), UseDefaultIID());
				if (styleScript != nil)
					styles.push_back(ScriptData(styleScript));
			}
			if (styles.empty())
				continue;
			InterfacePtr<IScript> text(textScripts->QueryTextObject(data->GetRequestContext(), model, RangeData(a, b), ScriptID(c_Text)));
			if (text == nil)
				continue;
			ScriptListData pair;
			pair.push_back(ScriptData(text));
			pair.push_back(ScriptData(styles));
			list.push_back(ScriptData(pair));
		}
		start = end;
	}
	data->AppendReturnData(script, ScriptID(p_KIDMCPRunInStyles), ScriptData(list));
	return kSuccess;
}

// End, KIDMCPRunInStyles.cpp.
