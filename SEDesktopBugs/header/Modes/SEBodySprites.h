// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <algorithm>
#include <cmath>
#include <Desktop/SEBodySprite.h>
#include <Modes/SEBugsSettings.h>

/// The bodies of one kind of creature, and wings if it has them, worked out again when the size changes.
class SEBodySprites
{
public:
	/// add this to a type for its wing
	static constexpr int s_iWings = SECreatureSettings::s_iMaxTypes;

	/// m_fTexelsPerUnit of the description is how large it will be drawn
	const SEBodySprite* Get( int _iSprite, const SEBuildBodySpriteDesc* _pDesc )
	{
		// beyond this, more texels take long to work out and show no more
		static constexpr float s_fMostTexels = 1100.0f;
		SEBuildBodySpriteDesc Desc = *_pDesc;
		Desc.m_fTexelsPerUnit = std::clamp( Desc.m_fTexelsPerUnit, 0.5f, s_fMostTexels / ( Desc.m_fFront - Desc.m_fBack ) );
		if ( std::fabs( Desc.m_fTexelsPerUnit - m_fTexelsPerUnit[ _iSprite ] ) > 0.02f * Desc.m_fTexelsPerUnit )
		{
			m_fTexelsPerUnit[ _iSprite ] = Desc.m_fTexelsPerUnit;
			m_Sprites[ _iSprite ].Build( &Desc );
		}
		return &m_Sprites[ _iSprite ];
	}

private:
	SEBodySprite m_Sprites[ 2 * s_iWings ];
	float m_fTexelsPerUnit[ 2 * s_iWings ] = {};
};
