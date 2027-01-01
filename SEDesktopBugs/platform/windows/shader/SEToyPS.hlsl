// Copyright Split-E, LLC. All Rights Reserved.
#include "SEToy.hlsli"

/// as eSEToyMaterial in SEToyShapes.h
static const uint s_uiDuck = 0;
static const uint s_uiDuckHead = 1;
static const uint s_uiBeak = 2;
static const uint s_uiBall = 3;
static const uint s_uiRing = 4;
static const uint s_uiBuoy = 5;

static const float3 s_vWhite = float3( 0.95f, 0.95f, 0.93f );
static const float3 s_vRed = float3( 0.88f, 0.10f, 0.07f );
static const float3 s_vYellow = float3( 1.0f, 0.78f, 0.06f );
static const float s_fPi = 3.14159265f;

/// one lamp for everything on the desktop, as in SEShading.h
float3 Light( float3 _vAlbedo, float3 _vNormal, float _fGloss )
{
	const float fDiffuse = max( 0.0f, dot( _vNormal, float3( -0.42f, -0.58f, 0.70f ) ) );
	const float fShine = pow( max( 0.0f, dot( _vNormal, float3( -0.228f, -0.315f, 0.922f ) ) ), 32.0f );
	const float fEdge = 1.0f - _vNormal.z;
	return saturate( _vAlbedo * ( 0.34f + 0.92f * fDiffuse ) + _fGloss * ( 0.62f * fShine + 0.10f * fEdge * fEdge ) );
}

/// 1 inside the radius, with an edge that is one pixel wide
float Disc( float _fOff, float _fRadius, float _fPixel )
{
	return saturate( 0.5f + ( _fRadius - _fOff ) / _fPixel );
}

float3 PaintDuckHead( float3 _vLocal, float _fPixel )
{
	// the eyes are painted on
	const float3 vEye = float3( _vLocal.x, abs( _vLocal.y ), _vLocal.z ) - float3( 25.8f, 7.6f, 39.6f );
	float3 vPaint = lerp( s_vYellow, s_vWhite, Disc( length( vEye ), 4.35f, _fPixel ) );
	vPaint = lerp( vPaint, float3( 0.03f, 0.03f, 0.04f ), Disc( length( vEye ), 3.05f, _fPixel ) );
	return lerp( vPaint, s_vWhite, Disc( length( vEye - float3( -0.6f, 0.4f, 1.2f ) ), 1.25f, _fPixel ) );
}

float3 GetPanel( int _iPanel )
{
	const uint uiPanel = (uint)( _iPanel + 6 ) % 6;
	return uiPanel == 0 ? float3( 0.90f, 0.10f, 0.10f ) : uiPanel == 2 ? float3( 0.08f, 0.35f, 0.88f ) : uiPanel == 4 ? float3( 1.0f, 0.78f, 0.05f ) : s_vWhite;
}

float3 PaintBall( float3 _vLocal, float _fPixel )
{
	// panels meet at a cap, which looks to one side so that they show
	const float fZ = _vLocal.z - 13.0f;
	const float2 vAcross = float2( 0.80f * _vLocal.x - 0.60f * fZ, _vLocal.y );
	const float fOut = length( vAcross );
	const float fPanel = ( atan2( vAcross.y, vAcross.x ) / ( 2.0f * s_fPi ) + 0.5f ) * 6.0f;
	const float fIn = frac( fPanel );
	const float fToEdge = min( fIn, 1.0f - fIn ) * fOut * s_fPi / 3.0f;
	const int iPanel = (int)floor( fPanel );
	const float3 vPaint = lerp( GetPanel( fIn < 0.5f ? iPanel - 1 : iPanel + 1 ), GetPanel( iPanel ), saturate( 0.5f + fToEdge / _fPixel ) );
	return lerp( vPaint, s_vWhite, Disc( fOut, 6.0f, _fPixel ) );
}

float3 PaintRing( float3 _vLocal, float _fPixel )
{
	const float fPart = ( atan2( _vLocal.y, _vLocal.x ) / ( 2.0f * s_fPi ) + 1.0f ) * 4.0f + 0.25f;
	const float fFromEdge = ( abs( frac( fPart ) - 0.5f ) - 0.25f ) * length( _vLocal.xy ) * 0.5f * s_fPi;
	return lerp( s_vRed, s_vWhite, saturate( 0.5f + fFromEdge / _fPixel ) );
}

float4 main( SEToyPoint _Point ) : SV_Target
{
	const float3 vLocal = _Point.m_vLocal;
	// how large a pixel is there, in the toy's units
	const float fPixel = max( 0.01f, max( length( ddx( vLocal ) ), length( ddy( vLocal ) ) ) );
	float3 vPaint = float3( 1.0f, 0.93f, 0.55f );
	float fGloss = 1.0f;
	if ( _Point.m_uiMaterial == s_uiDuck )
	{
		vPaint = s_vYellow;
		fGloss = 0.8f;
	}
	else if ( _Point.m_uiMaterial == s_uiDuckHead )
	{
		vPaint = PaintDuckHead( vLocal, fPixel );
		fGloss = 0.9f;
	}
	else if ( _Point.m_uiMaterial == s_uiBeak )
	{
		vPaint = float3( 1.0f, 0.36f, 0.03f );
		fGloss = 0.8f;
	}
	else if ( _Point.m_uiMaterial == s_uiBall )
	{
		vPaint = PaintBall( vLocal, fPixel );
		fGloss = 0.9f;
	}
	else if ( _Point.m_uiMaterial == s_uiRing )
	{
		vPaint = PaintRing( vLocal, fPixel );
		fGloss = 0.8f;
	}
	else if ( _Point.m_uiMaterial == s_uiBuoy )
	{
		vPaint = lerp( s_vRed, s_vWhite, Disc( abs( vLocal.z - 25.5f ), 6.5f, fPixel ) );
		fGloss = 0.6f;
	}
	return float4( Light( vPaint, normalize( _Point.m_vNormal ), fGloss ), 1.0f );
}
