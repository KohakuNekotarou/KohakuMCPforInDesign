//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP)
//
//  The ledger of marks: what the client has pointed at, per open document, in memory only.
//
//  WHAT A MARK IS FOR - what the client means, told to the person on the layout screen (2026-09-05):
//  a finding - a doubtful phrase, an inconsistent spelling, the wrong picture - put ON THE LAYOUT
//  SCREEN where the person is already looking, instead of only in a report they have to map back
//  by hand.
//
//  NOTHING HERE TOUCHES THE DOCUMENT. The two adornments that draw from this ledger are
//  registered on the SESSION (a global text adornment service, and the session's global page item
//  adornment list), so nothing is attached to any page item, nothing enters the .indd, nothing is
//  undoable and verify says - correctly - that nothing happened. The ledger is the whole state.
//
//  THE KEY IS THE DATABASE POINTER - AND FOR THE MARKS THAT PRINT, THE DOCUMENT'S IDENTITY AS WELL
//  (2026-11-10). Most marks are SCREEN ONLY: the adornments refuse kPrinting/kPreviewMode for them,
//  so their only reader is the main thread drawing the real database. A mark made with kmcpPrints
//  (Mark::fPrint) is drawn into what is printed and exported as PDF too, and an asynchronous export
//  draws on a background thread from a CLONED database whose pointer never matches.
//  So the export's own thread is told which clone it
//  exports (SetExportClone - the PDF export setup events, as another plug-in takes them) and finds that clone's
//  document here once, by its file, or by its xmp.did when it has never been saved (kept on the main
//  thread when a printing mark is added: a thread reads only a database of its own).
//  What a pointer key needs besides is to be dropped before the address is reused
//  - ForgetDocument, called at kBeforeCloseDoc.
//
//  LOCKED. GetCouldDraw/GetIsActive are called on whichever thread is composing, and a background
//  export draws from here. Every read below takes the mutex; the hot path tests AnyMarks() - a
//  bool16 written under the lock - before taking it, the order another plug-in settled on.
//
//========================================================================================

#ifndef __KIDMCPMarkStore_h__
#define __KIDMCPMarkStore_h__

#include <string>
#include <vector>

#include "PMPoint.h"
#include "PMRect.h"
#include "UIDRef.h"				// UID
#include "TextRange.h"			// TextIndex

#include "KIDMCPMarkRanges.h"	// Style
#include "KIDMCPMarkMotion.h"	// Window - when a place is drawn (mark add draw_ms, 2026-11-02)

class IDataBase;
class IWaxRun;

namespace KIDMCPMark
{
	/** Milliseconds of a steady clock - what every Window and fade time is measured on. */
	KIDMCPMarkMotion::Ms NowMs();

	/** How long a mark takes to fade once its time is up (mark add seconds). */
	const KIDMCPMarkMotion::Ms kFadeMs = 600;

	/** An RGB colour, 0-255. The default is the wash's pale yellow. */
	struct Color
	{
		uint8 fR, fG, fB;
		Color() : fR(255), fG(224), fB(102) {}
		Color(uint8 r, uint8 g, uint8 b) : fR(r), fG(g), fB(b) {}
	};

	/** A stretch of one story. */
	struct TextSpan
	{
		UID			fStory;
		TextIndex	fFrom;
		TextIndex	fTo;			// one past the last
		KIDMCPMarkMotion::Window	fDraw;	// when it is swept on (draw_ms); none = whole from the start
		std::string	fFocus;		// (2026-11-07 night) the text focus that follows it (KIDMCPTextFoci, a reserved name); "" = it stays put
		TextSpan() : fStory(kInvalidUID), fFrom(0), fTo(0) {}
	};

	/** A rectangle on one spread, in SPREAD coordinates. */
	struct RectSpan
	{
		UID		fSpread;
		PMRect	fRect;
		KIDMCPMarkMotion::Window	fDraw;	// when its frame or ring is drawn
		RectSpan() : fSpread(kInvalidUID) {}
	};

	/** A free-hand stroke on one spread, in SPREAD coordinates - what the blue pencil records
		(2026-09-06). THE "SEQUENCE OF SHAPES" spec 2026-09-05 section 7b RESERVED: the page adornment
		draws it as a polyline, badge and label at its LAST point (where the hand stopped). */
	struct StrokeSpan
	{
		UID						fSpread;
		std::vector<PMPoint>	fPoints;
		KIDMCPMarkMotion::Window	fDraw;	// when it is drawn along (the client's drawings only; the person's are drawn by hand)
		StrokeSpan() : fSpread(kInvalidUID) {}
	};

