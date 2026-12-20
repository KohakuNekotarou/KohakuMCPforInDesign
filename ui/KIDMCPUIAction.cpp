//========================================================================================
//
//  KIDMCPUIAction.cpp - menu actions, in the half that is allowed to touch them.
//
//  THIS FILE LIVED IN THE MODEL HALF UNTIL 2026-08-29, AND MOVING IT IS THE FIX FOR A CRASH,
//  not a tidy-up. IActionManager::UpdateActionStates runs the IActionComponent of whichever
//  plug-in owns each action, and action components are UI components - so a model plug-in calling
//  it is doing what the guide names as "Model plug-ins that attempt to reuse UI implementations",
//  with the consequence it also names: "severe runtime problems, including crashes or corrupt
//  documents" (vol1-06). Reading the state of the Character panel's own menu entries (ActionIDs
//  26996-27002) ended InDesign six times in one afternoon.
//
//  HOW THE MODEL HALF REACHES IT NOW: this implementation is added to kSessionBoss by
//  KIDMCPUI.fr - the one direction the object-model rules permit - and the model half queries for
//  IKIDMCPActionQuery, accepting nil. See IKIDMCPActionQuery.h, which also records what was tried
//  and ruled out before the real answer was found.
//
//  See IKIDMCPActionQuery.h for why the band is required rather than defaulted, and for why
//  reading .enabled after invoking is what makes a changing label current.
//
//  THIS FILE RAN A SCRIPT UNTIL 2026-08-29, AND THE REASON IT NO LONGER DOES IS THAT THE
//  REASON IT DID WAS WRONG. The header used to record, from a measurement on 2026-08-27, that
//  ENABLED and CHECKED "are not readable" from C++ because they live in an IActionStateList and
//  "there is NO WAY TO MAKE ONE" - no boss providing it is declared anywhere in source/public.
//
//  THE GREP WAS RIGHT AND THE CONCLUSION WAS WRONG. No boss provides one because NO BOSS NEEDS
//  TO: IActionStateList is declared INHERITFROM with nothing but pure virtuals and a virtual
//  destructor, which is the shape of a class you IMPLEMENT rather than one you ask for. The SDK
//  even ships an implementation (source/open/includes/architecture/ActionStateList.h) and Adobe
//  calls the whole sequence itself in LinksUIButtonObserver.cpp:186-197.
//  => "Nothing creates it" answers a different question from "can I have one"
//    (do not conclude absence from one way of looking).
//
//  AND DROPPING THE SCRIPT PAID THREE TIMES OVER:
//
//  1. IT CANNOT BREAK WHEN THE ENGINE CHANGES. The script here used top-level `return`, which was
//     legal only because run_uxp executed its argument AS a function body. The move to
//     ExtendScript made every invoke_action call fail with "Illegal 'return' outside of a function
//     body" - found by another session hours later, not by any test here.
//  2. IT NO LONGER WALKS ALL 2,889 ACTIONS. The script had to, because app.menuActions is a
//     collection and the band could only be applied after reading each id. UpdateActionStates
//     takes a LIST, so the band is built first and the application is asked ONCE.
//     THIS USED TO GUESS AT THE CRASH ON RECORD, saying the per-action state update was "very
//     likely" what took InDesign down on 2026-08-24. MEASURED 2026-08-29: IT IS NOT. The same
//     sweep of all 2,894 actions, run as a plain script from InDesign's own Scripts panel,
//     completes in 2,388 ms with zero errors - in the same session in which this path dies.
//     Asking once is still better than asking 2,889 times, but it is an efficiency, not a fix,
//     and calling it the cause delayed finding the real one.
//  3. A MISSING ID IS A QUESTION, NOT AN EXCEPTION. itemByID THROWS for an id that does not
//     exist, so the script needed try/catch around the lookup; IsValidAction just answers.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IActionManager.h"			// IsValidAction / GetActionName / UpdateActionStates / PerformAction
#include "IActionComponent.h"		// UiByPlugIn: an action's component, asked only for its class
#include "IClassInfo.h"				// ... and the class's owner
#include "IControlView.h"			// UiByPlugIn: a panel's view
#include "IObjectModel.h"
#include "IPanelMgr.h"				// UiByPlugIn: every panel, by its info
#include "ActionStateList.h"		// ADOBE'S OWN implementation of IActionStateList - see below
#include "IApplication.h"
#include "IActiveContext.h"
#include "ILinksUIUtils.h"			// GetLinkUIDsOfSelectedItems - the links four always-enabled link actions take (2026-11-18)
#include "ISession.h"				// GetExecutionContextSession
#include "LinksUIID.h"				// kRelinkAssetFromPropsPanelActionID and the three beside it
#include "UIDList.h"
#include "Utils.h"

// General includes:
#include "K2Vector.h"
#include "PMString.h"

#include <algorithm>	// sort - the area index is ordered by lowest id, not by name
#include <map>			// the area index itself
#include <sstream>
#include <string>
#include <vector>

#include "CPMUnknown.h"

// Project includes:
#include "IKIDMCPActionQuery.h"	// the interface the model half queries for
#include "KIDMCPUIID.h"			// kKIDMCPUIActionQueryImpl
#include "KIDMCPBoundaryID.h"	// kKIDMCPPrefixNumber - the model half's band (the UI's, kKIDMCPUIPrefixNumber, is KIDMCPUIID.h's)
#include "KIDMCPUIRepeatRules.h"	// IsMinedAction - the seven ids whose state read crashes InDesign (one definition, 2026-11-17)
#include "KIDMCPUIRepeat.h"			// Heard - what the record of the person's recent actions heard (inspect_ui heard=true)


