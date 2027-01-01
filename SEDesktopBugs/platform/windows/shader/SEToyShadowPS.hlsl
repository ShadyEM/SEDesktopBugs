// Copyright Split-E, LLC. All Rights Reserved.
#include "SEToy.hlsli"

/// whether anything is above the water there, and how high, as a share of 120 units
float2 main( SEToyPoint _Point ) : SV_Target
{
	return float2( 1.0f, saturate( _Point.m_fHeight / 120.0f ) );
}
