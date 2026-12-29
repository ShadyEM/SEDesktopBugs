// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEMode.h>
#include <Sound/SESoundMaker.h>

struct SEPlayAtDesc
{
	int m_iSound = 0;
	/// where on the screen
	SEVec2 m_vPosition;
	float m_fVolume = 1.0f;
	float m_fPitch = 1.0f;
};

/// Small things that every creature needs.
namespace SECreatureTools
{
	static constexpr float s_fPi = 3.14159265f;

	float WrapAngle( float _fAngle );
	float Mix( float _fFrom, float _fTo, float _fAmount );
	/// 0 up to _fFrom, 1 from _fTo, smooth between them; also works with _fFrom above _fTo
	float SmoothStep( float _fFrom, float _fTo, float _fValue );
	/// smooth and always the same for the same place, from 0 to 1; changes over a distance of about 1
	float GetNoise( float _fX, float _fY );
	SEColor MixColors( const SEColor* _pFrom, const SEColor* _pTo, float _fAmount );
	/// fully saturated; the hue goes round once from 0 to 1
	SEColor GetHueColor( float _fHue );
	SEColor GetCustomColor( const SECreatureSettings* _pSettings );
	float GetLuminance( const SEColor* _pColor );
	/// the average of the desktop around a point, or a neutral color where the desktop cannot be seen
	SEColor GetColorBehind( const SEModeContext* _pContext, const SEVec2* _pPosition, float _fReach );
	/// does nothing in the preview
	void PlayAt( const SEModeContext* _pContext, const SEPlayAtDesc* _pDesc );
	/// creatures take turns through the types that are on
	int PickType( int _iTypes, int _iIndex );
}
