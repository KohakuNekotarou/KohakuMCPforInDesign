//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KIDMCPCommandEvents.cpp - the command event: see KIDMCPCommandEvents.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"			// kQuitting - nothing told on the way out
#include "ICallbackTimer.h"			// the dispatch at the next idle (memory icallbacktimer)
#include "ICommand.h"
#include "IDataBase.h"
#include "IIdleTask.h"				// kEndOfTime - what a one-shot callback MUST return
#include "IIdleTaskMgr.h"			// AtTheTop - a modal dialog, a menu or a drag in the event loop's state
#include "IObserver.h"
#include "IPageList.h"				// GetPageString - the page an object was on (Before)
#include "IProgressBarManager.h"	// AtTheTop - a progress bar's loop (an export in the middle of its pages)
#include "IScriptEngine.h"			// ScriptRunning - each engine of the ExtendScript manager
#include "IScriptManager.h"
#include "IScriptRunner.h"			// IsScriptRunning
#include "IScriptUtils.h"			// QueryScriptManager
#include "ISession.h"				// GetExecutionContextSession
#include "ITextModel.h"				// KindOf - a story
#include "INewTableCmdData.h"		// a new table's command (Made)
#include "IUIDData.h"				// ... and the object its own data names
#include "IScript.h"
#include "IScriptEventTarget.h"
#include "IScriptMutationData.h"	// InitMutationEventCallback - the event is InDesign's own MutationEvent
#include "IScriptRequestData.h"
#include "ISubject.h"
#include "ICommandProcessor.h"		// the command processor's subject - where an undo and a redo are told (2026-11-16)
#include "IDocument.h"				// KIDMCPHistorySeal::Read - a document's undo history
#include "IIntData.h"				// a kesOnCommand job's number, on its functor
#include "IScriptCoreFunctor.h"		// a kesOnCommand job: the function its listener holds, and the person's
#include "IScriptEventListener.h"	// ... the application's listeners looked through (Prune)
#include "IScriptError.h"			// ... what InDesign's addEventListener answered
#include "IScriptRequestHandler.h"	// ... its listener made by InDesign's own addEventListener
#include "ITableModelList.h"		// a story's tables - what a new table's story gained (ResolveTables)
#include "ITableModel.h"
#include "ITableUtils.h"			// CreateTableScriptObject - a table's scripting object (TableScript)

// General includes:
#include "CObserver.h"
#include "CPMUnknown.h"				// the job's functor
#include "FileUtils.h"				// SysFileToPMString - the script file that watched (Caller)
#include "KIDMCPDomRequest.h"		// AskedOf - a Python script's request (Caller)
#include "GenericID.h"				// kNewObjectStyleCmdBoss / kObjectStyleBoss - a new object style (Made)
#include "ScriptingID.h"			// e_AddEventListener / p_EventType / p_Handler
#include "TextID.h"					// IID_INEWLYCREATEDSTYLE - a new paragraph or character style (Made)
#include "CmdUtils.h"				// ProcessScheduledCmds - what a listener asked for, done before the next event
#include "KIDMCPRepeatControl.h"	// NoteCommandEnded - a style a person applied, for the recent actions (2026-11-17; both editions since 2026-12-13)
#include "CommandID.h"				// IID_ICOMMANDMGR, kBeforeDoMessageBoss, kAfterDoMessageBoss
#include "CreateObject.h"			// ::CreateObject - the timer
#include "ErrorUtils.h"
#include "IDThreadingPrimitives.h"	// IDThreading::IsMainThreadDomain
#include "JavaScriptID.h"			// kJavaScriptMgrBoss - the ExtendScript manager (ScriptRunning)
#include "PersistUtils.h"			// ::GetDataBase, ::GetClass
#include "ScriptData.h"
#include "ShuksanID.h"				// kCallbackTimerBoss, IID_ICALLBACKTIMER
#include "SpreadID.h"				// kPageBoss - KindOf / PageOf
#include "TablesID.h"				// IID_INEWTABLECMDDATA, kTableModelBoss
#include "UIDList.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

// Project includes:
#include "KIDMCPCmdNames.h"			// a command boss's name by its ClassID
#include "KIDMCPCommandEvents.h"
#include "KIDMCPCrossing.h"			// DispatchScope - a dispatch counted as a call is; MainThreadDepth
#include "KIDMCPHistorySeal.h"		// a document's undo history read, and which one a step's undo or redo moved
#include "KIDMCPID.h"
#include "KIDMCPModals.h"			// DialogHoldsUser - AtTheTop
#include "KIDMCPScriptingDefs.h"
#include "KIDMCPTextEvents.h"		// HistoryIs - an undo or a redo under way, for kesAfterTextChange
#include "KIDMCPTouchedPages.h"		// ShapeWord / NameOf / LabelOf / PageOfItem - what an object was (Before)

