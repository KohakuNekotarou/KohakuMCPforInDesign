//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign - which pages a change touched or recomposed (2026-10-12).
//
//  WHAT THIS IS. The page half of the image comparison that stood here until 2026-10-12
//  (KIDMCPPixelRun), kept after the photographs went: the pages the command record names (with
//  every page a touched story runs onto - the re-flow), the pages of objects the change deleted,
//  and the pages the database dirtied while the script ran (KIDMCPDirtyWatch::ScriptWindow).
//  The photographs only ever looked at THOSE pages, so dropping them dropped no page from the
//  answer - only the claim "this page also LOOKS different" (2026-10-12: what gets redrawn is
//  known, so the image comparison was not needed).
//
//  "ON THE SAFE SIDE" IS THE RULE. A page named that did not really change costs a reader a
//  glance; a page left out reads as "nothing changed there" (more is fine, fewer is not -
//  2026-09-04). So the dirty set is used only when it can be trusted to name the pages,
//  and the answer says EVERY PAGE when it cannot: a dirtied layer (it changes every page and
//  names none), a dirtied page the layout does not hold (a master - every page using it changes).
//
//  MAIN THREAD ONLY - every line reaches the object model.
//
//========================================================================================

#ifndef __KIDMCPTouchedPages_h__
#define __KIDMCPTouchedPages_h__

#include "UIDRef.h"

#include <set>
#include <string>

namespace KIDMCPTouchedPages
{
	/** A page item's UID -> the page it sits on, or kInvalidUID when it sits on none.

		CALLED INSIDE THE COMMAND INTERCEPTOR (KIDMCPCmdWatch), before the command runs: an object a
		 command is about to DELETE cannot be placed afterwards. Also called by the dirty watch, with
		 whatever the database dirtied - a swatch, a style - so nothing is assumed to be a page item.
		TWO ROUTES, another plug-in's shape: ITextUtils::GetPageUIDRef for a text
		 column, IHierarchy + ILayoutUtils::GetOwnerPageUID otherwise - and both answers are checked
		 to be a kPageBoss, because GetOwnerPageUID returns the SPREAD when the item is on no page
		 (ILayoutUtils.h), and the page holding the MAJORITY of the area when it straddles two.
		AN ITEM NOT (YET) UNDER A SPREAD IS ASKED NOTHING: a command can name the object it is about
		 to build, and GetOwnerPageUID walked such a half-built hierarchy into an access violation
		 (2026-09-12). */
	UID PageOfItem(IDataBase* db, UID uid);

	/** "u10e" -> 0x10e: the key KIDMCPCmdWatch writes (`"u" << std::hex << uid`), read back. Hex -
		read as decimal it names a different real object. */
	bool UidFromKey(const std::string& key, UID& out);

	/** What a spline or a group IS to a person, in the scripting DOM's words - "TextFrame", "Group", "GraphicLine",
		"Rectangle", "Oval", "Polygon", "PageItem" - or "" when uid is neither (2026-10-12, the touched report).
		THE DOM'S OWN CLASS (IScript::GetObjectInfo, 2026-12-17): it is kept with the item - a rectangle rounded or
		 plotted into is still a Rectangle - so the path cannot tell it; the path is read only where the DOM names nothing.
		 Main thread. Also called by the command interceptor, on first sight of an object it
		 has placed - the only moment a deleted object can still be asked. */
	std::string ShapeWord(IDataBase* db, UID uid);

	/** The label scripts and the Script Label panel set, or "".
		READ THROUGH IScript, NOT IScriptLabel: a page item carries IScript (which derives from IScriptLabel), and the
		 first live run (2026-10-12) asked IScriptLabel and printed no label for frames a script had labelled T1 and R1.
		 IScript::GetTag() reads the "Label" key (IScriptLabel::kDefaultScriptLabelKey - publiclib CScript.cpp), the
		 same key INX writes as <KeyValuePair Key="Label">; another plug-in's code reads its own key through IScript too. */
	std::string LabelOf(IDataBase* db, UID uid);

	/** What a person calls a story: the label of the frame it starts in, or "". (2026-11-01: "Story 320: pointSize" named nothing anybody knew. A story's own label is nobody's.) Main thread. */
	std::string LabelOfStory(IDataBase* db, UID story);

