// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <vector>
#include <Core/SERandom.h>
#include <Desktop/SEMouseInput.h>
#include <Modes/SECracks.h>
#include <Modes/SEHunt.h>
#include <Modes/SELiquid.h>
#include <Modes/SEToolShapes.h>

/// The hammer, the drill and the electric racket, and the damage they do on top of any mode: broken glass,
/// and what is left of the bugs. Once the tool is away the desktop mends.
class SEToolbox
{
public:
	void Initialize( uint32 _uiSeed );
	/// an eSETool
	void Take( const SEModeContext* _pContext, int _iTool );
	/// moves the tool and finds out what it hits; before the mode is updated
	void Update( const SEModeContext* _pContext, const SEMouseInput* _pInput );
	/// breaks the glass and cleans up after the bugs that the mode found dead; after the mode was updated
	void DoDamage( const SEModeContext* _pContext );
	void AddLayers( std::vector<const SECanvas*>* _pLayers ) const;
	void Draw( SECanvas* _pCanvas ) const;

	SEHunt* GetHunt()
	{
		return &m_Hunt;
	}

private:
	/// where the racket got one
	struct SEZap
	{
		SEVec2 m_vPosition;
		float m_fRadius = 0.0f;
		float m_fAge = 0.0f;
	};

	struct SESpark
	{
		SEVec2 m_vPosition;
		SEVec2 m_vVelocity;
		float m_fAge = 0.0f;
		float m_fLife = 0.0f;
	};

	void SwingHammer( const SEModeContext* _pContext, const SEMouseInput* _pInput );
	void RunDrill( const SEModeContext* _pContext, const SEMouseInput* _pInput );
	void RunRacket( const SEModeContext* _pContext, const SEMouseInput* _pInput );
	void Zap( const SEModeContext* _pContext, const SEHit* _pKill );
	void UpdateZaps( float _fDeltaTime );
	void OpenWounds( const SEModeContext* _pContext );
	void DrawMark( SECanvas* _pCanvas ) const;
	void DrawZaps( SECanvas* _pCanvas ) const;
	void DrawCharge( SECanvas* _pCanvas ) const;
	/// a small bolt of lightning, another one for each _fSeed
	void DrawArc( SECanvas* _pCanvas, const SEVec2* _pFrom, const SEVec2* _pTo, float _fSeed ) const;
	/// turned about the hand, so that what strikes comes down flat on the pointer
	SESolidPose GetSwungPose( const SEVec2* _pHand, float _fAngle, float _fLift ) const;
	SESolidPose GetDrillPose() const;

	SEHunt m_Hunt;
	SERandom m_Random;
	int m_iTool = eSETool_None;
	/// of the tool in hand
	SESolid m_Solid;
	std::unique_ptr<SESolidPainter> m_pPainter;
	/// where the user looks from: straight in front of the middle of the screen
	SEVec3 m_vEye;
	SEVec2 m_vPosition;
	SEVec2 m_vLastPosition;
	/// pixels per unit of the shapes
	float m_fScale = 1.0f;
	float m_fTime = 0.0f;

	/// seconds since the hammer began to come down; negative while it is up
	float m_fSwing = -1.0f;
	bool m_bStruck = false;
	/// a click that came while it was still on its way
	bool m_bAgain = false;
	/// 0 on the glass, 1 held up
	float m_fRaise = 1.0f;

	/// 0 stands still, 1 is full speed
	float m_fSpin = 0.0f;
	float m_fTurn = 0.0f;
	bool m_bDrilling = false;
	/// 0 is held off the glass, 1 is in it; for the racket 1 is flat on it
	float m_fPush = 0.0f;
	float m_fCrackTimer = 0.0f;

	/// the racket has current, and is down
	bool m_bCharged = false;
	/// seconds that a short click keeps it down
	float m_fSwat = 0.0f;
	std::vector<SEZap> m_Zaps;
	std::vector<SESpark> m_Sparks;

	/// only there while there is any damage
	std::unique_ptr<SECracks> m_pCracks;
	std::unique_ptr<SELiquid> m_pGuts;
	std::unique_ptr<SECanvas> m_pRemains;
	float m_fFadeTimer = 0.0f;
	/// since the last kill
	float m_fCleanTime = 0.0f;
	SECreatureSettings m_CrackSettings;
	SECreatureSettings m_GutsSettings;
};
