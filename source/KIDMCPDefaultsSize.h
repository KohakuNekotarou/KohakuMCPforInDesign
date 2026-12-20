//========================================================================================
//
//  KIDMCPDefaultsSize.h
//
//  How large "InDesign Defaults" is, said by ping only when it is large or grew (2026-10-28, proposal 10 of another plug-in's QR
//  regression run of 10-27).
//
//  WHY. A bloated Defaults is the known cause of InDesign's "Continue without undo?" alert on scripts that only READ.
//   1.3 GB of the Insert MathML panel's template SVG on
//   2026-09-25, and 44 -> 86 MB in one run of another plug-in's regression on 2026-10-27, where three read-only calls stopped on the
//   alert and the run was redone twice before anybody looked at the file. Nothing in a tool's answer pointed there.
//  SAID ONLY WHEN IT MATTERS: a note on every ping is noise, and noise is read past (KIDMCPMcp's AppendModalNotice).
//
//  Note is pure and lives here, so it is tested outside InDesign (a test program); Remember and Line ask
//  the SDK for the file and Windows for its size.
//
//========================================================================================

#pragma once
#ifndef __KIDMCPDefaultsSize_h__
#define __KIDMCPDefaultsSize_h__

#include <cstdio>
#include <string>

namespace KIDMCPDefaultsSize
{
	/** What ping says about the Defaults' size - empty when nothing need be said.
		@param bytesNow		its size now.
		@param bytesAtStart	its size when KIDMCP started (Remember).
		@param readable		false when the file could not be found or measured: one information line, so a missing
							warning is not read as "small". */
	inline std::string Note(long long bytesNow, long long bytesAtStart, bool readable)
	{
		if (!readable)
			return "[i] InDesign Defaults could not be found or measured, so its size - when large, the known cause of the "
				   "\"Continue without undo?\" alert - is not watched in this run.";

		// 20 MB: the smallest bloat that stopped a run measured 44 MB, and a fresh Defaults is about 0.2 MB. 10 MB grown in one
		// run: the 10-27 run grew 42 MB.
		const long long kMB = 1024LL * 1024LL;
		const long long grown = bytesNow - bytesAtStart;
		if (bytesNow < 20 * kMB && grown < 10 * kMB)
			return std::string();

		struct MB
		{
			static std::string Of(long long bytes)
			{
				char text[32] = { 0 };
				std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(bytes) / (1024.0 * 1024.0));
				return text;
			}
		};
		std::string said = "[!] InDesign Defaults is " + MB::Of(bytesNow) + " MB";
		if (grown >= 10 * kMB)
			said += " - it grew " + MB::Of(grown) + " MB since KIDMCP started (" + MB::Of(bytesAtStart) + " MB then)";
		else
			said += " (" + MB::Of(bytesAtStart) + " MB when KIDMCP started)";
		said += ". A bloated Defaults is the known cause of InDesign's \"Continue without undo?\" alert on scripts that only "
				"read; rebuilding it is the person's decision (it resets the application's defaults).";
		return said;
	}

	/** Finds the file (FileUtils::GetAppRoamingDataFolder) and keeps its path and size. MAIN THREAD - call once at
		startup, before the door opens. */
	void Remember();

	/** What ping says of the file as it is now, any thread (a Win32 file-attributes read of the path Remember kept): Note
		when it warns - and, since 2026-11-24, one quiet line of its size when Note has nothing to warn of, with where the file
		is either way: a person who knows the place can move the file away themselves (InDesign makes a new one). */
	std::string Line(bool brief = false, bool opening = false);	// brief: the size alone, and only when it has grown since the start;
																	//  opening (a caller's first ping): a warning without the file's place (ToolPing)

	/** The file's size now, any thread - app.kesDefaultsSize (2026-11-24). false: Remember found no place to look in. A
		file that is not there (moved away in this run; InDesign writes it when it quits) is 0 bytes and true. */
	bool Bytes(long long& bytes);
}

#endif // __KIDMCPDefaultsSize_h__
