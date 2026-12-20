//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - run_extendscript trial=true. See KIDMCPTrial.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "ICommand.h"				// RefusesSave - the command's class
#include "ICommandSequence.h"		// IAbortableCmdSeq
#include "IDataBase.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "IHierarchy.h"
#include "IMasterSpreadList.h"
#include "IPageList.h"
#include "ISession.h"
#include "ISpreadList.h"
#include "IStoryList.h"
#include "ITextModel.h"
#include "IExtendScriptUtils.h"		// RunScriptInEngine - app.kesTrial's job (and RunScriptParams)
#include "IScriptCoreFunctor.h"		// a function handed to kesTrial - whose language's it is
#include "IScriptEngine.h"			// the engine of the script that called kesTrial
#include "IScriptError.h"			// what a Python function's failure said, on its request data
#include "IScriptRequestData.h"
#include "IScriptRunner.h"			// a Python function handed to kesTrial - called through its own language's runner
#include "ScriptReturnData.h"
#include "Utils.h"
#include "DocumentID.h"				// kSaveDocCmdBoss, kSaveAsDocCmdBoss, kSaveACopyCmdBoss - refused inside a step (RefusesSave)

// General includes:
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "PMString.h"

#include <algorithm>
#include <atomic>
#include <sstream>
#include <vector>

// Project includes:
#include "KIDMCPID.h"				// kKIDMCPPythonFunctorBoss - a Python function is its own language's to run
#include "KIDMCPCmdWatch.h"			// Quiet - app.kesTrial's job is not the calling script's work (RunForScript)
#include "KIDMCPCommandEvents.h"	// Recorded / ThrowAwaySince / Aborting - a trial's commands are not told (2026-11-17)
#include "KIDMCPTextEvents.h"		// TrialBegan / TrialAborting / TrialThrownAway / TrialKept - nor its text edits
#include "KIDMCPTextRead.h"			// WholeCodePoints
#include "KIDMCPTrial.h"

namespace
{
	const int kMostDocuments = 12;
	const long long kMostHashed = 3000000;		// characters hashed in all; past this a reading says it did not hash

	// WHAT THE DOCUMENT WATCH TOLD WHILE THE STEP WAS OPEN (NoteClosing). Main thread only: the watch takes a document's
	//  signals on the main thread alone (KIDMCPDocWatch), and a trial runs there.
	bool						gOpen = false;
	std::vector<std::string>	gClosed;
	std::atomic<int>			gSavesRefused(0);	// RefusesSave's count, taken by TakeSavesRefused (and by Finish)

	IDocumentList* QueryDocuments()
	{
		ISession* const session = GetExecutionContextSession();
		InterfacePtr<IApplication> application((session != nil) ? session->QueryApplication() : nil);
		return (application != nil) ? application->QueryDocumentList() : nil;
	}

	/** The open document whose database is db - compared, never followed. nil when none is. */
	IDocument* OpenDocumentOf(IDataBase* db)
	{
		InterfacePtr<IDocumentList> documents(QueryDocuments());
		for (int32 i = 0; documents != nil && i < documents->GetDocCount(); ++i)
		{
			IDocument* const doc = documents->GetNthDoc(i);
			if (doc != nil && ::GetDataBase(doc) == db)
				return doc;
		}
		return nil;
	}

	int ItemsOf(IDataBase* db, UID spread)
	{
		InterfacePtr<IHierarchy> spreadH(db, spread, UseDefaultIID());
		int n = 0;
		for (int32 l = 0; spreadH != nil && l < spreadH->GetChildCount(); ++l)
		{
			InterfacePtr<IHierarchy> layer(spreadH->QueryChild(l));
			if (layer != nil)
				n += layer->GetChildCount();
		}
		return n;
	}

