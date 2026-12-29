// Copyright Split-E, LLC. All Rights Reserved.
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <thread>
#include <App/SEMainThread.h>
#include <Desktop/SEDesktop.h>

namespace SEDesktopTools
{
	/// keeps fast displays to 60 frames a second, which halves the work on a 120 Hz one
	static constexpr double s_fFrameTime = 1.0 / 60.0;
	/// points that a trackpad scrolls for what a wheel does in one notch
	static constexpr double s_fNotch = 40.0;
	/// windows smaller than this are not something to work in
	static constexpr double s_fSmallestWindow = 60.0;

	struct SEWindow
	{
		uint64 m_uiId = 0;
		/// points from the upper left of the main display
		CGRect m_Bounds = {};
		bool m_bShown = false;
	};

	static bool ReadWindow( NSDictionary* _pInfo, SEWindow* _pWindow )
	{
		_pWindow->m_uiId = [ _pInfo[ (__bridge NSString*)kCGWindowNumber ] unsignedLongLongValue ];
		_pWindow->m_bShown = [ _pInfo[ (__bridge NSString*)kCGWindowIsOnscreen ] boolValue ];
		const CFDictionaryRef pBounds = (__bridge CFDictionaryRef)_pInfo[ (__bridge NSString*)kCGWindowBounds ];
		return pBounds != nullptr && CGRectMakeWithDictionaryRepresentation( pBounds, &_pWindow->m_Bounds );
	}

	/// much cheaper than going through all windows; false when it is gone
	static bool FindWindow( uint64 _uiId, SEWindow* _pWindow )
	{
		const void* pId = reinterpret_cast<const void*>( static_cast<uintptr_t>( _uiId ) );
		const CFArrayRef pIds = CFArrayCreate( nullptr, &pId, 1, nullptr );
		NSArray* pInfos = CFBridgingRelease( CGWindowListCreateDescriptionFromArray( pIds ) );
		CFRelease( pIds );
		return pInfos.count > 0 && ReadWindow( pInfos[ 0 ], _pWindow );
	}

	/// the frontmost ordinary window
	static bool FindFrontWindow( SEWindow* _pWindow )
	{
		NSArray* pInfos = CFBridgingRelease( CGWindowListCopyWindowInfo( kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID ) );
		for ( NSDictionary* pInfo in pInfos )
		{
			if ( [ pInfo[ (__bridge NSString*)kCGWindowLayer ] intValue ] == 0 && [ pInfo[ (__bridge NSString*)kCGWindowAlpha ] doubleValue ] > 0.0
				&& ReadWindow( pInfo, _pWindow ) && _pWindow->m_Bounds.size.width >= s_fSmallestWindow && _pWindow->m_Bounds.size.height >= s_fSmallestWindow )
			{
				return true;
			}
		}
		return false;
	}

	/// Keeps an eye on the front window from a queue of its own, because macOS may take half a frame to answer.
	class SEWindowWatch
	{
	public:
		static std::shared_ptr<SEWindowWatch> Start()
		{
			const std::shared_ptr<SEWindowWatch> pWatch = std::make_shared<SEWindowWatch>();
			const dispatch_queue_t pQueue = dispatch_queue_create( "SEWindowWatch", dispatch_queue_attr_make_with_qos_class( DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0 ) );
			const dispatch_source_t pTimer = dispatch_source_create( DISPATCH_SOURCE_TYPE_TIMER, 0, 0, pQueue );
			dispatch_source_set_timer( pTimer, DISPATCH_TIME_NOW, static_cast<uint64_t>( s_fFrameTime * NSEC_PER_SEC ), NSEC_PER_MSEC );
			dispatch_source_set_event_handler( pTimer, ^{
				@autoreleasepool
				{
					pWatch->Look();
				}
			} );
			dispatch_resume( pTimer );
			pWatch->m_pTimer = pTimer;
			return pWatch;
		}

		void Stop()
		{
			// lets go of the handler, and that of us
			dispatch_source_cancel( m_pTimer );
			m_pTimer = nil;
		}

		/// without an id when there is none
		SEWindow GetWindow()
		{
			const std::lock_guard<std::mutex> Lock( m_Mutex );
			return m_Window;
		}

	private:
		void Look()
		{
			SEWindow Window;
			// going through all windows costs too much for every frame
			const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
			bool bFound = false;
			if ( Now >= m_NextSearch )
			{
				m_NextSearch = Now + std::chrono::milliseconds( 100 );
				bFound = FindFrontWindow( &Window );
			}
			else if ( m_uiId != 0 )
			{
				bFound = FindWindow( m_uiId, &Window ) && Window.m_bShown;
			}
			m_uiId = bFound ? Window.m_uiId : 0;
			const std::lock_guard<std::mutex> Lock( m_Mutex );
			m_Window = bFound ? Window : SEWindow();
		}