	/** Where a mark's badge and label stand (2026-12-15, KIDMCPMarkPlace.h). */
	enum LabelPlace
	{
		kLabelAtTarget = 0,	// the target's top-left (a ring's start) - the adornments' own place
		kLabelGiven,			// where the caller put it (mark add label_at)
		kLabelNear,			// moved by the tool beside the target, on the page, with a short arrow
		kLabelMargin			// moved by the tool into the margin beside the page, on the pasteboard
	};

	/** One finding. It may name several places (fSpans/fItems/fRects/fStrokes together), all under one number. */
	struct Mark
	{
		int32					fNumber;		// 1-based per document; 0 until Add assigns it
		Style					fStyle;
		Color					fColor;
		int32					fOpacity;		// 0..100
		std::string				fLabel;			// drawn on screen (short)
		std::string				fNote;			// not drawn; returned by List
		std::string				fAuthor;		// who made it: the mark tool sets its own, "user" (the blue pencil), "script" (a script's marks)
		bool16					fHasLabelAt;	// label and badge stand at fLabelAt, with an arrow to the target
		PMPoint					fLabelAt;		// SPREAD coordinates
		UID						fLabelSpread;	// which spread fLabelAt is on
		LabelPlace				fLabelPlace;	// how fLabelAt was come by (kLabelAtTarget: there is none)
		bool16					fLabelNoArrow;	// kLabelMargin on a crowded spread: no arrow - the number alone at the target (KIDMCPMarkPlace step 4)
		std::string				fLabelWhere;	// where the tool put it, in words, for list ("just above it", "in the left margin ...")
		std::vector<TextSpan>	fSpans;
		std::vector<UID>		fItems;
		std::vector<RectSpan>	fRects;
		/** The PAGES the places above were on WHEN THE MARK WAS ADDED (KIDMCPMarkWhere::PagesOf) -
			what the Pages panel's red "!" is drawn from. Resolved once, not followed: a mark whose
			text later flows to another page keeps its "!" on the old one until it is re-added. The
			text side has no page of its own (the ledger is story + TextIndex), so this is the only
			place a page is remembered at all. */
		std::vector<UID>		fPages;

		// ---- the blue pencil's side (2026-09-06) ----
		std::vector<StrokeSpan>	fStrokes;		// the strokes the person drew (author "user")
		/** The client has dealt with this (mark done). Meaningful for the person's marks: drawn grey with a check. */
		bool16					fDone;
		/** Global order of adding, across documents - what "new since your last call" is measured by. */
		int32					fSeq;
		/** The characters the stroke touched, as UTF-8 - the text the client reads (KIDMCPPencilResolve). */
		std::string				fTouchedText;
		/** The resolver's instrument (KIDMCPPencilResolve::Result::fTrace): the stroke's box and the
			nearest line, so a "0 characters" reads as a distance. Printed by mark list. */
		std::string				fResolveTrace;

		// ---- the client's own drawings (mark add path, 2026-09-06 evening) ----
		/** No numbered badge: a drawing is a picture, not a finding with a number on it. The label, when
			given, is still written at the last point. */
		bool16					fNoBadge;
		/* (fFill and fTone - a drawing closed into a face, laid solid or as a screen tone - went on 2026-10-13, in the
		    tidy-up.) */
		/** Dash lengths in pt, on/off alternating ("6,4"); empty = solid. */
		std::vector<double>		fDash;
		/** A caption: words at a place of their own - not the label at the last point. Empty = none.
			fCaptionAt is in SPREAD coordinates on fCaptionSpread. One size for every word on the
			layout (KIDMCPMarkDraw::LabelPt); the caption's own size went on 2026-09-06 with it. */
		std::string				fCaption;
		PMPoint					fCaptionAt;
		UID						fCaptionSpread;

		// ---- for a recording (mark add draw_ms / seconds, 2026-11-02 - KIDMCPMarkMotion.h) ----
		/** When each of fItems is framed or ringed, one per item; shorter than fItems = the rest whole from the start. */
		std::vector<KIDMCPMarkMotion::Window>	fItemDraw;
		/** When the caption is written, a letter at a time. */
		KIDMCPMarkMotion::Window	fCaptionDraw;
		/** When the whole mark starts to fade (NowMs); 0 = it stays until cleared. Gone kFadeMs later - dropped from the ledger
			by the fade timer (KIDMCPMarkStore.cpp), as a clear of its number would. */
		KIDMCPMarkMotion::Ms		fFadeAt;

