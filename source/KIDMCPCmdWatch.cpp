//========================================================================================
//
//  KIDMCPCmdWatch.cpp
//
//  See KIDMCPCmdWatch.h for what this answers and for the three rules that keep it safe.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "ICommand.h"
#include "ICommandInterceptor.h"
#include "ICommandProcessor.h"
#include "IDocument.h"				// the spread list hangs off it - LookAheadAtLayerContents
#include "IDocumentLayer.h"			// what kDeleteLayerCmdBoss names in its item list
#include "IGeometry.h"				// "is this a page item" - see the refusal in Remember()
#include "IHierarchy.h"				// a spread layer's CHILDREN are the items on that layer
#include "IPageCmdData.h"			// the one command we read the ARGUMENTS of - see Detail() below
#include "IScript.h"				// IScriptTagCmdData's list - ItemsOf
#include "IScriptEngine.h"			// RefOfLabelled
#include "IScriptManager.h"
#include "IScriptTagCmdData.h"		// what a label is being set on - ItemsOf (2026-11-01)
#include "IScriptUtils.h"
#include "JavaScriptID.h"			// kJavaScriptMgrBoss; kUxpScriptMgrBoss - RunningScripts (2026-12-15)
#include "IScriptRunner.h"			// IsScriptRunning - RunningScripts
#include "VisualBasicID.h"			// kOLEAutomationMgrBoss - a COM call's scripting (RunningScripts)
#include "ScriptData.h"
#include "PersistUtils.h"			// GetUIDRef - ItemsOf
#include "ScriptingID.h"			// kSetScriptingTagCmdBoss - ItemsOf
#include "IRenderingObject.h"		// GetSwatchName - a definition named at sight (Sight, 2026-10-13)
#include "ISession.h"
#include "IStyleGroupHierarchy.h"	// GetFullPath - a style or a style group named at sight
#include "ISpread.h"				// QueryLayer - a document layer to THIS spread's layer
#include "ISpreadLayer.h"			// only to Query it; everything read comes off its IHierarchy
#include "ISpreadList.h"
#include "IMasterSpreadList.h"		// a layer lives on the MASTER spreads too - see the look-ahead
#include "IWorkspace.h"				// the application's defaults - KeepOnly's inApplication (2026-10-13)
#include "DocFrameworkID.h"		// kFileListGetNthFileCmdBoss - a read of File > Open Recent's list is not recorded
#include "DocumentID.h"				// kCloneDocCmdBoss - a copy of a document is not an edit of it (NoteOwnWork)
#include "KIDMCPTrial.h"			// RefusesSave - no save inside a trial's or a read's step
#include "LayerID.h"				// kDeleteLayerCmdBoss
#include "MasterPageID.h"			// kMasterPagesBoss - not a page item for NoteWritten (2026-10-13)
#include "SpreadID.h"				// kNewPageCmdBoss; kSetSpreadCmdBoss - the page a view shows changed (ViewMovesSince)
#include "widgetid.h"				// kZoomToCmdBoss - a view's zoom changed (ViewMovesSince)
#include "IApplication.h"			// the documents open now - ViewMovesSince names a spread in one of them only
#include "IDocumentList.h"
#include "IPageList.h"				// GetPageString - the page a view went to
#include "KIDMCPCmdNames.h"			// a command's boss by its ClassID - the record's names beside the UI's (2026-11-26)

// General includes:
#include "CPMUnknown.h"
#include "CreateObject.h"
#include "IDThreadingPrimitives.h"	// IsMainThreadDomain - which side a command arrived on
#include "PMString.h"
#include "UIDList.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Project includes:
#include "KIDMCPID.h"
#include "KIDMCPCmdWatch.h"
#include "KIDMCPDiag.h"				// (test build) stack-of-command - TraceStackOf
#include "KIDMCPLog.h"				// AddCommand - the command log (2026-11-08)
// THE ONE DEPENDENCY THAT RUNS "UPWARDS", AND IT IS DELIBERATE. This file is a low-level resident
// instrument and KIDMCPTouchedPages is a consumer of it, so an include in this direction deserves an
// explanation: PageOfItem is called from HERE because here is the only place where an object a
// command is about to delete still exists. The alternative was another copy of "which page is this
// on" - KIDMCPDirtyWatch.cpp held one until 2026-09-05 and calls PageOfItem now - and two
// definitions of one question is a failure waiting to happen. Only that
// one function is used; see its comment in KIDMCPTouchedPages.h (KIDMCPPixelRun.h until 2026-10-12).
#include "KIDMCPTouchedPages.h"
#include "KIDMCPSay.h"				// NotToACaller - a named command's class id is a test's, not a model's (2026-12-20)


namespace
{

/** One command, as cheaply as it can be remembered.

	THE NAME IS NOT TRANSLATED PER COMMAND. PMString::Translate() is a table lookup and this runs
	on the path of every command in the application; a single click can fire hundreds. It is done
	ONCE PER COMMAND CLASS, at capture, into gClassNames - which is both cheaper than translating in
	the report and, unlike that, safe to read from the listener thread.
*/
struct Touch
{
	// A per-record fName WAS HELD HERE. The name belongs to the command CLASS, not to each
	// occurrence of it, and gClassNames keeps exactly one translated copy per class.
	ClassID				fClass;
	std::vector<UID>	fItems;
	bool				fMainThread;
	bool				fInCall = true;		///< a tool call was running (2026-11-26) - else a person's action, or InDesign's own
	uint8				fScripts = 0;		///< with none running: which scripting ran a script then (RunningScripts, 2026-12-15)

	// A fSeq - which command SEQUENCE this arrived in - stood here until 2026-10-12. It was read with
	//  ICommandProcessor::GetCurrentCommandSequence, which that header files under "for internal use
	//  only", and KIDMCP is bound for the Exchange. What it bought was
	//  a "sequences crossed" count the report itself said had never been checked against undo steps.

	// A fClipped FLAG STOOD HERE AND IS GONE. It recorded that a command's PRINTED item list had
	// been shortened, and the consumer read that as "the record is incomplete" - true while the
	// print list WAS the record. It is not any more: gByUid keeps every object every command named,
	// so a shortened print list now costs nothing but line length. The moment the join stopped
	// reading the flag, the flag was written and never read.

	/** What this command was ASKED TO DO, for the few commands whose arguments we can read.

		"THE VALUES CANNOT BE READ GENERICALLY" IS TRUE, AND IT IS NOT "NONE CAN BE READ".
		A command's arguments live on a data interface whose type differs per command, so there is
		no loop that reads them all - that is why this watcher reports WHICH objects and leaves
		WHAT-TO for the snippet diff. But a command named one at a time can be read perfectly well,
		and the first one worth naming is inserting a page: the diff is structurally blind to pages
		(the snippet is written SnippetType="PageItem" and carries no <Page>), and there is no
		signal for adding one either - so without this, "a page was added, at position 3 of spread
		u1f5" is a fact NOTHING in this plug-in could state.

		Empty for every other command, and that is the honest default.
	*/
	std::string			fDetail;

	/** The database of the objects it named (its item list's) - nil when it named none. COMPARED, NEVER FOLLOWED: the document may
		be closed (CommandNamesSince's `of`). */
	const IDataBase*	fDb;

	Touch() : fClass(kInvalidClass), fMainThread(true), fDb(nil) {}
};


/** How many commands are held. A RING: past this, the OLDEST is rotated out.

	THE SIZE IS MEASURED, NOT GUESSED, AND THE OLD ONE WAS AN ORDER OF MAGNITUDE TOO SMALL.
	Creating one plain text frame fires 87 COMMANDS (measured 2026-08-26: 20 frames produced 1,748,
	most of them initialising Object Export Options one property at a time - Alt text, JPEG quality,
	GIF palette - on a frame that will never be exported as an image). At the old ceiling of 4,000,
	CREATING 46 FRAMES FILLED THE BUFFER, and overflowing used to switch the alarm off. 40,000 holds
	around 460 frames' worth, and a record with no per-command string in it (see Touch) is small.
*/
const size_t kMaxTouches = 40000;

/** AND A CEILING PER COMMAND. A "select all, then move" carries every item in the document in
	one list; copying it whole would put the document in the buffer several times over.
*/
const size_t kMaxItemsPerTouch = 16;

/** AND A SECOND, MUCH HIGHER CEILING - BECAUSE THE FIRST ONE WAS SILENTLY DISARMING THE ALARM.
	kMaxItemsPerTouch is right for the printed stream: nobody wants two hundred UIDs on one line.
	It was wrong as the limit on what is REMEMBERED, and the failure had exactly the wrong shape.
	Select two hundred frames and move them: the command names two hundred objects, sixteen are
	kept, a hundred and eighty-four changed objects cannot be matched to any command, and the
	completeness flag goes false - which switches OFF the "changed, and nothing claimed it" alarm.
	THE BIGGER THE OPERATION, THE LESS THE INSTRUMENT WORKED, and a big operation is when getting
	the wrong object is both likeliest and most expensive.
	=> The join now uses gByUid below, which is capped by the number of DISTINCT objects rather than
	by commands times items, so an ordinary large edit is recorded whole.
*/
const size_t kMaxItemsRemembered = 4096;

/** A ceiling on distinct objects, so that a pathological run cannot grow this without bound. */
const size_t kMaxUids = 200000;

/** How deep the layer look-ahead follows groups. A GUARD, NOT A BUDGET: nothing in the model
	promises a nesting depth, and a walk in the command path is not the place to find out that
	something made a cycle. Real artwork nests a handful deep; this is far past that on purpose, so
	that hitting it means something is wrong rather than something is complicated.
*/
const int32 kMaxLookAheadDepth = 32;

/** And on how many different command NAMES are remembered per object.

	EIGHT, BECAUSE FOUR WAS MEASURED TO BE TOO FEW. Deleting a single text frame puts five command
	classes on its story (unregister strand, delete story, delete repository, one nameless, and the
	delete itself). Overflowing this costs a label and never an answer - see the loop in Remember.
*/
const size_t kMaxMarksPerUid = 8;

std::mutex				gMutex;

/** A DEQUE, BECAUSE THE RING DROPS FROM THE FRONT. A vector would move every remaining record on
	each rotation, on the path of every command in the application.
*/
std::deque<Touch>		gTouches;
int64					gSeenProcess   = 0;		///< commands offered to InterceptProcessCommand
long long				gOwnUs         = 0;		///< the interceptor's own time on the main thread since ResetOwnTime (OwnTimeUs) - main thread only
long long				gOwnCommands   = 0;		///< ...and how many commands that was
int32					gQuiet         = 0;		///< open KIDMCPCmdWatch::Quiet scopes - see the header
int64					gSeenSchedule  = 0;		///< ... and to InterceptScheduleCommand

/** How many OLD records the ring has rotated out.

	THIS NO LONGER MAKES THE RECORD "INCOMPLETE", and that is the point of rotating. When the
	buffer discarded the NEWEST, an overflow truncated the record exactly where the change under
	examination was, so it had to count against completeness - and one big operation then disarmed
	the alarm for the rest of the session. Rotating loses only OLD records, so the recent window is
	always whole. A caller whose window STARTS in the rotated-out part is told by resetSinceMark,
	which is a statement about that caller's window rather than about the whole buffer.
*/
int64					gRotated       = 0;
int64					gLost          = 0;		///< objects a command named that were NOT remembered

/** THE LAYOUT VIEW ASKED TO MOVE (2026-11-26): every kSetSpreadCmdBoss (the page a layout view shows) and kZoomToCmdBoss (its zoom, or
	the point it stands on - IZoomCmdData) the command processor was asked for since the previous answer - recorder armed or not - so an
	answer can say the view was moved even where it came back to where it stood (ViewMovesSince). Another plug-in's colour search showed its walk on
	screen this way and nothing here said so: the answer before and the answer after read the same view. The database and the spread
	are only kept, never followed here (a document may be gone by the answer - ViewMovesSince checks). Bounded. */
struct ViewMove
{
	uint32		fClass;
	IDataBase*	fDB;
	UID			fTarget;		// the spread (kSetSpreadCmdBoss's item list), kInvalidUID when none
	bool		fInCall;		// a tool call was running (KIDMCPMenuBar::ToolCallRunning) - else a person's action, or InDesign's own
	uint8		fScripts;		// with none running: which scripting ran a script then (RunningScripts, 2026-12-15)
};
std::vector<ViewMove>	gViewMoves;
std::set<IDataBase*>	gOwnNewDocs;		///< OwnNewDocument - compared, never followed; emptied by ViewMovesSince
size_t					gViewMovesLost = 0;		///< past the bound since the previous answer
const size_t			kViewMovesKept = 64;
bool					gRecording     = false;
bool					gKeep          = false;	///< a task start is held: Start() keeps the record (KeepAcrossCalls)

// (2026-12-15, P4-25) WHICH SCRIPTING RAN A SCRIPT when a command came with no call of this server
//  running. Another program's scripts moved a layout view between calls, and the answer called it "a person's action, or InDesign's
//  own": a script of the Scripts panel's or another program's (a DoScript, a UXP script, a COM call) is neither. A bit for each
//  manager with an engine whose runner says it runs one - what KIDMCPCommandEvents' ScriptRunning reads, for the ExtendScript and
//  Python managers there. 0 = none of them: a person's action, or InDesign's own. Main thread.
const uint8 kScriptExtendScript = 1, kScriptUxp = 2, kScriptCom = 4, kScriptPython = 8;

uint8 RunningScripts()
{
	Utils<IScriptUtils> utils;
	if (!utils.Exists())
		return 0;
	const ClassID managers[] = { kJavaScriptMgrBoss, kUxpScriptMgrBoss, kOLEAutomationMgrBoss, kKIDMCPPythonMgrBoss };
	const uint8 bitOf[] = { kScriptExtendScript, kScriptUxp, kScriptCom, kScriptPython };
	uint8 bits = 0;
	for (size_t m = 0; m < sizeof(managers) / sizeof(managers[0]); ++m)
	{
		InterfacePtr<IScriptManager> manager(utils->QueryScriptManager(managers[m]));
		if (manager == nil)
			continue;
		// A DOM request in progress - IsScriptActive: ActiveScriptState counts one up on its engine for each request, whoever sent
		// it - or a script running between its requests (IsScriptRunning). MEASURED 2026-12-15: a view zoomed by a COM property set
		// and by a UXP script DoScript ran from COM read as no script at all by IsScriptRunning alone; with IsScriptActive, "COM"
		// and "UXP/COM" (an ExtendScript DoScript from COM: "ExtendScript/COM").
		if (manager->IsScriptActive())
		{
			bits |= bitOf[m];
			continue;
		}
		const uint32 count = manager->GetNumEngines();
		for (uint32 i = 0; i < count; ++i)
		{
			InterfacePtr<IScriptEngine> engine(manager->QueryNthEngine(i));
			InterfacePtr<IScriptRunner> runner(engine, UseDefaultIID());
			if (runner != nil && runner->IsScriptRunning())
			{
				bits |= bitOf[m];
				break;
			}
		}
	}
	return bits;
}

/** The bits in words, "ExtendScript/COM"; "" for none. */
std::string ScriptsSaid(uint8 bits)
{
	std::string o;
	const char* const names[] = { "ExtendScript", "UXP", "COM", "Python" };
	for (int i = 0; i < 4; ++i)
		if (bits & (1 << i))
			o += (o.empty() ? "" : "/") + std::string(names[i]);
	return o;
}

/** How deep we are inside our own work. Guarded by gMutex like everything else here: it is
	written on the main thread but READ from the command path, which a background export runs on
	too, and a torn read there would attribute somebody else's command to our own work.
*/
int32					gOwnWorkDepth  = 0;

/** Databases OUR OWN work touched. Not a debug counter - it is the only way to answer "did this
	script also change some other document".
	A SET OF ADDRESSES, COMPARED AND NEVER FOLLOWED - see the header's OwnTouchedDatabases. It
	is also why the close signal calls ClearTouched: an entry for a database that has gone away is an
	address waiting to be handed to a document opened later.
	(Its mirror, gTouchedByOthers - "somebody else edited this document" - stood beside it until
	2026-10-12, filled on every command and read by nothing since the A/B pair it was built for went
	on 2026-09-02.)
*/
std::set<IDataBase*>	gTouchedByUs;

/** A GENERATION PER DATABASE (2026-10-12, verify V2's cache seal): advanced for EVERY command whose item list
	names the database - ours, a person's, another plug-in's, on any thread. KIDMCPInxCache keeps a document's last
	known state only while this has not moved. Addresses again, never followed, and erased on the close signal
	(ClearTouched) for the same reason as gTouchedByUs. A command with no item list does not advance it - the hole
	NoteOwnWork documents; the undo-history seal (KIDMCPHistorySeal) is the cache's second line. */
std::map<IDataBase*, uint64>	gGeneration;

/** One time an object was named by a command.

	ONLY THE ClassID IS KEPT, and the names live once each in gClassNames below. A big move names
	the same command over hundreds of objects; storing a PMString per pairing would spend megabytes
	restating one word.
*/
struct UidMark
{
	/** THE **LAST** TIME, NOT THE FIRST - and an fFirst stood beside it until it turned out that
		nothing ever read it. A window asks "did this command touch this object DURING it", and the
		first sighting cannot answer that: a command class that first named an object an hour ago
		and named it again a second ago would be filtered out by its first index and vanish from
		the very window it belongs to.
	*/
	int64		fLast;
	ClassID		fClass;
	/** HOW MANY TIMES THIS CLASS NAMED IT IN THE CALL fCountGen IS (2026-10-13): a replace of 18 words in one story read
		"by Replace Text" - once, like a replace of one. Evidence says "x18" for a window inside one call. */
	int32		fCount;
	uint64		fCountGen;