		dispatch_source_t m_pTimer = nil;
		std::mutex m_Mutex;
		SEWindow m_Window;
		/// only for the queue
		uint64 m_uiId = 0;
		std::chrono::steady_clock::time_point m_NextSearch;
	};
}

using namespace SEDesktopTools;

/// Goes over the menu bar and the Dock, and never becomes the window that the user types in.
@interface SEOverlayPanel : NSPanel
@end

@implementation SEOverlayPanel

- (NSRect)constrainFrameRect:(NSRect)_Frame toScreen:(NSScreen*)_pScreen
{
	return _Frame;
}

- (BOOL)canBecomeKeyWindow
{
	return NO;
}

- (BOOL)canBecomeMainWindow
{
	return NO;
}

@end

/// Takes the mouse while the user holds a tool.
@interface SEOverlayView : NSView
- (SEMouseInput)takeMouseInput;
- (void)letGo;
/// what came in so far
- (void)forget;
@end

@implementation SEOverlayView
{
	std::mutex m_Mutex;
	SEMouseInput m_Mouse;
	double m_fScrolled;
}

- (SEMouseInput)takeMouseInput
{
	const std::lock_guard<std::mutex> Lock( m_Mutex );
	const SEMouseInput Input = m_Mouse;
	m_Mouse.m_iPresses = 0;
	m_Mouse.m_iWheel = 0;
	m_Mouse.m_bLetGo = false;
	return Input;
}

- (void)letGo
{
	const std::lock_guard<std::mutex> Lock( m_Mutex );
	m_Mouse.m_bLetGo = true;
}

- (void)forget
{
	const std::lock_guard<std::mutex> Lock( m_Mutex );
	m_Mouse = SEMouseInput();
}

- (BOOL)acceptsFirstMouse:(NSEvent*)_pEvent
{
	return YES;
}

- (void)mouseDown:(NSEvent*)_pEvent
{
	const std::lock_guard<std::mutex> Lock( m_Mutex );
	++m_Mouse.m_iPresses;
	m_Mouse.m_bDown = true;
}

- (void)mouseUp:(NSEvent*)_pEvent
{
	const std::lock_guard<std::mutex> Lock( m_Mutex );
	m_Mouse.m_bDown = false;
}

- (void)rightMouseDown:(NSEvent*)_pEvent
{
}

- (void)rightMouseUp:(NSEvent*)_pEvent
{
	// not when the button goes down, or the window below would get the other half of the click
	[ self letGo ];
}

- (void)scrollWheel:(NSEvent*)_pEvent
{
	const std::lock_guard<std::mutex> Lock( m_Mutex );
	if ( !_pEvent.hasPreciseScrollingDeltas )
	{
		m_Mouse.m_iWheel += _pEvent.scrollingDeltaY > 0.0 ? 1 : _pEvent.scrollingDeltaY < 0.0 ? -1 : 0;
		return;
	}
	if ( _pEvent.phase == NSEventPhaseBegan )
	{
		m_fScrolled = 0.0;
	}
	if ( _pEvent.momentumPhase == NSEventPhaseNone )
	{
		m_fScrolled += _pEvent.scrollingDeltaY;
		const int iNotches = static_cast<int>( m_fScrolled / s_fNotch );
		m_Mouse.m_iWheel += iNotches;
		m_fScrolled -= iNotches * s_fNotch;
	}
}

@end

struct SEDesktop::SEOverlay
{
	SEOverlayPanel* m_pPanel = nil;
	SEOverlayView* m_pView = nil;
	CAMetalLayer* m_pLayer = nil;
	id<MTLDevice> m_pDevice = nil;
	id<MTLCommandQueue> m_pQueue = nil;
	/// what the canvas looked like last
	id<MTLTexture> m_pTexture = nil;
	id<MTLCommandBuffer> m_pLastCopy = nil;
	id m_pObserver = nil;
	/// where the user was before taking a tool; nil when that was here
	NSRunningApplication* m_pBefore = nil;
	bool m_bPointerHidden = false;
	EventHotKeyRef m_pEscape = nullptr;
	EventHandlerRef m_pEscapeHandler = nullptr;
	std::atomic<bool> m_bDisplayChanged = false;
	uint32 m_uiDisplay = 0;
	uint32 m_uiWindow = 0;
	int m_iWidth = 0;
	int m_iHeight = 0;
	std::shared_ptr<SEWindowWatch> m_pWatch;

