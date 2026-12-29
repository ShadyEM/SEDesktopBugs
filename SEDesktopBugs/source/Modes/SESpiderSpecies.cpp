// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SESpiderSpecies.h>

using namespace SECreatureTools;

namespace SESpiderSpeciesTools
{
	static SEColor Shade( const SEColor* _pColor, float _fShade )
	{
		return { _pColor->r * _fShade, _pColor->g * _fShade, _pColor->b * _fShade, 1.0f };
	}

	/// a dome: 0 at the rim, 1 at the top
	static float Dome( float _fRim )
	{
		return std::sqrt( (std::max)( 0.0f, 1.0f - _fRim ) );
	}
}

using namespace SESpiderSpeciesTools;

const SESpiderSpecies* SESpiderSpecies::Get( int _iType )
{
	static const SESpiderSpecies s_Species[ eSESpiderType_Count ] = {
		{ .m_wszName = L"House spider", .m_eType = eSESpiderType_House, .m_fSize = 1.45f, .m_fWalk = 34.0f, .m_fRun = 210.0f,
			.m_fHead = 2.4f, .m_vHead = { 3.5f, 2.7f }, .m_fAbdomen = -5.9f, .m_vAbdomen = { 5.0f, 3.3f }, .m_fReach = { 27.0f, 22.0f, 18.5f, 26.0f },
			.m_fLeg = 0.52f, .m_fFur = 0.35f, .m_fGloss = 0.25f,
			.m_HeadColor = { 0.44f, 0.29f, 0.16f }, .m_HeadEdge = { 0.24f, 0.15f, 0.08f }, .m_AbdomenColor = { 0.27f, 0.19f, 0.12f }, .m_Marking = { 0.62f, 0.48f, 0.31f },
			.m_LegColor = { 0.46f, 0.30f, 0.17f }, .m_Knee = { 0.36f, 0.22f, 0.12f }, .m_Band = { 0.25f, 0.15f, 0.08f } },
		{ .m_wszName = L"Jumping spider", .m_eType = eSESpiderType_Jumping, .m_fSize = 1.9f, .m_fWalk = 42.0f, .m_fRun = 90.0f,
			.m_fHead = 3.0f, .m_vHead = { 4.4f, 3.7f }, .m_fAbdomen = -5.4f, .m_vAbdomen = { 4.9f, 3.4f }, .m_fReach = { 11.5f, 10.0f, 10.0f, 11.8f },
			.m_fLeg = 0.95f, .m_fFur = 0.85f, .m_fGloss = 0.12f, .m_bHops = true,
			.m_HeadColor = { 0.10f, 0.09f, 0.09f }, .m_HeadEdge = { 0.36f, 0.33f, 0.30f }, .m_AbdomenColor = { 0.09f, 0.08f, 0.08f }, .m_Marking = { 0.92f, 0.89f, 0.84f },
			.m_LegColor = { 0.13f, 0.12f, 0.12f }, .m_Knee = { 0.11f, 0.10f, 0.10f }, .m_Band = { 0.60f, 0.57f, 0.52f } },
		{ .m_wszName = L"Redback", .m_eType = eSESpiderType_Redback, .m_fSize = 1.5f, .m_fWalk = 24.0f, .m_fRun = 90.0f,
			.m_fHead = 2.1f, .m_vHead = { 2.5f, 2.0f }, .m_fAbdomen = -5.0f, .m_vAbdomen = { 5.2f, 5.0f }, .m_fReach = { 23.0f, 16.0f, 11.5f, 20.0f },
			.m_fLeg = 0.42f, .m_fFur = 0.0f, .m_fGloss = 1.0f,
			.m_HeadColor = { 0.05f, 0.04f, 0.045f }, .m_HeadEdge = { 0.03f, 0.025f, 0.03f }, .m_AbdomenColor = { 0.045f, 0.04f, 0.045f }, .m_Marking = { 0.86f, 0.10f, 0.04f },
			.m_LegColor = { 0.07f, 0.055f, 0.055f }, .m_Knee = { 0.05f, 0.04f, 0.04f }, .m_Band = { 0.05f, 0.04f, 0.04f } },
		{ .m_wszName = L"Tarantula", .m_eType = eSESpiderType_Tarantula, .m_fSize = 0.95f, .m_fWalk = 22.0f, .m_fRun = 95.0f,
			.m_fHead = 6.6f, .m_vHead = { 8.6f, 7.3f }, .m_fAbdomen = -13.4f, .m_vAbdomen = { 11.0f, 8.2f }, .m_fReach = { 41.0f, 36.0f, 33.0f, 42.0f },
			.m_fLeg = 2.1f, .m_fFur = 1.0f, .m_fGloss = 0.10f,
			.m_HeadColor = { 0.13f, 0.10f, 0.09f }, .m_HeadEdge = { 0.56f, 0.40f, 0.26f }, .m_AbdomenColor = { 0.085f, 0.07f, 0.07f }, .m_Marking = { 0.36f, 0.20f, 0.13f },
			.m_LegColor = { 0.12f, 0.095f, 0.09f }, .m_Knee = { 0.84f, 0.33f, 0.07f }, .m_Band = { 0.42f, 0.30f, 0.22f } },
	};
	return &s_Species[ _iType ];
}

