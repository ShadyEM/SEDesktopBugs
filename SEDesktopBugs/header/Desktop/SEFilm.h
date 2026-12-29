// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERect.h>
#include <Core/SETypes.h>

/// A stroke of liquid from one point to another. Pixels.
struct SEFilmStrokeDesc
{
	SEVec2 m_vStart;
	SEVec2 m_vEnd;
	float m_fStartRadius = 1.0f;
	float m_fEndRadius = 1.0f;
	/// how thick it lies in the middle
	float m_fHeight = 1.0f;
	/// 0 has a smooth outline, 1 a torn one
	float m_fRagged = 0.0f;
	/// 0 covers everything, 1 leaves much of it dry, like a hand that is not wet all over
	float m_fPatchy = 0.0f;
};

struct SEFilmAgeDesc
{
	/// seconds since this tile was aged last
	float m_fTime = 0.0f;
	/// seconds until fresh liquid is dry
	float m_fDryTime = 1.0f;
	/// pixels per second that wet liquid gets thinner, and dry liquid flakes off
	float m_fEvaporation = 0.0f;
	float m_fFlaking = 0.0f;
};

/// How thick a liquid lies on each pixel of the screen, and how fresh it still is. Kept in tiles
/// like those of SECanvas, so that dry and unchanged parts cost nothing.
class SEFilm
{
public:
	void Resize( int _iWidth, int _iHeight );
	void AddStroke( const SEFilmStrokeDesc* _pDesc );
	/// takes everything within the radius of a line away
	void Wipe( const SEFilmStrokeDesc* _pDesc );
	void Clear( const RECT* _pRect );
	/// takes along what lies on a window that moved
	void Move( const RECT* _pFrom, int _iX, int _iY );
	void AgeTile( int _iTile, const SEFilmAgeDesc* _pDesc );

	/// marks where a drop is about to be drawn
	void Touch( const RECT* _pRect );
	void ForgetChanges();

	/// the part of a tile that changed, empty if nothing did
	const RECT* GetChanged( int _iTile ) const
	{
		return &m_Changed[ _iTile ];
	}

	bool IsWet( int _iTile ) const
	{
		return m_Wet[ _iTile ] != 0;
	}

	int GetTileCount() const
	{
		return static_cast<int>( m_Wet.size() );
	}

	int GetTilesX() const
	{
		return m_iTilesX;
	}

	/// 0 beside the screen
	float GetHeight( int _iX, int _iY ) const
	{
		const bool bInside = _iX >= 0 && _iY >= 0 && _iX < m_iWidth && _iY < m_iHeight;
		return bInside ? m_Heights[ static_cast<size_t>( _iY ) * m_iWidth + _iX ] : 0.0f;
	}

	/// 1 is wet, 0 is dry
	float GetFreshness( int _iX, int _iY ) const
	{
		return m_Freshness[ static_cast<size_t>( _iY ) * m_iWidth + _iX ];
	}

private:
	std::vector<float> m_Heights;
	std::vector<float> m_Freshness;
	std::vector<RECT> m_Changed;
	std::vector<byte> m_Wet;
	int m_iWidth = 0;
	int m_iHeight = 0;
	int m_iTilesX = 0;
};
