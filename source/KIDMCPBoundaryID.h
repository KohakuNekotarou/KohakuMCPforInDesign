//========================================================================================
//
//  Kohaku MCP for Adobe InDesign: the strings and numbers BOTH halves have to agree on.
//
//  ***** ONE DEFINITION, TWO PLUG-INS. ***** The product's name, its author, its version and
//  the company node its menus hang under are read by KIDMCP (the model half) and by KIDMCPUI (the UI
//  half). Defined twice they drift, and the drift is invisible: two string tables translating
//  the same company key to different values leaves it undefined which one the menu shows.
//  So they live here, and both ID headers include this file.
//
//  KIDMCPUI including a header out of the model half IS the dependency direction: UI -> model,
//  never the other way. Same arrangement as another plug-in's code.
//
//========================================================================================

#ifndef __KIDMCPBoundaryID_h__
#define __KIDMCPBoundaryID_h__

#include "SDKDef.h"

// Company:
#define kKIDMCPCompanyKey	"KohakuNekotarou"	// Internal key used to build menu paths. This is a string-table KEY, not what a person sees: both tables map it to "Kohaku Plug-Ins", so the group reads Plug-Ins > Kohaku Plug-Ins > ... . Another plug-in/another plug-in/another plug-in/a test plug-in use the same key, which is what puts every Kohaku plug-in in one group.
#define kKIDMCPCompanyValue	"KohakuNekotarou"	// Company name displayed externally (the Missing Plug-in dialog).

// The product:
#define kKIDMCPProductName	"Kohaku MCP for Adobe InDesign"	// What a person reads: the About item, the About box, the dialog's title bar. THE one definition. No ":" and no bare "&".
// What the .rc files add to the product name in File Properties > Details: this source builds
// the scripts-only edition (KIDMCP_SCRIPTS_ONLY), and its two .pln files say so without being loaded.
#define kKIDMCPEditionSuffix	" (Scripts only)"
// The ExtendScript engine this plug-in runs every script in.
//
// HERE BECAUSE THE UI HALF NEEDS IT TOO. Cancelling a running script means finding its IScriptRunner, and
//  that interface is on the ENGINE's boss - the script MANAGER does not carry it. Engines are found by
//  name, so both halves have to agree on the name, so it belongs in the file they share.
#define kKIDMCPEngineName	"KohakuInDesignMCP"

