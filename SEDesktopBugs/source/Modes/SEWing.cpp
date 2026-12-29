// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SEWing.h>

using namespace SECreatureTools;

namespace SEWingShapes
{
	/// from start to end, as shares of the wing's length and width
	struct SEVein
	{
		float m_fStartX;
		float m_fStartY;
		float m_fEndX;
		float m_fEndY;
	};

	static constexpr SEVein s_FlyVeins[] = {
		{ 0.00f, 0.00f, 0.30f, -0.20f }, { 0.30f, -0.20f, 0.56f, -0.34f },
		{ 0.15f, -0.08f, 0.50f, -0.21f }, { 0.50f, -0.21f, 0.86f, -0.24f },
		{ 0.10f, -0.04f, 0.50f, -0.04f }, { 0.50f, -0.04f, 0.97f, -0.02f },
		{ 0.06f, 0.02f, 0.45f, 0.13f }, { 0.45f, 0.13f, 0.76f, 0.19f }, { 0.76f, 0.19f, 0.93f, 0.02f },
		{ 0.05f, 0.04f, 0.40f, 0.32f }, { 0.40f, 0.32f, 0.62f, 0.52f },
		{ 0.42f, -0.04f, 0.42f, 0.12f }, { 0.64f, 0.17f, 0.58f, 0.47f },
	};
	static constexpr SEVein s_AntVeins[] = {
		{ 0.00f, 0.00f, 0.30f, -0.14f }, { 0.30f, -0.14f, 0.60f, -0.30f },
		{ 0.08f, 0.00f, 0.50f, 0.02f }, { 0.50f, 0.02f, 0.92f, 0.06f },
		{ 0.06f, 0.03f, 0.42f, 0.24f }, { 0.42f, 0.24f, 0.60f, 0.52f },
		{ 0.38f, -0.18f, 0.42f, 0.02f }, { 0.62f, -0.28f, 0.72f, 0.04f }, { 0.44f, 0.02f, 0.40f, 0.23f },
	};
}

using namespace SEWingShapes;

void SEWing::Describe( SEBuildBodySpriteDesc* _pDesc ) const
{
	_pDesc->m_pSurface = GetSurface;
	_pDesc->m_pUser = this;
	_pDesc->m_fBack = -0.03f * m_fLength;
	_pDesc->m_fFront = 1.03f * m_fLength;
	_pDesc->m_fHalfWidth = 0.68f * m_fWidth;
}

SEBodyPoint SEWing::GetSurface( const void* _pWing, float _fX, float _fY )
{
	const SEWing* pWing = static_cast<const SEWing*>( _pWing );
	SEBodyPoint Point;
	const float fX = _fX / pWing->m_fLength;
	const float fY = _fY / pWing->m_fWidth;
	if ( fX <= 0.0f || fX >= 1.0f )
	{
		return Point;
	}
	const float fFront = -0.36f * std::pow( std::sin( s_fPi * fX ), 0.6f );
	const float fBack = 0.64f * std::pow( std::sin( s_fPi * std::pow( fX, 1.3f ) ), 0.6f );
	if ( fY < fFront || fY > fBack )
	{
		return Point;
	}

	// thick veins at the hinge and along the front edge, thin ones towards the tip
	const float fThick = 0.012f * pWing->m_fLength * ( 1.3f - 0.8f * fX );
	float fVein = SmoothStep( 2.2f * fThick, 0.8f * fThick, ( fY - fFront ) * pWing->m_fWidth );
	const SEVein* pVeins = pWing->m_bFly ? s_FlyVeins : s_AntVeins;
	const size_t uiVeins = pWing->m_bFly ? std::size( s_FlyVeins ) : std::size( s_AntVeins );
	for ( size_t i = 0; i < uiVeins; ++i )
	{
		const float fAxisX = ( pVeins[ i ].m_fEndX - pVeins[ i ].m_fStartX ) * pWing->m_fLength;
		const float fAxisY = ( pVeins[ i ].m_fEndY - pVeins[ i ].m_fStartY ) * pWing->m_fWidth;
		const float fFromX = _fX - pVeins[ i ].m_fStartX * pWing->m_fLength;
		const float fFromY = _fY - pVeins[ i ].m_fStartY * pWing->m_fWidth;
		const float fAlong = std::clamp( ( fFromX * fAxisX + fFromY * fAxisY ) / ( fAxisX * fAxisX + fAxisY * fAxisY ), 0.0f, 1.0f );
		const float fOffX = fFromX - fAxisX * fAlong;
		const float fOffY = fFromY - fAxisY * fAlong;
		fVein = (std::max)( fVein, SmoothStep( 1.5f * fThick, 0.6f * fThick, std::sqrt( fOffX * fOffX + fOffY * fOffY ) ) );
	}
	if ( !pWing->m_bFly )
	{
		// the dark cell that ants have at the front edge
		const float fCellX = ( fX - 0.60f ) / 0.09f;
		const float fCellY = ( fY + 0.31f ) / 0.055f;
		fVein = (std::max)( fVein, 0.9f * SmoothStep( 1.0f, 0.7f, fCellX * fCellX + fCellY * fCellY ) );
	}

	// thin as a soap bubble, so it takes on a hint of color
	const SEColor Sheen = GetHueColor( 0.45f + 0.5f * GetNoise( fX * 5.0f, fY * 4.0f ) );
	const SEColor Clear = MixColors( &pWing->m_Membrane, &Sheen, 0.22f );
	Point.m_Color = MixColors( &Clear, &pWing->m_Vein, fVein );
	Point.m_Color.a = Mix( pWing->m_Membrane.a, pWing->m_Vein.a, fVein );
	Point.m_fHeight = pWing->m_fWidth * ( 0.035f * GetNoise( fX * 7.0f + 20.0f, fY * 9.0f + 20.0f ) + 0.01f * fVein );
	Point.m_fGloss = 0.9f;
	return Point;
}
