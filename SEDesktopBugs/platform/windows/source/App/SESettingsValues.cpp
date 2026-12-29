// Copyright Split-E, LLC. All Rights Reserved.
#include <string>
#include <windows.h>
#include <App/SESettingsStore.h>
#include <App/SESettingsValues.h>

namespace SESettingsValuesConstants
{
	static const wchar_t* const s_wszKey = L"Software\\SEDesktopBugs";
	static const wchar_t* const s_wszRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
	/// Task Manager's own switch for the same thing: an odd first byte means off
	static const wchar_t* const s_wszApprovedKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
	static const wchar_t* const s_wszRunValue = L"SEDesktopBugs";
}

int SESettingsValues::Read( const wchar_t* _wszName, int _iFallback )
{
	DWORD uiValue = 0;
	DWORD uiSize = sizeof( uiValue );
	const LSTATUS iStatus = RegGetValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszKey, _wszName, RRF_RT_REG_DWORD, nullptr, &uiValue, &uiSize );
	return iStatus == ERROR_SUCCESS ? static_cast<int>( uiValue ) : _iFallback;
}

void SESettingsValues::Write( const wchar_t* _wszName, int _iValue )
{
	const DWORD uiValue = static_cast<DWORD>( _iValue );
	RegSetKeyValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszKey, _wszName, REG_DWORD, &uiValue, sizeof( uiValue ) );
}

bool SESettingsStore::StartsAtSignIn()
{
	BYTE uiApproved[ 12 ] = {};
	DWORD uiSize = sizeof( uiApproved );
	RegGetValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszApprovedKey, SESettingsValuesConstants::s_wszRunValue, RRF_RT_REG_BINARY, nullptr, uiApproved, &uiSize );
	return ( uiApproved[ 0 ] & 1 ) == 0
		&& RegGetValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszRunKey, SESettingsValuesConstants::s_wszRunValue, RRF_RT_REG_SZ, nullptr, nullptr, nullptr ) == ERROR_SUCCESS;
}

void SESettingsStore::SetStartsAtSignIn( bool _bStarts )
{
	RegDeleteKeyValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszApprovedKey, SESettingsValuesConstants::s_wszRunValue );
	if ( !_bStarts )
	{
		RegDeleteKeyValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszRunKey, SESettingsValuesConstants::s_wszRunValue );
		return;
	}
	wchar_t wszPath[ MAX_PATH * 2 ] = {};
	GetModuleFileNameW( nullptr, wszPath, MAX_PATH * 2 );
	const std::wstring Command = L"\"" + std::wstring( wszPath ) + L"\" --tray";
	RegSetKeyValueW( HKEY_CURRENT_USER, SESettingsValuesConstants::s_wszRunKey, SESettingsValuesConstants::s_wszRunValue, REG_SZ, Command.c_str(),
		static_cast<DWORD>( ( Command.size() + 1 ) * sizeof( wchar_t ) ) );
}
