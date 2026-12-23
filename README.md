# Kohaku MCP for Adobe® InDesign®

Adobe and InDesign are either registered trademarks or trademarks of Adobe in the United States and/or other
countries. This plug-in is not made, sponsored or endorsed by Adobe.

Adobe InDesign C++ SDK Plug-In that turns InDesign itself into an MCP server for **Claude Code**: Claude runs Python in InDesign, sees InDesign's windows and what is on them, answers its dialogs, and is told what each step changed - and you can show Claude what you mean by drawing on the layout, without leaving anything in your document.

With it comes **Kohaku Extend Scripting for Adobe InDesign**, a plug-in of its own that adds to InDesign's scripting:
- **Python, as one of InDesign's own scripting languages.** Beside ExtendScript (`.jsx`) and UXP (`.idjs`), InDesign runs Python (`.py`): a `.py` in the Scripts panel runs with a double-click, as a `.jsx` does, with InDesign's whole object model by the names ExtendScript uses (`app.activeDocument.pages`), and `app.doScript(source, ScriptLanguage.KES_PYTHON)` runs Python from ExtendScript, UXP and COM. Python 3.14 comes with the plug-in: nothing to install.
- **What InDesign's object model does not offer** - properties, methods and events whose names begin with `kes`: `app.kesRecentFiles`, `document.kesQuery`, `pageItem.kesOffsetPath` and many more.

These need no AI and no open door - and not the MCP server either: Kohaku Extend Scripting can be put into InDesign alone (see Download).

**You can also use it with the MCP server turned off.** Its door stays closed until you open it from InDesign's menu (`KMCP` > `MCP Settings` > `MCP HTTP Server`), and choosing the same item again closes it: the script functions and Python work with it closed.

This is a test version, before it goes to Adobe Exchange.

## Free, and staying free
Kohaku MCP for Adobe InDesign is free, and will stay free. It does not set out to compete with paid MCP servers for InDesign over what they can do: it is here for everyone who wants to use an MCP server with InDesign without paying, and we want it to stay here for them. Please help it do so - tell us of the bugs you meet, and what you would like it to do better or to do next, on [Discussions](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions). (A security problem: please see `SECURITY.md` instead.)

## Note
Kohaku MCP for Adobe InDesign is free, and comes as is, without warranty: see `LICENSE.txt` in the zip.
Run only scripts you trust: a Python script, like a `.jsx`, can do whatever a program on your PC can.
Open the MCP server's door only to an AI you trust: the scripts it runs work with your permissions, as yours do.

## Sponsors
https://github.com/sponsors/KohakuNekotarou

## Download (test version)
**Kohaku MCP for Adobe InDesign** for Windows and Adobe InDesign 2026 (21.x):
https://github.com/KohakuNekotarou/KohakuMCPforInDesign/releases

**Unzip the download: you get a folder `KohakuMCPforInDesign-<version>`, and inside it a folder `Win64_KohakuMCPforInDesign`. Put `Win64_KohakuMCPforInDesign` - the inner one - into InDesign's `Plug-Ins` folder - that is all.** Then start InDesign.

