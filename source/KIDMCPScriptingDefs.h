//========================================================================================
//
//  Kohaku MCP for Adobe InDesign (model half): the four-character codes this plug-in publishes.
//
//  A script engine matches on the four characters, never on the C++ name beside them, so these
//  are allocated centrally in a registry and checked against four
//  places before use: ScriptingDefs.h (Adobe's own, 7,253 lines), GenericID.h, every Kohaku
//  header, and the registry's RETIRED lines. Skipping the fourth is how a code that was
//  deliberately withdrawn gets handed out again.
//
//  The scheme is [kind][K][tag][member], and Kohaku MCP for Adobe InDesign's first tag is 'M' - MCP (the
//  later ones are noted where each begins). The seven 'pKN*' codes it had under its first name
//  are RETIRED in the registry: a code that was deliberately withdrawn must never be handed out again.
//
//========================================================================================

#ifndef __KIDMCPScriptingDefs_h__
#define __KIDMCPScriptingDefs_h__

// Caption Setup's script objects (2026-11-01, KIDMCPCaptionPrefs.cpp). The COM names their CLSIDs give them are this plug-in's own.
#define kKIDMCPCaptionPreferences_CLSID { 0x7b3f2a10, 0x5c1e, 0x4e2b, { 0x9a, 0x41, 0x2d, 0x6f, 0x11, 0x0c, 0x8e, 0x31 } }
DECLARE_GUID(KIDMCPCaptionPreferences_CLSID, kKIDMCPCaptionPreferences_CLSID);
#define kKIDMCPCaptionLine_CLSID { 0x7b3f2a11, 0x5c1e, 0x4e2b, { 0x9a, 0x41, 0x2d, 0x6f, 0x11, 0x0c, 0x8e, 0x31 } }
DECLARE_GUID(KIDMCPCaptionLine_CLSID, kKIDMCPCaptionLine_CLSID);
#define kKIDMCPCaptionLines_CLSID { 0x7b3f2a12, 0x5c1e, 0x4e2b, { 0x9a, 0x41, 0x2d, 0x6f, 0x11, 0x0c, 0x8e, 0x31 } }
DECLARE_GUID(KIDMCPCaptionLines_CLSID, kKIDMCPCaptionLines_CLSID);

// Object IDs - unique in the whole DOM (an object is looked up by its ScriptID; a method or a property is not).
enum KIDMCPScriptClasses
{
	c_KIDMCPCaptionPreferences	= 'cKMp',	// c=class  K=Kohaku  M=MCP  p=caption Preferences
	c_KIDMCPCaptionLine			= 'cKMl',	// c=class  K=Kohaku  M=MCP  l=caption Line
	c_KIDMCPCaptionLines		= 'cKMs'	// c=class  K=Kohaku  M=MCP  s=caption lineS
};