namespace
{
const size_t kMaxItems = 200;		// of one command's item list, kept
const size_t kMaxPending = 2000;	// commands waiting to be told, per document (a script that runs a million is told the first)

/* ONE OBJECT AS IT WAS WHEN A COMMAND BEGAN (2026-11-10: a Delete names no object after it, and nothing of
   what went is left to ask): Document.kesLastCommand[3]. Read at the command's Before Do - all of it only when no command is running
   on any document (the outermost one); for a command inside another, the id alone: reading then can catch the model half made.
   */
struct Before
{
	uint32		fId;
	std::string	fKind;		// Rectangle, TextFrame, Group, Page, Story ... - "" when not read, or not known
	std::string	fName;		// pageItem.name
	std::string	fLabel;		// the Script Label panel's label
	std::string	fPage;		// the page's label (its name in the Pages panel) - "" on the pasteboard
	Before() : fId(0) {}
};

/* WHAT A COMMAND MADE (2026-11-15): the ids of the objects made while it ran - each the item list of a kNewUIDCmdBoss that
   finished inside it - and what the new-table commands inside it named in their own IUIDData, each taken as made only when it
   IS a table (LastCommand: its class). Of the document's own database; compared, never followed.
   NOTHING IS LOOKED UP BY A PLACE IN THE TEXT WHEN THE EVENT IS TOLD: a new table's command says the story and the place it
    puts the table at, but by the time the value is read that place holds another table - a second one put there - or none
    (text put before it).
   (2026-11-16, measured with a probe: a new table, a new paragraph, character or object style told nothing in [2] or [4])
    What the command's own data names, each taken only when it IS the kind made (fNamed: a style's IID_INEWLYCREATEDSTYLE -
    kUIDDataImpl in the live dump - is taken as is; an object style's and a table's IUIDData only as a kObjectStyleBoss / a
    kTableModelBoss); and a new table: the tables of the story it goes into, taken when the command begins (its outermost Before
    Do, in Heard), against the story's tables once it is done (ResolveTables) - its place in the text was tried first and found
    no table (measured: GetTableModel at INewTableCmdData's index, at the After Do and at the dispatch alike). */
struct Made
{
	std::vector<uint32>						fIds;
	std::vector<std::pair<uint32, uint32> >	fNamed;		// (uid, the class it must be)
	std::vector<std::pair<uint32, std::vector<uint32> > >	fStories;	// (a story a table goes into, its tables before)
};

/* One command, as its After Do had it. */
struct Told
{
	std::string			fClass;		// kApplyObjectStyleCmdBoss, or its number
	std::string			fName;		// InDesign's own name for it, untranslated
	IDataBase*			fItemsDb;	// the item list's database - compared, never followed
	std::vector<uint32>	fItems;
	std::vector<Before>	fBefore;	// its objects as they were when it began (Before)
	Made				fMade;		// what was made while it ran
	std::vector<std::string> fFor;	// the watched names it is told for (2026-11-16 - the value's [5]; what a job is matched by)
	uint64				fSeq;		// its place among every one recorded (gRecorded) - what a step thrown away takes (ThrowAwaySince)
	Told() : fItemsDb(nil), fSeq(0) {}
};

/* A command between its Before Do and its After Do, its objects taken - matched by the command (compared, never followed). */
struct Opening
{
	const void*			fCmd;
	std::vector<Before>	fBefore;
	Made				fMade;		// what the commands that finished inside it made, so far
	Opening() : fCmd(nil) {}
};

struct DocState
{
	int32				fDepth;		// Before Do minus After Do, never below 0
	std::vector<Told>	fPending;	// recorded, not yet told (kMaxPending at most - past it a command is not told)
	Told				fLast;		// what the last event told
	bool				fToldAny;
	uint64				fSerial;	// which document this is - its address can be the next one's (Dispatch)
	std::vector<Opening> fOpen;		// watched commands begun and not yet done, innermost last (kMaxOpen at most)
	KIDMCPHistorySeal::Seal fSeal;	// its undo history where the last operation of the history ended (while undo or redo is watched)
	DocState() : fDepth(0), fToldAny(false), fSerial(0) {}
};

const size_t kMaxOpen = 64;			// commands begun inside one another whose objects are kept until they are done

/* Who watches a name (2026-11-16 - kesWatchedCommands' third part): the engine the call came from, the script file running in it
   ("" for a script with no file) and the kesOnCommand job it belongs to (0: kesWatchCommand's own). */
struct Registrant
{
	std::string	fEngine;
	std::string	fFile;
	int32		fJob;
	Registrant() : fJob(0) {}
};

/* A kesOnCommand job (2026-11-16): the names its function is called for, and that function (held - AddRef'd). */
struct Job
{
	std::vector<std::string>	fNames;
	IScriptCoreFunctor*			fHandler;
	Job() : fHandler(nil) {}
};

// Main thread only (every caller is), so plain statics are enough.
std::map<IDataBase*, DocState>	gDocs;
std::map<std::string, std::vector<Registrant> >	gWatched;	// name -> who watches it, oldest first; "*" = every outer command
std::map<int32, Job>			gJobs;			// kesOnCommand's, by number
int32							gNextJob = 0;	// the last number given
const Told*						gTelling = nil;	// the command told now - set by Dispatch around each event (CallJob)
bool							gFollowing = false;	// the history observer is on the command processor's subject (FollowHistory)
bool							gShutDown = false;	// Shutdown came: the observer is not put on again by a document attached after it
int32							gRedoLooks = 0;	// a redo told by its message, its step not back yet: the looks left (KIDMCPHistoryObserver)
bool							gUndoing = false;	// an undo or a redo of the history in the middle of its operation (+27 / +28 until +30)
bool							gMarksInside = false;	// the same, kept whether or not steps are followed - the marks' (HistoryMoved)
bool							gFollowingSteps = false;	// undo or redo watched: the seals kept and each step told (FollowHistory)
// A STEP THROWN AWAY (2026-11-17 - the header): the history's operations, +30 ... +31, counted; one with nothing between them is a
//  step InDesign rolled back as it ended, and what was recorded since the last end (gStood) is not told.
uint64							gRecorded = 0;		// commands (and undos, redos) recorded so far - each Told's fSeq
uint64							gStood = 0;			// those up to here were recorded before an end of the history that stood
int32							gEnds = 0;			// +30 seen and its +31 not yet
bool							gEndHeld = false;	// something came between this operation's +30 and its +31
bool							gAborting = false;	// a trial's abort is on (Aborting): its end is the trial's to say
const int32						kRedoLooks = 8;
bool							gDispatching = false;
ICallbackTimer*					gTimer = nil;	// owned; let go in the callback, or at Shutdown
uint64							gSerial = 0;	// the last DocState::fSerial given
const uint32					kLaterMs = 150;	// how soon the timer looks again while the main thread is not at the top (AtTheTop)

DocState* StateOf(IDataBase* db)
{
	std::map<IDataBase*, DocState>::iterator it = gDocs.find(db);
	return (it != gDocs.end()) ? &it->second : nil;
}

std::string U8(const PMString& s)
{
	PMString copy(s);
	copy.SetTranslatable(kFalse);
	return copy.GetUTF8String().c_str();
}

PMString AsPM(const std::string& s)
{
	PMString text;
	text.SetUTF8String(s);
	text.SetTranslatable(kFalse);
	return text;
}

std::string ClassName(uint32 classID)
{
	if (const char* const name = KIDMCPCmdNames::Find(classID))
		return name;
	char hex[16];
	std::snprintf(hex, sizeof(hex), "0x%x", static_cast<unsigned>(classID));
	return hex;
}

bool IsWatched(const std::string& name)
{
	std::map<std::string, std::vector<Registrant> >::const_iterator it = name.empty() ? gWatched.end() : gWatched.find(name);
	return it != gWatched.end() && !it->second.empty();
}

/* Whether a command is one to tell of - asked at its Before Do and again at its After Do, the same test. outer = not inside another
   command of this document. * IS THE COMMANDS THAT MAKE AN UNDO STEP OF THEIR OWN (2026-11-09, after the dogfood:
   four edits came as ten): kRegularUndo (ICommand.h - such a command must have a name, for the undo menu), not the bookkeeping that is
   undone with another step (kAutoUndo - MarkXRefs, Item XP Changed) nor a command of the screen; and a nameless one is left out too -
   measured: kNewUIDCmdBoss and kAttachStoryAndFrameListCmdBoss answer kRegularUndo with no name, inside a script statement's own step
   (an undo step's command has a name for the undo menu - ICommand.h). */
bool WouldTell(ICommand* cmd, bool outer, std::string& cls, std::string& named, std::vector<std::string>* toldFor = nil)
{
	cls = ClassName(::GetClass(cmd).Get());
	PMString name;
	cmd->GetName(&name);
	named = U8(name);
	// The watched names it answers to (2026-11-16 - the value's [5], and what a kesOnCommand job is matched by).
	std::vector<std::string> names;
	if (IsWatched(cls))
		names.push_back(cls);
	if (named != cls && IsWatched(named))
		names.push_back(named);
	if (outer && IsWatched("*") && cmd->GetUndoability() == ICommand::kRegularUndo && !named.empty())
		names.push_back("*");
	const bool tell = !names.empty();
	if (toldFor != nil)
		toldFor->swap(names);
	return tell;
}

/* No command running on any document: a Before Do now is the outermost one (asked before it is counted). */
bool NoCommandRunning()
{
	for (std::map<IDataBase*, DocState>::const_iterator it = gDocs.begin(); it != gDocs.end(); ++it)
		if (it->second.fDepth > 0)
			return false;
	return true;
}

/* What an object is, in the DOM's word where this plug-in knows it: the shape (KIDMCPTouchedPages::ShapeWord), a page, a story. */
std::string KindOf(IDataBase* db, UID uid)
{
	const std::string shape = KIDMCPTouchedPages::ShapeWord(db, uid);
	if (!shape.empty())
		return shape;
	if (db->GetClass(uid) == kPageBoss)
		return "Page";
	InterfacePtr<ITextModel> model(db, uid, UseDefaultIID());
	return (model != nil) ? "Story" : std::string();
}

/* The label of the page an object is on (itself, for a page) - "" off the pages. */
std::string PageOf(IDataBase* db, UID uid)
{
	const UID page = (db->GetClass(uid) == kPageBoss) ? uid : KIDMCPTouchedPages::PageOfItem(db, uid);
	if (page == kInvalidUID)
		return std::string();
	InterfacePtr<IPageList> pages(db, db->GetRootUID(), UseDefaultIID());
	if (pages == nil)
		return std::string();
	PMString label;
	pages->GetPageString(page, &label, kFalse /*no section name*/, kFalse);
	label.SetTranslatable(kFalse);
	return label.GetUTF8String().c_str();
}

/* A command's objects as they are now - its Before Do. read: all of each (the outermost command, its items in this document); else
   the id alone. */
void TakeBefore(IDataBase* db, ICommand* cmd, bool read, std::vector<Before>& out)
{
	const UIDList* const items = cmd->GetItemList();
	if (items == nil)
		return;
	read = read && items->GetDataBase() == db;
	for (int32 i = 0; i < items->Length() && out.size() < kMaxItems; ++i)
	{
		Before b;
		const UID uid = items->At(i);
		b.fId = uid.Get();
		if (read && db->IsValidUID(uid))
		{
			b.fKind = KindOf(db, uid);
			b.fName = KIDMCPTouchedPages::NameOf(db, uid);
			b.fLabel = KIDMCPTouchedPages::LabelOf(db, uid);
			b.fPage = PageOf(db, uid);
		}
		out.push_back(b);
	}
}

void Dispatch();
void Book(uint32 msecs = 0);

/* A TABLE'S SCRIPTING OBJECT (2026-11-17 - cmdevents2 made-table told no table with every step of finding it right, measured):
   kTableModelBoss holds no IScript of its own; the DOM's Table is a proxy. Made by InDesign's own door for it -
   ITableUtils::CreateTableScriptObject. (another plug-in's way for a label's write - IScriptUtils::CreateProxyScriptObject of a
   kScriptTableRefBoss under the story, its table set - reached the script and answered "Object is invalid" to every property:
   measured.) nil = none. */
IScript* TableScript(IDataBase* db, UID uid, const EngineContext& context)
{
	InterfacePtr<ITableModel> table(db, uid, UseDefaultIID());
	Utils<ITableUtils> utils;
	if (table == nil || !utils.Exists())
		return nil;
	return utils->CreateTableScriptObject(context, table);
}

/* What was made, as the DOM has it: a table's proxy (TableScript), every other object's own IScript. A new reference, or nil. */
IScript* MadeScript(IDataBase* db, UID uid, const EngineContext& context)
{
	if (db->GetClass(uid) == kTableModelBoss)
		return TableScript(db, uid, context);
	InterfacePtr<IScript> own(db, uid, UseDefaultIID());
	return own.forget();
}

/* The tables a story holds now, by UID (ITableModelList - kTextStoryBoss). */
std::vector<uint32> TablesOf(IDataBase* db, UID story)
{
	std::vector<uint32> out;
	if (db == nil || !db->IsValidUID(story))
		return out;
	InterfacePtr<ITableModelList> list(db, story, UseDefaultIID());
	for (int32 i = 0; list != nil && i < list->GetModelCount(); ++i)
		out.push_back(list->GetNthModelUID(i).Get());
	return out;
}

/* A NEW TABLE BY WHAT ITS STORY GAINED (2026-11-16 - Made): the story's tables when the command began (its outermost Before Do,
   in Heard) against its tables now - read at this document's next outermost Before Do (before anything else is done
   to it) or by the dispatch (last: the event is told now). A story that has gained nothing yet is kept for the next look, but
   not past the dispatch. */
void ResolveTables(IDataBase* db, Made& made, bool last)
{
	std::vector<std::pair<uint32, std::vector<uint32> > > left;
	for (size_t i = 0; i < made.fStories.size(); ++i)
	{
		const std::vector<uint32> now = TablesOf(db, UID(made.fStories[i].first));
		const std::vector<uint32>& before = made.fStories[i].second;
		bool gained = false;
		for (size_t k = 0; k < now.size(); ++k)
		{
			bool had = false;
			for (size_t j = 0; !had && j < before.size(); ++j)
				had = before[j] == now[k];
			if (had || db->GetClass(UID(now[k])) != kTableModelBoss)
				continue;
			gained = true;
			if (made.fIds.size() < kMaxItems)
				made.fIds.push_back(now[k]);
		}
		if (!gained && !last)
			left.push_back(made.fStories[i]);
	}
	made.fStories.swap(left);
}

/* Who called (2026-11-16 - kesWatchedCommands' third part): the engine's name and the script file running in it. */
Registrant Caller(IScriptRequestData* data)
{
	Registrant r;
	InterfacePtr<IScriptEngine> engine(data != nil ? data->GetRequestContext().QueryScriptEngine() : nil);
	if (engine == nil)
		return r;
	// (2026-11-22, D8 of the two-language run) A Python script's request is asked in ExtendScript's default engine's context
	//  (KIDMCPPythonLang's QueryDomEngine): its engine's name said every Python caller was "main", and kesUnwatchCommand's
	//  "the caller's own first" could not tell a .py from a script of main. While a request of Python's is being handled in
	//  that engine, the caller is Python - its file the .py its runner runs (none: a script given as text, run_python's).
	if (KIDMCPDomRequest::AskedOf(engine))
	{
		r.fEngine = "Python";
		Utils<IScriptUtils> utils;
		InterfacePtr<IScriptManager> manager(utils.Exists() ? utils->QueryScriptManager(kKIDMCPPythonMgrBoss) : nil);
		InterfacePtr<IScriptRunner> pythonRunner(manager, UseDefaultIID());
		IDFile pyFile;
		if (pythonRunner != nil && pythonRunner->GetRunningScriptFile(pyFile) == kSuccess)
			r.fFile = U8(FileUtils::SysFileToPMString(pyFile));
		return r;
	}
	r.fEngine = U8(engine->GetName());
	InterfacePtr<IScriptRunner> runner(engine, UseDefaultIID());
	IDFile file;
	if (runner != nil && runner->GetRunningScriptFile(file) == kSuccess)
		r.fFile = U8(FileUtils::SysFileToPMString(file));
	return r;
}

/* The context of the Python language's engine (KIDMCPPythonLang): a functor that carries it is called back through that
   language's runner - this plug-in's own. */
bool PythonContext(EngineContext& out)
{
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptManager> manager(utils.Exists() ? utils->QueryScriptManager(kKIDMCPPythonMgrBoss) : nil);
	InterfacePtr<IScriptEngine> engine(manager, UseDefaultIID());
	if (engine == nil)
		return false;
	out = engine->GetRequestContext();
	return true;
}

/* The job a functor of this plug-in's stands for - false for any other function. */
bool JobNumber(const IScriptCoreFunctor* function, int32& number)
{
	if (function == nil || ::GetClass(function) != kKIDMCPCommandJobBoss)
		return false;
	InterfacePtr<IIntData> held(function, UseDefaultIID());
	if (held == nil)
		return false;
	number = held->Get();
	return true;
}

/* A job let go: its function released, its watches taken back. */
void DropJob(int32 number)
{
	std::map<int32, Job>::iterator it = gJobs.find(number);
	if (it == gJobs.end())
		return;
	if (it->second.fHandler != nil)
		it->second.fHandler->Release();
	gJobs.erase(it);
	for (std::map<std::string, std::vector<Registrant> >::iterator w = gWatched.begin(); w != gWatched.end();)
	{
		std::vector<Registrant>& who = w->second;
		for (size_t k = who.size(); k > 0; --k)
			if (who[k - 1].fJob == number)
				who.erase(who.begin() + static_cast<std::vector<Registrant>::difference_type>(k - 1));
		if (who.empty())
			gWatched.erase(w++);
		else
			++w;
	}
}

/* Every followed document's undo history now - kept as it stands where an operation of the history ends (KIDMCPHistoryObserver). */
void KeepSeals()
{
	for (std::map<IDataBase*, DocState>::iterator it = gDocs.begin(); it != gDocs.end(); ++it)
	{
		InterfacePtr<IDocument> doc(it->first, it->first->GetRootUID(), UseDefaultIID());
		it->second.fSeal = KIDMCPHistorySeal::Read(doc);
	}
}

/* THE HISTORY OBSERVER ON THE COMMAND PROCESSOR'S SUBJECT FROM THE FIRST DOCUMENT TO SHUTDOWN (2026-12-13 - until then while a
   name was watched, until 2026-11-17 while undo or redo was): kesAfterTextChange asks it of every change whether the history
   is undoing or redoing (the observer's Update), and story.kesLastChange answers with nobody listening. A step thrown away is
   heard there too (the header). The seals are kept, and each step undone or redone told, only while undo or redo is watched
   (gFollowingSteps) - nothing is read for anybody else. Taken off at Shutdown (allowed false). */
void FollowHistory(bool allowed = true)
{
	const bool want = allowed && !gShutDown;
	const bool steps = want && (IsWatched("undo") || IsWatched("redo"));
	if (steps && !gFollowingSteps)
	{
		gRedoLooks = 0;
		gUndoing = false;
		KeepSeals();
	}
	gFollowingSteps = steps;
	if (want == gFollowing)
		return;
	ISession* const session = GetExecutionContextSession();
	InterfacePtr<IObserver> observer(session, IID_IKIDMCPHISTORYOBSERVER);
	InterfacePtr<ICommandProcessor> processor((session != nil) ? session->QueryCommandProcessor() : nil);
	InterfacePtr<ISubject> subject(processor, IID_ISUBJECT);
	if (observer == nil || subject == nil)
		return;
	const bool on = subject->IsAttached(ISubject::kRegularAttachment, observer, IID_ICMDHISTORY, IID_IKIDMCPHISTORYOBSERVER) != kFalse;
	gRedoLooks = 0;
	gUndoing = false;
	gEnds = 0;
	gEndHeld = false;
	gStood = gRecorded;		// what was recorded before is not judged by ends this did not see
	if (want)
	{
		if (!on)
			subject->AttachObserver(ISubject::kRegularAttachment, observer, IID_ICMDHISTORY, IID_IKIDMCPHISTORYOBSERVER);
	}
	else if (on)
		subject->DetachObserver(ISubject::kRegularAttachment, observer, IID_ICMDHISTORY, IID_IKIDMCPHISTORYOBSERVER);
	gFollowing = want;
}

/* The commands recorded after `mark` taken out of every document's waiting ones: a step thrown away (the header). */
void DropSince(uint64 mark)
{
	for (std::map<IDataBase*, DocState>::iterator it = gDocs.begin(); it != gDocs.end(); ++it)
	{
		std::vector<Told>& pending = it->second.fPending;
		pending.erase(std::remove_if(pending.begin(), pending.end(), [mark](const Told& t) { return t.fSeq > mark; }), pending.end());
	}
}

/* A JOB WHOSE LISTENER IS GONE IS TAKEN BACK (2026-11-16): listener.remove() is InDesign's own and tells nobody - so before
   each dispatch and each read or change of what is watched, the application's kesAfterCommand listeners are looked through
   for the functors of the jobs, by their numbers (not by matching a handler: a new functor is another object). */
void Prune()
{
	if (gJobs.empty())
		return;
	Utils<IScriptUtils> utils;
	InterfacePtr<IScript> application(utils.Exists() ? utils->QueryApplicationScript() : nil);
	InterfacePtr<IScriptEventTarget> target(application, UseDefaultIID());
	if (target == nil)
		return;
	PMString type("kesAfterCommand");
	type.SetTranslatable(kFalse);
	ScriptEventListenerList listeners;
	target->GetEventListeners(listeners, type);
	std::set<int32> alive;
	for (size_t i = 0; i < listeners.size(); ++i)
	{
		IScriptEventListener* const listener = listeners[i];
		if (listener == nil || listener->GetState() == IScriptEventListener::kDead)
			continue;
		const ScriptData& handler = listener->GetHandler();
		if (handler.GetType() != ScriptData::s_function)
			continue;
		InterfacePtr<IScriptCoreFunctor> function(handler.QueryFunction());
		int32 number = 0;
		if (JobNumber(function, number))
			alive.insert(number);
	}
	std::vector<int32> gone;
	for (std::map<int32, Job>::const_iterator it = gJobs.begin(); it != gJobs.end(); ++it)
		if (alive.find(it->first) == alive.end())
			gone.push_back(it->first);
	for (size_t i = 0; i < gone.size(); ++i)
		DropJob(gone[i]);
	if (!gone.empty())
		FollowHistory();
}

/* ONE STEP UNDONE OR REDONE - ON WHICH DOCUMENT (2026-11-16, measured - a test plug-in's observer on the command processor's subject,
   IID_ICMDHISTORY): every step's undo ends in kUndoHistoryItemMessage and every redo's in kRedoHistoryItemMessage, the seals
   taken where the operation before it ended (KeepSeals - KIDMCPHistoryObserver says when); the message does not say whose. The
   document whose undo history moved by it (KIDMCPHistorySeal::StepMoved) is told, the step's name being the one it moved (the
   redo side's newest after an undo, the undo side's after a redo - as the history names it, untranslated); only its seal is
   taken anew here. A listener's own is not told. */
bool HistoryStep(bool undo)
{
	const char* const word = undo ? "undo" : "redo";
	bool recorded = false, moved = false;
	for (std::map<IDataBase*, DocState>::iterator it = gDocs.begin(); it != gDocs.end(); ++it)
	{
		DocState& st = it->second;
		InterfacePtr<IDocument> doc(it->first, it->first->GetRootUID(), UseDefaultIID());
		const KIDMCPHistorySeal::Seal now = KIDMCPHistorySeal::Read(doc);
		const bool stepped = KIDMCPHistorySeal::StepMoved(st.fSeal, now, undo);
		moved = moved || stepped;
		if (stepped && !gDispatching && IsWatched(word) && st.fPending.size() < kMaxPending)
		{
			Told t;
			t.fClass = word;
			t.fName = undo ? now.fTopRedo : now.fTopUndo;
			t.fFor.push_back(word);
			t.fSeq = ++gRecorded;
			gStood = gRecorded;		// an undo or a redo done is done: no end after it takes it back
			st.fPending.push_back(t);
			recorded = true;
		}
		// Only the document that moved: another may be in the middle of a redo whose step is not back yet (its seal kept).
		if (stepped)
			st.fSeal = now;
	}
	if (recorded && !gDispatching && NoCommandRunning())
		Book();
	return moved;
}

/* ONLY AT THE TOP OF THE EVENT LOOP (2026-11-09 - tried against everything, so that it never goes down again). The timer is
   an idle task, and idle comes inside nested message loops as well (memory icallbacktimer): a modal dialog's - an alert a call's
   script raised, InDesign's own dialog with its preview, a listener's warning - a progress bar's (an export in the middle of its
   pages), a menu's, a drag's. A listener run there changes or closes a document under that loop's work. So the dispatch waits for
   none of them to stand: no call of ours on the main thread (MainThreadDepth, which counts a dispatch already running as well),
   no dialog holding the user (KIDMCPModals - an alert owned by a hidden window leaves the application window enabled), no modal
   dialog, menu or mouse tracking in the event loop's own state (IIdleTaskMgr), and no progress bar's task set (IProgressBarManager -
   KIDMCP's idle_step reads the same two). */
bool ScriptRunning()
{
	// AND NO SCRIPT IN THE MIDDLE OF RUNNING (2026-11-09, measured): an ExtendScript engine runs the idle tasks while its script runs
	//  (IScriptRunner::HandleIdleTasks), so 2,100 moves in one script were told in the middle of it - every one, the 2,000 a document
	//  keeps never reached - with the listeners run between that script's own statements. The ExtendScript engines only: the one a
	//  listener runs in, and the one every script of a person or of this server runs in.
	// AND THIS PLUG-IN'S PYTHON (2026-11-22, O2): a .py the Scripts panel runs runs the idle tasks between its requests too
	//  (KIDMCPPythonLang's Tick) - a step it then threw away (indesign.undo_step) would have been told before it was.
	Utils<IScriptUtils> utils;
	if (!utils.Exists())
		return false;
	const ClassID managers[] = { kJavaScriptMgrBoss, kKIDMCPPythonMgrBoss };
	for (const ClassID& which : managers)
	{
		InterfacePtr<IScriptManager> manager(utils->QueryScriptManager(which));
		if (manager == nil)
			continue;
		const uint32 count = manager->GetNumEngines();
		for (uint32 i = 0; i < count; ++i)
		{
			InterfacePtr<IScriptEngine> engine(manager->QueryNthEngine(i));
			InterfacePtr<IScriptRunner> runner(engine, UseDefaultIID());
			if (runner != nil && runner->IsScriptRunning())
				return true;
		}
	}
	return false;
}

bool AtTheTop()
{
	if (KIDMCPCrossing::MainThreadDepth() > 0 || KIDMCPModals::DialogHoldsUser() || ScriptRunning())
		return false;
	ISession* const session = GetExecutionContextSession();
	if (session == nil)
		return false;
	InterfacePtr<IIdleTaskMgr> idle(session, UseDefaultIID());
	if (idle != nil && (idle->GetApplicationState()
			& (IIdleTaskMgr::kModalDialogUp | IIdleTaskMgr::kMenuUp | IIdleTaskMgr::kMouseTracking)) != 0)
		return false;
	InterfacePtr<IApplication> application(session->QueryApplication());
	InterfacePtr<IProgressBarManager> bars(application, UseDefaultIID());
	return bars == nil || bars->GetNumTaskSets() == 0;
}

/* InDesign on its way out: nothing more is told (the documents are closing - each one's Forget). */
bool Quitting()
{
	ISession* const session = GetExecutionContextSession();
	InterfacePtr<IApplication> application((session != nil) ? session->QueryApplication() : nil);
	return application != nil && application->GetApplicationState() >= IApplication::kQuitting;
}

/** MUST RETURN kEndOfTime (a one-shot - memory icallbacktimer). */
uint32 Fired(void* /*refPtr*/)
{
	ICallbackTimer* const fired = gTimer;
	gTimer = nil;
	if (fired != nil)
		fired->Release();
	try
	{
		if (Quitting())
			return IIdleTask::kEndOfTime;
		// A COMMAND STILL RUNNING SOMEWHERE (this timer came inside its nested message loop - a progress bar): nothing is told
		//  now; that command's own After Do, back at depth 0, books the timer again (Heard - for any document's waiting ones).
		for (std::map<IDataBase*, DocState>::const_iterator it = gDocs.begin(); it != gDocs.end(); ++it)
			if (it->second.fDepth > 0)
				return IIdleTask::kEndOfTime;
		// Inside another loop with no command running: nothing will book again for us when it ends - so we look again soon.
		if (!AtTheTop())
		{
			Book(kLaterMs);
			return IIdleTask::kEndOfTime;
		}
		Dispatch();
	}
	catch (...)
	{
		gDispatching = false;
	}
	return IIdleTask::kEndOfTime;
}

void Book(uint32 msecs)
{
	if (gTimer != nil)
		return;								// one timer serves every document piled up before it fires
	gTimer = (ICallbackTimer*)::CreateObject(kCallbackTimerBoss, IID_ICALLBACKTIMER);
	if (gTimer != nil)
		gTimer->StartTimer(Fired, msecs, nil);	// 0 = the very next idle
}

/* A document's After Do (or a Before Do): the depth kept, a watched command recorded, the timer booked once the depth is 0. */
void Heard(IDataBase* db, bool before, void* changedBy)
{
	DocState* const st = StateOf(db);
	if (st == nil)
		return;
	if (before)
	{
		const bool outermost = NoCommandRunning();		// asked before this one is counted
		// THE TABLES MADE BY THE COMMANDS BEFORE IT, FOUND NOW (2026-11-16 - ResolveTables): the earlier ones are done and this
		//  one has not touched the document yet.
		if (outermost)
			for (size_t i = 0; i < st->fPending.size(); ++i)
				ResolveTables(db, st->fPending[i].fMade, false);
		++st->fDepth;
		// ITS OBJECTS AS THEY ARE NOW, FOR A COMMAND TO BE TOLD OF (2026-11-10 - Before): kept until its After Do. Not a listener's own.
		if (!gWatched.empty() && !gDispatching && changedBy != nil && st->fOpen.size() < kMaxOpen)
		{
			InterfacePtr<ICommand> cmd(static_cast<IPMUnknown*>(changedBy), UseDefaultIID());
			std::string cls, named;
			if (cmd != nil && WouldTell(cmd, st->fDepth == 1, cls, named))
			{
				Opening o;
				o.fCmd = cmd.get();
				TakeBefore(db, cmd, outermost, o.fBefore);
				// A new table's story, and its tables as they are now - read only at the outermost Before Do, as TakeBefore reads.
				InterfacePtr<INewTableCmdData> table(cmd, UseDefaultIID());
				if (outermost && table != nil && table->GetTextModelUID() != kInvalidUID)
					o.fMade.fStories.push_back(std::make_pair(table->GetTextModelUID().Get(), TablesOf(db, table->GetTextModelUID())));
				st->fOpen.push_back(o);
			}
		}
		return;
	}
	if (st->fDepth > 0)
		--st->fDepth;
	// THE PERSON'S RECENT ACTIONS (2026-11-17 - KIDMCPRepeatControl.h; app.kesRecentActions since 2026-12-13): a document's OUTERMOST command just ended - where a person's
	//  application of a style is recorded (the command's own data only; a listener's own commands are not a person's).
	//  (The Paragraph Styles panel's click is one such command: kUserApplyAttrCmdBoss, a child of kApplyTextStyleCmdBoss.)
	if (st->fDepth == 0 && !gDispatching && changedBy != nil)
	{
		InterfacePtr<ICommand> ended(static_cast<IPMUnknown*>(changedBy), UseDefaultIID());
		if (ended != nil)
			KIDMCPRepeat::NoteCommandEnded(db, ended);
	}
	// A LISTENER'S OWN COMMANDS ARE NOT RECORDED (no loop) - their depth is still counted above.
	if (!gWatched.empty() && !gDispatching && changedBy != nil)
	{
		InterfacePtr<ICommand> cmd(static_cast<IPMUnknown*>(changedBy), UseDefaultIID());
		if (cmd != nil)
		{
			// WHAT THIS COMMAND MADE IS EVERY OPEN COMMAND'S (2026-11-15): a new object's id (a kNewUIDCmdBoss's item list - the
			//  command's own, of this document's database) and what a command's own data names (Made) are kept for each command
			//  that will be told and is still running. Nothing of the document is read here.
			Made mine;
			const ClassID cmdClass = ::GetClass(cmd);
			if (cmdClass == kNewUIDCmdBoss)
			{
				const UIDList* const made = cmd->GetItemList();
				if (made != nil && made->GetDataBase() == db)
					for (int32 i = 0; i < made->Length() && mine.fIds.size() < kMaxItems; ++i)
						mine.fIds.push_back(made->At(i).Get());
			}
			else
			{
				// A new paragraph or character style: the create command names it in IID_INEWLYCREATEDSTYLE (an IUIDData - the live
				// dump's kUIDDataImpl on kCreateParaStyleCmdBoss and kCreateCharStyleCmdBoss; 2026-11-16).
				InterfacePtr<IUIDData> style(cmd, IID_INEWLYCREATEDSTYLE);
				if (style != nil && style->GetItemDataBase() == db && style->GetItemUID() != kInvalidUID)
					mine.fIds.push_back(style->GetItemUID().Get());
				InterfacePtr<IUIDData> named(cmd, IID_IUIDDATA);
				const bool namesOne = named != nil && named->GetItemDataBase() == db && named->GetItemUID() != kInvalidUID;
				InterfacePtr<INewTableCmdData> table(cmd, UseDefaultIID());
				if (table != nil && namesOne)
					mine.fNamed.push_back(std::make_pair(named->GetItemUID().Get(), static_cast<uint32>(kTableModelBoss)));
				else if (cmdClass == kNewObjectStyleCmdBoss && namesOne)
					mine.fNamed.push_back(std::make_pair(named->GetItemUID().Get(), static_cast<uint32>(kObjectStyleBoss)));
				// (A new table's story and its tables were taken at its outermost Before Do, above.)
			}
			if (!mine.fIds.empty() || !mine.fNamed.empty())
				for (size_t k = 0; k < st->fOpen.size(); ++k)
				{
					Made& theirs = st->fOpen[k].fMade;
					for (size_t i = 0; i < mine.fIds.size() && theirs.fIds.size() < kMaxItems; ++i)
						theirs.fIds.push_back(mine.fIds[i]);
					for (size_t i = 0; i < mine.fNamed.size() && theirs.fNamed.size() < kMaxItems; ++i)
						theirs.fNamed.push_back(mine.fNamed[i]);
				}
			// What its Before Do took, if it took any (the innermost first) - taken off whether it is told or not. (A command that
			// is told and had no place among the open ones - more than kMaxOpen deep - has what it made itself.)
			std::vector<Before> went;
			for (size_t k = st->fOpen.size(); k > 0; --k)
				if (st->fOpen[k - 1].fCmd == cmd.get())
				{
					mine = st->fOpen[k - 1].fMade;
					went.swap(st->fOpen[k - 1].fBefore);
					st->fOpen.erase(st->fOpen.begin() + static_cast<std::vector<Opening>::difference_type>(k - 1));
					break;
				}
			std::string cls, named;
			std::vector<std::string> toldFor;
			if (WouldTell(cmd, st->fDepth == 0, cls, named, &toldFor) && st->fPending.size() < kMaxPending)
			{
				Told t;
				t.fClass = cls;
				t.fName = named;
				t.fFor.swap(toldFor);
				const UIDList* const items = cmd->GetItemList();
				if (items != nil)
				{
					t.fItemsDb = items->GetDataBase();
					for (int32 i = 0; i < items->Length() && t.fItems.size() < kMaxItems; ++i)
						t.fItems.push_back(items->At(i).Get());
				}
				t.fBefore.swap(went);
				t.fMade = mine;
				t.fSeq = ++gRecorded;
				st->fPending.push_back(t);
			}
		}
	}
	// Back at the top of this document: nothing of it is between its Before Do and its After Do any more.
	if (st->fDepth == 0)
		st->fOpen.clear();
	// ANY DOCUMENT'S WAITING ONES (2026-11-09, the re-check): a timer that came while this document's command ran (Fired) left
	//  another document's waiting - booking only for this one's would leave those until that document's next command.
	if (st->fDepth == 0 && !gDispatching)
		for (std::map<IDataBase*, DocState>::const_iterator it = gDocs.begin(); it != gDocs.end(); ++it)
			if (!it->second.fPending.empty())
			{
				Book();
				break;
			}
}

/* Every document's waiting commands told, in the order they ran - from the timer, at depth 0 everywhere. */
/* The document's state if it is still the document that was looked at - nil once it closed, or when a document opened since stands
   at the same address (a listener that closes one and makes another: the allocator hands the freed address straight on). */
DocState* StateOf(IDataBase* db, uint64 serial)
{
	DocState* const st = StateOf(db);
	return (st != nil && st->fSerial == serial) ? st : nil;
}

void Dispatch()
{
	Prune();		// a job whose listener was removed is not watched any more (2026-11-16)
	std::vector<std::pair<IDataBase*, uint64> > dbs;
	for (std::map<IDataBase*, DocState>::const_iterator it = gDocs.begin(); it != gDocs.end(); ++it)
		if (!it->second.fPending.empty())
			dbs.push_back(std::make_pair(it->first, it->second.fSerial));
	// COUNTED AS A CALL IS (KIDMCPCrossing::DispatchScope - 2026-11-09, InDesign shut down without it): a listener that throws has
	//  InDesign show its warning inside this dispatch, and a call run inside that dialog closed a document under the event.
	KIDMCPCrossing::DispatchScope scope("a kesAfterCommand listener");
	gDispatching = true;
	for (size_t d = 0; d < dbs.size(); ++d)
	{
		DocState* st = StateOf(dbs[d].first, dbs[d].second);
		if (st == nil)
			continue;
		std::vector<Told> now;
		now.swap(st->fPending);
		for (size_t i = 0; i < now.size(); ++i)
		{
			// A LISTENER CAN CLOSE THE DOCUMENT: Forget takes it out at kBeforeCloseDoc, and nothing more is told of it - nor told
			//  to a document opened since at its address (the serial).
			st = StateOf(dbs[d].first, dbs[d].second);
			if (st == nil)
				break;
			IDataBase* const db = dbs[d].first;
			ResolveTables(db, now[i].fMade, true);	// the last command's table, or one not found at an earlier Before Do
			st->fLast = now[i];
			st->fToldAny = true;
			InterfacePtr<IScript> script(db, db->GetRootUID(), UseDefaultIID());
			InterfacePtr<IScriptEventTarget> target(script, UseDefaultIID());
			if (target == nil)
				continue;
			// Nobody listening on the document or the application: no event is made (the type is the name addEventListener takes).
			PMString type("kesAfterCommand");
			type.SetTranslatable(kFalse);
			if (!target->WillTriggerEventListeners(type, kTrue))
				continue;
			const ErrorCode before = ErrorUtils::PMGetGlobalErrorCode();
			ScriptID prop(p_KIDMCPLastCommand);
			// The command told now, for the jobs' functors InDesign calls in this dispatch (CallJob) - kept in st->fLast, which a
			// listener that closes the document takes away: the copy here lives until the next.
			const Told telling = now[i];
			gTelling = &telling;
			target->DispatchScriptEvent(kKIDMCPAfterCommandEventScriptElement, &IScriptMutationData::InitMutationEventCallback, &prop);
			gTelling = nil;
			// NOTHING A LISTENER LEFT STANDS: DispatchScriptEvent says a cancel or an error only through the global error code
			//  (IScriptEventTarget.h), and one left set rolls back the next command sequence.
			if (ErrorUtils::PMGetGlobalErrorCode() != before)
				ErrorUtils::PMSetGlobalErrorCode(before);
			// WHAT THE LISTENER ASKED FOR IS DONE BEFORE THE NEXT EVENT (2026-11-09, measured): InDesign puts off a close a listener asks
			//  of another document until the event is over - the document stayed open and in the list, and was told its waiting events
			//  after it; under the listener's own alert it stood half-closed (no window, still listed: the state a call's reading of
			//  the open documents died on at 23:14). Run here, between two events, the close ends - its kBeforeCloseDoc lets the
			//  document go (Forget) and nothing more is told of it. Only with no error set: a command run under a set global error
			//  ends in a protective shutdown (CmdUtils.h - KIDMCPPdfShot clears it first for the same reason).
			if (before == kSuccess && ErrorUtils::PMGetGlobalErrorCode() == kSuccess)
			{
				CmdUtils::ProcessScheduledCmds();
				if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
					ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			}
		}
	}
	gDispatching = false;
	// What came in while the listeners ran is not theirs (not recorded); anything recorded before is told next time.
}

/* The names a call gave: a string, or an array of strings. */
bool Names(IScriptRequestData* data, std::vector<std::string>& out, std::string& why)
{
	ScriptData given;
	if (data->ExtractRequestData(p_KIDMCPCommandNames, given) != kSuccess)
	{
		why = "give a command's name - kApplyObjectStyleCmdBoss, Add New Item or * - or an array of them";
		return false;
	}
	ScriptListData list;
	if (given.GetType() != ScriptData::s_list || given.GetList(list) != kSuccess)
	{
		list.clear();
		list.push_back(given);		// one name
	}
	for (size_t i = 0; i < list.size(); ++i)
	{
		PMString name;
		if (list[i].GetPMString(name) != kSuccess || name.IsEmpty())
		{
			why = "a command's name is a word - kApplyObjectStyleCmdBoss (its class, as the command log writes it), Add New Item (InDesign's own name for it) or * (every outer command); an empty one names none";
			return false;
		}
		// 256 CHARACTERS AT MOST (2026-12-11, a review): a million-character name was taken and kept, watched for ever.
		if (name.CharCount() > 256)
		{
			why = "a command's name is 256 characters at most - no command InDesign has is called anything longer";
			return false;
		}
		out.push_back(U8(name));
	}
	return true;
}
}	// anonymous namespace

