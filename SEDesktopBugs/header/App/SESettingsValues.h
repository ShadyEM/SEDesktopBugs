// Copyright Split-E, LLC. All Rights Reserved.
#pragma once

/// Where SESettingsStore keeps its numbers: the registry on Windows. Each system has its own,
/// together with SESettingsStore::StartsAtSignIn and SetStartsAtSignIn.
namespace SESettingsValues
{
	int Read( const wchar_t* _wszName, int _iFallback );
	void Write( const wchar_t* _wszName, int _iValue );
}
