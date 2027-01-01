// Copyright Split-E, LLC. All Rights Reserved.
#include "SEToy.hlsli"

Texture2D g_Toys : register( t0 );
/// from SEToyShadowPS
Texture2D<float2> g_Shadows : register( t1 );
/// premultiplied; already on the target
Texture2D g_Canvas : register( t2 );
SamplerState g_Sampler : register( s0 );

static const float s_fShadowAlpha = 0.34f;

/// shares of what is above the water around a point of the tile
float2 GetAround( float2 _vAt, float _fRadius, int _iCount )
{
	float2 vAtlas;
	g_Shadows.GetDimensions( vAtlas.x, vAtlas.y );
	float2 vSum = 0.0f;
	for ( int i = 0; i < _iCount; ++i )
	{
		// a spiral that fills the disc evenly
		float2 vWay;
		sincos( 2.39996f * i, vWay.y, vWay.x );
		const float2 vAt = clamp( _vAt + vWay * _fRadius * sqrt( ( i + 0.5f ) / _iCount ), 1.0f, g_fTileSize - 1.0f );
		vSum += g_Shadows.SampleLevel( g_Sampler, ( vAt + float2( g_fAtlasLeft, 0.0f ) ) / vAtlas, 0.0f );
	}
	return vSum / _iCount;
}

/// to be added to what is there times one minus the alpha
float4 main( float4 _vPosition : SV_Position ) : SV_Target
{
	const float2 vAt = _vPosition.xy - g_vTile;
	float fShadow = 0.0f;
	const float2 vNear = GetAround( vAt, 11.0f * g_fScale, 12 );
	if ( vNear.x > 0.0f )
	{
		// softer the farther away the part is that throws it
		const float fHeight = 120.0f * vNear.y / vNear.x;
		fShadow = s_fShadowAlpha * GetAround( vAt, ( 2.0f + 0.17f * fHeight ) * g_fScale, 32 ).x;
	}
	const float4 vToy = g_Toys.Load( int3( vAt + float2( g_fAtlasLeft, 0.0f ), 0 ) );
	const float fAlpha = vToy.a + fShadow * ( 1.0f - vToy.a );
	// bugs and tools are in front of the toys: they give way where those are, and put back what the blending takes from them
	const float4 vCanvas = g_Canvas.Load( int3( _vPosition.xy, 0 ) );
	return float4( vToy.rgb * ( 1.0f - vCanvas.a ) + vCanvas.rgb * fAlpha, fAlpha );
}