//========================================================================================
// The observer - regular, on the document's subject, under IID_ICOMMANDMGR.
//========================================================================================
class KIDMCPCommandEventsObserver : public CObserver
{
public:
	KIDMCPCommandEventsObserver(IPMUnknown* boss) : CObserver(boss, IID_IKIDMCPCOMMANDEVENTSOBSERVER) {}
	virtual ~KIDMCPCommandEventsObserver() {}

	virtual void Update(const ClassID& theChange, ISubject* theSubject, const PMIID& protocol, void* changedBy)
	{
		try
		{
			if (protocol != IID_ICOMMANDMGR || theSubject == nil || !IDThreading::IsMainThreadDomain())
				return;
			if (theChange == kBeforeDoMessageBoss)
				Heard(::GetDataBase(theSubject), true, changedBy);
			else if (theChange == kAfterDoMessageBoss)
				Heard(::GetDataBase(theSubject), false, changedBy);
		}
		catch (...)
		{
			// An exception out of here would travel up through InDesign's command processing.
		}
	}

	virtual void LazyUpdate(ISubject* /*theSubject*/, const PMIID& /*protocol*/, const LazyNotificationData* /*data*/) {}
};

CREATE_PMINTERFACE(KIDMCPCommandEventsObserver, kKIDMCPCommandEventsObserverImpl)