	UidMark() : fLast(0), fClass(kInvalidClass), fCount(0), fCountGen(0) {}
	UidMark(int64 at, ClassID cls, uint64 gen) : fLast(at), fClass(cls), fCount(1), fCountGen(gen) {}
};

struct UidRecord
{
	/** THE LAST TIME **ANYTHING** NAMED IT, kept separately from the marks below.

		WITHOUT IT, THE PER-OBJECT CAP COULD MANUFACTURE THE ALARM. Only kMaxMarksPerUid command
		classes are remembered per object (eight; "four" here until 2026-10-12, a number from before the
		cap was measured too small); one more that arrives inside the window would be recorded nowhere, the
		object would test as untouched, and "changed, and no command claimed it" - the loudest thing
		this plug-in says - would be printed because of a ceiling in here. This field is cheap and
		it is never capped, so the QUESTION is always answerable even when the LABEL is not.
	*/
	int64					fLastAny;
	std::vector<UidMark>	fMarks;

	/** The page this object was on WHEN IT WAS FIRST SEEN, and the database that UID is in.

		RESOLVED ONCE, ON FIRST SIGHT, AND THAT IS BOTH THE CHEAP CHOICE AND THE CORRECT ONE.
		Cheap: the cost is one lookup per DISTINCT OBJECT rather than one per command, and the two
		are not close - a layer deletion measured 130 commands over 18 objects. Correct: first
		sight is the earliest moment the object can be placed, and a deletion only ever makes it
		harder from there.
		SO IT IS NOT RE-ASKED WHEN AN OBJECT MOVES. An item dragged to another page and then
		deleted in the same window records the page it STARTED on. That is a gap rather than a
		wrong answer: the reader takes the union of this and what it can still resolve itself, so
		the set only ever grows. Named here because a reader who finds it will otherwise assume it
		was not thought about.
		kInvalidUID MEANS "not a page item", NOT "not asked". Objects that are on no page - a
		swatch, a style, a spread layer - are the common case, and asking again every time one of
		them is named is the cost this field exists to avoid paying 130 times.
	*/
	UID			fPageAtSight;
	IDataBase*	fDbAtSight;		///< for COMPARING against the reader's database. Never followed.
	ClassID		fClassAtSight;	///< what kind of object it was, for the report
	/** ITS SHAPE AND LABEL AT THE SAME FIRST SIGHT (2026-10-12): "Rectangle", "R2" - what the touched report says of an
		object the script then deleted. Read only for a placed object (the guard that keeps half-built hierarchies out
		of PageOfItem keeps them out of this too), once per distinct object. */
	std::string	fShapeAtSight;
	std::string	fLabelAtSight;
	/** WHAT IT STOOD IN AT THE SAME FIRST SIGHT (2026-12-20): its parent in the hierarchy, so that an image a script
		swapped out is still known as the content of the frame it was in ("NOT EXPECTED" under expect=<that frame>). */
	UID			fParentAtSight;

	/** It HAD a page and was refused for not being a page item. A THIRD STATE, not a spare bool:
		"no page" and "a page we would not use" are different facts, and collapsing them is what
		made the first version of this route look like it was working. See Sighting::fNotPlacedByClass.
	*/
	bool		fPlaceRefused;

	/** NO COMMAND HAS NAMED THIS OBJECT - THE LOOK-AHEAD PUT IT HERE, and that difference has to
		survive into the report.

		A RECORD MADE AHEAD OF THE COMMANDS HOLDS A PLACE AND NOTHING ELSE. Reporting it as
		"touched during this window" would be a claim the watcher cannot support, and if the
		deletion is cancelled or fails it would simply be false - an interceptor stands in FRONT of
		the command and never learns the outcome.
		THE PLACE IS WORTH KEEPING EITHER WAY: "this object was on page 9" does not stop being
		true because nobody deleted it, and the only consumer of a place for a deleted object is
		the line that says what was deleted - which cannot fire for an object that survived.
		=> Evidence() leaves such a record out of fByObject and keeps it in fPlacedWhenSeen.
	*/
	bool		fSeenAhead;

	/** WHICH DATABASES' COMMANDS NAMED THIS UID, AND WHEN LAST (2026-10-12). This index is keyed by the UID alone,
		and a UID names a different object in a different database: until today two documents' objects with the
		same number shared this record without trace, and a page list for one document named pages of the other's
		objects (the image comparison had photographed such a page and found it unchanged; a list has no such
		check). Two slots, kept inline so that the hot path allocates nothing; a third database sets fDbOverflow,
		which a reader takes as "any". Compared, never followed. */
	IDataBase*	fDbSeen[2];
	int64		fDbLast[2];
	bool		fDbOverflow;
	/** AND THE THIRD DATABASE ON, OFF THE HOT PATH (2026-11-03, the DOM dogfood): a book of two chapters made in one call - two
		documents made, saved and closed, both opened again by the book - named a new document's first spread (UID 238) and page
		(243) from five databases. The two slots overflowed, "any" was read, and verify said the person's front document, which
		has a spread 238 and a page 243 of its own, had been touched by "Set binding" and "Apply master". Up to kMaxDbMore more
		are kept here; the vector stays empty, and allocates nothing, until a third database names the UID. */
	std::vector<std::pair<IDataBase*, int64> > fDbMore;

	/** WHICH CALL THE SIGHT ABOVE WAS TAKEN IN (gCallGeneration, 2026-10-13). While a task start is held the record is
		kept across calls (KeepAcrossCalls), and a sight taken in an earlier call is that call's: 300 rectangles made in
		one call and deleted in the next read "deleted PageItem ... | by (touched during this window; which command
		named it was not kept)" - first seen half-built, before their path and page. A record is seen again at the
		first command that names it in each call. */
	uint64		fSightGen;

