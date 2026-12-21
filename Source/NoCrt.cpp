#include <cstddef>

#include <windows.h>

#include "NoCrt.h"

//-----------------------------------------------------------------------------

// The few symbols the compiler expects from a C runtime. no_builtin keeps these loops from being turned back
// into calls to themselves

extern "C"
{
	int	_fltused = 0;

	[[ clang::no_builtin ]] void* memset ( void* destination, int value, size_t count )
	{
		auto*	target = static_cast<unsigned char*> ( destination );

		for ( auto i = size_t ( 0 ); i < count; ++i )
			target[ i ] = static_cast<unsigned char> ( value );

		return destination;
	}

	[[ clang::no_builtin ]] void* memcpy ( void* destination, const void* source, size_t count )
	{
		auto*		target = static_cast<unsigned char*> ( destination );
		const auto*	from = static_cast<const unsigned char*> ( source );

		for ( auto i = size_t ( 0 ); i < count; ++i )
			target[ i ] = from[ i ];

		return destination;
	}

	[[ clang::no_builtin ]] int memcmp ( const void* a, const void* b, size_t count )
	{
		const auto*	left = static_cast<const unsigned char*> ( a );
		const auto*	right = static_cast<const unsigned char*> ( b );

		for ( auto i = size_t ( 0 ); i < count; ++i )
			if ( left[ i ] != right[ i ] )
				return left[ i ] - right[ i ];

		return 0;
	}

	// The linker's entry point (/ENTRY), there is no C runtime to call a WinMain
	void entry ()
	{
		ExitProcess ( UINT ( appMain () ) );
	}
}
//-----------------------------------------------------------------------------