	KIDMCPTrial::Reading Read(IDocument* doc, long long& hashedSoFar)
	{
		KIDMCPTrial::Reading r;
		IDataBase* const db = ::GetDataBase(doc);
		r.fDb = db;
		PMString name;
		doc->GetName(name);
		name.SetTranslatable(kFalse);
		r.fName = name.GetUTF8String();
		r.fModified = db->IsModified() != kFalse;
		InterfacePtr<IPageList> pages(doc, UseDefaultIID());
		r.fPages = (pages != nil) ? pages->GetPageCount() : -1;
		InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
		for (int32 s = 0; spreads != nil && s < spreads->GetSpreadCount(); ++s)
			r.fItems += ItemsOf(db, spreads->GetNthSpreadUID(s));
		InterfacePtr<IMasterSpreadList> masters(doc, UseDefaultIID());
		for (int32 m = 0; masters != nil && m < masters->GetMasterSpreadCount(); ++m)
			r.fItems += ItemsOf(db, masters->GetNthMasterSpreadUID(m));
		InterfacePtr<IStoryList> stories(doc, UseDefaultIID());
		unsigned long long hash = 1469598103934665603ULL;		// FNV-1a
		const int32 count = (stories != nil) ? stories->GetUserAccessibleStoryCount() : 0;
		r.fStories = count;
		for (int32 i = 0; i < count; ++i)
		{
			InterfacePtr<ITextModel> model(stories->GetNthUserAccessibleStoryUID(i), UseDefaultIID());
			if (model == nil)
				continue;
			r.fChars += model->TotalLength();
			if (hashedSoFar + model->TotalLength() > kMostHashed)
			{
				r.fHashed = false;
				continue;
			}
			std::vector<int32> cps;
			KIDMCPTextRead::WholeCodePoints(model, cps);
			hashedSoFar += static_cast<long long>(cps.size());
			for (size_t k = 0; k < cps.size(); ++k)
			{
				hash ^= static_cast<unsigned long long>(static_cast<uint32>(cps[k]));
				hash *= 1099511628211ULL;
			}
			hash ^= 0xFFULL;		// a story's end, so moving text between stories changes the hash
			hash *= 1099511628211ULL;
		}
		r.fHash = hash;
		r.fSeal = KIDMCPHistorySeal::Read(doc);
		return r;
	}

	bool SameSeal(const KIDMCPHistorySeal::Seal& a, const KIDMCPHistorySeal::Seal& b)
	{
		return a.fRead && b.fRead && a.fUndo == b.fUndo && a.fRedo == b.fRedo && a.fTopUndo == b.fTopUndo
			&& a.fTopRedo == b.fTopRedo;
	}

	/** What differs between two readings of one document, "" when nothing does. purged: a low-memory purge came in
		between - then an undo history that is only SHORTER (fewer undo steps, the redo as it was) is the purge's, said in
		trimmed and not counted. */
	std::string Differences(const KIDMCPTrial::Reading& a, const KIDMCPTrial::Reading& b, bool purged, std::string& trimmed)
	{
		std::ostringstream o;
		const char* sep = "";
		if (a.fPages != b.fPages)		{ o << sep << "pages " << a.fPages << " -> " << b.fPages; sep = ", "; }
		if (a.fItems != b.fItems)		{ o << sep << "top-level items " << a.fItems << " -> " << b.fItems; sep = ", "; }
		if (a.fStories != b.fStories)	{ o << sep << "stories " << a.fStories << " -> " << b.fStories; sep = ", "; }
		if (a.fChars != b.fChars)		{ o << sep << "characters " << a.fChars << " -> " << b.fChars; sep = ", "; }
		else if (a.fHashed && b.fHashed && a.fHash != b.fHash) { o << sep << "the text (same length, other characters)"; sep = ", "; }
		// INSIDE A SCRIPT THAT RUNS AS ONE UNDO STEP - a sample chosen on the menu, app.doScript(..., UndoModes.ENTIRE_SCRIPT) -
		//  THE OPEN STEP READS BY THE NAME OF THE SCRIPT THAT RAN IN IT LAST: the trial's own, until the outer script ends
		//  and its name stands again (measured 2026-11-14: "One Step" before the trial, "kesTrial" after it, "One Step"
		//  once the script had ended). The same steps under the trial's own name are no difference - nothing of the
		//  document is - and until that day kesTrial threw "could not be rolled back" in every such script: the What-If
		//  Demo, chosen on the menu.
		const bool underOwnName = a.fSeal.fRead && b.fSeal.fRead && a.fSeal.fUndo == b.fSeal.fUndo && a.fSeal.fRedo == b.fSeal.fRedo
			&& a.fSeal.fTopRedo == b.fSeal.fTopRedo && (b.fSeal.fTopUndo == "kesTrial" || b.fSeal.fTopUndo == "KIDMCP trial" || b.fSeal.fTopUndo == "KIDMCP read");
		if (!SameSeal(a.fSeal, b.fSeal) && !underOwnName)
		{
			std::ostringstream h;
			h << "undo history " << a.fSeal.fUndo << "/" << a.fSeal.fRedo << " -> " << b.fSeal.fUndo << "/" << b.fSeal.fRedo
			  << " (undo/redo steps)";
			const bool onlyShorter = a.fSeal.fRead && b.fSeal.fRead && b.fSeal.fUndo < a.fSeal.fUndo && b.fSeal.fRedo == a.fSeal.fRedo;
			if (purged && onlyShorter)
				trimmed = h.str();
			else
			{
				o << sep << h.str();
				sep = ", ";
			}
		}
		if (a.fModified != b.fModified)	{ o << sep << "modified " << (a.fModified ? "yes" : "no") << " -> " << (b.fModified ? "yes" : "no"); }
		return o.str();
	}
}

