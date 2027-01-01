// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERandom.h>
#include <Desktop/SEActiveWindow.h>
#include <Desktop/SEWater.h>
#include <Modes/SEToyShapes.h>

struct SEUpdatePoolDesc
{
	int m_iWidth = 0;
	int m_iHeight = 0;
	float m_fDpiScale = 1.0f;
	float m_fDeltaTime = 0.0f;
	SEVec2 m_vCursor;
	bool m_bButtonDown = false;
	bool m_bToys = false;
	SEActiveWindow m_ActiveWindow;
};

/// The desktop under water: what stirs it, and the toys that float on it.
class SEPool
{
public:
	void Initialize( uint32 _uiSeed );
	/// true when there was a splash to be heard
	bool Update( const SEUpdatePoolDesc* _pDesc );

	const SEWater* GetWater() const
	{
		return &m_Water;
	}

	/// how the toys lie since the last update
	const std::vector<SEToyPose>* GetPoses() const
	{
		return &m_Poses;
	}

private:
	struct SEToy
	{
		/// an eSEToy
		int m_iKind = 0;
		SEVec2 m_vPosition;
		SEVec2 m_vVelocity;
		/// above calm water, at 96 DPI
		float m_fHeight = 0.0f;
		float m_fRise = 0.0f;
		/// how far it leans to the right and down
		SEVec2 m_vLean;
		SEVec2 m_vLeanSpeed;
		float m_fHeading = 0.0f;
		float m_fSpin = 0.0f;
		float m_fRadius = 0.0f;
	};

	void AddToys( const SEUpdatePoolDesc* _pDesc );
	bool StirWithMouse( const SEUpdatePoolDesc* _pDesc );
	/// a window that is dragged pushes water in front of it
	void StirWithWindow( const SEUpdatePoolDesc* _pDesc );
	void MoveToy( const SEUpdatePoolDesc* _pDesc, SEToy* _pToy );
	SEToyPose GetPose( const SEToy* _pToy ) const;
	void KeepApart( const SEUpdatePoolDesc* _pDesc );

	SERandom m_Random;
	SEWater m_Water;
	std::vector<SEToy> m_Toys;
	std::vector<SEToyPose> m_Poses;
	SEVec2 m_vCursor;
	SEVec2 m_vCursorSpeed;
	SEActiveWindow m_Window;
	float m_fDpiScale = 1.0f;
	bool m_bStirred = false;
	bool m_bWasDown = false;
};
