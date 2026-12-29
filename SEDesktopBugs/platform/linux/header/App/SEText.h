// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <string>
#include <glib.h>

/// The shared code has its texts as wchar_t, which has 32 bits here. GTK wants UTF-8.
inline std::string SEMakeText( const wchar_t* _wszText )
{
	static_assert( sizeof( wchar_t ) == sizeof( gunichar ) );
	char* szText = g_ucs4_to_utf8( reinterpret_cast<const gunichar*>( _wszText ), -1, nullptr, nullptr, nullptr );
	const std::string Text = szText != nullptr ? szText : "";
	g_free( szText );
	return Text;
}