//========================================================================================
// The undo history's observer (2026-11-16) - regular, on the command processor's subject, under IID_ICMDHISTORY, from the first
// document to Shutdown (FollowHistory). On kSessionBoss: the session lives as long as that subject.
//========================================================================================
class KIDMCPHistoryObserver : public CObserver
{
public:
	KIDMCPHistoryObserver(IPMUnknown* boss) : CObserver(boss, IID_IKIDMCPHISTORYOBSERVER) {}
	virtual ~KIDMCPHistoryObserver() {}

	virtual void Update(const ClassID& theChange, ISubject* /*theSubject*/, const PMIID& protocol, void* /*changedBy*/)
	{
		try
		{
			if (protocol != IID_ICMDHISTORY || !IDThreading::IsMainThreadDomain())
				return;
			// kesAfterTextChange ASKS WHICH (2026-12-13 - KIDMCPTextEvents.h has the order measured): the text's notification
			//  comes after an undo's +27 and before its +35, after a redo's +28 and before its +36; an edit's passes neither.
			if (theChange == kUndoCmdHistoryItemsMessage)
				KIDMCPTextEvents::HistoryIs(KIDMCPTextEvents::kHistoryUndoing);
			else if (theChange == kRedoCmdHistoryItemsMessage)
				KIDMCPTextEvents::HistoryIs(KIDMCPTextEvents::kHistoryRedoing);
			else if (theChange == kDisableCmdHistoryMessage || theChange == kUndoHistoryItemMessage || theChange == kRedoHistoryItemMessage)
				KIDMCPTextEvents::HistoryIs(KIDMCPTextEvents::kHistoryIdle);
			// THE ENDS OF THE HISTORY'S OPERATIONS (2026-11-17 - KIDMCPCommandEvents.h): one with nothing between its +30 and its
			//  +31 is a step InDesign threw away as it ended - what was recorded since the last end is not told (a trial's abort
			//  says its own: Aborting). An undo, a redo, a step pushed, a purge each put something between.
			if (theChange == kDisableCmdHistoryMessage)
			{
				if (gEnds++ == 0)
					gEndHeld = false;
			}
			else if (theChange == kEnableCmdHistoryMessage)
			{
				if (gEnds > 0 && --gEnds == 0 && !gAborting)
				{
					if (!gEndHeld)
						DropSince(gStood);
					gStood = gRecorded;
				}
			}
			else if (gEnds > 0)
				gEndHeld = true;
			if (!gFollowingSteps)
				return;		// the steps undone and redone are read only while undo or redo is watched
			// WHEN THE HISTORY CAN BE READ (2026-11-17, measured - a debug file of every message and seal): every operation of the
			//  history is +30 Disable ... +31 Enable, an undo +30, +27, +31, +35 and a redo +30, +28, +31, +36. INSIDE an undo or a redo
			//  the newest step's NAME is already the next one's (3/0 read "Set Measure Units", not "Add New Item", at the undo's +30;
			//  the redo side's name "" at the redo's) - so the seals are taken where an operation ENDS (+31), never inside an undo or a
			//  redo (from its +27 / +28 to the next +30).
			// A REDO'S STEP IS BACK ON THE UNDO SIDE ONLY AFTER ITS MESSAGE (2026-11-16, measured): at +36 its counts are as they were;
			//  it comes back in the push after it (+30, +32 AddUndo, +31) - and not always the next push (2026-11-17, measured with
			//  another document in front: that document's own push came first). So after +36 every end of an operation is a look (up
			//  to kRedoLooks) until a document's history shows the step back (StepMoved names the step that moved).
			if (theChange == kDisableCmdHistoryMessage)
				gUndoing = false;
			else if (theChange == kUndoCmdHistoryItemsMessage || theChange == kRedoCmdHistoryItemsMessage)
				gUndoing = true;
			else if (theChange == kUndoHistoryItemMessage)
			{
				gUndoing = false;
				gRedoLooks = 0;
				HistoryStep(true);
				KeepSeals();				// every document's history settled
			}
			else if (theChange == kRedoHistoryItemMessage)
			{
				// Looked at once too: Edit > Redo's step can be back by its message (cmdevents2 menu-undo-redo was told only at the
				// next operation's end); a script's redo is not, and is looked for at the ends after it.
				gUndoing = false;
				if (HistoryStep(false))
				{
					gRedoLooks = 0;
					KeepSeals();
				}
				else
					gRedoLooks = kRedoLooks;
			}
			else if (theChange == kEnableCmdHistoryMessage && !gUndoing)
			{
				if (gRedoLooks > 0)
				{
					if (HistoryStep(false) || --gRedoLooks == 0)
					{
						gRedoLooks = 0;
						KeepSeals();
					}
				}
				else
					KeepSeals();			// an operation of the history ended: every document's history as it stands
			}
		}
		catch (...)
		{
			// An exception out of here would travel up through InDesign's undo.
		}
	}

