//========================================================================================
//
//  KIDMCPSqlTool.cpp
//
//  See KIDMCPSqlTool.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KIDMCPSqlTool.h"
#include "KIDMCPSay.h"
#include "KIDMCPIndex.h"

// Interface includes:
#include "IActiveContext.h"
#include "IApplication.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "ISession.h"

// General includes:
#include "PMString.h"

#include <cstdio>				// snprintf
#include <vector>

namespace
{
	const int kMostRows = 2000;		///< what one answer shows at most, whatever max_rows asks
	const size_t kCut = 200;			///< a value's characters shown

	std::string U8(PMString s)
	{
		s.SetTranslatable(kFalse);
		return s.GetUTF8String();
	}

	std::string NameOf(IDocument* doc)
	{
		PMString name;
		doc->GetName(name);
		return U8(name);
	}

	/** The document a call means: by name, or the one in front (the active context's). */
	IDocument* Chosen(const std::string& name, std::string& why)
	{
		ISession* const session = GetExecutionContextSession();
		IActiveContext* const active = (session != nil) ? session->GetActiveContext() : nil;
		IDocument* const front = (active != nil) ? active->GetContextDocument() : nil;
		if (name.empty())
		{
			if (front == nil)
				why = "no document is open";
			return front;
		}
		if (front != nil && NameOf(front) == name)
			return front;		// (two of one name - a placed .indd opens a hidden one - the one in front first)
		InterfacePtr<IApplication> app((session != nil) ? session->QueryApplication() : nil);
		InterfacePtr<IDocumentList> list((app != nil) ? app->QueryDocumentList() : nil);
		std::string names;
		for (int32 i = 0; list != nil && i < list->GetDocCount(); ++i)
		{
			IDocument* const doc = list->GetNthDoc(i);
			if (doc == nil)
				continue;
			const std::string one = NameOf(doc);
			if (one == name)
				return doc;
			names += (names.empty() ? "" : ", ") + one;
		}
		why = "no open document is named \"" + name + "\" - open: " + (names.empty() ? std::string("none") : names);
		return nil;
	}

	/** A cell as a line shows it: its returns and tabs written out, a bar escaped, cut at kCut characters (never inside one). */
	std::string Shown(const KIDMCPSqlite::Value& v)
	{
		switch (v.fKind)
		{
			case KIDMCPSqlite::Value::kInt:
				return std::to_string(static_cast<long long>(v.fInt));
			case KIDMCPSqlite::Value::kReal:
			{
				char buf[64];
				std::snprintf(buf, sizeof(buf), "%.6f", v.fReal);
				std::string s(buf);
				while (!s.empty() && s[s.size() - 1] == '0')
					s.erase(s.size() - 1);
				if (!s.empty() && s[s.size() - 1] == '.')
					s.erase(s.size() - 1);
				return (s == "-0") ? std::string("0") : s;
			}
			case KIDMCPSqlite::Value::kText:
				break;
			default:
				return "null";
		}
		std::string out;
		size_t characters = 0;
		for (size_t i = 0; i < v.fText.size(); ++i)
		{
			const unsigned char c = static_cast<unsigned char>(v.fText[i]);
			if ((c & 0xC0) != 0x80)		// the first byte of a character
			{
				if (characters == kCut)
				{
					size_t rest = 0;
					for (size_t j = i; j < v.fText.size(); ++j)
						if ((static_cast<unsigned char>(v.fText[j]) & 0xC0) != 0x80)
							++rest;
					return out + "... (" + std::to_string(rest) + " more characters)";
				}
				++characters;
			}
			if (c == '\r')
				out += "\\r";
			else if (c == '\n')
				out += "\\n";
			else if (c == '\t')
				out += "\\t";
			else if (c == '|')
				out += "\\|";
			else
				out += static_cast<char>(c);
		}
		return out;
	}

	std::vector<std::string> SplitColumns(const std::string& text)
	{
		std::vector<std::string> out;
		std::string one;
		for (size_t i = 0; i <= text.size(); ++i)
		{
			const char c = (i < text.size()) ? text[i] : ',';
			if (c == ',' || c == '\n' || c == '\r')
			{
				size_t b = 0, e = one.size();
				while (b < e && (one[b] == ' ' || one[b] == '\t'))
					++b;
				while (e > b && (one[e - 1] == ' ' || one[e - 1] == '\t'))
					--e;
				if (e > b)
					out.push_back(one.substr(b, e - b));
				one.clear();
			}
			else
				one += c;
		}
		return out;
	}
}


IDocument* KIDMCPSqlTool::ChosenDocument(const std::string& name, std::string& why)
{
	return Chosen(name, why);
}

