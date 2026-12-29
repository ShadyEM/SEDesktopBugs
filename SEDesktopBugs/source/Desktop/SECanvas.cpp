// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SEBodySprite.h>
#include <Desktop/SECanvas.h>
#include <Desktop/SEShading.h>

void SECanvas::Resize( int _iWidth, int _iHeight )
{
	m_iWidth = _iWidth;
	m_iHeight = _iHeight;
	m_iTilesX = ( _iWidth + s_iTileSize - 1 ) / s_iTileSize;
	m_iTilesY = ( _iHeight + s_iTileSize - 1 ) / s_iTileSize;
	m_Pixels.assign( static_cast<size_t>( _iWidth ) * _iHeight, 0u );
	// a new overlay texture holds garbage, so the first frame uploads every tile
	m_Tiles.assign( static_cast<size_t>( m_iTilesX ) * m_iTilesY, s_uiDrawn );
}

RECT SECanvas::GetTile( int _iTileX, int _iTileY ) const
{
	RECT Tile = {};
	Tile.left = _iTileX * s_iTileSize;
	Tile.top = _iTileY * s_iTileSize;
	Tile.right = (std::min)( ( _iTileX + 1 ) * s_iTileSize, m_iWidth );
	Tile.bottom = (std::min)( ( _iTileY + 1 ) * s_iTileSize, m_iHeight );
	return Tile;
}

void SECanvas::BeginFrame()
{
	for ( int iTileY = 0; iTileY < m_iTilesY; ++iTileY )
	{
		for ( int iTileX = 0; iTileX < m_iTilesX; ++iTileX )
		{
			byte* pTile = &m_Tiles[ static_cast<size_t>( iTileY ) * m_iTilesX + iTileX ];
			if ( ( *pTile & s_uiDrawn ) == 0 )
			{
				*pTile &= s_uiKept;
				continue;
			}
			*pTile = s_uiErased;
			const RECT Tile = GetTile( iTileX, iTileY );
			for ( int iY = Tile.top; iY < Tile.bottom; ++iY )
			{
				uint32* pRow = &m_Pixels[ static_cast<size_t>( iY ) * m_iWidth ];
				std::fill( pRow + Tile.left, pRow + Tile.right, 0u );
			}
		}
	}
}

void SECanvas::KeepFrame()
{
	for ( byte& uiTile : m_Tiles )
	{
		uiTile = uiTile != 0 ? s_uiKept : 0;
	}
}

void SECanvas::ShowLayers( const std::vector<const SECanvas*>* _pLayers )
{
	const bool bOthers = m_Layers != *_pLayers;
	m_Layers = *_pLayers;
	for ( int iTileY = 0; iTileY < m_iTilesY; ++iTileY )
	{
		for ( int iTileX = 0; iTileX < m_iTilesX; ++iTileX )
		{
			const size_t uiTile = static_cast<size_t>( iTileY ) * m_iTilesX + iTileX;
			byte uiLayers = 0;
			for ( const SECanvas* pLayer : m_Layers )
			{
				uiLayers |= pLayer->m_Tiles[ uiTile ];
			}
			const bool bKept = ( m_Tiles[ uiTile ] & s_uiKept ) != 0;
			const bool bChanged = bOthers || ( uiLayers & s_uiDrawn ) != 0;
			if ( ( uiLayers == 0 && !bKept ) || ( bKept && !bChanged ) )
			{
				continue;
			}
			m_Tiles[ uiTile ] = uiLayers != 0 ? s_uiKept | s_uiErased : s_uiErased;
			const RECT Tile = GetTile( iTileX, iTileY );
			ShowTile( &Tile );
		}
	}
}

