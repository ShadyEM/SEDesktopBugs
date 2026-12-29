// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SEFlySpecies.h>
#include <Modes/SEWing.h>

using namespace SECreatureTools;

const SEFlySpecies* SEFlySpecies::Get( int _iType )
{
	static const SEFlySpecies s_Species[ eSEFlyType_Count ] = {
		{ .m_wszName = L"House fly", .m_fStripes = 0.85f,
			.m_Thorax = { 0.42f, 0.41f, 0.38f }, .m_Abdomen = { 0.40f, 0.35f, 0.26f }, .m_Shimmer = { 0.55f, 0.53f, 0.47f }, .m_Dark = { 0.07f, 0.065f, 0.06f },
			.m_Eye = { 0.42f, 0.09f, 0.05f }, .m_Leg = { 0.08f, 0.07f, 0.065f } },
		{ .m_wszName = L"Bluebottle", .m_fSize = 1.35f, .m_fWidth = 1.12f, .m_fSpeed = 1.1f, .m_fGloss = 0.9f, .m_fStripes = 0.3f,
			.m_Thorax = { 0.13f, 0.15f, 0.21f }, .m_Abdomen = { 0.05f, 0.15f, 0.46f }, .m_Shimmer = { 0.12f, 0.36f, 0.62f }, .m_Dark = { 0.03f, 0.04f, 0.08f },
			.m_Eye = { 0.36f, 0.08f, 0.05f }, .m_Leg = { 0.05f, 0.05f, 0.055f } },
		{ .m_wszName = L"Greenbottle", .m_fSize = 1.12f, .m_fWidth = 1.05f, .m_fSpeed = 1.2f, .m_fGloss = 1.0f,
			.m_Thorax = { 0.07f, 0.42f, 0.17f }, .m_Abdomen = { 0.09f, 0.48f, 0.14f }, .m_Shimmer = { 0.55f, 0.50f, 0.10f }, .m_Dark = { 0.02f, 0.13f, 0.08f },
			.m_Eye = { 0.38f, 0.11f, 0.06f }, .m_Leg = { 0.05f, 0.05f, 0.05f } },
		{ .m_wszName = L"Fruit fly", .m_fSize = 0.55f, .m_fWidth = 0.95f, .m_fSpeed = 0.7f, .m_fGloss = 0.4f, .m_bBands = true,
			.m_Thorax = { 0.68f, 0.44f, 0.18f }, .m_Abdomen = { 0.76f, 0.56f, 0.26f }, .m_Shimmer = { 0.80f, 0.60f, 0.30f }, .m_Dark = { 0.20f, 0.10f, 0.05f },
			.m_Eye = { 0.72f, 0.05f, 0.03f }, .m_Leg = { 0.58f, 0.38f, 0.17f } },
	};
	return &s_Species[ _iType ];
}

const SEWing* SEFlySpecies::GetWing()
{
	static const SEWing s_Wing = { .m_fLength = 10.4f, .m_fWidth = 4.5f, .m_bFly = true };
	return &s_Wing;
}

