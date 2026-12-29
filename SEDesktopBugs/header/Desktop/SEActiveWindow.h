// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Core/SERect.h>
#include <Core/SETypes.h>

/// The window the user is working in, in canvas pixels: something to hang from and to hide under.
/// Not valid when it fills most of the screen or there is none.
struct SEActiveWindow
{
	bool m_bValid = false;
	uint64 m_uiId = 0;
	RECT m_Rect = {};

	/// whether a window that was the active one can still be seen; each system has its own in SEDesktop
	static bool IsShown( uint64 _uiId );

	bool Contains( const SEVec2* _pPoint ) const
	{
		return m_bValid && _pPoint->x >= m_Rect.left && _pPoint->x < m_Rect.right && _pPoint->y >= m_Rect.top && _pPoint->y < m_Rect.bottom;
	}
};