void SECanvas::ShowTile( const RECT* _pTile )
{
	for ( int iY = _pTile->top; iY < _pTile->bottom; ++iY )
	{
		const size_t uiRow = static_cast<size_t>( iY ) * m_iWidth;
		uint32* pTo = &m_Pixels[ uiRow ];
		std::fill( pTo + _pTile->left, pTo + _pTile->right, 0u );
		for ( const SECanvas* pLayer : m_Layers )
		{
			const uint32* pFrom = &pLayer->m_Pixels[ uiRow ];
			for ( int iX = _pTile->left; iX < _pTile->right; ++iX )
			{
				const uint32 uiAlpha = pFrom[ iX ] >> 24;
				if ( uiAlpha == 255 || pTo[ iX ] == 0 )
				{
					pTo[ iX ] = uiAlpha != 0 ? pFrom[ iX ] : pTo[ iX ];
				}
				else if ( uiAlpha != 0 )
				{
					// two channels at a time
					const uint32 uiKeep = 256 - uiAlpha;
					const uint32 uiOdd = ( ( pTo[ iX ] >> 8 ) & 0x00FF00FFu ) * uiKeep & 0xFF00FF00u;
					const uint32 uiEven = ( ( pTo[ iX ] & 0x00FF00FFu ) * uiKeep >> 8 ) & 0x00FF00FFu;
					pTo[ iX ] = pFrom[ iX ] + ( uiOdd | uiEven );
				}
			}
		}
	}
}

uint32* SECanvas::ChangeTile( int _iTileX, int _iTileY )
{
	m_Tiles[ static_cast<size_t>( _iTileY ) * m_iTilesX + _iTileX ] |= s_uiDrawn;
	return m_Pixels.data();
}

void SECanvas::Fade( float _fKeep )
{
	const uint32 uiKeep = static_cast<uint32>( std::clamp( _fKeep, 0.0f, 1.0f ) * 256.0f );
	for ( uint32& uiPixel : m_Pixels )
	{
		// two channels at a time
		const uint32 uiOdd = ( ( uiPixel >> 8 ) & 0x00FF00FFu ) * uiKeep & 0xFF00FF00u;
		const uint32 uiEven = ( ( uiPixel & 0x00FF00FFu ) * uiKeep >> 8 ) & 0x00FF00FFu;
		uiPixel = uiOdd | uiEven;
	}
	for ( byte& uiTile : m_Tiles )
	{
		uiTile |= uiTile != 0 ? s_uiDrawn : 0;
	}
}

void SECanvas::CollectDirtyRects( std::vector<RECT>* _pRects ) const
{
	static constexpr byte s_uiChanged = s_uiDrawn | s_uiErased;
	_pRects->clear();
	for ( int iTileY = 0; iTileY < m_iTilesY; ++iTileY )
	{
		int iTileX = 0;
		while ( iTileX < m_iTilesX )
		{
			const byte* pRow = &m_Tiles[ static_cast<size_t>( iTileY ) * m_iTilesX ];
			if ( ( pRow[ iTileX ] & s_uiChanged ) == 0 )
			{
				++iTileX;
				continue;
			}
			const int iFirst = iTileX;
			while ( iTileX < m_iTilesX && ( pRow[ iTileX ] & s_uiChanged ) != 0 )
			{
				++iTileX;
			}
			RECT Rect = {};
			Rect.left = iFirst * s_iTileSize;
			Rect.top = iTileY * s_iTileSize;
			Rect.right = (std::min)( iTileX * s_iTileSize, m_iWidth );
			Rect.bottom = (std::min)( ( iTileY + 1 ) * s_iTileSize, m_iHeight );
			_pRects->push_back( Rect );
		}
	}
}