// Enumerator IDs
enum KIDMCPScriptEnumerators
{
	en_KIDMCPPython				= 'nKMy',	// n=enumerator  K=Kohaku  M=MCP  y=pYthon: the language, as IScriptManager::GetLanguageEnumerator names it (2026-11-13)
	// A NAME INDESIGN'S OWN ENUMERATIONS HAVE TAKES INDESIGN'S CODE (2026-12-17). An IDML, a snippet or an ICML is read by
	// enumerator NAME ("Default", "None", "Normal", "Unknown", "Wavy"...) looked up across every enumeration, so the same name
	// under another code made InDesign read its own files wrong: a condition (UnderlineIndicatorAppearance="Wavy") was not made,
	// "Default" and "Unknown" were refused - which of the two codes won changing with the plug-ins loaded. One name has one code
	// among this plug-in's own too (circle, other). Checked against the enumerator names of InDesign's scripting type library.
	// THE FIXED WORDS AS ENUMERATIONS (2026-11-16): the types
	//  of KIDMCP's own, where InDesign has none that fits, and their members (KIDMCPEnumWords.cpp maps each to its word).
	//  n=enumeration  K=Kohaku  then KIDMCP's tag (W the shapes, M the rest)  then the member.
	en_KIDMCPShapeName                      = 'nKWS',	// KesShapeName - the type
	en_KIDMCPShapeCircle                    = 'nKWc',	//   KesShapeName.CIRCLE
	en_KIDMCPShapePolygon                   = 'nKWp',	//   KesShapeName.POLYGON
	en_KIDMCPShapeStar                      = 'nKWs',	//   KesShapeName.STAR
	en_KIDMCPShapeRose                      = 'nKWr',	//   KesShapeName.ROSE
	en_KIDMCPShapeSpirograph                = 'nKWP',	//   KesShapeName.SPIROGRAPH
	en_KIDMCPShapeEpitrochoid               = 'nKWe',	//   KesShapeName.EPITROCHOID
	en_KIDMCPShapeLissajous                 = 'nKWl',	//   KesShapeName.LISSAJOUS
	en_KIDMCPShapeSuperformula              = 'nKWu',	//   KesShapeName.SUPERFORMULA
	en_KIDMCPShapeSuperellipse              = 'nKWU',	//   KesShapeName.SUPERELLIPSE
	en_KIDMCPShapeHeart                     = 'nKWh',	//   KesShapeName.HEART
	en_KIDMCPShapeButterfly                 = 'nKWb',	//   KesShapeName.BUTTERFLY
	en_KIDMCPShapeSpiral                    = 'nKWi',	//   KesShapeName.SPIRAL
	en_KIDMCPShapeLogSpiral                 = 'nKWL',	//   KesShapeName.LOG_SPIRAL
	en_KIDMCPShapeHelix                     = 'nKWx',	//   KesShapeName.HELIX (2026-11-16 night: x=heliX - a curve in space)
	en_KIDMCPShapeGoldenSpiral              = 'nKWg',	//   KesShapeName.GOLDEN_SPIRAL
	en_KIDMCPShapeGoldenRectangle           = 'nKWG',	//   KesShapeName.GOLDEN_RECTANGLE
	en_KIDMCPShapeSunflower                 = 'nKWn',	//   KesShapeName.SUNFLOWER
	en_KIDMCPShapeHarmonograph              = 'nKWH',	//   KesShapeName.HARMONOGRAPH
	en_KIDMCPShapeMaurer                    = 'nKWm',	//   KesShapeName.MAURER
	en_KIDMCPShapeCycloid                   = 'nKWC',	//   KesShapeName.CYCLOID
	en_KIDMCPShapeWave                      = 'nKWw',	//   KesShapeName.WAVE
	en_KIDMCPShapeZigzag                    = 'nKWz',	//   KesShapeName.ZIGZAG
	en_KIDMCPShapeGear                      = 'nKWE',	//   KesShapeName.GEAR
	en_KIDMCPShapeFlower                    = 'nKWf',	//   KesShapeName.FLOWER
	en_KIDMCPShapeHypocycloid               = 'nKWy',	//   KesShapeName.HYPOCYCLOID
	en_KIDMCPShapeEpicycloid                = 'nKWI',	//   KesShapeName.EPICYCLOID
	en_KIDMCPShapeLemniscate                = 'nKWM',	//   KesShapeName.LEMNISCATE
	en_KIDMCPShapeKnot                      = 'nKWk',	//   KesShapeName.KNOT
	en_KIDMCPShapeTeardrop                  = 'nKWt',	//   KesShapeName.TEARDROP
	en_KIDMCPShapeBlob                      = 'nKWB',	//   KesShapeName.BLOB
	en_KIDMCPShapeRings                     = 'nKWR',	//   KesShapeName.RINGS
	en_KIDMCPShapeGuilloche                 = 'nKWo',	//   KesShapeName.GUILLOCHE
	en_KIDMCPShapeKoch                      = 'nKWK',	//   KesShapeName.KOCH
	en_KIDMCPShapeSnowflake                 = 'nKWN',	//   KesShapeName.SNOWFLAKE
	en_KIDMCPShapeDragon                    = 'nKWd',	//   KesShapeName.DRAGON
	en_KIDMCPShapeHilbert                   = 'nKWT',	//   KesShapeName.HILBERT
	en_KIDMCPShapeSierpinski                = 'nKWa',	//   KesShapeName.SIERPINSKI
	en_KIDMCPShapeGosper                    = 'nKWO',	//   KesShapeName.GOSPER
	en_KIDMCPShapeTree                      = 'nKWj',	//   KesShapeName.TREE
	en_KIDMCPShapeFern                      = 'nKWF',	//   KesShapeName.FERN
	en_KIDMCPShapeCassini                   = 'nKWA',	//   KesShapeName.CASSINI
	en_KIDMCPShapeMetaballs                 = 'nKWq',	//   KesShapeName.METABALLS
	en_KIDMCPShapeContours                  = 'nKWv',	//   KesShapeName.CONTOURS
	en_KIDMCPMarkStyle                      = 'nKMM',	// KmcpMarkStyle - the type
	en_KIDMCPMarkStyleWash                  = 'nKMw',	//   KmcpMarkStyle.WASH
	en_KIDMCPMarkStyleWavy                  = 'swvy',	//   KmcpMarkStyle.WAVY
	en_KIDMCPMarkStyleStrike                = 'nKMs',	//   KmcpMarkStyle.STRIKE
	en_KIDMCPMarkStyleCaret                 = 'nKMc',	//   KmcpMarkStyle.CARET
	en_KIDMCPMarkStyleBox                   = 'nKMB',	//   KmcpMarkStyle.BOX
	en_KIDMCPMarkStyleCircle                = 'nKWc',	//   KmcpMarkStyle.CIRCLE
	en_KIDMCPItemPart                       = 'nKMI',	// KesItemPart - the type
	en_KIDMCPItemPartAny                    = 'nKMa',	//   KesItemPart.ANY
	en_KIDMCPItemPartFill                   = 'Fill',	//   KesItemPart.FILL
	en_KIDMCPItemPartStroke                 = 'Strk',	//   KesItemPart.STROKE
	en_KIDMCPTightness                      = 'nKMT',	// KesTightness - the type
	en_KIDMCPTightnessVeryLoose             = 'nKMv',	//   KesTightness.VERY_LOOSE
	en_KIDMCPTightnessLoose                 = 'nKMl',	//   KesTightness.LOOSE
	en_KIDMCPTightnessNormal                = 'norm',	//   KesTightness.NORMAL
	en_KIDMCPTightnessTight                 = 'nKMt',	//   KesTightness.TIGHT
	en_KIDMCPTightnessVeryTight             = 'nKMV',	//   KesTightness.VERY_TIGHT
	en_KIDMCPTightnessUnknown               = 'Unkn',	//   KesTightness.UNKNOWN
	en_KIDMCPDestinationState               = 'nKMD',	// KesDestinationState - the type
	en_KIDMCPDestinationStateOk             = 'nKMo',	//   KesDestinationState.OK
	en_KIDMCPDestinationStateMissing        = 'nKMm',	//   KesDestinationState.MISSING
	en_KIDMCPDestinationStateHiddenLayer    = 'nKMh',	//   KesDestinationState.HIDDEN_LAYER
	en_KIDMCPDestinationStateHiddenCondition = 'nKMH',	//   KesDestinationState.HIDDEN_CONDITION
	en_KIDMCPDestinationStateHiddenItem     = 'nKMi',	//   KesDestinationState.HIDDEN_ITEM
	en_KIDMCPDestinationStateMasterPage     = 'nKMA',	//   KesDestinationState.MASTER_PAGE
	en_KIDMCPDestinationStatePasteboard     = 'nKMp',	//   KesDestinationState.PASTEBOARD
	en_KIDMCPDestinationStateOverset        = 'nKMO',	//   KesDestinationState.OVERSET
	en_KIDMCPDestinationStateDeleted        = 'nKMd',	//   KesDestinationState.DELETED
	en_KIDMCPDestinationStateNote           = 'nKMN',	//   KesDestinationState.NOTE
	en_KIDMCPDestinationStateOtherLocation  = 'nKMe',	//   KesDestinationState.OTHER_LOCATION
	en_KIDMCPDestinationStateUnknown        = 'Unkn',	//   KesDestinationState.UNKNOWN - a digit: the 52 letters of nKM? are all taken (2026-11-16)
	en_KIDMCPPlugInState                    = 'nKMP',	// KesPlugInState - the type
	en_KIDMCPPlugInStateLoaded              = 'nKML',	//   KesPlugInState.LOADED
	en_KIDMCPPlugInStateNotForThisProduct   = 'nKMF',	//   KesPlugInState.NOT_FOR_THIS_PRODUCT
	en_KIDMCPPlugInStateNotForThisFeatureSet = 'nKMr',	//   KesPlugInState.NOT_FOR_THIS_FEATURE_SET
	en_KIDMCPPlugInStateFailed              = 'nKME',	//   KesPlugInState.FAILED
	en_KIDMCPPlugInStateNotLoaded           = 'nKMg',	//   KesPlugInState.NOT_LOADED
	en_KIDMCPPlugInImportance               = 'nKMU',	// KesPlugInImportance - the type
	en_KIDMCPPlugInImportanceCritical       = 'nKMR',	//   KesPlugInImportance.CRITICAL
	en_KIDMCPPlugInImportanceDefault        = 'Dflt',	//   KesPlugInImportance.DEFAULT
	en_KIDMCPPlugInImportanceIgnore         = 'nKMG',	//   KesPlugInImportance.IGNORE
	en_KIDMCPSpellingErrorKind              = 'nKMK',	// KesSpellingErrorKind - the type
	en_KIDMCPSpellingErrorKindMisspelled    = 'nKMk',	//   KesSpellingErrorKind.MISSPELLED
	en_KIDMCPSpellingErrorKindRepeated      = 'nKMq',	//   KesSpellingErrorKind.REPEATED
	en_KIDMCPSpellingErrorKindUncapitalized = 'nKMz',	//   KesSpellingErrorKind.UNCAPITALIZED
	en_KIDMCPSpellingErrorKindUncapitalizedSentence = 'nKMZ',	//   KesSpellingErrorKind.UNCAPITALIZED_SENTENCE
	en_KIDMCPSpellingErrorKindUnchecked     = 'nKMx',	//   KesSpellingErrorKind.UNCHECKED
	en_KIDMCPEpubPageBreakSource            = 'nKMJ',	// KesEpubPageBreakSource - the type
	en_KIDMCPEpubPageBreakSourceNone        = 'none',	//   KesEpubPageBreakSource.NONE
	en_KIDMCPEpubPageBreakSourceIsbn        = 'nKMX',	//   KesEpubPageBreakSource.ISBN
	en_KIDMCPEpubPageBreakSourceOther       = 'nKMY',	//   KesEpubPageBreakSource.OTHER
	// 2026-11-25 - the plug-in list (KIDMCPPlugInManager): what a plug-in is, read from its file. The tag F's enumerators (no 'nKF?' stood
	// anywhere before).
	en_KIDMCPPlugInKind                     = 'nKFK',	// KesPlugInKind - the type
	en_KIDMCPPlugInKindRequired             = 'nKFr',	//   KesPlugInKind.REQUIRED - InDesign's own, .rpln
	en_KIDMCPPlugInKindAdobe                = 'nKFa',	//   KesPlugInKind.ADOBE - Adobe's, .apln: InDesign warns at its start when one is left out
	en_KIDMCPPlugInKindOther                = 'nKMY',	//   KesPlugInKind.OTHER - a third party's or one's own, .pln
	en_KIDMCPPlugInKindThis                 = 'nKFt',	//   KesPlugInKind.THIS - Kohaku MCP for Adobe InDesign's two
	en_KIDMCPKinsoku                        = 'nKDK',	// KesKinsoku - the type (2026-12-10; tag D - the letters of nKM? are all taken)
	en_KIDMCPKinsokuNone                    = 'none',	//   KesKinsoku.NONE
	en_KIDMCPKinsokuPushedIn                = 'nKDi',	//   KesKinsoku.PUSHED_IN
	en_KIDMCPKinsokuPushedOut               = 'nKDo',	//   KesKinsoku.PUSHED_OUT
	en_KIDMCPKinsokuHanging                 = 'nKDh',	//   KesKinsoku.HANGING
	en_KIDMCPKinsokuUnknown                 = 'Unkn',	//   KesKinsoku.UNKNOWN - not judged (2026-12-10, the use-it round: an error stopped a whole everyItem)
	// 2026-12-11 - InDesign's own window (KIDMCPAppWindow), tag E. kes words for the values: InDesign's own "normal" ('norm') is a
	//  word of many enumerations, and InDesign has no enumerator for a maximized or a minimized window.
	en_KIDMCPWindowStateKind                = 'nKEK',	// KesWindowStateKind - the type
	en_KIDMCPWindowStateNormal              = 'nKEn',	//   KesWindowStateKind.KES_NORMAL - neither maximized nor minimized
	en_KIDMCPWindowStateMaximized           = 'nKEx',	//   KesWindowStateKind.KES_MAXIMIZED
	en_KIDMCPWindowStateMinimized           = 'nKEi'	//   KesWindowStateKind.KES_MINIMIZED
};

// Method IDs
enum KIDMCPScriptMethods
{
	// The task-start copy is taken by a PERSON - Start Task Now on the menu - or by a script calling
	//  this; the MCP server takes none on its own. A method, not a property: "take it now" is a verb
	//  with an answer (the stamp), not a state to assign.
	e_KIDMCPTaskStart	= 'eKMs',	// e=method  K=Kohaku  M=MCP       s=task Start
	// Takes ruby off the text it is called on, all thirty attributes of it (on every text object).
	//  Published because a SCRIPT CANNOT DO IT: the DOM can write an
	//  override but never remove one, so rubyFlag=false leaves rubyType behind (measured).
	e_KIDMCPClearRuby	= 'eKMr',	// e=method  K=Kohaku  M=MCP       r=Ruby (clear it)
	// Caption Setup (2026-11-01, KIDMCPCaptionPrefs.cpp).
	e_KIDMCPAddCaptionLine						= 'eKMa',	// a=Add a caption line
	e_KIDMCPRemoveCaptionLine					= 'eKMd',	// d=Delete a caption line
	e_KIDMCPGetNumInfoProviders					= 'eKMn',	// n=Number of what a line's metadata can be
	e_KIDMCPGetInfoProviderDescriptionString	= 'eKMg',	// g=Get its description
	// A glyph with no character of its own put in, as the Glyphs panel does (2026-11-02, another plug-in's M9 proposal: changeGlyph cannot make
	//  one - measured there - and the test material was written in C++).
	e_KIDMCPInsertGlyph							= 'eKMi',	// i=Insert a glyph
	// assignment.kesAddContent(items) - the Assignments panel's Add to Assignment (2026-11-02, KIDMCPDomGaps.cpp).
	e_KIDMCPAddContent							= 'eKMc',	// c=Content
	e_KIDMCPTrial								= 'eKMt',	// t=Trial (run, then throw the step away)
	e_KIDMCPAfterTextChange						= 'eKMx',	// x=teXt changed (an event, not a method)
	e_KIDMCPMark								= 'eKMk',	// k=marK it on the screen
	e_KIDMCPUnmark								= 'eKMu',	// u=Unmark
	e_KIDMCPKeyDown								= 'eKMh',	// h=a key Held now
	// app.kesPDFPageCount(file) - a PDF's pages, read from the file's own structure (KIDMCPPdfRead; 2026-11-03 - until 2026-11-12 InDesign's importer counted them, placing page after page).
	e_KIDMCPPDFPageCount						= 'eKMp',	// p=a PDF's Pages
	// app.kesInflate(file, to[, at][, length]) - a zlib stream standing in a file, inflated into another file (2026-11-12).
	e_KIDMCPInflate								= 'eKFz',	// z=zlib
	// app.kesPDFPageBoxes(file, page) / kesPDFSourcePages(file) - one page's boxes, and the InDesign pages an exported PDF's
	//  pages were made from (2026-11-12, KIDMCPPdfRead).
	e_KIDMCPPDFPageBoxes						= 'eKFb',	// b=Boxes
	e_KIDMCPPDFSourcePages						= 'eKFo'	// o=Origin
};