	/** A page item's NAME - pageItem.name, what the Layers panel shows and itemByName() finds - or, for a story, its first
		frame's; "" when it has none. (2026-11-03, the usability round: run_extendscript expect=["A", "R"] for a frame named A and
		a rectangle named R reported both NOT EXPECTED and "nothing of that name touched" - expect knew labels, not names.) */
	std::string NameOf(IDataBase* db, UID uid);

	/** The page item a story's first frame stands in - its frame's spline, or the path its text runs on - or kInvalidUID (a
		story in no frame, or what is no story). Main thread. */
	UID HolderOf(IDataBase* db, UID story);

	/** Who was watching what the script dirtied. Three states, not a bool: "nobody watched" and
		"a person had armed the watch by hand" used to print the same sentence (2026-09-04). */
	enum WatchState
	{
		kNoWatch = 0,		///< nobody watched; the command record is all there is
		kForeignWatch,		///< a watch armed BY HAND was running, so this call left it alone
		kOwnWindow			///< this call watched the script itself (KIDMCPDirtyWatch::ScriptWindow)
	};

	/** Hands Describe the pages the script dirtied - measured over the script alone, closed before
		anything else of the call ran. Consumed by the next Describe: a later call that watches nothing
		must not inherit this one's pages.
		@param pages IN raw page UID values, as ScriptWindow::Pages() gives them.
		@param blockingClass IN a dirtied class that does not name the pages it affects (a swatch redefined), or 0.
		@param db IN the database those UIDs are in - never assumed to be the front document's.
		@param blockingUid IN the first object of that class the window saw - so that the answer names the object, not a
			   class number (2026-10-13) - or 0.
		@param moreBlocking IN the other classes that would have refused the set too, each once. */
	void SetScriptDirtyPages(const std::set<uint32>& pages, WatchState watch, uint32 blockingClass,
							 IDataBase* db, uint32 blockingUid = 0,
							 const std::set<uint32>& moreBlocking = std::set<uint32>());

	/** Notes the front document's pages, in order, BEFORE a script runs (2026-10-13) - each with its label, its label
		with the section's prefix, its section's marker, its side of the spread and its section - so that the next
		Describe can say which pages the call added, removed or moved, AND WHICH IT RENUMBERED OR TURNED TO THE OTHER
		SIDE: a section made, edited or removed and a page put in or taken out change those pages' numbers - drawn where
		an auto page number stands - and nothing dirties them, so until this every such call answered "EVERY page may
		have changed". Main thread. Consumed by the
		next Describe, which says nothing about it when the front document is another one by then. */
	void NotePagesBefore();

	/** The pages this call touched or recomposed, in one or two lines - for the front document.

		THE PAGES WITH NO CHANGED OBJECT ON THEM ARE NAMED APART when objectPages is given - the image
		 comparison's "PIXELS ONLY" (KIDMCPCrossCheck until 2026-10-12), now from the command record and the
		 dirty set: re-flow, or a change no named object on that page carries (a style's contents, a
		 master item, the page itself, stacking order).
		@param out OUT the lines; never empty when true is returned.
		@param sinceMark IN the command record's mark taken before the change (KIDMCPCmdWatch::Mark). Not
		       KIDMCPCmdWatch's whole record: a watch armed by hand holds what the user did before this call.
		@param objectPages IN (optional) the pages the objects the call's commands named stand on - ordinals,
		       1-based in document order, as KIDMCPVerify::TouchedReport fills them (until 2026-10-12 the
		       structural comparison's changed pages, KIDMCPVerify::DiffAgainstClone - gone with the clone route).
		@param withoutObjects OUT (optional) how many touched pages have no changed object on them.
		@param everyPage OUT (optional) true when the answer is "every page may have changed" rather
		       than a list: a dirtied layer, a master page touched or dirtied, or a script that switched
		       documents (re-flow in this one was then not measured) - wherever the image comparison
		       used to photograph every page.
		@return false when there is no front document, with `out` saying so. */
	bool Describe(std::string& out, size_t sinceMark, const std::set<int>* objectPages = nil,
				  size_t* withoutObjects = nil, bool* everyPage = nil);
}

#endif // __KIDMCPTouchedPages_h__

// End, KIDMCPTouchedPages.h.