		// ---- paper and PDF (kmcpMark's kmcpPrints, 2026-11-10) ----
		/** Drawn into what is printed and exported as well as on the screen - as the output is made, so the document
			still holds nothing of it. There it is whole and unfaded, translucent as on screen (KIDMCPMarkDraw::OutputDraw).
			A script's marks carry this; the person's strokes and the client's marks print by the menu's switch (PrintPencil). */
		bool16					fPrint;

		// ---- the client drawing as the person's pencil (mark add author=user, 2026-12-15 - a TEST BUILD's only) ----
		/** A stroke of the person's kind (author "user") that the CLIENT drew, to test what a person's note sets off - a test build
			(KIDMCP_DIAG) draws it; a shipping build never sets this. Everything else about it is the person's kind; list and the
			notice say whose hand it was, so a test stroke is never read as the person's request. */
		bool16					fByClient;

		// ---- the undo step it shows (2026-12-20 - a tryout: a mark of a change still said "Changed: a -> b" after Undo) ----
		/** A client's mark on what one of this server's calls changed follows that call's undo step (NoteCallChanged): the step's
			place in the document's undo history counted from the oldest held (1 = the oldest), and its name as the history gives
			it. 0 = it follows none - a mark on something no call changed, the person's, a script's. */
		int32					fStepPos;
		std::string				fStepName;
		/** That step is on the redo side - Edit > Undo took it back: the mark is not drawn until a Redo brings the step back, and
			for good when a new step threw the redo side away (fStepGone). Listed all the same, so it can be cleared. */
		bool16					fStepUndone;
		bool16					fStepGone;

		Mark() : fNumber(0), fStyle(kWash), fOpacity(35), fAuthor(),
				 fHasLabelAt(kFalse), fLabelSpread(kInvalidUID), fLabelPlace(kLabelAtTarget), fLabelNoArrow(kFalse), fDone(kFalse), fSeq(0),
				 fNoBadge(kFalse),
				 fCaptionSpread(kInvalidUID), fFadeAt(0), fPrint(kFalse), fByClient(kFalse),
				 fStepPos(0), fStepUndone(kFalse), fStepGone(kFalse) {}
	};

	// ---- writers (main thread) ----------------------------------------------------------------

	/** Adds a mark, assigns its number, repaints the document. A client's mark on an object or a story one of this server's
		calls changed follows that call's undo step (fStepPos). @return the number, 0 when db is nil. */
	int32 Add(IDataBase* db, const Mark& mark);

	/** (2026-12-20) What one call of this server changed in a document - the UIDs of the objects and stories its answer names
		as touched or made - kept with the undo step the call left on top of the document's history (named "KMCP..."), so that
		a client's mark added on one of them later follows that step (Add). Main thread, once the call's step has ended. */
	void NoteCallChanged(IDataBase* db, const std::vector<UID>& changed);

	/** (2026-12-20) An operation of the undo history ended (KIDMCPCommandEvents' history observer, main thread): a mark that
		follows a step is hidden while the step is undone, drawn again when a Redo brings it back, and hidden for good when a
		new step threw it away. Reads nothing while no document has a call's step kept. */
	void HistoryMoved(bool redoTold = false);	// redoTold: the history's +36 (a redo - told once however many steps)

	/** The name of the undo step mark `number` follows; "" for none (mark add says it). */
	std::string StepOf(IDataBase* db, int32 number);
	/** Adds more places to an existing mark: only fSpans/fItems/fRects of `more` are taken.
		@return false with `why` when the number names nothing in this document. */
	bool AddToGroup(IDataBase* db, int32 number, const Mark& more, std::string& why);

	/** Every mark of this document, in number order. */
	void List(IDataBase* db, std::vector<Mark>& out);

	/** Removes the marks numbered in `numbers` (or ALL of the given author's when it is empty)
		whose author is `author` - "user", "script", the mark tool's own, or "all".
		THE MARK TOOL PASSES ITS OWN UNLESS TOLD OTHERWISE: what a person drew is theirs to erase
		 (Shift+click with the pencil), and a client clearing its own findings must not take the
		 person's instructions with them.
		The numbering restarts at 1 only when the document is left with no mark at all, so that
		clearing one finding never renumbers the others a report already names - and not even then
		while the Blue Pencil's undo still holds numbers (SetUserAlive). @param restarted OUT, when
		given: whether it did restart - the mark tool says so only then (2026-10-12: it said it
		whenever no mark was left). @return how many went. */
	int32 Clear(IDataBase* db, const std::vector<int32>& numbers, const std::string& author, bool* restarted = nil);