KIDMCPTrial::Before KIDMCPTrial::Take()
{
	Before out;
	out.fPurges = KIDMCPPurgeWatch::Now();
	long long hashed = 0;
	InterfacePtr<IDocumentList> documents(QueryDocuments());
	for (int32 i = 0; documents != nil && i < documents->GetDocCount() && i < kMostDocuments; ++i)
	{
		IDocument* const doc = documents->GetNthDoc(i);
		if (doc != nil)
			out.fDocs.push_back(Read(doc, hashed));
	}
	return out;
}

void KIDMCPTrial::NoteClosing(const std::string& name)
{
	if (gOpen)
		gClosed.push_back(name);
}

bool KIDMCPTrial::Step::Begin(std::string& why, const char* stepName)
{
	if (fSeq != nil)
	{
		why = "a trial's step is open already";
		return false;
	}
	// COMMANDS UNDER A SET GLOBAL ERROR END IN PROTECTIVE SHUTDOWN (CmdUtils.h) - so nothing is begun under one.
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this";
		return false;
	}
	IAbortableCmdSeq* const seq = CmdUtils::BeginAbortableCmdSeq(stepName);
	if (seq == nil)
	{
		why = "InDesign did not begin an abortable step";
		return false;
	}
	fName = stepName;
	PMString name(stepName);
	name.SetTranslatable(kFalse);
	seq->SetName(name);
	fSeq = seq;
	gClosed.clear();
	gSavesRefused = 0;
	gOpen = true;
	// What the command and text events record from here is the trial's (ThrownAway).
	fCommandMark = KIDMCPCommandEvents::Recorded();
	KIDMCPTextEvents::TrialBegan();

	// The kept states as the step begins - after this call's Prepare, so only what the trial itself replaces differs at
	// the end (KIDMCPTrial.h, the kept states).
	fKept.clear();
	InterfacePtr<IDocumentList> documents(QueryDocuments());
	for (int32 i = 0; documents != nil && i < documents->GetDocCount(); ++i)
	{
		IDocument* const doc = documents->GetNthDoc(i);
		IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
		if (db == nil)
			continue;
		Kept k;
		k.fDb = db;
		k.fModified = db->IsModified() != kFalse;
		PMString docName;
		doc->GetName(docName);
		docName.SetTranslatable(kFalse);
		k.fName = docName.GetUTF8String();
		fKept.push_back(k);
	}
	return true;
}

int KIDMCPTrial::Step::LetGoStatesTakenInside()
{
	int let = 0;
	for (size_t i = 0; i < fKept.size(); ++i)
	{
		const Kept& k = fKept[i];
		if (OpenDocumentOf(k.fDb) == nil)
			continue;		// gone - its states went with it at kBeforeCloseDoc
	}
	fKept.clear();
	return let;
}

bool KIDMCPTrial::StepOpen()
{
	return gOpen;
}