	virtual void LazyUpdate(ISubject* /*theSubject*/, const PMIID& /*protocol*/, const LazyNotificationData* /*data*/) {}
};

CREATE_PMINTERFACE(KIDMCPHistoryObserver, kKIDMCPHistoryObserverImpl)

//========================================================================================
// A kesOnCommand job's functor (2026-11-16) - on kKIDMCPCommandJobBoss, beside the job's number (IIntData). Two are the same
// function when their numbers are.
//========================================================================================
class KIDMCPCommandJobFunctor : public CPMUnknown<IScriptCoreFunctor>
{
public:
	KIDMCPCommandJobFunctor(IPMUnknown* boss) : CPMUnknown<IScriptCoreFunctor>(boss) {}

	virtual void SetRequestContext(const EngineContext& context) { fContext = context; }
	virtual const EngineContext& GetRequestContext() const { return fContext; }

	virtual bool16 IsEqual(const IScriptCoreFunctor* other) const
	{
		int32 mine = 0, theirs = 0;
		return (JobNumber(this, mine) && JobNumber(other, theirs) && mine == theirs) ? kTrue : kFalse;
	}

private:
	EngineContext fContext;
};

CREATE_PMINTERFACE(KIDMCPCommandJobFunctor, kKIDMCPCommandJobFunctorImpl)