	/** Sets fDone on the numbered marks - "the client has dealt with this". Numbers that name nothing
		come back in `unknown`. @return how many were set (an already-done one counts). Repaints:
		a done stroke is drawn grey with a check. */
	int32 MarkDone(IDataBase* db, const std::vector<int32>& numbers, std::vector<int32>& unknown);

	/** Arrows on or off for every label the tool put in the margins of `spread` (kLabelMargin) - off once the spread holds more of
		them than anybody follows by arrow (KIDMCPMarkPlace step 4). Returns how many changed; repaints when any did. */
	int32 SetMarginArrows(IDataBase* db, UID spread, bool16 arrows);

	/** The person's marks not yet delivered to the client, oldest first - every tool answer prints
		them once as "BLUE PENCIL: N new". @param advance IN true moves the delivered watermark past
		them, so the next call reports only newer ones.
		NO INDESIGN OBJECT IS TOUCHED (the label is copied), so this is safe from the listening
		 thread, where most answers are assembled. */
	struct NewMarkRef
	{
		IDataBase*	fDb;
		int32		fNumber;
		int32		fSeq;
		std::string	fLabel;
		bool16		fByClient;		// the client drew it (mark add author=user) - the notice says so (2026-12-15)
		NewMarkRef() : fDb(nil), fNumber(0), fSeq(0), fByClient(kFalse) {}
	};
	void PencilNews(std::vector<NewMarkRef>& out, bool advance);

	/** How many of the person's marks exist across the open documents, and how many are done. */
	void UserMarkCounts(int32& total, int32& done);

	/** The ONE alive user mark whose stroke's bounding box, grown by `tolerance`, contains the
		point on that spread - what the pencil's Shift+click is aimed at. The most recently added
		wins when several overlap. Finds only: erasing is the undoable command's job
		(IKIDMCPPencilUndo.h). @return its number, or 0 when the point is on none. */
	int32 FindUserMarkAt(IDataBase* db, UID spread, const PMPoint& spreadPoint, const PMReal& tolerance);

	/** THE BLUE PENCIL'S UNDO, SEEN FROM THE LEDGER (IKIDMCPPencilUndo.h, 2026-09-06): the numbers
		of the person's marks that are ALIVE in this document, as the snapshot interface on kDocBoss
		holds them - told here on every change and on every Undo/Redo. A user mark whose number is
		not in the set is HIDDEN: drawn nowhere, listed nowhere, counted nowhere, and not under the
		eraser - but its geometry stays, which is what lets Redo bring it back. Until the first call
		for a document nothing is hidden, so a build whose AddIn failed to load shows the strokes
		(without undo) rather than losing them in silence. Repaints the layout; the Pages panel's
		"!" is the client's marks' alone (2026-09-06), so nothing there changes. */
	void SetUserAlive(IDataBase* db, const std::vector<int32>& alive);

	/** Repaints the document's windows (InvalidateViews) - the same repaint a new mark gets.
		PUBLIC FOR ONE REASON (2026-09-06 night): the repaint must NOT run inside the Blue Pencil
		command's transaction, nor inside the database's Undo/Redo. InvalidateViews rebuilds a spread
		layer's page-item cache, and that cache is a dirty on the layer object; a dirty inside an
		undoable transaction is snapshotted with it, and restoring it on Undo marks the document
		modified. Measured with app.kmcpDirty: six layers dirtied during the undo of a stroke whose
		repaint fell inside the transaction, none for one whose repaint fell outside. So the command
		changes the ledger only, and the repaint comes AFTER: after ProcessCommand for a forward
		stroke (KIDMCPPencilControl), and from the deferred, out-of-transaction follow-up after an
		Undo/Redo (KIDMCPPencilUndo::ScheduleUndoFollowup). */
	void RepaintDocument(IDataBase* db);

	/** The bounding box of a stroke's points, nothing added - each caller grows it by what it needs
		(the eraser's tolerance, the line's own width, the pencil's reach). false when there are none.
		(One copy since 2026-10-12: the ledger, KIDMCPMarkWhere and KIDMCPPencilResolve each had their own.) */
	bool StrokeBounds(const std::vector<PMPoint>& points, PMRect& out);

