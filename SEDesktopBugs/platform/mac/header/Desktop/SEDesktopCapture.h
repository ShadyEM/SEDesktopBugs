// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <Desktop/SEDesktopPixels.h>

struct SECaptureDesc
{
	/// a CGDirectDisplayID
	uint32 m_uiDisplay = 0;
	/// a CGWindowID that is left out: the overlay
	uint32 m_uiHiddenWindow = 0;
	int m_iWidth = 0;
	int m_iHeight = 0;
};

/// Live CPU copy of one display through ScreenCaptureKit. Never ready unless the user allows screen recording,
/// and the creatures do without it then.
class SEDesktopCapture : public SEDesktopPixels
{
public:
	SEDesktopCapture();
	~SEDesktopCapture();

	void Initialize( const SECaptureDesc* _pDesc );
	void Shutdown();
	/// call once per frame; never waits
	void Update();

	static bool IsAllowed();

private:
	struct SEStream;

	std::shared_ptr<SEStream> m_pStream;
	SECaptureDesc m_Desc;
	uint64 m_uiNextOpenTime = 0;
};