//========================================================================================
// The public half.
//========================================================================================
void KIDMCPCommandEvents::Attach(IDataBase* db)
{
	if (db == nil || !IDThreading::IsMainThreadDomain())
		return;
	FollowHistory();		// the history observer on, from the first document
	InterfacePtr<ISubject> subject(db, db->GetRootUID(), IID_ISUBJECT);
	InterfacePtr<IObserver> observer(db, db->GetRootUID(), IID_IKIDMCPCOMMANDEVENTSOBSERVER);
	if (subject == nil || observer == nil)
		return;
	if (!subject->IsAttached(ISubject::kRegularAttachment, observer, IID_ICOMMANDMGR, IID_IKIDMCPCOMMANDEVENTSOBSERVER))
		subject->AttachObserver(ISubject::kRegularAttachment, observer, IID_ICOMMANDMGR, IID_IKIDMCPCOMMANDEVENTSOBSERVER);
	DocState fresh;
	fresh.fSerial = ++gSerial;
	if (gFollowingSteps)
	{
		// Its undo history as it stands, held against the next undo or redo (2026-11-16).
		InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
		fresh.fSeal = KIDMCPHistorySeal::Read(doc);
	}
	gDocs[db] = fresh;
}

void KIDMCPCommandEvents::Forget(IDataBase* db)
{
	if (db == nil)
		return;
	gDocs.erase(db);
	KIDMCPRepeat::ForgetDocument(db);		// the recent actions' last style, if it was this document's (2026-11-17)
	InterfacePtr<ISubject> subject(db, db->GetRootUID(), IID_ISUBJECT);
	InterfacePtr<IObserver> observer(db, db->GetRootUID(), IID_IKIDMCPCOMMANDEVENTSOBSERVER);
	if (subject != nil && observer != nil
		&& subject->IsAttached(ISubject::kRegularAttachment, observer, IID_ICOMMANDMGR, IID_IKIDMCPCOMMANDEVENTSOBSERVER))
		subject->DetachObserver(ISubject::kRegularAttachment, observer, IID_ICOMMANDMGR, IID_IKIDMCPCOMMANDEVENTSOBSERVER);
}