SEBodyPoint SEFlySpecies::GetSurface( const void* _pSpecies, float _fX, float _fY )
{
	const SEFlySpecies* pSpecies = static_cast<const SEFlySpecies*>( _pSpecies );
	const float fY = _fY / pSpecies->m_fWidth;
	const float fSide = std::fabs( fY );
	SEBodyPoint Point;

	// pointed behind, with a seam between the plates
	const float fBackX = ( _fX + 3.2f ) / ( _fX < -3.2f ? 3.9f : 3.2f );
	const float fAbdomen = fBackX * fBackX + std::pow( fSide / 2.75f, 2.0f );
	if ( fAbdomen < 1.0f )
	{
		const float fPlate = ( _fX + 20.0f - 0.10f * fY * fY ) / 1.62f;
		const float fAcross = fPlate - std::floor( fPlate );
		const float fSeam = SmoothStep( 0.16f, 0.0f, fAcross );
		Point.m_fHeight = 2.6f * std::sqrt( 1.0f - fAbdomen ) - 0.12f * fSeam;
		const float fChecks = SmoothStep( 0.35f, 0.65f, GetNoise( _fX * 0.7f + 9.0f, fSide * 0.9f ) );
		Point.m_Color = MixColors( &pSpecies->m_Abdomen, &pSpecies->m_Shimmer, 0.7f * fChecks * ( 1.0f - fAbdomen ) );
		float fDark = 0.7f * fSeam;
		if ( pSpecies->m_bBands )
		{
			// the last plates are all dark
			fDark = (std::max)( SmoothStep( 0.45f, 0.25f, fAcross ), SmoothStep( -4.6f, -5.6f, _fX ) );
		}
		else
		{
			fDark = (std::max)( fDark, 0.75f * SmoothStep( 0.5f, 0.15f, fSide ) * SmoothStep( 0.95f, 0.5f, fAbdomen ) );
		}
		Point.m_Color = MixColors( &Point.m_Color, &pSpecies->m_Dark, fDark );
		Point.m_fGloss = pSpecies->m_fGloss;
	}

	const float fThorax = std::pow( std::fabs( _fX - 1.7f ) / 3.1f, 2.3f ) + std::pow( fSide / 2.65f, 2.3f );
	if ( fThorax < 1.0f )
	{
		// a groove across the middle, and the small shield at the rear
		const float fGroove = std::exp( -( _fX - 1.9f ) * ( _fX - 1.9f ) / 0.05f );
		const float fShield = ( _fX + 0.6f ) * ( _fX + 0.6f ) / 1.3f + fY * fY / 2.2f;
		Point.m_fHeight = 1.2f + 2.4f * std::sqrt( 1.0f - fThorax ) - 0.12f * fGroove + 0.35f * std::sqrt( (std::max)( 0.0f, 1.0f - fShield ) );
		const float fGrain = GetNoise( _fX * 1.3f, fY * 1.3f );
		Point.m_Color = MixColors( &pSpecies->m_Thorax, &pSpecies->m_Shimmer, 0.45f * fGrain );
		const float fLines = SmoothStep( 0.34f, 0.18f, std::fabs( fSide - 0.55f ) ) + SmoothStep( 0.38f, 0.20f, std::fabs( fSide - 1.55f ) );
		const float fStripes = pSpecies->m_fStripes * (std::min)( 1.0f, fLines ) * SmoothStep( 4.6f, 3.8f, _fX ) * SmoothStep( -0.6f, 0.3f, _fX );
		Point.m_Color = MixColors( &Point.m_Color, &pSpecies->m_Dark, (std::max)( fStripes, 0.4f * fGroove ) );
		Point.m_fGloss = pSpecies->m_fGloss;
	}

	const float fHead = ( _fX - 5.4f ) * ( _fX - 5.4f ) / 2.0f + fY * fY / 5.0f;
	if ( fHead < 1.0f )
	{
		Point.m_fHeight = 0.8f + 1.5f * std::sqrt( 1.0f - fHead );
		// a pale face with a dark stripe up to the three small eyes
		const SEColor Face = { 0.62f, 0.58f, 0.48f, 1.0f };
		Point.m_Color = MixColors( &Face, &pSpecies->m_Dark, SmoothStep( 0.42f, 0.22f, fSide ) );
		Point.m_fGloss = 0.3f;
		const float fEyeX = ( _fX - 5.45f + 0.12f * fSide ) / 1.36f;
		const float fEyeY = ( fSide - 1.42f ) / 1.02f;
		const float fEye = fEyeX * fEyeX + fEyeY * fEyeY;
		if ( fEye < 1.0f )
		{
			// facets in rows that are shifted by half of one
			const float fRow = _fX * 5.5f;
			const float fColumn = fSide * 5.5f + 0.5f * std::floor( fRow );
			const float fFacet = std::sin( s_fPi * ( fRow - std::floor( fRow ) ) ) * std::sin( s_fPi * ( fColumn - std::floor( fColumn ) ) );
			Point.m_fHeight = 1.2f + 1.5f * std::sqrt( 1.0f - fEye );
			const float fShade = 0.72f + 0.42f * fFacet;
			Point.m_Color = { pSpecies->m_Eye.r * fShade, pSpecies->m_Eye.g * fShade, pSpecies->m_Eye.b * fShade, 1.0f };
			Point.m_fGloss = 1.0f;
		}
	}
	return Point;
}