// Property IDs - and the methods' arguments, which are declared in 'p' form too (the AppleEvent model's and
// Adobe's own - BscME.fr's p_BscMEPara).
enum KIDMCPScriptProperties
{
	p_KIDMCPPipe		= 'pKMb',	// p=property  K=Kohaku  M=MCP       b=Bridge (the named pipe out of this process)
	p_KIDMCPHttp		= 'pKMh',	// p=property  K=Kohaku  M=MCP       h=Http (the loopback listener)
	p_KIDMCPBlame		= 'pKMc',	// p=property  K=Kohaku  M=MCP       c=Commands (name the CmdBoss behind each diff line)
	p_KIDMCPDirty		= 'pKMy',	// p=property  K=Kohaku  M=MCP       y=dirtY (the IDatabaseObserver probe)
	// TWO PROPERTIES ON Character, NOT ON Application (2026-09-03) - the first this plug-in
	//  puts anywhere but app. They answer about one character, so they belong to the character.
	p_KIDMCPRubyOn		= 'pKMn',	// p=property  K=Kohaku  M=MCP       n=ruby is oN (really, not rubyFlag)
	p_KIDMCPRubyBase	= 'pKMp',	// p=property  K=Kohaku  M=MCP       p=ruby Parent text
	// Caption Setup (2026-11-01, KIDMCPCaptionPrefs.cpp).
	p_KIDMCPCaptionPreferences		= 'pKMC',	// C=Caption preferences (on app and on a document)
	p_KIDMCPFrameOffset				= 'pKMo',	// o=Offset
	p_KIDMCPCaptionParagraphStyleID	= 'pKMs',	// s=paragraph Style
	p_KIDMCPCaptionLayerName		= 'pKMl',	// l=Layer name
	p_KIDMCPGroupCaptionWithImage	= 'pKMg',	// g=Group with the image
	p_KIDMCPCaptionAlignment		= 'pKMA',	// A=Alignment
	p_KIDMCPInfoProviderIndex		= 'pKMi',	// i=Index (a method's argument)
	p_KIDMCPBeforeString			= 'pKMB',	// B=text Before
	p_KIDMCPLinkInfoProviderName	= 'pKMP',	// P=metadata Provider
	p_KIDMCPAfterString				= 'pKMe',	// e=text aftEr
	// A font's measures (2026-11-01, KIDMCPFontMetrics.cpp).
	p_KIDMCPFontXHeight				= 'pKMx',	// x=X height
	p_KIDMCPFontCapHeight			= 'pKMH',	// H=cap Height
	p_KIDMCPFontAscent				= 'pKMU',	// U=Up from the baseline
	p_KIDMCPFontDescent				= 'pKMD',	// D=Down from the baseline
	p_KIDMCPFontEmBox				= 'pKME',	// E=Em box
	p_KIDMCPFontIcfBox				= 'pKMI',	// I=Ideographic character face box
	p_KIDMCPFontBoundingBox			= 'pKMX',	// X=bounding boX
	// kesInsertGlyph's argument (2026-11-02).
	p_KIDMCPGlyphID					= 'pKMG',	// G=Glyph ID
	// Where a table's cell or row stands, on Cell and Row (2026-11-02: the DOM has neither).
	p_KIDMCPParentPage				= 'pKMj',	// j=the page (p, P and the rest were taken)
	p_KIDMCPParentTextFrame			= 'pKMw',	// w=Where it is laid out
	// What the DOM cannot do and the user interface can (2026-11-02, KIDMCPDomGaps.cpp).
	p_KIDMCPQRCodeType				= 'pKMq',	// q=QR code's kind
	p_KIDMCPQRCodeContents			= 'pKMQ',	// Q=QR code's contents
	p_KIDMCPQRCodeColor				= 'pKMk',	// k=its inK
	p_KIDMCPFrontBook				= 'pKMF',	// F=the book in Front
	p_KIDMCPSelectedBookContents	= 'pKMS',	// S=Selected chapters
	p_KIDMCPPlacement				= 'pKML',	// L=Location of a panel
	p_KIDMCPIconic					= 'pKMN',	// N=iNto icons
	p_KIDMCPClosed					= 'pKMZ',	// Z=shut by its close box
	p_KIDMCPContentItems			= 'pKMT',	// T=the Things kesAddContent puts in (its argument)
	p_KIDMCPQRCodes					= 'pKMR',	// R=every qR code of a document, as its frame
	// 'pKMJ' - kesTrial's argument until 2026-12-10 - is retired: kesTrial takes p_KIDMCPJob, not a second code under one name
	p_KIDMCPLastChange				= 'pKMW',	// W=What changed last in a story (kesAfterTextChange's value)
	p_KIDMCPMarkLabel				= 'pKMm',	// m=the Mark's words (kmcpMark's argument)
	p_KIDMCPMarkStyle				= 'pKMY',	// Y=its stYle
	p_KIDMCPMarkSeconds				= 'pKMz',	// z=gone (faded) after so many seconds
	p_KIDMCPMarkNumbers				= 'pKMK',	// K=which marKs kmcpUnmark takes
	p_KIDMCPMarkPrints				= 'pKIH',	// H=Hard copy - the mark goes into paper and PDF too (kmcpMark's argument; 2026-11-10. The pKM? family is full)
	p_KIDMCPPointer					= 'pKMO',	// O=where the pOinter is now
	p_KIDMCPKeyName					= 'pKMv',	// v=which key kesKeyDown is asked of
	// A table of contents and the style it was made from, both ways (2026-11-03; KIDMCPDomGaps.cpp).
	p_KIDMCPAppliedTOCStyle			= 'pKMV',	// V=the TOC style a story was made from (V, the last capital free)
	p_KIDMCPTOCStories				= 'pKMM',	// M=the stories Made from a TOC style
	p_KIDMCPPDFFile					= 'pKM0',	// 0=the file kesPDFPageCount counts (its argument; the letters are all taken)
	p_KIDMCPInflateAt				= 'pKFg',	// g=beGins - kesInflate's third argument: the byte of the file the stream begins at
	p_KIDMCPInflateLength			= 'pKFh',	// h=How many - its fourth: how many bytes of the file may belong to the stream
	p_KIDMCPPDFPageNumber			= 'pKFm',	// m=which page nuMber - kesPDFPageBoxes's second argument, counting from 1
	// Where a layout window's view is looking, read and written (2026-11-03, KohakuExtendScriptLayoutViewLocation).
	p_KIDMCPViewCenter				= 'pKM1',	// 1=the view's centre, [x, y] pasteboard points
	p_KIDMCPViewOrigin				= 'pKM2',	// 2=the view's top-left, [x, y] pasteboard points
	// A date text variable's Japanese era calendar (2026-11-03 - the dialog's check box).
	p_KIDMCPEmperorDate				= 'pKM3',	// 3=the Japanese era calendar on a date variable
	// The default composer - Preferences > Advanced Type > Default Composer, the root paragraph style's (2026-11-03).
	p_KIDMCPDefaultComposer			= 'pKM4',	// 4=the default composer of the application or a document
	// The text a PDF comment is attached to (2026-11-03).
	p_KIDMCPCommentText				= 'pKM5',	// 5=the text of the document a PDFComment is on
	p_KIDMCPCommentTarget			= 'pKM6',	// 6=what a PDFComment is on: its text, a page item or a page
	// A footnote's and an endnote's number as InDesign numbers it (2026-11-03) - the tag's last three.
	p_KIDMCPNoteNumber				= 'pKM7',	// 7=the number
	p_KIDMCPNoteNumberText			= 'pKM8',	// 8=as the reference in the text shows it
	p_KIDMCPNoteNumberInNote		= 'pKM9',	// 9=as the note itself shows it