	/** Cuts a label at about fifteen full-width characters (45 UTF-8 bytes) on a character boundary;
		the rest goes to the note, and `said` says so for the answer (empty when nothing was cut).
		Here rather than in the mark tool so the pencil's dialog text takes the same cut. */
	void TrimLabel(std::string& label, std::string& note, std::string& said);

	/** The pencil tracker's own instrument (UI half, through IKIDMCPPencilControl::Trace): one line
		per press, the last few kept, for ping to print. The sprite it describes draws where no
		capture can see it, so this is the only way "did the line show while the button was down"
		reaches the client. Written on the main thread, read on the listening thread: under the lock. */
	void PencilTrace(const std::string& line);
	void PencilTraceLines(std::vector<std::string>& out);

	/** The peek (the Blue Pencil's Shift+Alt press, IKIDMCPPencilControl::Peek): raises or lowers
		KIDMCPMarkDraw's flag and repaints the document's windows, the same repaint a new mark gets,
		so the marks go and come back on exactly the windows they are drawn on. */
	void Peek(IDataBase* db, bool16 on);

	/** Drops everything about a document that is closing. No repaint: the views are going. */
	void ForgetDocument(IDataBase* db);

	/** (2026-11-07 night) Every span of this document's marks that a text focus follows is set to where its focus is now - called
		after a text change, a do, an undo and a redo alike (KIDMCPTextEvents). Main thread only (the foci are read outside the
		ledger's lock). */
	void FollowFoci(IDataBase* db);

	/** Application shutdown: nothing draws or repaints after this. */
	void Shutdown();

	// ---- readers (any thread; the lock is taken inside) --------------------------------------

	/** The unlocked fast flag: is there any mark in any document? */
	bool16 AnyMarks();

	/** The same for the marks that print (Mark::fPrint, and with PrintPencil the person's and the client's) - what a draw for
		paper or a PDF tests first. */
	bool16 AnyPrintMarks();

	/** Does this document - or the document the clone this thread exports was found to be - hold a printing mark whose
		page-side piece is translucent (a frame or ring at 60%, a done stroke at half strength)? What decides whether an
		export declares transparency to the flattener (KIDMCPMarkPageAdornment.cpp). */
	bool16 HasTranslucentPrintPieces(IDataBase* db);

	/** Where those marks are: the pages their places were on when they were added (Mark::fPages) and the spreads their
		rectangles and strokes are recorded on - what an export puts on the transparency list, and no other spread
		(measured 2026-11-10 at PDF 1.3: with every spread on the list, a page with no mark came out with its RGB colours
		changed). Either may hold a UID more than once. */
	void TranslucentPrintPlaces(IDataBase* db, std::vector<UID>& pages, std::vector<UID>& spreads);

	/** KMCP > MCP Settings > Print Blue Pencil Marks (2026-11-10): while on, the person's strokes and the client's marks go into what is
		printed and exported too, as a script's marks made with kmcpPrints do. Off at every start - a switch left on would
		put a proof's notes into the next real export. Main thread. */
	void SetPrintPencil(bool16 on);
	bool16 PrintPencil();


	/** The database this execution context exports a PDF from, or nil when it exports none - told by the PDF export setup
		events (KIDMCPMarkPageAdornment.cpp: BeginExport and NewDocument set it, EndExport clears it; a cancelled export sends
		no EndExport, and the next BeginExport on the thread replaces what it left). An asynchronous export hands a CLONE, and
		this is where the clone's document is found in the ledger - once, on the export's own thread: by pointer (a synchronous
		export hands the document itself), by file, or by the xmp.did kept for a document never saved.
		ONLY THIS DATABASE IS EVER MATCHED BY IDENTITY. A document placed into another is opened from its file under a pointer
		 of its own and drawn into the host's output; matched by file it would carry its own marks into the host's PDF (another plug-in
		 measured that with its ticks). It is not the export's clone, so it finds nothing.
		A database found this way is handed the marks that print and no others, whole (PiecesForRun, PiecesForSpread). */
	void SetExportClone(IDataBase* db);

	/** Every page (UID) that carries at least one mark in this document - what the Pages panel's
		"!" is drawn on. Sorted, unique. */
	void MarkedPages(IDataBase* db, std::vector<UID>& out);