namespace
{

/* THE LIST HANDED TO UpdateActionStates IS ADOBE'S OWN, AND THIS FILE USED TO SUPPLY ITS OWN
   INSTEAD. That was wrong, and it is worth recording exactly how wrong, because the reasoning that
   produced it was sound at every step:

     "ActionStateList is DV_WIDGET_DECL, so it lives in the widget library, which a MODEL plug-in
      does not link. IActionStateList is pure virtual, so implementing it costs nothing at link
      time. Therefore implement it here."

   Every sentence of that is true, and the conclusion still cost five crashes on 2026-08-29.
   Reading the state of the Character panel's own menu items - ActionIDs 26996 to 27002, the
   "set" entries, which carry DYNAMIC LABELS and are therefore the ones that call
   SetNthActionName - ended InDesign outright, every time, while the SAME ids read through the
   scripting DOM in the same session completed without trouble. The two implementations differ in
   exactly one visible way: Adobe's keeps a spare PMString member for names it has nothing to
   return for, and stores names as pointers rather than by value.

   => "IT COMPILES AND THE INTERFACE IS SATISFIED" IS NOT THE SAME AS "IT MEETS THE CONTRACT".
     A pure virtual class tells you the SHAPE the caller will use, never the SEQUENCE, and the
     sequence is only written down in the implementation Adobe ships. Where Adobe ships one, use
     it (2026-08-29 - this file once argued for ignoring that).

   AND THE FIRST ATTEMPT TO ACT ON THAT WAS ITSELF A VIOLATION, which is the part worth keeping.
   The fix tried first was to link DV_WidgetBin.lib into the MODEL plug-in so it could use Adobe's
   class - and the guide's checklist for model plug-ins says, in as many words, "do not link to
   WidgetBin.lib". => Trying to follow one rule broke another, and the reason is that BOTH were
   symptoms: this code had no business being in the model half at all. Now that it is here, in the
   UI half, the official class is simply available - the widget library is already linked, because
   that is what a UI plug-in is.
*/

/** The application's action manager, or nil. Main thread only, like everything in this file
	(IKIDMCPActionQuery.h). (Until 2026-10-12 this defended "a model plug-in asking for a UI
	interface" - written while the file lived in the model half, which the header says it left on
	2026-08-29.)
*/
IActionManager* QueryActionManager()
{
	InterfacePtr<const IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
		return nil;
	return app->QueryActionManager();
}


/** The seven ids whose state update takes InDesign down with it.

	THIS IS A DEFECT IN THE APPLICATION, NOT IN THIS PLUG-IN, and it is measured to the
	instruction: reading the state of "Set 1".."Set 7" on the Character panel's flyout
	(26996-27002) reads NULL at CHARACTER PANEL.APLN. Its immediate neighbours - 26989,
	26994, 26995 - answer normally through the identical call.

	AND IT IS NOT ABOUT HOW THE CALL IS MADE. On 2026-08-29 eight entry points were measured
	against the same one line, in a test plug-in so that nothing of this plug-in's was in the picture:
	RunScriptInEngine (both overloads), IScriptRunner::RunScript, DispatchScriptRunner,
	IScriptRunner::RunFile, COM doScript from inside the process, COM DoScript from a PowerShell
	OUTSIDE it, and doScript(File) - all eight crash. InDesign's own Scripts panel is the only
	thing that survives, and reading the id there first does NOT make it safe afterwards.
	=> So there is nothing to route around. The only defence is not to ask.

	SEVEN NUMBERS SPELLED HERE, WHICH IS A COST WORTH PAYING. They belong to the Character panel,
	not to us, so nothing declares them anywhere we could include - and a band that silently drifts
	is better than a crash that takes the user's unsaved work.
	ONE DEFINITION FOR THE UI HALF (2026-11-17): KIDMCPUIRepeatRules::IsMinedAction - Repeat Last Action records and fires
	 actions too, and two copies of a band are two bands that drift.
*/
using KIDMCPUIRepeatRules::IsMinedAction;

// IsMinedForState: the seven and the rest of their plug-in's actions - one definition, KIDMCPUIRepeat.cpp (2026-12-17).
using KIDMCPUIRepeat::IsMinedForState;


/** Which of this server's OWN menu items may be fired through invoke_action.

	AN ALLOW-LIST, AND THE DEFAULT IS NO. The two items that must never be fired from here are
	the HTTP door (it would end the caller's own connection) and Start Task Now (by design:
	the starting point is taken by a person or by a script, never by the MCP client). Everything
	else is refused too - not because it is dangerous, but because a menu item added a year from
	now would otherwise be firable before anybody asked whether it should be.
	=> Adding an id here is a decision. Forgetting to add one costs a refusal that says why, which
	  is the cheap direction to be wrong in.
*/
bool IsFireableOwnAction(int32 id)
{
	// EMPTY SINCE 2026-11-06. The one item listed - Open MCP HTTP Server at Startup, which wrote the settings file and
	//  nothing else (measured 2026-09-04) - left the menu: MCP HTTP Server keeps its own state now, and only a person turns
	//  it (a script must not open the door). The function stays as the place a future item is decided in.
	(void)id;
	return false;
}


/** Why one of this server's own items was refused, said in that item's own terms.

	A REASON PER ITEM, NOT ONE FOR THE BAND. The old single sentence explained the HTTP door to
	 somebody who had asked about Start Task Now, which reads as a plug-in that has not understood
	 the question - and hides the fact that the second refusal is a RULE and could be lifted by
	 changing it, where the first cannot.
*/
std::string ReasonOwnActionRefused(int32 id)
{
	if (id == static_cast<int32>(kKIDMCPUIHttpServerActionID))
		return "that is the HTTP door itself, and firing it from here is refused: it would close "
			   "the door this call arrived through, so the answer could never reach you, and only "
			   "a person at the keyboard could reopen it. Ask the user to use the KMCP menu.";


	// (2026-11-10) Not listed as fireable, and not refused for good either: fired from here it would put up the alert a
	//  person's click gets, and a script turns it with nothing said (KIDMCPUIActionComponent::DoPrintPencil).
	if (id == static_cast<int32>(kKIDMCPUIPrintPencilActionID))
		return "that is Print Blue Pencil Marks, which a script turns instead: run_extendscript with app.menuActions.itemByID("
			   + std::to_string(id) + ").invoke() - nothing is asked or said there, and the item's .checked is the state. "
			   "While it is on, the person's prints and exports carry their pencil strokes and your marks: turn off what "
			   "you turned on.";

	return "that is one of this server's own menu items, and they are refused here unless listed "
		   "as safe to fire. Ask the user to use the KMCP menu.";
}


/** (2026-11-18) Why one of the four link actions that are enabled with nothing to act on is not fired now - or "" when actionId
	is none of them, or the layout's selection holds a link.

	The Properties panel's Relink, Update Link and Unlink, and Relink to a CC asset (on no menu), are kept enabled with no link
	selected - with no document open, the first three (linksui's .fr gives them kAlwaysEnabled; measured 2026-11-10)
	- and their DoAction takes the first of the links selected in the layout without
	asking whether there is one (open/components/linksui): the panel's buttons stand only when there is, so no person meets it.
	Fired by number with none, that is a read of an empty list. THE LIST THEY READ IS THE ONE ASKED: ILinksUIUtils::
	GetLinkUIDsOfSelectedItems, as linksui's own Edit Original asks it (CEditOriginalWithMenu.cpp). */
std::string LinkActionWithoutTarget(int32 actionId)
{
	const ActionID id(actionId);
	if (id != kRelinkAssetFromPropsPanelActionID && id != kUpdateLinkFromPropsPanelActionID && id != kUnlinkFromPropPanelActionID
		&& id != kLinksUIRelinkToCCACAssetActionID)
		return std::string();
	Utils<ILinksUIUtils> links;
	if (links && links->GetLinkUIDsOfSelectedItems().Length() > 0)
		return std::string();
	std::ostringstream o;
	o << "action " << actionId << " is one of four link actions (the Properties panel's Relink, Update Link and Unlink, and "
		 "Relink to a CC asset) that InDesign keeps enabled with nothing to act on, while what they do takes the first link "
		 "selected in the layout without asking whether there is one - and the layout's selection holds no link now, so it is "
		 "not fired. Select a placed graphic or another linked item first (or relink with a script: link.relink(file)).";
	return o.str();
}


/** What the application says about one action, right now.

	@return false when there is no such action - or when asking would end the process, which is
	        reported the same way here and told apart by the callers, because both mean "this
	        request has no answer" and only one of them is the caller's mistake.
*/
bool ReadState(IActionManager* mgr, ActionID id, int16& state, PMString& name)
{
	// BEFORE IsValidAction, not after. These ids ARE valid - that is the problem - so a check
	// that ran second would be reached only after the call that never returns.
	if (IsMinedForState(mgr, id.Get()))
		return false;

	if (!mgr->IsValidAction(id))
		return false;

	ActionStateList list;
	list.AddActionID(id);

	// THE ACTIVE CONTEXT, NOT nil. What is enabled depends on what is selected and which document
	// is in front, so an action's state is meaningless without one - and the context is exactly
	// what a menu would be consulted with when the user opened it.
	mgr->UpdateActionStates(GetExecutionContextSession()->GetActiveContext(), &list);

	state = list.GetNthActionState(0);

	// THE UPDATED NAME WINS, and the registered one is the fallback. A dynamic item rewrites its
	// label during the update; one that does not leaves the entry empty.
	// HANDED BACK RAW. The caller runs it through DisplayName(), which is defined below this
	// function and does the translating and the accelerator-stripping in one place - and which
	// must be the only place, because getting Translate()'s order wrong fails silently.
	name = list.GetNthActionName(0);
	if (name.IsEmpty())
		name = mgr->GetActionName(id);
	return true;
}


/** An action's name as a person would see it on the menu.

	TRANSLATED, AND THAT IS A DECISION RATHER THAN A DEFAULT. IActionManager::GetActionName
	hands back the REGISTERED name, which is neither translated nor what appears on screen:
	measured 2026-08-29, action 268 came back as "&About Shuksan..." - Shuksan being InDesign's
	development code name. => An untranslated name cannot be matched against what the user is
	looking at, in ANY locale, so it is useless for the one job this column has.
	Through the DOM (which this file used until 2026-08-29) the same action read its name in the UI's language ("About InDesign..." in English).

	Translate() MUST COME BEFORE SetTranslatable(kFalse), and getting that backwards fails
	SILENTLY - PMString.h:687, and measured on this project in another file: asking a string that
	has been told not to translate to translate does nothing and reports success.

	THE AMPERSAND IS THE KEYBOARD ACCELERATOR ("Cu&t"), which Windows consumes when it draws the
	menu, so it is not part of what anybody sees. It is stripped here rather than left for every
	reader to explain to themselves.
	A DOUBLED "&&" IS A LITERAL AMPERSAND by the same convention, so it collapses to one rather
	than vanishing.

	MATCHING IS STILL BY ID, NEVER BY NAME - the tools' descriptions say so, and translation is
	exactly why. This column is for a person (or a model) to CONFIRM which item was meant.
*/
std::string WithoutMnemonics(const std::string& raw)
{
	std::string out;
	out.reserve(raw.size());

	for (size_t i = 0; i < raw.size(); ++i)
	{
		if (raw[i] != '&')
		{
			out += raw[i];
			continue;
		}
		if (i + 1 < raw.size() && raw[i + 1] == '&')
		{
			out += '&';					// "&&" is one real ampersand
			++i;
		}
		// a lone '&' marks the next character as the accelerator: drop it
	}

	return out;
}


std::string DisplayName(PMString name)
{
	name.Translate();					// first - see above
	name.SetTranslatable(kFalse);
	return WithoutMnemonics(name.GetUTF8String());
}


/** Which way an item that says its state in its LABEL stands: 1 on (it offers to hide: "Hide Hidden Characters"), 0 off (it
	offers to show), -1 when the label says neither.
	WHY (2026-12-20): want= read the checkmark alone, and these items never set one - "Show Hidden Characters" pressed with
	 want=checked showed them, and want=unchecked left them showing as "already unchecked": a person's view stayed changed.
	READ FROM THE REGISTERED WORDS AND FROM THE SHOWN ONES, both: the words an item registers are English in every UI
	 language where it registers words at all, and the shown ones are English in an English UI. Where neither begins with
	 the two words (a UI language whose items register keys), -1 - and want= says it decided on the checkmark. */
int LabelSaysOn(const PMString& raw)
{
	PMString key(raw);
	key.SetTranslatable(kFalse);
	const std::string forms[2] = { WithoutMnemonics(key.GetUTF8String()), DisplayName(raw) };
	for (size_t i = 0; i < 2; ++i)
	{
		if (forms[i].compare(0, 5, "Hide ") == 0)
			return 1;
		if (forms[i].compare(0, 5, "Show ") == 0)
			return 0;
	}
	return -1;
}


/** An action's name, as DisplayName shows it, with a mark when it is a STRING KEY the string table handed back instead of
	words (2026-10-17 - the open proposal from another plug-in's tier switch of 10-14). The shape: "0x", hex digits, then a name ending
	"Key", no blank - "0x1EA600kOtherRowMenuKey", or "0x...InternalPopupMenuNameKey".
	WHY: on 2026-10-14 a new key of another plug-in whose length and character sum matched a key of a table that is not translated came
	 back as one of InDesign's internal names. The menu showed it to a person,
	 this listing printed it as if it were a name, and nothing said that a key is not a name. The resource was right; only
	 reading the words found it. */
std::string ShownName(PMString raw)
{
	std::string shown = DisplayName(raw);
	if (shown.size() < 8 || shown.compare(0, 2, "0x") != 0 || shown.find(' ') != std::string::npos
		|| shown.compare(shown.size() - 3, 3, "Key") != 0)
		return shown;
	size_t i = 2;
	while (i < shown.size() && ((shown[i] >= '0' && shown[i] <= '9') || (shown[i] >= 'a' && shown[i] <= 'f')
								|| (shown[i] >= 'A' && shown[i] <= 'F')))
		++i;
	if (i < 4)
		return shown;
	return shown + "  [UNTRANSLATED KEY - the string table gave the key back, not words: a key missing from the "
				   "plug-in's tables, or one that collides with another table's (same length and character sum)]";
}


const char* Yes(bool v) { return v ? "true" : "false"; }

} // anonymous namespace


