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

/// The main display as pixels: read what is on it through GetCapture, draw over it through GetCanvas.
/// Belongs to the bugs' thread. What macOS only allows on the main thread is handed over to it, so that one has to
/// keep answering; see SEBugsThread::Join.
class SEDesktop
{
public:
	SEDesktop();
	~SEDesktop();

	bool Initialize();
	void Shutdown();

	/// refreshes the captured pixels and clears the canvas
	void BeginFrame();
	/// shows the canvas and waits for the display; false when the desktop must be initialized again
	bool EndFrame();

	/// shown in screenshots and recordings, where macOS leaves that to us; our own capture never sees it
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
	/// the left one, wherever the click goes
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

	/// pixels per point: 2 on a Retina display
	float GetDpiScale() const
	{
		return m_fDpiScale;
	}

private:
	struct SEOverlay;

	bool CreateOverlay();

	SECanvas m_Canvas;
	SEDesktopCapture m_Capture;
	std::unique_ptr<SEOverlay> m_pOverlay;
	std::vector<RECT> m_DirtyRects;
	float m_fDpiScale = 1.0f;
	bool m_bGrabbing = false;
	bool m_bRecordable = false;
	/// the display did not take the last frame
	bool m_bUnseen = false;
};