/** A save refused by the open step: counted, and the error set that the script's call fails with. */
static void RefuseTheSave()
{
	++gSavesRefused;
	// kFailure, the code the other refusals of this plug-in's give: ExtendScript reads it as an Error with these words (kCancel,
	//  2, read as a ReferenceError there - "a name was not recognised" - measured 2026-12-16).
	PMString words;
	words.SetUTF8String("kes: a save is refused inside a trial (trial=true, app.kesTrial) or a read (read_python, read_extendscript) - "
						"the step is thrown away, and a file written in it would hold a state that never stood. Save outside it.");
	words.SetTranslatable(kFalse);
	ErrorUtils::PMSetGlobalErrorCode(kFailure, &words);
}

bool KIDMCPTrial::RefusesSave(ICommand* cmd)
{
	if (!gOpen || cmd == nil)
		return false;
	const ClassID c = ::GetClass(cmd);
	if (c != kSaveDocCmdBoss && c != kSaveAsDocCmdBoss && c != kSaveACopyCmdBoss)
		return false;
	RefuseTheSave();
	return true;
}

bool KIDMCPTrial::RefusesSaveCall()
{
	if (!gOpen)
		return false;
	RefuseTheSave();
	return true;
}

int KIDMCPTrial::TakeSavesRefused()
{
	return gSavesRefused.exchange(0);
}

void KIDMCPTrial::Step::PutModifiedBack() const
{
	for (size_t i = 0; i < fKept.size(); ++i)
		if (!fKept[i].fModified && OpenDocumentOf(fKept[i].fDb) != nil)
			fKept[i].fDb->SetModified(kFalse);
}

bool KIDMCPTrial::Step::AnyGone(std::vector<std::string>* gone) const
{
	bool any = false;
	for (size_t i = 0; i < fKept.size(); ++i)
	{
		if (OpenDocumentOf(fKept[i].fDb) != nil)
			continue;
		any = true;
		if (gone != nil && std::find(gone->begin(), gone->end(), fKept[i].fName) == gone->end())
			gone->push_back(fKept[i].fName);
	}
	return any;
}

void KIDMCPTrial::Step::ThrownAway()
{
	KIDMCPCommandEvents::ThrowAwaySince(fCommandMark);
	KIDMCPTextEvents::TrialThrownAway();
}

ErrorCode KIDMCPTrial::Step::Abort(IAbortableCmdSeq* seq)
{
	KIDMCPCommandEvents::Aborting(true);
	KIDMCPTextEvents::TrialAborting();		// until ThrownAway: what the rollback tells of is not read as the trial's edit
	const ErrorCode aborted = CmdUtils::AbortCommandSequence(seq);
	KIDMCPCommandEvents::Aborting(false);
	return aborted;
}

void KIDMCPTrial::Step::Keep()
{
	IAbortableCmdSeq* const seq = fSeq;
	fSeq = nil;			// taken: the destructor has nothing left to close
	gOpen = false;
	gClosed.clear();
	if (seq == nil)
		return;
	(void)CmdUtils::EndCommandSequence(seq);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	fKept.clear();
	KIDMCPTextEvents::TrialKept();		// what the step did stands: its edits are told as they are
}

KIDMCPTrial::Step::~Step()
{
	if (fSeq == nil)
		return;
	// Finish never took it - an exception passed. Closed the safe way, without a report nobody would receive.
	(void)Discard();
}

bool KIDMCPTrial::Step::Discard()
{
	IAbortableCmdSeq* const seq = fSeq;
	fSeq = nil;
	gOpen = false;
	if (seq == nil)
		return false;
	const bool aborting = gClosed.empty() && !AnyGone(nil);
	if (aborting)
		(void)Abort(seq);
	else
		CmdUtils::EndCommandSequence(seq);
	gClosed.clear();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	if (aborting)
	{
		PutModifiedBack();
		(void)LetGoStatesTakenInside();
		ThrownAway();
	}
	else
	{
		fKept.clear();
		KIDMCPTextEvents::TrialKept();
	}
	return aborting;
}

