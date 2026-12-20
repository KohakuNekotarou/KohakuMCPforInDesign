//========================================================================================
//
//  KIDMCPDefaultsSize.cpp - see KIDMCPDefaultsSize.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// General includes:
#include "FileUtils.h"			// GetAppRoamingDataFolder / SysFileToPMString
#include "PMString.h"
#include "WideString.h"

#include <windows.h>			// GetFileAttributesExW - the size, on any thread
#include <atomic>
#include <string>

// Project includes:
#include "KIDMCPDefaultsSize.h"

namespace
{
	// WRITTEN ONCE, ON THE MAIN THREAD, AT STARTUP (KIDMCPStartupShutdown) - before the door or the pipe takes a request -
	//  and only read after that, so no lock: the same shape as the main thread's id in KIDMCPMainStack.
	std::wstring	gPath;
	long long		gBytesAtStart = -1;		// -1: not found or not measured at startup

	bool SizeOf(const std::wstring& path, long long& bytes)
	{
		WIN32_FILE_ATTRIBUTE_DATA data;
		if (path.empty() || ::GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) == FALSE
			|| (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
			return false;
		bytes = (static_cast<long long>(data.nFileSizeHigh) << 32) | static_cast<long long>(data.nFileSizeLow);
		return true;
	}
}

void KIDMCPDefaultsSize::Remember()
{
	// THE FOLDER, THEN THE NAME - as the SDK's XML catalog sample asks for its file (XCatHndFacade.cpp:276-284: an empty
	//  name, "This call doesn't create a subfolder for us"). NOT the file's name as the sub-folder argument: the function
	//  "creates the sub-folder if it doesn't already exist", and right after a person renamed a bloated Defaults to rebuild
	//  it - the remedy this line exists to point at - there is no file yet, and a FOLDER of that name would stop InDesign
	//  writing its Defaults at all.
	IDFile folder;
	if (!FileUtils::GetAppRoamingDataFolder(&folder, PMString()))
		return;
	const WideString wide(FileUtils::SysFileToPMString(folder));
	int32 count = 0;
	const UTF16TextChar* units = wide.GrabUTF16Buffer(&count);
	if (units == nil || count <= 0)
		return;
	std::wstring path(reinterpret_cast<const wchar_t*>(units), static_cast<size_t>(count));
	if (path[path.size() - 1] != L'\\')
		path += L'\\';
	path += L"InDesign Defaults";
	gPath = path;

	long long bytes = 0;
	if (SizeOf(gPath, bytes))
		gBytesAtStart = bytes;
}

namespace
{
	/** The path as UTF-8, for an answer. */
	std::string PathUtf8()
	{
		if (gPath.empty())
			return std::string();
		const int need = ::WideCharToMultiByte(CP_UTF8, 0, gPath.c_str(), static_cast<int>(gPath.size()), nullptr, 0, nullptr, nullptr);
		std::string out(need > 0 ? static_cast<size_t>(need) : 0, '\0');
		if (need > 0)
			::WideCharToMultiByte(CP_UTF8, 0, gPath.c_str(), static_cast<int>(gPath.size()), &out[0], need, nullptr, nullptr);
		return out;
	}

	std::string MB(long long bytes)
	{
		char text[32] = { 0 };
		std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(bytes) / (1024.0 * 1024.0));
		return text;
	}

	// Where the file is, and what a person does with that: said with the size, whichever line it is.
	std::string Place()
	{
		return " The file: " + PathUtf8() + " - with InDesign quit, moving it away has InDesign make a new one at its next start.";
	}
}

bool KIDMCPDefaultsSize::Bytes(long long& bytes)
{
	bytes = 0;
	if (gPath.empty())
		return false;
	if (!SizeOf(gPath, bytes))
		bytes = 0;
	return true;
}

std::string KIDMCPDefaultsSize::Line(bool brief, bool opening)
{
	long long now = 0;
	if (gPath.empty() || !SizeOf(gPath, now))
	{
		// No file yet is a Defaults made anew in this run (written when InDesign quits): said so, with its place.
		if (!gPath.empty() && gBytesAtStart < 0)
			return brief ? std::string() : "InDesign Defaults: not there yet - InDesign writes it when it quits." + Place();
		// Unreadable is said ONCE, by the first ping that meets it: on every ping it would be noise.
		static std::atomic<bool> said(false);
		if (said.exchange(true))
			return std::string();
		return Note(0, 0, false);
	}
	const long long atStart = gBytesAtStart < 0 ? now : gBytesAtStart;
	// (2026-12-20, a tryout: "the warning stands on every ping") brief: only a file that has grown since KIDMCP started - the size
	//  it had then, large or not, was said in the caller's first ping and is no news after.
	if (brief && now <= atStart && !opening)
		return std::string();
	const std::string warning = Note(now, atStart, true);
	// (2026-12-20) A caller's first ping: the warning and what it causes - where the file is and how it is made anew, ping full=true.
	if (brief && opening)
		return warning;
	if (!warning.empty())
	{
		// (brief: the size - the warning's first sentence - without what it causes and where the file is)
		const size_t cause = warning.find(". A bloated");
		return brief ? (cause == std::string::npos ? warning : warning.substr(0, cause + 1)) : warning + Place();
	}
	// (2026-11-24) Nothing to warn of: its size all the same, in one quiet line - a script asks app.kesDefaultsSize.
	return "InDesign Defaults: " + MB(now) + " MB (" + MB(atStart) + " MB when KIDMCP started)." + (brief ? std::string() : Place());
}

// End, KIDMCPDefaultsSize.cpp.