float SESpiderSpecies::GetFront() const
{
	return m_fHead + m_vHead.x * 1.45f + 0.5f;
}

float SESpiderSpecies::GetBack() const
{
	return m_fAbdomen - m_vAbdomen.x * 1.2f - 0.5f;
}

void SESpiderSpecies::GetLegs( SELegPair* _pPairs ) const
{
	static constexpr float s_fHips[ 4 ] = { 0.65f, 1.25f, 1.85f, 2.45f };
	static constexpr float s_fFeet[ 4 ] = { 0.58f, 1.18f, 1.92f, 2.62f };
	for ( int i = 0; i < 4; ++i )
	{
		SELegPair* pPair = &_pPairs[ i ];
		pPair->m_vHip.x = m_fHead + 0.72f * m_vHead.x * std::cos( s_fHips[ i ] );
		pPair->m_vHip.y = 0.72f * m_vHead.y * std::sin( s_fHips[ i ] );
		pPair->m_vFoot.x = m_fHead + m_fReach[ i ] * std::cos( s_fFeet[ i ] );
		pPair->m_vFoot.y = m_fReach[ i ] * std::sin( s_fFeet[ i ] );
		pPair->m_vKnee.x = 0.0f;
		pPair->m_vKnee.y = 1.0f;
		pPair->m_fThigh = 0.46f * m_fReach[ i ];
		pPair->m_fShin = 0.36f * m_fReach[ i ];
		pPair->m_fFoot = 0.32f * m_fReach[ i ];
		// the middle legs would run into each other if they bent as much as the outer ones
		pPair->m_fSplay = i == 0 || i == 3 ? 0.42f : 0.12f;
	}
}

SEBodyPoint SESpiderSpecies::GetSurface( const void* _pSpecies, float _fX, float _fY )
{
	const SESpiderSpecies* pSpecies = static_cast<const SESpiderSpecies*>( _pSpecies );
	SEBodyPoint Point;
	// the narrow waist
	const float fFrom = pSpecies->m_fAbdomen + 0.8f * pSpecies->m_vAbdomen.x;
	const float fWaist = 0.22f * pSpecies->m_vHead.y;
	if ( _fX > fFrom && _fX < pSpecies->m_fHead && std::fabs( _fY ) < fWaist )
	{
		Point.m_fHeight = fWaist * Dome( _fY * _fY / ( fWaist * fWaist ) );
		Point.m_Color = Shade( &pSpecies->m_HeadEdge, 0.8f );
	}
	// spinnerets
	const float fSpinnerX = ( _fX - pSpecies->m_fAbdomen + pSpecies->m_vAbdomen.x * 1.02f ) / ( 0.17f * pSpecies->m_vAbdomen.x );
	const float fSpinnerY = ( std::fabs( _fY ) - 0.10f * pSpecies->m_vAbdomen.y ) / ( 0.09f * pSpecies->m_vAbdomen.y );
	const float fSpinner = fSpinnerX * fSpinnerX + fSpinnerY * fSpinnerY;
	if ( fSpinner < 1.0f )
	{
		Point.m_fHeight = 0.1f * pSpecies->m_vAbdomen.y * Dome( fSpinner );
		Point.m_Color = Shade( &pSpecies->m_LegColor, 0.9f );
	}
	pSpecies->AddFace( &Point, _fX, _fY );
	pSpecies->AddHead( &Point, _fX, _fY );
	pSpecies->AddAbdomen( &Point, _fX, _fY );
	return Point;
}

