// Copyright Split-E, LLC. All Rights Reserved.
#import <CoreMedia/CoreMedia.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <time.h>
#include <Desktop/SEDesktopCapture.h>

namespace SEDesktopCaptureTools
{
	/// milliseconds between two tries to open the stream
	static constexpr uint64 s_uiRetryInterval = 2000;
	/// video or a game changes the whole screen every frame, and copying that is the main cost
	static constexpr int s_iImagesPerSecond = 10;

	static uint64 GetTime()
	{
		return clock_gettime_nsec_np( CLOCK_UPTIME_RAW ) / 1000000u;
	}
}

using namespace SEDesktopCaptureTools;

/// Shared with ScreenCaptureKit's threads, which may still be busy with it after the capture is gone.
struct SEDesktopCapture::SEStream
{
	std::mutex m_Mutex;
	/// the newest image that the bugs have not seen
	CVPixelBufferRef m_pImage = nullptr;
	/// waiting for an answer from macOS, or running
	bool m_bOpen = false;
	/// the capture is gone
	bool m_bClosed = false;
	/// the user stopped it from the menu bar, and meant it
	bool m_bRefused = false;
	SCStream* m_pStream = nil;
	id m_pOutput = nil;

	~SEStream()
	{
		CVPixelBufferRelease( m_pImage );
	}

	static void Open( const std::shared_ptr<SEStream>& _pStream, const SECaptureDesc* _pDesc );
	static void Start( const std::shared_ptr<SEStream>& _pStream, const SECaptureDesc* _pDesc, SCShareableContent* _pContent );

	void Fail( NSError* _pError )
	{
		const std::lock_guard<std::mutex> Lock( m_Mutex );
		m_bOpen = false;
		m_bRefused = m_bRefused || ( [ _pError.domain isEqualToString:SCStreamErrorDomain ] && _pError.code == SCStreamErrorUserStopped );
		m_pStream = nil;
		m_pOutput = nil;
	}

	void TakeImage( CVPixelBufferRef _pImage )
	{
		const std::lock_guard<std::mutex> Lock( m_Mutex );
		CVPixelBufferRelease( m_pImage );
		m_pImage = m_bClosed ? nullptr : CVPixelBufferRetain( _pImage );
	}
};

@interface SECaptureOutput : NSObject <SCStreamOutput, SCStreamDelegate>
@property( nonatomic, copy ) void ( ^onImage )( CVPixelBufferRef );
@property( nonatomic, copy ) void ( ^onStop )( NSError* );
@end

@implementation SECaptureOutput

- (void)stream:(SCStream*)_pStream didOutputSampleBuffer:(CMSampleBufferRef)_pBuffer ofType:(SCStreamOutputType)_eType
{
	// one without an image says that nothing changed
	const CVPixelBufferRef pImage = CMSampleBufferIsValid( _pBuffer ) ? CMSampleBufferGetImageBuffer( _pBuffer ) : nullptr;
	if ( _eType == SCStreamOutputTypeScreen && pImage != nullptr )
	{
		self.onImage( pImage );
	}
}

- (void)stream:(SCStream*)_pStream didStopWithError:(NSError*)_pError
{
	self.onStop( _pError );
}

@end

void SEDesktopCapture::SEStream::Open( const std::shared_ptr<SEStream>& _pStream, const SECaptureDesc* _pDesc )
{
	const std::shared_ptr<SEStream> pStream = _pStream;
	const SECaptureDesc Desc = *_pDesc;
	{
		const std::lock_guard<std::mutex> Lock( pStream->m_Mutex );
		pStream->m_bOpen = true;
	}
	[ SCShareableContent getShareableContentExcludingDesktopWindows:NO onScreenWindowsOnly:YES completionHandler:^( SCShareableContent* _pContent, NSError* _pError )
	{
		if ( _pContent == nil )
		{
			pStream->Fail( _pError );
			return;
		}
		Start( pStream, &Desc, _pContent );
	} ];
}