void SECanvas::BlendPixel( int _iX, int _iY, const SEColor* _pColor, float _fCoverage )
{
	const float fAlpha = _pColor->a * _fCoverage;
	if ( _iX < 0 || _iY < 0 || _iX >= m_iWidth || _iY >= m_iHeight || fAlpha <= 0.0f )
	{
		return;
	}
	if ( _iX >= m_Hidden.left && _iX < m_Hidden.right && _iY >= m_Hidden.top && _iY < m_Hidden.bottom )
	{
		return;
	}

	uint32* pPixel = &m_Pixels[ static_cast<size_t>( _iY ) * m_iWidth + _iX ];
	const uint32 uiOld = *pPixel;
	const float fKeep = 1.0f - fAlpha;
	const float fSource = fAlpha * 255.0f;
	const uint32 uiB = static_cast<uint32>( _pColor->b * fSource + ( uiOld & 0xFF ) * fKeep + 0.5f );
	const uint32 uiG = static_cast<uint32>( _pColor->g * fSource + ( ( uiOld >> 8 ) & 0xFF ) * fKeep + 0.5f );
	const uint32 uiR = static_cast<uint32>( _pColor->r * fSource + ( ( uiOld >> 16 ) & 0xFF ) * fKeep + 0.5f );
	const uint32 uiA = static_cast<uint32>( fSource + ( uiOld >> 24 ) * fKeep + 0.5f );
	*pPixel = uiB | ( uiG << 8 ) | ( uiR << 16 ) | ( uiA << 24 );
	m_Tiles[ static_cast<size_t>( _iY / s_iTileSize ) * m_iTilesX + _iX / s_iTileSize ] |= s_uiDrawn;
}

void SECanvas::DrawCapsule( const SEDrawCapsuleDesc* _pDesc )
{
	const SEVec2 vA = _pDesc->m_vStart;
	const SEVec2 vB = _pDesc->m_vEnd;
	const float fReach = (std::max)( _pDesc->m_fStartRadius, _pDesc->m_fEndRadius ) + 0.5f + 0.5f * _pDesc->m_fSoftness;
	const int iLeft = (std::max)( 0, static_cast<int>( std::floor( (std::min)( vA.x, vB.x ) - fReach ) ) );
	const int iTop = (std::max)( 0, static_cast<int>( std::floor( (std::min)( vA.y, vB.y ) - fReach ) ) );
	const int iRight = (std::min)( m_iWidth - 1, static_cast<int>( std::ceil( (std::max)( vA.x, vB.x ) + fReach ) ) );
	const int iBottom = (std::min)( m_iHeight - 1, static_cast<int>( std::ceil( (std::max)( vA.y, vB.y ) + fReach ) ) );

	const float fAxisX = vB.x - vA.x;
	const float fAxisY = vB.y - vA.y;
	const float fHalfEdge = 0.5f * _pDesc->m_fSoftness;
	const float fInvLengthSq = 1.0f / (std::max)( fAxisX * fAxisX + fAxisY * fAxisY, 0.0001f );

	// how much of a row the endless line through both ends covers, and how that moves from row to row
	const bool bSlanted = std::fabs( fAxisY ) > 0.01f;
	const float fHalfSpan = bSlanted ? fReach * std::sqrt( fAxisX * fAxisX + fAxisY * fAxisY ) / std::fabs( fAxisY ) : 0.0f;
	const float fStepX = bSlanted ? fAxisX / fAxisY : 0.0f;

	for ( int iY = iTop; iY <= iBottom; ++iY )
	{
		const float fY = iY + 0.5f - vA.y;
		int iFirst = iLeft;
		int iLast = iRight;
		if ( bSlanted )
		{
			// clamped before the cast: a nearly level line leaves the range of int
			const float fMiddle = vA.x + fY * fStepX;
			iFirst = static_cast<int>( std::clamp( fMiddle - fHalfSpan - 1.0f, static_cast<float>( iLeft ), static_cast<float>( iRight + 1 ) ) );
			iLast = static_cast<int>( std::clamp( fMiddle + fHalfSpan + 1.0f, static_cast<float>( iLeft - 1 ), static_cast<float>( iRight ) ) );
		}
		for ( int iX = iFirst; iX <= iLast; ++iX )
		{
			const float fX = iX + 0.5f - vA.x;
			const float fT = std::clamp( ( fX * fAxisX + fY * fAxisY ) * fInvLengthSq, 0.0f, 1.0f );
			const float fOffX = fX - fAxisX * fT;
			const float fOffY = fY - fAxisY * fT;
			const float fRadius = _pDesc->m_fStartRadius + ( _pDesc->m_fEndRadius - _pDesc->m_fStartRadius ) * fT;
			const float fDistanceSq = fOffX * fOffX + fOffY * fOffY;
			// leave before the square root
			if ( fDistanceSq >= ( fRadius + fHalfEdge ) * ( fRadius + fHalfEdge ) )
			{
				continue;
			}
			const float fDistance = std::sqrt( fDistanceSq );
			const float fCoverage = std::clamp( ( fRadius - fDistance ) / _pDesc->m_fSoftness + 0.5f, 0.0f, 1.0f );
			if ( !_pDesc->m_bLit )
			{
				BlendPixel( iX, iY, &_pDesc->m_Color, fCoverage );
				continue;
			}
			const float fOut = 0.95f / (std::max)( fRadius, 0.5f );
			SEVec3 vNormal;
			vNormal.x = fOffX * fOut;
			vNormal.y = fOffY * fOut;
			vNormal.z = std::sqrt( (std::max)( 0.02f, 1.0f - vNormal.x * vNormal.x - vNormal.y * vNormal.y ) );
			const SEColor Lit = SEShading::Light( &_pDesc->m_Color, &vNormal, _pDesc->m_fGloss );
			BlendPixel( iX, iY, &Lit, fCoverage );
		}
	}
}

