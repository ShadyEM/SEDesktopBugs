// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SECanvas.h>
#include <Desktop/SEFilm.h>
#include <Modes/SECreatureTools.h>

namespace SEFilmTools
{
	static constexpr int s_iTile = SECanvas::s_iTileSize;

	static RECT GetBounds( const SEFilmStrokeDesc* _pDesc, const SIZE* _pSize )
	{
		const float fReach = (std::max)( _pDesc->m_fStartRadius, _pDesc->m_fEndRadius ) + 1.0f;
		const float fWidth = static_cast<float>( _pSize->cx );
		const float fHeight = static_cast<float>( _pSize->cy );
		RECT Bounds = {};
		Bounds.left = static_cast<int>( std::clamp( (std::min)( _pDesc->m_vStart.x, _pDesc->m_vEnd.x ) - fReach, 0.0f, fWidth ) );
		Bounds.top = static_cast<int>( std::clamp( (std::min)( _pDesc->m_vStart.y, _pDesc->m_vEnd.y ) - fReach, 0.0f, fHeight ) );
		Bounds.right = static_cast<int>( std::clamp( (std::max)( _pDesc->m_vStart.x, _pDesc->m_vEnd.x ) + fReach + 1.0f, 0.0f, fWidth ) );
		Bounds.bottom = static_cast<int>( std::clamp( (std::max)( _pDesc->m_vStart.y, _pDesc->m_vEnd.y ) + fReach + 1.0f, 0.0f, fHeight ) );
		return Bounds;
	}

	/// 0 in the middle of a stroke, 1 at its edge
	static float GetEdge( const SEFilmStrokeDesc* _pDesc, float _fX, float _fY )
	{
		const float fAxisX = _pDesc->m_vEnd.x - _pDesc->m_vStart.x;
		const float fAxisY = _pDesc->m_vEnd.y - _pDesc->m_vStart.y;
		const float fX = _fX - _pDesc->m_vStart.x;
		const float fY = _fY - _pDesc->m_vStart.y;
		const float fT = std::clamp( ( fX * fAxisX + fY * fAxisY ) / (std::max)( 0.0001f, fAxisX * fAxisX + fAxisY * fAxisY ), 0.0f, 1.0f );
		const float fRadius = _pDesc->m_fStartRadius + ( _pDesc->m_fEndRadius - _pDesc->m_fStartRadius ) * fT;
		const float fOffX = fX - fAxisX * fT;
		const float fOffY = fY - fAxisY * fT;
		return std::sqrt( fOffX * fOffX + fOffY * fOffY ) / (std::max)( 0.1f, fRadius );
	}
}

using namespace SEFilmTools;

void SEFilm::Resize( int _iWidth, int _iHeight )
{
	m_iWidth = _iWidth;
	m_iHeight = _iHeight;
	m_iTilesX = ( _iWidth + s_iTile - 1 ) / s_iTile;
	const size_t uiTiles = static_cast<size_t>( m_iTilesX ) * ( ( _iHeight + s_iTile - 1 ) / s_iTile );
	m_Heights.assign( static_cast<size_t>( _iWidth ) * _iHeight, 0.0f );
	m_Freshness.assign( static_cast<size_t>( _iWidth ) * _iHeight, 0.0f );
	m_Changed.assign( uiTiles, RECT() );
	m_Wet.assign( uiTiles, 0 );
	const RECT Screen = { 0, 0, _iWidth, _iHeight };
	Touch( &Screen );
}

