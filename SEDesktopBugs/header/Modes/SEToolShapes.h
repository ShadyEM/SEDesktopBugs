// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SESolid.h>

enum eSETool : int
{
	eSETool_None,
	eSETool_Hammer,
	eSETool_Drill,
	eSETool_Racket,
	eSETool_Count
};

/// The tools as solids. A unit is a pixel at 96 DPI and normal size.
/// Each strikes with its origin and points along z, away from the screen. The handle goes along x.
namespace SEToolShapes
{
	/// from the head to the hand, and how far the handle is from the face that strikes
	static constexpr float s_fHammerLength = 108.0f;
	static constexpr float s_fHammerFace = 19.5f;
	/// from the middle of the racket's wires to the edge, along the handle and across, and to the hand
	static constexpr float s_fRacketHalfX = 42.0f;
	static constexpr float s_fRacketHalfY = 33.0f;
	static constexpr float s_fRacketLength = 128.0f;

	void Build( int _iTool, SESolid* _pSolid );
	SESolidPaint Paint( int _iMaterial, const SEVec3* _pPosition );
}