#define kKIDMCPVersion		"0.3.16"		// The PRODUCT's version - the same number in both halves. It shows up in the About box, in both .rc FileVersion fields and in both PluginVersion resources. Not kSDKDefPluginVersionString: that is the SDK's own version (21.0.0.192), it says nothing about this plug-in, and rc.exe renders it as 21".0".0".192 because the macro carries quoting of its own. Measured on the first build, 2026-08-24. 0.1.0 = the first scripts-only prototype (2026-12-10); 0.1.1 = that edition after its bug and security review; 0.1.1.5 = the edition whose source was published (2026-12-11); 0.1.2 = text.kesPageReferences, missing glyphs judged as InDesign draws them, scraps that leave no file behind (2026-12-12); 0.1.2.5 = overset text InDesign must set to judge read in a copy of the database with everything of it set there, a trial that leaves every open document's modified state as it was (2026-12-12); 0.1.2.6 = kesMissingGlyphs a story's alone, read from the text set in its frames, a story that does not fit refused - built, not released (2026-12-13); 0.1.2.7 = that, with what the re-reading of the script functions' files found put right (2026-12-13); 0.2.0 = Python in the scripts-only edition (the language, app.kesDoPython - app.kmcpDoPython until then - and kesOnCommand), the command log there too and app.kesShowCommandLog() to open it (2026-12-13); 0.2.1 = InDesign's own window (app.kesWindowBounds, kesWindowState, kesRememberWindowPlace) and the person's recent actions (app.kesWatchActions, kesRecentActions, kesRepeatAction, kesAfterRecentActionsChange) in both editions, text.kesPageReferences in text order through footnotes and cells (2026-12-13); 0.2.2 = Python through InDesign's own app.doScript (ScriptLanguage.KES_PYTHON - from ExtendScript, UXP and COM, its last value as the DOM's), Python's app.doScript(function, ...) run by it as ExtendScript's is (every UndoModes), and app.kesWindowBounds refusing a box the window cannot have and putting the window back when placing fails (2026-12-14). 0.3.0 = the MCP edition on GitHub as a test before Adobe Exchange - the scripts-only edition ended with 0.2.2 - its own copyright and terms in the About box, the .rc files and the zip: the door on 8516, Connected following the client's subscriptions/listen stream (2026-12-15). 0.3.1 = what the re-checks of 0.3.0 found put right: a text another program copied is not pasted inside a call that came through the door (a picture and InDesign's own copy still are), what moved between calls is said (the Find/Change settings, the application's defaults), characters drawn as pink boxes are said on the answer, and Python names where an object that is not there was asked for (2026-12-15). 0.3.2 = what a fresh session's tryouts of 0.3.1 met put right: a table whose cells' strokes a script set no longer takes InDesign down when its values are read (a cell's stroke priority read as its number), mark finds a phrase in table cells and footnotes, dom gives a method's parameters their help and says which path handle shapes which segment, Adobe's crash reporter can be moved back onto the screen, a File handed back to Python answers fsName, and the paste guard refuses only what comes from the clipboard (a thread's frame kept with keep and put back took InDesign down, and a script's duplicate() of one came out empty, while another program's text was on the clipboard) (2026-12-15). 0.3.3 = what a fresh session's third tryout met put right: a save (save, save as, save a copy) inside a trial or a read is refused and said - it had written the file while the trial said every document read as before - and app.kesTaskStart() inside one raises; capture refuses a page it has not got and a resolution of 0 or less, where it drew page 1 or at the default; verify undo and redo refuse steps below 1 or past the history; File(path) in Python goes to InDesign as a file (Link.relink took it as a URI); keep puts threaded frames back threaded, undo_step nests inside a job's call, run_python's undo_name names the call's step, and read_python / read_extendscript run in a step of their own (2026-12-16). 0.3.4 = XPath reads what Find/Change's tree reads - the stories through the SDK (tables, footnotes, rubies, objects anchored in the text), the parent pages and a picture's resolution - and reads vertical text in its order on an English InDesign too (kesVertical); the tools proof (what a person would miss before printing) and dictionary (InDesign's own spelling, hyphenation and synonyms), and document action=export (WebP, TIFF, SVG); the ruby tool says when InDesign does not draw a ruby (a composer that is not Japanese); the door takes a list for an argument that may be one; the dom map marks the names a tool does (2026-12-16). 0.3.5 = Tell Me About New Versions (KMCP > Preferences, off until a person turns it on: GitHub's releases asked at most once a day, the column's title ends in New and its first item opens the download page); what an AI was not told, said - what still stands on the page in every answer's head and at a job's end, Japanese on its side in vertical text (the page watch and proof), a document closed between calls by another hand, task_diff naming a style's font and leading, Python's refusals with what would have worked; document new takes font=, the page size its turn joined or in Japanese (2026-12-16). 0.3.6 = hyperlink.kesAltText no longer corrupts InDesign's heap: from 21.5 InDesign's own HyperlinkChanges is longer than the SDK 21.0 header's 240 bytes and ChangeHyperlink read a flag past its end, so now and then it copied what the stack held into the hyperlink and a later export or close crashed (0xc0000374, after long runs) - the struct is built in zeroed room, so every field a later InDesign adds reads 'no change'; the tool review: text_focus, keep and dictionary retired to their kes names, three tools unlisted, the instructions lead to the kes names (2026-12-17). 0.3.7 = what InDesign skips reading an IDML, an INX or a snippet, said: app.kesCheckImport(file) reads one and keeps nothing and answers the lines, app.kesImportProblems lists the last reading's, a person who opens or places one InDesign skipped something of is warned (app.kesImportAlert = false turns it off) and an answer of the door's says it, InDesign's own export reads back with no line - this plug-in's enumerators named as InDesign's own are (Default, None, Normal, Unknown, Wavy, Fill, Stroke) take InDesign's codes, where they had made InDesign read its own IDML and snippets wrong while it was loaded (a condition not made, Default and Unknown refused); the seven findings of the three-MCP comparison put right (sql check_tamper, proof's items off the page, click_widget's step, run_python's report names, XPath @role, kesAki under Metrics, mark clear) and twenty Rust fixes from a review (2026-12-17). 0.3.8 = app.kesCheckImport renamed app.kesCheckFile - the name read as if it imported the file, and it reads it and keeps nothing (kesImportProblems and kesImportAlert keep theirs: they are about an import that happened); as=json for sql (query), xpath and document list - one object alone in the first text block, the head line and notes in a second - and list_modal_dialogs' JSON standing alone there too, where its head line had been put on top of it (2026-12-17). Not 0.3.7.1: Tell Me About New Versions reads a tag of three numbers only. 0.3.9 = no crash listing a wide band of actions (inspect_ui action=actions read the Character panel's actions' state); shorter answers; a new document's [No Paragraph Style] in the font asked for; and what a tryout and a crash test found - dom find reads Japanese DTP words as the DOM's English, sql paragraphs has page and page_offset, kesActualFont names the font in the interface's language, task_diff ADDED leaves a new style's defaults out, wait_for takes python or script without until, inf and NaN are refused from Python, the crash record names the DOM request in flight, and ping says the outside guard is kept as far as this plug-in can (2026-12-17). 0.3.10 = a task start for each document (a job across documents and a book's chapters: document.kesTaskStart / kesTaskEnd / kesTaskChanges / kesTaskStartStamp, the job's undo per document, a new start refused when this PC is short of memory, a document closed with its start said, the AI asked to ask about a backup as a job begins); what IDML reading skipped warned of during scripts and AI calls; KMCP > Preferences holds Remember KIDMCP Dialogs (2026-12-18). 0.3.11 = the name Kohaku MCP for Adobe InDesign (the menu column KMCP); task starts, stage 2 - no script of an AI on a document of the person's without its start, a document an AI call makes or opens taking its own as it appears, the request's name for the job (run_python request=...), each call of a job one undo step, task_diff putting first what the job's lines do not say, KMCP > History: Go to Start Task asking first for a start the AI took (Go Back / Show Where), the person's take-back said to the AI, KMCP > History: Take Back the Job over every document of it (verify action=undo job=true documents=all), Save a Copy at Each Task Start; items off a parent spread's pages named; a style's missing font named by proof and sql (2026-12-19). 0.3.12 = Save a Copy at Each Task Start finished - one copy a request (a document the request closes and opens again keeps the copy of before it), a book's work that saves a closed chapter said and the chapter's file copied first (SAVED WITH NO TASK START), not said of a document the same call made, the copy's own commands and its line in Open Recent not counted as the call's, the copy of a document an AI call opens named in the answer, a document on a file server past 260 characters (2026-12-19). 0.3.13 = a call's answer says what its commands touched, once, and every value is read at the job's end alone (task_diff, in three parts a call can ask for one by one: looks, stories, everything else); a task start is never let go uncompared; Verify Every Change left the menu; the answers audited line by line - a writing call's answer is about 0.4 of what it was (2026-12-20). 0.3.14 = an explanation is said to a client once, then in brief - again after 40 of its calls, and from ping full=true on (the answers' own engine, in Rust: rust/kid-answer); an object's id one way in an answer (Rectangle 229); document.save() inside a trial refused before InDesign's Save As dialog for a document never saved; proof finds text frames laid over one another; sql names a table's columns when one asked for is not there; changes that say the same thing on one line, an invisible character named, no traceback over a top-level error's own line (2026-12-20). 0.3.15 = after the third benchmark: task_diff's stories part reads what stands in a story's text - footnotes, notes and table cells (nested ones too), text variables, hyperlinks, cross-references and character styles - and a part left out says what stands in it; sql's paragraphs and runs hold the text of cells and footnotes; table.kesOverrides and cell.kesOverrides; an added PDF comment said by its kind and words; a book closed unsaved after its chapters closed is said, with the way to set it right; KMCP > Start Task Now retired; a JPEG or PNG export that would ignore the pages a script set refused before anything is written; inspect_ui actions match= names the DOM's names too; KMCP > MCP Settings > Sound When a Job Ends (none by default); the NEW marks set again, on the sub-menus that hold one too, and History: Take Back the Job back on the rebuilt menu (2026-12-21). 0.3.16 = a switch that carries the NEW mark shows its tick again - its picture is a tick over the tag while it is on, chosen as the column is built and put right just before its sub-menu opens; a page item's JPEG or PNG export (rectangle.exportFile) is no longer refused by the page-range guard, which asks a document's export only (2026-12-21).
#define kKIDMCPAuthor		"KohakuNekotarou"	// Author, for the About box.
#define kKIDMCPCopyright	"Copyright (c) 2026 KohakuNekotarou"	// The About box and both .rc files: this plug-in's own line, not the SDK's (which says Adobe's).

