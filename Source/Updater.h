#pragma once

#include <windows.h>

//-----------------------------------------------------------------------------

// Keeps the exe current from its GitHub releases: once a day, or when asked, a background thread compares the latest
// release tag ("v1.2.3") with the running version, downloads the newer exe and puts it in place of the running one

namespace updater
{
	enum class Result
	{
		upToDate,
		installed,			// the new exe is in place, restart () starts it
		unreachable,
		downloadFailed,
		replaceFailed
	};

	struct Config
	{
		const wchar_t*	repository;		// "owner/name" on GitHub
		const wchar_t*	asset;			// the exe's file name in a release
		const wchar_t*	appName;		// for messages; HKCU\Software\<appName> keeps the time of the last check
		const wchar_t*	version;		// the running version, "1.2.3"
		HWND			window;
		UINT			message;		// posted after every check: wParam = Result, lParam = 1 when checkNow () asked for it
	};

	// The strings must outlive the process's use of the updater (literals)
	void start ( const Config& config );

	void checkNow ();

	// Instead of start (), for a run at logon that exits by itself: one silent check on the calling thread, after the
	// network had time to come up. Config::window and message are not used
	void checkOnce ( const Config& config );

	// Tells the user how a check they asked for ended; nothing for Result::installed
	void showResult ( Result result );

	// After Result::installed: starts the new exe. The caller releases what a second instance must not find and quits
	void restart ();
}
//-----------------------------------------------------------------------------
