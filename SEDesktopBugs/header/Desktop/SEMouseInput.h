// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Core/SETypes.h>

/// What the mouse did since the last frame, while the overlay has it.
struct SEMouseInput
{
	/// canvas pixels
	SEVec2 m_vPosition;
	bool m_bDown = false;
	/// presses of the left button
	int m_iPresses = 0;
	/// notches of the wheel
	int m_iWheel = 0;
	/// the right button or Esc
	bool m_bLetGo = false;
};