	/// these four only on the main thread
	bool Open( float* _pDpiScale, bool _bRecordable );
	void Close();
	void Grab( bool _bGrabbing );
	void HidePointer( bool _bHidden );

	static OSStatus OnEscape( EventHandlerCallRef, EventRef, void* _pUser )
	{
		[ static_cast<SEOverlay*>( _pUser )->m_pView letGo ];
		return noErr;
	}
};

bool SEDesktop::SEOverlay::Open( float* _pDpiScale, bool _bRecordable )
{
	// the first one has the menu bar, and is where the coordinates start
	NSScreen* pScreen = NSScreen.screens.firstObject;
	m_pDevice = MTLCreateSystemDefaultDevice();
	if ( pScreen == nil || m_pDevice == nil )
	{
		return false;
	}
	const NSRect Frame = pScreen.frame;
	const double fScale = pScreen.backingScaleFactor;
	*_pDpiScale = static_cast<float>( fScale );
	m_uiDisplay = [ pScreen.deviceDescription[ @"NSScreenNumber" ] unsignedIntValue ];
	m_iWidth = static_cast<int>( std::lround( Frame.size.width * fScale ) );
	m_iHeight = static_cast<int>( std::lround( Frame.size.height * fScale ) );

	const id<MTLDevice> pDevice = m_pDevice;
	m_pQueue = [ pDevice newCommandQueue ];
	MTLTextureDescriptor* pTexture = [ MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
		width:static_cast<NSUInteger>( m_iWidth ) height:static_cast<NSUInteger>( m_iHeight ) mipmapped:NO ];
	pTexture.usage = MTLTextureUsageShaderRead;
	m_pTexture = [ pDevice newTextureWithDescriptor:pTexture ];

	m_pLayer = [ CAMetalLayer layer ];
	m_pLayer.device = pDevice;
	m_pLayer.pixelFormat = MTLPixelFormatBGRA8Unorm;
	m_pLayer.framebufferOnly = NO;
	m_pLayer.opaque = NO;
	m_pLayer.maximumDrawableCount = 2;
	m_pLayer.contentsScale = fScale;
	m_pLayer.drawableSize = CGSizeMake( m_iWidth, m_iHeight );
	const CGColorSpaceRef pColors = CGColorSpaceCreateWithName( kCGColorSpaceSRGB );
	m_pLayer.colorspace = pColors;
	CGColorSpaceRelease( pColors );

	m_pPanel = [ [ SEOverlayPanel alloc ] initWithContentRect:Frame styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
		backing:NSBackingStoreBuffered defer:NO ];
	m_pPanel.releasedWhenClosed = NO;
	m_pPanel.title = @"SE Desktop Bugs";
	m_pPanel.opaque = NO;
	m_pPanel.backgroundColor = NSColor.clearColor;
	m_pPanel.hasShadow = NO;
	m_pPanel.hidesOnDeactivate = NO;
	m_pPanel.ignoresMouseEvents = YES;
	m_pPanel.animationBehavior = NSWindowAnimationBehaviorNone;
	m_pPanel.level = NSScreenSaverWindowLevel;
	m_pPanel.sharingType = _bRecordable ? NSWindowSharingReadOnly : NSWindowSharingNone;
	m_pPanel.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorStationary
		| NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorIgnoresCycle;
	m_pView = [ [ SEOverlayView alloc ] initWithFrame:NSMakeRect( 0.0, 0.0, Frame.size.width, Frame.size.height ) ];
	m_pView.layer = m_pLayer;
	m_pView.wantsLayer = YES;
	[ m_pView setAccessibilityElement:NO ];
	m_pPanel.contentView = m_pView;
	[ m_pPanel setFrame:Frame display:NO ];
	[ m_pPanel orderFrontRegardless ];
	m_uiWindow = static_cast<uint32>( m_pPanel.windowNumber );

	std::atomic<bool>* pChanged = &m_bDisplayChanged;
	m_pObserver = [ NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidChangeScreenParametersNotification object:nil queue:nil
		usingBlock:^( NSNotification* ) { *pChanged = true; } ];
	m_pWatch = SEWindowWatch::Start();
	return m_pQueue != nil && m_pTexture != nil;
}

void SEDesktop::SEOverlay::Close()
{
	Grab( false );
	if ( m_pWatch != nullptr )
	{
		m_pWatch->Stop();
		m_pWatch.reset();
	}
	if ( m_pObserver != nil )
	{
		[ NSNotificationCenter.defaultCenter removeObserver:m_pObserver ];
		m_pObserver = nil;
	}
	[ m_pPanel orderOut:nil ];
	[ m_pPanel close ];
	m_pPanel = nil;
	m_pView = nil;
}