/** Reads and fires menu actions on behalf of the model half. See IKIDMCPActionQuery.h.
 */
class KIDMCPUIActionQuery : public CPMUnknown<IKIDMCPActionQuery>
{
public:
	KIDMCPUIActionQuery(IPMUnknown* boss) : CPMUnknown<IKIDMCPActionQuery>(boss) {}
	virtual ~KIDMCPUIActionQuery() {}

	virtual bool List(int32 lo, int32 hi, std::string& out);
	virtual bool Index(int32 areaIndex, std::string& out);
	virtual bool Invoke(int32 actionId, int32 want, std::string& out);
	virtual bool IsEnabled(int32 actionId, bool& enabled);
	virtual bool Match(const std::string& words, std::string& out);
	virtual bool Heard(std::string& out)
	{
		KIDMCPUIRepeat::Heard(out);		// the recent actions' own listing (2026-11-17) - main thread, as every call here
		return true;
	}
	virtual bool ListIds(const std::vector<int32>& ids, std::string& out);
	virtual bool UiByPlugIn(std::vector<std::pair<uint32, std::string>>& menus, std::vector<std::pair<uint32, std::string>>& panels);
};

/* CREATE_PMINTERFACE
   Binds the C++ implementation class onto its ImplementationID.
*/
CREATE_PMINTERFACE(KIDMCPUIActionQuery, kKIDMCPUIActionQueryImpl)