// The model half's internal name and PluginID.
//
// ***** THESE ARE HERE BECAUSE THE UI HALF HAS TO NAME THEM. ***** KIDMCPUI declares a
//  PluginDependency on the model half (KIDMCPUI.fr), which spells out the plug-in it cannot work
//  without - by ID and by name. Both halves therefore have to know the same two values, so they
//  are defined once, here.
// The dependency is ONE-WAY: UI -> model. The model half must never name KIDMCPUI's PluginID.
#define kKIDMCPPluginName	"KohakuMCPforInDesign"		// Internal name. It reaches exactly two places - the .rc InternalName, and the name half of KIDMCPUI.fr's PluginDependency, where kKIDMCPPluginID does the matching and this string is only what a person reads in the Missing Plug-in dialog. Renaming it is therefore safe HERE, and only here: this plug-in declares no PluginName resource and keeps no persistent data of its own in documents, so no saved file remembers the old spelling. A plug-in that persists data into documents (another plug-in does) must not follow this. Not the name of the file on disk - that is kKIDMCPFileName in KIDMCPID.h.

#define kKIDMCPPrefixNumber	0x1EA800			// Adobe registered the band 0x1EA800-0x1EA8FF to this product = 256 slots in every ID space, all the model half's (KIDMCPUI has a band of its own, 0x1EB700-0x1EB7FF). +128 to +255 held KIDMCPUI's IDs until 2026-11-06: the model declares no ActionIDs, so the old ones there (2009216 + N) stay unused - a keyboard shortcut set may still name them.
#define kKIDMCPPrefix		RezLong(kKIDMCPPrefixNumber)			// The unique numeric prefix for all object model IDs for the model half.
#define kKIDMCPStringPrefix	SDK_DEF_STRINGIZE(kKIDMCPPrefixNumber)	// The string equivalent of that prefix. String keys have to be unique across the whole application (guide vol2-12:71), so they carry the prefix.