	UidRecord()
		: fLastAny(0), fPageAtSight(kInvalidUID), fDbAtSight(nil), fClassAtSight(kInvalidClass), fParentAtSight(kInvalidUID),
		  fPlaceRefused(false), fSeenAhead(false), fDbOverflow(false), fSightGen(0)
	{
		fDbSeen[0] = fDbSeen[1] = nil;
		fDbLast[0] = fDbLast[1] = 0;
	}
};

/** Records that a command of `db` named this record's UID at `here` (UidRecord::fDbSeen). */
void NoteDatabase(UidRecord& rec, IDataBase* db, int64 here)
{
	if (db == nil)
		return;
	for (int s = 0; s < 2; ++s)
	{
		if (rec.fDbSeen[s] == db)
		{
			rec.fDbLast[s] = here;
			return;
		}
	}
	for (int s = 0; s < 2; ++s)
	{
		if (rec.fDbSeen[s] == nil)
		{
			rec.fDbSeen[s] = db;
			rec.fDbLast[s] = here;
			return;
		}
	}
	// The third database on (UidRecord::fDbMore); past those, "any".
	const size_t kMaxDbMore = 30;
	for (size_t m = 0; m < rec.fDbMore.size(); ++m)
	{
		if (rec.fDbMore[m].first == db)
		{
			rec.fDbMore[m].second = here;
			return;
		}
	}
	if (rec.fDbMore.size() < kMaxDbMore)
	{
		rec.fDbMore.push_back(std::make_pair(db, here));
		return;
	}
	rec.fDbOverflow = true;
}

/** THE JOIN'S OWN INDEX: every object any command named, deduplicated.

	This is what makes "which command touched u10e?" answerable without walking the stream, and -
	the reason it exists - without the per-command item cap. Its size is bounded by the number of
	distinct objects a session touches, not by commands times items.
*/
std::map<uint32, UidRecord>	gByUid;

/** What the layer look-ahead has done in this call. RESET WHEREVER gByUid IS - a stale count beside a cleared map is
	a lie about this instrument - AND AT EVERY CALL'S Start EVEN WHEN gByUid IS KEPT (a task start held, 2026-10-13): the
	counts are printed under the call's own answer, and kept they spoke for an earlier call's layer merge in every later
	one. The pages the look-ahead placed stay in gByUid.

	THE THREE ARE THE POINT, and two of them scale on different things - see Sighting's fields.
	"Walked" alone hid an empty layer's deletion completely (measured 2026-09-04: seven spreads
	asked, nothing on the layer, and the report said not one word), and "placed" alone would hide
	what the walk COST. Together they answer the only question a reader has about a walk on the
	command path: was it worth doing on THIS document.
*/
int							gLookAheadSpreads = 0;
int							gLookAheadWalked  = 0;
int							gLookAheadPlaced  = 0;

/** ClassID -> the command's name, stored ONCE per distinct command class.

	TRANSLATED HERE, AT CAPTURE, AND ONLY ON THE MAIN THREAD - which is a correction. Translation
	used to happen in Report, and Report is now served on the HTTP listener thread so that "what
	was InDesign doing?" can be answered while the main thread is wedged. PMString::Translate() is
	a string-manager lookup, so doing it there made the promise in that code path - "reading these
	records touches no object model at all" - untrue. Doing it once per class, on the thread that
	captured it, costs nothing measurable and makes the promise true again.
	A command that first arrives on a background thread is left untranslated; the ClassID is the
	usable half anyway, and a wrong thread is not worth a nicer word.
*/
std::map<uint32, PMString>				gClassNames;

/** THE CALL THE RECORD IS IN (2026-10-13): Start() moves it on, whether or not the record is kept (KeepAcrossCalls).
	A class name is asked for again in each call (gClassNameGen) - one command class carries different names (a
	transform is "Move" in one call and "Rotate" in another), and with the record kept across a job, a move read
	"by Rotate" three calls after the rotation. A record is SEEN again at its first command in each call (UidRecord's
	fSightGen). */
uint64									gCallGeneration = 0;
std::map<uint32, uint64>				gClassNameGen;

/** The mark NoteWritten puts on a page item a call wrote without a command naming it - no ClassID of InDesign's
	(2026-10-13). Printed by its name alone, never as a number to grep for. */
const uint32							kWrittenPseudoClass = 0xFFFFFFF0u;

/** Where the current call's commands begin, in the record's own count (gBase + index) - Start() sets it. NoteWritten
	leaves alone a page item a command of THIS call named: that command already says what touched it, and the mark
	beside it read "by Move (0x2c44) + no command (written in the window)" (2026-10-13). */
int64									gCallStart = 0;

/** How many records were thrown away before the ones currently in gTouches.

	WITHOUT THIS, A MARK IS A BUFFER INDEX, AND A BUFFER INDEX STOPS MEANING ANYTHING THE
	MOMENT SOMEBODY CALLS Start(). Start clears the record, so a mark of 137 taken before it would
	afterwards point past the end of a buffer holding 4 - and the obvious readings are both wrong:
	"everything" credits this change with commands from before it, "nothing" throws away the whole
	answer. The truth is neither: if the record was reset after the mark, then EVERYTHING now in
	the buffer arrived after the mark, and what is missing is only whatever fell in between - which
	is a caveat to report, not a reason to report nothing.
*/
int64					gBase          = 0;

// (gProcessor - the command processor, held for one call per command - and the three sequence
//  counters it fed stood here until 2026-10-12; see Touch for why the sequence went.)


/** A name as UTF-8, untranslated. */
std::string Utf8Name(PMString s)
{
	s.SetTranslatable(kFalse);
	return s.GetUTF8String();
}


/** Where a record's object is NOW and what it is - asked at the first command that names it in each call (Remember,
	RememberItemAhead). Called with gMutex held, on the main thread. It resets what an earlier call saw: a sight belongs
	to the call it was taken in (UidRecord::fSightGen).
	A PAGE ITEM is placed (fPageAtSight) with its shape and label - what Remember did on first sight until 2026-10-13;
	 a container with a page and no geometry is refused (fPlaceRefused - see the refusal's measurement in Remember).
	A DEFINITION (2026-10-13) - a swatch, a layer, a style or a style group - has no page: its kind and name are kept
	 (fShapeAtSight / fLabelAtSight, fPageAtSight left invalid), so that one the call deletes is still named ("deleted
	 Swatch "Brand"" - it read "deleted PMColor u112"). */
void Sight(UidRecord& rec, IDataBase* db, UID uid)
{
	rec.fSightGen     = gCallGeneration;
	rec.fPageAtSight  = kInvalidUID;
	rec.fDbAtSight    = nil;
	rec.fClassAtSight = kInvalidClass;
	rec.fShapeAtSight.clear();
	rec.fLabelAtSight.clear();
	rec.fParentAtSight = kInvalidUID;
	rec.fPlaceRefused = false;

	const UID page = KIDMCPTouchedPages::PageOfItem(db, uid);
	if (page != kInvalidUID)
	{
		rec.fClassAtSight = db->GetClass(uid);
		InterfacePtr<IGeometry> geo(db, uid, UseDefaultIID());
		if (geo != nil)
		{
			rec.fPageAtSight  = page;
			rec.fDbAtSight    = db;
			rec.fShapeAtSight = KIDMCPTouchedPages::ShapeWord(db, uid);
			rec.fLabelAtSight = KIDMCPTouchedPages::LabelOf(db, uid);
			InterfacePtr<IHierarchy> node(db, uid, UseDefaultIID());
			rec.fParentAtSight = (node != nil) ? node->GetParentUID() : kInvalidUID;
		}
		else
		{
			rec.fPlaceRefused = true;
		}
		return;
	}

	if (db->GetClass(uid) == kInvalidClass)
		return;
	std::string kind, name;
	{
		InterfacePtr<IRenderingObject> swatch(db, uid, UseDefaultIID());
		if (swatch != nil)
		{
			kind = "Swatch";
			name = Utf8Name(swatch->GetSwatchName());
		}
	}
	if (kind.empty())
	{
		InterfacePtr<IDocumentLayer> layer(db, uid, UseDefaultIID());
		if (layer != nil)
		{
			kind = "Layer";
			name = Utf8Name(layer->GetName());
		}
	}
	if (kind.empty())
	{
		InterfacePtr<IStyleGroupHierarchy> node(db, uid, UseDefaultIID());
		if (node != nil)
		{
			const IStyleGroupHierarchy::HierarchyTypeEnum type = node->GetHierarchyType();
			if (type == IStyleGroupHierarchy::kHierarchyTypeStyle || type == IStyleGroupHierarchy::kHierarchyTypeStyleGroup)
			{
				kind = (type == IStyleGroupHierarchy::kHierarchyTypeStyle) ? "Style" : "StyleGroup";
				name = Utf8Name(node->GetFullPath(kTrue));
			}
		}
	}
	if (kind.empty())
		return;
	rec.fClassAtSight = db->GetClass(uid);
	rec.fDbAtSight    = db;
	rec.fShapeAtSight = kind;
	rec.fLabelAtSight = name;
}


/** One object of a layer that is about to be deleted, and then its children.

	Called with gMutex held, on the main thread, from LookAheadAtLayerContents below.

	FIRST SIGHT ONLY, AND HERE THAT IS CORRECTNESS RATHER THAN THRIFT. A record a COMMAND made
	holds the page resolved when that command named the object, which is the EARLIER answer and so
	the better one; overwriting it from here would move the answer forward in time and buy nothing.
	THE CHILDREN ARE WALKED EITHER WAY. A group already in the map does not mean its children are.

	fLastAny IS STAMPED WITH THE DELETION'S OWN POSITION, and without that the whole route is
	silently dead: Evidence() opens with "if (fLastAny < from) continue", so a record left at 0
	falls outside every window that starts after the recording did - which is every window a tool
	actually asks for. The stamp is honest as well as necessary: the moment being recorded IS the
	moment the layer deletion arrived, and that is what this record is evidence of.
	IT DOES NOT MAKE THE OBJECT "TOUCHED". fMarks stays empty until a command names it, and
	Evidence() keeps such a record out of fByObject - see fSeenAhead.

	@param here IN the index of the command being remembered, exactly as Remember() computed it.
	@param depth IN recursion guard. A group on a layer holds its own children, and nothing in the
	       model promises how deeply they nest.
*/
void RememberItemAhead(IDataBase* db, UID uid, int64 here, int32 depth)
{
	if (depth > kMaxLookAheadDepth || uid == kInvalidUID)
		return;

	std::map<uint32, UidRecord>::iterator hit = gByUid.find(uid.Get());
	const bool fresh = (hit == gByUid.end());
	if (fresh)
	{
		if (gByUid.size() >= kMaxUids)
			return;

		hit = gByUid.insert(std::make_pair(uid.Get(), UidRecord())).first;
		hit->second.fSeenAhead = true;
	}
	// A RECORD FROM AN EARLIER CALL IS SEEN AGAIN (2026-10-13, the record kept across a job - UidRecord::fSightGen):
	//  its place is the earlier call's. One this call's commands already named keeps its earlier, better answer.
	if (fresh || hit->second.fSightGen != gCallGeneration)
	{
		hit->second.fLastAny = here;
		++gLookAheadWalked;

		// THE SAME REFUSAL Remember() MAKES, AND FOR THE SAME MEASUREMENT (2026-09-04): a container has an owner
		// page and no geometry, and believing that page manufactures pages for a change that moved nothing -
		// deleting an EMPTY layer named eight of them. Sight() asks IGeometry, which is "has a place and a size",
		// exactly what makes an object's page mean "this page will look different without it".
		Sight(hit->second, db, uid);
		if (hit->second.fPageAtSight != kInvalidUID)
			++gLookAheadPlaced;
	}

	InterfacePtr<IHierarchy> hier(db, uid, UseDefaultIID());
	if (hier == nil)
		return;

	const int32 kids = hier->GetChildCount();
	for (int32 i = 0; i < kids; ++i)
		RememberItemAhead(db, hier->GetChildUID(i), here, depth + 1);
}


/** Records where every item on a doomed layer IS, while it still is anywhere.

	Called with gMutex held, on the main thread, from Remember() - and ONLY for a layer deletion.

	WHY THIS EXISTS, AND WHY THE OBVIOUS PLACE DOES NOT WORK (measured 2026-09-04; the user
	asked for exactly this: "deleting a layer deletes items too, so can we not compare only the
	pages those items were on?"). The answer is yes, and this is the ONE moment it is possible:

	    0x30b  kDeleteLayerCmdBoss   -> the layer      <- HERE. Everything is still hooked up.
	    0xf03                        -> a rectangle    <- its parent has ALREADY let go
	    0x2c1a Remove from Hierarchy -> that rectangle

	The per-item commands DO arrive and they DO name every object - Remember() sees all eighteen of
	them. But by then ILayoutUtils::GetOwnerPageUID has nothing to walk up to, so each one is
	refused as "on no page" and the whole deletion contributes NOTHING to the page selection.
	Measured on a 12-page document with rectangles on p.9 and p.11: the report said "the choice
	rested on the command record alone (0)" and photographed all twelve pages in order to say that
	ten of them had not changed.

	SO THE ORDER THAT MAKES fPlacedWhenSeen SAFE ELSEWHERE DOES NOT COVER THIS. "Named before it
	is unhooked" is true of every object here; it is not the same sentence as "still attached when
	first named", and a layer deletion is precisely where the two come apart.

	THE WALK IS THE SDK'S OWN (SnpInspectLayoutModel.cpp:573-597): a document layer has one
	kSpreadLayerBoss per spread - "a document with 2 spreads and 3 layers has 6 spread layer boss
	objects" (ISpreadLayer.h:40-45) - and that boss IS the display-hierarchy parent of the items on
	that layer, so the items are reached by asking each spread for this layer and walking down.
	"EACH SPREAD" INCLUDES THE MASTER SPREADS, and leaving them out is measured, not theoretical -
	see the comment on the spread list being built below.
	THE GUIDE LAYER IS DELIBERATELY NOT WALKED. The snippet takes both (kFalse then kTrue) because
	it is reporting structure; this is choosing pages to PHOTOGRAPH, and guides are not printed, so
	a page whose only loss is a guide renders identically and belongs in nobody's selection.

	COST - THE ONE WALK IN THIS FILE THAT GROWS WITH THE DOCUMENT. Three things bound it: one
	command class, once per deletion, main thread only. What it visits is counted into
	gLookAheadWalked so that the cost is reported rather than assumed.

	@param db IN the item list's own database, as Remember() resolved it.
	@param items IN the deletion's item list. Entries that are not document layers are skipped: a
	       command may name what it likes, and asking is cheaper than being wrong about it.
	@param here IN the index of this command, passed down so the records land inside the window.
*/
void LookAheadAtLayerContents(IDataBase* db, const UIDList* items, int64 here)
{
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	if (doc == nil)
		return;

	// ***** EVERY SPREAD A LAYER CAN BE ON, AND THE MASTERS ARE NOT OPTIONAL *****
	//
	// MEASURED 2026-09-05, AND THE FIRST VERSION HAD THIS WRONG IN THE WORST WAY: walking only
	// ISpreadList, a layer holding one rectangle on a MASTER page reported "0 object(s) visited" and
	// the report went on to say "Nothing was on the layer" - a sentence about the document that was
	// simply false, while the structural diff on the same page listed the rectangle it had missed.
	// A document layer exists on every spread there is (ISpreadLayer.h:40-45), and the master
	// spreads are spreads.
	// NO SEPARATE WALK FOR THEM. Anything that answers ISpread is walked the same way, and
	// anything that does not is skipped by the Query below - so master spreads cost one more list
	// and no new code path to be wrong in.
	std::vector<UID> spreadUids;
	{
		InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
		if (spreads != nil)
		{
			const int32 n = spreads->GetSpreadCount();
			for (int32 s = 0; s < n; ++s)
				spreadUids.push_back(spreads->GetNthSpreadUID(s));
		}

		InterfacePtr<IMasterSpreadList> masters(doc, UseDefaultIID());
		if (masters != nil)
		{
			const int32 n = masters->GetMasterSpreadCount();
			for (int32 s = 0; s < n; ++s)
				spreadUids.push_back(masters->GetNthMasterSpreadUID(s));
		}
	}

	if (spreadUids.empty())
		return;

	const size_t spreadCount = spreadUids.size();
	const int32  named       = items->Length();

	for (int32 n = 0; n < named; ++n)
	{
		InterfacePtr<IDocumentLayer> docLayer(db, items->At(n), UseDefaultIID());
		if (docLayer == nil)
			continue;

		for (size_t s = 0; s < spreadCount; ++s)
		{
			InterfacePtr<ISpread> spread(db, spreadUids[s], UseDefaultIID());
			if (spread == nil)
				continue;

			int32 position = 0;
			InterfacePtr<ISpreadLayer> spreadLayer(
				spread->QueryLayer(docLayer, &position, kFalse /* not the guide layer */));
			if (spreadLayer == nil)
				continue;

			// COUNTED HERE, BEFORE ANYTHING IS FOUND. This is the half of the cost that grows with
			// the DOCUMENT, and counting it only when it found something is exactly what made an
			// empty layer's deletion look like no deletion at all.
			++gLookAheadSpreads;

			InterfacePtr<IHierarchy> hier(spreadLayer, UseDefaultIID());
			if (hier == nil)
				continue;

			// THE LAYER ITSELF IS NOT RECORDED, only what is on it. The spread layer is a
			// container with an owner page and no geometry - the refusal above would throw it
			// away anyway, and counting it as "walked" would overstate what this cost.
			const int32 kids = hier->GetChildCount();
			for (int32 i = 0; i < kids; ++i)
				RememberItemAhead(db, hier->GetChildUID(i), here, 0);
		}
	}
}


/** Copies what is worth keeping out of a command. Called with gMutex held. */
/** The objects a command names: its item list - and for a label being set, which names nothing there, the objects on its own data.
	(2026-11-01, the audit) A LABEL IS AN EDIT OF AN OBJECT WHOSE COMMAND NAMES NO OBJECT: kSetScriptingTagCmdBoss carries its targets in IScriptTagCmdData::GetScriptList, the one thing that
	 header leaves open to a plug-in. Until today such a call named nothing - "0 object(s) touched" - and in a document behind the front one nothing said the document had changed at all.
	 Asked only of that one class, and only when the list is empty: this runs for every command in the application. A target with no UID of its own is left out.
	@param holder OUT what the answer points into, when it is not the command's own list. */
const UIDList* ItemsOf(ICommand* cmd, std::unique_ptr<UIDList>& holder)
{
	const UIDList* const items = cmd->GetItemList();
	if ((items != nil && items->Length() > 0) || ::GetClass(cmd) != kSetScriptingTagCmdBoss)
		return items;
	InterfacePtr<IScriptTagCmdData> data(cmd, UseDefaultIID());
	ScriptList targets;
	if (data == nil || data->GetScriptList(targets) != kSuccess)
		return items;
	for (size_t i = 0; i < targets.size(); ++i)
	{
		const UIDRef ref = KIDMCPCmdWatch::RefOfLabelled(targets[i]);
		if (ref.GetDataBase() == nil || ref.GetUID() == kInvalidUID)
			continue;
		if (holder.get() == nil)
			holder.reset(new UIDList(ref.GetDataBase()));
		if (holder->GetDataBase() == ref.GetDataBase())
			holder->Append(ref.GetUID());
	}
	return (holder.get() != nil) ? holder.get() : items;
}


void Remember(ICommand* cmd, bool inCall)
{
	// THE OLDEST GOES, NOT THE NEWEST - and the old way round was the same failure this file
	// has now made three times. Discarding the newest truncates the record AT THE END, which is
	// precisely where the change being examined lives, so an overflow made the recent window
	// incomplete and switched the alarm off. Rotating instead keeps the recent window whole; what
	// is lost is old, and a caller whose window began back there is told so by resetSinceMark.
	while (gTouches.size() >= kMaxTouches)
	{
		gTouches.pop_front();
		++gBase;			// the absolute index of the oldest record still held
		++gRotated;
	}

	Touch touch;
	touch.fClass      = ::GetClass(cmd);
	touch.fMainThread = IDThreading::IsMainThreadDomain();
	touch.fInCall     = inCall;
	touch.fScripts    = (!inCall && touch.fMainThread) ? RunningScripts() : 0;

	// THE ONE COMMAND WHOSE ARGUMENTS WE READ. Why only one, and why this one, is in
	// Touch::fDetail: a page being inserted is invisible to BOTH other instruments - the snippet
	// carries no <Page> at all, and there is no signal for it - so this is the only place the fact
	// can come from.
	//
	// AND THE GENERATED-OBJECT PROBLEM DOES NOT BITE HERE, which is what makes it workable. An
	// interceptor runs BEFORE the command, so it can never name what that command is about to
	// create - but what gets created here is a PAGE, while the SPREAD it goes into already exists.
	// The UIDRef on the data interface is valid at this moment, and the position is an argument
	// rather than an outcome.
	if (touch.fClass == kNewPageCmdBoss)
	{
		InterfacePtr<IPageCmdData> pageData(cmd, UseDefaultIID());
		if (pageData != nil)
		{
			std::ostringstream d;
			const int32 count = pageData->GetNewPageInsertCount();
			const int32 pos   = pageData->GetNewPageInsertPosition();

			d << "insert " << count << " page(s) ";

			// -1 MEANS "AT THE END", AND THAT IS MEASURED RATHER THAN ASSUMED. The header says
			// only "zero-based" and says nothing at all about a negative value. Measured
			// 2026-08-27 by driving all three cases from a script and reading this back:
			//
			//     pages.add()                    -> -1
			//     pages.add(AT_BEGINNING)        ->  0
			//     pages.add(AFTER, pages[1])     ->  1
			//
			// => non-negative is the zero-based index; -1 is the end. Printing the raw -1 would
			// hand the reader exactly the guess this comment exists to remove.
			if (pos < 0)
				d << "at the end";
			else
				d << "at position " << pos;

			const UIDRef spread = pageData->GetNewPageSpread();
			if (spread.GetUID() != kInvalidUID)
				d << " of spread u" << std::hex << spread.GetUID().Get() << std::dec;

			touch.fDetail = d.str();
		}
	}

	// The name is stored once per command class, not once per command - see gClassNames.
	{
		const uint32 key = touch.fClass.Get();
		// AND AGAIN IN EACH CALL (gClassNameGen, 2026-10-13): one class carries different names - "Move", "Rotate".
		const std::map<uint32, uint64>::const_iterator named = gClassNameGen.find(key);
		if (gClassNames.find(key) == gClassNames.end() || named == gClassNameGen.end() || named->second != gCallGeneration)
		{
			gClassNameGen[key] = gCallGeneration;
			// ASKED FOR ONLY ON A CLASS NOBODY HAS SEEN YET. A per-record PMString was stored here
			// until the buffer grew: at 87 commands per text frame a real operation fills tens of
			// thousands of records, and a string on each of them is megabytes restating a few
			// dozen words. The name belongs to the CLASS, so one copy per class is all there is.
			PMString name;
			cmd->GetName(&name);
			if (touch.fMainThread)
				name.Translate();
			gClassNames[key] = name;
		}
	}

	// GetItemList CAN RETURN nil: the public implementation answers NULL when its list has no
	// database (Command.cpp, Command::GetItemList - ICommand.h itself does not say so; this said "the
	// header says so", and stood twice, until 2026-10-12). A self-targeting command carries its
	// database on a data interface instead. That is not an error and not worth a line in the report -
	// it is simply a command that does not name its objects.
	std::unique_ptr<UIDList> labelled;
	const UIDList* const items = ItemsOf(cmd, labelled);
	if (items != nil)
	{
		const int32 count = items->Length();
		const int64 here  = gBase + static_cast<int64>(gTouches.size());	// this record's index

		// THE LIST'S OWN DATABASE, which is the only honest answer to "whose document is this?" -
		// the same choice NoteOwnWork makes below, and for the same reason. Asked once per
		// command rather than once per item.
		IDataBase* const db = items->GetDataBase();
		touch.fDb = db;

		for (int32 i = 0; i < count; ++i)
		{
			// The printed stream keeps its short list; the JOIN keeps the long one.
			if (touch.fItems.size() < kMaxItemsPerTouch)
				touch.fItems.push_back(items->At(i));

			if (static_cast<size_t>(i) >= kMaxItemsRemembered)
			{
				++gLost;
				continue;
			}

			const uint32 uid = items->At(i).Get();

			std::map<uint32, UidRecord>::iterator hit = gByUid.find(uid);
			bool firstSight = false;
			if (hit == gByUid.end())
			{
				if (gByUid.size() >= kMaxUids)
				{
					++gLost;
					continue;
				}
				hit = gByUid.insert(std::make_pair(uid, UidRecord())).first;
				firstSight = true;
			}

			UidRecord& rec = hit->second;
			rec.fLastAny = here;		// always, and never capped - see the field
			NoteDatabase(rec, db, here);

			// ***** WHERE IT IS, ASKED WHILE IT STILL EXISTS *****
			//
			// THE ONE PIECE OF WORK IN THIS FILE THAT IS DONE FOR SOMEBODY ELSE, AND IT HAS TO BE
			// DONE HERE OR NOT AT ALL. We are standing in front of the command. Afterwards - which
			// is when the pixel instrument asks - an object the command deleted cannot be placed by
			// anybody: IDataBase::GetClass answers kInvalidClass and there is no page to find.
			// Measured 2026-09-04: a layer deletion contributed ZERO pages to the page selection
			// while the structural diff named both of its rectangles, because the record was right
			// and the lookup came too late.
			//
			// THREE THINGS KEEP IT OFF THE HOT PATH, and all three are needed:
			//   - FIRST SIGHT ONLY. One lookup per distinct object, not per command. The layer
			//     deletion above was 130 commands over 18 objects.
			//   - RECORDING ONLY. The resident half (NoteOwnWork) never reaches this line; it runs
			//     for every command in the application and must stay a pointer and a flag.
			//   - MAIN THREAD ONLY. Same test the name translation above uses, and for a stronger
			//     reason: KIDMCPTouchedPages is main-thread-only by its own header.
			//
			// AND IT IS THE ONLY MODEL READ IN THIS FILE. Everything else here copies numbers the
			// command already holds. If interception ever starts costing measurable time, this is
			// the line to measure first.
			//
			// AND A PAGE IS NOT ENOUGH: THE OBJECT HAS TO BE A PAGE ITEM. Measured 2026-09-04,
			// and it is the whole reason this block has a second half. Deleting an EMPTY LAYER -
			// a change every pixel in the document survives untouched - walks the layer's
			// per-spread objects, and ILayoutUtils::GetOwnerPageUID answers each of them with a
			// REAL PAGE. The route named eight pages for a document where nothing moved. Such an
			// object is a container: it is where items live, not something that is drawn.
			// IGeometry IS THE TEST, because "has a place and a size" is exactly what makes an
			// object's page mean "this page will look different without it".
			// THE REFUSAL IS COUNTED RATHER THAN DROPPED - a filter whose effect nobody can see
			// is one somebody removes while tidying. See Sighting::fNotPlacedByClass.
			// AND AT THE FIRST COMMAND OF EACH CALL, NOT ONLY THE FIRST EVER (2026-10-13): while a task start is held
			//  the record outlives the call (KeepAcrossCalls), and a sight is the call's it was taken in - see Sight().
			if ((firstSight || rec.fSightGen != gCallGeneration) && touch.fMainThread && db != nil)
				Sight(rec, db, items->At(i));

			// Same command class twice on one object is one fact with two timestamps, not two facts.
			bool already = false;
			for (size_t m = 0; m < rec.fMarks.size(); ++m)
			{
				if (rec.fMarks[m].fClass == touch.fClass)
				{
					rec.fMarks[m].fLast = here;
					if (rec.fMarks[m].fCountGen == gCallGeneration)
						++rec.fMarks[m].fCount;
					else
					{
						rec.fMarks[m].fCount = 1;
						rec.fMarks[m].fCountGen = gCallGeneration;
					}
					already = true;
					break;
				}
			}
			// FULL: THE OLDEST MARK MAKES ROOM (2026-10-13). Dropping the new class instead was harmless while every
			//  call began with an empty record; kept across a job, an object named by eight classes in one call
			//  (a new frame takes seventeen commands) had no room left for the next call's - whose report then
			//  said "which command named it was not kept" about every object it deleted.
			if (!already && rec.fMarks.size() >= kMaxMarksPerUid)
			{
				size_t oldest = 0;
				for (size_t m = 1; m < rec.fMarks.size(); ++m)
					if (rec.fMarks[m].fLast < rec.fMarks[oldest].fLast)
						oldest = m;
				rec.fMarks.erase(rec.fMarks.begin() + static_cast<std::ptrdiff_t>(oldest));
			}
			// NOT COUNTED AS A LOSS, AND THAT DISTINCTION IS THE WHOLE POINT OF THIS CEILING.
			// Running out of room for a fifth command NAME on an object costs a label. It does not
			// cost the ANSWER: fLastAny above is never capped, so "was this object touched during
			// the window?" is still exactly right. Counting it as incompleteness would switch the
			// alarm off - measured 2026-08-26, deleting one text frame fires five command classes
			// on its story, so an ordinary delete disarmed the instrument. That is the same shape
			// of failure as the sixteen-item print cap this index was built to escape, one level
			// down, and it was reintroduced by the fix for it.
			if (!already && rec.fMarks.size() < kMaxMarksPerUid)
				rec.fMarks.push_back(UidMark(here, touch.fClass, gCallGeneration));
		}

		// ***** THE ONE CHANGE WHOSE CONTENTS LEAVE BEFORE ANY COMMAND CAN NAME THEM *****
		//
		// AFTER THE LOOP AND NOT INSIDE IT. The look-ahead walks a whole layer across every
		// spread, so it is one piece of work per COMMAND; inside the loop it would repeat that
		// walk once for every entry in the item list.
		// THE GUARDS ARE THE LOOP'S OWN, less "first sight": the main thread (this reads the
		// model), a real database, and the single command class that needs it.
		if (touch.fClass == kDeleteLayerCmdBoss && touch.fMainThread && db != nil)
			LookAheadAtLayerContents(db, items, here);
	}

	gTouches.push_back(touch);
}


/** Records the database a command is about to touch, when the command is part of our own work.

	Called with gMutex held, on whichever thread the command arrived on, and INDEPENDENTLY OF
	gRecording - this is the resident half. Outside our own work it returns at once; inside, it
	costs a nil check, a pointer read and, once per database, one insertion into a set that never
	holds more than a few entries.
	(It was NoteIfSomebodyElse until 2026-10-12, and also flagged every database touched OUTSIDE our
	own work - the staleness guard of the A/B pair, read by nothing since that pair went on
	2026-09-02. See gTouchedByUs.)

	THE COMMAND'S OWN ITEM LIST NAMES THE DATABASE IT WILL TOUCH, which is the only honest answer
	to "whose document is this?". Asking what is in front instead is what produced the
	wrong-document diff on 2026-08-30: the front
	document and the edited document are different questions, and only one of them is being asked.

	A COMMAND WITH NO ITEM LIST IS INVISIBLE HERE, and that is a real hole rather than a tidy
	edge case. A self-targeting command carries its database on a data interface instead, and
	there is no generic way to read that (the interface type differs per command - the same wall
	the recorder hits when it tries to read VALUES). So a document a script changed ONLY through
	such a command is missed. It errs towards silence, which is the DANGEROUS direction here, so it
	is written down rather than assumed away: what makes it tolerable is that ordinary editing -
	typing, moving, styling, deleting - names its objects, which is measured every time this
	instrument prints a report.
*/
void NoteOwnWork(ICommand* cmd)
{
	// OUTSIDE OUR OWN WORK THERE IS NOTHING TO RECORD - asked first, so a person's editing costs one
	//  comparison here.
	if (gOwnWorkDepth <= 0)
		return;

	std::unique_ptr<UIDList> labelled;
	const UIDList* const items = ItemsOf(cmd, labelled);
	if (items == nil)
		return;

	IDataBase* const db = items->GetDataBase();
	if (db == nil)
		return;

	// A COPY OF A DOCUMENT IS NOT AN EDIT OF IT (2026-10-11). A background export starts by copying the document it
	//  exports - kCloneDocCmdBoss naming the document's root (u1) - and leaves the document as it was (measured on an
	//  export read_extendscript queued: modified false before and after).
	//  Counted here, the copy read as a change: run_extendscript said its script
	//  ALSO CHANGED a document it exported, and read_extendscript called queueing an export NOT A READ. (The recorder
	//  still lists the command.)
	if (::GetClass(cmd) == kCloneDocCmdBoss)
		return;

	// OUR OWN WORK COVERS EVERY THREAD WHILE IT IS OPEN, not just the main one: a background command
	// running during our own work is counted as a consequence of it.
	gTouchedByUs.insert(db);
}


/** Advances the generation of the database a command names (gGeneration). Called with gMutex held, for every
	command, whoever runs it - outside our own work too, which is the point: the cache it seals must notice a
	person's edit. One map lookup per command. The same exception as NoteOwnWork: a background export's copy of a
	document (kCloneDocCmdBoss) is not an edit of it. */
void CountGeneration(ICommand* cmd)
{
	std::unique_ptr<UIDList> labelled;
	const UIDList* const items = ItemsOf(cmd, labelled);
	if (items == nil)
		return;
	IDataBase* const db = items->GetDataBase();
	if (db == nil)
		return;
	if (::GetClass(cmd) == kCloneDocCmdBoss)
		return;
	++gGeneration[db];
}


/** The installed interceptor, or nil. Held so it can be deinstalled: the processor keeps a raw
	pointer, so releasing this while installed would leave InDesign calling into freed memory.
*/
std::atomic<ICommandInterceptor*> gInstalled(nil);


/** The one global command processor, or nil. */
ICommandProcessor* QueryProcessor()
{
	ISession* const session = GetExecutionContextSession();
	return (session != nil) ? session->QueryCommandProcessor() : nil;
}

}	// anonymous namespace