ErrorCode KIDMCPCommandEvents::Watch(IScriptRequestData* data, bool watch, std::string& why)
{
	std::vector<std::string> names;
	if (!Names(data, names, why))
		return kInvalidParameterError;
	Prune();
	const Registrant me = Caller(data);
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (watch)
			gWatched[names[i]].push_back(me);
		else
		{
			// THE CALLER'S OWN FIRST (2026-11-16): the same engine and script file; else the newest of kesWatchCommand's. A
			//  kesOnCommand's watch is never taken here - it goes with its listener. A name not watched is let pass: a clean-up
			//  that takes its names back twice must not throw.
			std::map<std::string, std::vector<Registrant> >::iterator it = gWatched.find(names[i]);
			if (it == gWatched.end())
				continue;
			std::vector<Registrant>& who = it->second;
			size_t pick = who.size();
			for (size_t k = who.size(); k > 0 && pick == who.size(); --k)
				if (who[k - 1].fJob == 0 && who[k - 1].fEngine == me.fEngine && who[k - 1].fFile == me.fFile)
					pick = k - 1;
			for (size_t k = who.size(); k > 0 && pick == who.size(); --k)
				if (who[k - 1].fJob == 0)
					pick = k - 1;
			if (pick < who.size())
				who.erase(who.begin() + static_cast<std::vector<Registrant>::difference_type>(pick));
			if (who.empty())
				gWatched.erase(it);
		}
	}
	FollowHistory();
	return kSuccess;
}

void KIDMCPCommandEvents::Watched(ScriptData& out)
{
	Prune();
	ScriptListData rows;
	for (std::map<std::string, std::vector<Registrant> >::const_iterator it = gWatched.begin(); it != gWatched.end(); ++it)
	{
		ScriptListData row, who;
		ScriptData n, c, w;
		n.SetPMString(AsPM(it->first));
		c.SetInt32(static_cast<int32>(it->second.size()));
		// WHO (2026-11-16): [engine, script file, how] for each watch, oldest first.
		for (size_t k = 0; k < it->second.size(); ++k)
		{
			const Registrant& r = it->second[k];
			ScriptListData one;
			ScriptData e, f, h;
			e.SetPMString(AsPM(r.fEngine));
			f.SetPMString(AsPM(r.fFile));
			h.SetPMString(AsPM(r.fJob != 0 ? "kesOnCommand" : "kesWatchCommand"));
			one.push_back(e);
			one.push_back(f);
			one.push_back(h);
			ScriptData entry;
			entry.SetList(one);
			who.push_back(entry);
		}
		w.SetList(who);
		row.push_back(n);
		row.push_back(c);
		row.push_back(w);
		ScriptData one;
		one.SetList(row);
		rows.push_back(one);
	}
	out.SetList(rows);
}

void KIDMCPCommandEvents::LastCommand(IScriptRequestData* data, IScript* document, ScriptData& out)
{
	IDataBase* const db = (document != nil) ? ::GetDataBase(document) : nil;
	DocState* const st = StateOf(db);
	Told t;
	if (st != nil && st->fToldAny)
		t = st->fLast;
	else
		t.fClass = "none";
	ScriptListData value, objects;
	PMString cls, name;
	cls.SetUTF8String(t.fClass);
	cls.SetTranslatable(kFalse);
	name.SetUTF8String(t.fName);
	name.SetTranslatable(kFalse);
	ScriptData a, b, c;
	a.SetPMString(cls);
	b.SetPMString(name);
	// The objects still there - of the document's own database only (an item list of another is compared, never followed).
	if (t.fItemsDb == db && db != nil)
		for (size_t i = 0; i < t.fItems.size(); ++i)
		{
			const UID uid(t.fItems[i]);
			if (!db->IsValidUID(uid))
				continue;
			InterfacePtr<IScript> object(db, uid, UseDefaultIID());
			if (object == nil)
				continue;
			ScriptData one;
			one.SetObject(object.get());
			objects.push_back(one);
		}
	c.SetList(objects);
	// (2026-11-10) Its objects as they were when it began - [id, kind, name, label, page] each, plain values: a Delete's are gone.
	ScriptListData wentList;
	for (size_t i = 0; i < t.fBefore.size(); ++i)
	{
		const Before& one = t.fBefore[i];
		const std::string* const words[4] = { &one.fKind, &one.fName, &one.fLabel, &one.fPage };
		ScriptListData row;
		ScriptData id;
		id.SetInt32(static_cast<int32>(one.fId));
		row.push_back(id);
		for (int w = 0; w < 4; ++w)
		{
			PMString text;
			text.SetUTF8String(*words[w]);
			text.SetTranslatable(kFalse);
			ScriptData d;
			d.SetPMString(text);
			row.push_back(d);
		}
		ScriptData entry;
		entry.SetList(row);
		wentList.push_back(entry);
	}
	ScriptData went;
	went.SetList(wentList);
	// (2026-11-15) What was made while it ran and is still there, as objects of the DOM: each new id once, and what a new
	// table's command named when that is a table.
	// ONLY WHAT THE DOM HAS A CLASS FOR (IScript::GetObjectInfo, in the request's context): what a command makes includes
	//  InDesign's inner objects, and one that carries IScript with no class of the DOM's would spoil the whole value - for
	//  every listener, those that never read this part too.
	ScriptListData madeList;
	if (db != nil && data != nil)
	{
		std::vector<uint32> ids;
		for (size_t i = 0; i < t.fMade.fIds.size(); ++i)
			ids.push_back(t.fMade.fIds[i]);
		// What a command's own data named, when it is the kind made (a table, an object style - Made).
		for (size_t i = 0; i < t.fMade.fNamed.size(); ++i)
		{
			const UID named(t.fMade.fNamed[i].first);
			if (db->IsValidUID(named) && db->GetClass(named).Get() == t.fMade.fNamed[i].second)
				ids.push_back(t.fMade.fNamed[i].first);
		}
		std::vector<uint32> told;
		for (size_t i = 0; i < ids.size() && madeList.size() < kMaxItems; ++i)
		{
			const UID uid(ids[i]);
			bool again = false;
			for (size_t k = 0; !again && k < told.size(); ++k)
				again = told[k] == ids[i];
			if (again || !db->IsValidUID(uid))
				continue;
			told.push_back(ids[i]);
			InterfacePtr<IScript> object(MadeScript(db, uid, data->GetRequestContext()));
			if (object == nil || object->GetObjectInfo(data->GetRequestContext()) == nil)
				continue;
			ScriptData one;
			one.SetObject(object.get());
			madeList.push_back(one);
		}
	}
	ScriptData made;
	made.SetList(madeList);
	// (2026-11-16) The watched names it was told for - its class, InDesign's name, *, undo or redo.
	ScriptListData forList;
	for (size_t i = 0; i < t.fFor.size(); ++i)
	{
		ScriptData one;
		one.SetPMString(AsPM(t.fFor[i]));
		forList.push_back(one);
	}
	ScriptData toldFor;
	toldFor.SetList(forList);
	value.push_back(a);
	value.push_back(b);
	value.push_back(c);
	value.push_back(went);
	value.push_back(made);
	value.push_back(toldFor);
	out.SetList(value);
}

