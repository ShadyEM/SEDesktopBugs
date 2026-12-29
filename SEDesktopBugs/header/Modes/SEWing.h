// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SEBodySprite.h>

/// A clear wing with veins. The hinge is at 0, x runs to the tip and the front edge is where y is negative.
struct SEWing
{
	float m_fLength = 1.0f;
	float m_fWidth = 0.4f;
	/// the veins of a fly, otherwise those of an ant
	bool m_bFly = false;
	SEColor m_Membrane = { 0.80f, 0.82f, 0.84f, 0.26f };
	SEColor m_Vein = { 0.30f, 0.20f, 0.12f, 0.85f };

	/// an SEBodySurface for an SEWing
	static SEBodyPoint GetSurface( const void* _pWing, float _fX, float _fY );
	void Describe( SEBuildBodySpriteDesc* _pDesc ) const;
};