void SEFilm::Touch( const RECT* _pRect )
{
	// a pixel further, because the slope there depends on its neighbour
	const RECT Wide = { _pRect->left - 1, _pRect->top - 1, _pRect->right + 1, _pRect->bottom + 1 };
	const RECT Screen = { 0, 0, m_iWidth, m_iHeight };
	RECT Area = {};
	if ( !IntersectRect( &Area, &Wide, &Screen ) )
	{
		return;
	}
	for ( int iY = Area.top / s_iTile; iY <= ( Area.bottom - 1 ) / s_iTile; ++iY )
	{
		for ( int iX = Area.left / s_iTile; iX <= ( Area.right - 1 ) / s_iTile; ++iX )
		{
			const RECT Tile = { iX * s_iTile, iY * s_iTile, ( iX + 1 ) * s_iTile, ( iY + 1 ) * s_iTile };
			RECT Part = {};
			IntersectRect( &Part, &Area, &Tile );
			RECT* pChanged = &m_Changed[ static_cast<size_t>( iY ) * m_iTilesX + iX ];
			UnionRect( pChanged, pChanged, &Part );
		}
	}
}

void SEFilm::ForgetChanges()
{
	std::fill( m_Changed.begin(), m_Changed.end(), RECT() );
}

void SEFilm::AddStroke( const SEFilmStrokeDesc* _pDesc )
{
	const SIZE Size = { m_iWidth, m_iHeight };
	const RECT Bounds = GetBounds( _pDesc, &Size );
	const float fLargest = (std::max)( _pDesc->m_fStartRadius, _pDesc->m_fEndRadius );
	const float fGrain = 3.2f / (std::max)( 6.0f, fLargest );
	for ( int iY = Bounds.top; iY < Bounds.bottom; ++iY )
	{
		for ( int iX = Bounds.left; iX < Bounds.right; ++iX )
		{
			float fEdge = GetEdge( _pDesc, iX + 0.5f, iY + 0.5f );
			if ( fEdge >= 1.0f )
			{
				continue;
			}
			if ( _pDesc->m_fRagged > 0.0f )
			{
				fEdge += _pDesc->m_fRagged * 0.55f * SECreatureTools::GetNoise( iX * fGrain, iY * fGrain );
				if ( fEdge >= 1.0f )
				{
					continue;
				}
			}
			float fHeight = _pDesc->m_fHeight * std::sqrt( 1.0f - fEdge * fEdge );
			if ( _pDesc->m_fPatchy > 0.0f )
			{
				const float fCover = 0.6f * SECreatureTools::GetNoise( iX * 0.13f, iY * 0.13f ) + 0.4f * SECreatureTools::GetNoise( iX * 0.55f, iY * 0.4f );
				fHeight *= SECreatureTools::SmoothStep( 0.62f * _pDesc->m_fPatchy, 0.62f * _pDesc->m_fPatchy + 0.18f, fCover );
			}
			const size_t uiPixel = static_cast<size_t>( iY ) * m_iWidth + iX;
			if ( fHeight > 0.05f )
			{
				m_Heights[ uiPixel ] = (std::max)( m_Heights[ uiPixel ], fHeight );
				m_Freshness[ uiPixel ] = 1.0f;
				m_Wet[ static_cast<size_t>( iY / s_iTile ) * m_iTilesX + iX / s_iTile ] = 1;
			}
		}
	}
	Touch( &Bounds );
}

void SEFilm::Wipe( const SEFilmStrokeDesc* _pDesc )
{
	const SIZE Size = { m_iWidth, m_iHeight };
	const RECT Bounds = GetBounds( _pDesc, &Size );
	bool bChanged = false;
	for ( int iY = Bounds.top; iY < Bounds.bottom; ++iY )
	{
		float* pRow = &m_Heights[ static_cast<size_t>( iY ) * m_iWidth ];
		for ( int iX = Bounds.left; iX < Bounds.right; ++iX )
		{
			if ( pRow[ iX ] > 0.0f && GetEdge( _pDesc, iX + 0.5f, iY + 0.5f ) < 1.0f )
			{
				pRow[ iX ] = 0.0f;
				bChanged = true;
			}
		}
	}
	if ( bChanged )
	{
		Touch( &Bounds );
	}
}

void SEFilm::Clear( const RECT* _pRect )
{
	const RECT Screen = { 0, 0, m_iWidth, m_iHeight };
	RECT Inside = {};
	IntersectRect( &Inside, _pRect, &Screen );
	for ( int iY = Inside.top; iY < Inside.bottom; ++iY )
	{
		float* pRow = &m_Heights[ static_cast<size_t>( iY ) * m_iWidth ];
		std::fill( pRow + Inside.left, pRow + Inside.right, 0.0f );
	}
	Touch( &Inside );
}