bool KIDMCPUIActionQuery::IsEnabled(int32 actionId, bool& enabled)
{
	// THE SAME SEVEN ARE REFUSED HERE AS IN Invoke, and for the identical reason: it is the STATE
	//  READ that ends the process, so a function whose whole job is to read the state is the last
	//  place to make an exception. Reported as "no such action" rather than as disabled, so a
	//  caller polling for it to become enabled stops instead of polling a crash.
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	if (mgr == nil || IsMinedForState(mgr, actionId))
		return false;

	int16    state = kDisabled_Unselected;
	PMString name;
	if (!ReadState(mgr, ActionID(actionId), state, name))
		return false;

	enabled = ((state & kEnabledAction) != 0);
	return true;
}


bool KIDMCPUIActionQuery::Invoke(int32 actionId, int32 want, std::string& out)
{
	// THIS SERVER'S OWN MENU ITEMS ARE REFUSED BY DEFAULT, and TWO SEPARATE REASONS need that -
	// which is the thing to know before narrowing it:
	//
	//   1. THE HTTP DOOR (kKIDMCPUIHttpServerActionID). Closing it ends the connection this very
	//      call would answer on, so the caller sees a request that never comes back - the exact
	//      symptom this plug-in exists to make impossible, caused by the plug-in itself. And it
	//      cannot be undone from here: only a person at the keyboard can reopen it.
	//   2. START TASK NOW (kKIDMCPUIStartTaskActionID). A RULE OF THE DESIGN, NOT A TECHNICAL LIMIT: the
	//      task's starting point is taken by a PERSON (this menu item) or by a script
	//      (app.kesTaskStart()), never by the MCP client.
	//      Nothing would break if it were fired - which is exactly why the refusal has to be
	//      deliberate rather than a side effect.
	//
	// THE BAND USED TO BE REFUSED WHOLE, AND THE COMMENT SAID "nothing in this band is worth
	//  firing from a script anyway". That stopped being true on 2026-09-04, when
	//  kKIDMCPUIHttpAtStartupActionID arrived: it writes a settings file and touches neither the
	//  connection nor the task-start copy. The same comment also said the one id could not be
	//  named here without spelling the number twice - but this file is the UI half and has
	//  included KIDMCPUIID.h since it was written, so that was never so.
	//
	// THE DEFAULT STAYS "REFUSE", AND THE EXCEPTIONS ARE LISTED. An allow-list means a menu item
	// added later is refused until somebody has thought about it; a deny-list would mean the
	// opposite, and the item nobody thought about would be the one that ends the connection.
	// BOTH BANDS (2026-11-06): the menu items are the UI half's, in ITS band since that day (0x1EB700, kKIDMCPUIPrefixNumber).
	//  This test kept the model's (0x1EA800) and from the move refused nothing of KIDMCP's: suite basics fired About through
	//  invoke_action and its dialog stood. The model's band stays in the test - an item of its own there would be ours too.
	const bool inModelBand = actionId >= static_cast<int32>(kKIDMCPPrefixNumber) && actionId <= static_cast<int32>(kKIDMCPPrefixNumber) + 0xFF;
	const bool inUIBand = actionId >= static_cast<int32>(kKIDMCPUIPrefixNumber) && actionId <= static_cast<int32>(kKIDMCPUIPrefixNumber) + 0xFF;
	if ((inModelBand || inUIBand) && !IsFireableOwnAction(actionId))
	{
		out = ReasonOwnActionRefused(actionId);
		return false;
	}

	// REFUSED BEFORE ANYTHING IS TOUCHED. Invoke reads the state on both sides of PerformAction so
	// that it can say what changed, and that read is the call that ends the process. Whether
	// PerformAction ALONE would survive is not known - it has never been reached - and finding out
	// costs a crash, so this refuses rather than guessing on the user's behalf.
	InterfacePtr<IActionManager> minedMgr(QueryActionManager());
	if (IsMinedAction(actionId) || IsMinedForState(minedMgr, actionId))
	{
		std::ostringstream o;
		o << "action " << actionId << " is the Character panel's (26996-27002, its \"set\" flyout entries, and the rest of "
			 "that panel's actions since 2026-12-17), whose state READ crashes InDesign - measured through eight "
			 "different entry points, including from outside the process entirely, so it is a "
			 "defect in the application and there is no way round it. This tool reads the state "
			 "before and after firing, so it refuses. Its neighbours 26989/26994/26995 are safe.";
		out = o.str();
		return false;
	}

	// (2026-11-18) A link action enabled with no link to act on (LinkActionWithoutTarget): refused, before anything is read.
	const std::string noLink = LinkActionWithoutTarget(actionId);
	if (!noLink.empty())
	{
		out = noLink;
		return false;
	}

	InterfacePtr<IActionManager> mgr(QueryActionManager());
	if (mgr == nil)
	{
		out = "the action manager could not be reached, so nothing can be fired";
		return false;
	}

	const ActionID id(actionId);

	int16    state0 = kDisabled_Unselected;
	PMString name0;
	if (!ReadState(mgr, id, state0, name0))
	{
		std::ostringstream o;
		o << "there is no menu action with id " << actionId << ". IDs are a plug-in's prefix plus "
			 "an offset - inspect_ui action='actions' with a range lists the ones that exist.";
		out = o.str();
		return false;
	}

	// A DISABLED ACTION IS REPORTED, NOT FIRED.
	// THE REASON IS NOT THAT IT WOULD DO NOTHING - this said so until 2026-10-12, in the sentence
	//  below too, and it was measured the other way twice: PerformAction runs
	//  a greyed action through to DoAction. Grey is the action's own plug-in saying "not now", which
	//  the menu enforces on a person; firing it from here would do what nobody could do by hand.
	if ((state0 & kEnabledAction) == 0)
	{
		// THE GUESSES ARE GONE. This used to add "whatever it needs - a selection, a document, a
		// comparison already running - is not there yet", which named three things it had not
		// checked. A list of maybes reads like a diagnosis.
		std::ostringstream o;
		o << "NOT invoked: \"" << DisplayName(name0) << "\" (id " << actionId << ") is DISABLED - "
			 "greyed on the menu, so a person could not press it now, and this does not press it for "
			 "them. (Firing it anyway would run it: a greyed action is not a no-op.)";
		out = o.str();
		return false;
	}

	// want IS A GUARD, NOT A SECOND ACTION. A toggle is fired only when it reads the other way,
	//  so "want checked" on an item that is already checked fires nothing - the state the caller
	//  asked for is the state there is. Reported as success, because it is one.
	// **WHAT IT READS IS THE CHECKMARK, AND SOME TOGGLES DO NOT USE ONE** (2026-09-22, measured
	//  on another plug-in's Start/Stop). An item built with kCustomEnabling + SetNthActionName carries its state
	//  in its LABEL - "Start Comparison" against "Stop Comparison" - and never sets kSelectedAction.
	//  want=unchecked on such an item is therefore true the moment it is asked: nothing is fired, and
	//  the caller is told the item already reads the way they wanted. **THAT IS A GUARD REPORTING
	//  SUCCESS FOR A STATE THAT IS NOT THERE** - the comparison stayed armed and the next call, which
	//  needed it stopped, was refused as disabled. One read cannot tell a label-toggle from a
	//  genuinely unchecked item, so the answer NAMES WHAT IT DECIDED ON and the caller does the rest.
	// AND A "Show ..." / "Hide ..." ITEM IS READ BY ITS LABEL (LabelSaysOn): one that offers to hide is on.
	const bool checked0 = (state0 & kSelectedAction) != 0;
	const int label0 = checked0 ? -1 : LabelSaysOn(name0);
	const bool on0 = checked0 || label0 == 1;
	if ((want == 1 && on0) || (want == 2 && !on0))
	{
		std::ostringstream o;
		o << "NOT fired: \"" << DisplayName(name0) << "\" (id " << actionId << ") already reads ";
		if (label0 >= 0)
			o << (on0 ? "on" : "off") << " - it says its state in its label, and it offers to " << (on0 ? "hide" : "show")
			  << " - which is what you asked for.";
		else
			o << (checked0 ? "checked" : "unchecked") << ", which is what you asked for."
			  << " (Decided on the CHECKMARK alone. An item that carries its state in its LABEL instead"
				 " - the name changes, the tick never does - reads unchecked forever and is never fired"
				 " this way. If this is one of those, ask again without want.)";
		out = o.str();
		return true;
	}

	mgr->PerformAction(GetExecutionContextSession()->GetActiveContext(), id);

	// READ AGAIN AFTERWARDS, which is the whole reason this is one call rather than two. A
	// toggle's state and its label are both different now, and asking a second time from outside
	// would read them after whatever else had happened in between.
	int16    state1 = kDisabled_Unselected;
	PMString name1;
	ReadState(mgr, id, state1, name1);		// an id that was valid a line ago stays valid

	const std::string before = DisplayName(name0);
	const std::string after  = DisplayName(name1);

	std::ostringstream o;
	o << "invoked id " << actionId << " (\"" << before << "\")";

	// THE LABEL CHANGING IS INFORMATION, not noise: a toggle saying something different
	// afterwards is how you know which way it went.
	if (!after.empty() && after != before)
		o << "\nThe item is now called \"" << after << "\"";

	// ONE LINE, AND NOTHING ADVISORY. This used to add "what it DID is not in this answer - read
	// the effect" to EVERY successful invocation. The tool's own description already says it, so
	// the reader had read it before they called; paying for it on every call is exactly the cost
	// that was cut out of capture's note for the same reason (KIDMCPSnapshot.cpp).
	// A NOTE THAT APPEARS EVERY TIME IS READ PAST, which then costs the times it matters.
	o << "\nAfterwards: enabled=" << Yes((state1 & kEnabledAction) != 0)
	  << " checked="              << Yes((state1 & kSelectedAction) != 0);

	// SAID, NOT CORRECTED. Some items report their state one step late (the label lag the tool
	//  description warns about), so firing again here could undo what the first press did.
	const bool checked1 = (state1 & kSelectedAction) != 0;
	const int label1 = checked1 ? -1 : LabelSaysOn(name1);
	const bool on1 = checked1 || label1 == 1;
	if (label1 >= 0)
		o << " - its state is in its label: " << (on1 ? "ON" : "OFF") << " now (it offers to " << (on1 ? "hide" : "show") << ")";
	if ((want == 1 && !on1) || (want == 2 && on1))
		o << "\nWARNING: you asked for " << (want == 1 ? "checked" : "unchecked")
		  << " and it reads the other way afterwards. Some items report one step late - read "
			 "it again with inspect_ui action='actions' before firing again.";
	out = o.str();
	return true;
}