std::string KIDMCPTrial::Step::Finish(const Before& was, bool noCommandRan, bool* allBack, bool forScript)
{
	if (allBack != nil)
		*allBack = false;		// true only where every document open before is measured to read as it did
	IAbortableCmdSeq* const seq = fSeq;
	fSeq = nil;			// taken: the destructor has nothing left to close
	gOpen = false;		// and nothing after this is the script's
	std::vector<std::string> gone;
	gone.swap(gClosed);
	const std::vector<Reading>& before = was.fDocs;
	std::ostringstream o;
	o << "\n\n---- TRIAL ----\n";
	// (2026-12-16) The saves refused inside it (RefusesSave) - said first: the script's call failed there.
	const int savesRefused = gSavesRefused.exchange(0);
	if (savesRefused > 0)
		o << "[!] SAVE REFUSED: " << savesRefused << " save(s) the script asked for (save, save as, save a copy) did not happen - "
			 "nothing is written to disk inside a trial, and the script's call failed there.\n";
	if (seq == nil)
		return o.str() + "(no step was open)";

	// The closes the watch told, and - as a second guard, should the watch not stand - a document of before no longer open.
	for (size_t i = 0; i < before.size(); ++i)
		if (OpenDocumentOf(before[i].fDb) == nil && std::find(gone.begin(), gone.end(), before[i].fName) == gone.end())
			gone.push_back(before[i].fName);
	(void)AnyGone(&gone);		// the documents Take did not read, too
	if (!gone.empty())
	{
		// Not aborted: the step can hold changes of a database that is gone (KIDMCPTrial.h). What the verify kept during
		//  it describes what now stands - kept.
		const ErrorCode ended = CmdUtils::EndCommandSequence(seq);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		fKept.clear();
		KIDMCPTextEvents::TrialKept();		// what the trial did stands: its edits are told as they are
		o << "[!] NOT ROLLED BACK: a document was closed during the trial (a revert closes and opens again):";
		for (size_t i = 0; i < gone.size(); ++i)
			o << (i > 0 ? ", \"" : " \"") << gone[i] << "\"";
		o << " - an abort reaching into a database that is gone is not known to be safe, so the step was ENDED instead: ";
		// WHAT STANDS DEPENDS ON WHO CALLED (measured 2026-12-12, from ExtendScript and from Python): the tool's trial answers,
		//  and the ended step stands; app.kesTrial fails, and what a scripting method that fails changed InDesign takes back -
		//  the documents still open read as before, their modified flag left set.
		if (forScript)
			o << "as this call fails, InDesign takes back what the function changed in the documents still open - they read as "
				 "before, and stay marked modified - and the closing stands.";
		else
			o << "what the script did stands, as one undo step named \"" << fName << "\" in each document it changed.";
		o << " A trial must leave every document open.";
		if (ended != kSuccess)
			o << "\n[!] InDesign answered the end with error " << ended << ".";
		return o.str();
	}

	const ErrorCode aborted = Abort(seq);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);		// cleared only after the abort put the documents back
	for (size_t i = 0; i < before.size(); ++i)
		if (!before[i].fModified)
			before[i].fDb->SetModified(kFalse);		// an abort leaves the flag set; a document clean before is clean again
	PutModifiedBack();		// and every other document open as the step began
	// The documents open as the step began, held past LetGoStatesTakenInside: one open now and not among them was opened or
	// made inside.
	std::vector<IDataBase*> openAtBegin;
	for (size_t i = 0; i < fKept.size(); ++i)
		openAtBegin.push_back(fKept[i].fDb);
	const int letGo = LetGoStatesTakenInside();
	ThrownAway();

	// THE SAME DOCUMENTS READ AGAIN, IN THE SAME ORDER (2026-12-12): the document list's order, and which twelve stand first
	//  in it, are not relied on - a document read before and not found among the first twelve now would have gone uncompared
	//  under a report that says each reads as it did.
	Before now;
	now.fPurges = KIDMCPPurgeWatch::Now();
	{
		long long hashed = 0;
		for (size_t i = 0; i < before.size(); ++i)
		{
			IDocument* const doc = OpenDocumentOf(before[i].fDb);
			if (doc != nil)
				now.fDocs.push_back(Read(doc, hashed));
		}
	}
	const std::vector<Reading>& after = now.fDocs;
	const uint32 purges = KIDMCPPurgeWatch::LowMemoryCountBetween(was.fPurges, now.fPurges);
	std::ostringstream wrong;
	std::ostringstream trimmedAll;
	for (size_t i = 0; i < before.size(); ++i)
	{
		for (size_t k = 0; k < after.size(); ++k)
		{
			if (after[k].fDb != before[i].fDb)
				continue;
			std::string trimmed;
			const std::string d = Differences(before[i], after[k], purges > 0, trimmed);
			if (!d.empty())
				wrong << "\n  \"" << before[i].fName << "\": " << d;
			if (!trimmed.empty())
				trimmedAll << "\n  \"" << before[i].fName << "\": " << trimmed;
		}
	}
	std::ostringstream opened;
	int unread = 0;		// open as the step began, and not among the documents read
	{
		InterfacePtr<IDocumentList> documents(QueryDocuments());
		for (int32 i = 0; documents != nil && i < documents->GetDocCount(); ++i)
		{
			IDocument* const doc = documents->GetNthDoc(i);
			IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
			if (db == nil)
				continue;
			bool read = false;
			for (size_t k = 0; k < before.size() && !read; ++k)
				read = (before[k].fDb == db);
			if (read)
				continue;
			if (std::find(openAtBegin.begin(), openAtBegin.end(), db) != openAtBegin.end())
			{
				++unread;
				continue;
			}
			PMString docName;
			doc->GetName(docName);
			docName.SetTranslatable(kFalse);
			opened << (opened.tellp() > 0 ? ", \"" : "\"") << docName.GetUTF8String() << "\"";
		}
	}
	if (allBack != nil)
		*allBack = wrong.str().empty();
	if (!wrong.str().empty())
		o << "[!] NOT AS IT WAS after the rollback:" << wrong.str()
		  << "\nThe abort did not reach these changes (a step the script itself closed inside, or something an abort does not undo).";
	else if (noCommandRan)
		// (2026-11-01, the audit: a script that only read was told its changes were thrown away, and "the report above is what the script WOULD have changed" stood over no report.)
		o << "NOTHING TO ROLL BACK: the script ran no command - it only read.";
	else if (before.empty())
		o << "ROLLED BACK: the step was thrown away. No document was open before the trial, so none was compared (an "
			 "application setting the script changed comes back with the step - measured for find/change's).";
	else
		o << "ROLLED BACK: the script's changes were thrown away - each of the " << before.size() << " document(s) open "
		  << "before reads as it did (pages, top-level items, stories, every character, the undo history, the modified flag). "
			 "The report above is what the script WOULD have changed.";
	if (aborted != kSuccess)
		o << "\n[!] InDesign answered the abort with error " << aborted << ".";
	if (letGo > 0)
		o << "\n[i] the state the verify kept during the trial (the next call's \"before\") described what the abort threw "
			 "away - let go; the next call reads the document afresh.";
	if (trimmedAll.tellp() > 0)
		o << "\n[i] InDesign purged memory at a LOW-MEMORY level during the trial (" << KIDMCPPurgeWatch::LowMemoryBetween(was.fPurges, now.fPurges)
		  << ") - that drops the oldest undo steps of every open document, trial or not; the shorter history is the "
			 "purge's:" << trimmedAll.str();
	if (opened.tellp() > 0)
		o << "\n[i] opened or made during the trial and still open (opening a document is not undone): " << opened.str();
	if (unread > 0)
		o << "\n[i] " << unread << " more document(s) were open before the trial - " << before.size() << " are read and compared; the "
			 "others went back with the same step and their modified flag was put back, and they were not compared.";
	for (size_t i = 0; i < before.size(); ++i)
		if (!before[i].fHashed)
		{
			o << "\n[i] the text of \"" << before[i].fName << "\" is too long to compare character by character - its length is "
				 "compared.";
			break;
		}
	return o.str();
}