void SESpiderSpecies::AddAbdomen( SEBodyPoint* _pPoint, float _fX, float _fY ) const
{
	const float fX = ( _fX - m_fAbdomen ) / m_vAbdomen.x;
	// widest behind the middle
	const float fY = _fY / ( m_vAbdomen.y * ( 1.0f - 0.10f * fX - 0.06f * fX * fX ) );
	const float fSide = std::fabs( fY );
	const float fAround = std::atan2( fY, fX );
	// hairs stand out past the outline
	const float fHairs = m_fFur * ( 0.30f * GetNoise( fAround * 26.0f + 90.0f, 3.0f ) - 0.12f );
	const float fRim = std::pow( std::fabs( fX ), 2.15f ) + std::pow( fSide, 2.15f ) - fHairs;
	if ( fRim >= 1.0f )
	{
		return;
	}

	const float fStrand = GetNoise( _fX * 1.3f / m_vAbdomen.y * 5.0f, _fY * 5.0f / m_vAbdomen.y * 5.0f );
	_pPoint->m_fHeight = 0.95f * m_vAbdomen.y * Dome( fRim ) + 0.045f * m_vAbdomen.y * m_fFur * fStrand;
	_pPoint->m_fGloss = m_fGloss;
	float fMark = 0.0f;
	switch ( m_eType )
	{
	case eSESpiderType_House:
	{
		// a dark stripe with pale chevrons on mottled brown
		const float fChevron = ( _fX - 1.1f * std::fabs( _fY ) ) / 1.75f;
		const float fAcross = fChevron - std::floor( fChevron );
		fMark = SmoothStep( 0.35f, 0.6f, fAcross ) * SmoothStep( 1.0f, 0.85f, fAcross ) * SmoothStep( 0.72f, 0.45f, fSide ) * SmoothStep( 0.95f, 0.5f, fX );
		fMark = (std::max)( 0.85f * fMark, 0.55f * SmoothStep( 0.55f, 0.8f, GetNoise( _fX * 1.5f, _fY * 1.5f ) ) * SmoothStep( 0.3f, 0.7f, fSide ) );
		break;
	}
	case eSESpiderType_Jumping:
	{
		const float fSpot = SmoothStep( 0.27f, 0.20f, std::hypot( fX - 0.02f, fY * 0.8f ) );
		const float fPair = SmoothStep( 0.15f, 0.09f, std::hypot( fX + 0.48f, fSide - 0.34f ) );
		const float fBand = SmoothStep( 0.62f, 0.72f, fRim ) * SmoothStep( 0.15f, 0.45f, fX );
		fMark = (std::max)( (std::max)( fSpot, fPair ), 0.9f * fBand );
		break;
	}
	case eSESpiderType_Redback:
	{
		const float fHalf = 0.17f + 0.07f * std::sin( fX * 9.0f ) + 0.06f * SmoothStep( 0.2f, -0.3f, fX );
		fMark = SmoothStep( fHalf + 0.05f, fHalf - 0.03f, fSide ) * SmoothStep( 0.62f, 0.45f, fX ) * SmoothStep( -0.97f, -0.86f, fX );
		break;
	}
	default:
		// long reddish hairs between the dark ones
		fMark = 0.75f * SmoothStep( 0.62f, 0.85f, GetNoise( _fX * 0.45f, _fY * 3.2f ) );
		break;
	}
	const SEColor Skin = MixColors( &m_AbdomenColor, &m_Marking, fMark );
	_pPoint->m_Color = Shade( &Skin, 1.0f + m_fFur * 0.7f * ( fStrand - 0.5f ) );
}