void SEDesktopCapture::SEStream::Start( const std::shared_ptr<SEStream>& _pStream, const SECaptureDesc* _pDesc, SCShareableContent* _pContent )
{
	SCDisplay* pDisplay = nil;
	for ( SCDisplay* pEach in _pContent.displays )
	{
		pDisplay = pEach.displayID == _pDesc->m_uiDisplay ? pEach : pDisplay;
	}
	SCWindow* pHidden = nil;
	for ( SCWindow* pEach in _pContent.windows )
	{
		pHidden = pEach.windowID == _pDesc->m_uiHiddenWindow ? pEach : pHidden;
	}
	if ( pDisplay == nil || pHidden == nil )
	{
		// without the overlay to leave out, the bugs would read their own pixels
		_pStream->Fail( nil );
		return;
	}

	SCContentFilter* pFilter = [ [ SCContentFilter alloc ] initWithDisplay:pDisplay excludingWindows:@[ pHidden ] ];
	SCStreamConfiguration* pConfiguration = [ [ SCStreamConfiguration alloc ] init ];
	pConfiguration.width = static_cast<size_t>( _pDesc->m_iWidth );
	pConfiguration.height = static_cast<size_t>( _pDesc->m_iHeight );
	pConfiguration.pixelFormat = kCVPixelFormatType_32BGRA;
	pConfiguration.colorSpaceName = kCGColorSpaceSRGB;
	pConfiguration.minimumFrameInterval = CMTimeMake( 1, s_iImagesPerSecond );
	pConfiguration.showsCursor = NO;

	const std::shared_ptr<SEStream> pStream = _pStream;
	// weak, or the stream would keep itself
	const std::weak_ptr<SEStream> pWeak = _pStream;
	SECaptureOutput* pOutput = [ [ SECaptureOutput alloc ] init ];
	pOutput.onImage = ^( CVPixelBufferRef _pImage )
	{
		const std::shared_ptr<SEStream> pOwner = pWeak.lock();
		if ( pOwner != nullptr )
		{
			pOwner->TakeImage( _pImage );
		}
	};
	pOutput.onStop = ^( NSError* _pError )
	{
		const std::shared_ptr<SEStream> pOwner = pWeak.lock();
		if ( pOwner != nullptr )
		{
			pOwner->Fail( _pError );
		}
	};
	SCStream* pCapture = [ [ SCStream alloc ] initWithFilter:pFilter configuration:pConfiguration delegate:pOutput ];
	NSError* pError = nil;
	const dispatch_queue_t pQueue = dispatch_queue_create( "SEDesktopCapture", DISPATCH_QUEUE_SERIAL );
	if ( ![ pCapture addStreamOutput:pOutput type:SCStreamOutputTypeScreen sampleHandlerQueue:pQueue error:&pError ] )
	{
		_pStream->Fail( pError );
		return;
	}
	{
		const std::lock_guard<std::mutex> Lock( _pStream->m_Mutex );
		if ( _pStream->m_bClosed )
		{
			return;
		}
		_pStream->m_pStream = pCapture;
		_pStream->m_pOutput = pOutput;
	}
	[ pCapture startCaptureWithCompletionHandler:^( NSError* _pError )
	{
		if ( _pError != nil )
		{
			pStream->Fail( _pError );
			return;
		}
		const std::lock_guard<std::mutex> Lock( pStream->m_Mutex );
		if ( pStream->m_bClosed )
		{
			// it was too early to stop when the capture went away
			[ pCapture stopCaptureWithCompletionHandler:nil ];
		}
	} ];
}

SEDesktopCapture::SEDesktopCapture() = default;

SEDesktopCapture::~SEDesktopCapture()
{
	Shutdown();
}

bool SEDesktopCapture::IsAllowed()
{
	return CGPreflightScreenCaptureAccess();
}

void SEDesktopCapture::Initialize( const SECaptureDesc* _pDesc )
{
	Shutdown();
	m_Desc = *_pDesc;
	m_iWidth = _pDesc->m_iWidth;
	m_iHeight = _pDesc->m_iHeight;
	m_Pixels.assign( static_cast<size_t>( m_iWidth ) * m_iHeight, 0xFF808080u );
	m_pStream = std::make_shared<SEStream>();
	m_uiNextOpenTime = 0;
}

void SEDesktopCapture::Shutdown()
{
	m_bReady = false;
	if ( m_pStream == nullptr )
	{
		return;
	}
	{
		const std::lock_guard<std::mutex> Lock( m_pStream->m_Mutex );
		m_pStream->m_bClosed = true;
		[ m_pStream->m_pStream stopCaptureWithCompletionHandler:nil ];
		m_pStream->m_pStream = nil;
		m_pStream->m_pOutput = nil;
	}
	m_pStream.reset();
}

void SEDesktopCapture::Update()
{
	if ( m_pStream == nullptr )
	{
		return;
	}
	CVPixelBufferRef pImage = nullptr;
	bool bOpen = false;
	{
		const std::lock_guard<std::mutex> Lock( m_pStream->m_Mutex );
		std::swap( pImage, m_pStream->m_pImage );
		bOpen = m_pStream->m_bOpen || m_pStream->m_bRefused;
	}
	if ( !bOpen && GetTime() >= m_uiNextOpenTime )
	{
		m_uiNextOpenTime = GetTime() + s_uiRetryInterval;
		// asking for the stream without permission would bring up the question again and again
		if ( IsAllowed() )
		{
			SEStream::Open( m_pStream, &m_Desc );
		}
	}
	if ( pImage == nullptr )
	{
		return;
	}

	if ( static_cast<int>( CVPixelBufferGetWidth( pImage ) ) == m_iWidth && static_cast<int>( CVPixelBufferGetHeight( pImage ) ) == m_iHeight
		&& CVPixelBufferLockBaseAddress( pImage, kCVPixelBufferLock_ReadOnly ) == kCVReturnSuccess )
	{
		const byte* pSource = static_cast<const byte*>( CVPixelBufferGetBaseAddress( pImage ) );
		const size_t uiPitch = CVPixelBufferGetBytesPerRow( pImage );
		for ( int iY = 0; iY < m_iHeight; ++iY )
		{
			memcpy( &m_Pixels[ static_cast<size_t>( iY ) * m_iWidth ], pSource + iY * uiPitch, static_cast<size_t>( m_iWidth ) * sizeof( uint32 ) );
		}
		CVPixelBufferUnlockBaseAddress( pImage, kCVPixelBufferLock_ReadOnly );
		m_bReady = true;
	}
	CVPixelBufferRelease( pImage );
}
