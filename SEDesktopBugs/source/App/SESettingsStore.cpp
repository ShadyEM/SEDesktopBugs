// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <string>
#include <App/SESettingsStore.h>
#include <App/SESettingsValues.h>

namespace SESettingsStoreTools
{
	struct SEValue
	{
		std::wstring m_Name;
		int* m_pValue;
		int m_iMin;
		int m_iMax;
	};

	static void TransferValue( const SEValue* _pValue, bool _bSave )
	{
		if ( _bSave )
		{
			SESettingsValues::Write( _pValue->m_Name.c_str(), *_pValue->m_pValue );
		}
		else
		{
			*_pValue->m_pValue = std::clamp( SESettingsValues::Read( _pValue->m_Name.c_str(), *_pValue->m_pValue ), _pValue->m_iMin, _pValue->m_iMax );
		}
	}

	/// loads or saves every number, so that the two can never disagree about a name
	static void Transfer( SEBugsSettings* _pSettings, bool _bSave )
	{
		// in the order of eSECreature
		static const wchar_t* const s_wszCreatures[ eSECreature_Count ] = { L"Ant", L"Spider", L"Cockroach", L"Fly", L"Blood", L"Rain", L"Crack" };
		// what each mode is saved as; never changes, however the list grows
		static constexpr int s_iSavedModes[ eSEBugsMode_Count ] = { 0, 1, 2, 7, 5, 6, 4, 3 };
		int iSavedMode = s_iSavedModes[ _pSettings->m_iMode ];
		SEValue Mode = { L"Mode", &iSavedMode, 0, eSEBugsMode_Count - 1 };
		TransferValue( &Mode, _bSave );
		for ( int i = 0; i < eSEBugsMode_Count && !_bSave; ++i )
		{
			_pSettings->m_iMode = s_iSavedModes[ i ] == iSavedMode ? i : _pSettings->m_iMode;
		}
		for ( int i = 0; i < eSECreature_Count; ++i )
		{
			SECreatureSettings* pCreature = &_pSettings->m_Creatures[ i ];
			SEValue Values[] = {
				{ L"Count", &pCreature->m_iCount, 0, SECreatureSettings::s_iMaxCount },
				{ L"Size", &pCreature->m_iSize, SECreatureSettings::s_iMinSize, SECreatureSettings::s_iMaxSize },
				{ L"Activity", &pCreature->m_iActivity, 0, 100 },
				{ L"Appetite", &pCreature->m_iHabit, 0, 100 },
				{ L"Types", &pCreature->m_iTypes, 1, ( 1 << SECreatureSettings::s_iMaxTypes ) - 1 },
				{ L"Colors", &pCreature->m_iColors, 0, eSEColors_Count - 1 },
				{ L"CustomColor", &pCreature->m_iCustomColor, 0, 0xFFFFFF },
				{ L"Movement", &pCreature->m_iMovement, 0, SECreatureSettings::s_iMovements - 1 },
				{ L"Mouse", &pCreature->m_iMouse, 0, eSEMouse_Count - 1 },
			};
			for ( SEValue& Value : Values )
			{
				Value.m_Name = s_wszCreatures[ i ] + Value.m_Name;
				TransferValue( &Value, _bSave );
			}
		}
	}
}

void SESettingsStore::Load( SEBugsSettings* _pSettings )
{
	SESettingsStoreTools::Transfer( _pSettings, false );
	_pSettings->m_bShowInScreenshots = SESettingsValues::Read( L"ShowInScreenshots", 0 ) != 0;
	_pSettings->m_iVolume = std::clamp( SESettingsValues::Read( L"Volume", _pSettings->m_iVolume ), 0, 100 );
	SEMaterialSettings* pMaterial = &_pSettings->m_Material;
	pMaterial->m_bOn = SESettingsValues::Read( L"MaterialOn", pMaterial->m_bOn ) != 0;
	pMaterial->m_iMaterial = std::clamp( SESettingsValues::Read( L"Material", pMaterial->m_iMaterial ), 0, eSEDesktopMaterial_Count - 1 );
	pMaterial->m_iStrength = std::clamp( SESettingsValues::Read( L"MaterialStrength", pMaterial->m_iStrength ), 0, 100 );
	pMaterial->m_bMouseLight = SESettingsValues::Read( L"MaterialMouseLight", pMaterial->m_bMouseLight ) != 0;
}

void SESettingsStore::Save( const SEBugsSettings* _pSettings )
{
	SEBugsSettings Copy = *_pSettings;
	SESettingsStoreTools::Transfer( &Copy, true );
	SESettingsValues::Write( L"ShowInScreenshots", _pSettings->m_bShowInScreenshots );
	SESettingsValues::Write( L"Volume", _pSettings->m_iVolume );
	SESettingsValues::Write( L"MaterialOn", _pSettings->m_Material.m_bOn );
	SESettingsValues::Write( L"Material", _pSettings->m_Material.m_iMaterial );
	SESettingsValues::Write( L"MaterialStrength", _pSettings->m_Material.m_iStrength );
	SESettingsValues::Write( L"MaterialMouseLight", _pSettings->m_Material.m_bMouseLight );
}

bool SESettingsStore::WasRunning()
{
	return SESettingsValues::Read( L"Running", 1 ) != 0;
}

void SESettingsStore::SetRunning( bool _bRunning )
{
	SESettingsValues::Write( L"Running", _bRunning );
}