void SESpiderSpecies::AddHead( SEBodyPoint* _pPoint, float _fX, float _fY ) const
{
	const float fX = ( _fX - m_fHead ) / m_vHead.x;
	// narrower towards the face, less so for jumping spiders
	const float fNarrow = m_eType == eSESpiderType_Jumping ? 0.12f : 0.36f;
	const float fY = _fY / ( m_vHead.y * ( 1.0f - fNarrow * SmoothStep( 0.0f, 0.9f, fX ) ) );
	const float fAround = std::atan2( fY, fX );
	const float fHairs = 0.7f * m_fFur * ( 0.28f * GetNoise( fAround * 22.0f + 70.0f, 9.0f ) - 0.12f );
	const float fPower = m_eType == eSESpiderType_Jumping ? 3.0f : 2.3f;
	const float fRim = std::pow( std::fabs( fX ), fPower ) + std::pow( std::fabs( fY ), fPower ) - fHairs;
	if ( fRim >= 1.0f )
	{
		return;
	}

	const float fStrand = GetNoise( _fX * 7.0f / m_vHead.y * 2.0f, _fY * 16.0f / m_vHead.y );
	// grooves run out from a dimple in the middle
	const float fMiddle = std::hypot( fX + 0.25f, fY );
	const float fSpoke = std::pow( std::fabs( std::cos( 4.0f * std::atan2( fY, fX + 0.25f ) ) ), 10.0f ) * SmoothStep( 0.08f, 0.25f, fMiddle ) * SmoothStep( 0.95f, 0.6f, fMiddle );
	const float fGroove = m_eType == eSESpiderType_Jumping ? 0.0f : (std::max)( 0.7f * fSpoke, SmoothStep( 0.14f, 0.04f, fMiddle ) );
	_pPoint->m_fHeight = m_vHead.y * ( 0.68f * Dome( fRim ) + 0.14f * SmoothStep( 0.0f, 0.6f, fX ) * SmoothStep( 0.8f, 0.2f, std::fabs( fY ) ) - 0.05f * fGroove + 0.035f * m_fFur * fStrand );
	const float fEdge = SmoothStep( 0.62f, 0.95f, fRim + 0.12f * m_fFur * ( fStrand - 0.5f ) );
	const SEColor Skin = MixColors( &m_HeadColor, &m_HeadEdge, fEdge );
	_pPoint->m_Color = Shade( &Skin, ( 1.0f - 0.35f * fGroove ) * ( 1.0f + m_fFur * 0.6f * ( fStrand - 0.5f ) ) );
	_pPoint->m_fGloss = m_fGloss;

	// eyes: x and y as shares of the head shield, and their size
	static constexpr float s_fUsual[ 4 ][ 3 ] = { { 0.86f, 0.11f, 0.075f }, { 0.78f, 0.27f, 0.065f }, { 0.70f, 0.12f, 0.070f }, { 0.66f, 0.33f, 0.065f } };
	static constexpr float s_fJumping[ 4 ][ 3 ] = { { 0.90f, 0.24f, 0.200f }, { 0.76f, 0.62f, 0.125f }, { 0.42f, 0.72f, 0.050f }, { 0.08f, 0.74f, 0.105f } };
	for ( int i = 0; i < 4; ++i )
	{
		const float* pEye = m_eType == eSESpiderType_Jumping ? s_fJumping[ i ] : s_fUsual[ i ];
		const float fRadius = pEye[ 2 ] * m_vHead.x;
		const float fDistance = std::hypot( _fX - m_fHead - pEye[ 0 ] * m_vHead.x, std::fabs( _fY ) - pEye[ 1 ] * m_vHead.y );
		if ( fDistance < fRadius )
		{
			_pPoint->m_fHeight += 1.1f * fRadius * Dome( fDistance * fDistance / ( fRadius * fRadius ) );
			_pPoint->m_Color = { 0.02f, 0.02f, 0.025f, 1.0f };
			_pPoint->m_fGloss = 1.3f;
		}
	}
}

void SESpiderSpecies::AddFace( SEBodyPoint* _pPoint, float _fX, float _fY ) const
{
	// the two jaws that carry the fangs
	const float fX = ( _fX - m_fHead - 1.02f * m_vHead.x ) / ( 0.34f * m_vHead.x );
	const float fY = ( std::fabs( _fY ) - 0.24f * m_vHead.y ) / ( 0.23f * m_vHead.y );
	const float fRim = fX * fX + fY * fY;
	if ( fRim < 1.0f )
	{
		_pPoint->m_fHeight = 0.3f * m_vHead.y * Dome( fRim );
		// jumping spiders have shiny green ones
		const SEColor Green = { 0.05f, 0.42f, 0.30f, 1.0f };
		const float fStrand = GetNoise( _fX * 4.0f, _fY * 9.0f );
		_pPoint->m_Color = m_eType == eSESpiderType_Jumping ? Green : Shade( &m_HeadColor, 0.75f + 0.5f * m_fFur * fStrand );
		_pPoint->m_fGloss = m_eType == eSESpiderType_Jumping ? 1.0f : 0.4f;
	}
}
