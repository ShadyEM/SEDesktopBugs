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

private:
	/// video or a game changes the whole screen every frame, and reading that back is the main cost
	static constexpr uint64 s_uiAcquireInterval = 100;

	void OpenDuplication();
	void ReadPendingRects();
	void CollectChangedRects( const DXGI_OUTDUPL_FRAME_INFO* _pInfo );

	Microsoft::WRL::ComPtr<ID3D11Device> m_pDevice;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_pContext;
	Microsoft::WRL::ComPtr<IDXGIOutput1> m_pOutput;
	Microsoft::WRL::ComPtr<IDXGIOutputDuplication> m_pDuplication;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pStaging;
	std::vector<RECT> m_PendingRects;
	std::vector<byte> m_Metadata;
	uint64 m_uiNextOpenTime = 0;
	uint64 m_uiNextAcquireTime = 0;
	bool m_bNeedsFullCopy = true;
};
