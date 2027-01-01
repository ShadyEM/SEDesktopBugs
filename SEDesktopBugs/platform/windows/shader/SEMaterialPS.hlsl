// Copyright Split-E, LLC. All Rights Reserved.

/// The desktop as the surface of something: its picture is the color and the relief, and light falls on it.
/// x points right, y down and z out of the screen. Lengths of the room are in screen heights.

#include "SENoise.hlsli"

Texture2D<float4> g_Desktop : register( t0 );
/// the bugs, premultiplied
Texture2D<float4> g_Canvas : register( t1 );
/// heights of the waves, from -1 to 1
Texture2D<float> g_Water : register( t2 );
SamplerState g_Sampler : register( s0 );

/// SEMaterialConstants in SEMaterialPass.cpp
cbuffer SEMaterialConstants : register( b0 )
{
	float2 g_vSize;
	float2 g_vCursor;
	float g_fDpiScale;
	float g_fStrength;
	float g_fMouseLight;
	/// an eSEDesktopMaterial
	int g_iMaterial;
	/// from pixels to places on g_Water
	float2 g_vWaterScale;
	/// turns a difference between two neighbours on g_Water into a slope
	float g_fWaterHeight;
	float g_fTime;
};

static const float3 s_vLuma = float3( 0.299f, 0.587f, 0.114f );
static const int s_iWood = 1;
/// with toys or without
static const int s_iWater = 2;
static const float3 s_vSteel = float3( 0.88f, 0.92f, 0.97f );

/// long scratches from left to right, around 0
float GetBrushing( float2 _vPixel )
{
	const float2 vAt = _vPixel / g_fDpiScale;
	return 0.50f * Noise( float2( vAt.x * 0.006f, vAt.y * 0.95f ) )
		+ 0.32f * Noise( float2( vAt.x * 0.021f + 71.0f, vAt.y * 0.47f + 13.0f ) )
		+ 0.18f * Noise( float2( vAt.x * 0.002f + 37.0f, vAt.y * 0.11f + 5.0f ) ) - 0.5f;
}

float GetHeight( float2 _vUv, float _fLevel )
{
	return dot( g_Desktop.SampleLevel( g_Sampler, _vUv, _fLevel ).rgb, s_vLuma );
}

/// how steep the picture is, taking bright as high
float2 GetSlope( float2 _vUv, float _fLevel )
{
	const float2 vStep = exp2( _fLevel ) / g_vSize;
	return float2( GetHeight( _vUv + float2( vStep.x, 0.0f ), _fLevel ) - GetHeight( _vUv - float2( vStep.x, 0.0f ), _fLevel ),
		GetHeight( _vUv + float2( 0.0f, vStep.y ), _fLevel ) - GetHeight( _vUv - float2( 0.0f, vStep.y ), _fLevel ) );
}

/// 1 where there is something to read
float GetBusy( float2 _vUv )
{
	const float2 vStep = float2( 9.0f, 5.0f ) * g_fDpiScale / g_vSize;
	const float fNear = 0.25f * ( GetHeight( _vUv + vStep, 2.0f ) + GetHeight( _vUv - vStep, 2.0f ) + GetHeight( _vUv + float2( vStep.x, -vStep.y ), 2.0f ) + GetHeight( _vUv + float2( -vStep.x, vStep.y ), 2.0f ) );
	const float fWide = GetHeight( _vUv, 5.0f );
	return saturate( 7.0f * ( abs( GetHeight( _vUv, 2.0f ) - fWide ) + abs( fNear - fWide ) + length( GetSlope( _vUv, 3.0f ) ) ) - 0.10f );
}

/// a dim room with two long lamps at the ceiling, smeared by the brushing
float GetRoom( float3 _vWay )
{
	const float fNear = exp( -45.0f * ( _vWay.x + 0.24f ) * ( _vWay.x + 0.24f ) );
	const float fFar = exp( -160.0f * ( _vWay.x - 0.20f ) * ( _vWay.x - 0.20f ) );
	return 0.10f + 0.30f * saturate( 0.5f - 0.9f * _vWay.y ) + 0.85f * fNear + 0.50f * fFar;
}

/// the shine of one lamp: narrow along the scratches, wide across them
float GetShine( float3 _vNormal, float3 _vToLight, float3 _vToEye )
{
	const float3 vHalf = normalize( _vToLight + _vToEye );
	const float fUp = max( 0.05f, dot( vHalf, _vNormal ) );
	const float fAlong = vHalf.x - _vNormal.x * fUp;
	const float fAcross = vHalf.y - _vNormal.y * fUp;
	return exp( -( fAlong * fAlong / 0.012f + fAcross * fAcross / 0.16f ) / ( fUp * fUp ) );
}

