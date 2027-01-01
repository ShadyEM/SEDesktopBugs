// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <vector>
#include <Desktop/SEActiveWindow.h>
#include <Desktop/SECanvas.h>
#include <Desktop/SEDesktopCapture.h>
#include <Desktop/SEMouseInput.h>
#include <Desktop/SEWater.h>
#include <Modes/SEBugsSettings.h>
#include <Modes/SEToyShapes.h>

/// The primary monitor as pixels: read what is on it through GetCapture, draw over it through GetCanvas.
/// Belongs to the bugs' thread, which has its own connection to the X server.
class SEDesktop
{
public:
	SEDesktop();
	~SEDesktop();

	bool Initialize();
	void Shutdown();

	/// refreshes the captured pixels and clears the canvas
	void BeginFrame();
	/// shows the canvas and waits for the next frame; false when the desktop must be initialized again
	bool EndFrame();

	/// does nothing: X11 shows every window in screenshots
	void SetRecordable( bool _bRecordable );
	/// does nothing: materials are only on Windows so far
	void SetMaterial( const SEMaterialSettings* )
	{
	}

	/// the same
	void SetWater( const SEWater*, const std::vector<SEToyPose>* )
	{
	}

	/// mouse position in canvas pixels
	SEVec2 GetCursor() const;
	/// the left one, wherever the click goes; as of the last BeginFrame
	static bool IsButtonDown();
	SEActiveWindow GetActiveWindow() const;
	/// keeps clicks from the windows below, and hides the pointer; what comes in is for TakeMouseInput
	void SetGrabbing( bool _bGrabbing );
	/// what came in since the last call
	SEMouseInput TakeMouseInput();

	SECanvas* GetCanvas()
	{
		return &m_Canvas;
	}

	const SEDesktopCapture* GetCapture() const
	{
		return &m_Capture;
	}

	float GetDpiScale() const
	{
		return m_fDpiScale;
	}

private:
	struct SEOverlay;

	void MarkTiles();

	SECanvas m_Canvas;
	SEDesktopCapture m_Capture;
	SEOverlayTiles m_Tiles;
	std::unique_ptr<SEOverlay> m_pOverlay;
	std::vector<RECT> m_DirtyRects;
	float m_fDpiScale = 1.0f;
	bool m_bGrabbing = false;
};