namespace
{
/* The job's value with every object in it (a page item, a list of them) put as null, lists and records walked: what is
   handed back after the step is gone holds no reference into it. A stream goes the same way. */
ScriptData PlainValue(const ScriptData& v)
{
	switch (v.GetType())
	{
		case ScriptData::s_object:
		case ScriptData::s_objectlist:
		case ScriptData::s_stream:
			return ScriptData((IScript*) nil);
		case ScriptData::s_list:
		{
			ScriptListData list, plain;
			if (v.GetList(list) == kSuccess)
				for (size_t i = 0; i < list.size(); ++i)
					plain.push_back(PlainValue(list[i]));
			return ScriptData(plain);
		}
		case ScriptData::s_record:
		{
			ScriptRecordData record, plain;
			if (v.GetRecord(record) == kSuccess)
				for (size_t i = 0; i < record.size(); ++i)
					plain.push_back(ScriptIDValuePair(record[i].Key(), PlainValue(record[i].Value())));
			return ScriptData(plain);
		}
		default:
			return v;
	}
}

/* A TRIAL block's verdict - what went wrong, for the exception's text: its first line, and for "NOT AS IT WAS" the lines
   under it too, which say what differs in which document (2026-11-14: the exception read "NOT AS IT WAS after the
   rollback:" and stopped at the colon - what was not as it was stood on the next line). On one line: an alert shows it. */
std::string Verdict(const std::string& report)
{
	const std::string::size_type at = report.find("[!]");
	if (at == std::string::npos)
		return report;
	std::string::size_type end = report.find('\n', at);
	const std::string::size_type listEnd = report.find("\nThe abort did not reach", at);
	if (listEnd != std::string::npos)
		end = listEnd;
	std::string said = report.substr(at, end == std::string::npos ? std::string::npos : end - at);
	for (std::string::size_type n = said.find('\n'); n != std::string::npos; n = said.find('\n', n))
	{
		std::string::size_type after = n + 1;
		while (after < said.size() && said[after] == ' ')
			++after;
		said.replace(n, after - n, " ");
	}
	return said;
}

}	// anonymous namespace

