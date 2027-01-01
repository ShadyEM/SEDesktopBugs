// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cstring>
#include <Desktop/SEDesktopCapture.h>

bool SEDesktopCapture::Initialize( ID3D11Device* _pDevice, IDXGIOutput1* _pOutput )
{
	m_pDevice = _pDevice;
	m_pOutput = _pOutput;
	_pDevice->GetImmediateContext( &m_pContext );

	DXGI_OUTPUT_DESC OutputDesc = {};
	_pOutput->GetDesc( &OutputDesc );
	m_iWidth = OutputDesc.DesktopCoordinates.right - OutputDesc.DesktopCoordinates.left;
	m_iHeight = OutputDesc.DesktopCoordinates.bottom - OutputDesc.DesktopCoordinates.top;
	m_Pixels.assign( static_cast<size_t>( m_iWidth ) * m_iHeight, 0xFF808080u );

	D3D11_TEXTURE2D_DESC Desc = {};
	Desc.Width = m_iWidth;
	Desc.Height = m_iHeight;
	Desc.MipLevels = 1;
	Desc.ArraySize = 1;
	Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	Desc.SampleDesc.Count = 1;
	Desc.Usage = D3D11_USAGE_STAGING;
	Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	if ( FAILED( _pDevice->CreateTexture2D( &Desc, nullptr, &m_pStaging ) ) )
	{
		return false;
	}

	OpenDuplication();
	return true;
}

void SEDesktopCapture::OpenDuplication()
{
	// refused while the UAC prompt or lock screen is up, so failure means try again shortly
	// sooner with a material, which is gone until then
	m_uiNextOpenTime = GetTickCount64() + ( m_bLive ? 100 : 1000 );
	m_pDuplication.Reset();
	if ( FAILED( m_pOutput->DuplicateOutput( m_pDevice.Get(), &m_pDuplication ) ) )
	{
		return;
	}

	DXGI_OUTDUPL_DESC Desc = {};
	m_pDuplication->GetDesc( &Desc );
	// a rotated monitor hands over an unrotated image, which this class does not support yet
	if ( static_cast<int>( Desc.ModeDesc.Width ) != m_iWidth || static_cast<int>( Desc.ModeDesc.Height ) != m_iHeight
		|| Desc.Rotation > DXGI_MODE_ROTATION_IDENTITY )
	{
		m_pDuplication.Reset();
		return;
	}
	m_bNeedsFullCopy = true;
}

bool SEDesktopCapture::SetLive( bool _bLive )
{
	if ( m_bLive == _bLive )
	{
		return true;
	}
	m_bLive = false;
	m_bLiveReady = false;
	m_pLiveView.Reset();
	m_pLive.Reset();
	if ( !_bLive )
	{
		return true;
	}

	D3D11_TEXTURE2D_DESC Desc = {};
	Desc.Width = m_iWidth;
	Desc.Height = m_iHeight;
	Desc.MipLevels = 0;
	Desc.ArraySize = 1;
	Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	Desc.SampleDesc.Count = 1;
	Desc.Usage = D3D11_USAGE_DEFAULT;
	// mips are made by drawing
	Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
	Desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	if ( FAILED( m_pDevice->CreateTexture2D( &Desc, nullptr, &m_pLive ) ) || FAILED( m_pDevice->CreateShaderResourceView( m_pLive.Get(), nullptr, &m_pLiveView ) ) )
	{
		return false;
	}
	m_bLive = true;
	if ( m_bReady )
	{
		// a desktop on which nothing moves sends no new picture, so start with the one from the CPU
		m_pContext->UpdateSubresource( m_pLive.Get(), 0, nullptr, m_Pixels.data(), m_iWidth * sizeof( uint32 ), 0 );
		m_pContext->GenerateMips( m_pLiveView.Get() );
		m_bLiveReady = true;
		++m_uiLiveVersion;
	}
	return true;
}

void SEDesktopCapture::Update()
{
	if ( !m_PendingRects.empty() )
	{
		ReadPendingRects();
	}
	const uint64 uiNow = GetTickCount64();
	if ( m_pDuplication == nullptr )
	{
		if ( uiNow >= m_uiNextOpenTime )
		{
			OpenDuplication();
		}
		return;
	}

	// changes add up in the duplication until the next acquire, so none are missed
	const bool bReadBack = m_PendingRects.empty() && uiNow >= m_uiNextAcquireTime;
	if ( !bReadBack && !m_bLive )
	{
		return;
	}

	DXGI_OUTDUPL_FRAME_INFO Info = {};
	Microsoft::WRL::ComPtr<IDXGIResource> pResource;
	const HRESULT hResult = m_pDuplication->AcquireNextFrame( 0, &Info, &pResource );
	if ( FAILED( hResult ) && hResult != DXGI_ERROR_WAIT_TIMEOUT )
	{
		m_pDuplication.Reset();
		m_bLiveReady = false;
		return;
	}
	if ( SUCCEEDED( hResult ) )
	{
		Microsoft::WRL::ComPtr<ID3D11Texture2D> pDesktop;
		// a zero present time is a cursor-only update
		if ( Info.LastPresentTime.QuadPart != 0 && SUCCEEDED( pResource.As( &pDesktop ) ) )
		{
			CollectChangedRects( &Info );
			if ( m_bLive )
			{
				m_pContext->CopySubresourceRegion( m_pLive.Get(), 0, 0, 0, 0, pDesktop.Get(), 0, nullptr );
				m_pContext->GenerateMips( m_pLiveView.Get() );
				m_iLiveTime = Info.LastPresentTime.QuadPart;
				m_bLiveReady = true;
				++m_uiLiveVersion;
			}
			else
			{
				ReadBack( pDesktop.Get() );
			}
		}
		m_pDuplication->ReleaseFrame();
		m_uiNextAcquireTime = m_bLive ? m_uiNextAcquireTime : uiNow + s_uiAcquireInterval;
	}
	// also when the last change was some frames ago
	if ( m_bLive && m_bLiveReady && bReadBack && !m_ChangedRects.empty() )
	{
		ReadBack( m_pLive.Get() );
		m_uiNextAcquireTime = uiNow + s_uiAcquireInterval;
	}
}