	/** The pieces of one wax run, as run-relative offsets. */
	struct RunPiece
	{
		Style		fStyle;
		Color		fColor;
		int32		fOpacity;
		int32		fNumber;
		bool16		fFirst;			// draw the badge/label at this piece
		TextIndex	fFrom, fTo;		// run-relative
		std::string	fLabel;
		bool16		fHasLabelAt;
		PMPoint		fLabelAt;		// spread coordinates, on fLabelSpread
		UID			fLabelSpread;
		bool16		fLabelNoArrow;	// the number alone here, no arrow (Mark::fLabelNoArrow)
		// a recording's motion (2026-11-02): how much of the character AT fTo is swept too (0..1), and how much of the mark is
		// left as it fades (1 = all). A mark still being swept has no fFirst: its badge and label come once it is drawn.
		double		fTail;
		double		fFade;
		// a text box (style box, 2026-11-07 - the marked text framed, one frame a line): the mark goes on before this
		// piece / after it on the SAME line, in the run before / after - so this piece's side there is not drawn, and the frame
		// reads as one across the runs a line's formatting splits it into.
		bool16		fOpenStart;
		bool16		fOpenEnd;
		RunPiece() : fStyle(kWash), fOpacity(35), fNumber(0), fFirst(kFalse), fFrom(0), fTo(0), fHasLabelAt(kFalse), fLabelSpread(kInvalidUID), fLabelNoArrow(kFalse),
					 fTail(0.0), fFade(1.0), fOpenStart(kFalse), fOpenEnd(kFalse) {}
	};
	/** @param whole IN true: every piece whole, as if drawn and not fading - for the ink bounds and GetCouldDraw, which declare
		where paint may land and must not shrink to a moment of a sweep (2026-11-02). false: as the clock has it now.
		FOR PAPER OR A PDF (KIDMCPMarkDraw::OutputDraw up on this thread, or the run is in the clone this thread exports):
		 only the marks that print, whole whatever `whole` says, and none that has gone by itself. */
	bool16 PiecesForRun(const IWaxRun* run, std::vector<RunPiece>& out, bool whole = false);

	/** The page-side pieces that may concern one spread: every item (the caller checks which spread
		the item is on now - the ledger does not remember, so a moved item is followed) and every
		rectangle recorded on that spread. */
	struct SpreadPiece
	{
		Style		fStyle;
		Color		fColor;
		int32		fOpacity;
		int32		fNumber;
		std::string	fLabel;
		bool16		fIsRect;
		UID			fItem;			// when !fIsRect
		PMRect		fRect;			// when fIsRect, spread coordinates
		bool16		fHasLabelAt;
		PMPoint		fLabelAt;
		bool16		fLabelNoArrow;	// the number alone at the box, no arrow (Mark::fLabelNoArrow)
		// the blue pencil's side (2026-09-06)
		bool16		fIsStroke;		// when true: fPoints is the polyline (spread coordinates); fItem/fRect unused
		std::vector<PMPoint> fPoints;
		bool16		fDone;
		std::string	fAuthor;
		/** Draw the badge and label (and the done check) with THIS piece. One per mark: the LAST
			stroke of a mark on this spread carries them, the others draw only their line - a drawing
			of fourteen subpaths (mark add path) drew fourteen "1 cat" badges before this (2026-09-06). */
		bool16		fBadgeHere;
		bool16		fNoBadge;		// stroke: draw no numbered badge at all (Mark::fNoBadge)
		std::vector<double> fDash;	// stroke: dash lengths in pt, empty = solid (Mark::fDash)
		// a caption piece (2026-09-06 evening): words at a place (one size, LabelPt). fPoints/fItem/fRect unused.
		bool16		fIsCaption;
		std::string	fCaption;
		PMPoint		fCaptionAt;		// spread coordinates
		// a recording's motion (2026-11-02, KIDMCPMarkMotion.h): how much of this piece is drawn (1 = whole - a line or a frame
		// along its path, a caption by its letters; the badge and the label wait for 1), and how much of the mark is left as it
		// fades (1 = all).
		double		fProgress;
		double		fFade;
		SpreadPiece() : fStyle(kBox), fOpacity(100), fNumber(0), fIsRect(kFalse), fItem(kInvalidUID), fHasLabelAt(kFalse), fLabelNoArrow(kFalse),
						fIsStroke(kFalse), fDone(kFalse), fBadgeHere(kTrue), fNoBadge(kFalse),
						fIsCaption(kFalse), fProgress(1.0), fFade(1.0) {}
	};
	/** FOR PAPER OR A PDF, as PiecesForRun: only the marks that print, every piece whole and unfaded. */
	bool16 PiecesForSpread(IDataBase* db, UID spread, std::vector<SpreadPiece>& out);
}

#endif // __KIDMCPMarkStore_h__

// End, KIDMCPMarkStore.h.