ErrorCode KIDMCPTrial::RunForScript(IScriptRequestData* data, const ScriptData& job, ScriptData& outValue, std::string& why)
{
	if (gOpen)
	{
		why = "a trial is running already, and a trial cannot hold another";
		return kFailure;
	}
	if (job.GetType() != ScriptData::s_function && job.GetType() != ScriptData::s_string)
	{
		why = "give a function, or a script's text";
		return kInvalidParameterError;
	}
	// The job is run by ExtendScript's own door below, which takes a function of ExtendScript's or a script's text. A function
	// of a Python script's is its own language's (kKIDMCPPythonFunctorBoss): called through that language's runner, inside
	// the same abortable step (RunPythonFunction - 2026-11-22, D11: until then it was refused, and a Python script had no
	// trial at all - run_python's trial= is a tool's argument, which a .py of the Scripts panel cannot have).
	// The job runs where it was written: a function belongs to the engine of the script that called.
	PMString engine;
	{
		InterfacePtr<IScriptEngine> scriptEngine(data != nil ? data->GetRequestContext().QueryScriptEngine() : nil);
		if (scriptEngine == nil)
		{
			why = "the engine of the script that called could not be found";
			return kFailure;
		}
		engine = scriptEngine->GetName();
	}
	Utils<IExtendScriptUtils> esUtils;
	if (!esUtils.Exists())
	{
		why = "the ExtendScript utilities could not be reached";
		return kFailure;
	}

	const Before before = Take();
	// THE JOB'S COMMANDS ARE NOT THE CALLING SCRIPT'S (2026-11-03, the sweep "would the DOM additions mislead the caller?"):
	//  a job that set a fill and replaced a story's text, rolled back, left the script's answer saying "2 object(s) touched ...
	//  Story in "SW_MARK" by Replace Text, TextFrame "SW_MARK" by Apply Attribute" and "pages touched: p.2" - true of commands
	//  that no longer stand, and read as the script having changed that frame. The command watch and the dirty watch are quiet
	//  while the step is open (KIDMCPKeep and the task-start store quiet the same pair); run_extendscript trial=true does not
	//  come here and keeps its report - there it is the point ("what the script WOULD have changed").
	//  WHEN THE STEP IS ENDED INSTEAD OF ABORTED (a document closed inside) these two did not see the job's commands - and
	//   what they would have told does not stand either: this method then fails, and InDesign takes back what a method that
	//   fails changed in the documents still open (measured 2026-12-12 in both languages; their modified flag stays set).
	//   The exception says so in words (Finish, forScript).
	KIDMCPCmdWatch::Quiet quietCommands;
	Step step;
	if (!step.Begin(why))
		return kFailure;

	ScriptRecordData arguments;
	ScriptData result;
	PMString errorString;
	PMString undoName("kesTrial");
	undoName.SetTranslatable(kFalse);
	// ONE ENTIRE_SCRIPT STEP INSIDE THE ABORTABLE ONE, as run_extendscript trial=true runs a script (KIDMCPTrial.h: undo()
	//  and redo() are refused inside it, and the abort takes it back with the rest). No alert: an error comes back as text.
	const ErrorCode ran =
		esUtils->RunScriptInEngine(engine, job, arguments, result, errorString,
									 kFalse /*showErrorAlert*/, kFalse /*invokeDebugger*/,
									 RunScriptParams::kUndoEntireScript, undoName);
	// The references let go before the abort (RunForScript's comment in the header).
	ScriptData plain = PlainValue(result);
	result = ScriptData();

	bool allBack = false;
	const std::string report = step.Finish(before, false, &allBack, true /*forScript*/);
	if (!allBack)
	{
		why = "the trial could not be rolled back: " + Verdict(report);
		return kFailure;
	}
	if (ran != kSuccess || !errorString.IsEmpty())
	{
		errorString.SetTranslatable(kFalse);
		std::ostringstream o;
		o << "the job threw (its changes were thrown away all the same): ";
		if (errorString.IsEmpty())
			o << "error " << ran;
		else
		{
			// The job's own words, without the engine's "Uncaught JavaScript exception: " before them (2026-11-03, the DOM
			// dogfood: a catch read e.message as that prefix and then "stop here", the words the job threw).
			std::string said = errorString.GetUTF8String().c_str();
			const std::string engineSays = "Uncaught JavaScript exception: ";
			if (said.compare(0, engineSays.size(), engineSays) == 0)
				said.erase(0, engineSays.size());
			o << said;
		}
		why = o.str();
		return kFailure;
	}
	outValue = plain;
	return kSuccess;
}

