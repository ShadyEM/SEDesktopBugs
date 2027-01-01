// Copyright Split-E, LLC. All Rights Reserved.

float Hash( float2 _vCell )
{
	float3 vMix = frac( _vCell.xyx * 0.1031f );
	vMix += dot( vMix, vMix.yzx + 33.33f );
	return frac( ( vMix.x + vMix.y ) * vMix.z );
}

float Noise( float2 _vAt )
{
	const float2 vCell = floor( _vAt );
	float2 vIn = _vAt - vCell;
	vIn = vIn * vIn * ( 3.0f - 2.0f * vIn );
	return lerp( lerp( Hash( vCell ), Hash( vCell + float2( 1.0f, 0.0f ) ), vIn.x ),
		lerp( Hash( vCell + float2( 0.0f, 1.0f ) ), Hash( vCell + float2( 1.0f, 1.0f ) ), vIn.x ), vIn.y );
}

/// the net of light on the ground of a pool, from 0 to 1
float GetCaustics( float2 _vAt, float _fTime )
{
	float2 vAt = _vAt;
	float fNet = 1.0f;
	const float2x2 mTurn = float2x2( 0.80f, 0.60f, -0.60f, 0.80f );
	for ( int i = 0; i < 3; ++i )
	{
		const float fTime = _fTime * ( 0.42f + 0.13f * i );
		const float2 vBend = float2( Noise( vAt * 0.9f + float2( fTime, 3.0f * i ) ), Noise( vAt * 0.9f + float2( 17.0f + 5.0f * i, -fTime ) ) );
		// bright along a line of the noise, where the light of two waves meets
		fNet = min( fNet, abs( Noise( vAt + 1.5f * vBend + float2( 0.0f, 0.6f * fTime ) ) - 0.5f ) * 2.0f );
		vAt = mul( mTurn, vAt ) * 1.13f + 9.7f;
	}
	const float fLine = saturate( 1.0f - 1.9f * fNet );
	return fLine * fLine * ( 0.35f + 0.65f * Noise( _vAt * 0.55f + 0.21f * _fTime ) );
}
