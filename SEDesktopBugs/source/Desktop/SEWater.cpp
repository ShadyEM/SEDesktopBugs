// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SEWater.h>

namespace SEWaterTuning
{
	/// at 96 DPI
	static constexpr float s_fCell = 4.0f;
	static constexpr float s_fStepTime = 1.0f / 120.0f;
	/// more than this is dropped, or a slow computer would only get slower
	static constexpr int s_iMostSteps = 6;
	/// pixels per second at 96 DPI
	static constexpr float s_fWaveSpeed = 270.0f;
	/// share of the motion that is lost each second
	static constexpr float s_fLoss = 0.75f;
	/// the square of the cells that a wave goes in a step; from 0.5 on it would blow up
	static constexpr float s_fPull = ( s_fWaveSpeed * s_fStepTime / s_fCell ) * ( s_fWaveSpeed * s_fStepTime / s_fCell );
	static_assert( s_fPull < 0.45f );
	static constexpr float s_fHighest = 40.0f;
	/// share of its height that the water loses each second: splashes at the edges would raise the whole pool
	static constexpr float s_fSettle = 0.35f;
}

using namespace SEWaterTuning;

void SEWater::Initialize( int _iWidth, int _iHeight, float _fDpiScale )
{
	m_iForWidth = _iWidth;
	m_iForHeight = _iHeight;
	m_fDpiScale = _fDpiScale;
	m_fCell = s_fCell * _fDpiScale;
	m_iColumns = (std::max)( 2, static_cast<int>( std::ceil( _iWidth / m_fCell ) ) );
	m_iRows = (std::max)( 2, static_cast<int>( std::ceil( _iHeight / m_fCell ) ) );
	m_Heights.assign( static_cast<size_t>( m_iColumns ) * m_iRows, 0.0f );
	m_Speeds = m_Heights;
	m_fOwed = 0.0f;
}

void SEWater::Update( float _fDeltaTime )
{
	m_fTime += _fDeltaTime;
	m_fOwed = (std::min)( m_fOwed + _fDeltaTime, s_iMostSteps * s_fStepTime );
	while ( m_fOwed >= s_fStepTime )
	{
		m_fOwed -= s_fStepTime;
		Step();
	}
}

void SEWater::Step()
{
	const float fKeep = 1.0f - s_fLoss * s_fStepTime;
	for ( int iY = 0; iY < m_iRows; ++iY )
	{
		// waves come back from the edges of the screen
		const float* pRow = &m_Heights[ static_cast<size_t>( iY ) * m_iColumns ];
		const float* pAbove = iY > 0 ? pRow - m_iColumns : pRow;
		const float* pBelow = iY + 1 < m_iRows ? pRow + m_iColumns : pRow;
		float* pSpeeds = &m_Speeds[ static_cast<size_t>( iY ) * m_iColumns ];
		const int iLast = m_iColumns - 1;
		pSpeeds[ 0 ] = ( pSpeeds[ 0 ] + s_fPull * ( pRow[ 1 ] + pAbove[ 0 ] + pBelow[ 0 ] - 3.0f * pRow[ 0 ] ) ) * fKeep;
		for ( int iX = 1; iX < iLast; ++iX )
		{
			pSpeeds[ iX ] = ( pSpeeds[ iX ] + s_fPull * ( pRow[ iX - 1 ] + pRow[ iX + 1 ] + pAbove[ iX ] + pBelow[ iX ] - 4.0f * pRow[ iX ] ) ) * fKeep;
		}
		pSpeeds[ iLast ] = ( pSpeeds[ iLast ] + s_fPull * ( pRow[ iLast - 1 ] + pAbove[ iLast ] + pBelow[ iLast ] - 3.0f * pRow[ iLast ] ) ) * fKeep;
	}
	const size_t uiCount = m_Heights.size();
	float* pHeights = m_Heights.data();
	const float* pSpeeds = m_Speeds.data();
	const float fStay = 1.0f - s_fSettle * s_fStepTime;
	for ( size_t i = 0; i < uiCount; ++i )
	{
		pHeights[ i ] = (std::min)( (std::max)( pHeights[ i ] * fStay + pSpeeds[ i ], -s_fHighest ), s_fHighest );
	}
}

void SEWater::Splash( const SESplashDesc* _pDesc )
{
	// narrower than this the grid shows
	const float fRadius = (std::max)( 2.0f, _pDesc->m_fRadius / m_fCell );
	const float fX = _pDesc->m_vCenter.x / m_fCell - 0.5f;
	const float fY = _pDesc->m_vCenter.y / m_fCell - 0.5f;
	const float fReach = 2.6f * fRadius;
	const int iLeft = (std::max)( 0, static_cast<int>( std::ceil( fX - fReach ) ) );
	const int iTop = (std::max)( 0, static_cast<int>( std::ceil( fY - fReach ) ) );
	const int iRight = (std::min)( m_iColumns - 1, static_cast<int>( std::floor( fX + fReach ) ) );
	const int iBottom = (std::min)( m_iRows - 1, static_cast<int>( std::floor( fY + fReach ) ) );
	const float fInvSquare = 1.0f / ( fRadius * fRadius );
	const float fPush = _pDesc->m_fPush * s_fStepTime;
	for ( int iY = iTop; iY <= iBottom; ++iY )
	{
		for ( int iX = iLeft; iX <= iRight; ++iX )
		{
			const float fOff = ( ( iX - fX ) * ( iX - fX ) + ( iY - fY ) * ( iY - fY ) ) * fInvSquare;
			m_Speeds[ static_cast<size_t>( iY ) * m_iColumns + iX ] -= fPush * ( 1.0f - fOff ) * std::exp( -fOff );
		}
	}
}

float SEWater::GetHeight( const SEVec2* _pAt ) const
{
	const float fX = std::clamp( _pAt->x / m_fCell - 0.5f, 0.0f, m_iColumns - 1.001f );
	const float fY = std::clamp( _pAt->y / m_fCell - 0.5f, 0.0f, m_iRows - 1.001f );
	const int iX = static_cast<int>( fX );
	const int iY = static_cast<int>( fY );
	const float* pRow = &m_Heights[ static_cast<size_t>( iY ) * m_iColumns + iX ];
	const float fUpper = pRow[ 0 ] + ( pRow[ 1 ] - pRow[ 0 ] ) * ( fX - iX );
	const float fLower = pRow[ m_iColumns ] + ( pRow[ m_iColumns + 1 ] - pRow[ m_iColumns ] ) * ( fX - iX );
	return fUpper + ( fLower - fUpper ) * ( fY - iY );
}

SEVec2 SEWater::GetSlope( const SEVec2* _pAt ) const
{
	// wide, because what floats does not feel the smallest ripples
	const float fReach = 4.0f * m_fCell;
	const SEVec2 vLeft = { _pAt->x - fReach, _pAt->y };
	const SEVec2 vRight = { _pAt->x + fReach, _pAt->y };
	const SEVec2 vUp = { _pAt->x, _pAt->y - fReach };
	const SEVec2 vDown = { _pAt->x, _pAt->y + fReach };
	const float fShare = 0.5f * m_fDpiScale / fReach;
	return { ( GetHeight( &vRight ) - GetHeight( &vLeft ) ) * fShare, ( GetHeight( &vDown ) - GetHeight( &vUp ) ) * fShare };
}