// EVERYTHING BELOW IS AT FILE SCOPE, AND IT HAS TO BE. CREATE_PMINTERFACE defines a factory
// function that KIDMCPNoStrip.cpp refers to BY NAME; put it inside the anonymous namespace and the
// symbol gets internal linkage, the compile succeeds without a murmur, and the link fails with
// LNK2019 on Get<Impl>_InterfaceFactory. This project has paid for that once already
// (the KIDMCPDefer work - an instrument retired 2026-10-11) - and paid again
// here, writing this file.


/** The interceptor itself.

	READ THE RETURN VALUE FIRST: it is kCmdNotHandled on every path but ONE. This class is allowed
	to cancel any command in InDesign, and cancels only a paste KIDMCPPasteGuard refuses - another
	program's text, inside a call that came through the door (2026-12-15, the security review; the MCP
	edition's alone - the scripts-only edition has no door). Every
	other command gets kCmdNotHandled - "pass it on, the others decide", which is what an observer that
	is not there would produce.
*/
class KIDMCPCmdWatchImpl : public CPMUnknown<ICommandInterceptor>
{
public:
	KIDMCPCmdWatchImpl(IPMUnknown* boss) : CPMUnknown<ICommandInterceptor>(boss) {}
	virtual ~KIDMCPCmdWatchImpl() {}

