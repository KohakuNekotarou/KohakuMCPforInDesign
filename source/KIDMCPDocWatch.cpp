//========================================================================================
//
//  KIDMCPDocWatch.cpp
//
//  The responder pair (provider + responder) and the record they fill. See KIDMCPDocWatch.h
//  for why this exists at all - the short version is that a document coming into being is not
//  reported as a command, so the command watcher is structurally blind to it.
//
//  The scripts-only edition (KIDMCP_SCRIPTS_ONLY) compiles the responder pair alone, for what its script functions are
//  told by it: a document coming (kesAfterCommand's and kesAfterTextChange's observers attach), a document closing (they,
//  the command watch, the document index, kesUseCount and a recording let go of it) and a script's start and end (a
//  recording ends with the script that began it). The record, and everything that reads it, is the MCP edition's: of
//  it the scripts-only edition keeps one count - a document's coming, going and saving - for a Python step (Mark and
//  DocumentsChangedSince, KIDMCPDomRequest's step: a step a document came, went or was saved in is not taken back).
//
//========================================================================================

#include "VCPlugInHeaders.h"

// ----- Interfaces -----
#include "IActiveContext.h"				// GetContextDocument - the ACTIVE document, not the first in the list
#include "IApplication.h"
#include "IDataBase.h"					// IsModified - the "*" on the active document's tab, for ping
#include "IDocument.h"
#include "IDocumentList.h"
#include "IDocumentSignalData.h"		// the document six
#include "IBook.h"						// IsModified / GetBookFileSpec - a book's records of its chapters (2026-12-21)
#include "IBookContent.h"				// GetModTime - the record a chapter's close writes into its open book
#include "IBookContentMgr.h"			// FindContentByName - the chapter of a book a closing document is
#include "IBookManager.h"				// the open books
#include "IDTime.h"
#include "IExportProviderSignalData.h"	// the export three: document, file AND format
#include "ISession.h"
#include "IURIUtils.h"					// URIToIDFile - the export's file, from the URI the signal carries
#include "isignalmgr.h"					// lower case, as the SDK ships it

// ----- Implementation -----
#include "CResponder.h"
#include "CServiceProvider.h"
#include "CreateObject.h"
#include "IDThreadingPrimitives.h"		// IsMainThreadDomain - a document's own signals are taken on the main thread only
#include "FileUtils.h"					// SysFileToPMString - the safe direction; never the reverse
#include "K2Vector.h"
#include "UIDRef.h"
#include "Utils.h"

// ----- Signal IDs -----
#include "DocFrameworkID.h"				// kBefore/After/FailedExportSignalResponderService
#include "DocumentID.h"					// the document six
#include "ScriptingID.h"				// kBefore/AfterRunScriptSignalResponderService

#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "KIDMCPID.h"
#include "KIDMCPSay.h"
#include "KIDMCPDocWatch.h"
#include "KIDMCPImageExport.h"			// DocumentClosing - a recording of the document that closes
#include "IKIDMCPWindowQuery.h"	// DocumentHasWindow - a document open with NO window, named on ping (the UI half; nil without it)
#include "KIDMCPCmdWatch.h"				// ClearTouched - see the close case below for why it is called from here
#include "KIDMCPMarkStore.h"	// ForgetDocument - a closing database's address may be reused; the marks must not follow it
#include "IKIDMCPPencilUndo.h"	// NoteSaved / DetachFromDocument - the Blue Pencil's save point and its follow-up
#include "KIDMCPDirtyWatch.h"	// NoticeDocumentClosing - and the dirty watch detaches while it still can
#include "KIDMCPJobUndo.h"		// Forget - the job since the task start goes with its document (2026-11-05)
#include "KIDMCPCallValues.h"
#include "KIDMCPValuesTool.h"	// Forget - a call's "before" values go with their document (2026-10-13)
#include "KIDMCPIndex.h"		// Forget - a document's index goes with it (2026-11-17)
#include "KIDMCPTextFoci.h"		// ForgetDocument - text_focus's marks go with their document (2026-10-28)
#include "KIDMCPTrial.h"		// NoteClosing - a trial's step is ended, not aborted, once a document closes in it (2026-10-28)
#include "KIDMCPScriptStop.h"	// ScriptBegins / ScriptEnds - the window a person stops a runaway script with (2026-11-05)
#include "KIDMCPTextEvents.h"	// Attach / Forget - kesAfterTextChange's observer on each document (2026-11-03)
#include "KIDMCPClickEvents.h"		// Forget - the click events' clicks on a closing document (2026-12-11)
#include "KIDMCPCommandEvents.h"	// Attach / Forget - kesAfterCommand's observer on each document (2026-11-09)
#include "KIDMCPStyleUse.h"		// Forget - kesUseCount's reading goes with its document (2026-11-07)
#include "KIDMCPMenuBar.h"		// ToolCallRunning - a document that came while a call ran (2026-11-03); ToolCallsRunningNow - which (2026-11-30)
#include "KIDMCPCrashMark.h"		// InFlightToolNow - whether it came inside a call's own work on the main thread (2026-11-30)
#include "KIDMCPSendInput.h"		// InputAges - whose input came last before it (2026-11-30)
#include <chrono>

