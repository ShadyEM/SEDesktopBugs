// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Core/SERandom.h>
#include <Desktop/SECanvas.h>
#include <Modes/SELegs.h>
#include <Modes/SEMode.h>

struct SECrawlerDesc
{
	uint32 m_uiSeed = 1;
	int m_iIndex = 0;
	SEVec2 m_vPosition;
};

struct SECrawlerSurroundings
{
	SEVec2 m_vPush;
	SEVec2 m_vGathering;
};

/// What makes one direction better than another.
struct SEPickHeadingDesc
{
	/// how far ahead it looks, in body units
	float m_fLook = 60.0f;
	/// how far it may turn from where it faces, in radians
	float m_fTurn = 3.14f;
	float m_fLikesDark = 0.0f;
	float m_fLikesEdges = 0.0f;
	/// towards m_vTarget, or away from it when negative
	float m_fLikesTarget = 0.0f;
	SEVec2 m_vTarget;
	/// how much is left to chance
	float m_fWhim = 0.5f;
};

struct SEDrawRodDesc
{
	SEVec2 m_vStart;
	SEVec2 m_vEnd;
	/// pixels
	float m_fStartRadius = 1.0f;
	float m_fEndRadius = 1.0f;
	SEColor m_Color;
	float m_fGloss = 0.0f;
};

/// What everything with legs has in common: jointed ones whose feet stay planted, and a way of
/// choosing where to go. A body unit is one millimeter, or for ants about a third of their length.
class SECrawler
{
public:
	SEVec2 GetPosition() const
	{
		return m_Frame.m_vPosition;
	}

	/// pixels, for being hit
	float GetBodyRadius() const
	{
		return m_fBodyRadius * m_Frame.m_fScale;
	}

	/// lies flat on the glass, to be drawn a last time
	void Squash()
	{
	}

	/// is already under way when it comes in from the side
	void Arrive()
	{
	}

protected:
	void InitializeCrawler( const SECrawlerDesc* _pDesc );
	void PickHeading( const SEModeContext* _pContext, const SEPickHeadingDesc* _pDesc );
	/// turns towards m_fHeading and moves at m_fSpeed, which follows m_fWantedSpeed. Body units per second.
	void Move( const SEModeContext* _pContext, const SEVec2* _pPush );
	void UpdateTint( const SEModeContext* _pContext );
	float GetDistance( const SEVec2* _pPoint ) const;

	/// a lit rod that gets fainter instead of thinner than a pixel
	static void DrawRod( SECanvas* _pCanvas, const SEDrawRodDesc* _pDesc );
	/// soft, and further from the leg where the leg is higher
	static void DrawLegShadow( SECanvas* _pCanvas, const SELegPose* _pPose, float _fRadius );

	SERandom m_Random;
	SEBodyFrame m_Frame;
	SELegs m_Legs;
	SETint m_Tint;
	SEVec2 m_vVelocity;
	float m_fBodyRadius = 6.0f;
	int m_iIndex = 0;
	float m_fSizeVariation = 1.0f;
	float m_fAngle = 0.0f;
	float m_fHeading = 0.0f;
	/// radians per second
	float m_fTurnSpeed = 8.0f;
	float m_fSpeed = 0.0f;
	float m_fWantedSpeed = 0.0f;
	/// how quickly the speed follows
	float m_fAcceleration = 12.0f;
	float m_fTime = 0.0f;
	/// how much of the desktop around it decides its color, in body units
	float m_fTintReach = 20.0f;
	/// what it turns to on a dark desktop, on top of getting paler
	SEColor m_PaleColor;
	float m_fPaleAmount = 0.0f;
	/// moves only when nothing asks it to stay
	bool m_bAtEdge = false;

private:
	float m_fHue = 0.0f;
	bool m_bHasTint = false;
};
