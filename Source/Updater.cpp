#include <array>

#include <windows.h>

#include <winhttp.h>

#include "Updater.h"

//-----------------------------------------------------------------------------

namespace
{
	constexpr auto	host = L"github.com";
	constexpr auto	checkedValue = L"UpdateChecked";
	constexpr auto	tagMarker = L"/tag/v";
	constexpr auto	startDelayMilliseconds = DWORD ( 10 * 1000 );		// the network is not up yet at logon
	constexpr auto	wakeMilliseconds = DWORD ( 60 * 60 * 1000 );
	constexpr auto	checkInterval = ULONGLONG ( 24 ) * 60 * 60 * 10'000'000;	// FILETIME units of 100 ns

	using Path = std::array<wchar_t, MAX_PATH + 8>;

	auto	config = updater::Config {};
	auto	wake = HANDLE ( nullptr );

	struct Paths
	{
		Path	exe = {};
		Path	downloaded = {};
		Path	replaced = {};

		Paths ()
		{
			GetModuleFileNameW ( nullptr, exe.data (), MAX_PATH );
			wsprintfW ( downloaded.data (), L"%s.new", exe.data () );
			wsprintfW ( replaced.data (), L"%s.old", exe.data () );
		}
	};

	// A GET whose response headers have arrived; isOpen () == false = no answer
	struct Request
	{
		HINTERNET	session = nullptr;
		HINTERNET	connection = nullptr;
		HINTERNET	request = nullptr;

		Request ( const wchar_t* path, bool followRedirects )
		{
			session = WinHttpOpen ( config.asset, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
			if ( session != nullptr )
				connection = WinHttpConnect ( session, host, INTERNET_DEFAULT_HTTPS_PORT, 0 );
			if ( connection == nullptr )
				return;

			const auto	opened = WinHttpOpenRequest ( connection, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE );
			if ( opened == nullptr )
				return;

			auto	noRedirects = DWORD ( WINHTTP_DISABLE_REDIRECTS );
			if ( ( followRedirects || WinHttpSetOption ( opened, WINHTTP_OPTION_DISABLE_FEATURE, &noRedirects, sizeof ( noRedirects ) ) != FALSE )
				 && WinHttpSendRequest ( opened, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0 ) != FALSE
				 && WinHttpReceiveResponse ( opened, nullptr ) != FALSE )
				request = opened;
			else
				WinHttpCloseHandle ( opened );
		}

		~Request ()
		{
			for ( const auto handle : { request, connection, session } )
				if ( handle != nullptr )
					WinHttpCloseHandle ( handle );
		}

		Request ( const Request& ) = delete;
		Request& operator= ( const Request& ) = delete;

		[[ nodiscard ]] bool isOpen () const { return request != nullptr; }
	};

	// GitHub answers ".../releases/latest" with a redirect to ".../releases/tag/v1.2.3"
	[[ nodiscard ]] bool latestVersion ( std::array<wchar_t, 32>& version )
	{
		auto	path = std::array<wchar_t, 512> {};
		wsprintfW ( path.data (), L"/%s/releases/latest", config.repository );

		const auto	request = Request ( path.data (), false );
		auto		location = std::array<wchar_t, 512> {};
		auto		size = DWORD ( sizeof ( location ) - sizeof ( wchar_t ) );
		if ( ! request.isOpen () || WinHttpQueryHeaders ( request.request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, location.data (), &size, WINHTTP_NO_HEADER_INDEX ) == FALSE )
			return false;

		const auto	markerLength = lstrlenW ( tagMarker );
		for ( auto* at = location.data (); *at != 0; ++at )
		{
			if ( CompareStringOrdinal ( at, markerLength, tagMarker, markerLength, TRUE ) != CSTR_EQUAL )
				continue;

			lstrcpynW ( version.data (), at + markerLength, int ( version.size () ) );
			return true;
		}

		return false;
	}

	int nextNumber ( const wchar_t*& text )
	{
		auto	number = 0;
		while ( *text >= L'0' && *text <= L'9' )
			number = number * 10 + ( *text++ - L'0' );
		if ( *text == L'.' )
			++text;

		return number;
	}

	[[ nodiscard ]] bool isNewer ( const wchar_t* candidate, const wchar_t* current )
	{
		while ( *candidate != 0 || *current != 0 )
		{
			const auto*	candidateBefore = candidate;
			const auto*	currentBefore = current;
			const auto	a = nextNumber ( candidate );
			const auto	b = nextNumber ( current );

			if ( a != b )
				return a > b;
			if ( candidate == candidateBefore && current == currentBefore )
				return false;
		}

		return false;
	}