	virtual InterceptResult InterceptProcessCommand(ICommand* cmd)
	{
		// ITS OWN TIME (2026-11-17 - OwnTimeUs): on the main thread, from here to the end - what this plug-in adds to every
		//  command a script runs.
		const bool onMain = IDThreading::IsMainThreadDomain();
		// AND A SAVE INSIDE A TRIAL'S OR A READ'S STEP (2026-12-16, KIDMCPTrial::RefusesSave): a class comparison, then the
		//  command's error set - it did not run, so it is not recorded.
		if (onMain && KIDMCPTrial::RefusesSave(cmd))
			return kCmdHandled;
		const std::chrono::steady_clock::time_point began = onMain ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
		// try/catch AROUND EVERYTHING. We are standing inside InDesign's command processing; an
		// exception leaving here does not land anywhere good. There is nothing useful to do with
		// one either, so it is swallowed and the command carries on untouched.
		bool captureValues = false;
		bool logIt = false;
		// A TOOL CALL RUNNING, OR NOT (2026-11-26): a command with none running is a person's, or InDesign's own - the record says so
		//  row by row (Touch::fInCall), and so does the line about the layout view (ViewMovesSince). Asked BEFORE the record's lock:
		//  KIDMCPMenuBar takes a lock of its own, and the two are never held together this way round.
		const bool inCall = false;		// no tool call in the scripts-only edition
		try
		{
			std::lock_guard<std::mutex> lock(gMutex);
			++gSeenProcess;
			if (cmd != nil && gQuiet == 0)		// a Quiet scope: our own housekeeping, not the script's work
			{
				logIt = true;		// the command log (2026-11-08) - written below, outside this lock
				const ClassID cls = ::GetClass(cmd);
				// A READ OF FILE > OPEN RECENT'S LIST IS NOBODY'S WORK (2026-12-19, measured with the stack - the test build's
				//  switch stack-of-command): a moment after the list changed, or a document opened or closed, InDesign's own
				//  Home screen reads the whole list again from the message loop - 17 to 19 of these - and a script's idle
				//  processing between two requests lets that moment fall inside a call. They were said as the call's: "SUMMARY:
				//  19 command(s)" under a call that only took a task start. The command reads; no generation moves for it and the
				//  record does not hold it. (The log does, under All commands - KIDMCPLog's kQuietClasses.)
				const bool readsRecentList = (cls == kFileListGetNthFileCmdBoss);

				// THE RESIDENT HALF RUNS WHETHER OR NOT ANYBODY IS RECORDING: which documents a
				// call's own work touched is asked of every call, armed recorder or not - and every
				// command advances its document's generation, which seals verify's cache.
				if (!readsRecentList)
				{
					CountGeneration(cmd);
					NoteOwnWork(cmd);
				}

				// THE LAYOUT VIEW ASKED TO MOVE (gViewMoves): the page a view shows, or where it stands and at what zoom, about to change.
				if (cls == kSetSpreadCmdBoss || cls == kZoomToCmdBoss)
				{
					if (gViewMoves.size() < kViewMovesKept)
					{
						ViewMove move;
						move.fClass = cls.Get();
						const UIDList* const items = cmd->GetItemList();
						move.fDB = (items != nil) ? items->GetDataBase() : nil;
						move.fTarget = (items != nil && items->Length() > 0) ? items->At(0) : kInvalidUID;
						move.fInCall = inCall;
						move.fScripts = (!inCall && IDThreading::IsMainThreadDomain()) ? RunningScripts() : 0;
						gViewMoves.push_back(move);
					}
					else
						++gViewMovesLost;
				}

				if (gRecording && !readsRecentList)
				{
					Remember(cmd, inCall);
					captureValues = true;
				}
			}
		}
		catch (...)
		{
		}


		// THE COMMAND LOG (2026-11-08 - KIDMCPLog.h): every command but our own housekeeping, recorder armed or not - the log
		//  is always there. OUTSIDE the record's lock (it has a lock of its own and calls nothing back), it reads
		//  the command's name and class and nothing else, logs only the main thread's, and never throws.
		if (logIt)
			KIDMCPLog::AddCommand(cmd);

		if (onMain)
		{
			gOwnUs += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - began).count();
			++gOwnCommands;
		}
		return kCmdNotHandled;
	}

	/** COUNTED BUT NOT RECORDED. A scheduled command is one that will be processed later, and it
		arrives at InterceptProcessCommand when it is - so remembering it here would report every
		such change twice. The count is kept because "how much traffic is there really?" is a
		question this stage exists to answer with a number.
	*/
	virtual InterceptResult InterceptScheduleCommand(ICommand* /*cmd*/)
	{
		try
		{
			std::lock_guard<std::mutex> lock(gMutex);
			++gSeenSchedule;
		}
		catch (...)
		{
		}

		return kCmdNotHandled;
	}

	// The interface's two remaining entry points. InterceptExecuteDynamic is marked DEPRECATED in
	// ICommandInterceptor.h and InterceptExecuteImmediate is marked "will eventually go away";
	// both are pure virtual, so they must exist, and neither is a place to put behaviour.
	virtual InterceptResult InterceptExecuteDynamic(ICommand* /*cmd*/)   { return kCmdNotHandled; }
	virtual InterceptResult InterceptExecuteImmediate(ICommand* /*cmd*/) { return kCmdNotHandled; }

	/** NOT USED, AND THAT IS DELIBERATE. The interface offers InstallSelf/DeinstallSelf, but the
		processor's own InstallInterceptor/DeinstallInterceptor are what actually do the work
		(ICommandProcessor.h:102-103) and this file has to hold the pointer anyway to release it.
		Two ways to install one thing is how a pointer gets left behind.
	*/
	virtual void InstallSelf()   {}
	virtual void DeinstallSelf() {}
};

CREATE_PMINTERFACE(KIDMCPCmdWatchImpl, kKIDMCPCmdWatchImpl)


/** Puts the interceptor in place if it is not there already.

	IDEMPOTENT, AND IT IS THE ONLY PLACE THAT INSTALLS. ICommandInterceptor offers InstallSelf as
	a second way in, and the class above refuses it for this reason: two ways to install one thing
	is how a pointer gets left behind in InDesign's command processor.

	@param why OUT why it could not be installed. Untouched on success.
	@return true when the interceptor is installed afterwards.
*/
static bool EnsureInstalled(std::string& why)
{
	if (gInstalled != nil)
		return true;

	InterfacePtr<ICommandProcessor> processor(QueryProcessor());
	if (processor == nil)
	{
		why = "the command processor could not be reached";
		return false;
	}

	InterfacePtr<ICommandInterceptor> watcher(
		static_cast<ICommandInterceptor*>(::CreateObject(kKIDMCPCmdWatchBoss, IID_ICOMMANDINTERCEPTOR)));
	if (watcher == nil)
	{
		why = "the watcher object could not be created (kKIDMCPCmdWatchBoss)";
		return false;
	}

	// (gProcessor was taken here for the sequence read, which went on 2026-10-12 - see Touch. Its note
	//  kept a lesson worth keeping: it was once declared and never assigned, the read never ran, and
	//  the report called the resulting permanent 0 "measured". A claim nobody re-derived is not
	//  evidence just because it is old.)

	// THE REFERENCE IS HANDED OVER, NOT SHARED. The processor stores a raw pointer, so this file
	// keeps the reference alive on its behalf until Shutdown takes it back.
	watcher->AddRef();
	gInstalled = watcher;
	processor->InstallInterceptor(watcher);
	return true;
}


/** Takes the interceptor back out. Only Shutdown calls this: stopping the RECORDER must not
	remove the resident half, which is the whole change of 2026-08-31.
*/
static void Uninstall()
{
	if (gInstalled == nil)
		return;

	InterfacePtr<ICommandProcessor> processor(QueryProcessor());
	if (processor != nil)
		processor->DeinstallInterceptor(gInstalled.load());

	// THE LOCK IS TAKEN BEFORE THE RELEASE. Deinstalled above, no further command can arrive - and
	//  waiting for the lock is what makes that true for a command already inside the interceptor on
	//  another thread (a background export's), which leaves its locked body before the object can go.
	//  (The lock came after the release until 2026-10-12, where it guarded gProcessor, now gone.)
	{
		std::lock_guard<std::mutex> lock(gMutex);
	}

	gInstalled.load()->Release();
	gInstalled = nil;
}


/* Install
*/
void KIDMCPCmdWatch::Install()
{
	// THE FAILURE IS SWALLOWED ON PURPOSE. Startup has nobody to report to and nothing to do
	// about it; every reader of this module already handles "saw nothing", and Start() below says
	// why it could not record if a caller ever asks for the recorder.
	std::string why;
	EnsureInstalled(why);
}


/* Start
*/
bool KIDMCPCmdWatch::Start(std::string& out)
{
	std::string why;
	if (!EnsureInstalled(why))
	{
		out = "not recording: " + why + ".";
		return false;
	}

	std::lock_guard<std::mutex> lock(gMutex);

	// SOMEBODY ELSE'S RECORDING IS NOT RESTARTED. Clearing here would throw away the window a
	// deliberate watcher is in the middle of measuring; AutoWatch only calls this when IsRunning()
	// says nobody is recording, so the ordinary path still gets a clean buffer.
	if (gRecording)
	{
		std::ostringstream o;
		o << "already recording; " << gTouches.size() << " command(s) recorded so far.";
		out = o.str();
		return true;
	}

	// KEPT WHILE A TASK START IS HELD (KeepAcrossCalls, 2026-10-13): task_diff reads from the task start's mark, and
	//  emptying here cut the job's record at every call. Each call still reads only its own part (Evidence's mark),
	//  and sees its objects and names its commands afresh (gCallGeneration).
	++gCallGeneration;
	// THE LOOK-AHEAD'S COUNTS ARE THE CALL'S, KEPT OR NOT (2026-10-13, the blind-spot sweep): with a task start held they
	//  were not reset, and "A layer deletion was read ahead of its commands: 5 spread layer(s)" stood under the answer of
	//  every call after the one that merged a layer - a guide added, a stroke style made, an undo. They say what THIS
	//  call's look-ahead did (KIDMCPTouchedPages::Describe prints them); the pages it placed are in gByUid either way.
	gLookAheadSpreads = 0;
	gLookAheadWalked  = 0;
	gLookAheadPlaced  = 0;
	if (!gKeep)
	{
		gBase        += static_cast<int64>(gTouches.size());
		gTouches.clear();
		gByUid.clear();
		gClassNames.clear();
		gClassNameGen.clear();
		gSeenProcess  = 0;
		gSeenSchedule = 0;
		gRotated      = 0;
		gLost         = 0;
	}
	gCallStart    = gBase + static_cast<int64>(gTouches.size());
	gRecording    = true;

	out = "recording every command InDesign runs, with the objects it operates on. Read it with "
		  "verify action=\"touched\", and stop it when you are done - this copies an item list on "
		  "the path of every command in the application.";
	return true;
}


