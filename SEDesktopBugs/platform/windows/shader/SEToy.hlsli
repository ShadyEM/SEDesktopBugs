// Copyright Split-E, LLC. All Rights Reserved.

/// as SEToyConstants in SEToyPass.cpp
cbuffer SEToyConstants : register( b0 )
{
	/// where the toy's own axes point; x is forward and z is up
	float3 g_vAxisX;
	/// pixels per unit
	float g_fScale;
	float3 g_vAxisY;
	/// 1 to lay the toy flat on the water as its shadow
	float g_fFlat;
	float3 g_vAxisZ;
	/// pixels along each side
	float g_fTileSize;
	/// on the canvas; the water is at z = 0 and z grows towards the user
	float3 g_vPosition;
	/// where the tile begins on the atlas
	float g_fAtlasLeft;
	/// where the user looks from
	float3 g_vEye;
	float g_fUnused;
	/// where the tile goes on the canvas, in whole pixels
	float2 g_vTile;
	float2 g_vCanvasSize;
};

struct SEToyPoint
{
	float4 m_vPosition : SV_Position;
	float3 m_vNormal : NORMAL;
	/// in the toy's own units
	float3 m_vLocal : LOCAL;
	float m_fHeight : HEIGHT;
	nointerpolation uint m_uiMaterial : MATERIAL;
	/// what is under water is not drawn
	float m_fAbove : SV_ClipDistance0;
};
