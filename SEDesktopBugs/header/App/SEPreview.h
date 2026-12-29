// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <chrono>
#include <memory>
#include <vector>
#include <Desktop/SECanvas.h>
#include <Modes/SEMode.h>

struct SEStepPreviewDesc
{
	const SEBugsSettings* m_pSettings = nullptr;
	/// pixels of the preview
	SEVec2 m_vCursor;
	bool m_bButtonDown = false;
	float m_fDpiScale = 1.0f;
};

/// A few of the chosen creatures for the settings window, one of each type at least, so that every change can be seen there.
class SEPreview
{
public:
	void Resize( int _iWidth, int _iHeight );
	void Step( const SEStepPreviewDesc* _pDesc );
	/// opaque BGRA over a plain background, as many as GetWidth times GetHeight
	void CopyPixels( uint32* _pPixels ) const;

	int GetWidth() const
	{
		return m_Canvas.GetWidth();
	}

	int GetHeight() const
	{
		return m_Canvas.GetHeight();
	}

private:
	SECanvas m_Canvas;
	std::unique_ptr<SEMode> m_pMode;
	int m_iMode = -1;
	std::chrono::steady_clock::time_point m_LastStep;
};