void SEDesktop::SEOverlay::Grab( bool _bGrabbing )
{
	if ( m_pPanel == nil )
	{
		return;
	}
	m_pPanel.ignoresMouseEvents = !_bGrabbing;
	[ m_pView forget ];
	HidePointer( _bGrabbing );
	if ( _bGrabbing && m_pEscape == nullptr )
	{
		// a hot key, because the overlay never has the keyboard
		const EventTypeSpec Type = { kEventClassKeyboard, kEventHotKeyPressed };
		const EventHotKeyID Id = { 'SEDB', 1 };
		InstallEventHandler( GetApplicationEventTarget(), OnEscape, 1, &Type, this, &m_pEscapeHandler );
		RegisterEventHotKey( kVK_Escape, 0, Id, GetApplicationEventTarget(), 0, &m_pEscape );
	}
	if ( !_bGrabbing && m_pEscape != nullptr )
	{
		UnregisterEventHotKey( m_pEscape );
		m_pEscape = nullptr;
	}
	if ( !_bGrabbing && m_pEscapeHandler != nullptr )
	{
		RemoveEventHandler( m_pEscapeHandler );
		m_pEscapeHandler = nullptr;
	}
}

void SEDesktop::SEOverlay::HidePointer( bool _bHidden )
{
	if ( m_bPointerHidden == _bHidden )
	{
		return;
	}
	m_bPointerHidden = _bHidden;
	if ( _bHidden )
	{
		// the tool is the pointer, and macOS only lets the active app hide the other one
		NSRunningApplication* pFront = NSWorkspace.sharedWorkspace.frontmostApplication;
		m_pBefore = [ pFront isEqual:NSRunningApplication.currentApplication ] ? nil : pFront;
		[ NSApp activateIgnoringOtherApps:YES ];
		[ NSCursor hide ];
		return;
	}
	[ NSCursor unhide ];
	if ( NSApp.active )
	{
		[ m_pBefore activateWithOptions:0 ];
	}
	m_pBefore = nil;
}

SEDesktop::SEDesktop() = default;

SEDesktop::~SEDesktop()
{
	Shutdown();
}

bool SEDesktop::Initialize()
{
	@autoreleasepool
	{
		if ( !CreateOverlay() )
		{
			return false;
		}
		m_Canvas.Resize( m_pOverlay->m_iWidth, m_pOverlay->m_iHeight );
		SECaptureDesc Capture;
		Capture.m_uiDisplay = m_pOverlay->m_uiDisplay;
		Capture.m_uiHiddenWindow = m_pOverlay->m_uiWindow;
		Capture.m_iWidth = m_pOverlay->m_iWidth;
		Capture.m_iHeight = m_pOverlay->m_iHeight;
		m_Capture.Initialize( &Capture );
		return true;
	}
}

bool SEDesktop::CreateOverlay()
{
	m_pOverlay = std::make_unique<SEOverlay>();
	m_bGrabbing = false;
	m_bUnseen = false;
	bool bOpen = false;
	SEMainThread::Run( [ this, &bOpen ]()
	{
		bOpen = m_pOverlay->Open( &m_fDpiScale, m_bRecordable );
	} );
	return bOpen;
}

void SEDesktop::Shutdown()
{
	@autoreleasepool
	{
		m_Capture.Shutdown();
		m_bGrabbing = false;
		if ( m_pOverlay != nullptr )
		{
			SEMainThread::Run( [ this ]()
			{
				m_pOverlay->Close();
			} );
			m_pOverlay.reset();
		}
	}
}

void SEDesktop::BeginFrame()
{
	@autoreleasepool
	{
		m_Capture.Update();
	}
	m_Canvas.BeginFrame();
}

