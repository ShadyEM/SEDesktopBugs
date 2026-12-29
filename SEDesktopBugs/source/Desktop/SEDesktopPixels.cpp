// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <Desktop/SEDesktopPixels.h>

uint32 SEDesktopPixels::GetPixel( int _iX, int _iY ) const
{
	const int iX = std::clamp( _iX, 0, m_iWidth - 1 );
	const int iY = std::clamp( _iY, 0, m_iHeight - 1 );
	return m_Pixels[ static_cast<size_t>( iY ) * m_iWidth + iX ] | 0xFF000000u;
}

float SEDesktopPixels::GetLuminance( int _iX, int _iY ) const
{
	const uint32 uiPixel = GetPixel( _iX, _iY );
	return ( ( ( uiPixel >> 16 ) & 0xFF ) * 0.2126f + ( ( uiPixel >> 8 ) & 0xFF ) * 0.7152f + ( uiPixel & 0xFF ) * 0.0722f ) / 255.0f;
}

void SEDesktopPixels::CopyPatch( const SECopyPatchDesc* _pDesc ) const
{
	const int iHalf = _pDesc->m_iSize / 2;
	for ( int iY = 0; iY < _pDesc->m_iSize; ++iY )
	{
		for ( int iX = 0; iX < _pDesc->m_iSize; ++iX )
		{
			_pDesc->m_pPixels[ iY * _pDesc->m_iSize + iX ] = GetPixel( _pDesc->m_iX + iX - iHalf, _pDesc->m_iY + iY - iHalf );
		}
	}
}
