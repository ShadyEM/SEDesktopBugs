// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SETypes.h>

class SECanvas;

/// One cross section of a solid: an ellipse, or closer to a box the higher m_fSquare is.
struct SESolidRing
{
	SEVec3 m_vCenter;
	/// from the center to the edge, both ways
	SEVec3 m_vHalfU;
	SEVec3 m_vHalfV;
	float m_fSquare = 2.0f;
	/// how deep two grooves are cut into it, and where they are in radians
	float m_fGroove = 0.0f;
	float m_fTwist = 0.0f;
};

struct SEAddSolidDesc
{
	/// skin is stretched over these, one after the other, and both ends are closed
	const SESolidRing* m_pRings = nullptr;
	int m_iRings = 0;
	int m_iSides = 24;
	/// for m_pPaint of SEDrawSolidDesc
	int m_iMaterial = 0;
	/// goes round the z axis with SESolidPose::m_fTurn
	bool m_bTurns = false;
};

/// A thing made of triangles, in units of its own.
class SESolid
{
public:
	void Add( const SEAddSolidDesc* _pDesc );

	struct SEVertex
	{
		SEVec3 m_vPosition;
		SEVec3 m_vNormal;
		byte m_uiMaterial = 0;
		bool m_bTurns = false;
	};

	const std::vector<SEVertex>* GetVertices() const
	{
		return &m_Vertices;
	}

	/// three for each triangle
	const std::vector<int>* GetIndices() const
	{
		return &m_Indices;
	}

private:
	friend class SESolidPainter;

	void AddTriangle( int _iA, int _iB, int _iC );
	void AddEnd( int _iFirst, int _iSides, const SEVec3* _pCenter, const SEVec3* _pOut );

	std::vector<SEVertex> m_Vertices;
	std::vector<int> m_Indices;
};

/// Where a solid is. The screen is at z = 0 and z grows towards the user; x and y are canvas pixels.
struct SESolidPose
{
	SEVec3 m_vPosition;
	/// where the solid's own axes point, unit length
	SEVec3 m_vX = { 1.0f, 0.0f, 0.0f };
	SEVec3 m_vY = { 0.0f, 1.0f, 0.0f };
	SEVec3 m_vZ = { 0.0f, 0.0f, 1.0f };
	/// pixels per unit
	float m_fScale = 1.0f;
	/// radians
	float m_fTurn = 0.0f;
};

struct SESolidPaint
{
	SEColor m_Color;
	float m_fGloss = 0.0f;
};

/// what a point of the solid, in its own units, is made of
typedef SESolidPaint ( *SESolidPaintFunction )( int _iMaterial, const SEVec3* _pPosition );

struct SEDrawSolidDesc
{
	const SESolid* m_pSolid = nullptr;
	SESolidPose m_Pose;
	/// where the user looks from
	SEVec3 m_vEye;
	SESolidPaintFunction m_pPaint = nullptr;
};

/// Draws solids in perspective. What is behind the screen is not seen.
class SESolidPainter
{
public:
	/// takes the solid as it is for the next two calls
	void Place( const SEDrawSolidDesc* _pDesc );
	/// on the screen, softer the farther away the part is that throws it
	void DrawShadow( SECanvas* _pCanvas, float _fAlpha );
	void Draw( SECanvas* _pCanvas );

private:
	static constexpr int s_iBands = 3;

	struct SEPoint
	{
		SEVec3 m_vWorld;
		SEVec3 m_vNormal;
		/// on the canvas; z is how much larger things are there than on the screen
		SEVec3 m_vShown;
	};

	struct SESample
	{
		SEVec3 m_vPosition;
		SEVec3 m_vNormal;
		int m_iMaterial;
	};

	struct SEShadowBox
	{
		float m_fLeft;
		float m_fTop;
		float m_fCell;
		int m_iWidth;
		int m_iHeight;
	};

	void FillTriangle( const int* _pIndices );
	SEColor Shade( const SESample* _pSample ) const;
	void DrawPixel( SECanvas* _pCanvas, int _iX, int _iY );
	void FillShadow( const SEShadowBox* _pBox );
	void Blur( std::vector<float>* _pMask, const SEShadowBox* _pBox, int _iRadius );

	SEDrawSolidDesc m_Desc;
	std::vector<SEPoint> m_Points;

	/// several samples for each pixel, for smooth edges
	std::vector<float> m_Depths;
	std::vector<SESample> m_Samples;
	int m_iFine = 2;
	int m_iLeft = 0;
	int m_iTop = 0;
	int m_iWidth = 0;
	int m_iHeight = 0;

	std::vector<float> m_Shadows[ s_iBands ];
	std::vector<float> m_Line;
};
