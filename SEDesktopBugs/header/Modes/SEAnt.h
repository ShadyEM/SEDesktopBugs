// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEAntSpecies.h>
#include <Modes/SEBodySprites.h>
#include <Modes/SECrawler.h>

class SEAnt;

struct SEAntSurroundings
{
	/// the ant to walk behind when marching; null for the first of a line
	const SEAnt* m_pLeader = nullptr;
	SEVec2 m_vPush;
	SEVec2 m_vGathering;
	float m_fGatheringRadius = 0.0f;
};

/// Walks, reacts to the mouse, and bites crumbs of pixels out of the desktop to carry them off.
class SEAnt : public SECrawler
{
public:
	void Initialize( const SECrawlerDesc* _pDesc );
	void Update( const SEModeContext* _pContext, const SEAntSurroundings* _pSurroundings, SEBodySprites* _pSprites );
	/// marks left on the desktop, drawn below every ant
	void DrawGround( SECanvas* _pCanvas ) const;
	void DrawBody( SECanvas* _pCanvas ) const;

	/// pixels per body unit; a garden ant is about 3.8 units long
	float GetScale() const
	{
		return m_Frame.m_fScale;
	}

private:
	enum class eSECrumbState
	{
		None,
		Carried,
		Dropped
	};

	static constexpr int s_iCrumbSize = 32;

	void ApplySettings( const SEModeContext* _pContext, SEBodySprites* _pSprites );
	/// turns the ant and decides how fast it wants to go
	void Steer( const SEModeContext* _pContext, const SEAntSurroundings* _pSurroundings );
	/// what it runs from, and how near that feels in pixels
	float FindThreat( const SEModeContext* _pContext, SEVec2* _pThreat ) const;
	void Wander( float _fDeltaTime );
	void TurnTowards( const SEVec2* _pTarget, float _fMaxTurn );
	void UpdatePauses( const SEModeContext* _pContext );
	void UpdateCrumb( const SEModeContext* _pContext );
	void TryBite( const SEModeContext* _pContext );
	void DropCrumb();
	float GetCrumbRadius() const;
	void DrawShadow( SECanvas* _pCanvas ) const;
	void DrawLegs( SECanvas* _pCanvas ) const;
	void DrawFace( SECanvas* _pCanvas ) const;
	void DrawSpines( SECanvas* _pCanvas ) const;
	void DrawWings( SECanvas* _pCanvas ) const;
	void DrawCrumb( SECanvas* _pCanvas ) const;
	SEVec2 GetJaws() const;

	const SEAntSpecies* m_pSpecies = nullptr;
	const SEBodySprite* m_pSprite = nullptr;
	const SEBodySprite* m_pWing = nullptr;
	float m_fTurnRate = 0.0f;
	float m_fTurnTimer = 0.0f;
	/// this ant beside others of its type
	float m_fSpeedVariation = 1.0f;
	float m_fCruiseSpeed = 11.0f;
	float m_fPauseTimer = 0.0f;
	bool m_bFleeing = false;

	eSECrumbState m_eCrumbState = eSECrumbState::None;
	uint32 m_CrumbPixels[ s_iCrumbSize * s_iCrumbSize ] = {};
	SEVec2 m_vHole;
	SEVec2 m_vCrumb;
	float m_fCrumbAngle = 0.0f;
	float m_fCrumbTimer = 0.0f;
	/// the crumb keeps the size it was bitten at
	float m_fCrumbRadius = 0.0f;
	float m_fBiteTimer = 0.0f;
};