void SEFilm::Move( const RECT* _pFrom, int _iX, int _iY )
{
	// only what is on the screen before and after
	const RECT Screen = { 0, 0, m_iWidth, m_iHeight };
	RECT From = {};
	IntersectRect( &From, _pFrom, &Screen );
	const int iWidth = From.right - From.left;
	const int iHeight = From.bottom - From.top;
	if ( iWidth <= 0 || iHeight <= 0 )
	{
		return;
	}
	std::vector<float> Heights( static_cast<size_t>( iWidth ) * iHeight );
	std::vector<float> Freshness( Heights.size() );
	for ( int iY = 0; iY < iHeight; ++iY )
	{
		const size_t uiRow = static_cast<size_t>( From.top + iY ) * m_iWidth + From.left;
		std::copy_n( &m_Heights[ uiRow ], iWidth, &Heights[ static_cast<size_t>( iY ) * iWidth ] );
		std::copy_n( &m_Freshness[ uiRow ], iWidth, &Freshness[ static_cast<size_t>( iY ) * iWidth ] );
	}
	Clear( &From );
	for ( int iY = 0; iY < iHeight; ++iY )
	{
		const int iToY = From.top + iY + _iY;
		if ( iToY < 0 || iToY >= m_iHeight )
		{
			continue;
		}
		for ( int iX = 0; iX < iWidth; ++iX )
		{
			const int iToX = From.left + iX + _iX;
			const float fHeight = Heights[ static_cast<size_t>( iY ) * iWidth + iX ];
			if ( iToX >= 0 && iToX < m_iWidth )
			{
				const size_t uiTo = static_cast<size_t>( iToY ) * m_iWidth + iToX;
				m_Heights[ uiTo ] = fHeight;
				m_Freshness[ uiTo ] = Freshness[ static_cast<size_t>( iY ) * iWidth + iX ];
				m_Wet[ static_cast<size_t>( iToY / s_iTile ) * m_iTilesX + iToX / s_iTile ] |= fHeight > 0.0f ? 1 : 0;
			}
		}
	}
	OffsetRect( &From, _iX, _iY );
	Touch( &From );
}

void SEFilm::AgeTile( int _iTile, const SEFilmAgeDesc* _pDesc )
{
	const int iLeft = _iTile % m_iTilesX * s_iTile;
	const int iTop = _iTile / m_iTilesX * s_iTile;
	const int iRight = (std::min)( iLeft + s_iTile, m_iWidth );
	const int iBottom = (std::min)( iTop + s_iTile, m_iHeight );
	const float fDried = _pDesc->m_fTime / _pDesc->m_fDryTime;
	bool bWet = false;
	for ( int iY = iTop; iY < iBottom; ++iY )
	{
		for ( int iX = iLeft; iX < iRight; ++iX )
		{
			const size_t uiPixel = static_cast<size_t>( iY ) * m_iWidth + iX;
			float* pHeight = &m_Heights[ uiPixel ];
			if ( *pHeight <= 0.0f )
			{
				continue;
			}
			// thin parts dry first
			float* pFreshness = &m_Freshness[ uiPixel ];
			*pFreshness = (std::max)( 0.0f, *pFreshness - fDried / ( 0.4f + 0.25f * *pHeight ) );
			*pHeight -= _pDesc->m_fTime * ( *pFreshness > 0.0f ? _pDesc->m_fEvaporation : _pDesc->m_fFlaking );
			*pHeight = *pHeight < 0.05f ? 0.0f : *pHeight;
			bWet = bWet || *pHeight > 0.0f;
		}
	}
	m_Wet[ _iTile ] = bWet ? 1 : 0;
	const RECT Tile = { iLeft, iTop, iRight, iBottom };
	Touch( &Tile );
}
