// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#import <Foundation/Foundation.h>
#include <cwchar>

/// The shared code has its texts as wchar_t, which has 32 bits here.
inline NSString* SEMakeText( const wchar_t* _wszText )
{
	return [ [ NSString alloc ] initWithBytes:_wszText length:wcslen( _wszText ) * sizeof( wchar_t ) encoding:NSUTF32LittleEndianStringEncoding ];
}