float3 GetBrushedMetal( float2 _vPixel, float3 _vDesktop )
{
	const float2 vUv = _vPixel / g_vSize;
	const float2 vAt = ( _vPixel - 0.5f * g_vSize ) / g_vSize.y;
	const float2 vCursor = ( g_vCursor - 0.5f * g_vSize ) / g_vSize.y;

	// text and thin lines are cut in, windows have a soft edge; no slope is so steep that letters drown in it
	const float2 vFine = GetSlope( vUv, 0.0f );
	const float2 vBroad = GetSlope( vUv, 2.5f );
	float2 vSlope = 0.55f * vFine + 0.75f * vBroad;
	vSlope /= 1.0f + 1.2f * length( vSlope );
	const float fBrushing = GetBrushing( _vPixel );
	const float3 vNormal = normalize( float3( -vSlope.x, -vSlope.y + 0.22f * fBrushing, 1.0f ) );

	// the head moves a little with the mouse, and so what is mirrored slides along
	const float3 vEye = float3( 0.30f * g_fMouseLight * vCursor, 1.9f );
	const float3 vToEye = normalize( vEye - float3( vAt, 0.0f ) );
	const float3 vWay = reflect( -vToEye, vNormal );

	// the colors turn to steel, but stay different enough to tell things apart
	const float3 vLinear = _vDesktop * _vDesktop;
	const float fGray = dot( vLinear, s_vLuma );
	const float3 vAlbedo = lerp( fGray.xxx, vLinear, 0.45f ) * s_vSteel * 0.50f + 0.020f * s_vSteel;

	const float3 vLamp = normalize( float3( -0.42f, -0.58f, 0.70f ) );
	float fDiffuse = 0.42f + 0.62f * saturate( dot( vNormal, vLamp ) );
	float fShine = 0.10f * GetShine( vNormal, vLamp, vToEye );
	if ( g_fMouseLight > 0.0f )
	{
		const float3 vToMouse = float3( vCursor - vAt, 0.30f );
		const float fFade = 1.0f / ( 1.0f + 7.0f * dot( vToMouse, vToMouse ) );
		const float3 vMouse = normalize( vToMouse );
		fDiffuse += g_fMouseLight * 0.60f * fFade * saturate( dot( vNormal, vMouse ) );
		fShine += g_fMouseLight * 0.75f * fFade * GetShine( vNormal, vMouse, vToEye );
	}

	const float fRoom = GetRoom( vWay ) * ( 1.0f + 0.55f * fBrushing );
	// dark metal mirrors less, so that dark windows stay dark
	const float3 vMirror = s_vSteel * ( 0.050f + 0.95f * vAlbedo );
	const float3 vLit = vAlbedo * fDiffuse * ( 1.0f + 0.30f * fBrushing ) + vMirror * fRoom + s_vSteel * fShine * ( 0.16f + 0.60f * fGray ) * ( 1.0f + 0.8f * fBrushing );
	// the brightest parts bend over instead of clipping
	const float3 vSoft = vLit / ( 1.0f + 0.22f * vLit * vLit );
	return sqrt( saturate( vSoft ) );
}

/// one board of the desktop
struct SEBoard
{
	/// 0 is the pale wood of spring, 1 the dark line of autumn
	float m_fRings;
	/// short dark strokes where the pores are cut open
	float m_fPores;
	/// from board to board, around 0
	float m_fTone;
	/// 1 in the gap between two boards
	float m_fGap;
	/// how the surface falls towards the gap
	float m_fEdge;
	/// which way the fibers lean, around 0
	float m_fLean;
};

