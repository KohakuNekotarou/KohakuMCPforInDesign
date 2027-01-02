# Kohaku MCP for Adobe® InDesign®

**InDesign with functions it never had, Python among its scripting languages, and Claude working inside it.**

Free, for Windows and Adobe InDesign 2026 (21.x). You put one folder into `Plug-Ins`, and there is nothing else to install.

A script can only do what InDesign's scripting lets it do. This is a plug-in, written in C++ with Adobe's InDesign SDK, and it runs inside InDesign. Where InDesign had no function for a job, the plug-in adds one - for your own scripts, and for Claude.

It is made in spare time and given to everyone. If it helps you, please help it go on: [**Sponsors**](https://github.com/sponsors/KohakuNekotarou)

## [Download](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/releases)

One zip, for Windows and InDesign 2026: [how to put it in](#put-it-in).

## Samples and help

- [**Script functions**](https://kohakunekotarou.github.io/KohakuMCPforInDesign/) - every function the plug-in adds, with samples to copy. The new ones are marked.
- [**Python in InDesign**](https://kohakunekotarou.github.io/KohakuMCPforInDesign/python.html) - how to run it, with samples to copy.
- [**Actions**](https://kohakunekotarou.github.io/KohakuMCPforInDesign/actions.html) - what each of the ready-made Actions in the `KMCP` menu does: what to select, what comes of it, with pictures.
- [**Discussions**](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions) - questions, wishes and reports.

<sub>Adobe and InDesign are either registered trademarks or trademarks of Adobe in the United States and/or other countries. This plug-in is not made, sponsored or endorsed by Adobe.</sub>

## What it gives you

### Functions InDesign does not have

More than 300 additions to InDesign's scripting, for ExtendScript, UXP, COM and Python. Their names begin with `kes`.

```javascript
var doc = app.activeDocument;

doc.kesShortBleeds();                       // what stops short of the bleed, at which edge, and by how much
doc.stories[0].kesMissingGlyphs;            // the characters that would print as pink boxes
doc.kesXPath("//paragraph[@page = '2']");   // every paragraph that starts on page 2
doc.kesQuery("select style, count(*) from paragraphs group by style");   // which styles are used, and how often
doc.kesCheckReferences();                   // cross-references, contents and index that no longer agree with the text
doc.stories[0].kesVertical = true;          // vertical Japanese, in the English edition of InDesign too
doc.pages[0].kesExportWebP(new File(Folder.desktop + "/page-1.webp"));
doc.rectangles[0].kesShape("rose");         // the frame's path becomes a curve drawn by a formula
```

![Six frames given named shapes: rose, guilloche, superformula, harmonograph, gear and butterfly](images/shapes.webp)

<sub>Six frames after `kesShape`, exported with `kesExportWebP`. They are InDesign's own paths: change their stroke, fill them, put text or a picture in them.</sub>

[Every function, with samples to copy](https://kohakunekotarou.github.io/KohakuMCPforInDesign/)

### XSLT 3.0

InDesign's own XSLT is 1.0, of 1999. The plug-in brings a processor of its own for **XSLT 3.0, XPath 3.1 and XQuery 3.1**. There is nothing to install, and nothing goes over a network.

```javascript
app.kesXSLT(File("C:/work/article.xml"), File("C:/work/article.xsl"), File("C:/work/article.html"));
app.kesXQuery(File("C:/work/article.xml"), "count(//fig)");
app.kesValidateXML(File("C:/work/article.xml"));                 // each fault, with its file and line
app.activeDocument.kesCompareXML(File("C:/work/article.xml"));   // what the XML made of this document has lost
```

- **`File` > `Import XML` takes a stylesheet of version 2.0 or 3.0 too**, and finds the files of a DTD that is made of many (JATS, DocBook). A 1.0 stylesheet is run by InDesign, as before.
- XML is checked against its DTD, an XML Schema 1.1 or a Schematron schema.
- In Python, `indesign.update_xml(doc, 'new.xml')` puts new data into a document made from XML: only what differs, so what you changed by hand stays. It lists the changes first, and makes them with `apply=True`.
- Not there: `json-to-xml()`; and a stylesheet that streams runs, but reads the whole document first.

### Python, beside ExtendScript and UXP

Put a `.py` file into the Scripts panel and double-click it, as you would a `.jsx`. InDesign's objects have the names you know from ExtendScript, and Python's standard library is there. Python 3.14 comes in the folder; a Python on your PC is neither needed nor used.

```python
import csv

doc = app.documents.add()
frame = doc.pages[0].textFrames.add(geometricBounds=[20, 20, 120, 190])
with open(r'C:\work\prices.csv', encoding='utf-8') as f:
    frame.contents = '\r'.join('\t'.join(row) for row in csv.reader(f))
frame.texts[0].convertToTable()
```

From ExtendScript, UXP and COM, InDesign's own `app.doScript(source, ScriptLanguage.KES_PYTHON)` runs it too.

[Python in InDesign, with samples to copy](https://kohakunekotarou.github.io/KohakuMCPforInDesign/python.html)

### A pencil for telling Claude what you mean

"The picture on the left, no, the smaller one" is hard to write and easy to circle. The toolbox gains a **Blue Pencil**: circle a word, a picture or a gap, and add a note if you like - "bigger", "this one, not that one". Claude is told that you drew, and sees the stroke and the note. When Claude finds something, it marks the same layout in red, with numbers, so that #3 in its answer is #3 on the page.

Neither goes into your document. The strokes are not saved in the `.indd`, not printed and not exported, and the document does not count as changed; they go when it closes. (To hand on a marked proof, turn on `KMCP` > `MCP Settings` > `Print Blue Pencil Marks`.)

### Write to Claude without leaving InDesign

A bar at the foot of InDesign's window shows what Claude said last, and has a line to write in. Enter sends your message to Claude Code in its terminal, and `History` opens what was said before. If several Claude Codes are at work, a list says which one you are talking with. To put the bar away: `KMCP` > `MCP Settings` > `KMCP Messages`. (With Claude Code in its desktop app or in an editor you see what it says, but cannot write to it from here.)

### Claude checks its own work

An AI that says "done" may not know what else it moved. Here, a copy of the document is kept in memory from before Claude's first change - about 2 to 3 MB, nothing on your disk. When the job ends, Claude compares: the text edit by edit, every value that differs, and how each page looks, dot by dot, out to the bleed and the pasteboard.

Asked *"Page 1: the box is 1,280 yen now, and make the text a little larger"*, it changed the price and the style. This is what the comparison told it:

```text
text [Body]: ...them. A box of the week is 1,2[-0-]{+8+}0 yen, and you choose what goe... (p.1)
ParagraphStyle 245 "Body": leading: 15 pt -> 17 pt; pointSize: 11 pt -> 13 pt
looks different: p.1-3 (3 of 3 pages)
```

Page 1 was asked for. The style reached pages 2 and 3 as well, where a line now breaks differently - and Claude is shown it, as it was and as it is:

![Page 2 as it was, and as it is: the text is larger and runs to a third line](images/was-and-is.webp)

### A dialog does not stop the work

When InDesign raises an alert, a script sent from outside waits until somebody presses a button. Here Claude gets the alert's words within seconds, and answers it, or asks you.

### It knows Japanese typesetting

Vertical text in the English edition of InDesign. Characters that would print as pink boxes, ruby that the paragraph's composer does not draw, what kinsoku did to a line, the aki round each character: what a person has to look for by eye, a script can ask, and Claude checks before you print.

### You do not need an AI

The download holds two plug-ins, and you choose what to put in.

| Put into `Plug-Ins` | You get |
|---|---|
| `Win64_KohakuMCPforInDesign`, whole | Everything: the script functions, Python, the MCP server for Claude Code, the Blue Pencil and the `KMCP` menu |
| only the folder `KohakuExtendScripting` inside it | **The script functions and Python.** No MCP server, no window, no door - only its name under `Help` > `About Plug-Ins` > `Kohaku Plug-Ins` |

With everything in, you can still leave the MCP server off: it stays closed until you open it. And you get one thing more for your own scripts. When a script has held InDesign for 3 seconds, a small window comes up with a **Stop** button, so a script that never ends no longer costs you your unsaved work. (A key can be given to it: Edit > Keyboard Shortcuts, *KMCP Menu*, `Stop the Running Script`.)

## Put it in

1. Quit InDesign. If an earlier version is in `Plug-Ins`, take its whole folder out first; do not unzip over it.
2. Unzip the [download](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/releases). Inside `KohakuMCPforInDesign-0.6.0` is a folder `Win64_KohakuMCPforInDesign`: put that inner folder into InDesign's `Plug-Ins` folder.
3. Start InDesign.

That is all. If you have only used the script functions and want the MCP server later, take the folder `KohakuExtendScripting` out and put `Win64_KohakuMCPforInDesign` in whole: the MCP server is built on it and does not work alone.

<details>
<summary>Coming from an earlier version</summary>

- Since 0.4.0 the plug-ins stand in two folders inside `Win64_KohakuMCPforInDesign`, so new files do not replace the old ones. If InDesign says at its start that a `KOHAKUMCPFORINDESIGN.PLN` conflicts with another, an old one is still there: answer it, quit InDesign and take the old folder out.
- The folder of 0.3.10 and before is `Win64_KohakuInDesignMCP`. The Scripts only edition ended at 0.2.2: the folder `KohakuExtendScripting` takes its place.
- **If you connected Claude Code with 0.5.4 or before, connect it once more.** The line that connects it was made quicker in 0.5.5: with the old one Claude Code now and then says that the server needs authentication. Run `claude mcp remove KohakuMCPforInDesign -s user` in a terminal, then choose `KMCP` > `MCP Settings` > `MCP HTTP Server` twice (the first closes the door, the second opens it), press **Copy the Line**, and paste it into Claude Code.
- If Claude Code knows the server under an earlier name (`KohakuInDesignMCP`, `KIDMCP`), connect it again: the new registration takes the old one's place.
- **If you have 0.3.6 or earlier, please update.** While it was loaded, InDesign could read some IDML files and snippets wrong: values written "Unknown" were refused, and with some other plug-ins a condition with a wavy underline was not made and values written "Default" were refused. 0.3.7 corrected it ([the cause](https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign#if-you-build-on-this-code-two-things-indesign-reads-by-name)).

</details>

<details>
<summary>What is in the zip</summary>

```text
KohakuMCPforInDesign-0.6.0.zip
  Win64_KohakuMCPforInDesign
    KohakuExtendScripting                      the script functions and Python - works alone
      KohakuExtendScripting.pln, KohakuExtendScriptingUI.pln
      (KohakuExtendScripting Resources), (KohakuExtendScriptingUI Resources)
      KohakuExtendScripting-python             Python 3.14, as python.org ships it
      LICENSE.txt (MIT), THIRD-PARTY-NOTICES.txt
    KohakuMCPforInDesign                       the MCP server - needs the folder above
      KohakuMCPforInDesign.pln, KohakuMCPforInDesignUI.pln
      (KohakuMCPforInDesign Resources), (KohakuMCPforInDesignUI Resources)
      KohakuMCPforInDesign-ocr                 the models that read the text in a picture
      LICENSE.txt, THIRD-PARTY-NOTICES.txt
```

</details>

## Connect Claude Code

The MCP server is made for [Claude Code](https://code.claude.com/docs), and works with nothing else. You can keep other MCP servers for InDesign beside it.

1. In InDesign, choose `KMCP` > `MCP Settings` > `MCP HTTP Server`. Only a person can open this door; the same item closes it.
2. InDesign asks first. Press **Copy the Line**, paste the line into Claude Code and send it. Claude registers the server when you allow its command, and asks you to type `/reload-plugins` and then `/mcp`.

You do this once. From then on the door is open whenever InDesign is running, until you close it. Start InDesign before Claude Code; if Claude Code was first, type `/mcp` and reconnect `KohakuMCPforInDesign`.

## Before you hand it your work

- **The door is on your PC only** (`127.0.0.1`, port 8516), and answers only a request with its pass, which is sealed for your Windows account.
- **A script from the AI is held inside InDesign.** Its Python is refused the network, other programs and the registry.
- **Your screen is never photographed**, only InDesign's own windows. The real mouse and keyboard are off until you allow them.
- **The message bar reads the conversation Claude Code keeps on your PC**, to show it to you, and types what you send into Claude Code's terminal. It sends nothing of it anywhere else, and you can [put it away](SAFETY.md#writing-to-claude-from-indesign).
- **These are seat belts, not walls.** What they do and do not stop is said in full in [SAFETY.md](SAFETY.md). Open the door only to an AI you trust, and let your AI client ask you before it runs a script.
- **Keep a backup.** Claude's changes can be undone only as far as InDesign's own undo history reaches, and InDesign lets old steps go when memory runs low.

This is a test version, before it goes to Adobe Exchange. It comes as is, without warranty (`LICENSE.txt` in the zip).

## What Claude says about it

We gave Claude the same job in this and in five other free MCP servers for InDesign, and asked which it would choose, and where it would not choose this one.

> What I missed with all five was knowing what had happened. ... When a script raised an alert, I got silence or "timed out", and could not answer the alert from there. ... [This one] said what my replace changed, character by character, and that my PDF export had changed one of InDesign's own settings - nothing else told me that. ... Without being told, I would leave it behind and tell you "done" without knowing; being told is what lets me say "done" and be right.

The whole answer, with its measurements and with the cases where another suits you better: [CLAUDES-VIEW.md](CLAUDES-VIEW.md). Claude helped to make this one, so weigh that as you read. Better still, put it in beside the one you use, give both the same job, and ask your own Claude.

## Free, and staying free

It began as a tool for testing: its author makes InDesign plug-ins, and wanted an AI that could press their buttons, read their panels, answer their dialogs and say exactly what had changed. It is now here for everyone who wants to use an MCP server with InDesign without paying, and it will stay free.

You can help it stay. Tell us on [Discussions](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions) of the bugs you meet and of what you wish InDesign could do. For a security problem, please see [SECURITY.md](SECURITY.md) instead. And if you can, [sponsor the work](https://github.com/sponsors/KohakuNekotarou).

## Source and IDs

- **Kohaku Extend Scripting for Adobe InDesign** - the `kes` functions and Python - is open source, under the MIT License: https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign
- The MCP server, the Blue Pencil and the menus are published as the download only, and so are [some parts of Kohaku Extend Scripting](https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign#what-is-not-in-it). All of it is written with great care not to infringe anyone's patent. Still, nobody can be sure of knowing every patent there is, and source code, once published, cannot be taken back. So, to be on the safe side, what is not open stays closed.
- So that no two plug-ins take the same IDs, Adobe keeps a registry. Both of this plug-in's prefixes are registered, and 21 of the 24 ScriptIDs it uses in 0.6.0; two are to be applied for, and one is InDesign's own. The list: [SCRIPT-IDS.md](SCRIPT-IDS.md). Kohaku Extend Scripting has [a list of its own](https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign/blob/main/SCRIPT-IDS.md).

Designed and made by **KohakuNekotarou** with Anthropic's AI, **Claude (Claude Code)**.

## 連絡
農作業の合間に趣味でInDesignのScriptやPlugInを作っています。
お仕事のご依頼は
kohaku.nekotarou@gmail.com
まで、日本国内のみ対応します。
