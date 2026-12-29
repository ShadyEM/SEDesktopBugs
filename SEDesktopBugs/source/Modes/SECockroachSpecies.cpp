// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECockroachSpecies.h>
#include <Modes/SECreatureTools.h>

using namespace SECreatureTools;

const SECockroachSpecies* SECockroachSpecies::Get( int _iType )
{
	static const SECockroachSpecies s_Species[ eSECockroachType_Count ] = {
		{ .m_wszName = L"American",
			.m_Wing = { 0.40f, 0.145f, 0.05f }, .m_WingEdge = { 0.58f, 0.27f, 0.10f }, .m_Shield = { 0.74f, 0.50f, 0.24f }, .m_ShieldMark = { 0.27f, 0.08f, 0.03f },
			.m_Abdomen = { 0.42f, 0.18f, 0.07f }, .m_AbdomenEdge = { 0.24f, 0.09f, 0.04f }, .m_Leg = { 0.50f, 0.22f, 0.08f } },
		{ .m_wszName = L"German", .m_fSize = 0.52f, .m_fWidth = 0.86f, .m_fSpeed = 0.85f, .m_fAntennae = 44.0f, .m_fGloss = 0.6f, .m_bStripes = true,
			.m_Wing = { 0.55f, 0.35f, 0.16f }, .m_WingEdge = { 0.70f, 0.50f, 0.27f }, .m_Shield = { 0.72f, 0.50f, 0.26f }, .m_ShieldMark = { 0.13f, 0.07f, 0.04f },
			.m_Abdomen = { 0.50f, 0.30f, 0.14f }, .m_AbdomenEdge = { 0.30f, 0.16f, 0.08f }, .m_Leg = { 0.66f, 0.45f, 0.23f } },
		{ .m_wszName = L"Oriental", .m_fSize = 0.78f, .m_fWidth = 1.14f, .m_fSpeed = 0.7f, .m_fWings = 0.24f, .m_fAntennae = 30.0f, .m_fGloss = 1.0f,
			.m_Wing = { 0.12f, 0.055f, 0.035f }, .m_WingEdge = { 0.16f, 0.07f, 0.04f }, .m_Shield = { 0.085f, 0.045f, 0.035f }, .m_ShieldMark = { 0.05f, 0.03f, 0.025f },
			.m_Abdomen = { 0.105f, 0.05f, 0.035f }, .m_AbdomenEdge = { 0.04f, 0.02f, 0.018f }, .m_Leg = { 0.20f, 0.08f, 0.04f } },
		{ .m_wszName = L"Hissing", .m_fSize = 1.35f, .m_fWidth = 1.2f, .m_fSpeed = 0.4f, .m_fWings = 0.0f, .m_fAntennae = 20.0f, .m_fGloss = 0.75f, .m_bHorns = true,
			.m_Shield = { 0.10f, 0.05f, 0.04f }, .m_ShieldMark = { 0.06f, 0.03f, 0.03f },
			.m_Abdomen = { 0.44f, 0.19f, 0.06f }, .m_AbdomenEdge = { 0.12f, 0.05f, 0.03f }, .m_Leg = { 0.22f, 0.10f, 0.05f } },
	};
	return &s_Species[ _iType ];
}

