// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SEBodySprite.h>

struct SEWing;

enum eSEFlyType : int
{
	eSEFlyType_House,
	eSEFlyType_Bluebottle,
	eSEFlyType_Greenbottle,
	eSEFlyType_Fruit,
	eSEFlyType_Count
};

/// Drawn on the plan of a house fly that is 14 units long; the size and width turn it into the others.
struct SEFlySpecies
{
	const wchar_t* m_wszName = nullptr;
	float m_fSize = 1.0f;
	float m_fWidth = 1.0f;
	float m_fSpeed = 1.0f;
	float m_fGloss = 0.3f;
	/// share of the stripes along the thorax
	float m_fStripes = 0.0f;
	/// dark bands across the abdomen, or a checkered shimmer without them
	bool m_bBands = false;
	SEColor m_Thorax;
	SEColor m_Abdomen;
	/// what the colors turn to where the light falls differently
	SEColor m_Shimmer;
	SEColor m_Dark;
	SEColor m_Eye;
	SEColor m_Leg;

	static const SEFlySpecies* Get( int _iType );
	static const SEWing* GetWing();
	/// an SEBodySurface for an SEFlySpecies
	static SEBodyPoint GetSurface( const void* _pSpecies, float _fX, float _fY );
};