DECLARE_PMID(kPlugInIDSpace, kKIDMCPPluginID, kKIDMCPPrefix + 0)

// ***** WHAT THE MENU-BAR COLUMN IS CALLED. BOTH HALVES WRITE THIS, SO IT LIVES HERE. *****
//
//  Exactly two things are shared, and only because both halves genuinely produce them:
//    - the MODEL half builds the token the column should currently carry (KIDMCPMenuBar.cpp)
//    - the UI half puts the starting one in its string table, and compares against it to decide
//      whether anything needs rebuilding (KIDMCPUIMenuBar.cpp)
//  Spelled twice they drift, and the drift shows as a column that renames itself the moment the
//  door opens.
//
//  EVERYTHING ELSE ABOUT THE COLUMN BELONGS TO THE UI HALF AND LIVES IN KIDMCPUIID.h - its
//   path, its position, the ActionIDs on it, where those sit within it: the UI half rebuilds the
//   column (IKIDMCPMenuBarState.h), and the model names none of them.
//   A shared header is for what both halves WRITE - not for what one half happened to need once.
//
//  ***** THE TITLE IS THE MESSAGE. ***** A column carries no ActionID, so nothing can rename it
//  the way SetNthActionName renames an item - its title is a TOKEN IN ITS OWN PATH. Changing it
//  means removing the column and adding it back under a different token, which is practical
//  rather than theoretical: MEASURED 2026-08-27 at 25ms per rebuild, with the new title on the
//  menu bar immediately.
//  A token the string table has no entry for is displayed VERBATIM - which is what lets a
//   status be written straight into the path - so a runtime title must never contain ":" (it
//   separates path levels) or "&" (it marks the mnemonic letter).
//
//  "KMCP", AND NO LONGER: this sits on the menu bar permanently, and a Japanese menu bar wraps to a
//   second row when its columns are wider than the room left of the Application Bar.
//  AND ITS STATE IN WORDS SPACED AS A PERSON WRITES THEM (2026-12-18): "KMCP Not Connected", not "KMCP_NotConnected" -
//   the underscored spelling was read by a user as a string key InDesign had failed to translate. Each title is about
//   as wide as before (a space for the underscore).
#define kKIDMCPMenuBarName			"KMCP"
#define kKIDMCPMenuBarTitleKey		kKIDMCPStringPrefix "kKIDMCPMenuBarTitleKey"