	[[ nodiscard ]] bool download ( const wchar_t* version, const wchar_t* target )
	{
		auto	path = std::array<wchar_t, 512> {};
		wsprintfW ( path.data (), L"/%s/releases/download/v%s/%s", config.repository, version, config.asset );

		const auto	request = Request ( path.data (), true );
		auto		status = DWORD ( 0 );
		auto		size = DWORD ( sizeof ( status ) );
		if ( ! request.isOpen ()
			 || WinHttpQueryHeaders ( request.request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX ) == FALSE
			 || status != HTTP_STATUS_OK )
			return false;

		const auto	file = CreateFileW ( target, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
		if ( file == INVALID_HANDLE_VALUE )
			return false;

		// Stack frames stay under a page, there is no C runtime to probe a larger one
		auto	buffer = std::array<BYTE, 2048> {};
		auto	complete = false;
		for ( ;; )
		{
			auto	received = DWORD ( 0 );
			auto	written = DWORD ( 0 );
			if ( WinHttpReadData ( request.request, buffer.data (), DWORD ( buffer.size () ), &received ) == FALSE )
				break;

			complete = received == 0;
			if ( complete || WriteFile ( file, buffer.data (), received, &written, nullptr ) == FALSE || written != received )
				break;
		}

		CloseHandle ( file );
		return complete;
	}

	// A running exe can be renamed but not overwritten, so it steps aside for the new one
	[[ nodiscard ]] bool replaceExe ( const Paths& paths )
	{
		if ( MoveFileExW ( paths.exe.data (), paths.replaced.data (), MOVEFILE_REPLACE_EXISTING ) == FALSE )
			return false;

		if ( MoveFileExW ( paths.downloaded.data (), paths.exe.data (), 0 ) != FALSE )
			return true;

		MoveFileExW ( paths.replaced.data (), paths.exe.data (), 0 );
		return false;
	}

	updater::Result check ()
	{
		auto	version = std::array<wchar_t, 32> {};
		if ( ! latestVersion ( version ) )
			return updater::Result::unreachable;

		if ( ! isNewer ( version.data (), config.version ) )
			return updater::Result::upToDate;

		const auto	paths = Paths ();
		auto		result = updater::Result::installed;

		if ( ! download ( version.data (), paths.downloaded.data () ) )
			result = updater::Result::downloadFailed;
		else if ( ! replaceExe ( paths ) )
			result = updater::Result::replaceFailed;

		if ( result != updater::Result::installed )
			DeleteFileW ( paths.downloaded.data () );

		return result;
	}

	ULONGLONG now ()
	{
		auto	time = FILETIME {};
		GetSystemTimeAsFileTime ( &time );
		return ULONGLONG ( time.dwHighDateTime ) << 32 | time.dwLowDateTime;
	}

	std::array<wchar_t, 128> appKey ()
	{
		auto	key = std::array<wchar_t, 128> {};
		wsprintfW ( key.data (), L"Software\\%.100s", config.appName );
		return key;
	}

	[[ nodiscard ]] bool isDue ()
	{
		auto	checked = ULONGLONG ( 0 );
		auto	size = DWORD ( sizeof ( checked ) );
		return RegGetValueW ( HKEY_CURRENT_USER, appKey ().data (), checkedValue, RRF_RT_REG_QWORD, nullptr, &checked, &size ) != ERROR_SUCCESS
			   || now () - checked >= checkInterval;
	}

	updater::Result checkAndRemember ()
	{
		const auto	result = check ();
		if ( result != updater::Result::unreachable )
		{
			const auto	checked = now ();
			RegSetKeyValueW ( HKEY_CURRENT_USER, appKey ().data (), checkedValue, REG_QWORD, &checked, sizeof ( checked ) );
		}

		return result;
	}

	// The version this one replaced, its process is gone by now
	void deleteReplaced ()
	{
		DeleteFileW ( Paths ().replaced.data () );
	}

	DWORD WINAPI run ( void* )
	{
		SetThreadPriority ( GetCurrentThread (), THREAD_PRIORITY_BELOW_NORMAL );

		auto	asked = WaitForSingleObject ( wake, startDelayMilliseconds ) == WAIT_OBJECT_0;

		deleteReplaced ();

		for ( ;; )
		{
			if ( asked || isDue () )
			{
				const auto	result = checkAndRemember ();

				PostMessageW ( config.window, config.message, WPARAM ( result ), asked ? 1 : 0 );
				if ( result == updater::Result::installed )
					return 0;
			}

			asked = WaitForSingleObject ( wake, wakeMilliseconds ) == WAIT_OBJECT_0;
		}
	}
}
//-----------------------------------------------------------------------------

void updater::start ( const Config& newConfig )
{
	config = newConfig;
	wake = CreateEventW ( nullptr, FALSE, FALSE, nullptr );
	CreateThread ( nullptr, 0, run, nullptr, 0, nullptr );
}

void updater::checkNow ()
{
	SetEvent ( wake );
}

void updater::checkOnce ( const Config& newConfig )
{
	config = newConfig;

	Sleep ( startDelayMilliseconds );
	deleteReplaced ();
	checkAndRemember ();
}

void updater::showResult ( Result result )
{
	auto	message = std::array<wchar_t, 256> {};
	switch ( result )
	{
		case Result::installed:			return;
		case Result::upToDate:			wsprintfW ( message.data (), L"%.50s %.20s is the latest version.", config.appName, config.version );			break;
		case Result::unreachable:		wsprintfW ( message.data (), L"GitHub could not be reached." );													break;
		case Result::downloadFailed:	wsprintfW ( message.data (), L"The new version could not be downloaded." );										break;
		case Result::replaceFailed:		wsprintfW ( message.data (), L"The new version could not be put in place of %.100s.", config.asset );			break;
	}

	MessageBoxW ( config.window, message.data (), config.appName, MB_OK | MB_SETFOREGROUND | ( result == Result::upToDate ? MB_ICONINFORMATION : MB_ICONWARNING ) );
}

void updater::restart ()
{
	auto	paths = Paths ();
	auto	startup = STARTUPINFOW {};
	auto	process = PROCESS_INFORMATION {};
	startup.cb = sizeof ( startup );

	if ( CreateProcessW ( paths.exe.data (), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process ) == FALSE )
		return;

	CloseHandle ( process.hThread );
	CloseHandle ( process.hProcess );
}
//-----------------------------------------------------------------------------
