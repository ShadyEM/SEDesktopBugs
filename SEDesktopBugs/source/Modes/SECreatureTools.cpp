// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SEDesktopPixels.h>
#include <Modes/SECreatureTools.h>
#include <Sound/SESounds.h>

float SECreatureTools::WrapAngle( float _fAngle )
{
	return std::remainder( _fAngle, 2.0f * s_fPi );
}

float SECreatureTools::Mix( float _fFrom, float _fTo, float _fAmount )
{
	return _fFrom + ( _fTo - _fFrom ) * _fAmount;
}

float SECreatureTools::SmoothStep( float _fFrom, float _fTo, float _fValue )
{
	const float fT = std::clamp( ( _fValue - _fFrom ) / ( _fTo - _fFrom ), 0.0f, 1.0f );
	return fT * fT * ( 3.0f - 2.0f * fT );
}

float SECreatureTools::GetNoise( float _fX, float _fY )
{
	const float fCellX = std::floor( _fX );
	const float fCellY = std::floor( _fY );
	float fCorners[ 4 ] = {};
	for ( int i = 0; i < 4; ++i )
	{
		uint32 uiHash = static_cast<uint32>( static_cast<int>( fCellX ) + i % 2 ) * 374761393u + static_cast<uint32>( static_cast<int>( fCellY ) + i / 2 ) * 668265263u;
		uiHash = ( uiHash ^ ( uiHash >> 13 ) ) * 1274126177u;
		fCorners[ i ] = static_cast<float>( ( uiHash ^ ( uiHash >> 16 ) ) & 0xFFFF ) / 65535.0f;
	}
	const float fX = SmoothStep( 0.0f, 1.0f, _fX - fCellX );
	const float fY = SmoothStep( 0.0f, 1.0f, _fY - fCellY );
	return Mix( Mix( fCorners[ 0 ], fCorners[ 1 ], fX ), Mix( fCorners[ 2 ], fCorners[ 3 ], fX ), fY );
}

SEColor SECreatureTools::MixColors( const SEColor* _pFrom, const SEColor* _pTo, float _fAmount )
{
	return { Mix( _pFrom->r, _pTo->r, _fAmount ), Mix( _pFrom->g, _pTo->g, _fAmount ), Mix( _pFrom->b, _pTo->b, _fAmount ), 1.0f };
}

SEColor SECreatureTools::GetHueColor( float _fHue )
{
	const float fRed = std::fabs( std::fmod( _fHue, 1.0f ) * 6.0f - 3.0f ) - 1.0f;
	const float fGreen = std::fabs( std::fmod( _fHue + 2.0f / 3.0f, 1.0f ) * 6.0f - 3.0f ) - 1.0f;
	const float fBlue = std::fabs( std::fmod( _fHue + 1.0f / 3.0f, 1.0f ) * 6.0f - 3.0f ) - 1.0f;
	return { std::clamp( fRed, 0.0f, 1.0f ), std::clamp( fGreen, 0.0f, 1.0f ), std::clamp( fBlue, 0.0f, 1.0f ), 1.0f };
}

SEColor SECreatureTools::GetCustomColor( const SECreatureSettings* _pSettings )
{
	const int iColor = _pSettings->m_iCustomColor;
	return { ( ( iColor >> 16 ) & 0xFF ) / 255.0f, ( ( iColor >> 8 ) & 0xFF ) / 255.0f, ( iColor & 0xFF ) / 255.0f, 1.0f };
}

float SECreatureTools::GetLuminance( const SEColor* _pColor )
{
	return _pColor->r * 0.2126f + _pColor->g * 0.7152f + _pColor->b * 0.0722f;
}

SEColor SECreatureTools::GetColorBehind( const SEModeContext* _pContext, const SEVec2* _pPosition, float _fReach )
{
	if ( _pContext->m_pCapture == nullptr || !_pContext->m_pCapture->IsReady() )
	{
		return { 0.75f, 0.73f, 0.70f, 1.0f };
	}
	uint32 uiR = 0;
	uint32 uiG = 0;
	uint32 uiB = 0;
	for ( int iY = -2; iY <= 2; ++iY )
	{
		for ( int iX = -2; iX <= 2; ++iX )
		{
			const float fX = _pPosition->x + iX * _fReach * 0.5f;
			const float fY = _pPosition->y + iY * _fReach * 0.5f;
			const uint32 uiPixel = _pContext->m_pCapture->GetPixel( static_cast<int>( fX ), static_cast<int>( fY ) );
			uiR += ( uiPixel >> 16 ) & 0xFF;
			uiG += ( uiPixel >> 8 ) & 0xFF;
			uiB += uiPixel & 0xFF;
		}
	}
	return { uiR / 6375.0f, uiG / 6375.0f, uiB / 6375.0f, 1.0f };
}

int SECreatureTools::PickType( int _iTypes, int _iIndex )
{
	int iCount = 0;
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		iCount += ( _iTypes >> i ) & 1;
	}
	int iSkip = iCount > 0 ? _iIndex % iCount : 0;
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes && iCount > 0; ++i )
	{
		if ( ( ( _iTypes >> i ) & 1 ) != 0 && iSkip-- == 0 )
		{
			return i;
		}
	}
	return 0;
}

void SECreatureTools::PlayAt( const SEModeContext* _pContext, const SEPlayAtDesc* _pDesc )
{
	if ( _pContext->m_pSounds != nullptr )
	{
		SEPlaySoundDesc Sound;
		Sound.m_iSound = _pDesc->m_iSound;
		Sound.m_fVolume = _pDesc->m_fVolume;
		Sound.m_fPitch = _pDesc->m_fPitch;
		Sound.m_fPan = 2.0f * _pDesc->m_vPosition.x / _pContext->m_fWidth - 1.0f;
		_pContext->m_pSounds->Play( &Sound );
	}
}