/** The listing's table, one row an action of list (its state already updated) - List's and ListIds' (2026-11-18: one place).
	shortcuts (2026-10-18 - another plug-in's Copy Results put in the Keyboard Shortcuts editor, and nothing here could say whether an
	 action is there): IActionManager::IsActionUserEditable - the ActionDef's last field (kSDKDefVisibleInKBSCEditorFlag or the
	 invisible one), whether the editor offers the action a key. LAST, so the readers of the first four columns (the tests
	 of other plug-ins) read on as before. */
static void StateRows(IActionManager* mgr, ActionStateList& list, const K2Vector<int32>& ids, std::ostringstream& o)
{
	o << "\nid\tname\tenabled\tchecked\tshortcuts";
	for (int32 i = 0; i < list.Length(); ++i)
	{
		PMString raw(list.GetNthActionName(i));
		if (raw.IsEmpty())
			raw = mgr->GetActionName(list.GetNthAction(i));

		const int16 state = list.GetNthActionState(i);
		o << "\n" << ids[i] << "\t" << ShownName(raw)
		  << "\t" << Yes((state & kEnabledAction) != 0)
		  << "\t" << Yes((state & kSelectedAction) != 0)
		  << "\t" << Yes(mgr->IsActionUserEditable(list.GetNthAction(i)) != kFalse);
	}
}


