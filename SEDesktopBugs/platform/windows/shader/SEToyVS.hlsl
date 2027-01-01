// Copyright Split-E, LLC. All Rights Reserved.
#include "SEToy.hlsli"

/// how far a shadow falls for each pixel of height, as in SESolid.cpp
static const float2 s_vShadow = float2( 0.30f, 0.42f );

float3 Turn( float3 _vOwn )
{
	return _vOwn.x * g_vAxisX + _vOwn.y * g_vAxisY + _vOwn.z * g_vAxisZ;
}

SEToyPoint main( float3 _vPosition : POSITION, float3 _vNormal : NORMAL, uint _uiMaterial : MATERIAL )
{
	const float3 vWorld = g_vPosition + Turn( _vPosition ) * g_fScale;
	const float fLarger = g_vEye.z / ( g_vEye.z - min( vWorld.z, 0.9f * g_vEye.z ) );
	const float2 vSeen = g_vEye.xy + ( vWorld.xy - g_vEye.xy ) * fLarger;
	const float2 vShadow = vWorld.xy + s_vShadow * max( 0.0f, vWorld.z );
	const float2 vOnTile = ( lerp( vSeen, vShadow, g_fFlat ) - g_vTile ) / g_fTileSize;

	SEToyPoint Point;
	Point.m_vPosition = float4( vOnTile * float2( 2.0f, -2.0f ) + float2( -1.0f, 1.0f ), 0.5f - vWorld.z / ( 600.0f * g_fScale ), 1.0f );
	Point.m_vNormal = Turn( _vNormal );
	Point.m_vLocal = _vPosition;
	Point.m_fHeight = vWorld.z / g_fScale;
	Point.m_uiMaterial = _uiMaterial;
	Point.m_fAbove = vWorld.z;
	return Point;
}