void SEDesktopCapture::ReadBack( ID3D11Texture2D* _pSource )
{
	m_PendingRects.swap( m_ChangedRects );
	m_ChangedRects.clear();
	for ( const RECT& Rect : m_PendingRects )
	{
		const D3D11_BOX Box = { static_cast<UINT>( Rect.left ), static_cast<UINT>( Rect.top ), 0,
			static_cast<UINT>( Rect.right ), static_cast<UINT>( Rect.bottom ), 1 };
		m_pContext->CopySubresourceRegion( m_pStaging.Get(), 0, Box.left, Box.top, 0, _pSource, 0, &Box );
	}
}

void SEDesktopCapture::CollectChangedRects( const DXGI_OUTDUPL_FRAME_INFO* _pInfo )
{
	const RECT Full = { 0, 0, m_iWidth, m_iHeight };
	if ( m_bNeedsFullCopy )
	{
		m_bNeedsFullCopy = false;
		m_ChangedRects.push_back( Full );
		return;
	}
	if ( _pInfo->TotalMetadataBufferSize == 0 )
	{
		return;
	}

	m_Metadata.resize( _pInfo->TotalMetadataBufferSize );
	UINT uiMoveBytes = 0;
	UINT uiDirtyBytes = 0;
	DXGI_OUTDUPL_MOVE_RECT* pMoves = reinterpret_cast<DXGI_OUTDUPL_MOVE_RECT*>( m_Metadata.data() );
	HRESULT hResult = m_pDuplication->GetFrameMoveRects( static_cast<UINT>( m_Metadata.size() ), pMoves, &uiMoveBytes );
	RECT* pDirty = reinterpret_cast<RECT*>( m_Metadata.data() + uiMoveBytes );
	if ( SUCCEEDED( hResult ) )
	{
		hResult = m_pDuplication->GetFrameDirtyRects( static_cast<UINT>( m_Metadata.size() ) - uiMoveBytes, pDirty, &uiDirtyBytes );
	}
	if ( FAILED( hResult ) )
	{
		m_ChangedRects.push_back( Full );
		return;
	}

	// the acquired image is already final, so a move is just another changed region
	for ( UINT i = 0; i < uiMoveBytes / sizeof( DXGI_OUTDUPL_MOVE_RECT ); ++i )
	{
		m_ChangedRects.push_back( pMoves[ i ].DestinationRect );
	}
	m_ChangedRects.insert( m_ChangedRects.end(), pDirty, pDirty + uiDirtyBytes / sizeof( RECT ) );

	for ( RECT& Rect : m_ChangedRects )
	{
		IntersectRect( &Rect, &Rect, &Full );
	}
	std::erase_if( m_ChangedRects, []( const RECT& _Rect )
	{
		return IsRectEmpty( &_Rect ) != FALSE;
	} );
	if ( m_ChangedRects.size() > s_uiMostRects )
	{
		RECT All = {};
		for ( const RECT& Rect : m_ChangedRects )
		{
			UnionRect( &All, &All, &Rect );
		}
		m_ChangedRects.assign( 1, All );
	}
}

void SEDesktopCapture::ReadPendingRects()
{
	D3D11_MAPPED_SUBRESOURCE Mapped = {};
	const HRESULT hResult = m_pContext->Map( m_pStaging.Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &Mapped );
	if ( hResult == DXGI_ERROR_WAS_STILL_DRAWING )
	{
		return;
	}
	if ( SUCCEEDED( hResult ) )
	{
		for ( const RECT& Rect : m_PendingRects )
		{
			const size_t uiBytes = static_cast<size_t>( Rect.right - Rect.left ) * sizeof( uint32 );
			for ( LONG iY = Rect.top; iY < Rect.bottom; ++iY )
			{
				const byte* pSource = static_cast<const byte*>( Mapped.pData ) + static_cast<size_t>( iY ) * Mapped.RowPitch;
				memcpy( &m_Pixels[ static_cast<size_t>( iY ) * m_iWidth + Rect.left ], pSource + Rect.left * sizeof( uint32 ), uiBytes );
			}
		}
		m_pContext->Unmap( m_pStaging.Get(), 0 );
		m_bReady = true;
	}
	m_PendingRects.clear();
}
