//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - WHAT AN ANSWER NEED NOT SAY AGAIN (2026-12-20).
//
//  WHY: every character of an answer is read by a model, and read again with each later call of its session. Most of what
//   repeated from answer to answer was not fact but explanation - how to go on from a line, what a line means, where a file
//   is - the same sentence dozens of times in a session. Leaving it out the second time must not cost a fact, so the rule is
//   written into the text itself, where the text is made:
//
//     a FACT is written as it always was, and is said every time;
//     an EXPLANATION is wrapped - Once("...") - and is said in full the first time a caller meets it, then in its brief form
//     (often nothing), and in full again once that caller has made 40 more calls (a long session forgets, and so does a
//     client whose context was summed up). ping full=true says everything anew.
//
//   Two more kinds of span (2026-12-20, after reading a session of 24 calls for what was still said twice): NotToACaller,
//   for what a model cannot use - a caller reads its brief form each time; and Alike, around a list this plug-in wrote -
//   lines alike but for one number are said to a caller on one line. A list said before, word for word, is said by
//   reference with Once(list, "as listed at ...").
//
//   The wrapping is four marks around the text (made anew each time InDesign starts, so that no document's text and no
//   script's output can hold one). Every answer of a tool passes ForCaller as it leaves, which takes the marks out and
//   decides full or brief; nothing outside a wrapped span is changed, but for a line a span left empty (it goes) and the
//   blanks one left at a line's end. The deciding and the memory of what each caller was told are rust/kid-answer's.
//
//  WHERE A WRAPPED TEXT MAY GO. Once() wraps only inside a request of the door (Scope) - anywhere else it returns the
//   text as it is, so what is written for a menu, a file, a window or the scripts-only edition has no mark. Inside a
//   request, a text that is not the tool's answer - a value handed to the caller's script, a file written - takes Plain().
//
//  A STEP IS NOT AN ANSWER. A tool that works from the door's worker sends steps to the main thread as requests of its own
//   (KIDMCPMcpPress.cpp writes them, each with the member "kidmcpStep":1) and builds its answer from theirs. A step's answer
//   keeps its marks (kStep): what it explains is decided once, when the tool's own answer leaves, and nothing is counted as
//   told that the worker then left out.
//
//  A TEST READS THE SAME WORDS EVERY TIME: a request with the member "kidmcpSay":"all" is answered with every span in full
//   and nothing remembered (the regression suites send it). So is a request whose client the door could not name.
//
//========================================================================================

#ifndef __KIDMCPSay_h__
#define __KIDMCPSay_h__

#include <string>
#include <utility>
#include <vector>

namespace KIDMCPSay
{
	/** How the answers of the request in hand are said. */
	enum Mode
	{
		kOutside = 0,	///< no request: nothing is wrapped
		kOnce,			///< an explanation in full the first time, in brief after
		kAll,			///< every explanation in full, nothing remembered
		kStep			///< a step of a tool's: the marks stay, for the tool's own answer to decide
	};

	/** How a request asks to be answered.
		@param caller IN the client's process the door named, 0 for none. */
	Mode ModeOf(const std::string& request, unsigned long caller);

	/** A request being answered on this thread: Once() wraps, and ForCaller() decides for this caller. The one before it is
		put back when it ends. */
	class Scope
	{
	public:
		Scope(Mode mode, unsigned long caller);
		~Scope();
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;

	private:
		Mode			fWasMode;
		unsigned long	fWasCaller;
		Mode			fWasAnswerMode;
	};

	/** An explanation: said in full the first time, left out after. Known by its own text - two texts that differ are two
		explanations. */
	std::string Once(const std::string& full);

	/** An explanation with a short form that stands in for it after the first time. */
	std::string Once(const std::string& full, const std::string& brief);

	/** An explanation known by a name, for a text that varies (a count, a path in it) and is still one explanation. */
	std::string OnceAs(const char* name, const std::string& full, const std::string& brief = std::string());

	/** Once() and OnceAs() for a line kept while a script of the request runs, to be said in the request's answer after it -
		where Once() wraps nothing (what the script is handed carries no mark: KIDMCPRunScript's and the Python's run stand
		outside). Wraps whenever a request of the door is answered on this thread; outside one, the text as it is.
		Only for a line the answer alone takes (KIDMCPTaskGate's kept lines) - never for one a script, a menu or a file is
		handed. (2026-12-21: a task start's copy, a job over several documents and a document taken back under the open
		request were said in full at each start a script's write took - 26, 7 and 18 times in one session.) */
	std::string InAnswer(const std::string& full, const std::string& brief = std::string());
	std::string InAnswerAs(const char* name, const std::string& full, const std::string& brief = std::string());

	/** text with its first occurrence of sentence wrapped by InAnswer() - text as it is when the sentence is not in it, or when
		that occurrence is wrapped already (it was written where Once() wraps). */
	std::string InAnswerWhere(const std::string& text, const std::string& sentence, const std::string& brief = std::string());

	/** What a model cannot use and a test still reads - a class id in hexadecimal, a count of nought: a caller reads the
		brief form (often nothing) each time, and only one told everything reads the full one. */
	std::string NotToACaller(const std::string& full, const std::string& brief = std::string());

	/** A list this plug-in wrote, a line an entry: lines one after another that are alike but for one whole number are said
		to a caller on one line - "ADDED Rectangle 269-272 << page 2" for four. Never for a document's text or a table's
		rows: a line with a quotation mark, a tab or a bar in it is left as it is all the same. */
	std::string Alike(const std::string& lines);

	/** The marks Once() puts around a text, for a script that writes explanations of its own (proof's JS wraps them in these):
		both empty outside a request, so that the script's words come out as written. */
	void OnceMarks(std::string& open, std::string& close);

	/** text with its first occurrence of sentence wrapped by Once() - for an explanation a text holds that this half did not write
		(the UI half's listings). text as it is when the sentence is not in it. */
	std::string OnceWhere(const std::string& text, const std::string& sentence);

	/** An answer as the caller of this request is to read it - no mark left in it, and an object's id written one way
		("u103 (id 259)", the Self and the id a script reads, as "259"; a caller told everything reads both). A step's
		keeps its marks. */
	std::string ForCaller(const std::string& text);

	/** A script's value as the caller is to read it: handed on byte for byte unless a mark is in it (a failed script's holds
		this server's words on the error) - then each explanation in full or in brief, and nothing else of it changed. */
	std::string ValueForCaller(const std::string& value);

	/** The text with every explanation in full and no mark: for what is not a tool's answer. */
	std::string Plain(const std::string& text);

	/** Whether this request's caller is told everything every time (it asked so, or it has no name to remember it by) - also
		true outside a request. A tool that shortens its own answer for a caller it has answered before asks this first. */
	bool SaysAll();

	/** The caller of this request is told everything anew from here on. */
	void ForgetCaller();

	/** Changes of one thing - a name, and what changed ("stroke weight", "1 pt -> 3 pt") - as the entries to list: the
		names that changed alike in one entry, "corner top left none -> rounded (the same: corner top right, ...)", where
		that is the shorter way to say it. An entry stands where its first name stood. */
	std::vector<std::string> Same(const std::vector<std::pair<std::string, std::string> >& changes);

	/** What was left out since InDesign started, and the rule, for ping full=true: "N explanation(s) said in brief, N line(s)
		folded into another, N remark(s) for a test alone left out, N character(s) in all since InDesign started - an
		explanation is said to a client once, ...". */
	std::string Tally();
}

#endif // __KIDMCPSay_h__

// End, KIDMCPSay.h.
