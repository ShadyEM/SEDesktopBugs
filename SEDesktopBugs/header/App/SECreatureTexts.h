// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEBugsSettings.h>

/// What the settings window calls the knobs of each kind, the same on every system.
struct SECreatureTexts
{
	const wchar_t* m_wszName;
	const wchar_t* m_wszHabit;
	const wchar_t* m_wszMovements[ SECreatureSettings::s_iMovements ];
	const wchar_t* const* m_pColors;
	const wchar_t* const* m_pMouse;
	const wchar_t* m_wszMore;
	const wchar_t* m_wszFewer;
	int m_iStep;
	int m_iTypes;
	/// how many the preview has
	int m_iPreviewCount;
	/// the big ones have to be drawn smaller to fit
	float m_fPreviewScale;

	/// an eSECreature
	static const SECreatureTexts* Get( int _iCreature );
	static const wchar_t* GetTypeName( int _iCreature, int _iType );
};