SEBoard GetBoard( float2 _vPixel )
{
	static const float s_fBoard = 190.0f;
	const float2 vAt = _vPixel / g_fDpiScale;
	const float fRow = floor( vAt.y / s_fBoard );
	// boards end somewhere, each row somewhere else
	const float fLong = 1150.0f;
	const float fShifted = vAt.x + fLong * Hash( float2( fRow, 7.0f ) );
	const float fColumn = floor( fShifted / fLong );
	const float2 vIn = float2( fShifted - fColumn * fLong, vAt.y - fRow * s_fBoard );
	const float2 vSeed = float2( Hash( float2( fRow, fColumn + 3.0f ) ), Hash( float2( fRow + 11.0f, fColumn ) ) );
	// a different part of the tree for each
	const float2 vTree = vIn + 900.0f * vSeed;

	// the board cuts the tree at a slant, so the rings are long arches; slow noise bends them
	const float fBend = 46.0f * ( Noise( float2( vTree.x * 0.0032f, vTree.y * 0.011f ) ) - 0.5f ) + 9.0f * ( Noise( float2( vTree.x * 0.013f, vTree.y * 0.045f ) ) - 0.5f );
	const float2 vHeart = float2( ( vIn.x - fLong * ( 0.2f + 0.6f * vSeed.x ) ) * 0.085f, vIn.y - s_fBoard * ( 0.1f + 0.8f * vSeed.y ) );
	const float fRing = ( length( vHeart ) + fBend ) / 10.5f;
	const float fPhase = frac( fRing );

	SEBoard Board;
	// slowly darker, then pale at once
	Board.m_fRings = smoothstep( 0.15f, 0.88f, fPhase ) * ( 1.0f - smoothstep( 0.90f, 1.0f, fPhase ) ) * ( 0.55f + 0.45f * Hash( float2( floor( fRing ), vSeed.x * 50.0f ) ) );
	const float fFibers = Noise( float2( vTree.x * 0.018f, vTree.y * 1.25f ) );
	Board.m_fPores = smoothstep( 0.66f, 0.92f, fFibers ) * ( 0.45f + 0.55f * Board.m_fRings );
	Board.m_fTone = Hash( vSeed * 91.0f ) - 0.5f;
	Board.m_fLean = Noise( float2( vTree.x * 0.011f + 5.0f, vTree.y * 0.022f ) ) - 0.5f + 0.4f * ( fFibers - 0.5f );
	const float2 vToEdge = min( vIn, float2( fLong, s_fBoard ) - vIn );
	const float fToEdge = min( vToEdge.x, vToEdge.y );
	Board.m_fGap = 1.0f - smoothstep( 0.4f, 1.3f, fToEdge );
	Board.m_fEdge = ( 1.0f - smoothstep( 0.0f, 3.5f, fToEdge ) ) * ( vToEdge.y < vToEdge.x ? ( vIn.y < 0.5f * s_fBoard ? 1.0f : -1.0f ) : 0.0f );
	return Board;
}

