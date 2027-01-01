// Copyright Split-E, LLC. All Rights Reserved.

/// one triangle that covers the whole screen
float4 main( uint _uiVertex : SV_VertexID ) : SV_Position
{
	const float2 vCorner = float2( ( _uiVertex << 1 ) & 2, _uiVertex & 2 );
	return float4( vCorner * float2( 2.0f, -2.0f ) + float2( -1.0f, 1.0f ), 0.0f, 1.0f );
}
