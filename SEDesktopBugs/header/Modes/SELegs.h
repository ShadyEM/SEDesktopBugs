// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Core/SETypes.h>

/// Where a body is and which way it faces.
struct SEBodyFrame
{
	SEVec2 m_vPosition;
	/// unit length
	SEVec2 m_vForward = { 1.0f, 0.0f };
	/// pixels per body unit
	float m_fScale = 1.0f;

	/// from body units ( x forward, y to the side ) to canvas pixels
	SEVec2 ToCanvas( float _fForward, float _fSide ) const
	{
		SEVec2 vResult;
		vResult.x = m_vPosition.x + ( m_vForward.x * _fForward - m_vForward.y * _fSide ) * m_fScale;
		vResult.y = m_vPosition.y + ( m_vForward.y * _fForward + m_vForward.x * _fSide ) * m_fScale;
		return vResult;
	}
};

/// One pair of legs, given for the side where y is positive. Body units.
struct SELegPair
{
	SEVec2 m_vHip;
	/// where the foot rests when the body stands still
	SEVec2 m_vFoot;
	/// the way the knee points, seen from above
	SEVec2 m_vKnee;
	float m_fThigh = 1.0f;
	float m_fShin = 1.0f;
	float m_fFoot = 1.0f;
	/// 0 has the knee straight up, 1 lies flat on the ground
	float m_fSplay = 0.3f;
};

struct SELegsUpdateDesc
{
	const SELegPair* m_pPairs = nullptr;
	int m_iPairs = 0;
	const SEBodyFrame* m_pFrame = nullptr;
	/// pixels per second
	SEVec2 m_vVelocity;
	/// how far a foot travels in one step, in body units
	float m_fStride = 1.0f;
	/// above 0 the feet leave the ground and are drawn in to this share of their reach
	float m_fCurl = 0.0f;
	float m_fDeltaTime = 0.0f;
};

/// Canvas pixels; heights are above the ground.
struct SELegPose
{
	SEVec2 m_vHip;
	SEVec2 m_vKnee;
	SEVec2 m_vAnkle;
	SEVec2 m_vFoot;
	float m_fKneeHeight = 0.0f;
	float m_fAnkleHeight = 0.0f;
	float m_fFootHeight = 0.0f;
};

/// Feet that stay where they are put until the body has moved on, then step: neighbours never at the same time.
class SELegs
{
public:
	static constexpr int s_iMaxLegs = 8;

	void Update( const SELegsUpdateDesc* _pDesc );

	int GetCount() const
	{
		return m_iLegs;
	}

	/// legs 0 and 1 are the front pair; odd ones are on the side where y is positive
	const SELegPose* GetPose( int _iLeg ) const
	{
		return &m_Poses[ _iLeg ];
	}

private:
	struct SEFoot
	{
		SEVec2 m_vPosition;
		SEVec2 m_vFrom;
		/// 0 to 1 while stepping, negative while planted
		float m_fStep = -1.0f;
	};

	void StepFeet( const SELegsUpdateDesc* _pDesc );
	void HoldFeet( const SELegsUpdateDesc* _pDesc );
	void Bend( const SELegsUpdateDesc* _pDesc, int _iLeg );

	SEFoot m_Feet[ s_iMaxLegs ];
	SELegPose m_Poses[ s_iMaxLegs ];
	int m_iLegs = 0;
};
