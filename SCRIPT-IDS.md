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

24 codes in version 0.4.0: 22 registered; 0 registered under an earlier name, to be applied for again with the new one; 1 not
registered yet, to be applied for; 1 are InDesign's own. Where Adobe's registry already held a name, it recorded
ours with _k or _kk added; InDesign matches the code, not the name, so scripts use the name in the third column.

InDesign's own: an enumerator named as one of InDesign's own enumerators (NONE, UNKNOWN, DEFAULT...) has InDesign's code.
InDesign reads an IDML or a snippet by these names, so one name must not stand for two codes while the plug-in is loaded.

| Code | Kind | Name | Object | Status | Note |
|---|---|---|---|---|---|
| `eKFp` | Method | kmcp print mark | Text, PageItem, Page | Registered (2026-12-11) |  |
| `eKMk` | Method | kmcp mark | Text, PageItem, Page | Registered (2026-12-11) |  |
| `eKMu` | Method | kmcp unmark | Document | Registered (2026-12-11) |  |
| `nKMB` | Enumerator | box | kmcp mark style | Registered (2026-12-11) |  |
| `nKMM` | Enumeration | kmcp mark style |  | Registered (2026-12-11) |  |
| `nKMb` | Enumerator | kohaku blue pencil tool | UITools (added to kToolBoxEnumScriptElement) | Registered (2026-12-11) |  |
| `nKMc` | Enumerator | caret | kmcp mark style | Registered (2026-12-11) |  |
| `nKMs` | Enumerator | strike | kmcp mark style | Registered (2026-12-11) |  |
| `nKMw` | Enumerator | wash | kmcp mark style | Registered (2026-12-11) |  |
| `nKWc` | Enumerator | circle | kes shape name | Registered (2026-12-11) |  |
| `pKDR` | Property | kmcp cancel requested | Application | Registered (2026-12-11) |  |
| `pKEU` | Property | kes type units | Application | Not registered yet |  |
| `pKIC` | Parameter | kmcp color | kmcp mark, kmcp print mark | Registered (2026-12-11) |  |
| `pKIH` | Parameter | kmcp prints | kmcp mark | Registered (2026-12-11) |  |
| `pKIb` | Parameter | kes bounds | kmcp mark, kmcp print mark, kes export web p, kes record web p, kes export t i f f, kes pixel hash | Registered (2026-12-11) |  |
| `pKMK` | Parameter | kmcp numbers | kmcp unmark | Registered (2026-12-11) |  |
| `pKMY` | Parameter | kmcp style | kmcp mark, kmcp print mark | Registered (2026-12-11) |  |
| `pKMb` | Property | kmcp pipe | Application | Registered (2026-12-11) |  |
| `pKMc` | Property | kmcp blame | Application | Registered (2026-12-11) |  |
| `pKMh` | Property | kmcp http | Application | Registered (2026-12-11) |  |
| `pKMm` | Parameter | kmcp label | kmcp mark, kmcp print mark | Registered (2026-12-11) |  |
| `pKMy` | Property | kmcp dirty | Application | Registered (2026-12-11) |  |
| `pKMz` | Parameter | kes seconds | kmcp mark, kes fall | Registered (2026-12-11) |  |
| `swvy` | Enumerator | wavy |  | InDesign's own |  |