//  THE TITLE THE COLUMN CARRIES BEFORE ANYTHING HAS HAPPENED, spelled once because BOTH halves
//   have to recognise it: the model RETURNS it for the closed state, and the UI half has to be
//   able to SPOT it, so that the "rebuild" it would otherwise do at start-up - which changes no
//   pixel - does not happen at all.
//  WHY THAT MATTERS - MEASURED 2026-08-29. The .fr declares the column under a string KEY that
//   the table renders as exactly these words. Identical on screen, unequal as strings: so the
//   first Rebuild believed it had work to do. It runs BEFORE the resource-driven registration has
//   installed the column, so its removal hit nothing and its adds made a second column - and when
//   the resources arrived the bar CARRIED EVERY ITEM TWICE, until the first real title change.
//  AND THE OBVIOUS FIX IS THE WRONG ONE. RemoveSubmenuAndChildren matches the path AS
//   REGISTERED, not as displayed: starting the UI's token from this literal instead of the key
//   leaves the .fr's key-path column alone, and opening the door then makes TWO columns.
//   => This constant is for RECOGNISING the state, never for addressing the menu.
#define kKIDMCPMenuBarClosedTitle	kKIDMCPMenuBarName " Off"

//  THE TWO TITLES WHILE THE DOOR IS OPEN. Spelled here because both halves need
//   them: the model RETURNS one of them, and the UI half has to be able to REMOVE a column
//   registered under either (KIDMCPUIMenuBar.cpp clears every path the column can be at).
//   "Connected" is decided by KIDMCPClientWatch - the client's PROCESS is alive and it holds an
//   event stream - not by the stream alone (that header says why).
#define kKIDMCPMenuBarNotConnectedTitle	kKIDMCPMenuBarName " Not Connected"
#define kKIDMCPMenuBarConnectedTitle	kKIDMCPMenuBarName " Connected"