float3 GetWood( float2 _vPixel, float3 _vDesktop )
{
	const float2 vUv = _vPixel / g_vSize;
	const float2 vAt = ( _vPixel - 0.5f * g_vSize ) / g_vSize.y;
	const float2 vCursor = ( g_vCursor - 0.5f * g_vSize ) / g_vSize.y;
	SEBoard Board = GetBoard( _vPixel );
	// gaps and grain step back where there is something to read
	const float fHere = dot( _vDesktop, s_vLuma );
	const float fBusy = GetBusy( vUv );
	Board.m_fGap *= 1.0f - 0.92f * fBusy;
	Board.m_fEdge *= 1.0f - fBusy;
	Board.m_fRings *= 1.0f - 0.45f * fBusy;
	Board.m_fPores *= 1.0f - 0.60f * fBusy;

	// light parts are pale wood, dark ones walnut, and color is a stain that the wood shows through
	const float3 vLinear = _vDesktop * _vDesktop;
	const float fGray = dot( vLinear, s_vLuma );
	const float3 vPale = float3( 0.76f, 0.53f, 0.31f );
	const float3 vWalnut = float3( 0.040f, 0.021f, 0.012f );
	const float3 vStain = clamp( vLinear / max( fGray, 0.02f ), 0.0f, 3.0f );
	const float3 vBare = lerp( vWalnut, vPale, fGray );
	const float3 vStained = vBare * lerp( 1.0f.xxx, vStain, 0.72f );
	// blue would all but vanish in the yellow of the wood
	float3 vAlbedo = vStained * min( 1.8f, dot( vBare, s_vLuma ) / max( 0.001f, dot( vStained, s_vLuma ) ) );
	vAlbedo *= 1.0f + 0.30f * Board.m_fTone;
	// late wood is darker and redder
	vAlbedo *= lerp( 1.0f.xxx, float3( 0.66f, 0.50f, 0.38f ), Board.m_fRings );
	vAlbedo *= 1.0f - 0.42f * Board.m_fPores;

	// what is darker than its surroundings was burned in, and singed the wood around it
	const float fAround = GetHeight( vUv, 2.3f );
	const float fSinged = saturate( 1.6f * ( GetHeight( vUv, 0.0f ) - fAround ) ) * saturate( 2.0f * fAround );
	vAlbedo *= lerp( 1.0f.xxx, float3( 0.80f, 0.66f, 0.52f ), fSinged * saturate( 1.5f * fHere ) );
	vAlbedo *= 1.0f - 0.80f * Board.m_fGap;

	// carved, softer than metal
	float2 vSlope = 0.50f * GetSlope( vUv, 0.0f ) + 0.60f * GetSlope( vUv, 2.0f );
	vSlope /= 1.0f + 1.4f * length( vSlope );
	const float3 vNormal = normalize( float3( -vSlope.x, -vSlope.y - 0.45f * Board.m_fEdge, 1.0f ) );
	// varnish fills most of it
	const float3 vCoat = normalize( float3( 0.45f * vNormal.xy + float2( 0.0f, 0.018f * Board.m_fLean ), 1.0f ) );

	const float3 vEye = float3( 0.30f * g_fMouseLight * vCursor, 1.9f );
	const float3 vToEye = normalize( vEye - float3( vAt, 0.0f ) );
	const float3 vLamp = normalize( float3( -0.42f, -0.58f, 0.70f ) );
	float fDiffuse = 0.50f + 0.62f * saturate( dot( vNormal, vLamp ) );
	// under the varnish the fibers shimmer where they lean towards the light
	float fSilk = 0.45f * Board.m_fLean;
	float fGloss = 0.0f;
	if ( g_fMouseLight > 0.0f )
	{
		const float3 vToMouse = float3( vCursor - vAt, 0.34f );
		const float fFade = 1.0f / ( 1.0f + 6.0f * dot( vToMouse, vToMouse ) );
		const float3 vMouse = normalize( vToMouse );
		fDiffuse += g_fMouseLight * 0.50f * fFade * saturate( dot( vNormal, vMouse ) );
		fSilk += g_fMouseLight * 1.3f * fFade * Board.m_fLean * vMouse.y;
		const float fUp = saturate( dot( normalize( vMouse + vToEye ), vCoat ) );
		fGloss += g_fMouseLight * fFade * ( 0.045f * pow( fUp, 60.0f ) + 0.16f * pow( fUp, 700.0f ) );
	}
	// a window high up on the left, seen in the varnish
	const float3 vWay = reflect( -vToEye, vCoat );
	const float2 vPane = ( vWay.xy - float2( -0.27f, -0.16f ) ) / float2( 0.13f, 0.10f );
	const float fPane = smoothstep( 1.25f, 0.55f, max( abs( vPane.x ), abs( vPane.y ) ) );
	const float fSheen = 0.012f + 0.040f * fPane + 0.012f * saturate( 0.5f - 1.2f * vWay.y );

	const float3 vLit = vAlbedo * fDiffuse * ( 1.0f + 0.50f * fSilk ) + float3( 1.0f, 0.95f, 0.86f ) * ( fSheen + fGloss ) * ( 1.0f - 0.8f * Board.m_fGap );
	const float3 vSoft = vLit / ( 1.0f + 0.12f * vLit * vLit );
	return sqrt( saturate( vSoft ) );
}

