# Kohaku MCP for Adobe InDesign - its IDs registered with Adobe

A plug-in that adds to InDesign's scripting gives every object, property, method, event and enumeration it adds a
four-character code (a ScriptID), and every plug-in has a numeric prefix for its IDs. Adobe keeps a registry of both, so
that two plug-ins do not take the same: this is the list of Kohaku MCP for Adobe InDesign's.

## ID prefixes

| Plug-in | Prefix | Status |
|---|---|---|
| KohakuMCPforInDesign.pln | 0x1EA800 - 0x1EA8FF | Registered |
| KohakuMCPforInDesignUI.pln | 0x1EB700 - 0x1EB7FF | Registered (2026-11-06) |

## ScriptIDs

474 codes in version 0.3.14: 419 registered; 3 registered under an earlier name, to be applied for again with the new one; 45 not
registered yet, to be applied for; 7 are InDesign's own. Where Adobe's registry already held a name, it recorded
ours with _k or _kk added; InDesign matches the code, not the name, so scripts use the name in the third column.

InDesign's own: an enumerator named as one of InDesign's own enumerators (NONE, UNKNOWN, DEFAULT...) has InDesign's code.
InDesign reads an IDML or a snippet by these names, so one name must not stand for two codes while the plug-in is loaded.

| Code | Kind | Name | Object | Status | Note |
|---|---|---|---|---|---|
| `Dflt` | Enumerator | default |  | InDesign's own |  |
| `Fill` | Enumerator | fill |  | InDesign's own |  |
| `Strk` | Enumerator | stroke |  | InDesign's own |  |
| `Unkn` | Enumerator | unknown |  | InDesign's own |  |
| `cKMl` | Object | kes caption line |  | Registered (2026-12-11) |  |
| `cKMp` | Object | kes caption preference |  | Registered (2026-12-11) |  |
| `cKMs` | Collection | kes caption lines |  | Registered (2026-12-11) |  |
| `eKDA` | Method | kes action i d for shortcut | Application | Registered (2026-12-11) |  |
| `eKDO` | Method | kes override | PageItem | Registered (2026-12-11) |  |
| `eKDa` | Method | kes add shortcut | MenuAction | Registered (2026-12-11) |  |
| `eKDb` | Method | kes put back | Application | Registered (2026-12-11) |  |
| `eKDc` | Method | kes contains | PageItem | Registered (2026-12-11) |  |
| `eKDd` | Method | kes drop kept | Application | Registered (2026-12-11) |  |
| `eKDf` | Method | kes style for shortcut | Document | Registered (2026-12-11) |  |
| `eKDi` | Method | kes item at | LayoutWindow | Registered (2026-12-11) |  |
| `eKDk` | Method | kes keep | Application | Registered (2026-12-11) |  |
| `eKDl` | Method | kes show command log | Application | Not registered yet |  |
| `eKDn` | Method | kes new shortcut set | Application | Registered (2026-12-11) |  |
| `eKDo` | Method | kes layout window | Document | Registered (2026-12-11) |  |
| `eKDp` | Method | kes pin | Text | Registered (2026-12-11) |  |
| `eKDr` | Method | kes remove shortcut | MenuAction | Registered (2026-12-11) |  |
| `eKDs` | Method | kes send selection | Application | Registered (2026-12-11) |  |
| `eKDu` | Method | kes unpin | Application | Registered (2026-12-11) |  |
| `eKDv` | Method | kes overlaps | PageItem | Registered (2026-12-11) |  |
| `eKDw` | Method | kes pinned | Application | Registered (2026-12-11) |  |
| `eKDx` | Method | kes delete shortcut set | Application | Registered (2026-12-11) |  |
| `eKEI` | Method | kes check file | Application | Not registered yet |  |
| `eKEa` | Method | kes add recent files | Application | Not registered yet |  |
| `eKEc` | Event | kes after double click | Application | Not registered yet |  |
| `eKEd` | Method | kes duplicate items | Document, Spread, MasterSpread | Registered (2026-12-11) |  |
| `eKEh` | Method | kes with views held | Application | Registered (2026-12-11) |  |
| `eKEl` | Method | kes items leaving | Document, Spread, MasterSpread | Registered (2026-12-11) |  |
| `eKEm` | Event | kes after middle click | Application | Not registered yet |  |
| `eKEn` | Method | kes nearest items | PageItem | Registered (2026-12-11) |  |
| `eKEo` | Method | kes overlapping items | PageItem, Document, Spread, MasterSpread | Registered (2026-12-11) |  |
| `eKEp` | Method | kes repeat action | Application | Not registered yet |  |
| `eKEq` | Method | kes query | Document | Registered (2026-12-11) |  |
| `eKEr` | Method | kes remove recent files | Application | Not registered yet |  |
| `eKEt` | Method | kes index table | Document | Registered (2026-12-11) |  |
| `eKEv` | Event | kes after recent actions change | Application | Not registered yet |  |
| `eKEx` | Method | kes x path | Document | Registered (2026-12-11) |  |
| `eKFb` | Method | kes p d f page boxes | Application | Registered (2026-12-11) |  |
| `eKFd` | Method | kes plug in details | Application | Registered (2026-12-11) |  |
| `eKFe` | Method | kes guess encoding | Application | Registered (2026-12-11) |  |
| `eKFl` | Method | kes list objects | Document | Registered (2026-12-11) |  |
| `eKFm` | Method | kes smooth path | PageItem | Registered (2026-12-11) |  |
| `eKFo` | Method | kes p d f source pages | Application | Registered (2026-12-11) |  |
| `eKFp` | Method | kmcp print mark | Text, PageItem, Page | Registered (2026-12-11) |  |
| `eKFs` | Method | kes export s v g | PageItem | Registered (2026-12-11) |  |
| `eKFu` | Method | kes unicode name | Application | Registered (2026-12-11) |  |
| `eKFz` | Method | kes inflate | Application | Registered (2026-12-11) |  |
| `eKIA` | Event | kes after command | Document, Application | Registered (2026-12-11) |  |
| `eKIC` | Method | kes task changes | Application | Registered (2026-12-11) |  |
| `eKIF` | Method | kes glyphs of | Font | Not registered yet |  |
| `eKIG` | Method | kes glyph access | Font | Not registered yet |  |
| `eKIH` | Method | kes hyphenate | Language, VendorLanguage | Registered (2026-12-11) |  |
| `eKIP` | Method | kes export web p | Spread, MasterSpread, Page, PageItem | Registered (2026-12-11) |  |
| `eKIS` | Method | kes outline stroke | PageItem | Registered (2026-12-11) |  |
| `eKIT` | Method | kes export t i f f | Spread, MasterSpread, Page, PageItem | Registered (2026-12-11) |  |
| `eKIV` | Method | kes idml value | Application | Registered (2026-12-11) |  |
| `eKIW` | Method | kes set idml value | Application | Registered (2026-12-11) |  |
| `eKIa` | Method | kes antonyms | Language, VendorLanguage | Registered (2026-12-11) |  |
| `eKIc` | Method | kes is word correct | Language, VendorLanguage | Registered (2026-12-11) |  |
| `eKId` | Method | kes duplicate | Row, Column | Registered (2026-12-11) |  |
| `eKIe` | Method | kes task end | Application | Registered (2026-12-11) |  |
| `eKIg` | Method | kes pixel hash grid | Page | Registered (2026-12-11) |  |
| `eKIh` | Method | kes pixel hash | Page | Registered (2026-12-11) |  |
| `eKIi` | Method | kes move into | PageItem | Not registered yet |  |
| `eKIk` | Method | kes inks at | Page | Registered (2026-12-11) |  |
| `eKIm` | Method | kes move | Row, Column | Registered (2026-12-11) |  |
| `eKIn` | Method | kes on command | Application | Registered (2026-12-11) |  |
| `eKIo` | Method | kes offset path | PageItem | Registered (2026-12-11) |  |
| `eKIr` | Method | kes reset warning dialogs | Application | Registered (2026-12-11) |  |
| `eKIs` | Method | kes spelling suggestions | Language, VendorLanguage | Registered (2026-12-11) |  |
| `eKIu` | Method | kes unwatch command | Application | Registered (2026-12-11) |  |
| `eKIw` | Method | kes watch command | Application | Registered (2026-12-11) |  |
| `eKIy` | Method | kes synonyms | Language, VendorLanguage | Registered (2026-12-11) |  |
| `eKMa` | Method | kes add | kes caption lines | Registered (2026-12-11) |  |
| `eKMc` | Method | kes add content | Assignment | Registered (2026-12-11) |  |
| `eKMd` | Method | kes remove | kes caption line | Registered (2026-12-11) |  |
| `eKMg` | Method | kes get info provider description string | kes caption preference | Registered (2026-12-11) |  |
| `eKMh` | Method | kes key down | Application | Registered (2026-12-11) |  |
| `eKMi` | Method | kes insert glyph | Text | Registered (2026-12-11) |  |
| `eKMk` | Method | kmcp mark | Text, PageItem, Page | Registered (2026-12-11) |  |
| `eKMn` | Method | kes get num info providers | kes caption preference | Registered (2026-12-11) |  |
| `eKMp` | Method | kes p d f page count | Application | Registered (2026-12-11) |  |
| `eKMr` | Method | kes clear ruby | Text | Registered (2026-12-11) |  |
| `eKMs` | Method | kes task start | Application | Registered (2026-12-11) |  |
| `eKMt` | Method | kes trial | Application | Registered (2026-12-11) |  |
| `eKMu` | Method | kmcp unmark | Document | Registered (2026-12-11) |  |
| `eKMx` | Event | kes after text change | Story, Document, Application | Registered (2026-12-11) |  |
| `eKMy` | Method | kes do python | Application | Registered (2026-12-11) under an earlier name - to be applied for again | registered as "kmcp do python" |
| `eKVa` | Method | kes points along | PageItem | Registered (2026-12-11) |  |
| `eKVb` | Method | kes dots | PageItem | Registered (2026-12-11) |  |
| `eKVc` | Method | kes color from | Text, Story | Registered (2026-12-11) |  |
| `eKVd` | Method | kes draw part | PageItem | Registered (2026-12-11) |  |
| `eKVe` | Method | kes style each | Text, Story | Registered (2026-12-11) |  |
| `eKVf` | Method | kes record end | Application | Registered (2026-12-11) |  |
| `eKVg` | Method | kes fall | Application | Registered (2026-12-11) |  |
| `eKVi` | Method | kes put each | Application | Registered (2026-12-11) |  |
| `eKVl` | Method | kes colors at | PageItem | Registered (2026-12-11) |  |
| `eKVm` | Method | kes morph | PageItem | Registered (2026-12-11) |  |
| `eKVn` | Method | kes taper | PageItem | Registered (2026-12-11) |  |
| `eKVo` | Method | kes record web p | Spread, MasterSpread, Page, PageItem | Registered (2026-12-11) |  |
| `eKVp` | Method | kes plot | PageItem | Registered (2026-12-11) |  |
| `eKVr` | Method | kes round path | PageItem | Registered (2026-12-11) |  |
| `eKVs` | Method | kes shape | PageItem | Registered (2026-12-11) |  |
| `eKVt` | Method | kes type each | Text, Story | Registered (2026-12-11) |  |
| `eKVu` | Method | kes work out | Application | Registered (2026-12-11) |  |
| `eKVw` | Method | kes show now | Application | Registered (2026-12-11) |  |
| `eKVx` | Method | kes warp | PageItem | Registered (2026-12-11) |  |
| `eKWp` | Method | kes place s v g | Page | Registered (2026-12-11) |  |
| `eKWs` | Method | kes solid | Group | Registered (2026-12-11) |  |
| `eKWt` | Method | kes turn | PageItem | Registered (2026-12-11) |  |
| `eKWv` | Method | kes convert to paths | SVG | Registered (2026-12-11) |  |
| `nKDK` | Enumeration | kes kinsoku |  | Not registered yet |  |
| `nKDh` | Enumerator | hanging | kes kinsoku | Not registered yet |  |
| `nKDi` | Enumerator | pushed in | kes kinsoku | Not registered yet |  |
| `nKDo` | Enumerator | pushed out | kes kinsoku | Not registered yet |  |
| `nKEK` | Enumeration | kes window state kind |  | Not registered yet |  |
| `nKEi` | Enumerator | kes minimized | kes window state kind | Not registered yet |  |
| `nKEn` | Enumerator | kes normal | kes window state kind | Not registered yet |  |
| `nKEx` | Enumerator | kes maximized | kes window state kind | Not registered yet |  |
| `nKFK` | Enumeration | kes plug in kind |  | Registered (2026-12-11) |  |
| `nKFa` | Enumerator | adobe | kes plug in kind | Registered (2026-12-11) |  |
| `nKFr` | Enumerator | required | kes plug in kind | Registered (2026-12-11) | registered as "required_k" |
| `nKFt` | Enumerator | this | kes plug in kind | Registered (2026-12-11) | registered as "this_k" |
| `nKMA` | Enumerator | master page | kes destination state | Registered (2026-12-11) |  |
| `nKMB` | Enumerator | box | kmcp mark style | Registered (2026-12-11) |  |
| `nKMD` | Enumeration | kes destination state |  | Registered (2026-12-11) |  |
| `nKME` | Enumerator | failed | kes plug in state | Registered (2026-12-11) |  |
| `nKMF` | Enumerator | not for this product | kes plug in state | Registered (2026-12-11) |  |
| `nKMG` | Enumerator | ignore | kes plug in importance | Registered (2026-12-11) | registered as "ignore_k" |
| `nKMH` | Enumerator | hidden condition | kes destination state | Registered (2026-12-11) |  |
| `nKMI` | Enumeration | kes item part |  | Registered (2026-12-11) |  |
| `nKMJ` | Enumeration | kes epub page break source |  | Registered (2026-12-11) |  |
| `nKMK` | Enumeration | kes spelling error kind |  | Registered (2026-12-11) |  |
| `nKML` | Enumerator | loaded | kes plug in state | Registered (2026-12-11) | registered as "loaded_k" |
| `nKMM` | Enumeration | kmcp mark style |  | Registered (2026-12-11) |  |
| `nKMN` | Enumerator | note | kes destination state | Registered (2026-12-11) | registered as "note_k" |
| `nKMO` | Enumerator | overset | kes destination state | Registered (2026-12-11) |  |
| `nKMP` | Enumeration | kes plug in state |  | Registered (2026-12-11) |  |
| `nKMR` | Enumerator | critical | kes plug in importance | Registered (2026-12-11) |  |
| `nKMT` | Enumeration | kes tightness |  | Registered (2026-12-11) |  |
| `nKMU` | Enumeration | kes plug in importance |  | Registered (2026-12-11) |  |
| `nKMV` | Enumerator | very tight | kes tightness | Registered (2026-12-11) |  |
| `nKMX` | Enumerator | isbn | kes epub page break source | Registered (2026-12-11) |  |
| `nKMY` | Enumerator | other | kes epub page break source | Registered (2026-12-11) |  |
| `nKMZ` | Enumerator | uncapitalized sentence | kes spelling error kind | Registered (2026-12-11) |  |
| `nKMa` | Enumerator | any | kes item part | Registered (2026-12-11) |  |
| `nKMb` | Enumerator | kohaku blue pencil tool | UITools (added to kToolBoxEnumScriptElement) | Registered (2026-12-11) |  |
| `nKMc` | Enumerator | caret | kmcp mark style | Registered (2026-12-11) |  |
| `nKMd` | Enumerator | deleted | kes destination state | Registered (2026-12-11) |  |
| `nKMe` | Enumerator | other location | kes destination state | Registered (2026-12-11) |  |
| `nKMg` | Enumerator | not loaded | kes plug in state | Registered (2026-12-11) |  |
| `nKMh` | Enumerator | hidden layer | kes destination state | Registered (2026-12-11) |  |
| `nKMi` | Enumerator | hidden item | kes destination state | Registered (2026-12-11) |  |
| `nKMk` | Enumerator | misspelled | kes spelling error kind | Registered (2026-12-11) |  |
| `nKMl` | Enumerator | loose | kes tightness | Registered (2026-12-11) |  |
| `nKMm` | Enumerator | missing | kes destination state | Registered (2026-12-11) |  |
| `nKMo` | Enumerator | ok | kes destination state | Registered (2026-12-11) |  |
| `nKMp` | Enumerator | pasteboard | kes destination state | Registered (2026-12-11) |  |
| `nKMq` | Enumerator | repeated | kes spelling error kind | Registered (2026-12-11) |  |
| `nKMr` | Enumerator | not for this feature set | kes plug in state | Registered (2026-12-11) |  |
| `nKMs` | Enumerator | strike | kmcp mark style | Registered (2026-12-11) |  |
| `nKMt` | Enumerator | tight | kes tightness | Registered (2026-12-11) |  |
| `nKMv` | Enumerator | very loose | kes tightness | Registered (2026-12-11) |  |
| `nKMw` | Enumerator | wash | kmcp mark style | Registered (2026-12-11) |  |
| `nKMx` | Enumerator | unchecked | kes spelling error kind | Registered (2026-12-11) |  |
| `nKMy` | Enumerator | kes python |  | Registered (2026-12-11) under an earlier name - to be applied for again | registered as "Python" |
| `nKMz` | Enumerator | uncapitalized | kes spelling error kind | Registered (2026-12-11) |  |
| `nKWA` | Enumerator | cassini | kes shape name | Registered (2026-12-11) |  |
| `nKWB` | Enumerator | blob | kes shape name | Registered (2026-12-11) |  |
| `nKWC` | Enumerator | cycloid | kes shape name | Registered (2026-12-11) |  |
| `nKWE` | Enumerator | gear | kes shape name | Registered (2026-12-11) |  |
| `nKWF` | Enumerator | fern | kes shape name | Registered (2026-12-11) |  |
| `nKWG` | Enumerator | golden rectangle | kes shape name | Registered (2026-12-11) |  |
| `nKWH` | Enumerator | harmonograph | kes shape name | Registered (2026-12-11) |  |
| `nKWI` | Enumerator | epicycloid | kes shape name | Registered (2026-12-11) |  |
| `nKWK` | Enumerator | koch | kes shape name | Registered (2026-12-11) |  |
| `nKWL` | Enumerator | log spiral | kes shape name | Registered (2026-12-11) |  |
| `nKWM` | Enumerator | lemniscate | kes shape name | Registered (2026-12-11) |  |
| `nKWN` | Enumerator | snowflake | kes shape name | Registered (2026-12-11) |  |
| `nKWO` | Enumerator | gosper | kes shape name | Registered (2026-12-11) |  |
| `nKWP` | Enumerator | spirograph | kes shape name | Registered (2026-12-11) |  |
| `nKWR` | Enumerator | rings | kes shape name | Registered (2026-12-11) |  |
| `nKWS` | Enumeration | kes shape name |  | Registered (2026-12-11) |  |
| `nKWT` | Enumerator | hilbert | kes shape name | Registered (2026-12-11) |  |
| `nKWU` | Enumerator | superellipse | kes shape name | Registered (2026-12-11) |  |
| `nKWa` | Enumerator | sierpinski | kes shape name | Registered (2026-12-11) |  |
| `nKWb` | Enumerator | butterfly | kes shape name | Registered (2026-12-11) |  |
| `nKWc` | Enumerator | circle | kes shape name | Registered (2026-12-11) |  |
| `nKWd` | Enumerator | dragon | kes shape name | Registered (2026-12-11) |  |
| `nKWe` | Enumerator | epitrochoid | kes shape name | Registered (2026-12-11) |  |
| `nKWf` | Enumerator | flower | kes shape name | Registered (2026-12-11) |  |
| `nKWg` | Enumerator | golden spiral | kes shape name | Registered (2026-12-11) |  |
| `nKWh` | Enumerator | heart | kes shape name | Registered (2026-12-11) |  |
| `nKWi` | Enumerator | spiral | kes shape name | Registered (2026-12-11) |  |
| `nKWj` | Enumerator | tree | kes shape name | Registered (2026-12-11) |  |
| `nKWk` | Enumerator | knot | kes shape name | Registered (2026-12-11) |  |
| `nKWl` | Enumerator | lissajous | kes shape name | Registered (2026-12-11) |  |
| `nKWm` | Enumerator | maurer | kes shape name | Registered (2026-12-11) |  |
| `nKWn` | Enumerator | sunflower | kes shape name | Registered (2026-12-11) |  |
| `nKWo` | Enumerator | guilloche | kes shape name | Registered (2026-12-11) |  |
| `nKWp` | Enumerator | polygon | kes shape name | Registered (2026-12-11) | registered as "polygon_k" |
| `nKWq` | Enumerator | metaballs | kes shape name | Registered (2026-12-11) |  |
| `nKWr` | Enumerator | rose | kes shape name | Registered (2026-12-11) |  |
| `nKWs` | Enumerator | star | kes shape name | Registered (2026-12-11) |  |
| `nKWt` | Enumerator | teardrop | kes shape name | Registered (2026-12-11) |  |
| `nKWu` | Enumerator | superformula | kes shape name | Registered (2026-12-11) |  |
| `nKWv` | Enumerator | contours | kes shape name | Registered (2026-12-11) |  |
| `nKWw` | Enumerator | wave | kes shape name | Registered (2026-12-11) |  |
| `nKWx` | Enumerator | helix | kes shape name | Registered (2026-12-11) |  |
| `nKWy` | Enumerator | hypocycloid | kes shape name | Registered (2026-12-11) |  |
| `nKWz` | Enumerator | zigzag | kes shape name | Registered (2026-12-11) |  |
| `none` | Enumerator | none |  | InDesign's own |  |
| `norm` | Enumerator | normal |  | InDesign's own |  |
| `pKD1` | Property | kes x | PageItem | Registered (2026-12-11) |  |
| `pKD2` | Property | kes y | PageItem | Registered (2026-12-11) |  |
| `pKD3` | Property | kes pixel width | Image | Registered (2026-12-11) |  |
| `pKD4` | Property | kes pixel height | Image | Registered (2026-12-11) |  |
| `pKD5` | Property | kes path length | PageItem | Registered (2026-12-11) |  |
| `pKD6` | Property | kes missing mark glyphs | Story | Not registered yet |  |
| `pKD7` | Property | kes missing fonts | Document | Not registered yet |  |
| `pKDA` | Parameter | kes page | kes override | Registered (2026-12-11) |  |
| `pKDB` | Parameter | kes based on | kes new shortcut set | Registered (2026-12-11) |  |
| `pKDC` | Parameter | kes context | kes add shortcut, kes remove shortcut, kes action i d for shortcut | Registered (2026-12-11) |  |
| `pKDE` | Property | kes shortcut sets | Application | Registered (2026-12-11) |  |
| `pKDG` | Property | kes geometric bounds | Cell | Registered (2026-12-11) |  |
| `pKDH` | Property | kes height | PageItem | Registered (2026-12-11) |  |
| `pKDJ` | Property | kes hj violation | Line | Registered (2026-12-11) |  |
| `pKDK` | Property | kes keeps violation | Line | Registered (2026-12-11) |  |
| `pKDL` | Property | kes all shortcuts | Application | Registered (2026-12-11) |  |
| `pKDM` | Property | kes change count | Story, Document | Registered (2026-12-11) |  |
| `pKDN` | Parameter | kes name | kes new shortcut set, kes delete shortcut set | Registered (2026-12-11) | registered as "kes name_kk" |
| `pKDO` | Property | kes task start contents | Story | Registered (2026-12-11) |  |
| `pKDP` | Property | kes selected pages | Document | Registered (2026-12-11) |  |
| `pKDR` | Property | kmcp cancel requested | Application | Registered (2026-12-11) |  |
| `pKDS` | Property | kes shortcuts | MenuAction | Registered (2026-12-11) |  |
| `pKDT` | Property | kes tightness | Line | Registered (2026-12-11) | registered as "kes tightness_k" |
| `pKDU` | Property | kes spelling errors | Story, Document, Text, TextStyleRange | Registered (2026-12-11) |  |
| `pKDV` | Property | kes clipboard text | Application | Registered (2026-12-11) |  |
| `pKDW` | Property | kes width | PageItem | Registered (2026-12-11) |  |
| `pKDX` | Property | kes shortcut contexts | Application | Registered (2026-12-11) |  |
| `pKDY` | Property | kes hyphenation violation | Line | Registered (2026-12-11) |  |
| `pKDZ` | Property | kes defaults size | Application | Registered (2026-12-11) |  |
| `pKDa` | Parameter | kes point | kes inks at, kes contains, kes item at | Registered (2026-12-11) |  |
| `pKDb` | Property | kes labels | UIDBased, Document, Book, Table, Cell | Registered (2026-12-11) |  |
| `pKDc` | Parameter | kes locked | kes item at | Registered (2026-12-11) | registered as "kes locked_k" |
| `pKDd` | Property | kes caret line | Text | Registered (2026-12-11) |  |
| `pKDe` | Property | kes ends with hyphen | Line | Registered (2026-12-11) |  |
| `pKDf` | Property | kes selected links | Document | Registered (2026-12-11) |  |
| `pKDg` | Property | kes missing glyphs | Story, Document, Text, TextStyleRange | Registered (2026-12-11) |  |
| `pKDh` | Property | kes shortcut | ParagraphStyle, CharacterStyle, CellStyle, TableStyle, ObjectStyles | Registered (2026-12-11) |  |
| `pKDi` | Parameter | kes index | kes layout window | Registered (2026-12-11) |  |
| `pKDk` | Property | kes kept | Application | Registered (2026-12-11) |  |
| `pKDl` | Parameter | kes layer | kes put back | Registered (2026-12-11) |  |
| `pKDm` | Property | kes change counts | Story | Registered (2026-12-11) |  |
| `pKDn` | Parameter | kes name | kes idml value, kes set idml value, kes pin, kes pinned, kes unpin, kes keep, kes put back, kes drop kept | Registered (2026-12-11) | registered as "kes name_k" |
| `pKDo` | Property | kes overhang | Line | Not registered yet |  |
| `pKDp` | Parameter | kes part | kes contains | Registered (2026-12-11) |  |
| `pKDr` | Property | kes caret | Text | Registered (2026-12-11) |  |
| `pKDs` | Property | kes pins | Application | Registered (2026-12-11) |  |
| `pKDt` | Parameter | kes to | kes put back | Registered (2026-12-11) | registered as "kes to_k" |
| `pKDv` | Property | kes split | LayoutWindow | Registered (2026-12-11) |  |
| `pKDw` | Parameter | kes what | kes keep | Registered (2026-12-11) |  |
| `pKDx` | Property | kes alt text | Hyperlink | Registered (2026-12-11) |  |
| `pKDy` | Parameter | kes shortcut | kes style for shortcut, kes add shortcut, kes remove shortcut, kes action i d for shortcut | Registered (2026-12-11) | registered as "kes shortcut_k" |
| `pKDz` | Parameter | kes other | kes overlaps | Registered (2026-12-11) |  |
| `pKEA` | Property | kes recent actions | Application | Not registered yet |  |
| `pKEB` | Property | kes window bounds | Application | Not registered yet |  |
| `pKEF` | Property (argument) | kes files | argument of kesAddRecentFiles, kesRemoveRecentFiles | Not registered yet |  |
| `pKEI` | Property | kes import alert | Application | Not registered yet |  |
| `pKEP` | Property | kes remember window place | Application | Not registered yet |  |
| `pKER` | Property | kes page references | Story, Text (characters, words, insertion points, paragraphs...), TextStyleRange | Not registered yet |  |
| `pKES` | Property | kes window state | Application | Not registered yet |  |
| `pKEU` | Property | kes type units | Application | Not registered yet |  |
| `pKEV` | Parameter | kes include harmless | kesCheckFile | Not registered yet |  |
| `pKEW` | Property | kes watch actions | Application | Not registered yet |  |
| `pKEb` | Parameter | kes by | kes overlapping items | Registered (2026-12-11) |  |
| `pKEc` | Parameter | kes columns | kes index table | Registered (2026-12-11) |  |
| `pKEd` | Property | kes import messages | Application | Not registered yet |  |
| `pKEe` | Parameter | kes edge | kes items leaving | Registered (2026-12-11) |  |
| `pKEf` | Property | kes recent files | Application | Not registered yet |  |
| `pKEi` | Property | kes import problems | Application | Not registered yet |  |
| `pKEj` | Parameter | kes job | kes trial, kes with views held | Registered (2026-12-11) |  |
| `pKEk` | Parameter | kes stroke | kes overlapping items, kes items leaving | Registered (2026-12-11) |  |
| `pKEl` | Parameter | kes tolerance | kes duplicate items | Registered (2026-12-11) |  |
| `pKEm` | Parameter | kes most | kes nearest items | Registered (2026-12-11) |  |
| `pKEn` | Parameter | kes table | kes index table | Registered (2026-12-11) |  |
| `pKEo` | Parameter | kes objects | kes index table | Registered (2026-12-11) |  |
| `pKEp` | Parameter | kes parameters | kes query | Registered (2026-12-11) |  |
| `pKEr` | Parameter | kes reach | kes nearest items | Registered (2026-12-11) |  |
| `pKEs` | Parameter | kes sql | kes query | Registered (2026-12-11) |  |
| `pKEt` | Parameter | kes touch | kes overlapping items | Registered (2026-12-11) |  |
| `pKEu` | Parameter | kes outside too | kes items leaving | Registered (2026-12-11) |  |
| `pKEv` | Property | kes import alert harmless | Application | Not registered yet |  |
| `pKEw` | Property | kes last click | Application | Not registered yet |  |
| `pKEx` | Parameter | kes expression | kes x path | Registered (2026-12-11) |  |
| `pKFG` | Property | kes graphic fonts | Document | Registered (2026-12-11) |  |
| `pKFL` | Property | kes plug in list | Application | Registered (2026-12-11) |  |
| `pKFN` | Parameter | kes plug in | kes plug in details | Registered (2026-12-11) |  |
| `pKFS` | Property | kes task start stamp | Document | Not registered yet |  |
| `pKFU` | Property | kes underline offset | Font | Not registered yet |  |
| `pKFW` | Property | kes underline weight | Font | Not registered yet |  |
| `pKFa` | Property | kes from adobe fonts | Font | Registered (2026-12-11) |  |
| `pKFb` | Property | kes epub page break source | Document | Registered (2026-12-11) | registered as "kes epub page break source_k" |
| `pKFc` | Parameter | kes character | kes unicode name | Registered (2026-12-11) |  |
| `pKFd` | Property | kes plug ins with data | Document | Registered (2026-12-11) |  |
| `pKFe` | Parameter | kes kind | kes list objects | Registered (2026-12-11) |  |
| `pKFf` | Parameter | kes flatten | kes export s v g | Registered (2026-12-11) |  |
| `pKFg` | Parameter | kes at | kes inflate | Registered (2026-12-11) |  |
| `pKFh` | Parameter | kes length | kes inflate | Registered (2026-12-11) |  |
| `pKFi` | Property | kes install time | Font | Registered (2026-12-11) |  |
| `pKFj` | Property | kes is emoji font | Font | Registered (2026-12-11) |  |
| `pKFk` | Property | kes has color glyphs | Font | Registered (2026-12-11) |  |
| `pKFl` | Property | kes license u r l | Font | Registered (2026-12-11) |  |
| `pKFm` | Parameter | kes page number | kes p d f page boxes | Registered (2026-12-11) |  |
| `pKFn` | Parameter | kes corner angle | kes smooth path | Registered (2026-12-11) |  |
| `pKFo` | Parameter | kes noise level | kes smooth path | Registered (2026-12-11) |  |
| `pKFp` | Property | kes plug ins | Application | Registered (2026-12-11) |  |
| `pKFq` | Property | kes object counts | Document | Registered (2026-12-11) |  |
| `pKFr` | Property | kes copyright | Font | Registered (2026-12-11) |  |
| `pKFs` | Parameter | kes smoothing | kes smooth path | Registered (2026-12-11) |  |
| `pKFt` | Property | kes epub cover alt text | Document | Registered (2026-12-11) |  |
| `pKFu` | Parameter | kes outline text | kes export s v g | Registered (2026-12-11) |  |
| `pKFv` | Property | kes vendor | Font | Registered (2026-12-11) |  |
| `pKFw` | Parameter | kes with | kes export s v g | Registered (2026-12-11) |  |
| `pKFx` | Property | kes epub page break source text | Document | Registered (2026-12-11) |  |
| `pKFy` | Parameter | kes fidelity | kes smooth path | Registered (2026-12-11) |  |
| `pKFz` | Parameter | kes include deleted | kes list objects | Registered (2026-12-11) |  |
| `pKIA` | Property | kes actual font | Character | Registered (2026-12-11) |  |
| `pKIB` | Property | kes line boxes | Text | Registered (2026-12-11) |  |
| `pKIC` | Parameter | kmcp color | kmcp mark, kmcp print mark | Registered (2026-12-11) |  |
| `pKID` | Property | kes glyphs | Text, Story | Not registered yet |  |
| `pKIE` | Property | kes glyph substitutions | Text, Story | Not registered yet |  |
| `pKIF` | Parameter | kes to | kes inflate, kes export s v g, kes export web p, kes record web p, kes export t i f f | Registered (2026-12-11) |  |
| `pKIG` | Property | kes glyph ID | Character | Registered (2026-12-11) |  |
| `pKIH` | Parameter | kmcp prints | kmcp mark | Registered (2026-12-11) |  |
| `pKII` | Parameter | kes into | kesMoveInto | Not registered yet |  |
| `pKIJ` | Property | kes last command | Document | Registered (2026-12-11) |  |
| `pKIK` | Parameter | kes color space | kes export t i f f | Registered (2026-12-11) |  |
| `pKIL` | Property | kes layer comps | Image | Registered (2026-12-11) |  |
| `pKIM` | Property | kes use master grid | Page | Registered (2026-12-11) |  |
| `pKIN` | Property | kes name | Document | Registered (2026-12-11) |  |
| `pKIO` | Property | kes overrides | Story, Text, TextStyleRange | Registered (2026-12-11) |  |
| `pKIP` | Parameter | kes position | kes move, kes duplicate | Registered (2026-12-11) |  |
| `pKIQ` | Parameter | kes object | kes idml value, kes set idml value | Registered (2026-12-11) |  |
| `pKIR` | Parameter | kes reference | kes move, kes duplicate | Registered (2026-12-11) |  |
| `pKIS` | Property | kes selected path points | Application | Registered (2026-12-11) |  |
| `pKIT` | Property | kes uses transparency | Spread, MasterSpread, Page, PageItem | Registered (2026-12-11) |  |
| `pKIU` | Property | kes screen bounds | Panel | Registered (2026-12-11) |  |
| `pKIV` | Parameter | kes value | kes set idml value | Registered (2026-12-11) |  |
| `pKIW` | Parameter | kes word | kes is word correct, kes spelling suggestions, kes synonyms, kes antonyms, kes hyphenate | Registered (2026-12-11) |  |
| `pKIX` | Parameter | kes options | kes export web p, kes record web p, kes export t i f f | Registered (2026-12-11) |  |
| `pKIY` | Property | kes watched commands | Application | Registered (2026-12-11) |  |
| `pKIZ` | Parameter | kes lossless | kes export web p, kes record web p | Registered (2026-12-11) |  |
| `pKIa` | Property | kes layer comp | Image | Registered (2026-12-11) |  |
| `pKIb` | Parameter | kes bounds | kmcp mark, kmcp print mark, kes export web p, kes record web p, kes export t i f f, kes pixel hash | Registered (2026-12-11) |  |
| `pKIc` | Parameter | kes cols | kes pixel hash grid | Registered (2026-12-11) |  |
| `pKId` | Parameter | kes dpi | kes pixel hash, kes pixel hash grid | Registered (2026-12-11) |  |
| `pKIe` | Property | kes run in styles | Story, Text, TextStyleRange | Registered (2026-12-11) |  |
| `pKIf` | Parameter | kes offset | kes offset path | Registered (2026-12-11) |  |
| `pKIg` | Property | kes grid starting point | Page | Registered (2026-12-11) |  |
| `pKIh` | Parameter | kes handler | kes on command | Registered (2026-12-11) |  |
| `pKIi` | Property | kes spot colors | PDF | Registered (2026-12-11) |  |
| `pKIj` | Parameter | kes joins | kes offset path | Registered (2026-12-11) |  |
| `pKIk` | Property | kes selected | PathPoint | Registered (2026-12-11) |  |
| `pKIl` | Property | kes locked | Story | Registered (2026-12-11) |  |
| `pKIm` | Parameter | kes miter limit | kes offset path | Registered (2026-12-11) |  |
| `pKIn` | Property | kes use count | ParagraphStyle, CharacterStyle | Registered (2026-12-11) |  |
| `pKIo` | Property | kes out of date | XRefSource | Registered (2026-12-11) |  |
| `pKIp` | Property | kes spot channels | Image | Registered (2026-12-11) |  |
| `pKIq` | Parameter | kes quality | kes export web p, kes record web p | Registered (2026-12-11) |  |
| `pKIr` | Parameter | kes rows | kes pixel hash grid | Registered (2026-12-11) |  |
| `pKIs` | Property | kes text counts | Document, Story | Registered (2026-12-11) |  |
| `pKIt` | Property | kes destination state | XRefSource | Registered (2026-12-11) | registered as "kes destination state_k" |
| `pKIu` | Property | kes updated contents | XRefSource | Registered (2026-12-11) |  |
| `pKIv` | Property | kes mini save interval | Application, Document | Registered (2026-12-11) |  |
| `pKIw` | Property | kes word count | Document, Story | Registered (2026-12-11) |  |
| `pKIx` | Property | kes has transparency | PDF | Registered (2026-12-11) |  |
| `pKIy` | Parameter | kes script | kes do python | Registered (2026-12-11) under an earlier name - to be applied for again | registered as "kmcp script" |
| `pKIz` | Parameter | kes names | kes watch command, kes unwatch command, kes on command | Registered (2026-12-11) |  |
| `pKM0` | Parameter | kes file | kes p d f page count, kes inflate, kes p d f page boxes, kes p d f source pages, kes guess encoding, kes show in explorer | Registered (2026-12-11) |  |
| `pKM1` | Property | kes view center | LayoutWindow | Registered (2026-12-11) |  |
| `pKM2` | Property | kes view origin | LayoutWindow | Registered (2026-12-11) |  |
| `pKM3` | Property | kes emperor date | DatePreference | Registered (2026-12-11) |  |
| `pKM4` | Property | kes default composer | Application, Document | Registered (2026-12-11) |  |
| `pKM5` | Property | kes text | Annotation | Registered (2026-12-11) |  |
| `pKM6` | Property | kes target | Annotation | Registered (2026-12-11) |  |
| `pKM7` | Property | kes number | Footnote, EndnoteAnchor | Registered (2026-12-11) |  |
| `pKM8` | Property | kes number text | Footnote, EndnoteAnchor | Registered (2026-12-11) |  |
| `pKM9` | Property | kes note number text | Footnote, EndnoteAnchor | Registered (2026-12-11) |  |
| `pKMA` | Property | kes caption alignment | kes caption preference | Registered (2026-12-11) |  |
| `pKMB` | Property + Parameter | kes before string | kes add, kes caption line | Registered (2026-12-11) |  |
| `pKMC` | Property | kes caption preferences | Application, Document | Registered (2026-12-11) |  |
| `pKMD` | Property | kes descent | Font | Registered (2026-12-11) |  |
| `pKME` | Property | kes em box | Font | Registered (2026-12-11) |  |
| `pKMF` | Property | kes front book | Application | Registered (2026-12-11) |  |
| `pKMG` | Parameter | kes glyph | kes insert glyph | Registered (2026-12-11) |  |
| `pKMH` | Property | kes cap height | Font | Registered (2026-12-11) |  |
| `pKMI` | Property | kes icf box | Font | Registered (2026-12-11) |  |
| `pKMK` | Parameter | kmcp numbers | kmcp unmark | Registered (2026-12-11) |  |
| `pKML` | Property | kes placement | Panel | Registered (2026-12-11) |  |
| `pKMM` | Property | kes stories | TOCStyle | Registered (2026-12-11) |  |
| `pKMN` | Property | kes iconic | Panel | Registered (2026-12-11) |  |
| `pKMO` | Property | kes pointer | Application | Registered (2026-12-11) |  |
| `pKMP` | Property + Parameter | kes link info provider name | kes add, kes caption line | Registered (2026-12-11) |  |
| `pKMQ` | Property | kes q r code contents | PageItem | Registered (2026-12-11) |  |
| `pKMR` | Property | kes q r codes | Document | Registered (2026-12-11) |  |
| `pKMS` | Property | kes selected book contents | Book | Registered (2026-12-11) |  |
| `pKMT` | Parameter | kes items | kes put each, kes fall, kes add content | Registered (2026-12-11) |  |
| `pKMU` | Property | kes ascent | Font | Registered (2026-12-11) |  |
| `pKMV` | Property | kes applied t o c style | Story | Registered (2026-12-11) |  |
| `pKMW` | Property | kes last change | Story | Registered (2026-12-11) |  |
| `pKMX` | Property | kes bounding box | Font | Registered (2026-12-11) |  |
| `pKMY` | Parameter | kmcp style | kmcp mark, kmcp print mark | Registered (2026-12-11) |  |
| `pKMZ` | Property | kes closed | Panel | Registered (2026-12-11) |  |
| `pKMb` | Property | kmcp pipe | Application | Registered (2026-12-11) |  |
| `pKMc` | Property | kmcp blame | Application | Registered (2026-12-11) |  |
| `pKMe` | Property + Parameter | kes after string | kes add, kes caption line | Registered (2026-12-11) |  |
| `pKMg` | Property | kes group caption with image | kes caption preference | Registered (2026-12-11) |  |
| `pKMh` | Property | kmcp http | Application | Registered (2026-12-11) |  |
| `pKMi` | Parameter | index | kes get info provider description string | Registered (2026-12-11) | registered as "index_k" |
| `pKMj` | Property | kes parent page | Cell, Row | Registered (2026-12-11) |  |
| `pKMk` | Property | kes q r code color | PageItem | Registered (2026-12-11) |  |
| `pKMl` | Property | kes caption layer name | kes caption preference | Registered (2026-12-11) |  |
| `pKMm` | Parameter | kmcp label | kmcp mark, kmcp print mark | Registered (2026-12-11) |  |
| `pKMn` | Property | kes ruby on | Character | Registered (2026-12-11) |  |
| `pKMo` | Property | kes frame offset | kes caption preference | Registered (2026-12-11) |  |
| `pKMp` | Property | kes ruby base | Character | Registered (2026-12-11) |  |
| `pKMq` | Property | kes q r code type | PageItem | Registered (2026-12-11) |  |
| `pKMs` | Property | kes caption paragraph style i d | kes caption preference | Registered (2026-12-11) |  |
| `pKMv` | Parameter | kes key | kes key down | Registered (2026-12-11) |  |
| `pKMw` | Property | kes parent text frame | Cell, Row | Registered (2026-12-11) |  |
| `pKMx` | Property | kes x height | Font | Registered (2026-12-11) |  |
| `pKMy` | Property | kmcp dirty | Application | Registered (2026-12-11) |  |
| `pKMz` | Parameter | kes seconds | kmcp mark, kes fall | Registered (2026-12-11) |  |
| `pKVa` | Parameter | kes morph from | kes morph | Registered (2026-12-11) |  |
| `pKVb` | Parameter | kes morph to | kes morph | Registered (2026-12-11) |  |
| `pKVc` | Parameter | kes scale | kes plot, kes shape | Registered (2026-12-11) |  |
| `pKVd` | Parameter | kes radius | kes round path | Registered (2026-12-11) |  |
| `pKVe` | Parameter | kes characters | kes type each | Registered (2026-12-11) |  |
| `pKVf` | Parameter | kes formula | kes warp, kes plot, kes fall, kes work out, kes style each, kes type each, kes taper | Registered (2026-12-11) |  |
| `pKVg` | Parameter | kes together | kes draw part | Registered (2026-12-11) |  |
| `pKVh` | Parameter | kes shades | kes color from | Registered (2026-12-11) |  |
| `pKVi` | Parameter | kes picture | kes style each, kes color from, kes type each | Registered (2026-12-11) |  |
| `pKVj` | Property | kes ink | Text, Story | Registered (2026-12-11) |  |
| `pKVk` | Parameter | kes count | kes points along, kes work out | Registered (2026-12-11) |  |
| `pKVl` | Property | kes shapes | Application | Registered (2026-12-11) |  |
| `pKVm` | Parameter | kes milliseconds | kes show now | Registered (2026-12-11) |  |
| `pKVn` | Parameter | kes shape name | kes shape | Registered (2026-12-11) | registered as "kes shape name_k" |
| `pKVo` | Parameter | kes part to | kes draw part | Registered (2026-12-11) |  |
| `pKVp` | Parameter | kes places | kes put each, kes colors at, kes dots | Registered (2026-12-11) |  |
| `pKVr` | Parameter | kes part from | kes draw part | Registered (2026-12-11) |  |
| `pKVs` | Parameter | kes of | kes turn, kes solid, kes warp, kes round path, kes taper | Registered (2026-12-11) |  |
| `pKVt` | Parameter | kes stretch | kes plot, kes shape, kes style each, kes color from, kes type each | Registered (2026-12-11) |  |
| `pKVu` | Parameter | kes amount | kes morph | Registered (2026-12-11) |  |
| `pKVv` | Parameter | kes values | kes shape | Registered (2026-12-11) |  |
| `pKVw` | Parameter | kes loops | kes record web p | Registered (2026-12-11) |  |
| `pKVy` | Property | kes vertical | Story | Registered (2026-12-11) |  |
| `pKWa` | Parameter | kes angles | kes turn, kes solid | Registered (2026-12-11) |  |
| `pKWb` | Parameter | kes back | kes plot, kes shape | Registered (2026-12-11) |  |
| `pKWc` | Parameter | kes sides | kes solid | Registered (2026-12-11) |  |
| `pKWd` | Parameter | kes distance | kes turn, kes solid | Registered (2026-12-11) |  |
| `pKWg` | Parameter | kes source | kes place s v g | Registered (2026-12-11) |  |
| `pKWj` | Property | kes aki | Text (Story, Paragraph, Line, Character and the other ranges of text) | Not registered yet |  |
| `pKWk` | Property | kes kinsoku | Line | Not registered yet |  |
| `pKWl` | Parameter | kes light | kes solid | Registered (2026-12-11) |  |
| `pKWn` | Parameter | kes tints | kes solid | Registered (2026-12-11) |  |
| `pKWo` | Parameter | kes origin | kes place s v g | Registered (2026-12-11) |  |
| `pKWs` | Parameter | kes zoom | kes turn, kes solid | Registered (2026-12-11) |  |
| `pKWt` | Parameter | kes thickness | kes solid | Registered (2026-12-11) |  |
| `swvy` | Enumerator | wavy |  | InDesign's own |  |