ErrorCode KIDMCPTrial::RunPlain(IScriptRequestData* data, const ScriptData& job, const PMString& undoName, ScriptData& outValue,
								 std::string& why)
{
	if (job.GetType() != ScriptData::s_function && job.GetType() != ScriptData::s_string)
	{
		why = "give a function, or a script's text";
		return kInvalidParameterError;
	}
	PMString engine;
	{
		InterfacePtr<IScriptEngine> scriptEngine(data != nil ? data->GetRequestContext().QueryScriptEngine() : nil);
		if (scriptEngine == nil)
		{
			why = "the engine of the script that called could not be found";
			return kFailure;
		}
		engine = scriptEngine->GetName();
	}
	Utils<IExtendScriptUtils> esUtils;
	if (!esUtils.Exists())
	{
		why = "the ExtendScript utilities could not be reached";
		return kFailure;
	}
	ScriptRecordData arguments;
	ScriptData result;
	PMString errorString;
	// ONE STEP (KIDMCPTrial.h says what the calling script's own undo did, and why the FAST entire-script mode).
	const ErrorCode ran =
		esUtils->RunScriptInEngine(engine, job, arguments, result, errorString, kFalse /*showErrorAlert*/, kFalse /*invokeDebugger*/,
								   RunScriptParams::kFastUndoEntireScript, undoName);
	if (ran != kSuccess || !errorString.IsEmpty())
	{
		errorString.SetTranslatable(kFalse);
		std::string said = errorString.GetUTF8String().c_str();
		const std::string engineSays = "Uncaught JavaScript exception: ";
		if (said.compare(0, engineSays.size(), engineSays) == 0)
			said.erase(0, engineSays.size());
		if (said.empty())
		{
			std::ostringstream o;
			o << "the function failed: error " << ran;
			said = o.str();
		}
		why = said;
		// kFailure, as RunForScript: handed the engine's own code, ExtendScript threw the words as a bare string (measured
		// 2026-11-28: typeof e "string", e.message undefined).
		return kFailure;
	}
	outValue = result;
	return kSuccess;
}

// End, KIDMCPTrial.cpp.