SEBodyPoint SECockroachSpecies::GetSurface( const void* _pSpecies, float _fX, float _fY )
{
	const SECockroachSpecies* pSpecies = static_cast<const SECockroachSpecies*>( _pSpecies );
	const float fY = _fY / pSpecies->m_fWidth;
	const float fSide = std::fabs( fY );
	SEBodyPoint Point;

	const float fHead = ( _fX - 15.4f ) * ( _fX - 15.4f ) / 6.8f + fY * fY / 7.8f;
	if ( fHead < 1.0f )
	{
		Point.m_fHeight = 1.6f * std::sqrt( 1.0f - fHead );
		const float fEye = SmoothStep( 1.5f, 1.9f, fSide );
		const SEColor Eye = { 0.03f, 0.02f, 0.02f, 1.0f };
		Point.m_Color = MixColors( &pSpecies->m_ShieldMark, &Eye, fEye );
		Point.m_fGloss = 1.0f;
	}

	// overlapping plates, each with a darker rear edge
	const float fAbdomen = std::pow( std::fabs( _fX + 5.0f ) / 14.6f, 2.5f ) + std::pow( fSide / 7.2f, 2.3f );
	if ( fAbdomen < 1.0f )
	{
		const float fPlate = ( _fX + 30.0f - 0.035f * fY * fY ) / 2.55f;
		const float fAcross = fPlate - std::floor( fPlate );
		Point.m_fHeight = 3.0f * std::sqrt( 1.0f - fAbdomen ) + 0.42f * ( 1.0f - fAcross ) * SmoothStep( 0.0f, 0.12f, fAcross );
		const float fDark = 1.0f - SmoothStep( 0.10f, 0.5f, fAcross ) * ( 1.0f - 0.7f * SmoothStep( 0.6f, 0.95f, fAbdomen ) );
		Point.m_Color = MixColors( &pSpecies->m_Abdomen, &pSpecies->m_AbdomenEdge, fDark );
		Point.m_fGloss = pSpecies->m_fGloss;
	}

	const float fWing = pSpecies->m_fWings > 0.0f ? ( 9.0f - _fX ) / ( 29.5f * pSpecies->m_fWings ) : -1.0f;
	if ( fWing >= 0.0f && fWing < 1.0f )
	{
		const float fTip = (std::max)( 0.0f, ( fWing - 0.42f ) / 0.58f );
		const float fHalf = 7.35f * ( 0.82f + 0.18f * SmoothStep( 0.0f, 0.3f, fWing ) ) * std::sqrt( 1.0f - std::pow( fTip, 2.7f ) );
		if ( fSide < fHalf )
		{
			const float fAcross = fSide / fHalf;
			// the left wing lies over the right one
			const float fSeam = fY - 1.5f * SmoothStep( 0.0f, 0.45f, fWing );
			const float fBranch = fAcross * 10.0f + 3.2f * fWing * ( 1.0f - fAcross );
			const float fVein = SmoothStep( 0.72f, 1.0f, std::fabs( 2.0f * ( fBranch - std::floor( fBranch ) ) - 1.0f ) );
			Point.m_fHeight = 1.6f + 2.5f * std::sqrt( 1.0f - fAcross * fAcross ) * ( 1.0f - 0.35f * fWing ) + 0.05f * fVein + 0.22f * SmoothStep( 0.25f, -0.25f, fSeam );
			Point.m_Color = MixColors( &pSpecies->m_Wing, &pSpecies->m_WingEdge, SmoothStep( 0.5f, 1.0f, fAcross ) * ( 1.0f - 0.5f * fWing ) );
			const float fShade = ( 1.0f - 0.20f * fVein ) * ( 1.0f - 0.45f * std::exp( -fSeam * fSeam / 0.06f ) ) * ( 0.88f + 0.24f * GetNoise( _fX * 0.9f, _fY * 1.6f ) );
			Point.m_Color = { Point.m_Color.r * fShade, Point.m_Color.g * fShade, Point.m_Color.b * fShade, 1.0f };
			Point.m_fGloss = pSpecies->m_fGloss;
		}
	}

	// the shield that hides most of the head
	const float fShieldX = ( _fX - 10.0f ) / ( _fX > 10.0f ? 5.4f : 4.6f );
	const float fShield = std::pow( std::fabs( fShieldX ), 2.2f ) + std::pow( fSide / 7.1f, 2.2f );
	if ( fShield < 1.0f )
	{
		Point.m_fHeight = 2.4f + 2.2f * std::sqrt( 1.0f - fShield );
		float fMark = 0.0f;
		if ( pSpecies->m_bStripes )
		{
			fMark = SmoothStep( 0.9f, 1.4f, fSide ) * SmoothStep( 3.4f, 2.8f, fSide );
		}
		else
		{
			const float fLobe = ( _fX - 9.6f ) * ( _fX - 9.6f ) / 9.5f + ( fSide - 2.2f ) * ( fSide - 2.2f ) / 7.5f + 0.35f * ( GetNoise( _fX * 0.8f, fSide * 0.8f ) - 0.5f );
			fMark = SmoothStep( 1.15f, 0.65f, fLobe );
		}
		if ( pSpecies->m_bHorns )
		{
			Point.m_fHeight += 1.9f * std::exp( -( ( _fX - 12.0f ) * ( _fX - 12.0f ) + ( fSide - 2.8f ) * ( fSide - 2.8f ) ) / 2.2f );
		}
		Point.m_Color = MixColors( &pSpecies->m_Shield, &pSpecies->m_ShieldMark, fMark );
		Point.m_fGloss = pSpecies->m_fGloss;
	}
	return Point;
}