bool KIDMCPUIActionQuery::List(int32 lo, int32 hi, std::string& out)
{
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	if (mgr == nil)
	{
		out = "the action manager could not be reached, so nothing can be listed";
		return false;
	}

	// THE BAND IS BUILT FIRST AND ASKED ONCE, which is the whole difference from the script
	// this replaced. That one walked app.menuActions - all 2,889 of them - because a collection
	// only yields ids by iteration, and it read .enabled on each survivor, which runs a state
	// update EVERY TIME. UpdateActionStates takes a list, so the application computes the band in
	// a single pass.
	// IsValidAction IS THE FILTER, and it costs nothing: an id that was never registered is not
	// added, so a band of 256 over a plug-in that owns 35 asks about 35.
	ActionStateList   list;
	K2Vector<int32>   ids;
	int32             mined = 0;
	// AT MOST kMostRows ACTIONS ARE ASKED AND PRINTED (2026-12-17). range=0-100000 answered 64,216 characters - about
	// 2,800 rows - and the description already called the band "bounded" while nothing bounded it. The rest of the range
	// is counted (IsValidAction only - no state is read for it) and the answer says where to go on.
	const int32       kMostRows = 256;
	int32             moreCount = 0, moreFrom = 0;
	for (int32 n = lo; n <= hi; ++n)
	{
		// LEFT OUT OF THE BAND, AND COUNTED SO IT CAN BE SAID. One mined id anywhere in the
		// list takes the WHOLE call down - UpdateActionStates is asked once for all of them - so a
		// band of 300 that happens to span 26996 would have crashed here, silently, while the
		// tool's own description promised that asking for a range was the safe way to do this.
		// COUNTED RATHER THAN QUIETLY DROPPED: a listing that is missing rows without saying so
		// is how "the action does not exist" gets concluded about an action that does.
		if (IsMinedForState(mgr, n))
		{
			++mined;
			continue;
		}

		const ActionID id(n);
		if (!mgr->IsValidAction(id))
			continue;
		if (static_cast<int32>(ids.size()) >= kMostRows)
		{
			if (moreCount++ == 0)
				moreFrom = n;
			continue;
		}
		list.AddActionID(id);
		ids.push_back(n);
	}

	// area IS DELIBERATELY NOT COLLECTED, and it used to be. It is the menu the item sits on, and
	// three things were wrong with printing it: it is TRANSLATED (a Japanese machine answers
	// in Japanese where an English one answers "Other"), so this file also had to print a warning
	// telling the reader not to match on it - and a column you must not match on, next to a
	// warning saying so, is two costs for no answer. Measured on another plug-in's 35 actions: 30 of them said
	// the same word. run_extendscript can still read it in the one case somebody needs it.
	std::ostringstream o;

	// THE APPLICATION'S TOTAL IS NO LONGER PRINTED. It was "(of 2890 in the application)" on
	// every listing - the same number every time, answering a question nobody asked twice.
	// THE THREAD IS PRINTED BECAUSE IT WAS NEVER MEASURED, ONLY REASONED ABOUT. This file calls
	// into UI plug-ins' action components, and a UI plug-in's bosses are nil on a background thread
	// - "the system behaves as if the plug-in were missing" (vol1-07, rule 1). Whether this code
	// runs on the main thread was inferred from which dispatch list the tool is NOT in, and an
	// inference is not a measurement. One word, on an
	// answer that is already several lines, settles it.
	o << "actions " << lo << "-" << hi;

	// SAID ON EVERY LISTING THAT TOUCHES THE BAND, not once in a description nobody re-reads.
	if (mined > 0)
	{
		o << "\n[!] " << mined << " id(s) in this range were SKIPPED: the Character panel's actions (26996-27002, its \"set\""
			 " flyout entries, and the rest of that panel's) - reading their state crashes InDesign, an application defect"
			 " (measured through eight entry points on 21.0; another of its items on 21.6.1). Their names are in action=index."
			 " Everything else in the range is below.";
	}
	if (moreCount > 0)
	{
		o << "\n[i] the first " << kMostRows << " actions of the range are below; " << moreCount << " more from id " << moreFrom
		  << " - ask range=" << moreFrom << "-" << hi << " for the next ones, or action=find / action=index to look one up by name.";
	}

	if (list.Length() == 0)
	{
		o << ": NONE. An empty band is an answer, not an error - but check the numbers: an ID is "
			 "the plug-in's prefix plus an offset, so 0x1EA500 is 2008320 in decimal.";
		out = o.str();
		return true;
	}

	mgr->UpdateActionStates(GetExecutionContextSession()->GetActiveContext(), &list);

	StateRows(mgr, list, ids, o);
	out = o.str();
	return true;
}


bool KIDMCPUIActionQuery::ListIds(const std::vector<int32>& wanted, std::string& out)
{
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	if (mgr == nil)
	{
		out = "the action manager could not be reached, so nothing can be listed";
		return false;
	}
	// List's walk over the ids asked instead of a band: the mined ones left out before anything is asked (one in the list
	// would take the whole UpdateActionStates down - List's note), an id no action has said rather than dropped.
	ActionStateList		list;
	K2Vector<int32>		ids;
	std::vector<int32>	mined, unknown;
	for (const int32 n : wanted)
	{
		if (std::find(ids.begin(), ids.end(), n) != ids.end() || std::find(mined.begin(), mined.end(), n) != mined.end()
			|| std::find(unknown.begin(), unknown.end(), n) != unknown.end())
			continue;		// asked twice: once
		if (IsMinedForState(mgr, n))
		{
			mined.push_back(n);
			continue;
		}
		const ActionID id(n);
		if (!mgr->IsValidAction(id))
		{
			unknown.push_back(n);
			continue;
		}
		list.AddActionID(id);
		ids.push_back(n);
	}
	std::ostringstream o;
	o << "actions by id: " << ids.size() << " listed";
	const auto join = [](const std::vector<int32>& v) {
		std::ostringstream j;
		for (size_t i = 0; i < v.size(); ++i)
			j << (i ? ", " : "") << v[i];
		return j.str();
	};
	if (!mined.empty())
		o << "\n[!] SKIPPED: " << join(mined) << " - the Character panel's actions, whose state read crashes InDesign"
			 " (List's note); nothing here reads them.";
	if (!unknown.empty())
		o << "\nno action has the id " << join(unknown) << ".";
	if (list.Length() > 0)
	{
		mgr->UpdateActionStates(GetExecutionContextSession()->GetActiveContext(), &list);
		StateRows(mgr, list, ids, o);
	}
	out = o.str();
	return true;
}