#include "IDocumentLog.h"		// ping's provenance notes - what happened to a document this run (2026-10-28)
#include "KIDMCPPdfRead.h"		// PageCount - an exported PDF's pages, read from the file (2026-11-24)
#include "KIDMCPViewHold.h"		// a PDF a call of the door's exports is not opened afterwards (2026-12-18)
#include <windows.h>			// GetProcessTimes - "this run" begins when this process did

namespace
{
// The scripts-only edition's one count (the file's note): a document made, opened, closed or saved - on the main thread,
//  where Respond takes a document's signals.
std::atomic<size_t> gDocumentChanges(0);

/** The document a document-signal is about, or an empty string when it cannot be had.

	INVALID FOR FOUR OF THEM. docwatch's own comment names them: BeforeNewDoc, BeforeOpenDoc,
	AfterSaveACopy and AfterCloseDoc - by then the document is gone. That is why the close name
	is taken one signal earlier and parked in gClosing.
*/
std::string DocNameFrom(ISignalMgr* signalMgr)
{
	InterfacePtr<IDocumentSignalData> data(signalMgr, UseDefaultIID());
	if (data == nil)
		return std::string();

	const UIDRef ref = data->GetDocument();
	if (ref.GetDataBase() == nil || ref.GetUID() == kInvalidUID)
		return std::string();

	InterfacePtr<IDocument> doc(ref, UseDefaultIID());
	if (doc == nil)
		return std::string();

	PMString name;
	doc->GetName(name);
	name.SetTranslatable(kFalse);		// Utf8Of's reason: the name is data, not a key of the string table
	return std::string(name.GetUTF8String());
}

/** The database a document-signal is about, or nil.

	SAME VALIDITY RULES AS DocNameFrom - useless for the four signals listed above it, and taken
	one signal early for the same reason.
*/
IDataBase* DataBaseFrom(ISignalMgr* signalMgr)
{
	InterfacePtr<IDocumentSignalData> data(signalMgr, UseDefaultIID());
	if (data == nil)
		return nil;

	return data->GetDocument().GetDataBase();
}




} // anonymous namespace


// ***** THE RESPONDER *****
//
// CREATE_PMINTERFACE MUST BE AT FILE SCOPE. Putting it inside the anonymous namespace above
// gives the generated factory internal linkage, the NoStrip file cannot see it, and the build
// fails at link with LNK2019 while COMPILING CLEANLY. This plug-in has already paid for that
// lesson once.

/** Records document, export and script signals. It only records - see rule 2 in the header. */
class KIDMCPDocWatchResponder : public CResponder
{
	public:
		KIDMCPDocWatchResponder(IPMUnknown* boss) : CResponder(boss) {}
		virtual void Respond(ISignalMgr* signalMgr);
};

CREATE_PMINTERFACE(KIDMCPDocWatchResponder, kKIDMCPDocWatchResponderImpl)

