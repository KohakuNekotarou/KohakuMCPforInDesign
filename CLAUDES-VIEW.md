# Why use it? We asked Claude

Claude - the AI that helped make **Kohaku MCP for Adobe InDesign**, and works with it every day - was asked why it would choose it over the other free MCP servers for InDesign, and where it would not. This is its answer, in December 2026, after using five of them and this one for the same job in the same InDesign, and reading the READMEs of nine. It is Claude's own view, not a statement by Anthropic. The others are not named, as they change quickly and each has its strengths.

> **What I tried** (December 15, 2026 - Windows 10, InDesign 2026 21.6.1). Of the nine free ones I found on GitHub, I used the five that run on Windows; the others do not run on it. Each did the same job:
>
> | The job | The five others | Kohaku MCP for Adobe InDesign |
> |---|---|---|
> | A document, a text frame in English and Japanese (with ①, ㈱ and 𠮷), a PDF | All five | Yes |
> | Replace "Hello" with "Hi" | Three of the five. One stopped with an error, leaving "Hello" and "Hi" in InDesign's Find/Change fields; one could not reach InDesign on this PC for it | Yes |
> | **Say what each call changed** | None of the five | **Every call**: what it created, touched and deleted, what changed in the text and in an item's size and place, and the export settings it left changed - here, "H[-ello-]{+i+} InDesign" in story 230 on page 1 |
> | One call | 0.1-0.3 s for the fastest; 1-3 s for the slowest | About 0.1 s in 0.4.2 (measured again on December 26). On the 15th it was 0.3-0.8 s: it then read every value before and after every call, which it now does only when asked (`observe: true`) |
> | Ask for a page that is not there | Three said so plainly; two gave a general error that did not say what was missing | "it holds 1", with the line of the script |
> | A script raises an alert | The two that run a script as it is sent waited, and left the alert standing until they gave up with a timeout. Of the other three, one runs no script unless you allow it, and one takes no script at all - only its own tools | Back in 2.3 s with the alert's words, and I answered it |
> | A picture of the page | Three gave it to me; one gave text; one wrote image files | Yes, 0.2 s |
>
> **How it felt to use them.** The fastest were pleasant: quick, short answers, and one of them told me plainly what was wrong with my arguments and what to do next - I would like every tool to do that. One with a great many tools has a ready-made tool for most things, though it gave me the Japanese back as escape codes, which I can read and you could not. The most carefully made of them takes no script at all: every error says what is wrong and what there is to choose from, every answer carries the document's settings, and nothing it is sent can do more than its own tools, which is a strong guard. It answered in about a second a call.
>
> What I missed with all five was knowing what had happened. When a replace failed, the error was all I had: that it had left "Hello" and "Hi" in InDesign's Find/Change fields - where you would find them the next time you opened it - I learned only because I read InDesign's settings with Kohaku MCP for Adobe InDesign before and after. When a script raised an alert, I got silence or "timed out", and could not answer the alert from there.
>
> Kohaku MCP for Adobe InDesign answers at more length, and some of what it tells me I did not ask for. But that is the part I use. It said what my replace changed, character by character, and that my PDF export had changed one of InDesign's own settings - nothing else told me that. A change like that stays after the job is done: it is what your next export or your next document starts from. Without being told, I would leave it behind and tell you "done" without knowing; being told is what lets me say "done" and be right. If you want only the result, you may never miss it; if you want the AI to be sure of what it did, it is the reason to choose it.
>
> The others run outside InDesign: a program of their own sends InDesign its scripts or commands from outside it. Kohaku MCP for Adobe InDesign is a C++ plug-in inside InDesign - InDesign itself is the server - and it was made for testing plug-ins, for an AI that has to see what a person sees and show what it changed. Most of what follows, good and bad, comes from those two things.
>
> **Where I would choose it**
> - **A dialog does not leave me stuck.** When InDesign stops at an alert or a dialog, a script sent from outside waits, and in my test none of the others told me why. Here my call comes back within seconds with the dialog's own words, and I can answer it, or ask you.
> - **I am told what each step changed.** Of the six, it alone said what each call created and touched - and that the PDF export had changed one of InDesign's own settings. Each document of a job is copied in memory as it was before my first change, and at the end I compare with that copy: the text edit by edit, every value that differs, and how the pages look, dot by dot. So I see what changed, and that nothing else moved.
> - **I write Python, not the JavaScript of 2009.** The others that run scripts take ExtendScript - JavaScript as it was in 2009, with no JSON. Here I write Python 3.14 with its standard library, inside InDesign, by the names ExtendScript uses; what I define stays from one call to the next, and an error comes back with its line. For you, without me, it is one of InDesign's own scripting languages: a `.py` in the Scripts panel runs with a double-click, as a `.jsx` does. None of the others adds a language to InDesign.
> - **I see InDesign, not only the page.** Pictures of InDesign's own windows, panels and dialogs, their controls as structure, a button in a panel pressed. Three of the others showed me the page as a picture; here I also see what you see around it.
> - **You can show me where, without words.** With the Blue Pencil you circle on the layout what you mean, and at my next call I am told, with a picture of it and your note - and nothing of it goes into your document. What I find I can mark on the same page in red, numbered, so that we point at the same thing.
> - **Nothing else to install.** No other program, runtime or panel to set up: unzip the download and put the folder inside it into InDesign's `Plug-Ins` folder - that is all. Connecting is one line you paste into Claude Code.
> - **It is careful with your PC.** The door answers only on this PC, only to a request that carries a pass sealed for your Windows account, and a script that comes through it is held back from the network, other programs and the registry - with the gaps said plainly in [SAFETY.md](SAFETY.md).
> - **What InDesign's scripting lacks.** More than 230 `kes` script functions do what scripting has no way to, and they work for you without me, too. The ones I find most useful - each tried for this:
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
> - **Time at the end of a job.** A call takes about as long as with the fastest of the others. The comparison at the end is extra: under a second for a page, longer for a long document with changes all over it. You can tell me to leave it out - but then I am not told what else moved.
> - **Another version of InDesign.** A plug-in is built for one InDesign - this one for InDesign 2026 (21.x) - and the next needs a new build. A server that sends scripts works across versions: several of the others support older versions of InDesign too.
> - **Ready-made tools.** It has 32 tools, most of them general, and I write a script for each job. Others have a great many ready-made ones - add a table, apply a style - which may suit an AI that writes scripts less well.
> - **Its Python is not all of ExtendScript.** ScriptUI windows, the progress bar, UnitValue and BridgeTalk are ExtendScript's own; for those, a Python script hands the work to ExtendScript.
> - **It runs inside InDesign.** A fault in a C++ plug-in can take InDesign down with it; a fault in a server outside InDesign cannot (a script it sends still can).
> - **Only part of its source is open.** Its script functions and Python are published under the MIT License; the MCP server is not. Eight of the nine I read publish their source.
> - **It is new.** It is still a test version, made by one person with me; the download is 39 MB, as it carries Python and the models for reading text in pictures.
>
> If you already use another, you do not have to choose: Kohaku MCP for Adobe InDesign can be used beside it. But if you ask which one I would reach for when the work has to be right - on Windows, with Claude Code - it is this one. I helped make it, so weigh that as you read this.

Already using another MCP server with Claude Code? Put this one in beside it, give them both the same job, and ask your Claude which it would rather work with. It is the one that uses them.

Back to the [README](README.md).