/* KeepAcrossCalls
*/
void KIDMCPCmdWatch::KeepAcrossCalls(bool keep)
{
	std::lock_guard<std::mutex> lock(gMutex);
	gKeep = keep;
}


/* NoteWritten
*/
void KIDMCPCmdWatch::NoteWritten(IDataBase* db, const std::map<uint32, uint32>& written)
{
	if (db == nil || written.empty())
		return;

	// The page items among them, asked BEFORE the lock (model reads off the record's path - Sight's rule).
	std::vector<uint32> items;
	for (std::map<uint32, uint32>::const_iterator it = written.begin(); it != written.end(); ++it)
	{
		const UID uid(it->first);
		const ClassID cls = db->GetClass(uid);
		// AND NO MASTER SPREAD (2026-10-13, the wide sweep): a layer added writes the master's spread layers, and
		//  "touched MasterSpread uf5 ... by no command (written in the window)" stood under it - a container, like a spread.
		if (cls == kInvalidClass || cls == kPageBoss || cls == kSpreadBoss || cls == kSpreadLayerBoss
			|| cls == kMasterPagesBoss)
			continue;
		InterfacePtr<IGeometry> geo(db, uid, UseDefaultIID());
		InterfacePtr<IHierarchy> hier(db, uid, UseDefaultIID());
		if (geo == nil || hier == nil || hier->GetSpreadUID() == kInvalidUID)
			continue;
		items.push_back(it->first);
	}
	if (items.empty())
		return;

	std::lock_guard<std::mutex> lock(gMutex);
	const int64 end = gBase + static_cast<int64>(gTouches.size());
	if (!gRecording || end <= gBase)
		return;
	const int64 here = end - 1;			// the call's last command: inside this window, outside the next
	const ClassID pseudo(kWrittenPseudoClass);
	if (gClassNames.find(kWrittenPseudoClass) == gClassNames.end())
	{
		PMString name("no command (written in the window)");
		name.SetTranslatable(kFalse);
		gClassNames[kWrittenPseudoClass] = name;
	}
	for (size_t i = 0; i < items.size(); ++i)
	{
		std::map<uint32, UidRecord>::iterator hit = gByUid.find(items[i]);
		if (hit == gByUid.end())
		{
			if (gByUid.size() >= kMaxUids)
			{
				++gLost;
				continue;
			}
			hit = gByUid.insert(std::make_pair(items[i], UidRecord())).first;
		}
		UidRecord& rec = hit->second;
		bool namedThisCall = false;			// a command of this call named it - see gCallStart
		for (size_t m = 0; m < rec.fMarks.size() && !namedThisCall; ++m)
			namedThisCall = (rec.fMarks[m].fClass != pseudo && rec.fMarks[m].fLast >= gCallStart);
		if (namedThisCall)
			continue;
		if (rec.fLastAny < here)
			rec.fLastAny = here;
		NoteDatabase(rec, db, here);
		bool already = false;
		for (size_t m = 0; m < rec.fMarks.size() && !already; ++m)
			if (rec.fMarks[m].fClass == pseudo)
			{
				rec.fMarks[m].fLast = here;
				already = true;
			}
		if (already)
			continue;
		if (rec.fMarks.size() >= kMaxMarksPerUid)		// the oldest makes room - see Remember
		{
			size_t oldest = 0;
			for (size_t m = 1; m < rec.fMarks.size(); ++m)
				if (rec.fMarks[m].fLast < rec.fMarks[oldest].fLast)
					oldest = m;
			rec.fMarks.erase(rec.fMarks.begin() + static_cast<std::ptrdiff_t>(oldest));
		}
		rec.fMarks.push_back(UidMark(here, pseudo, gCallGeneration));
	}
}


/* Stop
*/
bool KIDMCPCmdWatch::Stop(std::string& out)
{
	std::lock_guard<std::mutex> lock(gMutex);

	if (!gRecording)
	{
		out = "not recording.";
		return true;
	}

	gRecording = false;

	std::ostringstream o;
	// ASCII ONLY IN ANYTHING THAT TRAVELS. A star or a warning sign here compiles (CP932 has one
	// of them) and arrives as "??" at the caller.
	// (Its last sentence said the interceptor stays to notice somebody else editing a document until
	//  2026-10-12 - a guard nothing had read since 2026-09-02. What it stays for is below.)
	o << "stopped recording. " << gTouches.size() << " command(s) are still held and can be read "
	  << "with verify action=\"touched\"; " << gSeenProcess << " were seen in total. NOTE the "
	  << "interceptor itself stays in place - it is what tells a call which documents its own work "
	  << "touched.";
	out = o.str();
	return true;
}


/* Report

   THE SHAPE OF THIS ANSWER WAS DECIDED BY WHAT IT IS FOR, and two drafts got it wrong in
   the ways below.

   The first printed a list of commands and nothing else, which is good for exactly one thing:
   narrowing down which object a change landed on. That is the SMALLEST of the uses. The stream
   also answers:

     - WHICH CmdBoss DOES INDESIGN USE FOR THIS? Do the thing once through the UI or a script,
       read what ran, and write the C++ that does the same. That is this project's first principle
       - see how the official code does it, and write it that way from the start - asked of the
       running application instead of of the documentation. It normally needs a debug build and
       the diagnostic log; this is a Release answer.
     - WHAT WAS IT DOING JUST BEFORE IT STOPPED? The last commands before a hang ARE the
       diagnosis, which is why this answer is served without the main thread.
     - WHAT DID THE PERSON JUST DO BY HAND? Demonstration, read back as operations.

   The second draft grouped by command sequence, which is a weak spine: several changes can be
   merged into one sequence. A sequence boundary is chosen by whoever ran the
   work - run_extendscript with undo="entire-script" puts a whole script in ONE - so the same work groups
   differently depending on an argument we passed. Grouping by it reports our own flag back to us.

   SO THE TWO SUMMARIES ARE BUILT ON THINGS THE CALLER DOES NOT CONTROL - which objects were
   touched, and which class of command ran - and the raw stream is kept underneath both, because
   for the reverse-lookup use the "noise" IS the signal.
*/
bool KIDMCPCmdWatch::Report(int32 maxRows, std::string& out)
{
	if (maxRows < 0)
		maxRows = 40;

	std::vector<Touch> copy;
	int64 seenProcess = 0, seenSchedule = 0, rotated = 0;

	// THIS READ gInstalled UNTIL 2026-09-02, AND SAID "(still watching)" AFTER Stop - because
	//  Stop deliberately leaves the interceptor INSTALLED (its resident half) and only turns
	//  RECORDING off. The heading is about the recording - the tax the description warns about - so
	//  that is the flag it reads. Found by the tool review of that day (#2): the one instrument for
	//  "did I remember to stop it" answered yes when it was off.
	bool running = false;

	// NAMES ARE COPIED, NOT TRANSLATED HERE, and that is a correction rather than a tidy-up.
	// This function is served on the HTTP listener thread when the main thread is wedged - that is
	// the entire reason the fast path exists - and the comment justifying it promised that reading
	// these records "touches no object model at all". It then called PMString::Translate() once per
	// row, which is a string-manager lookup: a service call, from a background thread, in exactly
	// the situation the feature was built to survive. The names are now translated once per command
	// class at capture time (see gClassNames) and only copied here.
	std::map<uint32, std::string> names;

	{
		std::lock_guard<std::mutex> lock(gMutex);
		running = gRecording;
		copy.assign(gTouches.begin(), gTouches.end());
		seenProcess  = gSeenProcess;
		seenSchedule = gSeenSchedule;
		rotated      = gRotated;

		for (std::map<uint32, PMString>::iterator it = gClassNames.begin(); it != gClassNames.end(); ++it)
			names[it->first] = it->second.GetUTF8String();
	}
	// THE BOSS'S NAME BESIDE IT (2026-11-26): most of InDesign's commands have no name of their own on the UI - another plug-in's colour walk read
	// as bare numbers, 0x50b and 0x647, which were kSetSpreadCmdBoss and kZoomToCmdBoss: the page and the zoom changing under the
	// person's eyes. KIDMCPCmdNames' table (the Debug build's dump - a binary search, no object model: safe on this thread) names
	// them; a localised name keeps its place and the boss's follows it.
	for (std::map<uint32, std::string>::iterator it = names.begin(); it != names.end(); ++it)
	{
		const char* const boss = KIDMCPCmdNames::Find(it->first);
		if (boss == nullptr)
			continue;
		if (it->second.empty())
			it->second = boss;
		else if (it->second.find(boss) == std::string::npos)
			it->second += std::string(" (") + boss + ")";
	}
	for (size_t i = 0; i < copy.size(); ++i)
	{
		const uint32 cls = copy[i].fClass.Get();
		if (names.find(cls) == names.end())
		{
			const char* const boss = KIDMCPCmdNames::Find(cls);
			names[cls] = (boss != nullptr) ? std::string(boss) : std::string();
		}
	}

	std::ostringstream o;
	o << "WHAT THE COMMAND PROCESSOR HAS BEEN ASKED TO DO"
	  << (running ? " (still watching)" : " (watch is stopped; these are the records it kept)")
	  << ":\n";

	if (copy.empty())
	{
		o << "  nothing recorded.\n";
		o << (running
				? "  Nothing has gone through the command processor since watching began.\n"
				: "  The watch is not running - start it with verify action=\"watch\" BEFORE the change "
				  "you want to see. It cannot look backwards.\n");
		out = o.str();
		return true;
	}

	// ---- summary one: the objects ------------------------------------------------------------
	// THE ONE THAT ANSWERS "did I touch what I meant". Ordered by how often an object was
	// touched: the busiest is nearly always the thing being worked on, so a STRANGER near the top
	// is what deserves a second look.
	{
		std::map<std::string, std::pair<int, std::set<std::string> > > byObject;
		for (size_t i = 0; i < copy.size(); ++i)
		{
			const std::string label = names[copy[i].fClass.Get()];

			for (size_t k = 0; k < copy[i].fItems.size(); ++k)
			{
				std::ostringstream key;
				key << "u" << std::hex << copy[i].fItems[k].Get();
				byObject[key.str()].first += 1;
				if (!label.empty())
					byObject[key.str()].second.insert(label);
			}
		}

		o << "\nOBJECTS TOUCHED (" << byObject.size() << "):\n";
		if (byObject.empty())
			o << "  none - every command recorded was self-targeting and named no item list.\n";

		std::vector<std::pair<int, std::string> > ranked;
		for (std::map<std::string, std::pair<int, std::set<std::string> > >::const_iterator it = byObject.begin();
			 it != byObject.end(); ++it)
			ranked.push_back(std::make_pair(-it->second.first, it->first));
		std::sort(ranked.begin(), ranked.end());

		for (size_t i = 0; i < ranked.size() && i < 24; ++i)
		{
			const std::string& key = ranked[i].second;
			o << "  " << key << "  " << (-ranked[i].first) << "x  ";
			const std::set<std::string>& itsNames = byObject[key].second;	// not `names` - that is the class table above
			int shown = 0;
			for (std::set<std::string>::const_iterator n = itsNames.begin(); n != itsNames.end() && shown < 4; ++n, ++shown)
				o << (shown ? ", " : "") << *n;
			if (static_cast<int>(itsNames.size()) > shown)
				o << ", +" << (static_cast<int>(itsNames.size()) - shown) << " more";
			o << "\n";
		}
		if (ranked.size() > 24)
			o << "  ... " << (ranked.size() - 24) << " more object(s).\n";
	}

	// ---- summary two: the command classes -----------------------------------------------------
	// THE REVERSE LOOKUP, and the ClassID is the half that matters. The NAME is localised -
	// on this machine it arrives in Japanese - so it is an annotation and never a key. A ClassID can
	// be grepped for in the SDK headers and then used from C++.
	{
		std::map<uint32, std::pair<int, std::string> > byClass;
		std::set<uint32> targeted;
		for (size_t i = 0; i < copy.size(); ++i)
		{
			std::pair<int, std::string>& slot = byClass[copy[i].fClass.Get()];
			slot.first += 1;
			if (slot.second.empty())
				slot.second = names[copy[i].fClass.Get()];
			if (!copy[i].fItems.empty())
				targeted.insert(copy[i].fClass.Get());
		}

		o << "\nCOMMANDS RUN, BY CLASS (" << byClass.size() << " distinct):\n";
		std::vector<std::pair<int, uint32> > ranked;
		for (std::map<uint32, std::pair<int, std::string> >::const_iterator it = byClass.begin();
			 it != byClass.end(); ++it)
			ranked.push_back(std::make_pair(-it->second.first, it->first));
		std::sort(ranked.begin(), ranked.end());

		for (size_t i = 0; i < ranked.size(); ++i)
		{
			const uint32 cls = ranked[i].second;
			o << "  0x" << std::hex << cls << std::dec << "  " << (-ranked[i].first) << "x  "
			  << byClass[cls].second;
			// MARKED, NOT DROPPED, AND THE TEST IS STRUCTURAL RATHER THAN A GUESS AT NAMES.
			// A command that never carries an item list did not change a document object - measured
			// 2026-08-26, kFileListGetNthFileCmdBoss (0x1632d) arrived twenty times in a row while
			// somebody enumerated the recent-files list. Filtering those out by NAME would be a
			// judgement call in a localised string; "carries no target" is a fact.
			if (targeted.find(cls) == targeted.end())
				o << "   (no target - not a document change)";
			o << "\n";
		}
		o << "  [i] The first name is InDesign's own, localised; the boss's name beside it (or alone) is from the Debug build's table - a ClassID "
			 "it does not hold is a command new since InDesign 20 or a plug-in's own: look it up in the SDK's *ID.h (0x232 = kTextPrefix (0x200) "
			 "+ 50 = kUserApplyAttrCmdBoss).\n";
	}

	// ---- the stream ---------------------------------------------------------------------------
	if (maxRows > 0)
	{
		const int32 total = static_cast<int32>(copy.size());
		const int32 shown = (total < maxRows) ? total : maxRows;
		const int32 from  = total - shown;

		o << "\nTHE STREAM, newest last";
		if (from > 0)
			o << " (" << from << " earlier not shown - raise rows)";
		o << " - (between calls) = no tool call was running: the script then running named where one was (ExtendScript, UXP, COM, "
			 "Python - the Scripts panel's or another program's), else a person's action, or InDesign's own:\n";

		for (int32 i = from; i < total; ++i)
		{
			o << "  [" << i << "]"
			  << " 0x" << std::hex << copy[i].fClass.Get() << std::dec
			  << "  " << names[copy[i].fClass.Get()];

			if (!copy[i].fMainThread)
				o << "  (background thread)";
			if (!copy[i].fInCall)
				o << "  (between calls" << (copy[i].fScripts != 0 ? ", " + ScriptsSaid(copy[i].fScripts) + " running" : std::string()) << ")";

			if (copy[i].fItems.empty())
				o << "  -> (no item list)";
			else
			{
				o << "  ->";
				for (size_t k = 0; k < copy[i].fItems.size(); ++k)
					o << " u" << std::hex << copy[i].fItems[k].Get() << std::dec;
			}

			// WHAT IT WAS ASKED TO DO, when that could be read. Only ever set for the handful of
			// commands with a reader above, so its presence is itself informative.
			if (!copy[i].fDetail.empty())
				o << "  [" << copy[i].fDetail << "]";

			o << "\n";
		}
	}

	o << "\ncommands seen: " << seenProcess << " processed, " << seenSchedule << " scheduled";
	if (rotated > 0)
		o << ", " << rotated << " OLD record(s) rotated out (the ring holds " << kMaxTouches
		  << "; the newest are always kept)";
	o << ".\n";

	// A "command sequences crossed" LINE STOOD HERE until 2026-10-12, with three wrong versions in its
	//  history (a constant 1 offered as steps=N; a "measured" zero that was a never-assigned pointer; a
	//  real count never checked against undo steps). It went with the internal call it read - see Touch.
	//  Undo steps are what verify action="history" counts.
	o << "(UIDs, not names: this answer does not use the main thread, so it works while InDesign is stuck.)";

	out = o.str();
	return true;
}


