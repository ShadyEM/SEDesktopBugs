// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <vector>
#include <Core/SERect.h>
#include <Desktop/SEDesktopPixels.h>
#include <Desktop/SEOverlayTiles.h>

struct SECaptureDesc
{
	/// an X window that is left out: the overlay, which must not be on the screen yet
	unsigned long m_uiHiddenWindow = 0;
	/// the monitor, in pixels of the X screen
	RECT m_Bounds = {};
	const SEOverlayTiles* m_pTiles = nullptr;
};

/// Live CPU copy of one monitor. X11 cannot leave a window out of a screenshot, so this puts the picture together
/// from the other windows, on a thread of its own. What belongs to no window ( the wallpaper, and the panels that
/// GNOME draws itself ) is read from the screen, but only where the overlay had nothing.
class SEDesktopCapture : public SEDesktopPixels
{
public:
	SEDesktopCapture();
	~SEDesktopCapture();

	/// waits for the first look at the screen
	void Initialize( const SECaptureDesc* _pDesc );
	void Shutdown();
	/// call once per frame; never waits
	void Update();

private:
	struct SEReader;

	std::unique_ptr<SEReader> m_pReader;
};
