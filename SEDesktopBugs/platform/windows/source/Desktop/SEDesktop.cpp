// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <dwmapi.h>
#include <Desktop/SEDesktop.h>

namespace SEDesktopConstants
{
	/// the hot key that lets go of the mouse
	static constexpr int s_iEscape = 1;
}

using namespace SEDesktopConstants;

SEDesktop::~SEDesktop()
{
	Shutdown();
}

bool SEDesktop::Initialize()
{
	Microsoft::WRL::ComPtr<IDXGIAdapter1> pAdapter;
	Microsoft::WRL::ComPtr<IDXGIOutput1> pOutput;
	if ( !FindPrimaryOutput( &pAdapter, &pOutput ) )
	{
		return false;
	}
	DXGI_OUTPUT_DESC OutputDesc = {};
	pOutput->GetDesc( &OutputDesc );
	m_Bounds = OutputDesc.DesktopCoordinates;

	// duplication only works on the adapter that drives the monitor; driver worker threads cost more than they save here
	const UINT uiFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS;
	const HRESULT hResult = D3D11CreateDevice( pAdapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
		uiFlags, nullptr, 0, D3D11_SDK_VERSION, &m_pDevice, nullptr, &m_pContext );
	if ( FAILED( hResult ) || !CreateOverlayWindow() || !CreateSwapChain() )
	{
		return false;
	}

	m_Canvas.Resize( m_Bounds.right - m_Bounds.left, m_Bounds.bottom - m_Bounds.top );
	m_bDisplayChanged = false;
	return m_Capture.Initialize( m_pDevice.Get(), pOutput.Get() );
}

void SEDesktop::Shutdown()
{
	m_Capture = SEDesktopCapture();
	m_pVisual.Reset();
	m_pTarget.Reset();
	m_pComposition.Reset();
	m_pCanvasView.Reset();
	m_pCanvasTexture.Reset();
	m_bMaterial = false;
	m_bShaded = false;
	m_pSwapChain.Reset();
	m_pContext.Reset();
	m_pDevice.Reset();
	SetGrabbing( false );
	if ( m_hWnd != nullptr )
	{
		DestroyWindow( m_hWnd );
		m_hWnd = nullptr;
	}
}

bool SEDesktop::FindPrimaryOutput( IDXGIAdapter1** _ppAdapter, IDXGIOutput1** _ppOutput ) const
{
	const POINT Origin = {};
	const HMONITOR hPrimary = MonitorFromPoint( Origin, MONITOR_DEFAULTTOPRIMARY );
	Microsoft::WRL::ComPtr<IDXGIFactory1> pFactory;
	if ( FAILED( CreateDXGIFactory1( IID_PPV_ARGS( &pFactory ) ) ) )
	{
		return false;
	}

	Microsoft::WRL::ComPtr<IDXGIAdapter1> pAdapter;
	for ( UINT uiAdapter = 0; SUCCEEDED( pFactory->EnumAdapters1( uiAdapter, &pAdapter ) ); ++uiAdapter )
	{
		Microsoft::WRL::ComPtr<IDXGIOutput> pOutput;
		for ( UINT uiOutput = 0; SUCCEEDED( pAdapter->EnumOutputs( uiOutput, &pOutput ) ); ++uiOutput )
		{
			DXGI_OUTPUT_DESC Desc = {};
			pOutput->GetDesc( &Desc );
			if ( Desc.Monitor == hPrimary )
			{
				*_ppAdapter = pAdapter.Detach();
				return SUCCEEDED( pOutput->QueryInterface( IID_PPV_ARGS( _ppOutput ) ) );
			}
		}
	}
	return false;
}