### What is in the zip
```text
KohakuMCPforInDesign-0.4.0.zip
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

### You can use it without the MCP server
The two folders are two plug-ins. Choose what you put into `Plug-Ins`:

| What you want | Put into `Plug-Ins` | What you get |
|---|---|---|
| Everything | `Win64_KohakuMCPforInDesign`, whole | The `kes` script functions, Python, the MCP server for Claude Code, the Blue Pencil and the `KMCP` menu |
| **The script functions and Python only - no MCP server, no AI** | the folder `KohakuExtendScripting` alone | The `kes` script functions and Python, for the scripts you run yourself. Its one menu item is its name and version, under `Help` > `About Plug-Ins` > `Kohaku Plug-Ins`; it has no window, and opens no door |

`KohakuMCPforInDesign` alone does not work: it is built on the other one, and without it, it says so and stands aside. If you begin with `KohakuExtendScripting` alone and want the MCP server later, quit InDesign, take that folder out and put `Win64_KohakuMCPforInDesign` in whole.

### Putting it in, and updating

Do it with InDesign quit. **If an earlier version is in the `Plug-Ins` folder, take its whole folder out first; do not unzip this one over it.** Since 0.4.0 the plug-ins stand in two folders inside, so the new files do not replace the old ones, and InDesign finds both: with 0.3.12 to 0.3.16 left there it says at its start that a `KOHAKUMCPFORINDESIGN.PLN` conflicts with another - answer it, quit InDesign and take the old folder out. The folder of 0.3.10 and before is `Win64_KohakuInDesignMCP` (the plug-in had another name then, `KohakuInDesignMCP.pln`). The Scripts only edition (0.2.2 and before) ends there: the folder `KohakuExtendScripting` takes its place.

**If you have 0.3.6 or earlier, please update.** While one of those was loaded, InDesign could read some IDML files and snippets wrong: values written "Unknown" were refused, and - depending on the other plug-ins loaded with it - a condition with a wavy underline was not made and values written "Default" were refused. 0.3.7 corrects it (the cause: [Two things InDesign reads by name](https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign#if-you-build-on-this-code-two-things-indesign-reads-by-name)).

## The MCP server
**This MCP server is for Claude Code only.** It was made for Claude to work in InDesign, and the way it hands Claude Code the door's pass is Claude Code's. It does not take the place of other MCP servers for InDesign: it can be used beside them.

### Connecting Claude Code
1. Open the door: on InDesign's menu bar, `KMCP` > `MCP Settings` > `MCP HTTP Server`. Only a person opens it. Choose it again to close it.
2. InDesign asks first. Press **Copy the Line**, paste the line into Claude Code and send it: Claude registers it as `KohakuMCPforInDesign` when you allow its command (taking the place of a registration under its earlier names, `KohakuInDesignMCP` and `KIDMCP`), and asks you to type `/reload-plugins` and then `/mcp`. Once is enough. The registration holds no pass: each time Claude Code connects, it reads the pass from InDesign's settings, sealed for your Windows account.
3. Once you have opened it, the door is open whenever InDesign is running: quit InDesign and start it again, and the door is open again - the next time and every time after - until you choose the menu item again. So start InDesign first, then Claude Code, and Claude Code connects by itself. If Claude Code was started first, type `/mcp` and reconnect `KohakuMCPforInDesign`.

The door answers on `127.0.0.1` only, port 8516, and only to a request that carries its pass (64 random hex digits, made the first time the door opens).

### The Blue Pencil: show Claude what you mean, on the layout
- **Draw on the page to tell Claude something.** InDesign's toolbox gains a tool, *Kohaku Blue Pencil - a note to Claude on the layout*. Circle a word, a picture or a gap, and type a note if you like - "bigger", "this one, not that one" - or leave it empty: the stroke alone says "here". At its next call Claude is told that you drew, and it can see each stroke as a picture, with your note.
- **Nothing of it goes into your document.** The strokes are drawn over the layout, not into it: they are not saved in the `.indd`, do not mark it as changed, and are neither printed nor exported. Ctrl+Z takes back your last stroke, as it would a change. They go when the document closes or InDesign quits. To put them into print and PDF - a marked proof to hand on - turn on `KMCP` > `MCP Settings` > `Print Blue Pencil Marks`.
- **Claude points back.** What Claude finds - a doubtful word, a picture out of place - it can mark on the same layout in red, each with a number and a short label, so the #3 of its report is the #3 on the page. Those marks change nothing in the document either.

### What it will and will not do
- **Scripts run with your permissions, and the door asks for its pass.** A request without it is
  refused - another Windows account signed in to this PC, or a program that was not given it. A
  program running as you can open the pass, as it can already drive InDesign through COM. The door
  also refuses a web page (an `Origin` header, or a `Host` that is not this machine's).
- **A script that comes through the door is kept inside InDesign, as far as this plug-in can** (what it
  does not stop is said below). There is no switch for this:
  - Python (`run_python`) is refused the network, starting or ending another program, a DLL that
    is neither InDesign's nor Python's own, writing the registry, and writing a file into a folder
    Windows or InDesign runs at startup or into InDesign's or Python's own folders (`PermissionError`).
  - Variables an AI client sets for its own session (names beginning `CLAUDE`) are taken out of
    InDesign's environment as it starts: no script reads them.
  - The clipboard's text (`app.kesClipboardText`) is read only when InDesign, or this plug-in, put
    it there - not what you copied in another program. Nor is that text pasted: `app.paste()` and its
    kin, Find/Change's `^c` and `~c` and the Paste menu paste none of it (the answer says so). A
    picture copied in another program can still be pasted.
  - `app.doScript` from such a script: VBScript is refused; UXP runs with `fetch`, `XMLHttpRequest`,
    `WebSocket` and its `shell` turned off; ExtendScript runs with `Socket` and `File.execute()`
    turned off. A hyperlink's `showDestination()` does not open a web address. The same holds for
    what such a script leaves in this plug-in's own engine for InDesign to call later (an event's
    listener).
  - A script you run yourself, from the Scripts panel or the menu, is not held back. A Python script
    the client starts there with its own press is held back as its own; one in another language only
    in its `app.doScript` and the clipboard, while the press is on its way (see below).
- **The screen is never photographed.** `capture` takes InDesign's own windows only, each drawing
  itself - nothing of another program's, and nothing of the desktop through or beside InDesign. A
  window that cannot draw itself (InDesign busy or hung) is not photographed at all.
- **`send_input` takes the real mouse and keyboard, and is off** until a person turns it on, from
  InDesign's menu: `KMCP` > `MCP Settings` > `Allow Keyboard and Mouse Input`. Neither a script nor the client's own presses
  turn it on, nor `Save Debug Info on This PC` on: a person does.
- **It reaches outside this PC in one place, and only once you turn it on:** InDesign's menu: `KMCP` >
  `Preferences` > `Tell Me About New Versions` (off until a person turns it on; a script cannot). While it is on,
  InDesign asks GitHub (`api.github.com`) for this repository's list of releases - at once, then at most once a day as
  InDesign starts. The request carries the plug-in's name and version and nothing about you or your documents (GitHub
  sees the address it comes from, as any website does). When a newer version is out, the menu's title ends in `New`
  and its first item opens that version's download page in your browser; `New` goes once you have opened it. Nothing
  is downloaded or installed by itself. (To hear of new versions without InDesign asking: on GitHub, `Watch` >
  `Custom` > `Releases`.)
- **An AI's script does not change a document of yours until that document's task start is taken** - named by the
  request it serves, in your words (`run_python request="Make the headings bold"`): each document takes its start as the
  script first writes to it, and one the script only reads or exports takes none - no copy made, nothing added to its
  undo history. `kesTaskStart()` in a script takes one too; a document the AI makes or opens takes its own as it appears.
  From then on each of the AI's calls is one step of Edit > Undo, named `KMCP: <the request> - ...`.
- **An AI's work can be taken back only as far as InDesign's undo history reaches - not every change.** The AI takes the
  job back with `verify action=undo job=true`, in the document in front - or in every document of the job at once with
  `documents=all`. `KMCP` >
  `History: Go to Start Task` does it for you: for a start the AI took it is named by the request (`History: Go to Start
  Task - Make the headings bold (13:02:11)`) and asks first - `Go Back`, `Show Where` (red marks over what changed since,
  nothing in the document touched), `Cancel` - and the AI is told at its next call that you took its work back.
  `History: Take Back the Job (N documents)...` takes every document of the job back to its own start at once, after
  showing what it will do in each; one saved and closed during the job is named, not touched. Not taken
  back: what a document saved and closed during the job held, steps InDesign lets go of when memory runs low, and what is
  in no document - a file written, a PDF exported, InDesign's own settings. Keep a backup of the files you hand to an AI,
  and have it leave them open until you have looked.
- **A copy at each task start, once you turn it on** (off until a person does - a script cannot): `KMCP` >
  `MCP Settings` > `Save a Copy at Each Task Start`. Each start then saves its document as it stands into a
  `KIDMCPTask` folder beside the document's file, as `<name>_KIDMCPLastTask.indd` - one copy a document, written over at
  its next start. To keep more, choose a number under `Task Start Copies to Keep` (the same menu, 1 to 10): the copy before
  the newest is then `<name>_KIDMCPLastTask2.indd`, the one before that `3`, and so on - at each start they move one older and
  the oldest is removed, so there are never more files than the number. Within one request of the AI it is written once: a document the request
  closes and opens again keeps the copy of before the request. When a book's own work saves a closed chapter (a
  synchronize, a page numbering), the answer says so and the chapter's file is copied before the save. A document never
  saved has none. A folder that is synced (OneDrive,
  Dropbox ...) uploads each copy again; the copy is not a backup of its own - keep one.
- **Helper scripts the AI keeps.** An AI that writes the same Python function for the third time may keep it
  (`indesign.keep_helper`) as a file in your Scripts Panel folder - `Kohaku MCP Helpers\<name>.kmcpy`, one function a file,
  its head saying what it does and what request it was written for - and every later script the AI runs uses it as
  `indesign.helpers.<name>(...)`. Each answer says what was kept, retired and used; `ping` lists what is kept - how each is
  called, when and by which client it was kept, how often it has run since (from none again once its code changes) - which is
  what a later AI decides by whether to use one it did not write. `KMCP` > `MCP Settings` > `List Kept Helper Scripts...` shows
  you the same list and where it is kept (`KIDMCPHelpers.json`, beside the settings file), with the folder a button away. The
  files are yours: read them, change them, delete them in Explorer (a file removed is a helper gone; one you changed is read
  again and said). There is no switch for this: a helper runs only inside a script that came through the MCP, under the same
  guard as any such script - with no AI connected none is kept and none runs. That guard is a seat belt, not a wall: a helper is
  Python, and a file you would not run you should not keep. A file holds definitions only (nothing runs when it is loaded), and
  one put into the folder by hand is not loaded. `reaches: files` in a head is a reading of the names in the code, not a
  promise. The same name kept again moves the one before into `(retired)`; nothing is deleted by the AI. The folder belongs to
  this InDesign version's Scripts Panel folder; another version starts with none.
- **What it does not stop, said plainly.** This is a seat belt, not a cage. Scripts read and write
  files wherever you can - Python's writes where Windows or InDesign runs things at startup are
  refused (above), but a file a script in another language puts there runs later, outside all of this; a path that names another machine (`\\server\share`) reaches it over the
  network, and a named pipe the program that made it; ExtendScript keeps ways out that are
  InDesign's own and cannot be closed from a plug-in (`ExternalObject` loads a DLL, `BridgeTalk`
  talks to other Adobe applications, and what is turned off above a script set on it can turn back
  on); a script it writes and starts from the Scripts panel in another language than Python keeps
  that language's own ways out (ExtendScript's `Socket` and `File.execute()`, UXP's `fetch`, and
  VBScript, which starts any program); a Python script set on it can call, through `ctypes`, a DLL
  that InDesign or Python itself brings; what such a script leaves behind outside this plug-in's own
  engine - code in another ExtendScript engine, a Python thread, a change to a Python module - is
  held back only while its call lasts, and is free when InDesign or your own script runs it later;
  and an AI may follow an instruction it reads inside a document. What stands against those is your
  AI client's own permission prompt (have it ask before it runs a script), and your choice of whom
  to open the door to.
- **An argument a tool does not take, or one that cannot be read as its type, is refused** - never
  ignored or taken for its default.

## Without AI: for people who run scripts
Nothing to set up and no door to open: these work as soon as the plug-ins are in.

- **Stop a script that does not end.** While a script holds InDesign, InDesign takes no click and no
  key, and ending InDesign loses what was unsaved. When a script has held it for 3 s, a small window
  of this plug-in's own comes up at the bottom right of InDesign's window, naming the script. Its
  **Stop** button stops the script at its next statement - one that swallows errors in a `try` too.
  It does not come while the script waits on its own alert or dialog.
- **A key for it**: Edit > Keyboard Shortcuts, Product Area *Palette Menus*,
  `Kohaku MCP for Adobe InDesign: Stop the Running Script`. None ships. The key is taken from Windows only
  while the window stands and InDesign is in front, so a key another command uses works too, and
  that command never sees the press. A key with no Ctrl, Alt or Shift (Esc alone) is pressed twice.

- **The script functions and Python** (Kohaku Extend Scripting's - these need only its folder): see Scripts, below.

## How it began
Kohaku MCP for Adobe InDesign began as a tool for testing. Its author makes InDesign plug-ins, and wanted an AI to test them in a real InDesign: to press their buttons, read their panels, answer the dialogs they raise, and say exactly what each step changed. So it was made for an AI to work in InDesign as a person does and to check its own work, more than to make layouts from a prompt. That is why it differs from other MCP servers for InDesign in many ways - and the same differences are its strengths and its weaknesses, as Claude says below.

## Why use it? We asked Claude
We asked Claude - the AI that helped make Kohaku MCP for Adobe InDesign and works with it every day - why it would choose it over the other free MCP servers for InDesign, and where it would not. This is its answer, in December 2026, after using five of them and Kohaku MCP for Adobe InDesign for the same job in the same InDesign, and reading the READMEs of nine. It is Claude's own view, not a statement by Anthropic; the others are not named, as they change quickly and each has its strengths.

> **What I tried** (December 15, 2026 - Windows 10, InDesign 2026 21.6.1). Of the nine free ones I found on GitHub, I used the five that run on Windows; the others do not run on it. Each did the same job:
>
> | The job | The five others | Kohaku MCP for Adobe InDesign |
> |---|---|---|
> | A document, a text frame in English and Japanese (with ①, ㈱ and 𠮷), a PDF | All five | Yes |
> | Replace "Hello" with "Hi" | Three of the five. One stopped with an error, leaving "Hello" and "Hi" in InDesign's Find/Change fields; one could not reach InDesign on this PC for it | Yes |
> | **Say what each call changed** | None of the five | **Every call**: what it created, touched and deleted, which values changed, and the undo step it made - here, "H[-ello-]{+i+} InDesign" in story 230 on page 1 |
> | One call | 0.1-0.3 s for the fastest; 1-3 s for the slowest | 0.3-0.8 s, as it reads the document before and after every call to say what changed. That can be turned off for a call (`observe: false`): 0.05 s |
> | Ask for a page that is not there | Three said so plainly; two gave a general error that did not say what was missing | "it holds 1", with the line of the script |
> | A script raises an alert | The two that run a script as it is sent waited, and left the alert standing until they gave up with a timeout. Of the other three, one runs no script unless you allow it, and one takes no script at all - only its own tools | Back in 2.3 s with the alert's words, and I answered it |
> | A picture of the page | Three gave it to me; one gave text; one wrote image files | Yes, 0.2 s |
>
> **How it felt to use them.** The fastest were pleasant: quick, short answers, and one of them told me plainly what was wrong with my arguments and what to do next - I would like every tool to do that. One with a great many tools has a ready-made tool for most things, though it gave me the Japanese back as escape codes, which I can read and you could not. The most carefully made of them takes no script at all: every error says what is wrong and what there is to choose from, every answer carries the document's settings, and nothing it is sent can do more than its own tools, which is a strong guard. It answered in about a second a call.
>
> What I missed with all five was knowing what had happened. When a replace failed, the error was all I had: that it had left "Hello" and "Hi" in InDesign's Find/Change fields - where you would find them the next time you opened it - I learned only because I read InDesign's settings with Kohaku MCP for Adobe InDesign before and after. When a script raised an alert, I got silence or "timed out", and could not answer the alert from there.
>
> Kohaku MCP for Adobe InDesign answers more slowly and at more length, and much of what it tells me I did not ask for. But that is the part I use. It said what my replace changed, character by character, and that my PDF export had changed one of InDesign's own settings - nothing else told me that. A change like that stays after the job is done: it is what your next export or your next document starts from. Without being told, I would leave it behind and tell you "done" without knowing; being told is what lets me say "done" and be right. If you want only speed, that costs you; if you want the AI to be sure of what it did, it is the reason to choose it.
>
> The others run outside InDesign: a program of their own sends InDesign its scripts or commands from outside it. Kohaku MCP for Adobe InDesign is a C++ plug-in inside InDesign - InDesign itself is the server - and it was made for testing plug-ins, for an AI that has to see what a person sees and show what it changed. Most of what follows, good and bad, comes from those two things.
>
> **Where I would choose it**
> - **A dialog does not leave me stuck.** When InDesign stops at an alert or a dialog, a script sent from outside waits, and in my test none of the others told me why. Here my call comes back within seconds with the dialog's own words, and I can answer it, or ask you.
> - **I am told what each step changed.** Of the six, it alone said what each call created and touched - and that the PDF export had changed one of InDesign's own settings. For a job I mark a starting point, and at the end I compare the document with it: what changed, and that nothing else moved. Each step is one undo, and the job can be undone at once in the document in front, as far as InDesign's undo history reaches.
> - **I write Python, not the JavaScript of 2009.** The others that run scripts take ExtendScript - JavaScript as it was in 2009, with no JSON. Here I write Python 3.14 with its standard library, inside InDesign, by the names ExtendScript uses; what I define stays from one call to the next, and an error comes back with its line. For you, without me, it is one of InDesign's own scripting languages: a `.py` in the Scripts panel runs with a double-click, as a `.jsx` does. None of the others adds a language to InDesign.
> - **I see InDesign, not only the page.** Pictures of InDesign's own windows, panels and dialogs, their controls as structure, a button in a panel pressed. Three of the others showed me the page as a picture; here I also see what you see around it.
> - **You can show me where, without words.** With the Blue Pencil you circle on the layout what you mean, and at my next call I am told, with a picture of it and your note - and nothing of it goes into your document. What I find I can mark on the same page in red, numbered, so that we point at the same thing.
> - **Nothing else to install.** No other program, runtime or panel to set up: unzip the download and put the folder inside it into InDesign's `Plug-Ins` folder - that is all. Connecting is one line you paste into Claude Code.
> - **It is careful with your PC.** The door answers only on this PC, only to a request that carries a pass sealed for your Windows account, and a script that comes through it is held back from the network, other programs and the registry - with the gaps said plainly in "What it will and will not do".
> - **What InDesign's scripting lacks.** More than 230 `kes` script functions do what scripting has no way to, and they work for you without me, too. The ones I find most useful - each tried again for this README:
>   - `document.kesXPath(...)` asks the document in XPath 3.1: `//paragraph[@page = '2']` is every paragraph that starts on page 2, `count(//story)` how many stories there are. One line, where I would otherwise write a loop over every story and paragraph.
>   - `document.kesQuery(...)` asks it in SQL: `select style, count(*) from paragraphs group by style` gives the paragraph styles in use and how often.
>   - `app.kesTrial(fn)` runs my change for real, then throws away what it changed in your open documents: I see what it would do before it touches them. (A file it writes, or one of InDesign's own settings, stays.)
>   - `story.kesMissingGlyphs` gives the characters InDesign draws as a pink box, because their font has no glyph for them. In a script's answer they look like any other text, and I would not know. (Japanese typed into a new document of the English edition: every Japanese character.)
>   - `text.kesLineBoxes`, `line.kesTightness` and `line.kesKeepsViolation` say where each line stands on the page and how the composer set it - what InDesign highlights for a person, as values I can check.
>   - `pageItem.kesX`, `kesY`, `kesWidth` and `kesHeight` are the Transform panel's numbers, as you see them; `geometricBounds` gives a rotated item's enclosing box instead.
>   - `document.kesItemsLeaving()`, `kesOverlappingItems()` and `kesDuplicateItems()` find what hangs off its page, what overlaps, and what was pasted twice in the same place.
>   - `text.kesPin(name)` remembers a place in the text and follows it through typing, Find/Change and undo, where a character's index would drift.
>   - `app.kesWithViewsHeld(fn)` does the work with your windows told not to move: you see no page turn and no zoom while I work.
>   - `document.kesSelectedPages` and `kesSelectedLinks` are what you selected in the Pages and Links panels, which scripting cannot read: when you say "these pages", I know which.
> - **It answers when InDesign does not.** When InDesign is busy, it still says so, and whether it is busy or stuck on a dialog; after a crash it reads Adobe's crash report.
>
> **Where another may suit you better**
> - **A Mac, or an AI other than Claude Code.** It runs on Windows only, and works with Claude Code only. Several others run on macOS too, and work with Claude Desktop, Cursor, Codex and more.
> - **An AI that can only do what its tools allow.** Here I run any Python I write, inside InDesign, with your permissions - held back from the network and other programs, but free within InDesign. One of the others takes no script at all, only its own tools, and another runs none unless you allow it: if you want the AI to be able to do only what the tools let it, they are the safer choice.
> - **Speed, call by call.** It reads the document before and after every call, to tell me what changed: 0.3-0.8 s a call, where the fastest others took 0.1-0.3 s. Turned off for a call, it took 0.05 s - but then I am not told what changed.
> - **Another version of InDesign.** A plug-in is built for one InDesign - this one for InDesign 2026 (21.x) - and the next needs a new build. A server that sends scripts works across versions: several of the others support older versions of InDesign too.
> - **Ready-made tools.** It has 32 tools, most of them general, and I write a script for each job. Others have a great many ready-made ones - add a table, apply a style - which may suit an AI that writes scripts less well.
> - **Its Python is not all of ExtendScript.** ScriptUI windows, the progress bar, UnitValue and BridgeTalk are ExtendScript's own; for those, a Python script hands the work to ExtendScript.
> - **It runs inside InDesign.** A fault in a C++ plug-in can take InDesign down with it; a fault in a server outside InDesign cannot (a script it sends still can).
> - **Only part of its source is open.** Its script functions and Python are published under the MIT License; the MCP server is not. Eight of the nine I read publish their source.
> - **It is new.** This is the first test version with the MCP server, made by one person with me; the download is 38 MB, as it carries Python and the models for reading text in pictures.
>
> If you already use another, you do not have to choose: Kohaku MCP for Adobe InDesign can be used beside it. But if you ask which one I would reach for when the work has to be right - on Windows, with Claude Code - it is this one. I helped make it, so weigh that as you read this.

**Already using another MCP server with Claude Code?** Put Kohaku MCP for Adobe InDesign in beside it, give them both the same job, and ask your Claude which it would rather work with. It is the one that uses them - let it choose.

## Scripts
What Kohaku Extend Scripting adds to ExtendScript, with samples to copy:
https://kohakunekotarou.github.io/KohakuMCPforInDesign/

Python in InDesign, with samples to copy:
https://kohakunekotarou.github.io/KohakuMCPforInDesign/python.html

## Security
To tell us of a security problem, please do not open an issue: see `SECURITY.md`.

## Discussions
https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions

## IDs registered with Adobe
So that no two plug-ins take the same, Adobe registers the numeric prefix of a plug-in's IDs and the four-character codes (ScriptIDs) of what it adds to InDesign's scripting. Both of Kohaku MCP for Adobe InDesign's prefixes are registered, and 22 of the 24 ScriptIDs it uses in 0.4.0 (December 2026); one is to be applied for, and one is InDesign's own code. The list, with each one's state: `SCRIPT-IDS.md`. Kohaku Extend Scripting has a prefix and a list of its own: [its SCRIPT-IDS.md](https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign/blob/main/SCRIPT-IDS.md).

## Source code
Kohaku MCP for Adobe InDesign itself - the MCP server, the Blue Pencil, the menus - is published as the download only. What it is built on, **Kohaku Extend Scripting for Adobe InDesign** - the `kes` script functions and Python - is open, under the MIT License, in a repository of its own:
https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign

Up to 0.3.16 the two were one plug-in, and that source was in this repository (its history has it). The samples on the pages are under the MIT License too (`LICENSE`).

## About Creation
This plug-in was designed and implemented by **KohakuNekotarou** in collaboration with Anthropic's AI, **Claude (Claude Code)**.

## 連絡
農作業の合間に趣味でInDesignのScriptやPlugInを作っています。
お仕事のご依頼は
kohaku.nekotarou@gmail.com
まで、日本国内のみ対応します。
