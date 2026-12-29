// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEBodySprites.h>
#include <Modes/SECrawler.h>
#include <Modes/SESpiderSpecies.h>

enum eSESpiderMovement : int
{
	eSESpiderMovement_Prowl,
	eSESpiderMovement_Lurk,
	eSESpiderMovement_Group,
	eSESpiderMovement_Count
};

/// Prowls in short walks between long waits, and lets itself down on a thread from the top of the
/// screen or from the window the user works in. Hunts ants when there are any.
class SESpider : public SECrawler
{
public:
	void Initialize( const SECrawlerDesc* _pDesc );
	void Update( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, SEBodySprites* _pSprites );
	void Draw( SECanvas* _pCanvas ) const;
	void Squash();

	/// pixels it keeps free around itself
	float GetRoom() const
	{
		return 12.0f * m_Frame.m_fScale;
	}

private:
	enum class eSEState
	{
		Wait,
		Walk,
		Run,
		Hop,
		ToThread,
		Lower,
		Dangle,
		Climb,
		Eat
	};

	void SetState( eSEState _eState, float _fTime );
	bool IsOnThread() const;
	void UpdateFear( const SEModeContext* _pContext );
	void Decide( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings );
	/// true while there is an ant worth going after
	bool Hunt( const SEModeContext* _pContext );
	/// leaves the thread and stands on the desktop
	void LetGo();
	void Hop( float _fDistance );
	void ChooseAnchor( const SEModeContext* _pContext );
	void FollowAnchor( const SEModeContext* _pContext );
	void MoveOnThread( const SEModeContext* _pContext );
	void DrawThread( SECanvas* _pCanvas ) const;
	void DrawLeg( SECanvas* _pCanvas, int _iLeg ) const;
	void DrawPalps( SECanvas* _pCanvas ) const;
	SEVec2 GetMouth() const;

	const SESpiderSpecies* m_pSpecies = nullptr;
	const SEBodySprite* m_pSprite = nullptr;
	eSEState m_eState = eSEState::Wait;
	float m_fStateTimer = 0.0f;
	bool m_bAfraid = false;
	float m_fHopTime = 0.0f;
	float m_fHopSpeed = 0.0f;
	/// body units above the desktop
	float m_fHeight = 0.0f;
	float m_fHunger = 0.0f;

	SEVec2 m_vAnchor;
	/// the window the thread hangs from; 0 is the top of the screen
	uint64 m_uiAnchorWindow = 0;
	SEVec2 m_vAnchorOnWindow;
	float m_fThreadTimer = 0.0f;
	/// pixels
	float m_fThreadLength = 0.0f;
	float m_fThreadGoal = 0.0f;
	/// the thread stays a moment after the spider has let go
	float m_fThreadFade = 0.0f;
	SEVec2 m_vThreadEnd;
};
