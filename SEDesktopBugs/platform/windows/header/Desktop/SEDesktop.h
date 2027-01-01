// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_3.h>
#include <wrl/client.h>
#include <Desktop/SEActiveWindow.h>
#include <Desktop/SECanvas.h>
#include <Desktop/SEDesktopCapture.h>
#include <Desktop/SEMaterialPass.h>
#include <Desktop/SEToyPass.h>
#include <Desktop/SEMouseInput.h>

/// The primary monitor as pixels: read what is on it through GetCapture, draw over it through GetCanvas.
class SEDesktop
{
public:
	~SEDesktop();

	bool Initialize();
	void Shutdown();

	/// refreshes the captured pixels and clears the canvas
	void BeginFrame();
	/// shows the canvas and waits for the monitor; false when the desktop must be initialized again
	bool EndFrame();

	/// shown in screenshots and recordings; the capture then sees our own drawing too, so it does nothing while there is a material
	void SetRecordable( bool _bRecordable );
	/// what the desktop is made of, from the next EndFrame on
	void SetMaterial( const SEMaterialSettings* _pMaterial );
	/// for a material that is water, with what floats on it; both have to stay until others are set, or null
	void SetWater( const SEWater* _pWater, const std::vector<SEToyPose>* _pToys )
	{
		m_pWater = _pWater;
		m_pToys = _pToys;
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

	float GetDpiScale() const
	{
		return m_fDpiScale;
	}

private:
	static LRESULT CALLBACK WindowProc( HWND _hWnd, UINT _uiMessage, WPARAM _wParam, LPARAM _lParam );
	/// true when the message is dealt with
	bool HandleMouse( UINT _uiMessage, WPARAM _wParam, LPARAM _lParam );
	bool FindPrimaryOutput( IDXGIAdapter1** _ppAdapter, IDXGIOutput1** _ppOutput ) const;
	bool CreateOverlayWindow();
	bool CreateSwapChain();
	/// hides the overlay from the capture, or not
	void UpdateAffinity();
	/// sends what was drawn on the canvas to the GPU; false when there was nothing
	bool UploadCanvas();

	SECanvas m_Canvas;
	SEDesktopCapture m_Capture;
	Microsoft::WRL::ComPtr<ID3D11Device> m_pDevice;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_pContext;
	Microsoft::WRL::ComPtr<IDXGISwapChain1> m_pSwapChain;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pCanvasTexture;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pCanvasView;
	Microsoft::WRL::ComPtr<IDCompositionDevice> m_pComposition;
	Microsoft::WRL::ComPtr<IDCompositionTarget> m_pTarget;
	Microsoft::WRL::ComPtr<IDCompositionVisual> m_pVisual;
	std::vector<RECT> m_DirtyRects;
	RECT m_Bounds = {};
	HWND m_hWnd = nullptr;
	uint64 m_uiNextRaiseTime = 0;
	float m_fDpiScale = 1.0f;
	/// keeps fast monitors to about 60 frames a second, which halves the work on a 120 Hz one
	UINT m_uiRefreshesPerFrame = 1;
	SEMaterialPass m_MaterialPass;
	SEToyPass m_ToyPass;
	SEMaterialSettings m_Material;
	const SEWater* m_pWater = nullptr;
	const std::vector<SEToyPose>* m_pToys = nullptr;
	/// there is a material, and the capture does not see it
	bool m_bMaterial = false;
	/// the last frame was drawn with a material
	bool m_bShaded = false;
	/// what the last frame with a material was made from
	uint32 m_uiShadedVersion = 0;
	SEVec2 m_vShadedCursor;
	bool m_bMaterialChanged = false;
	SEMouseInput m_Mouse;
	bool m_bGrabbing = false;
	bool m_bRecordable = false;
	bool m_bDisplayChanged = false;
};