bool SEDesktop::CreateOverlayWindow()
{
	WNDCLASSEXW WindowClass = {};
	WindowClass.cbSize = sizeof( WindowClass );
	WindowClass.lpfnWndProc = WindowProc;
	WindowClass.hInstance = GetModuleHandleW( nullptr );
	WindowClass.lpszClassName = L"SEDesktopOverlay";
	RegisterClassExW( &WindowClass );

	// LAYERED + TRANSPARENT together let the mouse through to other processes
	const DWORD uiExStyle = WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
	m_hWnd = CreateWindowExW( uiExStyle, WindowClass.lpszClassName, L"SE Desktop Bugs", WS_POPUP, m_Bounds.left, m_Bounds.top,
		m_Bounds.right - m_Bounds.left, m_Bounds.bottom - m_Bounds.top, nullptr, nullptr, WindowClass.hInstance, nullptr );
	if ( m_hWnd == nullptr )
	{
		return false;
	}
	SetWindowLongPtrW( m_hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( this ) );
	SetLayeredWindowAttributes( m_hWnd, 0, 255, LWA_ALPHA );
	// stops the shell taking us for a full screen game and hiding the taskbar or notifications
	SetPropW( m_hWnd, L"NonRudeHWND", reinterpret_cast<HANDLE>( static_cast<INT_PTR>( TRUE ) ) );
	SetRecordable( m_bRecordable );
	ShowWindow( m_hWnd, SW_SHOWNOACTIVATE );
	m_fDpiScale = GetDpiForWindow( m_hWnd ) / 96.0f;
	DEVMODEW Display = {};
	Display.dmSize = sizeof( Display );
	if ( EnumDisplaySettingsW( nullptr, ENUM_CURRENT_SETTINGS, &Display ) )
	{
		// a 119.9 Hz monitor calls itself 119
		m_uiRefreshesPerFrame = std::clamp<UINT>( ( Display.dmDisplayFrequency + 5 ) / 60, 1, 4 );
	}
	return true;
}

bool SEDesktop::CreateSwapChain()
{
	Microsoft::WRL::ComPtr<IDXGIDevice> pDxgiDevice;
	Microsoft::WRL::ComPtr<IDXGIFactory2> pFactory;
	if ( FAILED( m_pDevice.As( &pDxgiDevice ) ) || FAILED( CreateDXGIFactory2( 0, IID_PPV_ARGS( &pFactory ) ) ) )
	{
		return false;
	}

	DXGI_SWAP_CHAIN_DESC1 Desc = {};
	Desc.Width = m_Bounds.right - m_Bounds.left;
	Desc.Height = m_Bounds.bottom - m_Bounds.top;
	Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	Desc.SampleDesc.Count = 1;
	Desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	Desc.BufferCount = 2;
	Desc.Scaling = DXGI_SCALING_STRETCH;
	Desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
	Desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
	if ( FAILED( pFactory->CreateSwapChainForComposition( m_pDevice.Get(), &Desc, nullptr, &m_pSwapChain ) ) )
	{
		return false;
	}

	D3D11_TEXTURE2D_DESC TextureDesc = {};
	TextureDesc.Width = Desc.Width;
	TextureDesc.Height = Desc.Height;
	TextureDesc.MipLevels = 1;
	TextureDesc.ArraySize = 1;
	TextureDesc.Format = Desc.Format;
	TextureDesc.SampleDesc.Count = 1;
	TextureDesc.Usage = D3D11_USAGE_DEFAULT;
	TextureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	return SUCCEEDED( m_pDevice->CreateTexture2D( &TextureDesc, nullptr, &m_pCanvasTexture ) )
		&& SUCCEEDED( m_pDevice->CreateShaderResourceView( m_pCanvasTexture.Get(), nullptr, &m_pCanvasView ) )
		&& m_MaterialPass.Initialize( m_pDevice.Get() )
		&& m_ToyPass.Initialize( m_pDevice.Get() )
		&& SUCCEEDED( DCompositionCreateDevice( pDxgiDevice.Get(), IID_PPV_ARGS( &m_pComposition ) ) )
		&& SUCCEEDED( m_pComposition->CreateTargetForHwnd( m_hWnd, TRUE, &m_pTarget ) )
		&& SUCCEEDED( m_pComposition->CreateVisual( &m_pVisual ) )
		&& SUCCEEDED( m_pVisual->SetContent( m_pSwapChain.Get() ) )
		&& SUCCEEDED( m_pTarget->SetRoot( m_pVisual.Get() ) )
		&& SUCCEEDED( m_pComposition->Commit() );
}

