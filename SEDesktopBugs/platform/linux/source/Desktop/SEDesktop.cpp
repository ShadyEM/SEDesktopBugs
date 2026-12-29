// Copyright Split-E, LLC. All Rights Reserved.
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <Desktop/SEDesktop.h>
#include <Desktop/SEXErrors.h>

namespace SEDesktopTools
{
	static constexpr std::chrono::microseconds s_FrameTime( 16667 );
	/// GNOME takes a window that fits the monitor exactly for a full screen game, and hides its panels
	static constexpr int s_iExtraRow = 1;

	/// the one of the bugs' thread; SEActiveWindow::IsShown has no other way to it, and the preview's thread has none
	static thread_local Display* s_pDisplay = nullptr;
	static std::atomic<bool> s_bButtonDown = false;

	static uint64 GetTime()
	{
		return static_cast<uint64>( std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
	}

	/// a property of 32 bit numbers, which Xlib keeps in longs; empty when there is none
	static std::vector<unsigned long> ReadNumbers( Display* _pDisplay, Window _uiWindow, const char* _szName )
	{
		std::vector<unsigned long> Numbers;
		Atom uiType = 0;
		int iFormat = 0;
		unsigned long uiItems = 0;
		unsigned long uiLeft = 0;
		unsigned char* pData = nullptr;
		if ( XGetWindowProperty( _pDisplay, _uiWindow, XInternAtom( _pDisplay, _szName, False ), 0, 32, False, AnyPropertyType, &uiType, &iFormat, &uiItems, &uiLeft, &pData ) == Success
			&& pData != nullptr && iFormat == 32 )
		{
			const unsigned long* pNumbers = reinterpret_cast<const unsigned long*>( pData );
			Numbers.assign( pNumbers, pNumbers + uiItems );
		}
		if ( pData != nullptr )
		{
			XFree( pData );
		}
		return Numbers;
	}

	static bool HasAtom( Display* _pDisplay, Window _uiWindow, const char* _szName, const char* _szAtom )
	{
		const std::vector<unsigned long> Atoms = ReadNumbers( _pDisplay, _uiWindow, _szName );
		return std::find( Atoms.begin(), Atoms.end(), XInternAtom( _pDisplay, _szAtom, False ) ) != Atoms.end();
	}
}

using namespace SEDesktopTools;

struct SEDesktop::SEOverlay
{
	Display* m_pDisplay = nullptr;
	Window m_uiRoot = 0;
	Window m_uiWindow = 0;
	/// what the canvas looked like last
	Pixmap m_uiPixmap = 0;
	GC m_pGc = nullptr;
	Cursor m_uiNoCursor = 0;
	XShmSegmentInfo m_Segment = {};
	XImage* m_pImage = nullptr;
	RECT m_Bounds = {};
	int m_iRandrEvent = 0;
	KeyCode m_uiEscape = 0;
	SEVec2 m_vCursor;
	SEMouseInput m_Mouse;
	bool m_bDisplayChanged = false;
	uint64 m_uiNextRaiseTime = 0;
	std::chrono::steady_clock::time_point m_NextFrame;