void KIDMCPDocWatchResponder::Respond(ISignalMgr* signalMgr)
{
	// RULE 1: NOTHING LEAVES HERE. An exception thrown out of a responder travels up through
	// InDesign's signal dispatch, which is not a place that expects one.
	try
	{
		if (signalMgr == nil)
			return;

		// A DOCUMENT'S OWN SIGNALS ON THE MAIN THREAD ONLY (2026-10-11 - the open proposal of 2026-10-01, met again
		//  by read_extendscript). This is a model plug-in's responder, so a background task's thread calls it too - an
		//  export opens and closes ITS OWN COPY of the document there - and two things went wrong: the record said
		//  "closed <the document>" about the copy while the person's document stayed open (another plug-in's model/UI split),
		//  and the close case below ran this
		//  plug-in's main-thread bookkeeping (the command watch's flags, the marks' ledger, the Blue Pencil) from that
		//  thread. The export and script signals are still taken from any thread: an export reports its end from
		//  where it ran, and Push takes the lock.
		const ServiceID id = signalMgr->GetServiceID();
		const bool documentSignal = id == kAfterNewDocSignalResponderService || id == kAfterOpenDocSignalResponderService
			|| id == kBeforeCloseDocSignalResponderService || id == kAfterCloseDocSignalResponderService
			|| id == kBeforeSaveDocSignalResponderService
			|| id == kAfterSaveDocSignalResponderService || id == kAfterSaveAsDocSignalResponderService;
		if (documentSignal && !IDThreading::IsMainThreadDomain())
		{
			// ...but a copy's database still leaves the command watch's set as it closes: a background command during our
			//  own work can have put it there, and an address left behind can be handed to a document opened later and
			//  read as touched. ClearTouched takes the watch's own lock - the one part of
			//  the close case below that is safe off the main thread, and the only one a background copy has anything in.
			if (id == kBeforeCloseDocSignalResponderService)
				KIDMCPCmdWatch::ClearTouched(DataBaseFrom(signalMgr));
			return;
		}

		switch (id.Get())
		{
			case kAfterNewDocSignalResponderService:
				++gDocumentChanges;
				KIDMCPTextEvents::Attach(DataBaseFrom(signalMgr));		// kesAfterTextChange (2026-11-03)
				KIDMCPCommandEvents::Attach(DataBaseFrom(signalMgr));	// kesAfterCommand (2026-11-09)
				break;

			case kAfterOpenDocSignalResponderService:
				++gDocumentChanges;
				KIDMCPTextEvents::Attach(DataBaseFrom(signalMgr));
				KIDMCPCommandEvents::Attach(DataBaseFrom(signalMgr));
				break;

			case kBeforeCloseDocSignalResponderService:
			{
				// THE NAME HAS TO BE TAKEN HERE. After the close it cannot be had at all.
				const std::string name = DocNameFrom(signalMgr);

				// AND SO DOES THE COMMAND WATCH'S ENTRY - SAME DEADLINE, WORSE CONSEQUENCE. A
				// database our own work touched leaves its ADDRESS in KIDMCPCmdWatch's set, and a freed
				// address gets reused: the next document opened can land on it and be reported as
				// touched by a call that never went near it (which is
				// the same hazard one layer down). (This named the staleness guard's "somebody else
				// edited this" until 2026-10-12, when that guard went.)
				// WHY FROM HERE, AND NOT FROM A RESPONDER OF ITS OWN: this plug-in already has a
				// responder standing at this exact signal. A second one would cost a boss, four
				// IDs and a resource entry to be told the same thing at the same moment.
				IDataBase* const closing = DataBaseFrom(signalMgr);
				KIDMCPCmdWatch::ClearTouched(closing);
				KIDMCPImageExport::DocumentClosing(closing);		// a recording of this document stops here (kesRecordWebP)
				// And its document index (2026-11-17, KIDMCPIndex): the same address - a document opened later must not be
				// answered from this one's tables.
				KIDMCPIndex::Forget(closing);
				// And text_focus's marks on it (2026-10-28, KIDMCPTextFoci): let go while the document still stands - a focus
				//  is removed from its story's manager and released, which needs the story there.
				KIDMCPTextFoci::ForgetDocument(closing);
				// And a trial's open step (2026-10-28, KIDMCPTrial): a document closing inside it means the step is ended, not
				//  aborted - told here, because an address compared afterwards cannot tell (a revert reopens at once).
				KIDMCPTrial::NoteClosing(name);
				// And kesAfterTextChange's observer and counters (2026-11-03, KIDMCPTextEvents): detached while the document
				//  stands, and the address let go - a listener running now is told nothing more of this document.
				KIDMCPTextEvents::Forget(closing);
				// And kesAfterCommand's observer and what waits to be told (2026-11-09, KIDMCPCommandEvents) - the same way.
				KIDMCPCommandEvents::Forget(closing);
				// And the click events' clicks on it (2026-12-11, KIDMCPClickEvents).
				KIDMCPClickEvents::Forget(closing);
				// And kesUseCount's reading of its text (2026-11-07, KIDMCPStyleUse): the address may be the next document's.
				KIDMCPStyleUse::Forget(closing);
				++gDocumentChanges;
				break;
			}

			case kAfterSaveDocSignalResponderService:
			case kAfterSaveAsDocSignalResponderService:
				++gDocumentChanges;
				break;

			case kBeforeRunScriptSignalResponderService:
				KIDMCPImageExport::ScriptBegins();		// a recording ends with the script that began it (2026-11-13)
				break;

			case kAfterRunScriptSignalResponderService:
				KIDMCPImageExport::ScriptEnds();
				break;

			default:
				break;
		}
	}
	catch (...)
	{
		// Deliberately silent. A watcher that reports its own failure into a signal dispatch
		// would be a second failure on top of the first.
	}
}


