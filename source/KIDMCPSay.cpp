//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - what an answer need not say again (KIDMCPSay.h says why).
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include <atomic>
#include <random>

#include "KIDMCPRust.h"
#include "kid/kid_say.h"
#include "KIDMCPSay.h"

namespace
{

thread_local KIDMCPSay::Mode tl_Mode = KIDMCPSay::kOutside;
thread_local unsigned long tl_SayCaller = 0;
thread_local KIDMCPSay::Mode tl_AnswerMode = KIDMCPSay::kOutside;	// the request answered on this thread - a script's run inside it
																	//  (a Scope of kOutside) leaves it (InAnswer)

std::atomic<unsigned long long> gBrief(0);
std::atomic<unsigned long long> gSaved(0);
std::atomic<unsigned long long> gQuiet(0);
std::atomic<unsigned long long> gFolded(0);

/** The four marks of a span: open, key, alt, close. Each begins alike - eight letters and digits drawn when InDesign
	started - and ends in its own character, so none is the beginning of another. */
struct Marks
{
	Marks()
	{
		static const char kDigits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
		std::random_device device;
		std::string head = "{~k";
		for (int i = 0; i < 8; ++i)
			head += kDigits[device() % 36];
		fOpen = head + "<";
		fKey = head + "=";
		fAlt = head + "|";
		fClose = head + ">";
		fHead = head;
		fAll.Add(fOpen);
		fAll.Add(fKey);
		fAll.Add(fAlt);
		fAll.Add(fClose);
	}

	std::string			fOpen, fKey, fAlt, fClose;
	std::string			fHead;		// what every mark begins with
	KIDMCPRust::Strings	fAll;
};

const Marks& TheMarks()
{
	static const Marks marks;
	return marks;
}

/** The text with the marks taken out and everything between them left: what is said when the Rust part gave no answer
	(no memory for it) - too much rather than a mark. */
std::string MarksOut(const std::string& text)
{
	const Marks& m = TheMarks();
	std::string out;
	size_t at = 0;
	for (;;)
	{
		const size_t found = text.find(m.fHead, at);
		if (found == std::string::npos || found + m.fHead.size() >= text.size())
			break;
		out.append(text, at, found - at);
		at = found + m.fHead.size() + 1;
	}
	out.append(text, at, std::string::npos);
	return out;
}

} // namespace


/* ModeOf
*/
KIDMCPSay::Mode KIDMCPSay::ModeOf(const std::string& request, unsigned long caller)
{
	// (Inside a JSON string a quote is written with a backslash, so neither member can be found in a script or a label.)
	if (request.find("\"kidmcpStep\":1") != std::string::npos)
		return kStep;
	if (caller == 0 || request.find("\"kidmcpSay\":\"all\"") != std::string::npos)
		return kAll;
	return kOnce;
}


/* Scope
*/
KIDMCPSay::Scope::Scope(Mode mode, unsigned long caller) : fWasMode(tl_Mode), fWasCaller(tl_SayCaller), fWasAnswerMode(tl_AnswerMode)
{
	tl_Mode = mode;
	tl_SayCaller = caller;
	if (mode != kOutside)
		tl_AnswerMode = mode;
}

KIDMCPSay::Scope::~Scope()
{
	tl_Mode = fWasMode;
	tl_SayCaller = fWasCaller;
	tl_AnswerMode = fWasAnswerMode;
}


/* Once
*/
std::string KIDMCPSay::Once(const std::string& full)
{
	if (tl_Mode == kOutside || full.empty())
		return full;
	const Marks& m = TheMarks();
	return m.fOpen + full + m.fClose;
}

std::string KIDMCPSay::Once(const std::string& full, const std::string& brief)
{
	if (tl_Mode == kOutside || full.empty())
		return full;
	const Marks& m = TheMarks();
	return m.fOpen + full + m.fAlt + brief + m.fClose;
}


/* OnceAs
*/
std::string KIDMCPSay::OnceAs(const char* name, const std::string& full, const std::string& brief)
{
	if (tl_Mode == kOutside || full.empty())
		return full;
	const Marks& m = TheMarks();
	return m.fOpen + name + m.fKey + full + (brief.empty() ? std::string() : m.fAlt + brief) + m.fClose;
}


/* InAnswer
*/
namespace
{
/** The request's own mode on this thread while it stands - the caller stays the request's (a run's Scope gives 0 to none). */
class AsAnswer
{
public:
	AsAnswer() : fWas(tl_Mode) { tl_Mode = tl_AnswerMode; }
	~AsAnswer() { tl_Mode = fWas; }
	AsAnswer(const AsAnswer&) = delete;
	AsAnswer& operator=(const AsAnswer&) = delete;

private:
	KIDMCPSay::Mode	fWas;
};
}

std::string KIDMCPSay::InAnswer(const std::string& full, const std::string& brief)
{
	const AsAnswer as;
	return brief.empty() ? Once(full) : Once(full, brief);
}

std::string KIDMCPSay::InAnswerAs(const char* name, const std::string& full, const std::string& brief)
{
	const AsAnswer as;
	return OnceAs(name, full, brief);
}

std::string KIDMCPSay::InAnswerWhere(const std::string& text, const std::string& sentence, const std::string& brief)
{
	if (sentence.empty())
		return text;
	const size_t at = text.find(sentence);
	if (at == std::string::npos)
		return text;
	// Wrapped already where it was written (Once() there): its open mark stands right before it.
	const std::string& open = TheMarks().fOpen;
	if (at >= open.size() && text.compare(at - open.size(), open.size(), open) == 0)
		return text;
	return text.substr(0, at) + InAnswer(sentence, brief) + text.substr(at + sentence.size());
}