float3 GetWater( float2 _vPixel, float3 _vDesktop )
{
	const float2 vAt = ( _vPixel - 0.5f * g_vSize ) / g_vSize.y;
	const float2 vCursor = ( g_vCursor - 0.5f * g_vSize ) / g_vSize.y;
	float2 vCells;
	g_Water.GetDimensions( vCells.x, vCells.y );
	const float2 vCell = 1.0f / vCells;
	const float2 vWater = _vPixel * g_vWaterScale;
	const float fHere = g_Water.SampleLevel( g_Sampler, vWater, 0.0f );
	const float fLeft = g_Water.SampleLevel( g_Sampler, vWater - float2( vCell.x, 0.0f ), 0.0f );
	const float fRight = g_Water.SampleLevel( g_Sampler, vWater + float2( vCell.x, 0.0f ), 0.0f );
	const float fUpper = g_Water.SampleLevel( g_Sampler, vWater - float2( 0.0f, vCell.y ), 0.0f );
	const float fLower = g_Water.SampleLevel( g_Sampler, vWater + float2( 0.0f, vCell.y ), 0.0f );
	const float2 vSlope = float2( fRight - fLeft, fLower - fUpper ) * 0.5f * g_fWaterHeight;

	// the desktop lies on the ground, and each color bends a little differently; calm water leaves it sharp
	const float2 vBent = 46.0f * g_fDpiScale * g_fStrength * vSlope / ( 1.0f + 0.8f * length( vSlope ) );
	const float2 vUv = ( _vPixel + vBent ) / g_vSize;
	float3 vGround;
	vGround.r = g_Desktop.SampleLevel( g_Sampler, vUv - 0.07f * vBent / g_vSize, 0.0f ).r;
	vGround.g = g_Desktop.SampleLevel( g_Sampler, vUv, 0.0f ).g;
	vGround.b = g_Desktop.SampleLevel( g_Sampler, vUv + 0.07f * vBent / g_vSize, 0.0f ).b;
	const float3 vLinear = vGround * vGround;

	// crests gather light on the ground and troughs scatter it
	const float fFocus = clamp( ( 4.0f * fHere - fLeft - fRight - fUpper - fLower ) * g_fWaterHeight * 4.0f, -0.40f, 1.1f );
	const float fNet = GetCaustics( ( _vPixel + 1.6f * vBent ) / ( 105.0f * g_fDpiScale ), g_fTime ) * ( 1.0f - 0.70f * GetBusy( vUv ) );
	const float fLight = 0.88f + 0.30f * fNet + fFocus;
	// water swallows red first, and gives back some blue of its own
	float3 vLit = vLinear * float3( 0.60f, 0.90f, 0.97f ) * fLight + float3( 0.003f, 0.022f, 0.034f ) * ( 0.75f + 1.5f * fNet + 1.5f * max( 0.0f, fFocus ) );

	// slow swell that only the reflections show, so that text stays still
	const float2 vSwell = _vPixel / ( 240.0f * g_fDpiScale );
	const float2 vBreath = 0.05f * float2( Noise( vSwell + float2( 0.23f * g_fTime, 4.0f ) ) - 0.5f, Noise( vSwell + float2( 31.0f, 0.19f * g_fTime ) ) - 0.5f );
	const float3 vNormal = normalize( float3( -vSlope - vBreath, 1.0f ) );
	const float3 vToEye = normalize( float3( -vAt, 1.9f ) );
	const float3 vWay = reflect( -vToEye, vNormal );
	const float fFacing = 1.0f - saturate( dot( vNormal, vToEye ) );
	const float fMirror = 0.022f + 0.5f * fFacing * fFacing * fFacing;
	const float3 vSky = lerp( float3( 0.35f, 0.55f, 0.75f ), float3( 1.0f, 1.0f, 1.0f ), smoothstep( 0.10f, -0.55f, vWay.y + 0.5f * vWay.x ) );
	const float3 vLamp = normalize( float3( -0.42f, -0.58f, 0.70f ) );
	float fGlint = 0.55f * pow( saturate( dot( normalize( vLamp + vToEye ), vNormal ) ), 260.0f );
	if ( g_fMouseLight > 0.0f )
	{
		const float3 vToMouse = float3( vCursor - vAt, 0.22f );
		const float fFade = 1.0f / ( 1.0f + 10.0f * dot( vToMouse, vToMouse ) );
		// no glare on calm water, or the pointer would always be in it
		const float fStirred = saturate( 14.0f * length( vSlope ) );
		fGlint += g_fMouseLight * fFade * fStirred * 0.55f * pow( saturate( dot( normalize( normalize( vToMouse ) + vToEye ), vNormal ) ), 90.0f );
		vLit *= 1.0f + 0.18f * g_fMouseLight * fFade;
	}
	vLit += vSky * fMirror + fGlint;
	const float3 vShaded = sqrt( saturate( vLit / ( 1.0f + 0.06f * vLit * vLit ) ) );
	// mixed with what is bent, as the plain desktop would show twice
	return lerp( vGround, vShaded, g_fStrength );
}

float4 main( float4 _vPosition : SV_Position ) : SV_Target
{
	const int3 vPixel = int3( _vPosition.xy, 0 );
	const float3 vDesktop = g_Desktop.Load( vPixel ).rgb;
	const float4 vCanvas = g_Canvas.Load( vPixel );
	[branch]
	if ( g_iMaterial >= s_iWater )
	{
		return float4( vCanvas.rgb + GetWater( _vPosition.xy, vDesktop ) * ( 1.0f - vCanvas.a ), 1.0f );
	}
	float3 vMaterial;
	[branch]
	if ( g_iMaterial == s_iWood )
	{
		vMaterial = GetWood( _vPosition.xy, vDesktop );
	}
	else
	{
		vMaterial = GetBrushedMetal( _vPosition.xy, vDesktop );
	}
	const float3 vShaded = lerp( vDesktop, vMaterial, g_fStrength );
	return float4( vCanvas.rgb + vShaded * ( 1.0f - vCanvas.a ), 1.0f );
}
