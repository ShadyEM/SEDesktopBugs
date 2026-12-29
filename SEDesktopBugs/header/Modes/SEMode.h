// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Desktop/SEActiveWindow.h>
#include <Modes/SEBugsSettings.h>
#include <Modes/SEHunt.h>

class SECanvas;
class SEDesktopPixels;
class SESounds;

/// Those of one kind that can be eaten.
struct SEPrey
{
	std::vector<SEVec2> m_Places;
	/// indices into m_Places
	std::vector<size_t> m_Caught;
};

/// What creatures of different kinds know of each other when they are out together.
struct SEWildlife
{
	SEPrey m_Ants;
	SEPrey m_Flies;
	std::vector<SEVec2> m_Spiders;
};

struct SEModeContext
{
	const SEBugsSettings* m_pAllSettings = nullptr;
	/// for the creatures of one kind; SETogether sets it for each of its parts
	const SECreatureSettings* m_pSettings = nullptr;
	/// live desktop pixels; null in the settings window's preview
	const SEDesktopPixels* m_pCapture = nullptr;
	SEVec2 m_vCursor;
	/// the left mouse button, also when the click goes to a window
	bool m_bButtonDown = false;
	SEActiveWindow m_ActiveWindow;
	/// null when there is only one kind
	SEWildlife* m_pWildlife = nullptr;
	/// null in the preview
	SEHunt* m_pHunt = nullptr;
	/// null in the preview, which makes no noise
	SESounds* m_pSounds = nullptr;
	float m_fWidth = 0.0f;
	float m_fHeight = 0.0f;
	float m_fDpiScale = 1.0f;
	float m_fDeltaTime = 0.0f;

	/// the user holds a tool, so the mouse means nothing else
	bool IsArmed() const
	{
		return m_pHunt != nullptr && m_pHunt->m_bArmed;
	}
};

/// Something that lives on the desktop.
class SEMode
{
public:
	virtual ~SEMode() = default;
	virtual void Update( const SEModeContext* _pContext ) = 0;
	virtual void Draw( SECanvas* _pCanvas ) const = 0;

	/// what stays from one frame to the next and is shown under what Draw adds; null when there is nothing
	virtual const SECanvas* GetLayer() const
	{
		return nullptr;
	}
};