// ***** THE SERVICE PROVIDER *****

/** Names the eleven signals the responder above answers. */
class KIDMCPDocWatchServiceProvider : public CServiceProvider
{
	public:
		KIDMCPDocWatchServiceProvider(IPMUnknown* boss);

		virtual void		GetName(PMString* pName);
		virtual ServiceID	GetServiceID();
		virtual bool16		IsDefaultServiceProvider();
		virtual InstancePerX GetInstantiationPolicy();
		virtual bool16		HasMultipleIDs() const;
		virtual void		GetServiceIDs(K2Vector<ServiceID>& serviceIDs);

	private:
		K2Vector<ServiceID>	fIDs;
};

CREATE_PMINTERFACE(KIDMCPDocWatchServiceProvider, kKIDMCPDocWatchServiceProviderImpl)

KIDMCPDocWatchServiceProvider::KIDMCPDocWatchServiceProvider(IPMUnknown* boss)
	: CServiceProvider(boss)
{
	fIDs.clear();

	// The session's shape.
	fIDs.push_back(kAfterNewDocSignalResponderService);
	fIDs.push_back(kAfterOpenDocSignalResponderService);
	fIDs.push_back(kBeforeCloseDocSignalResponderService);	// the name, and what goes with the document (the close case)
	fIDs.push_back(kAfterSaveDocSignalResponderService);		// the record's - and the scripts-only edition's count
	fIDs.push_back(kAfterSaveAsDocSignalResponderService);

	// Script boundaries - a script run's start and end, in the call's timeline. (They were noted as "where undo history is
	//  discarded" until 2026-11-06: what trimmed the histories between scripts was InDesign's low-memory purge, found on
	//  2026-10-17 - KIDMCPPurgeWatch counts it - not the script boundary.)
	fIDs.push_back(kBeforeRunScriptSignalResponderService);
	fIDs.push_back(kAfterRunScriptSignalResponderService);
}

void KIDMCPDocWatchServiceProvider::GetName(PMString* pName)
{
	pName->SetKey("KIDMCP Document Watch Responder Service");
}

ServiceID KIDMCPDocWatchServiceProvider::GetServiceID()
{
	// Never called while HasMultipleIDs returns kTrue, but it is pure virtual and must answer.
	return fIDs[0];
}

bool16 KIDMCPDocWatchServiceProvider::IsDefaultServiceProvider()
{
	return kFalse;
}

IK2ServiceProvider::InstancePerX KIDMCPDocWatchServiceProvider::GetInstantiationPolicy()
{
	return IK2ServiceProvider::kInstancePerSession;
}

bool16 KIDMCPDocWatchServiceProvider::HasMultipleIDs() const
{
	return kTrue;
}

void KIDMCPDocWatchServiceProvider::GetServiceIDs(K2Vector<ServiceID>& serviceIDs)
{
	serviceIDs = fIDs;
}


namespace KIDMCPDocWatch
{

size_t Mark()
{
	return gDocumentChanges.load();
}

bool DocumentsChangedSince(size_t sinceMark)
{
	return gDocumentChanges.load() != sinceMark;
}

} // namespace KIDMCPDocWatch

