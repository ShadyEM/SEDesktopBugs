// Copyright Split-E, LLC. All Rights Reserved.
#include "SEToy.hlsli"

/// a strip of two triangles that covers the tile's place on the canvas
float4 main( uint _uiVertex : SV_VertexID ) : SV_Position
{
	const float2 vCorner = float2( _uiVertex & 1, _uiVertex >> 1 );
	const float2 vAt = ( g_vTile + vCorner * g_fTileSize ) / g_vCanvasSize;
	return float4( vAt * float2( 2.0f, -2.0f ) + float2( -1.0f, 1.0f ), 0.0f, 1.0f );
}