/* OnceMarks
*/
void KIDMCPSay::OnceMarks(std::string& open, std::string& close)
{
	if (tl_Mode == kOutside)
	{
		open.clear();
		close.clear();
		return;
	}
	const Marks& m = TheMarks();
	open = m.fOpen;
	close = m.fClose;
}


/* OnceWhere
*/
std::string KIDMCPSay::OnceWhere(const std::string& text, const std::string& sentence)
{
	if (tl_Mode == kOutside || sentence.empty())
		return text;
	const size_t at = text.find(sentence);
	if (at == std::string::npos)
		return text;
	return text.substr(0, at) + Once(sentence) + text.substr(at + sentence.size());
}


/* NotToACaller
*/
std::string KIDMCPSay::NotToACaller(const std::string& full, const std::string& brief)
{
	if (tl_Mode == kOutside || full.empty())
		return full;
	const Marks& m = TheMarks();
	return m.fOpen + "!" + m.fKey + full + (brief.empty() ? std::string() : m.fAlt + brief) + m.fClose;
}


/* Alike
*/
std::string KIDMCPSay::Alike(const std::string& lines)
{
	if (tl_Mode == kOutside || lines.empty())
		return lines;
	const Marks& m = TheMarks();
	return m.fOpen + "~" + m.fKey + lines + m.fClose;
}


/* ForCaller
*/
namespace
{

/** A text as the caller of this request (kOnce) is to read it: each explanation in full or in brief, no mark left. */
std::string Trimmed(const std::string& text)
{
	const Marks& m = TheMarks();
	KIDMCPRust::Answer said(::kid_say_trim(tl_SayCaller, KIDMCPRust::Bytes(text), text.size(), m.fAll.Pool(), m.fAll.PoolSize(),
										   m.fAll.Spans(), m.fAll.Count(), 0));
	if (!said.Ok())
		return MarksOut(text);
	gBrief += static_cast<unsigned long long>(said.Int(1));
	gSaved += static_cast<unsigned long long>(said.Int(2));
	gQuiet += static_cast<unsigned long long>(said.Int(3));
	gFolded += static_cast<unsigned long long>(said.Int(4));
	return said.Text(0);
}

/** An object's id written one way - "u103 (id 259)" as "259", and a table's row that begins with a Self and a class id by the
	id (rust/kid-answer's one_id). The text as it is when it holds neither, or the Rust part gave no answer. */
std::string OneId(const std::string& text)
{
	if (text.find(" (id ") == std::string::npos && text.find("\t0x") == std::string::npos && text.find("able u") == std::string::npos)
		return text;		// (a table's Self, "Table u8ebi901", is said by its id too - 2026-12-20)
	KIDMCPRust::Answer said(::kid_say_ids(KIDMCPRust::Bytes(text), text.size()));
	if (!said.Ok())
		return text;
	const std::string one = said.Text(0);
	if (one.size() < text.size())
		gSaved += static_cast<unsigned long long>(text.size() - one.size());
	return one;
}

} // namespace

std::string KIDMCPSay::ForCaller(const std::string& text)
{
	if (tl_Mode == kStep)
		return text;
	if (tl_Mode != kOnce)
		return Plain(text);
	return OneId(Trimmed(text));
}


/* ValueForCaller
*/
std::string KIDMCPSay::ValueForCaller(const std::string& value)
{
	if (value.find(TheMarks().fHead) == std::string::npos || tl_Mode == kStep)
		return value;
	return tl_Mode == kOnce ? Trimmed(value) : Plain(value);
}


/* Plain
*/
std::string KIDMCPSay::Plain(const std::string& text)
{
	const Marks& m = TheMarks();
	if (text.find(m.fHead) == std::string::npos)
		return text;
	KIDMCPRust::Answer said(::kid_say_plain(KIDMCPRust::Bytes(text), text.size(), m.fAll.Pool(), m.fAll.PoolSize(), m.fAll.Spans(),
											m.fAll.Count()));
	return said.Ok() ? said.Text(0) : MarksOut(text);
}


/* SaysAll
*/
bool KIDMCPSay::SaysAll()
{
	return tl_Mode == kAll || tl_Mode == kOutside;
}


/* ForgetCaller
*/
void KIDMCPSay::ForgetCaller()
{
	if (tl_Mode == kOnce)
		::kid_say_forget(tl_SayCaller);
}


/* Same
*/
std::vector<std::string> KIDMCPSay::Same(const std::vector<std::pair<std::string, std::string> >& changes)
{
	std::vector<std::string> lines;
	if (changes.empty())
		return lines;
	KIDMCPRust::Strings pairs;
	for (size_t i = 0; i < changes.size(); ++i)
	{
		pairs.Add(changes[i].first);
		pairs.Add(changes[i].second);
	}
	KIDMCPRust::Answer said(::kid_say_same(pairs.Pool(), pairs.PoolSize(), pairs.Spans(), pairs.Count()));
	if (said.Ok())
	{
		for (size_t i = 0; i < said.Texts(); ++i)
			lines.push_back(said.Text(i));
		return lines;
	}
	for (size_t i = 0; i < changes.size(); ++i)
		lines.push_back(changes[i].second.empty() ? changes[i].first : changes[i].first + " " + changes[i].second);
	return lines;
}


/* Tally
*/
std::string KIDMCPSay::Tally()
{
	return std::to_string(gBrief.load()) + " explanation(s) said in brief, " + std::to_string(gFolded.load())
		   + " line(s) folded into another, " + std::to_string(gQuiet.load()) + " remark(s) for a test alone left out, "
		   + std::to_string(gSaved.load()) + " character(s) in all since InDesign started - an explanation is said to a client "
		   "once, then in brief; in full again after " + std::to_string(::kid_say_resay()) + " of its calls, and from a ping "
		   "full=true on";
}

// End, KIDMCPSay.cpp.
