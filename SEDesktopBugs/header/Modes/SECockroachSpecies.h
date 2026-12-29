// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SEBodySprite.h>

enum eSECockroachType : int
{
	eSECockroachType_American,
	eSECockroachType_German,
	eSECockroachType_Oriental,
	eSECockroachType_Hissing,
	eSECockroachType_Count
};

/// Drawn on the plan of an American cockroach of 36 mm; the size and width turn it into the others.
struct SECockroachSpecies
{
	const wchar_t* m_wszName = nullptr;
	float m_fSize = 1.0f;
	float m_fWidth = 1.0f;
	float m_fSpeed = 1.0f;
	/// share of the body that the wings cover
	float m_fWings = 1.0f;
	float m_fAntennae = 40.0f;
	float m_fGloss = 0.8f;
	/// two dark stripes behind the head instead of a blotch
	bool m_bStripes = false;
	bool m_bHorns = false;
	SEColor m_Wing;
	SEColor m_WingEdge;
	SEColor m_Shield;
	SEColor m_ShieldMark;
	SEColor m_Abdomen;
	SEColor m_AbdomenEdge;
	SEColor m_Leg;

	static const SECockroachSpecies* Get( int _iType );
	/// an SEBodySurface for an SECockroachSpecies
	static SEBodyPoint GetSurface( const void* _pSpecies, float _fX, float _fY );
};
