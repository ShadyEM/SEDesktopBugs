// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <algorithm>
#include <cmath>
#include <Core/SETypes.h>

/// One lamp for everything on the desktop, above and to the upper left like the shadows of windows and icons.
namespace SEShading
{
	static constexpr float s_fLightX = -0.42f;
	static constexpr float s_fLightY = -0.58f;
	static constexpr float s_fLightZ = 0.70f;
	/// halfway between the lamp and the viewer
	static constexpr float s_fHalfX = -0.228f;
	static constexpr float s_fHalfY = -0.315f;
	static constexpr float s_fHalfZ = 0.922f;

	/// _pNormal points right, down and out of the screen
	inline SEColor Light( const SEColor* _pAlbedo, const SEVec3* _pNormal, float _fGloss )
	{
		const float fDiffuse = (std::max)( 0.0f, _pNormal->x * s_fLightX + _pNormal->y * s_fLightY + _pNormal->z * s_fLightZ );
		float fShine = (std::max)( 0.0f, _pNormal->x * s_fHalfX + _pNormal->y * s_fHalfY + _pNormal->z * s_fHalfZ );
		// to the 32nd power
		fShine *= fShine;
		fShine *= fShine;
		fShine *= fShine;
		fShine *= fShine;
		fShine *= fShine;
		const float fEdge = 1.0f - _pNormal->z;
		const float fShade = 0.34f + 0.92f * fDiffuse;
		const float fAdd = _fGloss * ( 0.62f * fShine + 0.10f * fEdge * fEdge );
		return { (std::min)( 1.0f, _pAlbedo->r * fShade + fAdd ), (std::min)( 1.0f, _pAlbedo->g * fShade + fAdd ),
			(std::min)( 1.0f, _pAlbedo->b * fShade + fAdd ), _pAlbedo->a };
	}
}