	~SEOverlay();
	bool Open( float* _pDpiScale );
	bool FindMonitor();
	bool CreateImage();
	void SetInput( bool _bTakesMouse );
	void HandleEvents( bool _bGrabbing );
};

bool SEDesktop::SEOverlay::FindMonitor()
{
	int iMonitors = 0;
	XRRMonitorInfo* pMonitors = XRRGetMonitors( m_pDisplay, m_uiRoot, True, &iMonitors );
	for ( int i = 0; i < iMonitors; ++i )
	{
		if ( i == 0 || pMonitors[ i ].primary )
		{
			m_Bounds = { pMonitors[ i ].x, pMonitors[ i ].y, pMonitors[ i ].x + pMonitors[ i ].width, pMonitors[ i ].y + pMonitors[ i ].height };
		}
	}
	if ( pMonitors != nullptr )
	{
		XRRFreeMonitors( pMonitors );
	}
	return !IsRectEmpty( &m_Bounds );
}

bool SEDesktop::SEOverlay::Open( float* _pDpiScale )
{
	m_pDisplay = XOpenDisplay( nullptr );
	if ( m_pDisplay == nullptr )
	{
		return false;
	}
	const int iScreen = DefaultScreen( m_pDisplay );
	m_uiRoot = RootWindow( m_pDisplay, iScreen );
	int iEvent = 0;
	int iError = 0;
	XVisualInfo Visual = {};
	const std::string Compositor = "_NET_WM_CM_S" + std::to_string( iScreen );
	// without a compositor there is no transparency, and the overlay would be a black screen
	if ( !XFixesQueryExtension( m_pDisplay, &iEvent, &iError ) || !XRRQueryExtension( m_pDisplay, &m_iRandrEvent, &iError ) || !XShmQueryExtension( m_pDisplay )
		|| !XMatchVisualInfo( m_pDisplay, iScreen, 32, TrueColor, &Visual )
		|| XGetSelectionOwner( m_pDisplay, XInternAtom( m_pDisplay, Compositor.c_str(), False ) ) == 0 || !FindMonitor() )
	{
		return false;
	}
	int iMajor = 0;
	int iMinor = 0;
	XFixesQueryVersion( m_pDisplay, &iMajor, &iMinor );
	const char* szDpi = XGetDefault( m_pDisplay, "Xft", "dpi" );
	const float fDpi = szDpi != nullptr ? static_cast<float>( atof( szDpi ) ) : 0.0f;
	*_pDpiScale = fDpi >= 48.0f ? fDpi / 96.0f : 1.0f;

	const unsigned int uiWidth = static_cast<unsigned int>( m_Bounds.right - m_Bounds.left );
	const unsigned int uiHeight = static_cast<unsigned int>( m_Bounds.bottom - m_Bounds.top );
	XSetWindowAttributes Attributes = {};
	Attributes.override_redirect = True;
	Attributes.colormap = XCreateColormap( m_pDisplay, m_uiRoot, Visual.visual, AllocNone );
	Attributes.event_mask = ButtonPressMask | ButtonReleaseMask;
	m_uiWindow = XCreateWindow( m_pDisplay, m_uiRoot, m_Bounds.left, m_Bounds.top, uiWidth, uiHeight + s_iExtraRow, 0, 32, InputOutput, Visual.visual,
		CWOverrideRedirect | CWColormap | CWBackPixel | CWBorderPixel | CWEventMask, &Attributes );
	XStoreName( m_pDisplay, m_uiWindow, "SE Desktop Bugs overlay" );
	// 2: never show it without the compositor
	const unsigned long uiCompose = 2;
	XChangeProperty( m_pDisplay, m_uiWindow, XInternAtom( m_pDisplay, "_NET_WM_BYPASS_COMPOSITOR", False ), XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<const unsigned char*>( &uiCompose ), 1 );
	SetInput( false );

	m_uiPixmap = XCreatePixmap( m_pDisplay, m_uiWindow, uiWidth, uiHeight, 32 );
	XGCValues Values = {};
	Values.graphics_exposures = False;
	m_pGc = XCreateGC( m_pDisplay, m_uiPixmap, GCGraphicsExposures, &Values );
	XFillRectangle( m_pDisplay, m_uiPixmap, m_pGc, 0, 0, uiWidth, uiHeight );
	XShmSegmentInfo* pSegment = &m_Segment;
	m_pImage = XShmCreateImage( m_pDisplay, Visual.visual, 32, ZPixmap, nullptr, pSegment, uiWidth, uiHeight );
	if ( !CreateImage() )
	{
		return false;
	}

	char cNothing = 0;
	const Pixmap uiNothing = XCreateBitmapFromData( m_pDisplay, m_uiWindow, &cNothing, 1, 1 );
	XColor Black = {};
	m_uiNoCursor = XCreatePixmapCursor( m_pDisplay, uiNothing, uiNothing, &Black, &Black, 0, 0 );
	XFreePixmap( m_pDisplay, uiNothing );
	XDefineCursor( m_pDisplay, m_uiWindow, m_uiNoCursor );
	m_uiEscape = XKeysymToKeycode( m_pDisplay, XK_Escape );
	XRRSelectInput( m_pDisplay, m_uiRoot, RRScreenChangeNotifyMask );
	XSync( m_pDisplay, False );
	m_NextFrame = std::chrono::steady_clock::now();
	return true;
}

bool SEDesktop::SEOverlay::CreateImage()
{
	if ( m_pImage == nullptr )
	{
		return false;
	}
	m_Segment.shmid = shmget( IPC_PRIVATE, static_cast<size_t>( m_pImage->bytes_per_line ) * m_pImage->height, IPC_CREAT | 0600 );
	void* pMemory = m_Segment.shmid >= 0 ? shmat( m_Segment.shmid, nullptr, 0 ) : reinterpret_cast<void*>( -1 );
	bool bAttached = pMemory != reinterpret_cast<void*>( -1 );
	if ( bAttached )
	{
		m_Segment.shmaddr = static_cast<char*>( pMemory );
		m_pImage->data = m_Segment.shmaddr;
		const int iErrors = SEXErrors::GetCount();
		XShmAttach( m_pDisplay, &m_Segment );
		XSync( m_pDisplay, False );
		bAttached = SEXErrors::GetCount() == iErrors;
	}
	if ( m_Segment.shmid >= 0 )
	{
		// goes away with the last one that uses it
		shmctl( m_Segment.shmid, IPC_RMID, nullptr );
	}
	return bAttached;
}

SEDesktop::SEOverlay::~SEOverlay()
{
	if ( m_pImage != nullptr )
	{
		m_pImage->data = nullptr;
		XDestroyImage( m_pImage );
	}
	if ( m_pDisplay != nullptr )
	{
		// everything on the X server goes with it
		XCloseDisplay( m_pDisplay );
	}
	if ( m_Segment.shmaddr != nullptr )
	{
		shmdt( m_Segment.shmaddr );
	}
}

void SEDesktop::SEOverlay::SetInput( bool _bTakesMouse )
{
	XRectangle Everything = { 0, 0, static_cast<unsigned short>( m_Bounds.right - m_Bounds.left ), static_cast<unsigned short>( m_Bounds.bottom - m_Bounds.top ) };
	const XserverRegion uiRegion = XFixesCreateRegion( m_pDisplay, &Everything, _bTakesMouse ? 1 : 0 );
	XFixesSetWindowShapeRegion( m_pDisplay, m_uiWindow, ShapeInput, 0, 0, uiRegion );
	XFixesDestroyRegion( m_pDisplay, uiRegion );
}

void SEDesktop::SEOverlay::HandleEvents( bool _bGrabbing )
{
	while ( XPending( m_pDisplay ) > 0 )
	{
		XEvent Event;
		XNextEvent( m_pDisplay, &Event );
		if ( Event.type == m_iRandrEvent + RRScreenChangeNotify )
		{
			m_bDisplayChanged = true;
		}
		if ( !_bGrabbing )
		{
			continue;
		}
		if ( Event.type == ButtonPress && Event.xbutton.button == Button1 )
		{
			++m_Mouse.m_iPresses;
			m_Mouse.m_bDown = true;
		}
		else if ( Event.type == ButtonRelease && Event.xbutton.button == Button1 )
		{
			m_Mouse.m_bDown = false;
		}
		else if ( Event.type == ButtonPress && ( Event.xbutton.button == Button4 || Event.xbutton.button == Button5 ) )
		{
			m_Mouse.m_iWheel += Event.xbutton.button == Button4 ? 1 : -1;
		}
		else if ( ( Event.type == ButtonRelease && Event.xbutton.button == Button3 ) || ( Event.type == KeyPress && Event.xkey.keycode == m_uiEscape ) )
		{
			// not when the button goes down, or the window below would get the other half of the click
			m_Mouse.m_bLetGo = true;
		}
	}
}

SEDesktop::SEDesktop() = default;

SEDesktop::~SEDesktop()
{
	Shutdown();
}

bool SEDesktop::Initialize()
{
	m_pOverlay = std::make_unique<SEOverlay>();
	m_bGrabbing = false;
	if ( !m_pOverlay->Open( &m_fDpiScale ) )
	{
		return false;
	}
	s_pDisplay = m_pOverlay->m_pDisplay;
	const RECT Bounds = m_pOverlay->m_Bounds;
	m_Canvas.Resize( Bounds.right - Bounds.left, Bounds.bottom - Bounds.top );
	m_Tiles.Resize( Bounds.right - Bounds.left, Bounds.bottom - Bounds.top );
	// an overlay that was there just now has to be off the screen before the capture looks at it
	std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
	SECaptureDesc Capture;
	Capture.m_uiHiddenWindow = m_pOverlay->m_uiWindow;
	Capture.m_Bounds = Bounds;
	Capture.m_pTiles = &m_Tiles;
	m_Capture.Initialize( &Capture );
	XMapRaised( m_pOverlay->m_pDisplay, m_pOverlay->m_uiWindow );
	XFlush( m_pOverlay->m_pDisplay );
	return true;
}

void SEDesktop::Shutdown()
{
	m_Capture.Shutdown();
	m_bGrabbing = false;
	s_bButtonDown = false;
	if ( m_pOverlay != nullptr )
	{
		s_pDisplay = nullptr;
		m_pOverlay.reset();
	}
}

void SEDesktop::BeginFrame()
{
	m_pOverlay->HandleEvents( m_bGrabbing );
	Window uiRoot = 0;
	Window uiChild = 0;
	int iX = 0;
	int iY = 0;
	int iWindowX = 0;
	int iWindowY = 0;
	unsigned int uiButtons = 0;
	if ( XQueryPointer( m_pOverlay->m_pDisplay, m_pOverlay->m_uiRoot, &uiRoot, &uiChild, &iX, &iY, &iWindowX, &iWindowY, &uiButtons ) )
	{
		m_pOverlay->m_vCursor = { static_cast<float>( iX - m_pOverlay->m_Bounds.left ), static_cast<float>( iY - m_pOverlay->m_Bounds.top ) };
		s_bButtonDown = ( uiButtons & Button1Mask ) != 0;
	}
	m_Capture.Update();
	m_Canvas.BeginFrame();

	// menus and tips that open later would be above the bugs
	const uint64 uiNow = GetTime();
	if ( uiNow >= m_pOverlay->m_uiNextRaiseTime )
	{
		m_pOverlay->m_uiNextRaiseTime = uiNow + 1000;
		XRaiseWindow( m_pOverlay->m_pDisplay, m_pOverlay->m_uiWindow );
	}
}

/// before the frame is shown, so that the capture never takes one of ours for the desktop
void SEDesktop::MarkTiles()
{
	static constexpr int s_iSize = SEOverlayTiles::s_iTileSize;
	static_assert( s_iSize == SECanvas::s_iTileSize );
	const uint64 uiNow = GetTime();
	for ( const RECT& Rect : m_DirtyRects )
	{
		for ( int iTop = Rect.top / s_iSize * s_iSize; iTop < Rect.bottom; iTop += s_iSize )
		{
			for ( int iLeft = Rect.left / s_iSize * s_iSize; iLeft < Rect.right; iLeft += s_iSize )
			{
				bool bDrawn = false;
				const int iRight = (std::min)( iLeft + s_iSize, m_Canvas.GetWidth() );
				const int iBottom = (std::min)( iTop + s_iSize, m_Canvas.GetHeight() );
				for ( int iY = iTop; iY < iBottom && !bDrawn; ++iY )
				{
					const uint32* pRow = m_Canvas.GetPixels() + static_cast<size_t>( iY ) * m_Canvas.GetWidth();
					bDrawn = std::any_of( pRow + iLeft, pRow + iRight, []( uint32 _uiPixel ) { return _uiPixel != 0; } );
				}
				m_Tiles.Get( iLeft / s_iSize, iTop / s_iSize )->store( bDrawn ? SEOverlayTiles::s_uiShownNow : uiNow );
			}
		}
	}
}

bool SEDesktop::EndFrame()
{
	if ( m_pOverlay->m_bDisplayChanged )
	{
		return false;
	}
	Display* pDisplay = m_pOverlay->m_pDisplay;
	m_Canvas.CollectDirtyRects( &m_DirtyRects );
	if ( !m_DirtyRects.empty() )
	{
		MarkTiles();
		std::vector<XRectangle> Changed;
		XSetClipMask( pDisplay, m_pOverlay->m_pGc, 0 );
		const size_t uiPitch = static_cast<size_t>( m_pOverlay->m_pImage->bytes_per_line );
		for ( const RECT& Rect : m_DirtyRects )
		{
			const size_t uiBytes = static_cast<size_t>( Rect.right - Rect.left ) * sizeof( uint32 );
			for ( int iY = Rect.top; iY < Rect.bottom; ++iY )
			{
				memcpy( m_pOverlay->m_pImage->data + iY * uiPitch + static_cast<size_t>( Rect.left ) * sizeof( uint32 ),
					m_Canvas.GetPixels() + static_cast<size_t>( iY ) * m_Canvas.GetWidth() + Rect.left, uiBytes );
			}
			const XRectangle Part = { static_cast<short>( Rect.left ), static_cast<short>( Rect.top ),
				static_cast<unsigned short>( Rect.right - Rect.left ), static_cast<unsigned short>( Rect.bottom - Rect.top ) };
			XShmPutImage( pDisplay, m_pOverlay->m_uiPixmap, m_pOverlay->m_pGc, m_pOverlay->m_pImage, Rect.left, Rect.top, Rect.left, Rect.top, Part.width, Part.height, False );
			Changed.push_back( Part );
		}
		// all at once, so that the compositor never shows half a frame
		XSetClipRectangles( pDisplay, m_pOverlay->m_pGc, 0, 0, Changed.data(), static_cast<int>( Changed.size() ), Unsorted );
		XCopyArea( pDisplay, m_pOverlay->m_uiPixmap, m_pOverlay->m_uiWindow, m_pOverlay->m_pGc, 0, 0,
			static_cast<unsigned>( m_Canvas.GetWidth() ), static_cast<unsigned>( m_Canvas.GetHeight() ), 0, 0 );
	}
	// the shared memory may not change before the X server is done with it
	XSync( pDisplay, False );

	const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
	m_pOverlay->m_NextFrame = (std::max)( m_pOverlay->m_NextFrame + s_FrameTime, Now );
	std::this_thread::sleep_until( m_pOverlay->m_NextFrame );
	return true;
}

void SEDesktop::SetRecordable( bool )
{
}

SEVec2 SEDesktop::GetCursor() const
{
	return m_pOverlay->m_vCursor;
}

bool SEDesktop::IsButtonDown()
{
	return s_bButtonDown;
}

void SEDesktop::SetGrabbing( bool _bGrabbing )
{
	if ( m_bGrabbing == _bGrabbing || m_pOverlay == nullptr )
	{
		return;
	}
	m_bGrabbing = _bGrabbing;
	m_pOverlay->m_Mouse = SEMouseInput();
	m_pOverlay->SetInput( _bGrabbing );
	if ( _bGrabbing )
	{
		// the overlay never has the keyboard
		XGrabKey( m_pOverlay->m_pDisplay, m_pOverlay->m_uiEscape, AnyModifier, m_pOverlay->m_uiRoot, False, GrabModeAsync, GrabModeAsync );
	}
	else
	{
		XUngrabKey( m_pOverlay->m_pDisplay, m_pOverlay->m_uiEscape, AnyModifier, m_pOverlay->m_uiRoot );
	}
}

SEMouseInput SEDesktop::TakeMouseInput()
{
	SEMouseInput Input = m_pOverlay->m_Mouse;
	Input.m_vPosition = m_pOverlay->m_vCursor;
	m_pOverlay->m_Mouse.m_iPresses = 0;
	m_pOverlay->m_Mouse.m_iWheel = 0;
	m_pOverlay->m_Mouse.m_bLetGo = false;
	return Input;
}

SEActiveWindow SEDesktop::GetActiveWindow() const
{
	SEActiveWindow Active;
	Display* pDisplay = m_pOverlay->m_pDisplay;
	const std::vector<unsigned long> Found = ReadNumbers( pDisplay, m_pOverlay->m_uiRoot, "_NET_ACTIVE_WINDOW" );
	const Window uiWindow = Found.empty() ? 0 : Found[ 0 ];
	XWindowAttributes Attributes = {};
	int iX = 0;
	int iY = 0;
	Window uiChild = 0;
	if ( uiWindow == 0 || !XGetWindowAttributes( pDisplay, uiWindow, &Attributes ) || Attributes.map_state != IsViewable
		|| !XTranslateCoordinates( pDisplay, uiWindow, m_pOverlay->m_uiRoot, 0, 0, &iX, &iY, &uiChild )
		|| HasAtom( pDisplay, uiWindow, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DESKTOP" ) )
	{
		return Active;
	}
	RECT Rect = { iX, iY, iX + Attributes.width, iY + Attributes.height };
	// left, right, top, bottom: the shadow that GTK draws itself is not part of the window, the frame of the window manager is
	const std::vector<unsigned long> Shadow = ReadNumbers( pDisplay, uiWindow, "_GTK_FRAME_EXTENTS" );
	const std::vector<unsigned long> Frame = ReadNumbers( pDisplay, uiWindow, "_NET_FRAME_EXTENTS" );
	const bool bShadow = Shadow.size() == 4;
	if ( bShadow || Frame.size() == 4 )
	{
		const std::vector<unsigned long>& Extents = bShadow ? Shadow : Frame;
		const int iSign = bShadow ? 1 : -1;
		Rect.left += iSign * static_cast<int>( Extents[ 0 ] );
		Rect.right -= iSign * static_cast<int>( Extents[ 1 ] );
		Rect.top += iSign * static_cast<int>( Extents[ 2 ] );
		Rect.bottom -= iSign * static_cast<int>( Extents[ 3 ] );
	}
	OffsetRect( &Rect, -m_pOverlay->m_Bounds.left, -m_pOverlay->m_Bounds.top );
	const RECT Screen = { 0, 0, m_Canvas.GetWidth(), m_Canvas.GetHeight() };
	RECT Shown = {};
	if ( !IntersectRect( &Shown, &Rect, &Screen ) )
	{
		return Active;
	}
	const float fShare = static_cast<float>( Shown.right - Shown.left ) * ( Shown.bottom - Shown.top ) / ( static_cast<float>( Screen.right ) * Screen.bottom );
	Active.m_bValid = fShare < 0.8f;
	Active.m_uiId = uiWindow;
	Active.m_Rect = Rect;
	return Active;
}

bool SEActiveWindow::IsShown( uint64 _uiId )
{
	XWindowAttributes Attributes = {};
	if ( s_pDisplay == nullptr || !XGetWindowAttributes( s_pDisplay, _uiId, &Attributes ) || Attributes.map_state != IsViewable
		|| HasAtom( s_pDisplay, _uiId, "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN" ) )
	{
		return false;
	}
	const std::vector<unsigned long> Workspace = ReadNumbers( s_pDisplay, _uiId, "_NET_WM_DESKTOP" );
	const std::vector<unsigned long> Current = ReadNumbers( s_pDisplay, DefaultRootWindow( s_pDisplay ), "_NET_CURRENT_DESKTOP" );
	// all ones: on every workspace
	return Workspace.empty() || Current.empty() || Workspace[ 0 ] == Current[ 0 ] || ( Workspace[ 0 ] & 0xFFFFFFFFul ) == 0xFFFFFFFFul;
}
