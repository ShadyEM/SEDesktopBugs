// Copyright Split-E, LLC. All Rights Reserved.
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrender.h>
#include <X11/Xatom.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <pthread.h>
#include <string>
#include <thread>
#include <Desktop/SEDesktopCapture.h>
#include <Desktop/SEXErrors.h>

namespace SEDesktopCaptureTools
{
	/// milliseconds; video or a game changes the whole screen every frame, and reading that back is the main cost
	static constexpr int s_iInterval = 100;
	/// rows to read at once, because the X server does nothing else meanwhile
	static constexpr int s_iStripHeight = 256;
	/// what belongs to no window is looked at in squares of this size
	static constexpr int s_iBlockSize = 16;
	/// milliseconds that the compositor may still show what the overlay no longer has
	static constexpr uint64 s_uiLinger = 150;
	static constexpr size_t s_uiMaxRects = 24;

	static uint64 GetTime()
	{
		return static_cast<uint64>( std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
	}

	struct SELayer
	{
		Window m_uiWindow = 0;
		/// on the monitor, borders and shadows included
		RECT m_Bounds = {};
		Visual* m_pVisual = nullptr;
		bool m_bTransparent = false;
		Damage m_uiDamage = 0;
		bool m_bDamaged = false;
		Pixmap m_uiPixmap = 0;
		Picture m_uiPicture = 0;
	};
}

using namespace SEDesktopCaptureTools;

struct SEDesktopCapture::SEReader
{
	SECaptureDesc m_Desc;
	int m_iWidth = 0;
	int m_iHeight = 0;

	/// for both threads
	std::mutex m_Mutex;
	std::condition_variable m_WakeUp;
	bool m_bStop = false;
	std::vector<uint32> m_Pixels;
	std::vector<RECT> m_NewRects;

	std::thread m_Thread;
	Display* m_pDisplay = nullptr;
	Window m_uiRoot = 0;
	int m_iDamageEvent = 0;
	XShmSegmentInfo m_Segment = {};
	bool m_bShared = false;
	std::vector<SELayer> m_Layers;
	bool m_bRescan = true;
	std::vector<RECT> m_Dirty;
	/// what is behind all windows
	std::vector<uint32> m_Base;
	Pixmap m_uiBase = 0;
	Picture m_uiBasePicture = 0;
	Pixmap m_uiResult = 0;
	Picture m_uiResultPicture = 0;
	int m_iNextStrip = 0;

	~SEReader()
	{
		if ( m_Thread.joinable() )
		{
			{
				const std::lock_guard<std::mutex> Lock( m_Mutex );
				m_bStop = true;
			}
			m_WakeUp.notify_all();
			m_Thread.join();
		}
		if ( m_bShared )
		{
			XShmDetach( m_pDisplay, &m_Segment );
			XSync( m_pDisplay, False );
			shmdt( m_Segment.shmaddr );
		}
		if ( m_pDisplay != nullptr )
		{
			// everything else goes with it
			XCloseDisplay( m_pDisplay );
		}
	}