//  THE TITLE WHILE THE CLIENT IS DRIVING INDESIGN ("Operating"):
//   a tool call is running, or one ended less than KIDMCPMenuBar::kTestingWindowMs
//   ago. No ":" and no "&" in it (the rule above). It changes when the testing STARTS and when it ENDS, never per call
//   or per second - the 08-30 "_Working_<N>s" record (KIDMCPMenuBar.h) is why.
#define kKIDMCPMenuBarOperatingTitle	kKIDMCPMenuBarName " Operating"

//  THE COLUMN TAKEN OFF THE MENU BAR - for a screenshot or a recording of a plug-in at work, where
//   "KMCP Operating" is no part of the picture. NEVER SHOWN:
//   the model half answers it only while title own_ui='hide' holds (KIDMCPMenuBar::SetColumnHidden), and the UI half
//   clears the column on it and adds nothing back - and hides the Blue Pencil's slot in the toolbox with it
//   (KIDMCPUIMenuBar.cpp). Spelled here because both halves need it; no ":" and no "&" in it, so a UI half older than
//   this, which would put it on the bar, still shows a legal title.
#define kKIDMCPMenuBarHiddenToken		kKIDMCPMenuBarName "_Hidden"

//  (2026-12-16) WHAT EVERY TITLE BUT THE HIDDEN TOKEN CARRIES AT ITS END while Tell Me About New Versions knows a release
//   above this one whose page the person has not opened ("KMCP Off New" - KIDMCPVersionCheck.h). No ":" and no "&". The UI
//   half clears each title with it too, so a column left under one in SavedData does not stand beside the new.
#define kKIDMCPMenuBarNewSuffix			" New"

//  RETIRED TITLES. Nothing produces them: they are spelled here only so the UI half can still clear a column left
//   standing under one - the menu bar is kept in SavedData, so a column an older build added is still there when this
//   one starts. A Japanese title ("KMCP_" and the word for testing - as UTF-8 bytes, so the source's own encoding
//   cannot change it: titles travel as UTF-8, KIDMCPMenuBarState::GetTitleToken and the UI half's AsPath);
//   "KohakuMCP_ON", the open-door title until 2026-09-02; the three titles under the old name (until 2026-10-03); and the four spelled with "_" (until 2026-12-18).
#define kKIDMCPMenuBarRetiredTestingTitle	kKIDMCPMenuBarName "_\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88\xE4\xB8\xAD"
#define kKIDMCPMenuBarRetiredName			"KohakuMCP"
#define kKIDMCPMenuBarRetiredOnTitle		kKIDMCPMenuBarRetiredName "_ON"
#define kKIDMCPMenuBarRetiredClosedTitle		kKIDMCPMenuBarRetiredName "_OFF"
#define kKIDMCPMenuBarRetiredNotConnectedTitle	kKIDMCPMenuBarRetiredName "_NotConnected"
#define kKIDMCPMenuBarRetiredConnectedTitle	kKIDMCPMenuBarRetiredName "_Connected"
#define kKIDMCPMenuBarRetiredUnderscoreClosedTitle		kKIDMCPMenuBarName "_OFF"
#define kKIDMCPMenuBarRetiredUnderscoreNotConnectedTitle	kKIDMCPMenuBarName "_NotConnected"
#define kKIDMCPMenuBarRetiredUnderscoreConnectedTitle	kKIDMCPMenuBarName "_Connected"
#define kKIDMCPMenuBarRetiredUnderscoreOperatingTitle	kKIDMCPMenuBarName "_Operating"


// Missing plug-in: (see the ExtraPluginInfo resource in each half)
#define kKIDMCPMissingPluginURLValue	"https://github.com/KohakuNekotarou/KohakuMCPforInDesign"	// URL displayed in Missing Plug-in dialog
#define kKIDMCPMissingPluginAlertValue	"This document holds data of Kohaku MCP for Adobe InDesign, a free plug-in. You can get it at the address below."	// Message displayed in Missing Plug-in dialog

#endif // __KIDMCPBoundaryID_h__
