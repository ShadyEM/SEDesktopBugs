// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEBodySprites.h>
#include <Modes/SECockroachSpecies.h>
#include <Modes/SECrawler.h>

enum eSECockroachMovement : int
{
	eSECockroachMovement_Edges,
	eSECockroachMovement_Wander,
	eSECockroachMovement_Group,
	eSECockroachMovement_Count
};

/// Dashes, freezes and feels around. Likes the dark, and crawls under the window the user works in;
/// when that window moves or closes, it panics.
class SECockroach : public SECrawler
{
public:
	void Initialize( const SECrawlerDesc* _pDesc );
	void Update( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, SEBodySprites* _pSprites );
	void Draw( SECanvas* _pCanvas ) const;
	void Squash();

	/// pixels it keeps free around itself
	float GetRoom() const
	{
		return 9.0f * m_Frame.m_fScale;
	}

private:
	enum class eSEState
	{
		Freeze,
		Creep,
		Dash
	};

	void Decide( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings );
	void UpdateFear( const SEModeContext* _pContext );
	void UpdateHiding( const SEModeContext* _pContext, const SEVec2* _pOldPosition );
	void HeadForWindow( const SEModeContext* _pContext, bool _bInside );
	void DrawLegs( SECanvas* _pCanvas ) const;
	void DrawAntennae( SECanvas* _pCanvas ) const;

	const SECockroachSpecies* m_pSpecies = nullptr;
	const SEBodySprite* m_pSprite = nullptr;
	eSEState m_eState = eSEState::Freeze;
	float m_fStateTimer = 0.0f;
	/// seconds of blind running left
	float m_fPanic = 0.0f;
	bool m_bAfraid = false;

	/// the window it is under
	SEActiveWindow m_Hideout;
	SEActiveWindow m_LastWindow;
	float m_fHideTimer = 0.0f;
};