	bool Open();
	void ThreadMain();
	void HandleEvents();
	void FindLayers();
	bool ReadLayer( Window _uiWindow, SELayer* _pLayer ) const;
	bool IsGuard( Window _uiWindow ) const;
	bool IsDesktop( Window _uiWindow ) const;
	void OpenLayer( SELayer* _pLayer );
	void CloseLayer( SELayer* _pLayer );
	void AddDamage( SELayer* _pLayer );
	void AddDirty( const RECT* _pRect );
	void ReadBase( int _iStrip, bool _bEverything );
	bool IsBaseShown( const RECT* _pBlock, uint64 _uiBefore ) const;
	void Render();
	/// into the shared memory, one row after the other
	const uint32* Read( Drawable _uiSource, int _iX, int _iY, int _iWidth, int _iHeight );
};

bool SEDesktopCapture::SEReader::Open()
{
	m_iWidth = m_Desc.m_Bounds.right - m_Desc.m_Bounds.left;
	m_iHeight = m_Desc.m_Bounds.bottom - m_Desc.m_Bounds.top;
	m_pDisplay = XOpenDisplay( nullptr );
	if ( m_pDisplay == nullptr )
	{
		return false;
	}
	const int iScreen = DefaultScreen( m_pDisplay );
	m_uiRoot = RootWindow( m_pDisplay, iScreen );
	int iEvent = 0;
	int iError = 0;
	int iMajor = 0;
	int iMinor = 0;
	if ( !XDamageQueryExtension( m_pDisplay, &m_iDamageEvent, &iError ) || !XCompositeQueryExtension( m_pDisplay, &iEvent, &iError )
		|| !XCompositeQueryVersion( m_pDisplay, &iMajor, &iMinor ) || ( iMajor == 0 && iMinor < 2 )
		|| !XFixesQueryExtension( m_pDisplay, &iEvent, &iError ) || !XFixesQueryVersion( m_pDisplay, &iMajor, &iMinor )
		|| !XRenderQueryExtension( m_pDisplay, &iEvent, &iError ) || !XShmQueryExtension( m_pDisplay ) || DefaultDepth( m_pDisplay, iScreen ) != 24 )
	{
		return false;
	}

	m_Segment.shmid = shmget( IPC_PRIVATE, static_cast<size_t>( m_iWidth ) * s_iStripHeight * sizeof( uint32 ), IPC_CREAT | 0600 );
	if ( m_Segment.shmid < 0 )
	{
		return false;
	}
	m_Segment.shmaddr = static_cast<char*>( shmat( m_Segment.shmid, nullptr, 0 ) );
	if ( m_Segment.shmaddr == reinterpret_cast<char*>( -1 ) )
	{
		shmctl( m_Segment.shmid, IPC_RMID, nullptr );
		return false;
	}
	const int iErrors = SEXErrors::GetCount();
	XShmAttach( m_pDisplay, &m_Segment );
	XSync( m_pDisplay, False );
	// goes away with the last one that uses it
	shmctl( m_Segment.shmid, IPC_RMID, nullptr );
	if ( SEXErrors::GetCount() != iErrors )
	{
		// an X server on another computer
		shmdt( m_Segment.shmaddr );
		return false;
	}
	m_bShared = true;

	XSelectInput( m_pDisplay, m_uiRoot, SubstructureNotifyMask );
	const XRenderPictFormat* pFormat = XRenderFindVisualFormat( m_pDisplay, DefaultVisual( m_pDisplay, iScreen ) );
	m_uiBase = XCreatePixmap( m_pDisplay, m_uiRoot, static_cast<unsigned>( m_iWidth ), static_cast<unsigned>( m_iHeight ), 24 );
	m_uiResult = XCreatePixmap( m_pDisplay, m_uiRoot, static_cast<unsigned>( m_iWidth ), static_cast<unsigned>( m_iHeight ), 24 );
	m_uiBasePicture = XRenderCreatePicture( m_pDisplay, m_uiBase, pFormat, 0, nullptr );
	m_uiResultPicture = XRenderCreatePicture( m_pDisplay, m_uiResult, pFormat, 0, nullptr );
	m_Base.assign( static_cast<size_t>( m_iWidth ) * m_iHeight, 0u );
	m_Pixels = m_Base;
	// the overlay is not there yet, so this is all desktop, windows included
	for ( int i = 0; i * s_iStripHeight < m_iHeight; ++i )
	{
		ReadBase( i, true );
	}
	const RECT Everything = { 0, 0, m_iWidth, m_iHeight };
	AddDirty( &Everything );
	FindLayers();
	Render();
	return true;
}

void SEDesktopCapture::SEReader::ThreadMain()
{
	pthread_setname_np( pthread_self(), "SECapture" );
	while ( true )
	{
		{
			std::unique_lock<std::mutex> Lock( m_Mutex );
			if ( m_WakeUp.wait_for( Lock, std::chrono::milliseconds( s_iInterval ), [ this ]() { return m_bStop; } ) )
			{
				return;
			}
		}
		HandleEvents();
		if ( m_bRescan )
		{
			FindLayers();
		}
		for ( SELayer& Layer : m_Layers )
		{
			if ( Layer.m_bDamaged )
			{
				AddDamage( &Layer );
			}
		}
		ReadBase( m_iNextStrip, false );
		m_iNextStrip = ( m_iNextStrip + 1 ) * s_iStripHeight < m_iHeight ? m_iNextStrip + 1 : 0;
		Render();
	}
}

void SEDesktopCapture::SEReader::HandleEvents()
{
	while ( XPending( m_pDisplay ) > 0 )
	{
		XEvent Event;
		XNextEvent( m_pDisplay, &Event );
		if ( Event.type == m_iDamageEvent + XDamageNotify )
		{
			const Damage uiDamage = reinterpret_cast<const XDamageNotifyEvent*>( &Event )->damage;
			for ( SELayer& Layer : m_Layers )
			{
				Layer.m_bDamaged = Layer.m_bDamaged || Layer.m_uiDamage == uiDamage;
			}
			continue;
		}
		m_bRescan = true;
		const Window uiGone = Event.type == UnmapNotify ? Event.xunmap.window : Event.type == DestroyNotify ? Event.xdestroywindow.window : 0;
		for ( size_t i = 0; i < m_Layers.size() && uiGone != 0; ++i )
		{
			if ( m_Layers[ i ].m_uiWindow == uiGone )
			{
				// even when it is back already, its pixels are elsewhere
				AddDirty( &m_Layers[ i ].m_Bounds );
				CloseLayer( &m_Layers[ i ] );
				m_Layers.erase( m_Layers.begin() + static_cast<std::ptrdiff_t>( i ) );
				break;
			}
		}
	}
}

/// GNOME does not unmap the windows that are minimized or on another workspace, but keeps them below this one.
bool SEDesktopCapture::SEReader::IsGuard( Window _uiWindow ) const
{
	Atom uiType = 0;
	int iFormat = 0;
	unsigned long uiItems = 0;
	unsigned long uiLeft = 0;
	unsigned char* pName = nullptr;
	XGetWindowProperty( m_pDisplay, _uiWindow, XInternAtom( m_pDisplay, "_NET_WM_NAME", False ), 0, 16, False, AnyPropertyType, &uiType, &iFormat, &uiItems, &uiLeft, &pName );
	const bool bGuard = pName != nullptr && iFormat == 8 && std::string( reinterpret_cast<const char*>( pName ), uiItems ) == "mutter guard window";
	if ( pName != nullptr )
	{
		XFree( pName );
	}
	return bGuard;
}

/// The desktop icons are a transparent window as large as the screen. They count as wallpaper.
bool SEDesktopCapture::SEReader::IsDesktop( Window _uiWindow ) const
{
	// the window manager may have put a frame around it
	Window uiRoot = 0;
	Window uiParent = 0;
	Window* pChildren = nullptr;
	unsigned int uiChildren = 0;
	std::vector<Window> Windows = { _uiWindow };
	if ( XQueryTree( m_pDisplay, _uiWindow, &uiRoot, &uiParent, &pChildren, &uiChildren ) && pChildren != nullptr )
	{
		Windows.insert( Windows.end(), pChildren, pChildren + (std::min)( uiChildren, 4u ) );
		XFree( pChildren );
	}
	const Atom uiDesktop = XInternAtom( m_pDisplay, "_NET_WM_WINDOW_TYPE_DESKTOP", False );
	for ( const Window uiWindow : Windows )
	{
		Atom uiType = 0;
		int iFormat = 0;
		unsigned long uiItems = 0;
		unsigned long uiLeft = 0;
		unsigned char* pTypes = nullptr;
		XGetWindowProperty( m_pDisplay, uiWindow, XInternAtom( m_pDisplay, "_NET_WM_WINDOW_TYPE", False ), 0, 1, False, XA_ATOM, &uiType, &iFormat, &uiItems, &uiLeft, &pTypes );
		const bool bDesktop = pTypes != nullptr && iFormat == 32 && uiItems > 0 && *reinterpret_cast<const Atom*>( pTypes ) == uiDesktop;
		if ( pTypes != nullptr )
		{
			XFree( pTypes );
		}
		if ( bDesktop )
		{
			return true;
		}
	}
	return false;
}

bool SEDesktopCapture::SEReader::ReadLayer( Window _uiWindow, SELayer* _pLayer ) const
{
	XWindowAttributes Attributes = {};
	if ( _uiWindow == m_Desc.m_uiHiddenWindow || !XGetWindowAttributes( m_pDisplay, _uiWindow, &Attributes )
		|| Attributes.map_state != IsViewable || Attributes.c_class != InputOutput )
	{
		return false;
	}
	_pLayer->m_uiWindow = _uiWindow;
	_pLayer->m_pVisual = Attributes.visual;
	_pLayer->m_bTransparent = Attributes.depth == 32;
	_pLayer->m_Bounds = { 0, 0, Attributes.width + 2 * Attributes.border_width, Attributes.height + 2 * Attributes.border_width };
	OffsetRect( &_pLayer->m_Bounds, Attributes.x - m_Desc.m_Bounds.left, Attributes.y - m_Desc.m_Bounds.top );
	const RECT Monitor = { 0, 0, m_iWidth, m_iHeight };
	RECT Shown = {};
	return IntersectRect( &Shown, &_pLayer->m_Bounds, &Monitor );
}

void SEDesktopCapture::SEReader::OpenLayer( SELayer* _pLayer )
{
	const int iErrors = SEXErrors::GetCount();
	_pLayer->m_uiPixmap = XCompositeNameWindowPixmap( m_pDisplay, _pLayer->m_uiWindow );
	XRenderPictFormat* pFormat = XRenderFindVisualFormat( m_pDisplay, _pLayer->m_pVisual );
	XSync( m_pDisplay, False );
	if ( SEXErrors::GetCount() != iErrors || pFormat == nullptr )
	{
		// drawn straight to the screen, or gone; without a picture it counts as wallpaper
		_pLayer->m_uiPixmap = 0;
		return;
	}
	_pLayer->m_uiPicture = XRenderCreatePicture( m_pDisplay, _pLayer->m_uiPixmap, pFormat, 0, nullptr );
	_pLayer->m_uiDamage = XDamageCreate( m_pDisplay, _pLayer->m_uiWindow, XDamageReportNonEmpty );
}

void SEDesktopCapture::SEReader::CloseLayer( SELayer* _pLayer )
{
	if ( _pLayer->m_uiPicture != 0 )
	{
		XRenderFreePicture( m_pDisplay, _pLayer->m_uiPicture );
		XFreePixmap( m_pDisplay, _pLayer->m_uiPixmap );
		XDamageDestroy( m_pDisplay, _pLayer->m_uiDamage );
	}
	_pLayer->m_uiPicture = 0;
}

void SEDesktopCapture::SEReader::FindLayers()
{
	m_bRescan = false;
	Window uiRoot = 0;
	Window uiParent = 0;
	Window* pWindows = nullptr;
	unsigned int uiWindows = 0;
	if ( !XQueryTree( m_pDisplay, m_uiRoot, &uiRoot, &uiParent, &pWindows, &uiWindows ) )
	{
		return;
	}
	// from the lowest to the highest
	std::vector<SELayer> Found;
	for ( unsigned int i = 0; i < uiWindows; ++i )
	{
		SELayer Layer;
		if ( ReadLayer( pWindows[ i ], &Layer ) )
		{
			Found.push_back( Layer );
		}
		else if ( IsGuard( pWindows[ i ] ) )
		{
			Found.clear();
		}
	}
	if ( pWindows != nullptr )
	{
		XFree( pWindows );
	}

	std::vector<SELayer> Old;
	Old.swap( m_Layers );
	size_t uiLast = 0;
	bool bReordered = false;
	for ( SELayer& Layer : Found )
	{
		const auto pOld = std::find_if( Old.begin(), Old.end(), [ &Layer ]( const SELayer& _Old ) { return _Old.m_uiWindow == Layer.m_uiWindow; } );
		if ( pOld == Old.end() )
		{
			if ( IsDesktop( Layer.m_uiWindow ) )
			{
				continue;
			}
			OpenLayer( &Layer );
			AddDirty( &Layer.m_Bounds );
			m_Layers.push_back( Layer );
			continue;
		}
		const size_t uiIndex = static_cast<size_t>( pOld - Old.begin() );
		bReordered = bReordered || uiIndex < uiLast;
		uiLast = uiIndex;
		const RECT New = Layer.m_Bounds;
		if ( !EqualRect( &New, &pOld->m_Bounds ) )
		{
			AddDirty( &pOld->m_Bounds );
			AddDirty( &New );
		}
		const bool bResized = New.right - New.left != pOld->m_Bounds.right - pOld->m_Bounds.left || New.bottom - New.top != pOld->m_Bounds.bottom - pOld->m_Bounds.top;
		if ( bResized || pOld->m_uiPicture == 0 )
		{
			CloseLayer( &*pOld );
			OpenLayer( &Layer );
		}
		else
		{
			Layer = *pOld;
			Layer.m_Bounds = New;
		}
		pOld->m_uiPicture = 0;
		pOld->m_uiWindow = 0;
		m_Layers.push_back( Layer );
	}
	for ( SELayer& Layer : Old )
	{
		if ( Layer.m_uiWindow != 0 )
		{
			AddDirty( &Layer.m_Bounds );
			CloseLayer( &Layer );
		}
	}
	for ( const SELayer& Layer : m_Layers )
	{
		if ( bReordered )
		{
			AddDirty( &Layer.m_Bounds );
		}
	}
}

void SEDesktopCapture::SEReader::AddDamage( SELayer* _pLayer )
{
	_pLayer->m_bDamaged = false;
	const XserverRegion uiRegion = XFixesCreateRegion( m_pDisplay, nullptr, 0 );
	XDamageSubtract( m_pDisplay, _pLayer->m_uiDamage, 0, uiRegion );
	int iRects = 0;
	XRectangle Bounds = {};
	XRectangle* pRects = XFixesFetchRegionAndBounds( m_pDisplay, uiRegion, &iRects, &Bounds );
	const bool bMany = iRects > 8;
	for ( int i = 0; pRects != nullptr && i < ( bMany ? 1 : iRects ); ++i )
	{
		const XRectangle* pRect = bMany ? &Bounds : &pRects[ i ];
		RECT Rect = { pRect->x, pRect->y, pRect->x + pRect->width, pRect->y + pRect->height };
		OffsetRect( &Rect, _pLayer->m_Bounds.left, _pLayer->m_Bounds.top );
		AddDirty( &Rect );
	}
	if ( pRects != nullptr )
	{
		XFree( pRects );
	}
	XFixesDestroyRegion( m_pDisplay, uiRegion );
}

void SEDesktopCapture::SEReader::AddDirty( const RECT* _pRect )
{
	const RECT Monitor = { 0, 0, m_iWidth, m_iHeight };
	RECT New = {};
	if ( !IntersectRect( &New, _pRect, &Monitor ) )
	{
		return;
	}
	// overlapping ones become one, so that nothing is read twice
	for ( size_t i = 0; i < m_Dirty.size(); )
	{
		RECT Common = {};
		if ( IntersectRect( &Common, &New, &m_Dirty[ i ] ) || m_Dirty.size() >= s_uiMaxRects )
		{
			UnionRect( &New, &New, &m_Dirty[ i ] );
			m_Dirty.erase( m_Dirty.begin() + static_cast<std::ptrdiff_t>( i ) );
			i = 0;
			continue;
		}
		++i;
	}
	m_Dirty.push_back( New );
}

const uint32* SEDesktopCapture::SEReader::Read( Drawable _uiSource, int _iX, int _iY, int _iWidth, int _iHeight )
{
	XImage* pImage = XShmCreateImage( m_pDisplay, DefaultVisual( m_pDisplay, DefaultScreen( m_pDisplay ) ), 24, ZPixmap, m_Segment.shmaddr, &m_Segment,
		static_cast<unsigned>( _iWidth ), static_cast<unsigned>( _iHeight ) );
	if ( pImage == nullptr )
	{
		return nullptr;
	}
	const bool bRead = pImage->bytes_per_line == _iWidth * static_cast<int>( sizeof( uint32 ) ) && XShmGetImage( m_pDisplay, _uiSource, pImage, _iX, _iY, AllPlanes );
	// the pixels are not its own
	pImage->data = nullptr;
	XDestroyImage( pImage );
	return bRead ? reinterpret_cast<const uint32*>( m_Segment.shmaddr ) : nullptr;
}

bool SEDesktopCapture::SEReader::IsBaseShown( const RECT* _pBlock, uint64 _uiBefore ) const
{
	const uint64 uiTime = m_Desc.m_pTiles->Get( _pBlock->left / SEOverlayTiles::s_iTileSize, _pBlock->top / SEOverlayTiles::s_iTileSize )->load();
	// s_uiShownNow is later than anything
	if ( uiTime != 0 && ( uiTime == SEOverlayTiles::s_uiShownNow || uiTime + s_uiLinger >= _uiBefore ) )
	{
		return false;
	}
	for ( const SELayer& Layer : m_Layers )
	{
		RECT Common = {};
		if ( Layer.m_uiPicture != 0 && IntersectRect( &Common, _pBlock, &Layer.m_Bounds ) )
		{
			return false;
		}
	}
	return true;
}

void SEDesktopCapture::SEReader::ReadBase( int _iStrip, bool _bEverything )
{
	const int iTop = _iStrip * s_iStripHeight;
	const int iHeight = (std::min)( s_iStripHeight, m_iHeight - iTop );
	const uint64 uiBefore = GetTime();
	const uint32* pPixels = Read( m_uiRoot, m_Desc.m_Bounds.left, m_Desc.m_Bounds.top + iTop, m_iWidth, iHeight );
	if ( pPixels == nullptr )
	{
		return;
	}
	XImage Image = {};
	Image.width = m_iWidth;
	Image.height = m_iHeight;
	Image.format = ZPixmap;
	Image.data = reinterpret_cast<char*>( m_Base.data() );
	Image.byte_order = LSBFirst;
	Image.bitmap_unit = 32;
	Image.bitmap_bit_order = LSBFirst;
	Image.bitmap_pad = 32;
	Image.depth = 24;
	Image.bytes_per_line = m_iWidth * static_cast<int>( sizeof( uint32 ) );
	Image.bits_per_pixel = 32;
	XInitImage( &Image );
	const GC pGc = DefaultGC( m_pDisplay, DefaultScreen( m_pDisplay ) );
	const auto Send = [ & ]( const RECT* _pRect )
	{
		XPutImage( m_pDisplay, m_uiBase, pGc, &Image, _pRect->left, _pRect->top, _pRect->left, _pRect->top,
			static_cast<unsigned>( _pRect->right - _pRect->left ), static_cast<unsigned>( _pRect->bottom - _pRect->top ) );
	};
	if ( _bEverything )
	{
		memcpy( &m_Base[ static_cast<size_t>( iTop ) * m_iWidth ], pPixels, static_cast<size_t>( m_iWidth ) * iHeight * sizeof( uint32 ) );
		const RECT Strip = { 0, iTop, m_iWidth, iTop + iHeight };
		Send( &Strip );
		return;
	}
	for ( int iY = iTop; iY < iTop + iHeight; iY += s_iBlockSize )
	{
		RECT Run = {};
		for ( int iX = 0; iX < m_iWidth; iX += s_iBlockSize )
		{
			const RECT Block = { iX, iY, (std::min)( iX + s_iBlockSize, m_iWidth ), (std::min)( iY + s_iBlockSize, iTop + iHeight ) };
			const size_t uiBytes = static_cast<size_t>( Block.right - Block.left ) * sizeof( uint32 );
			bool bChanged = false;
			for ( int iRow = Block.top; iRow < Block.bottom && !bChanged; ++iRow )
			{
				bChanged = memcmp( &m_Base[ static_cast<size_t>( iRow ) * m_iWidth + iX ], pPixels + static_cast<size_t>( iRow - iTop ) * m_iWidth + iX, uiBytes ) != 0;
			}
			if ( !bChanged || !IsBaseShown( &Block, uiBefore ) )
			{
				continue;
			}
			for ( int iRow = Block.top; iRow < Block.bottom; ++iRow )
			{
				memcpy( &m_Base[ static_cast<size_t>( iRow ) * m_iWidth + iX ], pPixels + static_cast<size_t>( iRow - iTop ) * m_iWidth + iX, uiBytes );
			}
			if ( Run.right == Block.left && !IsRectEmpty( &Run ) )
			{
				Run.right = Block.right;
				continue;
			}
			if ( !IsRectEmpty( &Run ) )
			{
				Send( &Run );
				AddDirty( &Run );
			}
			Run = Block;
		}
		if ( !IsRectEmpty( &Run ) )
		{
			Send( &Run );
			AddDirty( &Run );
		}
	}
}

void SEDesktopCapture::SEReader::Render()
{
	if ( m_Dirty.empty() )
	{
		return;
	}
	std::vector<XRectangle> Clip;
	for ( const RECT& Rect : m_Dirty )
	{
		Clip.push_back( { static_cast<short>( Rect.left ), static_cast<short>( Rect.top ),
			static_cast<unsigned short>( Rect.right - Rect.left ), static_cast<unsigned short>( Rect.bottom - Rect.top ) } );
	}
	XRenderSetPictureClipRectangles( m_pDisplay, m_uiResultPicture, 0, 0, Clip.data(), static_cast<int>( Clip.size() ) );
	XRenderComposite( m_pDisplay, PictOpSrc, m_uiBasePicture, 0, m_uiResultPicture, 0, 0, 0, 0, 0, 0, static_cast<unsigned>( m_iWidth ), static_cast<unsigned>( m_iHeight ) );
	for ( const SELayer& Layer : m_Layers )
	{
		if ( Layer.m_uiPicture != 0 )
		{
			XRenderComposite( m_pDisplay, Layer.m_bTransparent ? PictOpOver : PictOpSrc, Layer.m_uiPicture, 0, m_uiResultPicture, 0, 0, 0, 0,
				Layer.m_Bounds.left, Layer.m_Bounds.top, static_cast<unsigned>( Layer.m_Bounds.right - Layer.m_Bounds.left ),
				static_cast<unsigned>( Layer.m_Bounds.bottom - Layer.m_Bounds.top ) );
		}
	}
	for ( const RECT& Rect : m_Dirty )
	{
		const int iWidth = Rect.right - Rect.left;
		for ( int iTop = Rect.top; iTop < Rect.bottom; iTop += s_iStripHeight )
		{
			const RECT Strip = { Rect.left, iTop, Rect.right, (std::min)( iTop + s_iStripHeight, Rect.bottom ) };
			const uint32* pPixels = Read( m_uiResult, Strip.left, Strip.top, iWidth, Strip.bottom - Strip.top );
			if ( pPixels == nullptr )
			{
				continue;
			}
			const std::lock_guard<std::mutex> Lock( m_Mutex );
			for ( int iY = Strip.top; iY < Strip.bottom; ++iY )
			{
				memcpy( &m_Pixels[ static_cast<size_t>( iY ) * m_iWidth + Strip.left ], pPixels + static_cast<size_t>( iY - Strip.top ) * iWidth, static_cast<size_t>( iWidth ) * sizeof( uint32 ) );
			}
			m_NewRects.push_back( Strip );
			if ( m_NewRects.size() > 256 )
			{
				// nobody takes them
				m_NewRects.assign( 1, { 0, 0, m_iWidth, m_iHeight } );
			}
		}
	}
	m_Dirty.clear();
}

SEDesktopCapture::SEDesktopCapture() = default;

SEDesktopCapture::~SEDesktopCapture()
{
	Shutdown();
}

void SEDesktopCapture::Initialize( const SECaptureDesc* _pDesc )
{
	Shutdown();
	m_iWidth = _pDesc->m_Bounds.right - _pDesc->m_Bounds.left;
	m_iHeight = _pDesc->m_Bounds.bottom - _pDesc->m_Bounds.top;
	m_Pixels.assign( static_cast<size_t>( m_iWidth ) * m_iHeight, 0xFF808080u );
	if ( getenv( "WAYLAND_DISPLAY" ) != nullptr )
	{
		// there, only the windows of X11 programs could be read
		return;
	}
	m_pReader = std::make_unique<SEReader>();
	m_pReader->m_Desc = *_pDesc;
	if ( !m_pReader->Open() )
	{
		m_pReader.reset();
		return;
	}
	m_pReader->m_Thread = std::thread( &SEReader::ThreadMain, m_pReader.get() );
}

void SEDesktopCapture::Shutdown()
{
	m_bReady = false;
	m_pReader.reset();
}

void SEDesktopCapture::Update()
{
	if ( m_pReader == nullptr )
	{
		return;
	}
	const std::unique_lock<std::mutex> Lock( m_pReader->m_Mutex, std::try_to_lock );
	if ( !Lock.owns_lock() )
	{
		return;
	}
	for ( const RECT& Rect : m_pReader->m_NewRects )
	{
		for ( int iY = Rect.top; iY < Rect.bottom; ++iY )
		{
			const size_t uiStart = static_cast<size_t>( iY ) * m_iWidth + Rect.left;
			memcpy( &m_Pixels[ uiStart ], &m_pReader->m_Pixels[ uiStart ], static_cast<size_t>( Rect.right - Rect.left ) * sizeof( uint32 ) );
		}
		m_bReady = true;
	}
	m_pReader->m_NewRects.clear();
}
