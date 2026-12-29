// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERandom.h>
#include <Desktop/SECanvas.h>
#include <Desktop/SEFilm.h>
#include <Modes/SEMode.h>

enum eSEBloodType : int
{
	eSEBloodType_Drips,
	eSEBloodType_Splats,
	eSEBloodType_Spray,
	eSEBloodType_Hands,
	eSEBloodType_Smears,
	eSEBloodType_Windows,
	eSEBloodType_Count
};

enum eSERainType : int
{
	eSERainType_Drizzle,
	eSERainType_Running,
	eSERainType_Heavy,
	eSERainType_Count
};

/// Blood or rain on the screen as if on glass. Drops run down, slow and quick by turns, take in what is in
/// their way and leave trails; at the lower edge of the window the user works in they gather and fall.
class SELiquid : public SEMode
{
public:
	static const wchar_t* GetTypeName( bool _bWater, int _iType );

	void Initialize( uint32 _uiSeed, bool _bWater );
	void Update( const SEModeContext* _pContext ) override;
	/// what comes out of a bug; only after the first Update
	void Splash( const SEHit* _pFrom );
	bool IsDry() const;
	/// everything is on the layer
	void Draw( SECanvas* ) const override
	{
	}

	const SECanvas* GetLayer() const override
	{
		return &m_Layer;
	}

private:
	enum class eSEDropState
	{
		Swell,
		Run,
		Hang,
		Fall
	};

	struct SEDrop
	{
		SEVec2 m_vPosition;
		SEVec2 m_vVelocity;
		eSEDropState m_eState = eSEDropState::Run;
		/// pixels
		float m_fRadius = 5.0f;
		float m_fFullRadius = 5.0f;
		/// radius lost for each pixel of the way
		float m_fLoss = 0.004f;
		float m_fTimer = 0.0f;
		/// where a falling drop hits
		float m_fFloor = 0.0f;
		/// makes each one stop and wander at its own times
		float m_fPhase = 0.0f;
	};

	void StartOver( const SEModeContext* _pContext );
	void FollowWindow( const SEModeContext* _pContext );
	void UseMouse( const SEModeContext* _pContext );
	void MakeMess( const SEModeContext* _pContext );
	void AddDrop( const SEVec2* _pPosition, float _fRadius, eSEDropState _eState );
	void AddSpot( const SEVec2* _pPosition, float _fRadius, float _fHeight );
	/// an uneven row of lumps along an edge, where liquid gathers
	void AddSeam( const SEVec2* _pPosition, float _fRadius );
	/// a blot with rays and spots around it, from which drops run
	void AddSplat( const SEVec2* _pPosition, float _fRadius );
	void AddSpray( const SEModeContext* _pContext );
	void AddHand( const SEVec2* _pPosition );
	void AddSmear( const SEVec2* _pPosition );
	/// false when it is gone
	bool UpdateDrop( const SEModeContext* _pContext, SEDrop* _pDrop );
	void RunDrop( const SEModeContext* _pContext, SEDrop* _pDrop );
	void MergeDrops();
	void Age( const SEModeContext* _pContext );
	void Paint( const SEModeContext* _pContext );
	void PaintTile( const SEModeContext* _pContext, int _iTile );
	SEColor GetBloodColor( const SEModeContext* _pContext, const struct SEFilmPoint* _pPoint ) const;
	SEColor GetWaterColor( const SEModeContext* _pContext, const struct SEFilmPoint* _pPoint ) const;
	/// what the settings make of the liquid, for one place
	SEColor GetBaseColor( const SEModeContext* _pContext, int _iX, int _iY ) const;
	static RECT GetArea( const SEDrop* _pDrop );

	SERandom m_Random;
	SEFilm m_Film;
	SECanvas m_Layer;
	std::vector<SEDrop> m_Drops;
	bool m_bWater = false;
	/// pixels for each pixel at 96 DPI and normal size
	float m_fScale = 1.0f;
	float m_fTime = 0.0f;
	float m_fMessTimer = 0.0f;
	int m_iNextTile = 0;
	float m_fTilesOwed = 0.0f;
	SEActiveWindow m_LastWindow;
	SEVec2 m_vLastCursor;
};
