# What it will and will not do

You are about to let an AI work in your InDesign. This page says what **Kohaku MCP for Adobe InDesign** holds back, what it does not, and what happens to your documents. The short form is in the [README](README.md).

- [The door](#the-door)
- [What a script from the AI is refused](#what-a-script-from-the-ai-is-refused)
- [What it does not stop, said plainly](#what-it-does-not-stop-said-plainly)
- [Your screen, mouse and keyboard, and the internet](#your-screen-mouse-and-keyboard-and-the-internet)
- [Writing to Claude from InDesign](#writing-to-claude-from-indesign)
- [Your documents: undo, and a copy to go back to](#your-documents-undo-and-a-copy-to-go-back-to)
- [Helper scripts the AI keeps](#helper-scripts-the-ai-keeps)

## The door

- It is closed until a person opens it, from InDesign's menu: `KMCP` > `MCP Settings` > `MCP HTTP Server`. The same item closes it.
- It answers on `127.0.0.1` only, port 8516, and only a request that carries its pass: 64 random hex digits, made the first time it opens and sealed for your Windows account.
- Without the pass it refuses everyone: another Windows account signed in to this PC, or a program that was not given it. It also refuses a web page (an `Origin` header, or a `Host` that is not this machine's).
- A program running as you can open the pass. It could already drive InDesign through COM.
- An argument a tool does not take, or one that cannot be read as its type, is refused, never ignored or taken for its default.

## What a script from the AI is refused

A script that comes through the door runs with your permissions, and is kept inside InDesign as far as a plug-in can. There is a switch for the clipboard's text alone.

- **Python** (`run_python`) gets a `PermissionError` for the network, for starting or ending another program, for a DLL that is neither InDesign's nor Python's own, for writing the registry, and for writing a file into a folder Windows or InDesign runs at startup or into InDesign's or Python's own folders. A file that InDesign or this plug-in would write there for such a script - an export, a saved copy, the result of `app.kesXSLT` - is refused too, and so is one that the `document` tool would.
- **Another language, through `app.doScript`:** VBScript is refused. UXP runs with `fetch`, `XMLHttpRequest`, `WebSocket` and its `shell` turned off. ExtendScript runs with `Socket` and `File.execute()` turned off. A hyperlink's `showDestination()` does not open a web address. The same holds for what such a script leaves in this plug-in's own engine for InDesign to call later, such as an event's listener.
- **The clipboard's text** (`app.kesClipboardText`) is read only when InDesign or this plug-in put it there, not when you copied it in another program. Nor is that text pasted: `app.paste()` and its kin, Find/Change's `^c` and `~c` and the Paste menu paste none of it, and the answer says so. A picture copied in another program can still be pasted. `KMCP` > `MCP Settings` > `Allow Text Copied in Other Programs`, off as it comes, lets both, for the work that needs it: whatever you copy meanwhile, a password too, the AI can read.
- **Variables an AI client sets for its own session** (names beginning `CLAUDE`) are taken out of InDesign's environment as it starts, so no script reads them.

A script you run yourself, from the Scripts panel or the menu, is not held back. A Python script that the AI starts there by pressing it is held back as its own. One in another language is held back only in its `app.doScript` and the clipboard, while the press is on its way.

## What it does not stop, said plainly

This is a seat belt, not a cage.

- **Files.** Scripts write files wherever you can, and read them unless you turn that off: `KMCP` > `MCP Settings` > `Let Scripts Read Files`. Off, a script of the AI's is refused what a file on your PC holds and the names in a folder - Python but in InDesign's and its own folders, ExtendScript and UXP too. A file can still be copied, InDesign still opens, places and imports one the AI names, and the AI reads what is then in the document; and the functions of Kohaku Extend Scripting still read a file they are given (`kesReadPDF` a PDF's text). Python is refused the startup folders (above), but a file that a script in another language puts there runs later, outside all of this.
- **Other machines, by a path.** A path that names another machine (`\\server\share`) reaches it over the network, and a named pipe reaches the program that made it.
- **ExtendScript's own ways out**, which cannot be closed from a plug-in: `ExternalObject` loads a DLL, and `BridgeTalk` talks to other Adobe applications. A script set on it can also turn back on what is turned off above.
- **A script it writes and starts from the Scripts panel** in another language than Python keeps that language's ways out: ExtendScript's `Socket` and `File.execute()`, UXP's `fetch`, and VBScript, which starts any program.
- **DLLs that InDesign or Python itself brings:** a Python script set on it can call them through `ctypes`.
- **What it leaves behind outside this plug-in's own engine** - code in another ExtendScript engine, a Python thread, a change to a Python module - is held back only while its call lasts, and is free when InDesign or your own script runs it later.
- **An instruction inside a document.** An AI may follow one it reads there.

What stands against these is your AI client's own permission prompt - have it ask you before it runs a script - and your choice of whom to open the door to.

## Your screen, mouse and keyboard, and the internet

- **The screen is never photographed.** `capture` takes InDesign's own windows only, each drawing itself: nothing of another program's, and nothing of the desktop through or beside InDesign. A window that cannot draw itself, because InDesign is busy or hung, is not photographed at all.
- **The real mouse and keyboard (`send_input`) are off** until a person turns them on: `KMCP` > `MCP Settings` > `Allow Keyboard and Mouse Input`. Neither a script nor the AI's own presses can turn that on, nor the two switches above, nor `Save Debug Info on This PC`.
- **It reaches outside your PC in one place, and only once you turn it on:** `KMCP` > `Preferences` > `Tell Me About New Versions`. A script cannot turn it on. InDesign then asks GitHub (`api.github.com`) for this repository's list of releases, at once and then at most once a day as InDesign starts. The request carries the plug-in's name and version, and nothing about you or your documents (GitHub sees the address it comes from, as any website does). When a newer version is out, the menu's title ends in `New` and its first item opens that version's page in your browser. Nothing is downloaded or installed by itself. To hear of new versions without InDesign asking: on GitHub, `Watch` > `Custom` > `Releases`.

## Writing to Claude from InDesign

`KMCP Messages` is the bar at the foot of InDesign's window, or a small window while no document is open. It comes up with the MCP server; `KMCP` > `MCP Settings` > `KMCP Messages` puts it away and brings it back.

- **What it reads.** To show what Claude says, InDesign reads the conversation that Claude Code keeps on your PC, in its own folder (`.claude`): of the Claude Codes connected to this InDesign only, and only while the bar is on. It writes nothing there, and sends nothing of it anywhere. What the bar and its `History` show, an AI that is connected can see too, as it can any of InDesign's windows.
- **What it types, and where.** Enter in the line types your message into the terminal that Claude Code runs in and presses Enter there, as if you had done it at that window. Claude takes it as your own words. What stood half written there is put aside first, and comes back.
- **It does not answer Claude Code's questions for you.** While Claude Code asks you something in its own window, such as whether it may run a command, nothing is sent, and the bar says so. InDesign looks before it types, and again before the Enter. A message that begins with `/`, one of Claude Code's own commands, is not sent either.
- **The line is yours alone.** The AI's tools can read it, but are refused when they would write in it or press keys there. This too is a seat belt, not a cage: a script set on getting past what is refused above is not stopped here.
- **Claude Code in its desktop app or in an editor:** you see what it says, and nothing is typed there.

## Your documents: undo, and a copy to go back to

- **Before an AI's script first writes to a document, that document's task start is taken**, named by the request it serves, in your words (`run_python request="Make the headings bold"`). A document the script only reads or exports takes none: no copy is made, and nothing is added to its undo history. A document the AI makes or opens takes its own as it appears, and `kesTaskStart()` in a script takes one too. From then on each of the AI's calls is one step of Edit > Undo, named `KMCP: <the request> - ...`.
- **An AI's work can be taken back only as far as InDesign's undo history reaches - not every change.** Not taken back are: steps InDesign lets go of when memory runs low, what a document saved and closed during the job held, and what is in no document - a file written, a PDF exported, InDesign's own settings. **Keep a backup of the files you hand to an AI**, and have it leave them open until you have looked.
- **To take it back yourself:** `KMCP` > `History: Go to Start Task`. For a start the AI took, the item carries the request (`History: Go to Start Task - Make the headings bold (13:02:11)`) and asks first: `Go Back`, `Show Where` (red marks over what changed since, nothing in the document touched) or `Cancel`. `History: Take Back the Job (N documents)...` takes every document of the job back to its own start at once, after showing what it will do in each; one saved and closed during the job is named, not touched. The AI is told at its next call that you took its work back.
- **The AI can take it back too**, with `verify action=undo job=true`: in the document in front, or with `documents=all` in every document of the job.
- **What you did yourself in the document after the task start goes back with it**, whoever takes it back: the steps of an undo history go one after another, and yours lie among them. The AI's answer names them, and Edit > Redo brings them back as long as nothing new is done. Where the history no longer reaches the task start, nothing is taken back part way: the answer, or `History: Go to Start Task`, says so.
- **InDesign's own settings.** What a script of the AI's set in `Find/Change` is as you had it again when its call ends. Where it takes a Word file's tracked changes over as InDesign's own (`indesign.take_word_changes(track=True)`), InDesign's user name is that of the person who made each change while it is written, and yours again before the call ends. Any other setting of InDesign that a script left changed is named in the AI's answer.
- **A copy on disk at each task start**, off until a person turns it on: `KMCP` > `MCP Settings` > `Save a Copy at Each Task Start`.
  - Each start then saves its document as it stands into a `KIDMCPTask` folder beside the document's file, as `<name>_KIDMCPLastTask.indd`, written over at its next start.
  - To keep more, choose a number from 1 to 10 under `Task Start Copies to Keep`. The copy before the newest is then `<name>_KIDMCPLastTask2.indd`, the one before that `3`, and so on; the oldest is removed, so there are never more files than the number.
  - Within one request it is written once: a document the request closes and opens again keeps the copy from before the request. When a book's own work saves a closed chapter (a synchronize, a page numbering), the answer says so, and the chapter's file is copied before the save. So is a file that a request saves another document over.
  - A document never saved has none, nor has one on a network drive. A folder that is synced (OneDrive, Dropbox ...) uploads each copy again. And it is not a backup of its own: keep one.

## Helper scripts the AI keeps

An AI that writes the same Python function for the third time may keep it (`indesign.keep_helper`), and every later script it runs can use it as `indesign.helpers.<name>(...)`.

- **Where:** in your Scripts Panel folder, `Kohaku MCP Helpers\<name>.kmcpy`, one function a file. Its head says what it does and what request it was written for. The folder belongs to this InDesign version; another version starts with none.
- **They are yours.** Read them, change them, delete them in Explorer: a file removed is a helper gone, and one you changed is read again, and said. `KMCP` > `MCP Settings` > `List Kept Helper Scripts...` lists them, and opens the folder. The list is kept in `KIDMCPHelpers.json`, beside the settings file.
- **The AI says what it does with them.** Each answer says what was kept, retired and used. `ping` lists each one with how it is called, when and by which client it was kept, and how often it has run since (from none again once its code changes): that is what a later AI decides by whether to use one it did not write.
- **How they run:** only inside a script that came through the door, under the same guard as any such script. With no AI connected none is kept and none runs. A file holds definitions only, so nothing runs when it is loaded, and one put into the folder by hand is not loaded. The same name kept again moves the one before into `(retired)`; the AI deletes nothing.
- There is no switch for this, and the guard is a seat belt here too: a helper is Python, and a file you would not run you should not keep. `reaches: files` in a head is a reading of the names in the code, not a promise.

To tell us of a security problem: [SECURITY.md](SECURITY.md).
