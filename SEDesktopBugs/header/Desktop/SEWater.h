// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SETypes.h>

struct SESplashDesc
{
	SEVec2 m_vCenter;
	/// pixels
	float m_fRadius = 0.0f;
	/// how fast the middle is pushed, in height per second; positive goes down first
	float m_fPush = 0.0f;
};

/// Waves on a pool as large as the desktop, worked out on a coarse grid. Heights are in pixels at 96 DPI, 0 is calm.
class SEWater
{
public:
	void Initialize( int _iWidth, int _iHeight, float _fDpiScale );
	void Update( float _fDeltaTime );
	/// the water that goes down in the middle comes up around it, so the pool never gains or loses any
	void Splash( const SESplashDesc* _pDesc );

	float GetHeight( const SEVec2* _pAt ) const;
	/// how much the height grows for each pixel to the right and down
	SEVec2 GetSlope( const SEVec2* _pAt ) const;

	bool IsFor( int _iWidth, int _iHeight ) const
	{
		return m_iForWidth == _iWidth && m_iForHeight == _iHeight;
	}

	/// one row after the other
	const std::vector<float>* GetHeights() const
	{
		return &m_Heights;
	}

	int GetColumns() const
	{
		return m_iColumns;
	}

	int GetRows() const
	{
		return m_iRows;
	}

	/// pixels from one height to the next
	float GetCell() const
	{
		return m_fCell;
	}

	float GetTime() const
	{
		return m_fTime;
	}

private:
	void Step();

	std::vector<float> m_Heights;
	/// height per step
	std::vector<float> m_Speeds;
	int m_iColumns = 0;
	int m_iRows = 0;
	int m_iForWidth = 0;
	int m_iForHeight = 0;
	float m_fCell = 4.0f;
	float m_fDpiScale = 1.0f;
	/// not yet simulated
	float m_fOwed = 0.0f;
	float m_fTime = 0.0f;
};
