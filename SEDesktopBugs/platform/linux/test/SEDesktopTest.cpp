// Copyright Split-E, LLC. All Rights Reserved.
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#include <time.h>
#include <Desktop/SEDesktop.h>
#include <Desktop/SEXErrors.h>

// Shows a few magenta squares over the real desktop for some seconds, and checks that the capture sees what
// is below them, that it follows a window of our own, and that GNOME keeps its panel. Saves no pictures.
namespace SEDesktopTestTools
{
	static constexpr uint32 s_uiMagenta = 0xFFFF00FFu;
	static int s_iFailed = 0;

	static void Check( bool _bGood, const char* _szWhat )
	{
		printf( "%s  %s\n", _bGood ? "ok    " : "FAILED", _szWhat );
		s_iFailed += _bGood ? 0 : 1;
	}

	static double GetCpuTime()
	{
		timespec Time = {};
		clock_gettime( CLOCK_PROCESS_CPUTIME_ID, &Time );
		return static_cast<double>( Time.tv_sec ) + Time.tv_nsec * 1e-9;
	}

	static long CountPixels( const SEDesktop* _pDesktop, const RECT* _pRect, uint32 _uiColor )
	{
		long iCount = 0;
		for ( int iY = _pRect->top; iY < _pRect->bottom; ++iY )
		{
			for ( int iX = _pRect->left; iX < _pRect->right; ++iX )
			{
				iCount += _pDesktop->GetCapture()->GetPixel( iX, iY ) == _uiColor ? 1 : 0;
			}
		}
		return iCount;
	}

	static void Fill( SECanvas* _pCanvas, const RECT* _pRect )
	{
		const SEColor Color = { 1.0f, 0.0f, 1.0f, 1.0f };
		for ( int iY = _pRect->top; iY < _pRect->bottom; ++iY )
		{
			for ( int iX = _pRect->left; iX < _pRect->right; ++iX )
			{
				_pCanvas->BlendPixel( iX, iY, &Color, 1.0f );
			}
		}
	}
}

using namespace SEDesktopTestTools;

