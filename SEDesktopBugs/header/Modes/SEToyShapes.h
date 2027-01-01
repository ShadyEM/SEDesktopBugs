// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SESolid.h>

enum eSEToy : int
{
	eSEToy_Duck,
	eSEToy_Ball,
	eSEToy_Ring,
	eSEToy_Buoy,
	eSEToy_Count
};

/// painted by the shader that draws them
enum eSEToyMaterial : int
{
	eSEToyMaterial_Duck,
	eSEToyMaterial_DuckHead,
	eSEToyMaterial_Beak,
	eSEToyMaterial_Ball,
	eSEToyMaterial_Ring,
	eSEToyMaterial_Buoy,
	eSEToyMaterial_Lamp
};

struct SEToyPose
{
	/// an eSEToy
	int m_iToy = 0;
	SESolidPose m_Pose;
};

/// What floats on the pool, as solids. A unit is a pixel at 96 DPI; the water is at z = 0, and x is forward.
namespace SEToyShapes
{
	void Build( int _iToy, SESolid* _pSolid );
	/// how much room it takes on the water
	float GetRadius( int _iToy );
}