	// THE SECOND TAG, D (2026-11-03): pKM? had three left (7, 8, 9).1 gives KIDMCP
	//  'D' too (measured unused: no 'xKD?' in source/ nor in the registry). The tools' features as the DOM (the ones a script
	//  user would find handy - text_focus's pins and keep's copies).
	e_KIDMCPPin						= 'eKDp',	// text.kesPin(name)
	e_KIDMCPPinned					= 'eKDw',	// app.kesPinned(name) - Where the pin is now
	e_KIDMCPUnpin					= 'eKDu',	// app.kesUnpin([name])
	p_KIDMCPPins					= 'pKDs',	// app.kesPins - the pins' names
	e_KIDMCPKeep					= 'eKDk',	// app.kesKeep(name, what)
	e_KIDMCPPutBack					= 'eKDb',	// app.kesPutBack(name[, to][, layer])
	e_KIDMCPDropKept				= 'eKDd',	// app.kesDropKept([name])
	p_KIDMCPKept					= 'pKDk',	// app.kesKept - the copies' names
	p_KIDMCPToolName				= 'pKDn',	// the name argument of the six methods above
	p_KIDMCPKeepWhat				= 'pKDw',	// kesKeep's what: page items or text
	p_KIDMCPPutTo					= 'pKDt',	// kesPutBack's to: a page or text (an insertion point)
	p_KIDMCPPutLayer				= 'pKDl',	// kesPutBack's layer
	// layoutWindow.kesItemAt(point[, locked]) - the page item at a point (2026-11-03, KESQHTPIOVS).
	e_KIDMCPItemAt					= 'eKDi',	// i=the Item at
	p_KIDMCPItemPoint				= 'pKDa',	// a=At: [x, y] pasteboard points, or [page, x, y] as app.kesPointer gives
	p_KIDMCPItemLocked				= 'pKDc',	// c=loCked: a locked item is taken too
	// hyperlink.kesAltText - the Hyperlink dialog's Accessibility > Alt Text (2026-11-03, KESHAT).
	p_KIDMCPAltText					= 'pKDx',	// x=alt teXt
	// paragraph/character/cell/table/object style.kesShortcut - the style options' Shortcut (2026-11-03, KESSS).
	p_KIDMCPShortcut				= 'pKDh',	// h=sHortcut
	// document.kesStyleForShortcut(shortcut) - the style a key applies now (2026-11-03, kesShortcut used as a script writer would:
	// two styles can hold one shortcut, and only the newer applies).
	e_KIDMCPStyleForShortcut		= 'eKDf',	// f=style For a shortcut
	p_KIDMCPShortcutKeys			= 'pKDy',	// y=the keYs
	// The Keyboard Shortcuts dialog's work as the DOM (2026-11-03, KESShortcut and the dialog read with KIDMCP: the DOM
	// has applyShortcutSet and nothing else - KIDMCPShortcutsDom.cpp).
	p_KIDMCPActionShortcuts			= 'pKDS',	// S=a menu action's Shortcuts (Current Shortcuts)
	e_KIDMCPAddShortcut				= 'eKDa',	// a=Add a shortcut (Assign)
	e_KIDMCPRemoveShortcut			= 'eKDr',	// r=Remove a shortcut
	p_KIDMCPShortcutContext			= 'pKDC',	// C=the Context a shortcut is in (an argument)
	e_KIDMCPActionIDForShortcut		= 'eKDA',	// A=the Action a shortcut runs (Currently Assigned to)
	p_KIDMCPShortcutContexts		= 'pKDX',	// X=the conteXts there are
	p_KIDMCPAllShortcuts			= 'pKDL',	// L=the List of every shortcut (Show Set)
	p_KIDMCPShortcutSets			= 'pKDE',	// E=the sEts
	e_KIDMCPNewShortcutSet			= 'eKDn',	// n=New Set
	e_KIDMCPDeleteShortcutSet		= 'eKDx',	// x=Delete Set (eXpunge)
	p_KIDMCPShortcutSetName			= 'pKDN',	// N=a set's Name (an argument)
	p_KIDMCPShortcutSetBase			= 'pKDB',	// B=the set a new one is Based on (an argument)
	// A layout window split, and a document's layout windows in the order opened (2026-11-03, KES toggleSplitLayout,
	// isSplitLayoutViewShown and queryNthLayout - KIDMCPLayoutWindowsDom.cpp).
	p_KIDMCPSplit					= 'pKDv',	// v=split View
	e_KIDMCPLayoutWindow			= 'eKDo',	// o=in the Order opened
	p_KIDMCPOpenOrderIndex			= 'pKDi',	// i=the Index in that order (an argument)
	// The characters whose glyph the font lacks - InDesign's pink boxes - of a story (2026-11-04 - KIDMCPMissingGlyphs.cpp).
	p_KIDMCPMissingGlyphs			= 'pKDg',	// g=missing Glyphs
	p_KIDMCPMissingMarkGlyphs		= 'pKD6',	// 6: one of the last free in pKD?; the glyphs of ruby, kenten, bullets and paragraph numbers (2026-12-13)
	p_KIDMCPMissingFonts			= 'pKD7',	// 7: the next free in pKD?; the document's missing fonts as Find Font lists them (2026-12-18)
	// ('eKDg', 'pKDj', 'pKDq' and 'pKDu' were kesFindMissingGlyphs and its arguments layers, pasteboard and nonprinting - 2026-11-04
	// to 2026-12-13. RETIRED, NOT FREE: they are in the list registered with Adobe.)
	// app.kesShowCommandLog() - the command log's window opened from a script (2026-12-13 - the UI half's KIDMCPUILogDialog,
	// through IKIDMCPWindowQuery::OpenCommandLog). eKDl was measured unused that day: not in this tree, nor among the registered codes.
	e_KIDMCPShowCommandLog			= 'eKDl',	// l=the Log
	// A page item's W and H as the Transform panel shows them - answered for an item anchored in overset text too (2026-11-04 - KIDMCPItemSize.cpp).
	p_KIDMCPWidth					= 'pKDW',	// W=Width
	p_KIDMCPHeight					= 'pKDH',	// H=Height
	// What the composer said of a line - InDesign's H&J and Keeps Violations highlights' values (2026-11-04 - KIDMCPLineViolations.cpp).
	p_KIDMCPHJViolation				= 'pKDJ',	// J=Justification violation, 0..100
	p_KIDMCPHyphenationViolation	= 'pKDY',	// Y=hYphenation violation
	p_KIDMCPKeepsViolation			= 'pKDK',	// K=Keeps violation
	p_KIDMCPTightness				= 'pKDT',	// T=Tightness
	// The feature-request forum's scripting category's asks a script cannot do at all, and KIDMCP did not have yet (2026-11-05):
	// every label of an object, the keys insertLabel put there with the Script Label panel's own (32098792 "Script Label Manager" -
	// extractLabel needs the key and nothing lists them - KIDMCPLabels.cpp);
	p_KIDMCPLabels					= 'pKDb',	// b=laBels
	// the pages selected in the Pages panel (37102387 "More Scripting Control over Panels, MenuItems, MouseEvents/Selections").
	p_KIDMCPSelectedPages			= 'pKDP',	// P=Pages selected
	// (Two asked for there needed nothing new: 45381406 "LayoutWindow to get and set view bounds" -
	//  kesViewOrigin and kesViewCenter are the rectangle's corner and centre, zoomPercentage with kesViewCenter sets it;
	//  41013220 "...also need a displayedPage field" - activePage follows the view in 21.0.2, measured: a scroll by
	//  kesViewCenter and three PageDown keys both took it to page 3.)
	// ...and one a script can do but badly (2026-11-05 - like W and H, complicated in a script, not impossible): whether
	// a line ends in a hyphen - the composer's own above all, which is no character of the text: a script
	// can only guess it from the words either side of the break; Find cannot find it.
	p_KIDMCPEndsWithHyphen			= 'pKDe',	// e=Ends with a hyphen
	// ...and what kinsoku did to a line and how far its characters stand outside the column (2026-12-10 - KIDMCPLineViolations; nothing in
	// the wax says the first and the kinsoku highlight colours by position).
	p_KIDMCPKinsoku					= 'pKWk',	// k=Kinsoku (tag W: pKDk is taken)
	p_KIDMCPAki						= 'pKWj',	// j=Japanese spacing (tag W: a and k taken) - text.kesAki
	p_KIDMCPOverhang				= 'pKDo',	// o=Overhang
	// ...a table cell's box as geometricBounds gives a rectangle's (a script duplicates the frame and turns the cell into
	// a graphic cell to measure it - KIDMCPTableWhere::RulerBox);
	p_KIDMCPGeometricBounds			= 'pKDG',	// G=Geometric bounds
	// ...and the Transform panel's X and Y - W and H's other two fields: where its reference point is, in the rulers' coordinates
	// (KIDMCPItemSize - the panel's own reference point read from the layout window).
	p_KIDMCPX						= 'pKD1',	// 1=the first of the two
	p_KIDMCPY						= 'pKD2',	// 2=the second
	// ...a placed image's own pixels (actualPpi x size spoils with a rotation or a shear) and an item's path length (a script
	// needs its own Bezier arithmetic) - KIDMCPItemFacts.
	p_KIDMCPPixelWidth				= 'pKD3',	// 3, 4=the image's pixels across and down
	p_KIDMCPPixelHeight				= 'pKD4',
	p_KIDMCPPathLength				= 'pKD5',	// 5=the path's length
	// app.kmcpCancelRequested (2026-11-05 - UXP cannot be stopped from outside: its
	// JavaScript runs on a thread of its own). True once cancel_script was asked during this server's call; a loop inside _.uxp
	// tests it (kmcpCancelled() there) and ends itself.
	p_KIDMCPCancelRequested			= 'pKDR',	// R=a stop Requested
	// RETIRED 2026-11-07, not to be used again: 'pKDI' (kmcpInternalStories), 'eKDI' (kmcpAddInternalStory), 'eKDR'
	// (kmcpRestoreInternalStories) and its argument 'pKDF' (kmcp idml) - the internal stories, taken out (a
	// script reading a table cell of a story no frame holds crashes InDesign; no way was found to shut every road to it).
	// story.kesChangeCounts / document.kesChangeCount (2026-11-06, capability catalog B-5 - has the story been edited since it
	// was last looked at, and the document's dirty flag) - numbers that only go up, compared with the ones read before.
	p_KIDMCPStoryChangeCount		= 'pKDm',	// m=modifications of a story (its text model's three counters)
	p_KIDMCPDocumentChangeCount		= 'pKDM',	// M=Modifications of a document (the commands that named it)
	// story.kesTaskStartContents (2026-11-06 - the task start's objects read from a script, its text first) -
	// a copy of the task start's text, never an object of its clone (KIDMCPTaskStartDom).
	p_KIDMCPTaskStartContents		= 'pKDO',	// O=the Origin's contents (the task start)
	// pageItem.kesContains(point[, part]) / pageItem.kesOverlaps(other) (2026-11-06 - hit tests and
	// geometry without drawing; KIDMCPGeometry). The point is kesItemAt's own parameter, p_KIDMCPItemPoint.
	e_KIDMCPContains				= 'eKDc',	// c=Contains
	p_KIDMCPContainsPart			= 'pKDp',	// p=the Part: "fill", "stroke" or "any"
	e_KIDMCPOverlaps				= 'eKDv',	// v=oVerlaps
	p_KIDMCPOverlapsOther			= 'pKDz',	// z=the other item (a letter still free)
	// where a text's caret stands (2026-11-06, KIDMCPCaret): the Info panel's X and Y there, and the caret as InDesign draws it
	p_KIDMCPCaret					= 'pKDr',	// r=caRet
	p_KIDMCPCaretLine				= 'pKDd',	// d=the caret as Drawn
	// the Links panel's selection (2026-11-06 - asked in 2009 and 2024, answered no)
	p_KIDMCPSelectedLinks			= 'pKDf',	// f=the linked Files selected
	// (2026-11-06) app.kesSendSelection() - the selection's queued messages sent now, as InDesign does at idle.
	e_KIDMCPSendSelection			= 'eKDs',	// s=Send the selection
	// (2026-11-06) app.kesClipboardText - the clipboard's text, read and set (ExtendScript has no clipboard of its own).
	p_KIDMCPClipboardText			= 'pKDV',	// V=what Ctrl+V pastes
	// (2026-11-24) app.kesDefaultsSize - how many bytes the file InDesign Defaults is (a script cannot measure it itself:
	// InDesign holds the file, and ExtendScript's File.length answers -1).
	p_KIDMCPDefaultsSize			= 'pKDZ',	// Z=siZe
	// (2026-11-06) story / document / text .kesSpellingErrors - the words InDesign's spelling record marks (KIDMCPSpelling.cpp).
	p_KIDMCPSpellingErrors			= 'pKDU',	// U=the wavy Underline
	// (2026-11-07) pageItem.kesOverride(page) - a master item overridden where InDesign's own UI puts it (KIDMCPMasterOverride.cpp).
	e_KIDMCPOverride				= 'eKDO',	// O=Override
	p_KIDMCPOverridePage			= 'pKDA',	// A=the page it is Applied onto (an argument)
	// (2026-11-07) THE THIRD BAND, I (pKD? had 8 left): the capability catalogue's picks of the day (the ones a
	//  script user would want). Taken after 'xKI?' counted 0 in source/ (and the SDK's ScriptingDefs.h, GenericID.h)
	//  and in the registry.
	e_KIDMCPResetWarningDialogs		= 'eKIr',	// r=reset - app.kesResetWarningDialogs() (KIDMCPDomGaps)
	p_KIDMCPLocked					= 'pKIl',	// l=locked - story.kesLocked (KIDMCPStoryLock)
	p_KIDMCPOutOfDate				= 'pKIo',	// o=out of date - crossReferenceSource.kesOutOfDate (KIDMCPXRefState)
	p_KIDMCPDestinationState		= 'pKIt',	// t=desTination - crossReferenceSource.kesDestinationState
	p_KIDMCPUpdatedContents			= 'pKIu',	// u=updated - crossReferenceSource.kesUpdatedContents
	p_KIDMCPHasTransparency			= 'pKIx',	// x=transparency (XP, InDesign's word) - pdf.kesHasTransparency (KIDMCPItemFacts)
	p_KIDMCPSpotColors				= 'pKIi',	// i=inks - pdf.kesSpotColors
	e_KIDMCPMove					= 'eKIm',	// m=move - row / column .kesMove (KIDMCPTableMove)
	e_KIDMCPDuplicate				= 'eKId',	// d=duplicate - row / column .kesDuplicate
	p_KIDMCPReference				= 'pKIR',	// R=Reference - the row or column they go next to (an argument)
	p_KIDMCPPosition				= 'pKIP',	// P=Position - "before" or "after" it (an argument)
	e_KIDMCPIsWordCorrect			= 'eKIc',	// c=correct - language.kesIsWordCorrect (KIDMCPLanguageWords)
	e_KIDMCPSpellingSuggestions		= 'eKIs',	// s=suggestions - language.kesSpellingSuggestions
	e_KIDMCPSynonyms				= 'eKIy',	// y=sYnonyms - language.kesSynonyms
	e_KIDMCPAntonyms				= 'eKIa',	// a=antonyms - language.kesAntonyms
	p_KIDMCPWord					= 'pKIW',	// W=Word - the word asked (an argument)
	e_KIDMCPInksAt					= 'eKIk',	// k=inKs - page.kesInksAt(point) (KIDMCPInksAt; its point is p_KIDMCPItemPoint's)
	// 2026-11-07 evening - KESHR's pixel hashes, put into this plug-in (KIDMCPPixelHash)
	e_KIDMCPPixelHash				= 'eKIh',	// h=hash - page.kesPixelHash([bounds], [dpi])
	e_KIDMCPPixelHashGrid			= 'eKIg',	// g=grid - page.kesPixelHashGrid([cols], [rows], [dpi])
	p_KIDMCPPixelBounds				= 'pKIb',	// b=bounds - the area, [y1, x1, y2, x2] as geometricBounds (an argument)
	p_KIDMCPPixelDpi				= 'pKId',	// d=dpi - the resolution it is rendered at (an argument)
	p_KIDMCPGridCols				= 'pKIc',	// c=columns - tiles across (an argument)
	p_KIDMCPGridRows				= 'pKIr',	// r=rows - tiles down (an argument)
	p_KIDMCPMarkColor				= 'pKIC',	// C=Colour - kmcpMark's colour, [R, G, B] or "#RRGGBB" (an argument; 2026-11-07 night)
	// 2026-11-07 late night, unused paragraph styles deleted in one go (KIDMCPStyleUse)
	p_KIDMCPUseCount				= 'pKIn',	// n=number - paragraphStyle / characterStyle.kesUseCount
	// 2026-11-07 late night - the demos' documents named after each demo (document.name is read-only to a script)
	p_KIDMCPDocName					= 'pKIN',	// N=Name - document.kesName: an unsaved document's name, its window's title
	// 2026-11-07 late night, a document's word count (KIDMCPWordCount): the Info panel's counts
	p_KIDMCPWordCount				= 'pKIw',	// w=words - document / story.kesWordCount
	p_KIDMCPTextCounts				= 'pKIs',	// s=statistics - document / story.kesTextCounts, the 16 numbers
	// 2026-11-08, a placed Photoshop file's layer comps (KIDMCPLayerComps): Object Layer Options' Layer Comp
	p_KIDMCPLayerComps				= 'pKIL',	// L=Layer comps - image.kesLayerComps, [[name, comment], ...]
	p_KIDMCPLayerComp				= 'pKIa',	// a=applied - image.kesLayerComp, the comp shown
	// 2026-11-08 - an item's outline offset and its stroke outlined, which InDesign has neither of (KIDMCPOffsetPath)
	e_KIDMCPOffsetPath				= 'eKIo',	// o=offset - pageItem.kesOffsetPath(offset[, joins][, miterLimit])
	e_KIDMCPOutlineStroke			= 'eKIS',	// S=Stroke outlined - pageItem.kesOutlineStroke()
	p_KIDMCPOffsetAmount			= 'pKIf',	// f=oFfset - how far, out (+) or in (-) (an argument)
	p_KIDMCPOffsetJoins				= 'pKIj',	// j=joins - "miter", "round" or "bevel" (an argument)
	p_KIDMCPOffsetMiterLimit		= 'pKIm',	// m=miter limit (an argument)
	// 2026-11-08 - the character styles a paragraph's nested, nested line and GREP styles give its characters (KIDMCPRunInStyles)
	p_KIDMCPRunInStyles				= 'pKIe',	// e=nEsted - text / story.kesRunInStyles, [[text, [characterStyle, ...]], ...]
	// 2026-11-08 - a character's glyph as composed and the font it is drawn in (KIDMCPCharacterGlyph). Not 'pKMG': that code is
	// kesInsertGlyph's argument, named "kes glyph" - one code, one name.
	p_KIDMCPCharGlyphID				= 'pKIG',	// G=Glyph - character.kesGlyphID
	p_KIDMCPActualFont				= 'pKIA',	// A=Actual font - character.kesActualFont
	p_KIDMCPGlyphs					= 'pKID',	// D=Drawn - text / story.kesGlyphs, the glyphs of each character (2026-12-19, KIDMCPGlyphRuns)
	p_KIDMCPGlyphSubstitutions		= 'pKIE',	// E=Explained - text / story.kesGlyphSubstitutions, [[text, kind, glyphs, features, glyphOf], ...]
	e_KIDMCPGlyphAccess				= 'eKIG',	// G=Glyph - font.kesGlyphAccess(glyph): the characters and features that reach a glyph
	e_KIDMCPGlyphsOf				= 'eKIF',	// F=the Font's own glyphs - font.kesGlyphsOf(characters); its argument is p_KIDMCPTypeCharacters ("kes characters": one name, one code)
	// 2026-11-08 - where a text stands, line by line (KIDMCPCaret::LineBoxes). Not "kes bounds": that name is kesPixelHash's
	// argument ('pKIb') - one name, one code.
	p_KIDMCPLineBoxes				= 'pKIB',	// B=Boxes - text.kesLineBoxes, [[page, [y1, x1, y2, x2]], ...]
	// 2026-11-08 - whether what prints uses transparency (KIDMCPTransparency): a name of its own - pdf.kesHasTransparency ('pKIx')
	// says what a placed PDF holds, this what the spread, the page or the item uses.
	p_KIDMCPUsesTransparency		= 'pKIT',	// T=Transparency - spread / page / pageItem.kesUsesTransparency
	// 2026-11-08 - where a language's hyphenation breaks a word (KIDMCPLanguageWords; its argument is p_KIDMCPWord)
	e_KIDMCPHyphenate				= 'eKIH',	// H=Hyphenate - language.kesHyphenate(word)
	// 2026-11-08 - what of a text's formatting is its own, by the DOM's names (KIDMCPOverrides)
	p_KIDMCPOverrides				= 'pKIO',	// O=Overrides - text / story.kesOverrides, [[text, {property: value}], ...]
	// 2026-11-08 night - what scripting lacked, sorted against the DOM and the SDK (glyph sets have IDs and no headers in the SDK -
	// not public; the glyph and its font, the dictionary and the overrides were here already). Taken after each code counted 0 in
	// source/, the SDK's ScriptingDefs.h, the samples and the three registry tables (and 'pKIO' 1 - the count armed).
	e_KIDMCPTaskEnd					= 'eKIe',	// e=end - app.kesTaskEnd(): the task start let go, as task_diff action=done
	e_KIDMCPTaskChanges				= 'eKIC',	// C=Changes - app.kesTaskChanges(): every value since the task start (KIDMCPValuesTool)
	p_KIDMCPMiniSaveInterval		= 'pKIv',	// v=interVal - document / app.kesMiniSaveInterval (KIDMCPMiniSave)
	p_KIDMCPSpotChannels			= 'pKIp',	// p=plates - image.kesSpotChannels (KIDMCPItemFacts)
	p_KIDMCPSelectedPathPoints		= 'pKIS',	// S=Selected - app.kesSelectedPathPoints (KIDMCPPathPoints)
	p_KIDMCPPathPointSelected		= 'pKIk',	// k=picKed - pathPoint.kesSelected (KIDMCPPathPoints)
	// 2026-11-09 - what an IDML carries and scripting has no name for (the second net):
	// a value by its IDML name (KIDMCPIdmlValue; the name argument is p_KIDMCPToolName's "kes name" - one name, one code) and the
	// page's layout grid (KIDMCPLayoutGrid). Taken after each code counted 0 in source/ (the SDK's ScriptingDefs.h included).
	e_KIDMCPIdmlValue				= 'eKIV',	// V=Value - app.kesIdmlValue(object, name)
	e_KIDMCPSetIdmlValue			= 'eKIW',	// W=Write - app.kesSetIdmlValue(object, name, value)
	p_KIDMCPIdmlObject				= 'pKIQ',	// Q=the object Queried - their object argument
	p_KIDMCPIdmlValue				= 'pKIV',	// V=Value - kesSetIdmlValue's value argument
	p_KIDMCPUseMasterGrid			= 'pKIM',	// M=Master - page.kesUseMasterGrid
	p_KIDMCPGridStartingPoint		= 'pKIg',	// g=grid - page.kesGridStartingPoint
	// 2026-11-09 night - the command event (KIDMCPCommandEvents): a script told when a command it named has run.
	// Taken after each code counted 0 in source/ (the SDK's ScriptingDefs.h included).
	e_KIDMCPAfterCommand			= 'eKIA',	// A=After a command - the event kesAfterCommand
	e_KIDMCPWatchCommand			= 'eKIw',	// w=watch - app.kesWatchCommand(names)
	e_KIDMCPUnwatchCommand			= 'eKIu',	// u=unwatch - app.kesUnwatchCommand(names)
	p_KIDMCPCommandNames			= 'pKIz',	// z=the names given - their argument
	p_KIDMCPWatchedCommands			= 'pKIY',	// Y=what is watched - app.kesWatchedCommands
	p_KIDMCPLastCommand				= 'pKIJ',	// J=Job - document.kesLastCommand, what the event tells
	// 2026-11-16 night - the watch and the listener in one call. Taken after each code counted 0 in KIDMCPScriptingDefs.h and passed
	// the ScriptID check (the other plug-ins, Adobe's headers, the retired codes).
	e_KIDMCPOnCommand				= 'eKIn',	// n=oN - app.kesOnCommand(names, function)
	p_KIDMCPCommandHandler			= 'pKIh',	// h=handler - its function
	// 2026-12-11 - the click events (KIDMCPClickEvents): a person's double click and middle click on the layout. Card E; each code
	// passed the ScriptID check and counted 0 in the registry, each name 0 in every .fr.
	e_KIDMCPAfterDoubleClick		= 'eKEc',	// c=click - the event kesAfterDoubleClick
	e_KIDMCPAfterMiddleClick		= 'eKEm',	// m=middle - the event kesAfterMiddleClick
	p_KIDMCPLastClick				= 'pKEw',	// w=where - app.kesLastClick, what the two events tell
	// 2026-11-17 - the document index (KIDMCPIndex): a seventh card, E (Ears: a document's numbers, heard) - '?KE?' counted 0 in every header and plug-in of
	// source/ (the SDK's ScriptingDefs.h included) and in the registry before it was taken (Q is KESQHTPIOVS's, its codes not
	// in the registry - read the registry's card table first); each name counted 0 in every .fr.
	e_KIDMCPQuery					= 'eKEq',	// q=query - document.kesQuery(sql[, parameters])
	p_KIDMCPQuerySql				= 'pKEs',	// s=sql - its statement
	p_KIDMCPQueryParameters			= 'pKEp',	// p=parameters - its values for "?"
	e_KIDMCPIndexTable				= 'eKEt',	// t=table - document.kesIndexTable(table[, objects][, columns])
	e_KIDMCPXPath					= 'eKEx',	// x=xpath - document.kesXPath(expression) (2026-12-09)
	p_KIDMCPXPathExpression			= 'pKEx',	// x=xpath - its expression
	p_KIDMCPIndexTableName			= 'pKEn',	// n=name - the table's
	p_KIDMCPIndexObjects			= 'pKEo',	// o=objects - its rows, as steps from the document
	p_KIDMCPIndexColumns			= 'pKEc',	// c=columns - as paths
	// 2026-11-28 - where page items stand, asked of many at once (KIDMCPSpatial), and the layout windows held still for a
	// function (KIDMCPTrial::RunPlain). Card E; each code counted 0 here before it was taken and passed the ScriptID check.
	e_KIDMCPOverlappingItems		= 'eKEo',	// o=overlapping - document / pageItem.kesOverlappingItems([by][, stroke][, touch])
	e_KIDMCPNearestItems			= 'eKEn',	// n=nearest - pageItem.kesNearestItems([most][, reach])
	e_KIDMCPItemsLeaving			= 'eKEl',	// l=leaving - document.kesItemsLeaving([edge][, outsideToo][, stroke])
	e_KIDMCPDuplicateItems			= 'eKEd',	// d=duplicates - document.kesDuplicateItems([tolerance])
	e_KIDMCPWithViewsHeld			= 'eKEh',	// h=held - app.kesWithViewsHeld(job); its argument is p_KIDMCPJob
	p_KIDMCPJob						= 'pKEj',	// j=job - the function or script text of kesWithViewsHeld and of kesTrial (2026-12-10): one name, one code
	p_KIDMCPSpatialBy				= 'pKEb',	// b=by - "shape" or "bounds"
	p_KIDMCPSpatialStroke			= 'pKEk',	// k=stroKe - its width counts
	p_KIDMCPSpatialTouch			= 'pKEt',	// t=touch - an edge in common is enough
	p_KIDMCPSpatialMost				= 'pKEm',	// m=most - how many nearest
	p_KIDMCPSpatialReach			= 'pKEr',	// r=reach - none farther
	p_KIDMCPSpatialEdge				= 'pKEe',	// e=edge - "page", "bleed" or "slug"
	p_KIDMCPSpatialOutsideToo		= 'pKEu',	// u=oUtside too
	p_KIDMCPSpatialTolerance		= 'pKEl',	// l=toLerance
	// 2026-11-10 - a page, a spread or a page item written to an image file (KIDMCPImageExport). Taken after each code counted 0
	// in KIDMCPScriptingDefs.h and passed the ScriptID check (the other plug-ins, Adobe's headers, the retired codes).
	e_KIDMCPExportTIFF				= 'eKIT',	// T=TIFF - page / spread / pageItem.kesExportTIFF(to[, options][, colorSpace][, bounds])
	p_KIDMCPExportTo				= 'pKIF',	// F=the File written (its argument)
	p_KIDMCPExportOptions			= 'pKIX',	// X=eXport options - a record named as app.pngExportPreferences is (an argument)
	p_KIDMCPExportColorSpace		= 'pKIK',	// K=inKs or not - "RGB", "CMYK" or "Gray" (an argument)
	e_KIDMCPExportWebP				= 'eKIP',	// P=webP - page / spread / pageItem.kesExportWebP(to[, options][, quality][, lossless][, bounds])
	p_KIDMCPExportQuality			= 'pKIq',	// q=quality - 0 to 100 (an argument)
	p_KIDMCPExportLossless			= 'pKIZ',	// Z=zero loss - true: every pixel kept (an argument)
	// 2026-11-10 night - the capability catalogue's picks (KIDMCPUnicode, KIDMCPFontMetrics, KIDMCPPlugIns). A new tag, F (for the
	// Font's among them): pKM?, pKD? and pKI? are nearly full. Each passed the ScriptID check (the other plug-ins, Adobe's headers,
	// the retired codes).
	e_KIDMCPUnicodeName				= 'eKFu',	// u=unicode - app.kesUnicodeName(character)
	p_KIDMCPCharacter				= 'pKFc',	// c=character - its argument: a string, or a code point
	e_KIDMCPGuessEncoding			= 'eKFe',	// e=encoding - app.kesGuessEncoding(file) (the argument is p_KIDMCPPDFFile's "kes file")
	p_KIDMCPFontVendor				= 'pKFv',	// v=vendor - font.kesVendor
	p_KIDMCPFontCopyright			= 'pKFr',	// r=rights - font.kesCopyright
	p_KIDMCPFontLicenseURL			= 'pKFl',	// l=licence - font.kesLicenseURL
	p_KIDMCPFontFromAdobeFonts		= 'pKFa',	// a=Adobe Fonts - font.kesFromAdobeFonts
	p_KIDMCPFontHasColorGlyphs		= 'pKFk',	// k=inK of its own (colour) - font.kesHasColorGlyphs
	p_KIDMCPFontIsEmoji				= 'pKFj',	// j=emoJi - font.kesIsEmojiFont
	p_KIDMCPFontInstallTime			= 'pKFi',	// i=installed - font.kesInstallTime
	// 2026-12-11 - the underline InDesign draws by itself (KIDMCPFontMetrics). Capitals: the small letters of tag F are all taken.
	p_KIDMCPFontUnderlineOffset		= 'pKFU',	// U=Underline's place - font.kesUnderlineOffset
	p_KIDMCPFontUnderlineWeight		= 'pKFW',	// W=its Weight - font.kesUnderlineWeight
	p_KIDMCPPlugIns					= 'pKFp',	// p=plug-ins - app.kesPlugIns
	p_KIDMCPPlugInsWithData			= 'pKFd',	// d=data - document.kesPlugInsWithData
	// (the same night) page items as an SVG file, and a path smoothed (KIDMCPSvgExport, KIDMCPSmoothPath).
	e_KIDMCPExportSVG				= 'eKFs',	// s=SVG - pageItem.kesExportSVG(to[, with][, flatten]) (to is p_KIDMCPExportTo's "kes to")
	p_KIDMCPSvgWith					= 'pKFw',	// w=with - the other page items written into the same file (an argument)
	p_KIDMCPSvgFlatten				= 'pKFf',	// f=flatten - true: the SVG exporter's own flattened output (an argument)
	e_KIDMCPSmoothPath				= 'eKFm',	// m=sMooth - pageItem.kesSmoothPath([fidelity][, cornerAngle][, smoothing][, noiseLevel])
	p_KIDMCPSmoothFidelity			= 'pKFy',	// y=fidelitY - the point tolerance, in points (an argument)
	p_KIDMCPSmoothCorners			= 'pKFn',	// n=corNer - the corner angle threshold, in degrees (an argument)
	p_KIDMCPSmoothSmoothing			= 'pKFs',	// s=smoothing (an argument)
	p_KIDMCPSmoothNoise				= 'pKFo',	// o=nOise - the noise filter's passes (an argument)
	// (the same night) the EPUB export's three settings the DOM has no name for (KIDMCPEpubPrefs); an SVG's text as outlines;
	// a mark that prints, said by the method's name.
	p_KIDMCPEpubCoverAltText		= 'pKFt',	// t=alt Text - document.kesEpubCoverAltText
	p_KIDMCPEpubPageBreakSource		= 'pKFb',	// b=page Breaks - document.kesEpubPageBreakSource
	p_KIDMCPEpubPageBreakSourceText	= 'pKFx',	// x=its teXt - document.kesEpubPageBreakSourceText
	p_KIDMCPSvgOutlineText			= 'pKFu',	// u=oUtlines - kesExportSVG's fourth argument: the text as the shapes of its glyphs
	e_KIDMCPPrintMark				= 'eKFp',	// p=prints - x.kmcpPrintMark([label][, style][, color][, bounds]): kmcpMark, printing
	p_KIDMCPGraphicFonts			= 'pKFG',	// G=Graphic fonts - document.kesGraphicFonts (2026-11-18, KIDMCPItemFacts)
	// 2026-11-21 - every object of a document's database, by class and by the plug-in that owns it (KIDMCPPlugIns - capability
	// catalogue B-265). Letters free in both cases: no code here told from another by its case alone.
	p_KIDMCPObjectCounts			= 'pKFq',	// q=quantities - document.kesObjectCounts
	e_KIDMCPListObjects				= 'eKFl',	// l=list - document.kesListObjects([kind][, includeDeleted])
	p_KIDMCPListObjectsKind			= 'pKFe',	// e=each of a kind - its first argument: a class or a plug-in
	p_KIDMCPListObjectsIncludeDeleted	= 'pKFz',	// z=zapped - its second: the deleted objects still held too
	// 2026-11-25 - the plug-in list (KIDMCPPlugInManager). The methods' letters have no twin of the other case; the tag F's 26 small
	// letters were all taken, so the three properties are capitals beside a small letter of another meaning (as 'pKFG' beside 'pKFg').
	p_KIDMCPPlugInList				= 'pKFL',	// L=List - app.kesPlugInList
	e_KIDMCPPlugInDetails			= 'eKFd',	// d=details - app.kesPlugInDetails(name)
	p_KIDMCPPlugInName				= 'pKFN',	// N=Name - kesPlugInDetails' argument
	// RETIRED 2026-12-11, never to be given again (registered with Adobe): 'eKFx' kesTurnOffPlugIns, 'eKFi' kesTurnOnPlugIns,
	// 'pKFM' their argument, 'eKFv' kesShowInExplorer, 'eKFk' kesBackUpPlugInConfig - PluginConfig.txt and a copy of it are a
	// script's to write (a text file); this plug-in only reads it.
	// 2026-12-18 - a document's own task start, one held per document (KIDMCPTaskSource): its stamp. Its code stood nowhere in
	// source/ (every branch), the SDK's ScriptingDefs.h or the registry.
	p_KIDMCPTaskStartStamp			= 'pKFS',	// S=Stamp - document.kesTaskStartStamp
	// 2026-11-12 - paths out of arithmetic (KIDMCPFormulaPath). The tag V (Vector), the fifth of this plug-in's: no 'eKV?' or
	// 'pKV?' stood in source/ or in the registry (Adobe's one 'rKVP' is another kind, and codes tell capitals apart).
	e_KIDMCPPlot					= 'eKVp',	// p=plot - pageItem.kesPlot(formula[, scale][, stretch])
	p_KIDMCPPlotFormula				= 'pKVf',	// f=formula (an argument)
	p_KIDMCPPlotScale				= 'pKVc',	// c=sCale - how long one unit of the formula is (an argument; kesShape's too)
	p_KIDMCPPlotStretch				= 'pKVt',	// t=sTretch - the box filled both ways (an argument; kesShape's too)
	p_KIDMCPPlotBack				= 'pKWb',	// b=back - a curve in space's far part in another colour: on or off (an argument; kesShape's
												//  too - 2026-11-16 night, tag W: 'pKV?' had no letter of it free)
	e_KIDMCPShape					= 'eKVs',	// s=shape - pageItem.kesShape(name[, values][, scale][, stretch])
	p_KIDMCPShapeName				= 'pKVn',	// n=name (an argument)
	p_KIDMCPShapeValues				= 'pKVv',	// v=values (an argument)
	p_KIDMCPShapes					= 'pKVl',	// l=the list - app.kesShapes
	e_KIDMCPDrawPart				= 'eKVd',	// d=draw - pageItem.kesDrawPart(from, to[, together])
	p_KIDMCPPartFrom				= 'pKVr',	// r=fRom (an argument)
	p_KIDMCPPartTo					= 'pKVo',	// o=tO (an argument)
	p_KIDMCPPartTogether			= 'pKVg',	// g=toGether (an argument)
	e_KIDMCPPointsAlong				= 'eKVa',	// a=along - pageItem.kesPointsAlong(count)
	p_KIDMCPAlongCount				= 'pKVk',	// k=how many (an argument)
	e_KIDMCPShowNow					= 'eKVw',	// w=shoW - app.kesShowNow([milliseconds])
	p_KIDMCPShowMilliseconds		= 'pKVm',	// m=milliseconds (an argument)
	e_KIDMCPStyleEach				= 'eKVe',	// e=each - text.kesStyleEach(formula) (its argument is p_KIDMCPPlotFormula's "kes formula")
	e_KIDMCPMorph					= 'eKVm',	// m=morph - pageItem.kesMorph(from, to, amount)
	p_KIDMCPMorphFrom				= 'pKVa',	// a=the first shape (an argument)
	p_KIDMCPMorphTo					= 'pKVb',	// b=the second shape (an argument)
	p_KIDMCPMorphAmount				= 'pKVu',	// u=how far, 0 to 1 (an argument)
	e_KIDMCPWorkOut					= 'eKVu',	// u=worked oUt - app.kesWorkOut(formula[, count]) (formula and count are kesPlot's and kesPointsAlong's)
	e_KIDMCPRoundPath				= 'eKVr',	// r=round - pageItem.kesRoundPath(radius[, of])
	p_KIDMCPRoundRadius				= 'pKVd',	// d=raDius (an argument)
	p_KIDMCPRoundOf					= 'pKVs',	// s=the Shape rounded, another item's (an argument; kesWarp's too)
	e_KIDMCPWarp					= 'eKVx',	// x=moved across and up - pageItem.kesWarp(formula[, of])
	e_KIDMCPColorFrom				= 'eKVc',	// c=colour - text.kesColorFrom(picture[, shades])
	p_KIDMCPColorPicture			= 'pKVi',	// i=the pIcture, a page item (an argument)
	p_KIDMCPColorShades				= 'pKVh',	// h=sHades of each of red, green and blue (an argument)
	p_KIDMCPVertical				= 'pKVy',	// y=down the page, not across - story.kesVertical (KIDMCPStoryVertical)
	e_KIDMCPTypeEach				= 'eKVt',	// t=type - text.kesTypeEach(characters, formula[, picture[, stretch]])
	p_KIDMCPTypeCharacters			= 'pKVe',	// e=thE characters to choose from (an argument)
	p_KIDMCPInk						= 'pKVj',	// j=how much ink (no letter of 'ink' was free) - text.kesInk
	e_KIDMCPColorsAt				= 'eKVl',	// l=coLours - pageItem.kesColorsAt(places)
	p_KIDMCPColorsPlaces			= 'pKVp',	// p=places (an argument)
	e_KIDMCPTaper					= 'eKVn',	// n=thiN and thick - pageItem.kesTaper(formula[, of]) (formula and of are kesWarp's)
	e_KIDMCPRecordWebP				= 'eKVo',	// o=recOrd - x.kesRecordWebP(to[, options][, quality][, lossless][, loops][, bounds]) (the first four are kesExportWebP's)
	p_KIDMCPRecordLoops				= 'pKVw',	// w=hoW many times round (an argument)
	e_KIDMCPRecordEnd				= 'eKVf',	// f=finish - app.kesRecordEnd()
	e_KIDMCPDots					= 'eKVb',	// b=beads - pageItem.kesDots(places) (places is kesColorsAt's "kes places")
	// 2026-11-15 - app.kesPutEach / app.kesFall (KIDMCPPutItems): page items put somewhere, and let fall. Every argument is an
	// earlier one: kesAddContent's "kes items", kesColorsAt's "kes places", kesStyleEach's "kes formula", kmcpMark's
	// "kes seconds".
	e_KIDMCPPutEach					= 'eKVi',	// i=items - app.kesPutEach(items, places)
	e_KIDMCPFall					= 'eKVg',	// g=gravity - app.kesFall(items, formula, seconds)
	// 2026-11-15 - app.kesDoPython (app.kmcpDoPython until 2026-12-13): a Python script run from a script of another language
	// (KIDMCPPythonLang::RunForScript).
	// The method's code stands beside the language's own enumerator ('nKMy'). Its other arguments are app.doScript's own -
	// p_WithArguments, p_UndoMode, p_UndoName, by InDesign's names for them.
	e_KIDMCPDoPython				= 'eKMy',	// y=pYthon - app.kesDoPython(script[, withArguments][, undoMode][, undoName])
	p_KIDMCPDoPythonScript			= 'pKIy',	// y=pYthon - its first argument: the script's text, or its file
	// 2026-12-08 - a panel's own box on screen, read and written (KIDMCPDomGaps - IKIDMCPWindowQuery::PanelBox / SetPanelBox). Not
	// "kes bounds": that name is kesPixelHash's argument, an area of a page in the rulers' units.
	p_KIDMCPScreenBounds			= 'pKIU',	// U=boUnds on screen - [top, left, bottom, right] in screen pixels
	// 2026-11-16 - a flat shape turned in space, and a solid made of it (KIDMCPFormulaPath: kesTurn, kesSolid). The tag W, the
	// sixth of this plug-in's: no '?KW?' stood in source/ (the SDK's headers with it) or in the registry - measured the same day,
	// the same way finding the existing 'eKVr'. kesTurn's "of" is kesRoundPath's (p_KIDMCPRoundOf).
	e_KIDMCPTurn					= 'eKWt',	// t=turn - pageItem.kesTurn(angles[, scale[, of[, distance]]])
	p_KIDMCPTurnAngles				= 'pKWa',	// a=angles - [spin, tip, roll] in degrees, or the spin alone (an argument; kesSolid's too)
	p_KIDMCPTurnScale				= 'pKWs',	// s=scale - how many times as large, "kes zoom" (an argument; kesSolid's too - not
												//  kesPlot's "kes scale", 'pKVc', which is a length)
	p_KIDMCPTurnDistance			= 'pKWd',	// d=distance - how far the eye is (an argument; kesSolid's too)
	e_KIDMCPSolid					= 'eKWs',	// s=solid - group.kesSolid(of, thickness, angles[, zoom[, distance[, sides[, light[, tints]]]]])
	p_KIDMCPSolidThickness			= 'pKWt',	// t=thickness - how deep the solid is (an argument)
	// 2026-11-16 evening - kesSolid's look, three arguments after its distance, each left out as before.
	p_KIDMCPSolidSides				= 'pKWc',	// c=colour - the sides' colour: a Swatch, or its name (an argument)
	p_KIDMCPSolidLight				= 'pKWl',	// l=light - where the light comes from: [x, y, z] (an argument)
	p_KIDMCPSolidTints				= 'pKWn',	// n=tiNts - the walls' tints: [with no light, facing it] (an argument; 't' is the thickness's)
	// 2026-11-16 evening - SVG made InDesign's own paths (KIDMCPSvgPlace), the same tag W.
	e_KIDMCPPlaceSvg				= 'eKWp',	// p=place - page.kesPlaceSVG(source[, origin])
	p_KIDMCPSvgSource				= 'pKWg',	// g=svG - the SVG: its text, or its File (an argument, "kes source")
	p_KIDMCPSvgOrigin				= 'pKWo',	// o=origin - where its top-left goes, [x, y] as the rulers give it (an argument, "kes origin"
												//  - "kes at" is kesInflate's, another code)
	e_KIDMCPConvertSvg				= 'eKWv',	// v=vector - svg.kesConvertToPaths(): a placed SVG replaced by its paths where it stands
	// 2026-12-11 - an existing page item moved into a group, onto a layer or into an empty frame (KIDMCPMoveInto), tag I.
	e_KIDMCPMoveInto				= 'eKIi',	// i=into - pageItem.kesMoveInto(into)
	p_KIDMCPMoveIntoTarget			= 'pKII',	// I=Into - where it goes (an argument, "kes into"; 'pKIi' is another's)
	// 2026-12-11 - the list behind File > Open Recent (KIDMCPRecentFiles), tag E.
	p_KIDMCPRecentFiles				= 'pKEf',	// f=files - app.kesRecentFiles
	e_KIDMCPAddRecentFiles			= 'eKEa',	// a=add - app.kesAddRecentFiles(files)
	e_KIDMCPRemoveRecentFiles		= 'eKEr',	// r=remove - app.kesRemoveRecentFiles(files)
	p_KIDMCPRecentFilesFiles		= 'pKEF',	// F=Files - the files (an argument of both, "kes files"; the list itself is p_KIDMCPRecentFiles)
	p_KIDMCPPageReferences			= 'pKER',	// R=References - story / text .kesPageReferences (2026-12-11)
	// 2026-12-11 - InDesign's own window (KIDMCPAppWindow), tag E.
	p_KIDMCPWindowBounds			= 'pKEB',	// B=Bounds - app.kesWindowBounds
	p_KIDMCPWindowState				= 'pKES',	// S=State - app.kesWindowState
	p_KIDMCPRememberWindowPlace		= 'pKEP',	// P=Place - app.kesRememberWindowPlace
	// 2026-12-13 - the person's recent actions (KIDMCPRecentActions), tag E. kesRepeatAction's argument is "kes number" with
	//  p_KIDMCPNoteNumber's code: one name, one code.
	p_KIDMCPWatchActions			= 'pKEW',	// W=Watch - app.kesWatchActions
	p_KIDMCPRecentActions			= 'pKEA',	// A=Actions - app.kesRecentActions
	e_KIDMCPRepeatAction			= 'eKEp',	// p=Perform - app.kesRepeatAction([number]) ('eKEg' was kesMissingCharacters' - retired, never reused)
	e_KIDMCPAfterRecentActionsChange	= 'eKEv',	// v=eVent - the event kesAfterRecentActionsChange
	// 2026-12-17 - what InDesign skipped reading an IDML or a snippet (KIDMCPImportProblems), tag E. kesCheckFile's argument is
	//  "kes file" with p_KIDMCPPDFFile's code: one name, one code. ('pKEh' and 'eKEi' are the 2026-12-14 branches'.)
	p_KIDMCPImportProblems			= 'pKEi',	// i=Import - app.kesImportProblems
	p_KIDMCPImportAlert				= 'pKEI',	// I=Import alert - app.kesImportAlert
	e_KIDMCPCheckFile				= 'eKEI',	// I=Import check - app.kesCheckFile(file) (named kesCheckImport until 2026-12-17: the name read as if it imported)
	// 2026-12-18 - the unit type sizes cross a Python script's DOM in, for an MCP call (KIDMCPTypeUnits), tag E.
	p_KIDMCPTypeUnits				= 'pKEU',	// U=Units - app.kesTypeUnits
	// 2026-12-18 - what InDesign's reader said that is harmless, kept and said when asked for (KIDMCPImportProblems), tag E.
	p_KIDMCPImportMessages			= 'pKEd',	// d=Disclosed, all of it - app.kesImportMessages
	p_KIDMCPImportAlertHarmless		= 'pKEv',	// v=Verbose alert - app.kesImportAlertHarmless
	p_KIDMCPIncludeHarmless			= 'pKEV'	// V=Verbose - kesCheckFile's second argument, "kes include harmless"
};

// RETIRED, AND STILL SPELLED OUT SO THAT NOBODY TAKES IT BACK (see the registry,
// which is what a new code is checked against):
//
//   'pKMu'  p_KIDMCPUxpOut       - app.kmcpUxpOut (to 2026-08-29): how a UXP script published a return value
//
//   To 2026-10-11 (none was registered with Adobe):
//   'eKMm'  e_KIDMCPMcp          - app.kmcpMcp(request), the retired relay's door (JSON-RPC in, response out)
//   'pKMr'  p_KIDMCPMcpRequest   - its argument
//   'pKMa'  p_KIDMCPAlertAnswer  - app.kmcpAlertAnswer, armed alert interception and the interaction level
//   'pKMt'  p_KIDMCPLastAlert    - app.kmcpLastAlert, what the interception caught
//   'pKMd'  p_KIDMCPThread       - app.kmcpThread, "main" or "bg" (an instrument)
//   'pKMf'  p_KIDMCPDefer        - app.kmcpDefer, a booked script outside DoScript (an instrument)

#endif // __KIDMCPScriptingDefs_h__
