// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <Desktop/SEDesktopPixels.h>

/// Live CPU copy of one monitor through DXGI desktop duplication. Only changed regions are read back.
class SEDesktopCapture : public SEDesktopPixels
{
public:
	bool Initialize( ID3D11Device* _pDevice, IDXGIOutput1* _pOutput );
	/// call once per frame; never waits for the GPU
	void Update();

	/// also keeps a copy on the GPU that is as new as every frame, with mips, for the material
	bool SetLive( bool _bLive );

	/// null while there is no picture that can be trusted to be what is on the screen now
	ID3D11ShaderResourceView* GetLiveView() const
	{
		return m_bLive && m_bLiveReady && m_pDuplication != nullptr ? m_pLiveView.Get() : nullptr;
	}

	/// goes up whenever the live copy changes
	uint32 GetLiveVersion() const
	{
		return m_uiLiveVersion;
	}

	/// when the live picture was put on the screen, by QueryPerformanceCounter
	int64_t GetLiveTime() const
	{
		return m_iLiveTime;
	}

private:
	/// video or a game changes the whole screen every frame, and reading that back is the main cost
	static constexpr uint64 s_uiAcquireInterval = 100;
	/// more changed rectangles than this are read back as one
	static constexpr size_t s_uiMostRects = 64;

	void OpenDuplication();
	void ReadPendingRects();
	/// sends m_ChangedRects of the picture on their way to the CPU
	void ReadBack( ID3D11Texture2D* _pSource );
	/// adds to m_ChangedRects
	void CollectChangedRects( const DXGI_OUTDUPL_FRAME_INFO* _pInfo );

	Microsoft::WRL::ComPtr<ID3D11Device> m_pDevice;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_pContext;
	Microsoft::WRL::ComPtr<IDXGIOutput1> m_pOutput;
	Microsoft::WRL::ComPtr<IDXGIOutputDuplication> m_pDuplication;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pStaging;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pLive;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pLiveView;
	/// changed since the last read back
	std::vector<RECT> m_ChangedRects;
	/// on their way from the GPU
	std::vector<RECT> m_PendingRects;
	std::vector<byte> m_Metadata;
	uint64 m_uiNextOpenTime = 0;
	uint64 m_uiNextAcquireTime = 0;
	bool m_bNeedsFullCopy = true;
	bool m_bLive = false;
	bool m_bLiveReady = false;
	uint32 m_uiLiveVersion = 0;
	int64_t m_iLiveTime = 0;
};