void SECanvas::DrawPatch( const SEDrawPatchDesc* _pDesc )
{
	const float fReach = _pDesc->m_fRadius + 1.0f;
	const int iLeft = (std::max)( 0, static_cast<int>( std::floor( _pDesc->m_vCenter.x - fReach ) ) );
	const int iTop = (std::max)( 0, static_cast<int>( std::floor( _pDesc->m_vCenter.y - fReach ) ) );
	const int iRight = (std::min)( m_iWidth - 1, static_cast<int>( std::ceil( _pDesc->m_vCenter.x + fReach ) ) );
	const int iBottom = (std::min)( m_iHeight - 1, static_cast<int>( std::ceil( _pDesc->m_vCenter.y + fReach ) ) );
	const float fCos = std::cos( _pDesc->m_fAngle );
	const float fSin = std::sin( _pDesc->m_fAngle );
	const float fHalf = _pDesc->m_iSize * 0.5f;

	for ( int iY = iTop; iY <= iBottom; ++iY )
	{
		for ( int iX = iLeft; iX <= iRight; ++iX )
		{
			const float fX = iX + 0.5f - _pDesc->m_vCenter.x;
			const float fY = iY + 0.5f - _pDesc->m_vCenter.y;
			const float fCoverage = std::clamp( _pDesc->m_fRadius - std::sqrt( fX * fX + fY * fY ) + 0.5f, 0.0f, 1.0f );
			if ( fCoverage <= 0.0f )
			{
				continue;
			}
			const int iU = std::clamp( static_cast<int>( fX * fCos + fY * fSin + fHalf ), 0, _pDesc->m_iSize - 1 );
			const int iV = std::clamp( static_cast<int>( fY * fCos - fX * fSin + fHalf ), 0, _pDesc->m_iSize - 1 );
			const uint32 uiPixel = _pDesc->m_pPixels[ iV * _pDesc->m_iSize + iU ];

			SEColor Color;
			Color.r = ( ( uiPixel >> 16 ) & 0xFF ) / 255.0f;
			Color.g = ( ( uiPixel >> 8 ) & 0xFF ) / 255.0f;
			Color.b = ( uiPixel & 0xFF ) / 255.0f;
			Color.a = _pDesc->m_fAlpha;
			BlendPixel( iX, iY, &Color, fCoverage );
		}
	}
}

