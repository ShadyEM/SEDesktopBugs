// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SEBodySprite.h>

void SEBodySprite::Build( const SEBuildBodySpriteDesc* _pDesc )
{
	m_fBack = _pDesc->m_fBack;
	m_fHalfWidth = _pDesc->m_fHalfWidth;
	m_fTexelsPerUnit = _pDesc->m_fTexelsPerUnit;
	m_fFront = _pDesc->m_fFront;
	m_iWidth = static_cast<int>( ( _pDesc->m_fFront - m_fBack ) * m_fTexelsPerUnit ) + 2;
	m_iHeight = static_cast<int>( 2.0f * m_fHalfWidth * m_fTexelsPerUnit ) + 2;
	m_Texels.assign( static_cast<size_t>( m_iWidth ) * m_iHeight, SEBodyTexel() );

	// two by two points for each texel, with a border for the slopes
	const int iFineWidth = m_iWidth * 2 + 2;
	const int iFineHeight = m_iHeight * 2 + 2;
	const float fStep = 0.5f / m_fTexelsPerUnit;
	std::vector<SEBodyPoint> Points( static_cast<size_t>( iFineWidth ) * iFineHeight );
	for ( int iY = 0; iY < iFineHeight; ++iY )
	{
		for ( int iX = 0; iX < iFineWidth; ++iX )
		{
			Points[ static_cast<size_t>( iY ) * iFineWidth + iX ] =
				_pDesc->m_pSurface( _pDesc->m_pUser, m_fBack + ( iX - 0.5f ) * fStep, -m_fHalfWidth + ( iY - 0.5f ) * fStep );
		}
	}

	for ( int iY = 1; iY < iFineHeight - 1; ++iY )
	{
		for ( int iX = 1; iX < iFineWidth - 1; ++iX )
		{
			const SEBodyPoint* pPoint = &Points[ static_cast<size_t>( iY ) * iFineWidth + iX ];
			if ( pPoint->m_Color.a <= 0.0f )
			{
				continue;
			}
			const float fSlopeX = ( pPoint[ 1 ].m_fHeight - pPoint[ -1 ].m_fHeight ) / ( 2.0f * fStep );
			const float fSlopeY = ( pPoint[ iFineWidth ].m_fHeight - pPoint[ -iFineWidth ].m_fHeight ) / ( 2.0f * fStep );
			const float fWeight = 0.25f * pPoint->m_Color.a;
			const float fNormal = fWeight / std::sqrt( fSlopeX * fSlopeX + fSlopeY * fSlopeY + 1.0f );
			SEBodyTexel* pTexel = &m_Texels[ static_cast<size_t>( ( iY - 1 ) / 2 ) * m_iWidth + ( iX - 1 ) / 2 ];
			pTexel->m_fR += pPoint->m_Color.r * fWeight;
			pTexel->m_fG += pPoint->m_Color.g * fWeight;
			pTexel->m_fB += pPoint->m_Color.b * fWeight;
			pTexel->m_fA += fWeight;
			pTexel->m_fNormalX -= fSlopeX * fNormal;
			pTexel->m_fNormalY -= fSlopeY * fNormal;
			pTexel->m_fNormalZ += fNormal;
			pTexel->m_fGloss += pPoint->m_fGloss * fWeight;
		}
	}
}

void SEBodySprite::GetBox( const SEVec2* _pForward, SEVec2* _pMiddle, SEVec2* _pHalf ) const
{
	const float fMiddle = 0.5f * ( m_fBack + m_fFront );
	const float fHalfLength = 0.5f * ( m_fFront - m_fBack );
	_pMiddle->x = _pForward->x * fMiddle;
	_pMiddle->y = _pForward->y * fMiddle;
	_pHalf->x = std::fabs( _pForward->x ) * fHalfLength + std::fabs( _pForward->y ) * m_fHalfWidth;
	_pHalf->y = std::fabs( _pForward->y ) * fHalfLength + std::fabs( _pForward->x ) * m_fHalfWidth;
}

bool SEBodySprite::Sample( float _fX, float _fY, SEBodyTexel* _pTexel ) const
{
	const float fU = ( _fX - m_fBack ) * m_fTexelsPerUnit - 0.5f;
	const float fV = ( _fY + m_fHalfWidth ) * m_fTexelsPerUnit - 0.5f;
	if ( fU < 0.0f || fV < 0.0f || fU >= m_iWidth - 1 || fV >= m_iHeight - 1 )
	{
		return false;
	}
	const int iU = static_cast<int>( fU );
	const int iV = static_cast<int>( fV );
	const float fRight = fU - iU;
	const float fDown = fV - iV;
	const SEBodyTexel* pTexel = &m_Texels[ static_cast<size_t>( iV ) * m_iWidth + iU ];
	const SEBodyTexel* pCorners[ 4 ] = { pTexel, pTexel + 1, pTexel + m_iWidth, pTexel + m_iWidth + 1 };
	const float fWeights[ 4 ] = { ( 1.0f - fRight ) * ( 1.0f - fDown ), fRight * ( 1.0f - fDown ), ( 1.0f - fRight ) * fDown, fRight * fDown };

	*_pTexel = SEBodyTexel();
	for ( int i = 0; i < 4; ++i )
	{
		_pTexel->m_fR += pCorners[ i ]->m_fR * fWeights[ i ];
		_pTexel->m_fG += pCorners[ i ]->m_fG * fWeights[ i ];
		_pTexel->m_fB += pCorners[ i ]->m_fB * fWeights[ i ];
		_pTexel->m_fA += pCorners[ i ]->m_fA * fWeights[ i ];
		_pTexel->m_fNormalX += pCorners[ i ]->m_fNormalX * fWeights[ i ];
		_pTexel->m_fNormalY += pCorners[ i ]->m_fNormalY * fWeights[ i ];
		_pTexel->m_fNormalZ += pCorners[ i ]->m_fNormalZ * fWeights[ i ];
		_pTexel->m_fGloss += pCorners[ i ]->m_fGloss * fWeights[ i ];
	}
	return _pTexel->m_fA > 0.004f;
}