bool KIDMCPSqlTool::Run(const Request& r, std::string& out)
{
	out.clear();
	std::string why;
	IDocument* const doc = Chosen(r.fDocument, why);
	if (doc == nil)
	{
		out = why;
		return false;
	}
	const std::string action = r.fAction.empty() ? std::string("query") : r.fAction;
	const std::string whose = "\"" + NameOf(doc) + "\"";
	if (action == "tables")
	{
		std::string list;
		if (!KIDMCPIndex::Describe(doc, list, why))
		{
			out = why;
			return false;
		}
		out = "The index of " + whose + " - a table is read through the DOM when a statement first names it, and again whenever the document changed since:\n" + list;
		return true;
	}
	if (action == "define" || action == "drop")
	{
		if (r.fTable.empty())
		{
			out = "give table - the table's name";
			return false;
		}
		const std::vector<std::string> columns = (action == "define") ? SplitColumns(r.fColumns) : std::vector<std::string>();
		if (action == "define" && (columns.empty() || r.fObjects.empty()))
		{
			out = "define takes table, objects (steps from the document: stories/tables/cells) and columns (paths separated by commas: id, contents, row=parentRow.index)";
			return false;
		}
		std::vector<std::string> names;
		if (!KIDMCPIndex::Define(doc, r.fTable, r.fObjects, columns, names, why))
		{
			out = why;
			return false;
		}
		std::string list;
		for (size_t i = 0; i < names.size(); ++i)
			list += (i ? ", " : "") + names[i];
		if (action == "drop")
			out = names.empty() ? "dropped the table " + r.fTable + " of " + whose : "dropped yours; the default table " + r.fTable + " is back: " + list;
		else
			out = "the table " + r.fTable + " of " + whose + " - columns " + list + " (key " + names[0] + "); read when a statement first names it";
		return true;
	}
	if (action != "query")
	{
		out = "action is query (the default), tables, define or drop";
		return false;
	}
	if (r.fQuery.empty())
	{
		out = "give query - one statement that reads: select count(*) from items where overflows = 1. The tables: sql action=tables";
		return false;
	}
	const int wanted = (r.fMaxRows <= 0) ? 100 : r.fMaxRows;
	const size_t shown = static_cast<size_t>((std::min)(wanted, kMostRows));
	KIDMCPIndex::Answer answer;
	if (!KIDMCPIndex::Query(doc, r.fQuery, std::vector<KIDMCPSqlite::Value>(), shown, r.fTamper, answer, why))
	{
		out = why;
		for (size_t i = 0; i < answer.fReads.size(); ++i)
			out += "\n" + answer.fReads[i];
		return false;
	}
	// check_tamper SPEAKS FIRST (2026-12-17): its pass is an answer, not an error. Until then the caught change was returned
	//  as "the index does not agree with the DOM" with isError set, and a caller read the self-test's pass as a failure.
	std::string verdict;
	if (r.fTamper)
	{
		const auto joined = [](const std::vector<std::string>& v)
		{
			std::string s;
			for (size_t i = 0; i < v.size(); ++i)
				s += (i ? ", " : "") + v[i];
			return s;
		};
		if (!answer.fTamperMissed.empty())
			verdict = "CHECK_TAMPER FAILED - the check did not catch the cell changed in " + joined(answer.fTamperMissed)
				+ ": a wrong value in that table could be answered unseen (the cell is put back).";
		else if (answer.fTamperCaught.empty())
			verdict = "CHECK_TAMPER NOT MEASURED - no table the statement names had a checked cell to change"
				+ (answer.fTamperNone.empty() ? std::string() : " (" + joined(answer.fTamperNone) + ": read from the text itself, or empty)")
				+ ". Name a table read through the DOM that has rows: select count(*) from items.";
		else
			verdict = "CHECK_TAMPER PASSED - the cell changed in " + joined(answer.fTamperCaught) + " was caught by the check and put back"
				+ (answer.fTamperNone.empty() ? std::string() : "; nothing to change in " + joined(answer.fTamperNone))
				+ ". The statement's answer below is the index as read.";
	}
	const bool passed = !r.fTamper || (answer.fTamperMissed.empty() && !answer.fTamperCaught.empty());
	out = verdict.empty() ? std::string() : verdict + "\n";
	out += std::to_string(answer.fTotal) + " row(s) from " + whose;
	if (answer.fTotal > answer.fRows.size())
		out += " - the first " + std::to_string(answer.fRows.size()) + " shown (max_rows" + (wanted > kMostRows ? ", at most " + std::to_string(kMostRows) : std::string()) + ")";
	// (2026-12-20, the audit of the answers) How each table was read - "items: read for the first time - 5 row(s) in 25 ms, 12
	//  cell(s) checked against the DOM", "as read 3 s ago" - stood over every statement. A caller hears the routine of it once;
	//  what is no routine is said each time: a read that disagreed with the DOM, check_tamper's, one that took two seconds.
	for (size_t i = 0; i < answer.fReads.size(); ++i)
	{
		const std::string& read = answer.fReads[i];
		bool slow = false;
		const size_t ms = read.rfind(" ms");
		if (ms != std::string::npos)
		{
			const size_t in = read.rfind(" in ", ms);
			slow = (in != std::string::npos && std::strtoul(read.c_str() + in + 4, nullptr, 10) >= 2000);
		}
		const bool routine = !slow && read.find("disagreed") == std::string::npos && read.find("DISAGREES") == std::string::npos
			&& read.find("check_tamper") == std::string::npos && read.find("(!)") == std::string::npos;
		out += routine ? KIDMCPSay::OnceAs("sql-table-read", "\n" + read) : "\n" + read;
	}
	std::string header;
	for (size_t c = 0; c < answer.fColumns.size(); ++c)
		header += (c ? " | " : "") + answer.fColumns[c];
	out += "\n" + header;
	for (size_t row = 0; row < answer.fRows.size(); ++row)
	{
		std::string line;
		for (size_t c = 0; c < answer.fRows[row].size(); ++c)
			line += (c ? " | " : "") + Shown(answer.fRows[row][c]);
		out += "\n" + line;
	}
	if (answer.fTotal > answer.fRows.size())
		out += "\n(" + std::to_string(answer.fTotal - answer.fRows.size()) + " more row(s) held back)";
	return passed;
}

// End, KIDMCPSqlTool.cpp.