int main()
{
	XInitThreads();
	SEXErrors::Install( nullptr );
	Display* pDisplay = XOpenDisplay( nullptr );
	if ( pDisplay == nullptr )
	{
		printf( "FAILED  no X11 desktop\n" );
		return 1;
	}
	const Window uiRoot = DefaultRootWindow( pDisplay );
	// the right end of the panel, on a desktop with one monitor
	const int iPanelLeft = DisplayWidth( pDisplay, 0 ) * 3 / 4;
	const auto ReadPanel = [ & ]()
	{
		std::vector<unsigned long> Pixels;
		XImage* pImage = XGetImage( pDisplay, uiRoot, iPanelLeft, 0, static_cast<unsigned>( DisplayWidth( pDisplay, 0 ) - iPanelLeft ), 4, AllPlanes, ZPixmap );
		for ( int i = 0; pImage != nullptr && i < pImage->width * pImage->height; ++i )
		{
			Pixels.push_back( XGetPixel( pImage, i % pImage->width, i / pImage->width ) );
		}
		if ( pImage != nullptr )
		{
			XDestroyImage( pImage );
		}
		return Pixels;
	};
	const std::vector<unsigned long> PanelBefore = ReadPanel();
	SEDesktop Desktop;
	if ( !Desktop.Initialize() )
	{
		printf( "FAILED  no X11 desktop with a compositor\n" );
		return 1;
	}
	const int iWidth = Desktop.GetCanvas()->GetWidth();
	const int iHeight = Desktop.GetCanvas()->GetHeight();
	printf( "monitor %d x %d, scale %.2f\n", iWidth, iHeight, Desktop.GetDpiScale() );
	const RECT Everything = { 0, 0, iWidth, iHeight };
	Desktop.BeginFrame();
	Desktop.EndFrame();
	Check( Desktop.GetCapture()->IsReady(), "the capture has a picture at once" );
	const long iBefore = CountPixels( &Desktop, &Everything, s_uiMagenta );

	const auto CountOnScreen = [ & ]( const RECT* _pRect )
	{
		XImage* pImage = XGetImage( pDisplay, uiRoot, _pRect->left, _pRect->top, static_cast<unsigned>( _pRect->right - _pRect->left ), static_cast<unsigned>( _pRect->bottom - _pRect->top ), AllPlanes, ZPixmap );
		long iCount = 0;
		for ( int iY = 0; pImage != nullptr && iY < pImage->height; ++iY )
		{
			for ( int iX = 0; iX < pImage->width; ++iX )
			{
				iCount += ( XGetPixel( pImage, iX, iY ) & 0xFFFFFFu ) == ( s_uiMagenta & 0xFFFFFFu ) ? 1 : 0;
			}
		}
		if ( pImage != nullptr )
		{
			XDestroyImage( pImage );
		}
		return iCount;
	};

	// one stays, over the middle; one stays on the panel; one goes along the panel, one down over everything
	const RECT Still = { iWidth / 2 - 100, iHeight / 2 - 100, iWidth / 2 + 100, iHeight / 2 + 100 };
	const RECT Panel = { iWidth / 4, 0, iWidth / 4 + 40, 20 };
	const auto Run = [ & ]( double _fSeconds )
	{
		const std::chrono::steady_clock::time_point Start = std::chrono::steady_clock::now();
		int iFrames = 0;
		double fElapsed = 0.0;
		while ( fElapsed < _fSeconds )
		{
			Desktop.BeginFrame();
			const int iStep = iFrames * 8;
			const RECT Along = { iStep % ( iWidth - 40 ), 4, iStep % ( iWidth - 40 ) + 40, 24 };
			const RECT Down = { iWidth / 3 + iStep % 400, iStep % ( iHeight - 60 ), iWidth / 3 + iStep % 400 + 60, iStep % ( iHeight - 60 ) + 60 };
			Fill( Desktop.GetCanvas(), &Still );
			Fill( Desktop.GetCanvas(), &Panel );
			Fill( Desktop.GetCanvas(), &Along );
			Fill( Desktop.GetCanvas(), &Down );
			if ( !Desktop.EndFrame() )
			{
				Check( false, "the monitor stayed as it was" );
				break;
			}
			++iFrames;
			fElapsed = std::chrono::duration<double>( std::chrono::steady_clock::now() - Start ).count();
		}
		return iFrames / fElapsed;
	};

	const double fCpu = GetCpuTime();
	const double fRate = Run( 5.0 );
	const double fUsed = ( GetCpuTime() - fCpu ) / 5.0 * 100.0;
	printf( "%.1f frames a second, %.0f%% of one core\n", fRate, fUsed );
	Check( CountOnScreen( &Still ) == 40000, "the overlay is on the screen" );
	const std::vector<unsigned long> PanelNow = ReadPanel();
	size_t uiSame = 0;
	for ( size_t i = 0; i < PanelNow.size() && i < PanelBefore.size(); ++i )
	{
		uiSame += PanelNow[ i ] == PanelBefore[ i ] ? 1 : 0;
	}
	Check( uiSame * 10 > PanelBefore.size() * 9, "the panel is still there" );
	const long iSeen = CountPixels( &Desktop, &Everything, s_uiMagenta ) - iBefore;
	printf( "%ld magenta pixels in the capture\n", iSeen );
	Check( iSeen <= 0, "the capture never saw the overlay" );
	Check( fRate > 50.0, "close to 60 frames a second" );

	// a window of our own in a color that nothing else has, moved and painted again
	static constexpr unsigned long s_uiFirst = 0x12FE34;
	static constexpr unsigned long s_uiSecond = 0x34FE12;
	const int iOriginX = iWidth / 2 - 50;
	const int iOriginY = iHeight / 2 - 50;
	XSetWindowAttributes Attributes = {};
	Attributes.override_redirect = True;
	Attributes.background_pixel = s_uiFirst;
	const Window uiWindow = XCreateWindow( pDisplay, uiRoot, iOriginX, iOriginY, 100, 100, 0, CopyFromParent, InputOutput, nullptr, CWOverrideRedirect | CWBackPixel, &Attributes );
	const RECT Place = { iOriginX, iOriginY, iOriginX + 100, iOriginY + 100 };
	XMapRaised( pDisplay, uiWindow );
	XSync( pDisplay, False );
	Run( 1.5 );
	Check( CountPixels( &Desktop, &Place, 0xFF000000u | s_uiFirst ) == 10000, "a new window is seen below the overlay" );
	XSetWindowBackground( pDisplay, uiWindow, s_uiSecond );
	XClearWindow( pDisplay, uiWindow );
	XSync( pDisplay, False );
	Run( 0.5 );
	Check( CountPixels( &Desktop, &Place, 0xFF000000u | s_uiSecond ) == 10000, "a change in it is seen" );
	XMoveWindow( pDisplay, uiWindow, iOriginX + 300, iOriginY );
	XSync( pDisplay, False );
	Run( 0.5 );
	const RECT Moved = { Place.left + 300, Place.top, Place.right + 300, Place.bottom };
	Check( CountPixels( &Desktop, &Moved, 0xFF000000u | s_uiSecond ) == 10000 && CountPixels( &Desktop, &Place, 0xFF000000u | s_uiSecond ) == 0, "it is seen where it moved to, and no longer where it was" );
	XDestroyWindow( pDisplay, uiWindow );
	XSync( pDisplay, False );
	Run( 0.5 );
	Check( CountPixels( &Desktop, &Moved, 0xFF000000u | s_uiSecond ) == 0, "it is gone when it is closed" );

	Window uiFound = 0;
	Window uiChild = 0;
	int iX = 0;
	int iY = 0;
	int iWindowX = 0;
	int iWindowY = 0;
	unsigned int uiMask = 0;
	XQueryPointer( pDisplay, uiRoot, &uiFound, &uiChild, &iX, &iY, &iWindowX, &iWindowY, &uiMask );
	char* szName = nullptr;
	if ( uiChild != 0 )
	{
		XFetchName( pDisplay, uiChild, &szName );
	}
	Check( szName == nullptr || std::string( szName ) != "SE Desktop Bugs overlay", "the pointer goes through the overlay" );
	if ( szName != nullptr )
	{
		XFree( szName );
	}
	const SEActiveWindow Active = Desktop.GetActiveWindow();
	printf( "active window: valid %d, %d x %d at %d, %d, shown %d\n", Active.m_bValid, Active.m_Rect.right - Active.m_Rect.left, Active.m_Rect.bottom - Active.m_Rect.top,
		Active.m_Rect.left, Active.m_Rect.top, SEActiveWindow::IsShown( Active.m_uiId ) );
	Desktop.Shutdown();
	XCloseDisplay( pDisplay );
	return s_iFailed == 0 ? 0 : 1;
}