void SEDesktop::BeginFrame()
{
	if ( !m_bMaterial )
	{
		m_Capture.Update();
	}
	m_Canvas.BeginFrame();

	// the taskbar raises itself above other topmost windows whenever it is used
	const uint64 uiNow = GetTickCount64();
	if ( uiNow >= m_uiNextRaiseTime )
	{
		m_uiNextRaiseTime = uiNow + 1000;
		SetWindowPos( m_hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
	}
}

bool SEDesktop::EndFrame()
{
	if ( m_bDisplayChanged )
	{
		return false;
	}

	const bool bDrawn = UploadCanvas();
	const SEVec2 vCursor = GetCursor();
	if ( m_bMaterial )
	{
		// as late as can be, so that the picture is as new as can be
		m_Capture.Update();
	}
	// without a picture the desktop shows through as it is, instead of standing still
	ID3D11ShaderResourceView* pLive = m_bMaterial ? m_Capture.GetLiveView() : nullptr;
	const bool bShade = pLive != nullptr;
	const bool bLightMoved = m_Material.m_bMouseLight && ( vCursor.x != m_vShadedCursor.x || vCursor.y != m_vShadedCursor.y );
	const bool bShadeAgain = bShade && ( m_pWater != nullptr || m_bMaterialChanged || bLightMoved || m_uiShadedVersion != m_Capture.GetLiveVersion() );
	if ( !bDrawn && !bShadeAgain && bShade == m_bShaded )
	{
		if ( FAILED( DwmFlush() ) )
		{
			Sleep( 16 );
		}
		return true;
	}

	Microsoft::WRL::ComPtr<ID3D11Texture2D> pBackBuffer;
	if ( FAILED( m_pSwapChain->GetBuffer( 0, IID_PPV_ARGS( &pBackBuffer ) ) ) )
	{
		return false;
	}
	m_bShaded = bShade;
	if ( bShade )
	{
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> pTarget;
		if ( FAILED( m_pDevice->CreateRenderTargetView( pBackBuffer.Get(), nullptr, &pTarget ) ) )
		{
			return false;
		}
		SEDrawMaterialDesc Draw;
		Draw.m_pTarget = pTarget.Get();
		Draw.m_pDesktop = pLive;
		Draw.m_pCanvas = m_pCanvasView.Get();
		Draw.m_Settings = m_Material;
		Draw.m_pWater = m_pWater;
		Draw.m_vCursor = vCursor;
		Draw.m_fWidth = static_cast<float>( m_Canvas.GetWidth() );
		Draw.m_fHeight = static_cast<float>( m_Canvas.GetHeight() );
		Draw.m_fDpiScale = m_fDpiScale;
		m_MaterialPass.Draw( m_pContext.Get(), &Draw );
		if ( m_pWater != nullptr && m_pToys != nullptr )
		{
			SEDrawToysDesc Toys;
			Toys.m_pTarget = pTarget.Get();
			Toys.m_pCanvas = m_pCanvasView.Get();
			Toys.m_pToys = m_pToys;
			Toys.m_fWidth = Draw.m_fWidth;
			Toys.m_fHeight = Draw.m_fHeight;
			m_ToyPass.Draw( m_pContext.Get(), &Toys );
		}
		m_bMaterialChanged = false;
		m_uiShadedVersion = m_Capture.GetLiveVersion();
		m_vShadedCursor = vCursor;
	}
	else
	{
		m_pContext->CopyResource( pBackBuffer.Get(), m_pCanvasTexture.Get() );
	}
	// a desktop that lags is worse than the work of every refresh
	const HRESULT hResult = m_pSwapChain->Present( bShade ? 1 : m_uiRefreshesPerFrame, 0 );
	if ( hResult == DXGI_STATUS_OCCLUDED )
	{
		// Present stops waiting for the monitor while it is off
		Sleep( 50 );
	}
	return SUCCEEDED( hResult );
}

bool SEDesktop::UploadCanvas()
{
	m_Canvas.CollectDirtyRects( &m_DirtyRects );
	const UINT uiPitch = m_Canvas.GetWidth() * sizeof( uint32 );
	for ( const RECT& Rect : m_DirtyRects )
	{
		const D3D11_BOX Box = { static_cast<UINT>( Rect.left ), static_cast<UINT>( Rect.top ), 0,
			static_cast<UINT>( Rect.right ), static_cast<UINT>( Rect.bottom ), 1 };
		const uint32* pSource = m_Canvas.GetPixels() + static_cast<size_t>( Rect.top ) * m_Canvas.GetWidth() + Rect.left;
		m_pContext->UpdateSubresource( m_pCanvasTexture.Get(), 0, &Box, pSource, uiPitch, 0 );
	}
	return !m_DirtyRects.empty();
}

void SEDesktop::SetRecordable( bool _bRecordable )
{
	m_bRecordable = _bRecordable;
	UpdateAffinity();
}

void SEDesktop::UpdateAffinity()
{
	if ( m_hWnd != nullptr )
	{
		SetWindowDisplayAffinity( m_hWnd, m_bRecordable && !m_bMaterial ? WDA_NONE : WDA_EXCLUDEFROMCAPTURE );
	}
}

void SEDesktop::SetMaterial( const SEMaterialSettings* _pMaterial )
{
	m_bMaterialChanged = m_bMaterialChanged || _pMaterial->m_iMaterial != m_Material.m_iMaterial || _pMaterial->m_iStrength != m_Material.m_iStrength
		|| _pMaterial->m_bMouseLight != m_Material.m_bMouseLight;
	m_Material = *_pMaterial;
	const bool bMaterial = m_Material.m_bOn;
	if ( bMaterial == m_bMaterial )
	{
		return;
	}
	m_bMaterial = bMaterial;
	UpdateAffinity();
	DWORD uiAffinity = WDA_NONE;
	// if the capture saw the material, it would be put on the material again and again
	const bool bHidden = GetWindowDisplayAffinity( m_hWnd, &uiAffinity ) && uiAffinity == WDA_EXCLUDEFROMCAPTURE;
	m_Capture.SetLive( bMaterial && bHidden );
	Microsoft::WRL::ComPtr<IDXGIDevice1> pDxgiDevice;
	if ( SUCCEEDED( m_pDevice.As( &pDxgiDevice ) ) )
	{
		// frames that wait in line would each make the desktop lag by one more; 0 is the usual number
		pDxgiDevice->SetMaximumFrameLatency( bMaterial ? 1 : 0 );
	}
}

SEVec2 SEDesktop::GetCursor() const
{
	POINT Point = {};
	GetCursorPos( &Point );
	SEVec2 vCursor;
	vCursor.x = static_cast<float>( Point.x - m_Bounds.left );
	vCursor.y = static_cast<float>( Point.y - m_Bounds.top );
	return vCursor;
}

void SEDesktop::SetGrabbing( bool _bGrabbing )
{
	if ( m_bGrabbing == _bGrabbing || m_hWnd == nullptr )
	{
		return;
	}
	m_bGrabbing = _bGrabbing;
	m_Mouse = SEMouseInput();
	m_Mouse.m_vPosition = GetCursor();
	const LONG_PTR iStyle = GetWindowLongPtrW( m_hWnd, GWL_EXSTYLE );
	SetWindowLongPtrW( m_hWnd, GWL_EXSTYLE, _bGrabbing ? iStyle & ~static_cast<LONG_PTR>( WS_EX_TRANSPARENT ) : iStyle | WS_EX_TRANSPARENT );
	if ( _bGrabbing )
	{
		RegisterHotKey( m_hWnd, s_iEscape, MOD_NOREPEAT, VK_ESCAPE );
	}
	else
	{
		UnregisterHotKey( m_hWnd, s_iEscape );
		ReleaseCapture();
	}
}

SEMouseInput SEDesktop::TakeMouseInput()
{
	const SEMouseInput Input = m_Mouse;
	m_Mouse.m_iPresses = 0;
	m_Mouse.m_iWheel = 0;
	m_Mouse.m_bLetGo = false;
	return Input;
}

bool SEDesktop::HandleMouse( UINT _uiMessage, WPARAM _wParam, LPARAM _lParam )
{
	switch ( _uiMessage )
	{
	case WM_SETCURSOR:
		// the tool is the pointer
		SetCursor( nullptr );
		return true;
	case WM_LBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_MOUSEMOVE:
		m_Mouse.m_vPosition = { static_cast<float>( static_cast<short>( LOWORD( _lParam ) ) ), static_cast<float>( static_cast<short>( HIWORD( _lParam ) ) ) };
		if ( _uiMessage == WM_LBUTTONDOWN )
		{
			++m_Mouse.m_iPresses;
			m_Mouse.m_bDown = true;
			SetCapture( m_hWnd );
		}
		else if ( _uiMessage == WM_LBUTTONUP )
		{
			ReleaseCapture();
		}
		return true;
	case WM_CAPTURECHANGED:
		m_Mouse.m_bDown = false;
		return true;
	case WM_RBUTTONUP:
	case WM_HOTKEY:
		// not when the button goes down, or the window below would get the other half of the click
		m_Mouse.m_bLetGo = true;
		return true;
	case WM_MOUSEWHEEL:
		m_Mouse.m_iWheel += GET_WHEEL_DELTA_WPARAM( _wParam ) > 0 ? 1 : -1;
		return true;
	}
	return false;
}

SEActiveWindow SEDesktop::GetActiveWindow() const
{
	SEActiveWindow Active;
	const HWND hWnd = GetForegroundWindow();
	RECT Rect = {};
	// GetWindowRect would count the invisible borders that windows are resized by
	if ( hWnd == nullptr || IsIconic( hWnd ) || hWnd == GetShellWindow()
		|| FAILED( DwmGetWindowAttribute( hWnd, DWMWA_EXTENDED_FRAME_BOUNDS, &Rect, sizeof( Rect ) ) ) )
	{
		return Active;
	}
	OffsetRect( &Rect, -m_Bounds.left, -m_Bounds.top );
	const RECT Screen = { 0, 0, m_Bounds.right - m_Bounds.left, m_Bounds.bottom - m_Bounds.top };
	RECT Shown = {};
	if ( !IntersectRect( &Shown, &Rect, &Screen ) )
	{
		return Active;
	}
	const float fShare = static_cast<float>( Shown.right - Shown.left ) * ( Shown.bottom - Shown.top ) / ( static_cast<float>( Screen.right ) * Screen.bottom );
	Active.m_bValid = fShare < 0.8f;
	Active.m_uiId = reinterpret_cast<uint64>( hWnd );
	Active.m_Rect = Rect;
	return Active;
}

bool SEDesktop::IsButtonDown()
{
	return ( GetAsyncKeyState( VK_LBUTTON ) & 0x8000 ) != 0;
}

bool SEActiveWindow::IsShown( uint64 _uiId )
{
	const HWND hWnd = reinterpret_cast<HWND>( _uiId );
	return IsWindowVisible( hWnd ) && !IsIconic( hWnd );
}

LRESULT CALLBACK SEDesktop::WindowProc( HWND _hWnd, UINT _uiMessage, WPARAM _wParam, LPARAM _lParam )
{
	SEDesktop* pDesktop = reinterpret_cast<SEDesktop*>( GetWindowLongPtrW( _hWnd, GWLP_USERDATA ) );
	if ( pDesktop != nullptr && pDesktop->m_bGrabbing && pDesktop->HandleMouse( _uiMessage, _wParam, _lParam ) )
	{
		return _uiMessage == WM_SETCURSOR ? TRUE : 0;
	}
	if ( _uiMessage == WM_DISPLAYCHANGE || _uiMessage == WM_DPICHANGED )
	{
		if ( pDesktop != nullptr )
		{
			pDesktop->m_bDisplayChanged = true;
		}
		return 0;
	}
	return DefWindowProcW( _hWnd, _uiMessage, _wParam, _lParam );
}
