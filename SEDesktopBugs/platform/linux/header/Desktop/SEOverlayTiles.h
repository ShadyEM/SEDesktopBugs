// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <atomic>
#include <cstddef>
#include <memory>
#include <Core/SETypes.h>

/// Where the overlay has something on it, in tiles, so that the capture never takes that for the desktop.
/// Written by the bugs' thread, read by that of the capture.
class SEOverlayTiles
{
public:
	static constexpr int s_iTileSize = 64;
	static constexpr uint64 s_uiShownNow = ~static_cast<uint64>( 0 );

	void Resize( int _iWidth, int _iHeight )
	{
		m_iTilesX = ( _iWidth + s_iTileSize - 1 ) / s_iTileSize;
		m_iTilesY = ( _iHeight + s_iTileSize - 1 ) / s_iTileSize;
		// all zero: nothing was ever there
		m_pTimes = std::make_unique<std::atomic<uint64>[]>( static_cast<size_t>( m_iTilesX ) * m_iTilesY );
	}

	/// milliseconds when it was last drawn on, or s_uiShownNow
	std::atomic<uint64>* Get( int _iTileX, int _iTileY ) const
	{
		return &m_pTimes[ static_cast<size_t>( _iTileY ) * m_iTilesX + _iTileX ];
	}

private:
	std::unique_ptr<std::atomic<uint64>[]> m_pTimes;
	int m_iTilesX = 0;
	int m_iTilesY = 0;
};
