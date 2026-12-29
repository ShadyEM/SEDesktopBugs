// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <cmath>
#include <vector>
#include <Core/SETypes.h>

class SECanvas;

struct SEHit
{
	SEVec2 m_vPosition;
	/// pixels
	float m_fRadius = 0.0f;
};

/// What passes between the user's tool and the bugs.
struct SEHunt
{
	/// a tool is in the user's hand, so the mouse does nothing else
	bool m_bArmed = false;
	/// where the tool strikes in this frame
	std::vector<SEHit> m_Hits;
	/// the bugs that were there
	std::vector<SEHit> m_Kills;
	/// a dead bug draws itself here once more
	SECanvas* m_pRemains = nullptr;

	bool IsHit( const SEHit* _pTarget ) const
	{
		for ( const SEHit& Hit : m_Hits )
		{
			if ( std::hypot( Hit.m_vPosition.x - _pTarget->m_vPosition.x, Hit.m_vPosition.y - _pTarget->m_vPosition.y ) < Hit.m_fRadius + _pTarget->m_fRadius )
			{
				return true;
			}
		}
		return false;
	}
};