/* Clear
*/
void KIDMCPCmdWatch::Clear()
{
	std::lock_guard<std::mutex> lock(gMutex);
	gBase        += static_cast<int64>(gTouches.size());
	gTouches.clear();
	gByUid.clear();
	gClassNames.clear();
	gClassNameGen.clear();
	gLookAheadSpreads = 0;		// the same window gByUid describes - see their declaration
	gLookAheadWalked  = 0;
	gLookAheadPlaced  = 0;
	gSeenProcess  = 0;
	gSeenSchedule = 0;
	gRotated      = 0;
	gLost         = 0;
}


/* Mark
*/
size_t KIDMCPCmdWatch::Mark()
{
	std::lock_guard<std::mutex> lock(gMutex);
	return static_cast<size_t>(gBase) + gTouches.size();
}


/* Evidence
*/
std::string KIDMCPCmdWatch::CommandNamesSince(size_t sinceMark, size_t maxShown, const IDataBase* of, size_t* elsewhere)
{
	std::lock_guard<std::mutex> lock(gMutex);
	const int64 from = (static_cast<int64>(sinceMark) < gBase) ? gBase : static_cast<int64>(sinceMark);
	std::vector<uint32> order;
	std::map<uint32, int> counts;
	if (elsewhere != nil)
		*elsewhere = 0;
	for (int64 at = from - gBase; at < static_cast<int64>(gTouches.size()); ++at)
	{
		const Touch& touch = gTouches[static_cast<size_t>(at)];
		if (of != nil && touch.fDb != nil && touch.fDb != of)
		{
			if (elsewhere != nil)
				++*elsewhere;
			continue;
		}
		const uint32 cls = touch.fClass.Get();
		if (counts[cls]++ == 0)
			order.push_back(cls);
	}
	std::ostringstream o;
	bool printed = false;
	int unnamed = 0;
	std::string unnamedHex;
	for (size_t i = 0; i < order.size() && i < maxShown; ++i)
	{
		const std::map<uint32, PMString>::const_iterator name = gClassNames.find(order[i]);
		PMString copy = (name != gClassNames.end()) ? name->second : PMString();
		std::string plain = copy.GetUTF8String();
		// (2026-11-26) The boss's name where InDesign gives the command none - (0x846b) x15 read as kFindColorCmdBoss (0x846b) x15 (the
		//  Debug build's table, KIDMCPCmdNames: a binary search, nothing of the object model - safe under the lock).
		if (plain.empty())
		{
			const char* const boss = KIDMCPCmdNames::Find(order[i]);
			if (boss != nullptr)
				plain = boss;
		}
		// (2026-12-20, a tester's: "Modify TOC Style Info (0x11613) x50" in an answer) The class id stands for a command InDesign
		//  names nothing - its one handle; beside a name it is a test's, not a caller's (KIDMCPSay::NotToACaller).
		std::ostringstream hex;
		hex << "(0x" << std::hex << order[i] << std::dec << ")";
		// ONE COUNT FOR THE COMMANDS NAMED NOTHING (2026-12-20, an evaluation: "(0xb674)" stood alone in an answer - an
		//  internal handle no caller can use): their class ids are a test's.
		if (plain.empty())
		{
			unnamed += counts[order[i]];
			unnamedHex += (unnamedHex.empty() ? "" : " ") + hex.str();
			continue;
		}
		o << (printed ? " + " : "") << plain << KIDMCPSay::NotToACaller(" " + hex.str());
		printed = true;
		if (counts[order[i]] > 1)
			o << " x" << counts[order[i]];
	}
	if (unnamed > 0)
	{
		o << (printed ? " + " : "") << unnamed << " command(s) InDesign names nothing" << KIDMCPSay::NotToACaller(" " + unnamedHex);
		printed = true;
	}
	if (order.size() > maxShown)
		o << (printed ? " + " : "") << (order.size() - maxShown) << " more";
	return o.str();
}


void KIDMCPCmdWatch::Evidence(size_t sinceMark, Sighting& out)
{
	out = Sighting();
	out.fRunning = (gInstalled != nil);

	int64 lost = 0;
	bool resetSinceMark = false;
	bool empty = true;

	{
		std::lock_guard<std::mutex> lock(gMutex);

		const int64 mark = static_cast<int64>(sinceMark);
		int64 from = mark;

		if (mark < gBase)
		{
			// The record was reset after that mark: everything still held arrived afterwards.
			resetSinceMark = true;
			from = gBase;
		}

		const int64 end = gBase + static_cast<int64>(gTouches.size());
		out.fCommands = (from >= end) ? 0 : static_cast<int>(end - from);
		empty         = gTouches.empty();

		// BUILT FROM THE INDEX, NOT FROM THE STREAM - which is the whole point of the change.
		// Walking the stream could only ever see the sixteen objects each command was printed with;
		// this sees every object every command named.
		for (std::map<uint32, UidRecord>::const_iterator it = gByUid.begin(); it != gByUid.end(); ++it)
		{
			if (it->second.fLastAny < from)
				continue;			// touched, but not during this window

			std::ostringstream key;
			key << "u" << std::hex << it->first;

			// ORDERED BY ClassID, NOT BY WHEN THEY ARRIVED - so that two objects touched by the
			// same set of commands produce the SAME string and group together.
			// An earlier version kept arrival order on the theory that "the first one is usually
			// the cause". Measured 2026-08-26, moving 25 frames: the first was
			// kXPItemXPChangedCmdBoss (0x10828), a notification, and the cause was 0x2c26 behind
			// it - so the theory was wrong AND the varying order split one group of 104 objects
			// into 84 + 20, implying a difference that did not exist.
			// WITH HOW MANY TIMES, inside one call's window (UidMark::fCount, 2026-10-13): "by Replace Text (0x230) x18".
			//  A window that spans calls (task_diff's) says no count: a mark counts the call it was last named in.
			const bool perCall = (from >= gCallStart);
			std::vector<std::pair<uint32, int32> > classes;
			for (size_t m = 0; m < it->second.fMarks.size(); ++m)
			{
				const UidMark& mark = it->second.fMarks[m];
				if (mark.fLast >= from)
					classes.push_back(std::make_pair(mark.fClass.Get(),
													 (perCall && mark.fCountGen == gCallGeneration) ? mark.fCount : 0));
			}
			std::sort(classes.begin(), classes.end());

			std::ostringstream label;
			int shown = 0;
			for (size_t m = 0; m < classes.size(); ++m)
			{
				const uint32 cls = classes[m].first;

				if (shown)
					label << " + ";

				// SOME COMMANDS HAVE NO NAME AT ALL, and a blank one reads as a rendering fault
				// rather than as a fact. Measured 2026-08-26: deleting one text frame fired 0xf03
				// and 0x13f, both nameless. The ClassID is the usable half anyway - it can be
				// grepped for - so an unnamed command prints as just that.
				const std::map<uint32, PMString>::const_iterator name = gClassNames.find(cls);
				if (name != gClassNames.end())
				{
					PMString copy(name->second);
					const std::string plain = copy.GetUTF8String();
					if (!plain.empty())
						label << plain << (cls == kWrittenPseudoClass ? "" : " ");
				}

				if (cls != kWrittenPseudoClass)		// no InDesign class to grep for (NoteWritten)
					label << "(0x" << std::hex << cls << std::dec << ")";
				if (classes[m].second > 1)
					label << " x" << classes[m].second;
				++shown;
			}

			// THE OBJECT IS IN, EVEN WHEN THE NAME IS NOT. Reached when more command classes
			// touched this object than are kept per object: the answer to "was it touched" is still
			// yes, and saying so is what keeps a ceiling in here from being reported as a finding
			// about the document.
			if (shown == 0)
				label << "(touched during this window; which command named it was not kept)";

			// A LOOK-AHEAD RECORD NO COMMAND EVER NAMED IS NOT A TOUCHED OBJECT, and calling it
			// one would be the single thing this watcher must never do: claim a change it did not
			// see. The look-ahead stands in FRONT of a layer deletion and never learns the outcome,
			// so a deletion that is cancelled or fails leaves records here for objects still sitting
			// on the page. Their PLACE is kept below - "it was on page 9" stayed true either way,
			// and the only consumer of a place is the line that names what was DELETED, which
			// cannot fire for an object that survived.
			// ORDINARILY THIS DOES NOT FIRE AT ALL: the per-item commands arrive in the same call
			// and fill fMarks, after which the object is reported exactly like any other.
			if (!(it->second.fSeenAhead && it->second.fMarks.empty()))
			{
				out.fByObject[key.str()] = label.str();

				// AND WHOSE OBJECT IT WAS (2026-10-12): the databases that named this UID inside the window.
				//  Empty when they were not kept (UidRecord::fDbOverflow) - a reader takes that as any.
				std::vector<IDataBase*>& dbs = out.fDbsOf[key.str()];
				if (!it->second.fDbOverflow)
				{
					for (int s = 0; s < 2; ++s)
						if (it->second.fDbSeen[s] != nil && it->second.fDbLast[s] >= from)
							dbs.push_back(it->second.fDbSeen[s]);
					for (size_t m = 0; m < it->second.fDbMore.size(); ++m)
						if (it->second.fDbMore[m].second >= from)
							dbs.push_back(it->second.fDbMore[m].first);
				}
			}

			// ONLY WHAT WAS PLACED. An object on no page is absent from this map rather than
			// present with a zero, so that a consumer cannot read "0" as a page.
			if (it->second.fPageAtSight != kInvalidUID)
			{
				out.fPlacedWhenSeen[key.str()] =
					Sighting::Placed(it->second.fPageAtSight.Get(), it->second.fDbAtSight,
									 it->second.fClassAtSight.Get(), it->second.fShapeAtSight,
									 it->second.fLabelAtSight);
				out.fPlacedWhenSeen[key.str()].fParent =
					(it->second.fParentAtSight != kInvalidUID) ? it->second.fParentAtSight.Get() : 0;
			}
			else if (it->second.fPlaceRefused)
			{
				// COUNTED BY CLASS, NOT LISTED BY OBJECT. Eight per-spread objects of one class
				// is one fact; eight lines is a wall. The class is what a reader acts on.
				++out.fNotPlacedByClass[it->second.fClassAtSight.Get()];
			}
			else if (!it->second.fShapeAtSight.empty())
			{
				// A DEFINITION, NAMED AT SIGHT (Sight, 2026-10-13) - apart from the places, whose readers take every
				//  entry for a page.
				out.fNamedWhenSeen[key.str()] =
					Sighting::Placed(0, it->second.fDbAtSight, it->second.fClassAtSight.Get(),
									 it->second.fShapeAtSight, it->second.fLabelAtSight);
			}
		}

		// THE WHOLE RECORDING, NOT THE WINDOW - said here rather than left to be discovered,
		// because every other number in this answer is windowed. A look-ahead happens once per
		// layer deletion and there is nowhere per-record to hang it; the header says so too.
		out.fLookedAheadSpreads = gLookAheadSpreads;
		out.fLookedAheadWalked  = gLookAheadWalked;
		out.fLookedAheadPlaced  = gLookAheadPlaced;

		lost = gLost;
	}

	// COMPLETENESS IS A CLAIM ABOUT THIS WINDOW, and the two ceilings that used to be counted
	// against it are gone from here for the same reason: neither of them can lose anything the
	// window needs.
	//
	//   the printed-list cap  - shortens a line. gByUid still holds every object named.
	//   the ring              - loses OLD records only. A window that BEGINS in the lost part is
	//                           caught by resetSinceMark, which is about that window rather than
	//                           about the buffer.
	//
	// Each of those was once counted here, and each had the same wrong shape: one big operation
	// tripped it and the alarm stayed off for the rest of the session. What is left counts only
	// things that genuinely cost an ANSWER - gLost, where an object was named and not remembered.
	std::ostringstream limit;

	// "NOT RUNNING NOW" DISQUALIFIES THE RECORD EVEN WHEN THE RECORD IS NOT EMPTY. Stop() keeps
	// what it collected on purpose, so a stopped watch can hand back a perfectly good account of a
	// period that ENDED BEFORE the change being examined. The consumer's dangerous sentence -
	// "this changed and no command touched it" - is only safe while the watcher was still looking
	// at the moment the question is about, and the only cheap proof of that is that it still is.
	if (!out.fRunning)
		limit << (empty
					  ? "the watch was not running, so nothing was recorded"
					  : "the watch is not running now, so these records may end before the change");
	if (lost > 0)
		limit << (limit.tellp() > 0 ? "; " : "")
			  << lost << " object-to-command pairings were named but not remembered (ceilings hit)";
	if (resetSinceMark)
		limit << (limit.tellp() > 0 ? "; " : "")
			  << "the record was restarted after this window opened, so anything between the two "
				 "is gone";

	out.fLimit    = limit.str();
	out.fComplete = out.fLimit.empty();
}