void SECanvas::DrawBody( const SEDrawBodyDesc* _pDesc )
{
	SEVec2 vMiddle;
	SEVec2 vHalf;
	_pDesc->m_pSprite->GetBox( &_pDesc->m_vForward, &vMiddle, &vHalf );
	const float fMiddleX = _pDesc->m_vPosition.x + vMiddle.x * _pDesc->m_fScale;
	const float fMiddleY = _pDesc->m_vPosition.y + vMiddle.y * _pDesc->m_fScale;
	const float fHalfX = vHalf.x * _pDesc->m_fScale + 1.0f;
	const float fHalfY = vHalf.y * _pDesc->m_fScale + 1.0f;
	const int iLeft = (std::max)( 0, static_cast<int>( std::floor( fMiddleX - fHalfX ) ) );
	const int iTop = (std::max)( 0, static_cast<int>( std::floor( fMiddleY - fHalfY ) ) );
	const int iRight = (std::min)( m_iWidth - 1, static_cast<int>( std::ceil( fMiddleX + fHalfX ) ) );
	const int iBottom = (std::min)( m_iHeight - 1, static_cast<int>( std::ceil( fMiddleY + fHalfY ) ) );
	const SEVec2 vForward = _pDesc->m_vForward;
	const float fSide = _pDesc->m_bMirrored ? -1.0f : 1.0f;
	const float fInvScale = 1.0f / _pDesc->m_fScale;

	for ( int iY = iTop; iY <= iBottom; ++iY )
	{
		for ( int iX = iLeft; iX <= iRight; ++iX )
		{
			const float fX = ( iX + 0.5f - _pDesc->m_vPosition.x ) * fInvScale;
			const float fY = ( iY + 0.5f - _pDesc->m_vPosition.y ) * fInvScale;
			SEBodyTexel Texel;
			if ( !_pDesc->m_pSprite->Sample( fX * vForward.x + fY * vForward.y, ( fY * vForward.x - fX * vForward.y ) * fSide, &Texel ) )
			{
				continue;
			}
			Texel.m_fNormalY *= fSide;
			const float fInvAlpha = 1.0f / Texel.m_fA;
			const SEColor Albedo = { Texel.m_fR * fInvAlpha, Texel.m_fG * fInvAlpha, Texel.m_fB * fInvAlpha, 1.0f };
			const SEColor Tinted = _pDesc->m_Tint.Apply( &Albedo );
			const float fInvLength = 1.0f / std::sqrt( Texel.m_fNormalX * Texel.m_fNormalX + Texel.m_fNormalY * Texel.m_fNormalY + Texel.m_fNormalZ * Texel.m_fNormalZ + 0.000001f );
			SEVec3 vNormal;
			vNormal.x = ( Texel.m_fNormalX * vForward.x - Texel.m_fNormalY * vForward.y ) * fInvLength;
			vNormal.y = ( Texel.m_fNormalX * vForward.y + Texel.m_fNormalY * vForward.x ) * fInvLength;
			vNormal.z = Texel.m_fNormalZ * fInvLength;
			const SEColor Lit = SEShading::Light( &Tinted, &vNormal, Texel.m_fGloss * fInvAlpha );
			BlendPixel( iX, iY, &Lit, (std::min)( 1.0f, Texel.m_fA ) * _pDesc->m_fAlpha );
		}
	}
}

void SECanvas::SetHidden( const RECT* _pRect )
{
	m_Hidden = _pRect != nullptr ? *_pRect : RECT();
}

SEColor SETint::Apply( const SEColor* _pColor ) const
{
	// a middling brown keeps the full tint, darker and lighter markings stay darker and lighter
	const float fMarking = 0.35f + 2.2f * ( _pColor->r * 0.3f + _pColor->g * 0.55f + _pColor->b * 0.15f );
	const float fKeep = 1.0f - m_fAmount;
	const float fGain = 1.0f + 0.9f * m_fPaleness;
	const float fLift = 0.10f * m_fPaleness;
	SEColor Result;
	Result.r = (std::min)( 1.0f, ( _pColor->r * fKeep + m_Color.r * fMarking * m_fAmount ) * fGain + fLift );
	Result.g = (std::min)( 1.0f, ( _pColor->g * fKeep + m_Color.g * fMarking * m_fAmount ) * fGain + fLift );
	Result.b = (std::min)( 1.0f, ( _pColor->b * fKeep + m_Color.b * fMarking * m_fAmount ) * fGain + fLift );
	Result.a = _pColor->a;
	return Result;
}