ErrorCode KIDMCPCommandEvents::OnCommand(const ScriptID& methodID, IScriptRequestData* data, IScript* application, std::string& why)
{
	std::vector<std::string> names;
	if (!Names(data, names, why))
		return kInvalidParameterError;
	if (names.empty())
	{
		why = "give at least one name - a command's class (kDeleteCmdBoss), InDesign's own name for it (Clear), *, undo or redo";
		return kInvalidParameterError;
	}
	ScriptData given;
	InterfacePtr<IScriptCoreFunctor> handler;
	if (data->ExtractRequestData(p_KIDMCPCommandHandler, given) == kSuccess && given.GetType() == ScriptData::s_function)
		handler.reset(given.QueryFunction());
	if (handler == nil)
	{
		why = "give the function to call for those commands - a function of the script's, handed the event (a file is not taken)";
		return kInvalidParameterError;
	}
	// The job's functor: what the listener holds. Its context is the Python language's engine's, so InDesign calls this plug-in's
	// runner for it (CallJob).
	EngineContext context;
	if (!PythonContext(context))
	{
		why = "the job could not be made: the script language this plug-in registers (its Python) is not there to call it back";
		return kFailure;
	}
	InterfacePtr<IScriptCoreFunctor> functor(::CreateObject2<IScriptCoreFunctor>(kKIDMCPCommandJobBoss));
	InterfacePtr<IIntData> held(functor, UseDefaultIID());
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptRequestHandler> requests(utils.Exists() ? utils->QueryScriptRequestHandler(data->GetRequestContext()) : nil);
	InterfacePtr<IScriptEngine> engine(data->GetRequestContext().QueryScriptEngine());
	InterfacePtr<IScriptRequestData> request((engine != nil) ? engine->CreateScriptRequestData() : nil);
	if (functor == nil || held == nil || requests == nil || request == nil || application == nil)
	{
		why = "the job could not be made (no functor, request handler or request)";
		return kFailure;
	}
	const int32 number = ++gNextJob;
	held->Set(number);
	functor->SetRequestContext(context);

	// THE LISTENER IS INDESIGN'S OWN: its addEventListener on the application, asked in the calling script's context - an
	//  EventListener as any other, removed by its own remove(). The job is known before it exists (CallJob finds it at once).
	Job job;
	job.fNames = names;
	job.fHandler = handler.forget();
	gJobs[number] = job;
	ScriptData typeData, handlerData;
	typeData.SetPMString(AsPM("kesAfterCommand"));
	handlerData.SetFunction(functor);
	request->InsertRequestData(p_EventType, typeData);
	request->InsertRequestData(p_Handler, handlerData);
	const ErrorCode err = requests->DoHandleMethod(application, ScriptID(e_AddEventListener), request);
	// What the request handler told (IScriptError on the request) and what it answered for the application (KIDMCPDomRequest's
	// Answered reads them the same way).
	ErrorCode said = err;
	PMString words;
	InterfacePtr<IScriptError> told(request, UseDefaultIID());
	if (said == kSuccess && told != nil && told->GetErrorCode() != kSuccess)
	{
		said = told->GetErrorCode();
		words = told->GetErrorString();
	}
	ScriptData listener;
	if (said == kSuccess && request->GetNumReturnData(application) > 0)
	{
		const ScriptReturnData returned = request->GetNthReturnData(application, 0);
		said = returned.GetErrorCode();
		if (said == kSuccess)
			listener = returned.GetReturnValue();
		else
			words = returned.GetErrorString();
	}
	if (said == kSuccess && listener.GetType() != ScriptData::s_object)
		said = kFailure;
	if (said != kSuccess || ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		DropJob(number);
		why = "InDesign's addEventListener refused the job's listener" + (words.IsEmpty() ? std::string() : ": " + U8(words));
		return kFailure;
	}
	// ITS WATCH IS COUNTED WITH kesWatchCommand's, from the caller, with the job's number - and goes with the job (Prune).
	Registrant me = Caller(data);
	me.fJob = number;
	for (size_t i = 0; i < names.size(); ++i)
		gWatched[names[i]].push_back(me);
	FollowHistory();
	data->AppendReturnData(application, methodID, listener);
	return kSuccess;
}

ErrorCode KIDMCPCommandEvents::CallJob(const IScriptCoreFunctor* job, const RunScriptParams& params)
{
	int32 number = 0;
	if (!JobNumber(job, number))
		return kFailure;
	std::map<int32, Job>::const_iterator it = gJobs.find(number);
	// Nothing to call - a job taken back, or no command being told (the function called some other way): no error.
	if (it == gJobs.end() || it->second.fHandler == nil || gTelling == nil)
		return kSuccess;
	bool wanted = false;
	for (size_t i = 0; !wanted && i < it->second.fNames.size(); ++i)
		for (size_t k = 0; !wanted && k < gTelling->fFor.size(); ++k)
			wanted = it->second.fNames[i] == gTelling->fFor[k];
	if (!wanted)
		return kSuccess;
	// THE PERSON'S FUNCTION THROUGH ITS OWN LANGUAGE'S RUNNER, with the request InDesign made for this listener (the event in it):
	//  RunScriptParams(params, runner) is "for re-targeting a script to a different engine" (IScriptRunner.h). Held for the call:
	//  the function may remove its own listener, and the job with it.
	IScriptCoreFunctor* const function = it->second.fHandler;
	function->AddRef();
	InterfacePtr<IScriptCoreFunctor> keep(function);
	InterfacePtr<IScriptEngine> engine(keep->GetRequestContext().QueryScriptEngine());
	InterfacePtr<IScriptRunner> runner(engine, UseDefaultIID());
	if (runner == nil)
		return kFailure;
	RunScriptParams forwarded(params, runner);
	return runner->InvokeFunction(keep, forwarded);
}

uint64 KIDMCPCommandEvents::Recorded()
{
	return gRecorded;
}

void KIDMCPCommandEvents::ThrowAwaySince(uint64 mark)
{
	DropSince(mark);
}

void KIDMCPCommandEvents::Aborting(bool on)
{
	gAborting = on;
}

void KIDMCPCommandEvents::Shutdown()
{
	if (gTimer != nil)
	{
		gTimer->StopTimer();
		gTimer->Release();
		gTimer = nil;
	}
	gShutDown = true;
	FollowHistory(false);		// the history observer off the command processor's subject
	std::vector<int32> jobs;
	for (std::map<int32, Job>::const_iterator it = gJobs.begin(); it != gJobs.end(); ++it)
		jobs.push_back(it->first);
	for (size_t i = 0; i < jobs.size(); ++i)
		DropJob(jobs[i]);		// each person's function released
	gDocs.clear();
	gWatched.clear();
	gDispatching = false;
	gTelling = nil;
}

bool KIDMCPCommandEvents::AtTheTop()
{
	return ::AtTheTop();		// the unnamed namespace's
}

bool KIDMCPCommandEvents::Quitting()
{
	return ::Quitting();
}

// End, KIDMCPCommandEvents.cpp.