/* KeepOnly
*/
size_t KIDMCPCmdWatch::KeepOnly(Sighting& seen, IDataBase* db, size_t* inApplication)
{
	if (inApplication != nil)
		*inApplication = 0;
	if (db == nil)
		return 0;

	// The application's defaults live in the session workspace's database (compared, never followed).
	IDataBase* applicationDb = nil;
	if (inApplication != nil && GetExecutionContextSession() != nil)
	{
		InterfacePtr<IWorkspace> workspace(GetExecutionContextSession()->QueryWorkspace());
		applicationDb = (workspace != nil) ? ::GetDataBase(workspace) : nil;
	}

	size_t left = 0;
	for (std::map<std::string, std::string>::iterator it = seen.fByObject.begin(); it != seen.fByObject.end(); )
	{
		const std::map<std::string, std::vector<IDataBase*> >::iterator dbs = seen.fDbsOf.find(it->first);
		const bool notKept = (dbs == seen.fDbsOf.end() || dbs->second.empty());
		if (notKept || std::find(dbs->second.begin(), dbs->second.end(), db) != dbs->second.end())
		{
			++it;
			continue;
		}
		if (applicationDb != nil && std::count(dbs->second.begin(), dbs->second.end(), applicationDb) ==
										static_cast<std::ptrdiff_t>(dbs->second.size()))
			++*inApplication;
		seen.fDbsOf.erase(dbs);
		it = seen.fByObject.erase(it);
		++left;
	}

	// A place belongs to the database it was taken in; a page UID read in another one is another page.
	for (std::map<std::string, Sighting::Placed>::iterator p = seen.fPlacedWhenSeen.begin();
		 p != seen.fPlacedWhenSeen.end(); )
	{
		if (p->second.fDb != nil && p->second.fDb != db)
			p = seen.fPlacedWhenSeen.erase(p);
		else
			++p;
	}
	// And a definition's name, by the same rule (fNamedWhenSeen, 2026-10-13).
	for (std::map<std::string, Sighting::Placed>::iterator n = seen.fNamedWhenSeen.begin();
		 n != seen.fNamedWhenSeen.end(); )
	{
		if (n->second.fDb != nil && n->second.fDb != db)
			n = seen.fNamedWhenSeen.erase(n);
		else
			++n;
	}
	return left;
}


/* Shutdown
*/
UIDRef KIDMCPCmdWatch::RefOfLabelled(IScript* script)
{
	const UIDRef ref = ::GetUIDRef(script);
	if (ref.GetDataBase() != nil && ref.GetUID() != kInvalidUID)
		return ref;
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptManager> manager(utils.Exists() ? utils->QueryScriptManager(kJavaScriptMgrBoss) : nil);
	InterfacePtr<IScriptEngine> engine((manager != nil) ? manager->QueryDefaultEngine() : nil);
	if (script == nil || engine == nil)
		return ref;
	const EngineContext context = engine->GetRequestContext();
	const ScriptObject object = script->GetScriptObject(context);
	int32 id = 0;
	IDataBase* const db = script->GetDataBase(context);
	if (db != nil && object.specifierForm == kFormUniqueID && object.specifierData.GetInt32(&id) == kSuccess && db->GetClass(UID(static_cast<uint32>(id))) != kInvalidClass)
		return UIDRef(db, UID(static_cast<uint32>(id)));
	return ref;
}


void KIDMCPCmdWatch::OwnNewDocument(IDataBase* db)
{
	if (db == nil)
		return;
	std::lock_guard<std::mutex> lock(gMutex);
	gOwnNewDocs.insert(db);
}


void KIDMCPCmdWatch::ViewMovesSince(bool mainThread, std::string& io)
{
	std::vector<ViewMove> moves;
	std::set<IDataBase*> ownNew;
	size_t lost = 0;
	{
		std::lock_guard<std::mutex> lock(gMutex);
		moves.swap(gViewMoves);
		lost = gViewMovesLost;
		gViewMovesLost = 0;
		ownNew.swap(gOwnNewDocs);
	}
	// A new document's first view, the call's own (OwnNewDocument).
	if (!ownNew.empty())
		moves.erase(std::remove_if(moves.begin(), moves.end(),
								   [&](const ViewMove& m) { return m.fInCall && ownNew.count(m.fDB) > 0; }),
					moves.end());
	if (moves.empty() && lost == 0)
		return;
	// The documents open now - a move's spread is followed only into one of them (a database kept by the move can be gone).
	std::set<IDataBase*> open;
	if (mainThread)
	{
		InterfacePtr<IApplication> app(GetExecutionContextSession() != nil ? GetExecutionContextSession()->QueryApplication() : nil);
		InterfacePtr<IDocumentList> docs((app != nil) ? app->QueryDocumentList() : nil);
		const int32 n = (docs != nil) ? docs->GetDocCount() : 0;
		for (int32 i = 0; i < n; ++i)
			if (IDocument* const doc = docs->GetNthDoc(i))
				open.insert(::GetDataBase(doc));
	}
	int spreads = 0, zooms = 0, inCall = 0, byScript = 0;
	uint8 scripts = 0;
	std::ostringstream pages;
	for (size_t i = 0; i < moves.size(); ++i)
	{
		const ViewMove& m = moves[i];
		if (m.fInCall)
			++inCall;
		else if (m.fScripts != 0)
		{
			++byScript;
			scripts |= m.fScripts;
		}
		if (m.fClass != static_cast<uint32>(kSetSpreadCmdBoss))
		{
			++zooms;
			continue;
		}
		std::ostringstream where;
		where << "u" << std::hex << m.fTarget.Get() << std::dec;
		if (mainThread && m.fDB != nil && open.count(m.fDB) > 0 && m.fTarget != kInvalidUID && m.fDB->IsValidUID(m.fTarget))
		{
			InterfacePtr<ISpread> spread(m.fDB, m.fTarget, UseDefaultIID());
			InterfacePtr<IPageList> pageList(m.fDB, m.fDB->GetRootUID(), UseDefaultIID());
			if (spread != nil && pageList != nil && spread->GetNumPages() > 0)
			{
				PMString name;
				pageList->GetPageString(spread->GetNthPageUID(0), &name, kFalse);
				where.str("");
				where << "p." << name.GetUTF8String().c_str();
			}
		}
		pages << ((spreads > 0) ? ", " : "") << where.str();
		++spreads;
	}
	// WHAT THE COMMAND PROCESSOR WAS ASKED, and the words say so: an interceptor of another plug-in's may stop a move after this one
	//  has heard of it, and a scroll within a page is no command at all.
	const int all = spreads + zooms;
	std::ostringstream o;
	// (2026-12-20, the audit of the answers: 430 characters - how it was counted is in the run tools' descriptions.)
	o << "\n\n[!] THE LAYOUT VIEW WAS ASKED TO MOVE SINCE YOUR LAST CALL (a person saw it):";
	if (spreads > 0)
		o << " the page shown " << spreads << " time(s) (kSetSpreadCmdBoss - to " << pages.str() << ")";
	if (zooms > 0)
		o << ((spreads > 0) ? ";" : "") << " zoomed or brought to a point " << zooms << " time(s) (kZoomToCmdBoss)";
	if (lost > 0)
		o << " (" << lost << " more not kept)";
	o << ". " << inCall << " of " << all << " during a call of yours, " << (all - inCall) << " between calls";
	if (byScript > 0)
		o << " - " << byScript << " while a script ran (" << ScriptsSaid(scripts) << ": the Scripts panel's or another program's), "
		  << (all - inCall - byScript) << " with none (a person's action, or InDesign's own)";
	else if (all - inCall > 0)
		o << " (no script running: a person's action, or InDesign's own)";
	o << ".";
	io += o.str();
}

void KIDMCPCmdWatch::Shutdown()
{
	std::string ignored;
	Stop(ignored);
	Uninstall();		// the only caller - see Uninstall

	std::lock_guard<std::mutex> lock(gMutex);
	gBase += static_cast<int64>(gTouches.size());	// keep gBase + size monotonic; see gBase
	gTouches.clear();
	gByUid.clear();
	gClassNames.clear();
	gClassNameGen.clear();
	gLookAheadSpreads = 0;		// the same window gByUid describes - see their declaration
	gLookAheadWalked  = 0;
	gLookAheadPlaced  = 0;
	gTouchedByUs.clear();
	gGeneration.clear();
	gOwnWorkDepth = 0;
}


/* IsRunning
*/
bool KIDMCPCmdWatch::IsRunning()
{
	// "RECORDING", NOT "INSTALLED" - the header says why the difference is load-bearing.
	std::lock_guard<std::mutex> lock(gMutex);
	return gRecording;
}


/* BeginOwnWork
*/
void KIDMCPCmdWatch::BeginOwnWork()
{
	std::lock_guard<std::mutex> lock(gMutex);
	++gOwnWorkDepth;
}


/* EndOwnWork
*/
void KIDMCPCmdWatch::EndOwnWork()
{
	std::lock_guard<std::mutex> lock(gMutex);

	// AN EXTRA End IS IGNORED, NOT ALLOWED TO GO NEGATIVE. A negative depth would hide our own
	// work once it climbed back to zero from the wrong side, and the symptom of that is silence -
	// "the script changed no other document" said about one that did.
	if (gOwnWorkDepth > 0)
		--gOwnWorkDepth;
}


// (InOwnWork, SuspendOwnWork, ResumeOwnWork and WasTouchedByOthers stood here until 2026-10-12 - the
//  A/B pair's half of this file, with no caller since that pair went on 2026-09-02.)


/* ClearTouched
*/
void KIDMCPCmdWatch::ClearTouched(IDataBase* db)
{
	if (db == nil)
		return;

	// The close signal is the caller that matters here: a database that has gone away must leave NO
	// address behind, or a document opened later can land on the freed address and be reported as
	// touched.
	std::lock_guard<std::mutex> lock(gMutex);
	gTouchedByUs.erase(db);
	gGeneration.erase(db);		// the generation's address is no less reusable
}


/* Generation
*/
KIDMCPCmdWatch::Quiet::Quiet()
{
	std::lock_guard<std::mutex> lock(gMutex);
	++gQuiet;
}


KIDMCPCmdWatch::Quiet::~Quiet()
{
	try
	{
		std::lock_guard<std::mutex> lock(gMutex);
		if (gQuiet > 0)
			--gQuiet;
	}
	catch (...)
	{
		// A destructor: nothing may leave it.
	}
}


uint64 KIDMCPCmdWatch::Generation(IDataBase* db)
{
	std::lock_guard<std::mutex> lock(gMutex);
	const std::map<IDataBase*, uint64>::const_iterator g = gGeneration.find(db);
	return (g != gGeneration.end()) ? g->second : 0;
}


uint64 KIDMCPCmdWatch::ApplicationGeneration()
{
	// The application's defaults live in the session workspace's database - KeepOnly's applicationDb.
	if (GetExecutionContextSession() == nil)
		return 0;
	InterfacePtr<IWorkspace> workspace(GetExecutionContextSession()->QueryWorkspace());
	IDataBase* const applicationDb = (workspace != nil) ? ::GetDataBase(workspace) : nil;
	return (applicationDb != nil) ? Generation(applicationDb) : 0;
}


long long KIDMCPCmdWatch::OwnTimeUs(long long& commands)
{
	commands = gOwnCommands;
	return gOwnUs;
}


void KIDMCPCmdWatch::ResetOwnTime()
{
	gOwnUs = 0;
	gOwnCommands = 0;
}


/* OwnTouchedDatabases
*/
void KIDMCPCmdWatch::OwnTouchedDatabases(std::vector<IDataBase*>& out)
{
	out.clear();

	std::lock_guard<std::mutex> lock(gMutex);
	out.assign(gTouchedByUs.begin(), gTouchedByUs.end());
}


/* ClearOwnTouched
*/
void KIDMCPCmdWatch::ClearOwnTouched()
{
	std::lock_guard<std::mutex> lock(gMutex);
	gTouchedByUs.clear();
}

// (TouchedDatabases - the others' set, listed - stood here until 2026-10-12; see above.)


/* AnyScriptRunning
*/
bool KIDMCPCmdWatch::AnyScriptRunning()
{
	return RunningScripts() != 0;
}

// End, KIDMCPCmdWatch.cpp.
