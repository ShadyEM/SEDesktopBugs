// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERandom.h>
#include <Desktop/SECanvas.h>
#include <Modes/SEMode.h>

enum eSECrackType : int
{
	eSECrackType_Shatter,
	eSECrackType_Long,
	eSECrackType_Bullet,
	eSECrackType_Count
};

enum eSECrackMovement : int
{
	eSECrackMovement_Anywhere,
	eSECrackMovement_Edges,
	eSECrackMovement_Spread,
	eSECrackMovement_Count
};

struct SEBreakDesc
{
	SEVec2 m_vCenter;
	/// an eSECrackType
	int m_iType = eSECrackType_Shatter;
	float m_fSize = 1.0f;
};

/// Breaks the desktop like a sheet of glass: blows leave cracks that creep outwards, the pieces between
/// them fall out one by one, and when nothing is left to break it mends and starts over.
class SECracks : public SEMode
{
public:
	static const wchar_t* GetTypeName( int _iType );

	void Initialize( uint32 _uiSeed );
	void Update( const SEModeContext* _pContext ) override;
	/// one more blow; only after the first Update
	void Break( const SEModeContext* _pContext, const SEBreakDesc* _pDesc );
	/// grinds everything along a line away
	void Cut( const SEModeContext* _pContext, const SEDrawCapsuleDesc* _pDesc );
	void Draw( SECanvas* _pCanvas ) const override;

	const SECanvas* GetLayer() const override
	{
		return &m_Layer;
	}

	/// nothing is broken, or it has mended
	bool IsWhole() const
	{
		return m_iStrikes == 0 && m_Splinters.empty();
	}

private:
	/// points on a crack between one ring and the next
	static constexpr int s_iSteps = 4;
	/// corners of the crack from one ray to the next
	static constexpr int s_iKinks = 3;

	struct SECell
	{
		bool m_bCracked = false;
		bool m_bGone = false;
		/// seconds until it falls out; negative stays
		float m_fFallTimer = -1.0f;
		/// how the piece catches the light, from dark to bright
		float m_fGlint = 0.0f;
	};

	/// One blow: cracks that run outwards, joined by rings into pieces.
	struct SEBlow
	{
		int m_iRays = 0;
		int m_iRings = 0;
		float m_fWidth = 1.0f;
		/// m_iRings * s_iSteps + 1 points for each ray
		std::vector<SEVec2> m_Points;
		/// m_iRings + 1 for each ray: the kink in the ring between it and the next ray
		std::vector<SEVec2> m_Kinks;
		std::vector<bool> m_Joined;
		/// m_iRings for each ray
		std::vector<SECell> m_Cells;
		int m_iStep = 0;
		int m_iGoal = 0;
		float m_fStepTimer = 0.0f;
		float m_fPauseTimer = 0.0f;
	};

	/// A piece of the desktop on its way down.
	struct SEPiece
	{
		std::vector<uint32> m_Pixels;
		int m_iWidth = 0;
		int m_iHeight = 0;
		SEVec2 m_vPosition;
		SEVec2 m_vVelocity;
		float m_fAngle = 0.0f;
		float m_fSpin = 0.0f;
		float m_fTumble = 0.0f;
		float m_fTumbleSpeed = 0.0f;
	};

	struct SESplinter
	{
		SEVec2 m_vPosition;
		SEVec2 m_vVelocity;
		float m_fSize = 1.0f;
		float m_fLife = 1.0f;
	};

	void StartOver( const SEModeContext* _pContext );
	void UpdateStrikes( const SEModeContext* _pContext );
	void Strike( const SEModeContext* _pContext, const SEVec2* _pCenter );
	void AddSplinters( const SEVec2* _pFrom, int _iCount, float _fScale );
	SEVec2 PickPlace( const SEModeContext* _pContext );
	void Grow( const SEModeContext* _pContext, SEBlow* _pBlow );
	void ShowStep( const SEModeContext* _pContext, SEBlow* _pBlow );
	void UpdateCells( const SEModeContext* _pContext, SEBlow* _pBlow );
	void GetOutline( const SEBlow* _pBlow, int _iCell );
	void BreakOut( const SEModeContext* _pContext, SEBlow* _pBlow, int _iCell );
	void UpdateFalling( const SEModeContext* _pContext );
	void Mend( const SEModeContext* _pContext );
	void DrawLine( const SEModeContext* _pContext, const SEDrawCapsuleDesc* _pDesc );
	void DrawCrack( const SEModeContext* _pContext, const SEDrawCapsuleDesc* _pDesc );
	void DrawPiece( SECanvas* _pCanvas, const SEPiece* _pPiece ) const;
	SEColor GetHoleColor( const SEModeContext* _pContext, int _iX, int _iY ) const;
	SEColor GetCrackColor( const SEModeContext* _pContext, const SEVec2* _pPoint ) const;
	bool IsHole( int _iX, int _iY ) const;

	SERandom m_Random;
	/// the damage so far; only what is added to it has to be drawn again
	SECanvas m_Layer;
	std::vector<SEBlow> m_Blows;
	std::vector<SEPiece> m_Pieces;
	std::vector<SESplinter> m_Splinters;
	std::vector<SEVec2> m_Outline;
	SEVec2 m_vFirst;
	int m_iStrikes = 0;
	float m_fStrikeTimer = 0.4f;
	/// since there was nothing left to break
	float m_fDoneTime = 0.0f;
	int m_iMended = 0;
	bool m_bWasPressed = false;
};