bool KIDMCPUIActionQuery::Index(int32 areaIndex, std::string& out)
{
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	if (mgr == nil)
	{
		out = "the action manager could not be reached, so nothing can be indexed";
		return false;
	}

	// ONE PASS OVER EVERY ACTION, AND NO STATE IS READ. That combination is the whole point -
	//  see IKIDMCPActionQuery.h. GetNthAction/GetActionArea are const and never reach
	//  UpdateActionStates, which is the call that walking all 2,889 actions took InDesign down
	//  with on 2026-08-29.
	std::map<std::string, std::vector<int32> > byArea;
	int32       mined = 0;
	const int32 total = mgr->GetNumActions();

	for (int32 i = 0; i < total; ++i)
	{
		const ActionID id = mgr->GetNthAction(i);
		const int32    n  = id.Get();

		// SKIPPED WITHOUT BEING TOUCHED, and counted so it can be said. Reading only the NAME of
		//  these seven has never been measured; the crash was measured on their STATE. A guess
		//  that costs somebody's unsaved work if wrong is not one to take here.
		if (IsMinedAction(n))
		{
			++mined;
			continue;
		}

		std::string area = DisplayName(mgr->GetActionArea(id));
		if (area.empty())
			area = "(no area)";			// an answer, not a blank - the same rule as everywhere here

		byArea[area].push_back(n);
	}

	// ORDERED BY LOWEST ID, NEVER BY NAME, and this is the line that makes the numbers usable.
	//  Areas are TRANSLATED - a Japanese machine says it in Japanese where an English one says
	//  "Palette Menus" - so sorting by name renumbers the whole index when the UI language changes,
	//  and a caller who wrote down "area 3" would silently be pointed at something else. Ids do not
	//  move (the band is the only language-independent
	//  thing about an action).
	std::vector<std::pair<int32, std::string> > ordered;
	for (std::map<std::string, std::vector<int32> >::const_iterator it = byArea.begin();
		 it != byArea.end(); ++it)
	{
		int32 lowest = it->second[0];
		for (size_t k = 1; k < it->second.size(); ++k)
			if (it->second[k] < lowest)
				lowest = it->second[k];
		ordered.push_back(std::make_pair(lowest, it->first));
	}
	std::sort(ordered.begin(), ordered.end());

	std::ostringstream o;

	if (areaIndex < 0)
	{
		o << "action index: " << total << " actions in " << ordered.size() << " areas";

		if (mined > 0)
			o << "\n[!] " << mined << " id(s) are not counted here: 26996-27002 are the Character"
				 " panel's \"set\" flyout entries, and reading their state crashes InDesign. Only"
				 " their state has been measured as fatal, but this does not gamble with the rest.";

		// THE INSTRUCTION GOES WITH THE TABLE, not in a description read once. Whoever is looking
		//  at this is looking for a way in, and the next move is the whole reason the table exists.
		o << "\nPass a NUMBER back as area=<n> for one area's ids and names, or use range=lo-hi"
			 " once you know the band. NAMES ARE TRANSLATED AND THE NUMBERS ARE NOT: match on the"
			 " number, and on the id afterwards.";

		o << "\n#\tactions\tfirst\tlast\tarea";
		for (size_t i = 0; i < ordered.size(); ++i)
		{
			const std::vector<int32>& ids = byArea[ordered[i].second];
			int32 highest = ids[0];
			for (size_t k = 1; k < ids.size(); ++k)
				if (ids[k] > highest)
					highest = ids[k];

			o << "\n" << i << "\t" << ids.size() << "\t" << ordered[i].first << "\t" << highest
			  << "\t" << ordered[i].second;
		}

		out = o.str();
		return true;
	}

	if (static_cast<size_t>(areaIndex) >= ordered.size())
	{
		std::ostringstream bad;
		bad << "there is no area " << areaIndex << ". Call this with no area at all to see the"
			   " list; there are " << ordered.size() << ", numbered 0 to " << (ordered.size() - 1)
			<< ".";
		out = bad.str();
		return false;
	}

	const std::string& name = ordered[static_cast<size_t>(areaIndex)].second;
	std::vector<int32> ids  = byArea[name];
	std::sort(ids.begin(), ids.end());

	o << "area " << areaIndex << ": \"" << name << "\" (" << ids.size() << " actions)";

	// NO enabled/checked HERE, DELIBERATELY. Those come from UpdateActionStates, and asking for
	//  them over a whole area would put this call back on the road that crashes. List() with a
	//  range is where state is read, and the band printed below is exactly what it wants.
	o << "\n(ids and names only - for enabled/checked ask range=" << ids[0] << "-"
	  << ids[ids.size() - 1] << ", which reads state and is the call that must stay bounded.)";

	const size_t kMaxRows = 300;
	o << "\nid\tname";
	for (size_t i = 0; i < ids.size() && i < kMaxRows; ++i)
		o << "\n" << ids[i] << "\t" << ShownName(mgr->GetActionName(ActionID(ids[i])));

	if (ids.size() > kMaxRows)
		o << "\n[!] " << (ids.size() - kMaxRows) << " more in this area are not shown. Ask for a"
			 " range to see them: what is cut is said rather than dropped in silence.";

	out = o.str();
	return true;
}


namespace
{
	/** ASCII lower case - the rest (Japanese) has no case to fold. */
	std::string LowerAscii(std::string text)
	{
		for (size_t i = 0; i < text.size(); ++i)
			if (text[i] >= 'A' && text[i] <= 'Z')
				text[i] = static_cast<char>(text[i] - 'A' + 'a');
		return text;
	}
}


