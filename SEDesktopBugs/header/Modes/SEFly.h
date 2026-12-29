// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEBodySprites.h>
#include <Modes/SECrawler.h>
#include <Modes/SEFlySpecies.h>

enum eSEFlyMovement : int
{
	eSEFlyMovement_Anywhere,
	eSEFlyMovement_Circle,
	eSEFlyMovement_Group
};

/// Sits, walks in short bursts and rubs its legs, then is off again: zigzagging through the air to a
/// new place. Leaves when the mouse comes near or when its window moves.
class SEFly : public SECrawler
{
public:
	void Initialize( const SECrawlerDesc* _pDesc );
	void Arrive();
	void Squash();
	void Update( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, SEBodySprites* _pSprites );
	void Draw( SECanvas* _pCanvas ) const;

	/// pixels it keeps free around itself
	float GetRoom() const
	{
		return IsFlying() ? 0.0f : 6.0f * m_Frame.m_fScale;
	}

	bool IsFlying() const
	{
		return m_eState == eSEState::Fly;
	}

private:
	enum class eSEState
	{
		Rest,
		Walk,
		RubFront,
		RubHind,
		Fly
	};

	void Decide( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings );
	/// true when something makes it leave at once
	bool IsStartled( const SEModeContext* _pContext );
	void TakeOff( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, bool _bAfraid );
	void Steer( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings );
	void PickTarget( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings );
	/// a leg as it is drawn: one of a pair that is being rubbed leaves the ground
	SELegPose GetPose( int _iLeg ) const;
	void DrawShadow( SECanvas* _pCanvas ) const;
	void DrawLegs( SECanvas* _pCanvas ) const;
	void DrawHairs( SECanvas* _pCanvas ) const;
	void DrawWings( SECanvas* _pCanvas ) const;

	const SEFlySpecies* m_pSpecies = nullptr;
	const SEBodySprite* m_pSprite = nullptr;
	const SEBodySprite* m_pWing = nullptr;
	eSEState m_eState = eSEState::Rest;
	float m_fStateTimer = 0.0f;
	/// 0 on the ground, 1 as high as it gets
	float m_fHeight = 0.0f;
	float m_fSteerTimer = 0.0f;
	float m_fOrbit = 0.0f;
	bool m_bLanding = false;
	SEVec2 m_vTarget;
	/// how far the front and hind legs have come together
	float m_fRubFront = 0.0f;
	float m_fRubHind = 0.0f;
	SEActiveWindow m_LastWindow;
	SEVec2 m_vLastCursor;
};
