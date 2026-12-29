// Copyright Split-E, LLC. All Rights Reserved.
#pragma once

struct SEPlaySoundDesc
{
	int m_iSound = 0;
	float m_fVolume = 1.0f;
	/// 2 is an octave higher, and shorter
	float m_fPitch = 1.0f;
	/// -1 comes from the left, 1 from the right
	float m_fPan = 0.0f;
};
