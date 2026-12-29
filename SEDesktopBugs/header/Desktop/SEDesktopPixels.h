// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SETypes.h>

struct SECopyPatchDesc
{
	int m_iX = 0;
	int m_iY = 0;
	int m_iSize = 0;
	uint32* m_pPixels = nullptr;
};

/// What is on the monitor, for the modes to read. SEDesktopCapture fills it, in its own way on each system.
class SEDesktopPixels
{
public:
	/// false until the first desktop image has arrived
	bool IsReady() const
	{
		return m_bReady;
	}

	/// opaque BGRA; coordinates clamp to the monitor
	uint32 GetPixel( int _iX, int _iY ) const;
	/// 0 is black, 1 is white
	float GetLuminance( int _iX, int _iY ) const;
	/// copies a _iSize square centered on the given pixel
	void CopyPatch( const SECopyPatchDesc* _pDesc ) const;

protected:
	std::vector<uint32> m_Pixels;
	int m_iWidth = 0;
	int m_iHeight = 0;
	bool m_bReady = false;
};