bool KIDMCPUIActionQuery::Match(const std::string& words, std::string& out)
{
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	if (mgr == nil)
	{
		out = "the action manager could not be reached, so nothing can be matched";
		return false;
	}
	std::vector<std::string> wanted;
	{
		std::istringstream in(LowerAscii(words));
		std::string word;
		while (in >> word)
			wanted.push_back(word);
	}

	// THE SAME WALK AS Index: every action, NO STATE READ, the mined seven skipped untouched (IKIDMCPActionQuery.h).
	std::vector<std::pair<int32, std::pair<std::string, std::string> > > found;		// id, (name, area)
	int32       mined = 0;
	const int32 total = mgr->GetNumActions();
	for (int32 i = 0; i < total; ++i)
	{
		const ActionID id = mgr->GetNthAction(i);
		const int32    n  = id.Get();
		if (IsMinedAction(n))
		{
			++mined;
			continue;
		}
		const std::string name = DisplayName(mgr->GetActionName(id));
		const std::string folded = LowerAscii(name);
		// THE KEY AS WELL AS WHAT IT IS TRANSLATED TO (2026-11-01, used for real: "fit page" found nothing on a Japanese InDesign, while what the name holds before it is translated is "Fit Page In Window" - 2870 of 2949 differ). An action is found by the
		//  same words on an InDesign in any language.
		PMString keyName(mgr->GetActionName(id));
		keyName.SetTranslatable(kFalse);
		const std::string key = WithoutMnemonics(keyName.GetUTF8String());
		const std::string foldedKey = LowerAscii(key);
		bool all = !wanted.empty();
		bool inShown = true;
		for (size_t k = 0; k < wanted.size() && all; ++k)
		{
			const bool shown = folded.find(wanted[k]) != std::string::npos;
			inShown = inShown && shown;
			all = shown || foldedKey.find(wanted[k]) != std::string::npos;
		}
		if (!all)
			continue;
		std::string area = DisplayName(mgr->GetActionArea(id));
		if (area.empty())
			area = "(no area)";
		found.push_back(std::make_pair(n, std::make_pair(ShownName(mgr->GetActionName(id)) + (inShown ? std::string() : " [" + key + "]"), area)));
	}
	std::sort(found.begin(), found.end());

	std::ostringstream o;
	o << "actions whose name holds \"" << words << "\": " << found.size() << " of " << total;
	if (mined > 0)
		o << " (" << mined << " not looked at: 26996-27002, whose state crashes InDesign when read)";
	if (found.empty())
	{
		o << "\nnone - try fewer or shorter words (every word must be in the name as the UI shows it, or in its English key; case does not count).";
		out = o.str();
		return true;
	}
	o << "\n(enabled and checked: range=<id>-<id>. To press: invoke_action.)";
	const size_t kMaxRows = 200;
	o << "\nid\tname\tarea";
	for (size_t i = 0; i < found.size() && i < kMaxRows; ++i)
		o << "\n" << found[i].first << "\t" << found[i].second.first << "\t" << found[i].second.second;
	if (found.size() > kMaxRows)
		o << "\n[!] " << (found.size() - kMaxRows) << " more are not shown - add a word: what is cut is said rather than "
			 "dropped in silence.";
	out = o.str();
	return true;
}


namespace
{
/** A name without the accelerator a Japanese UI shows after it: "Layer(&L)" reads "Layer(L)" once the & is gone, and
	"Export(&E)..." "Export(E)..." - the "(L)" is no part of the name (app.kesPlugInDetails' lists, 2026-11-25). */
std::string WithoutTrailingAccelerator(std::string s)
{
	const bool dots = s.size() > 3 && s.compare(s.size() - 3, 3, "...") == 0;
	if (dots)
		s.erase(s.size() - 3);
	const size_t n = s.size();
	if (n >= 4 && s[n - 1] == ')' && s[n - 3] == '(' && ::isalnum(static_cast<unsigned char>(s[n - 2])))
		s.erase(n - 3);
	return dots ? s + "..." : s;
}
}

/* UiByPlugIn
	(2026-11-25, app.kesPlugInDetails) Every action and panel by the plug-in that owns it. THE COMPONENT IS MADE, NOT RUN: the action
	manager makes the same object whenever a menu item or key is used; here it is asked for its class alone - no state is read,
	nothing performed (measured 2026-11-25 with a probe: 2,985 actions, every one with a component, 7 ms). The seven mined ids
	are skipped as everywhere in this file. A panel's view is the one the panel manager holds (GetPanelFromWidgetID). */
bool KIDMCPUIActionQuery::UiByPlugIn(std::vector<std::pair<uint32, std::string>>& menus, std::vector<std::pair<uint32, std::string>>& panels)
{
	menus.clear();
	panels.clear();
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	IObjectModel* const model = ::GetObjectModelInstance();
	if (mgr == nil || model == nil)
		return false;
	auto OwnerOf = [model](const IPMUnknown* object) -> uint32 {
		if (object == nil)
			return kInvalidPlugin.Get();
		InterfacePtr<IClassInfo> info(model->QueryClassInfo(::GetClass(object)));
		return info != nil ? info->GetOwnerComponent().Get() : kInvalidPlugin.Get();
	};

	const int32 total = mgr->GetNumActions();
	for (int32 i = 0; i < total; ++i)
	{
		const ActionID id = mgr->GetNthAction(i);
		if (IsMinedAction(id.Get()))
			continue;
		InterfacePtr<IActionComponent> component(mgr->QueryActionComponent(id));
		const uint32 owner = OwnerOf(component);
		if (owner == kInvalidPlugin.Get())
			continue;
		std::string area = DisplayName(mgr->GetActionArea(id));
		menus.push_back(std::make_pair(owner, (area.empty() ? std::string() : area + " > ") + WithoutTrailingAccelerator(ShownName(mgr->GetActionName(id)))));
	}

	InterfacePtr<IApplication> app(GetExecutionContextSession() != nil ? GetExecutionContextSession()->QueryApplication() : nil);
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr != nil)
	{
		const uint32 count = panelMgr->GetPanelCount();
		for (uint32 i = 0; i < count; ++i)
		{
			UID uid;
			ActionID action;
			WidgetID widget;
			PMString name;
			if (!panelMgr->GetNthPanelInfo(i, uid, &action, &widget, &name))
				continue;
			const uint32 owner = OwnerOf(panelMgr->GetPanelFromWidgetID(widget));
			if (owner == kInvalidPlugin.Get())
				continue;
			// The name on the Window menu: GetNthPanelInfo's own came back as a third party's untranslated key
			// ("KohakuNekotarou:0x1EA500kOtherPanelTitleKey" - seen 2026-11-25), the menu's is the words a person reads.
			// NAMED AS ITS ACTION IS (the Window menu item that shows it): the panel manager's names came back, for a third party's
			//  panel, as "<company>:<string key>" untranslated (KohakuNekotarou:0x1EA500kOtherPanelTitleKey - GetNthPanelInfo's and
			//  GetPanelMenuName's alike, and translating the key alone did not help - measured 2026-11-25), while the action manager's
			//  names of the same plug-in's actions read as words. The panel manager's name only when the panel has no action.
			std::string shown = mgr->IsValidAction(action) ? DisplayName(mgr->GetActionName(action)) : std::string();
			if (shown.empty())
				shown = DisplayName(panelMgr->GetPanelMenuName(action));
			if (shown.empty())
				shown = DisplayName(name);
			panels.push_back(std::make_pair(owner, WithoutTrailingAccelerator(shown)));
		}
	}
	return true;
}


// End, KIDMCPUIAction.cpp.