bool SEDesktop::EndFrame()
{
	if ( m_pOverlay->m_bDisplayChanged )
	{
		return false;
	}
	m_Canvas.CollectDirtyRects( &m_DirtyRects );
	if ( m_DirtyRects.empty() && !m_bUnseen )
	{
		std::this_thread::sleep_for( std::chrono::duration<double>( s_fFrameTime ) );
		return true;
	}

	@autoreleasepool
	{
		// the texture may not change while the last frame is still being copied from it
		[ m_pOverlay->m_pLastCopy waitUntilCompleted ];
		m_pOverlay->m_pLastCopy = nil;
		const NSUInteger uiPitch = static_cast<NSUInteger>( m_Canvas.GetWidth() ) * sizeof( uint32 );
		for ( const RECT& Rect : m_DirtyRects )
		{
			const MTLRegion Region = MTLRegionMake2D( static_cast<NSUInteger>( Rect.left ), static_cast<NSUInteger>( Rect.top ),
				static_cast<NSUInteger>( Rect.right - Rect.left ), static_cast<NSUInteger>( Rect.bottom - Rect.top ) );
			const uint32* pSource = m_Canvas.GetPixels() + static_cast<size_t>( Rect.top ) * m_Canvas.GetWidth() + Rect.left;
			[ m_pOverlay->m_pTexture replaceRegion:Region mipmapLevel:0 withBytes:pSource bytesPerRow:uiPitch ];
		}

		// waits for the display
		const id<CAMetalDrawable> pDrawable = [ m_pOverlay->m_pLayer nextDrawable ];
		m_bUnseen = pDrawable == nil;
		if ( m_bUnseen )
		{
			// it is probably off
			std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
			return true;
		}
		const id<MTLCommandBuffer> pCommands = [ m_pOverlay->m_pQueue commandBuffer ];
		const id<MTLBlitCommandEncoder> pCopy = [ pCommands blitCommandEncoder ];
		[ pCopy copyFromTexture:m_pOverlay->m_pTexture toTexture:pDrawable.texture ];
		[ pCopy endEncoding ];
		[ pCommands presentDrawable:pDrawable afterMinimumDuration:s_fFrameTime ];
		[ pCommands commit ];
		m_pOverlay->m_pLastCopy = pCommands;
	}
	return true;
}

void SEDesktop::SetRecordable( bool _bRecordable )
{
	m_bRecordable = _bRecordable;
	if ( m_pOverlay != nullptr )
	{
		SEMainThread::Run( [ this ]()
		{
			m_pOverlay->m_pPanel.sharingType = m_bRecordable ? NSWindowSharingReadOnly : NSWindowSharingNone;
		} );
	}
}

SEVec2 SEDesktop::GetCursor() const
{
	const CGEventRef pEvent = CGEventCreate( nullptr );
	const CGPoint Point = pEvent != nullptr ? CGEventGetLocation( pEvent ) : CGPointZero;
	if ( pEvent != nullptr )
	{
		CFRelease( pEvent );
	}
	return { static_cast<float>( Point.x ) * m_fDpiScale, static_cast<float>( Point.y ) * m_fDpiScale };
}

bool SEDesktop::IsButtonDown()
{
	return CGEventSourceButtonState( kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft );
}

void SEDesktop::SetGrabbing( bool _bGrabbing )
{
	if ( m_bGrabbing == _bGrabbing || m_pOverlay == nullptr )
	{
		return;
	}
	m_bGrabbing = _bGrabbing;
	SEMainThread::Run( [ this ]()
	{
		m_pOverlay->Grab( m_bGrabbing );
	} );
}

SEMouseInput SEDesktop::TakeMouseInput()
{
	SEMouseInput Input = [ m_pOverlay->m_pView takeMouseInput ];
	Input.m_vPosition = GetCursor();
	return Input;
}

SEActiveWindow SEDesktop::GetActiveWindow() const
{
	SEActiveWindow Active;
	const SEWindow Window = m_pOverlay->m_pWatch->GetWindow();
	if ( Window.m_uiId == 0 )
	{
		return Active;
	}
	Active.m_Rect.left = static_cast<int>( std::lround( CGRectGetMinX( Window.m_Bounds ) * m_fDpiScale ) );
	Active.m_Rect.top = static_cast<int>( std::lround( CGRectGetMinY( Window.m_Bounds ) * m_fDpiScale ) );
	Active.m_Rect.right = static_cast<int>( std::lround( CGRectGetMaxX( Window.m_Bounds ) * m_fDpiScale ) );
	Active.m_Rect.bottom = static_cast<int>( std::lround( CGRectGetMaxY( Window.m_Bounds ) * m_fDpiScale ) );
	const RECT Screen = { 0, 0, m_Canvas.GetWidth(), m_Canvas.GetHeight() };
	RECT Shown = {};
	if ( !IntersectRect( &Shown, &Active.m_Rect, &Screen ) )
	{
		return SEActiveWindow();
	}
	const float fShare = static_cast<float>( Shown.right - Shown.left ) * ( Shown.bottom - Shown.top ) / ( static_cast<float>( Screen.right ) * Screen.bottom );
	Active.m_bValid = fShare < 0.8f;
	Active.m_uiId = Window.m_uiId;
	return Active;
}

bool SEActiveWindow::IsShown( uint64 _uiId )
{
	@autoreleasepool
	{
		SEWindow Window;
		return FindWindow( _uiId, &Window ) && Window.m_bShown;
	}
}
