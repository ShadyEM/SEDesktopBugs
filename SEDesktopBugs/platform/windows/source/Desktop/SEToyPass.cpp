// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <Desktop/SESolid.h>
#include <Desktop/SEToyPass.h>
// made from platform/windows/shader by the build
#include <SEToyPS.h>
#include <SEToyShadowPS.h>
#include <SEToyTilePS.h>
#include <SEToyTileVS.h>
#include <SEToyVS.h>

namespace SEToyPassTools
{
	/// as in SEToy.hlsli
	struct SEToyConstants
	{
		SEVec3 m_vAxisX;
		float m_fScale;
		SEVec3 m_vAxisY;
		float m_fFlat;
		SEVec3 m_vAxisZ;
		float m_fTileSize;
		SEVec3 m_vPosition;
		float m_fAtlasLeft;
		SEVec3 m_vEye;
		float m_fUnused;
		SEVec2 m_vTile;
		SEVec2 m_vCanvasSize;
	};
	static_assert( sizeof( SEToyConstants ) == 96 );

	struct SEToyVertex
	{
		SEVec3 m_vPosition;
		SEVec3 m_vNormal;
		uint32 m_uiMaterial;
	};

	/// samples for each pixel, which every graphics card can do
	static constexpr UINT s_uiSmooth = 4;
	/// units from the middle of a tile to its edges: room for the buoy lying on its side, and for the shadow
	static constexpr float s_fRoom = 100.0f;
}

using namespace SEToyPassTools;

bool SEToyPass::Initialize( ID3D11Device* _pDevice )
{
	// the atlas belongs to the device before this one
	m_iTileSize = 0;
	const D3D11_INPUT_ELEMENT_DESC Elements[] = {
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof( SEToyVertex, m_vPosition ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof( SEToyVertex, m_vNormal ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "MATERIAL", 0, DXGI_FORMAT_R32_UINT, 0, offsetof( SEToyVertex, m_uiMaterial ), D3D11_INPUT_PER_VERTEX_DATA, 0 } };
	D3D11_BUFFER_DESC BufferDesc = {};
	BufferDesc.ByteWidth = sizeof( SEToyConstants );
	BufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	D3D11_SAMPLER_DESC SamplerDesc = {};
	SamplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	SamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	SamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	SamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	SamplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	D3D11_RASTERIZER_DESC RasterizerDesc = {};
	RasterizerDesc.FillMode = D3D11_FILL_SOLID;
	// the rings of a solid may go round either way
	RasterizerDesc.CullMode = D3D11_CULL_NONE;
	RasterizerDesc.DepthClipEnable = TRUE;
	RasterizerDesc.MultisampleEnable = TRUE;
	D3D11_BLEND_DESC HighestDesc = {};
	D3D11_RENDER_TARGET_BLEND_DESC* pBlend = &HighestDesc.RenderTarget[ 0 ];
	pBlend->BlendEnable = TRUE;
	pBlend->SrcBlend = D3D11_BLEND_ONE;
	pBlend->DestBlend = D3D11_BLEND_ONE;
	pBlend->BlendOp = D3D11_BLEND_OP_MAX;
	pBlend->SrcBlendAlpha = D3D11_BLEND_ONE;
	pBlend->DestBlendAlpha = D3D11_BLEND_ONE;
	pBlend->BlendOpAlpha = D3D11_BLEND_OP_MAX;
	pBlend->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	D3D11_BLEND_DESC OverDesc = HighestDesc;
	pBlend = &OverDesc.RenderTarget[ 0 ];
	pBlend->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	pBlend->BlendOp = D3D11_BLEND_OP_ADD;
	pBlend->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
	pBlend->BlendOpAlpha = D3D11_BLEND_OP_ADD;
	return SUCCEEDED( _pDevice->CreateInputLayout( Elements, static_cast<UINT>( std::size( Elements ) ), g_SEToyVS, sizeof( g_SEToyVS ), &m_pLayout ) )
		&& SUCCEEDED( _pDevice->CreateVertexShader( g_SEToyVS, sizeof( g_SEToyVS ), nullptr, &m_pToyVertexShader ) )
		&& SUCCEEDED( _pDevice->CreatePixelShader( g_SEToyPS, sizeof( g_SEToyPS ), nullptr, &m_pToyPixelShader ) )
		&& SUCCEEDED( _pDevice->CreatePixelShader( g_SEToyShadowPS, sizeof( g_SEToyShadowPS ), nullptr, &m_pShadowPixelShader ) )
		&& SUCCEEDED( _pDevice->CreateVertexShader( g_SEToyTileVS, sizeof( g_SEToyTileVS ), nullptr, &m_pTileVertexShader ) )
		&& SUCCEEDED( _pDevice->CreatePixelShader( g_SEToyTilePS, sizeof( g_SEToyTilePS ), nullptr, &m_pTilePixelShader ) )
		&& SUCCEEDED( _pDevice->CreateBuffer( &BufferDesc, nullptr, &m_pConstants ) )
		&& SUCCEEDED( _pDevice->CreateSamplerState( &SamplerDesc, &m_pSampler ) )
		&& SUCCEEDED( _pDevice->CreateRasterizerState( &RasterizerDesc, &m_pBothSides ) )
		&& SUCCEEDED( _pDevice->CreateBlendState( &HighestDesc, &m_pHighest ) )
		&& SUCCEEDED( _pDevice->CreateBlendState( &OverDesc, &m_pOver ) )
		&& CreateMeshes( _pDevice );
}

bool SEToyPass::CreateMeshes( ID3D11Device* _pDevice )
{
	std::vector<SEToyVertex> Vertices;
	std::vector<uint32> Indices;
	for ( int iToy = 0; iToy < eSEToy_Count; ++iToy )
	{
		SESolid Solid;
		SEToyShapes::Build( iToy, &Solid );
		const uint32 uiFirst = static_cast<uint32>( Vertices.size() );
		for ( const SESolid::SEVertex& Vertex : *Solid.GetVertices() )
		{
			Vertices.push_back( { Vertex.m_vPosition, Vertex.m_vNormal, Vertex.m_uiMaterial } );
		}
		m_Meshes[ iToy ] = { static_cast<UINT>( Indices.size() ), static_cast<UINT>( Solid.GetIndices()->size() ) };
		for ( const int iIndex : *Solid.GetIndices() )
		{
			Indices.push_back( uiFirst + iIndex );
		}
	}
	D3D11_BUFFER_DESC Desc = {};
	Desc.ByteWidth = static_cast<UINT>( Vertices.size() * sizeof( SEToyVertex ) );
	Desc.Usage = D3D11_USAGE_IMMUTABLE;
	Desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	D3D11_SUBRESOURCE_DATA Data = {};
	Data.pSysMem = Vertices.data();
	if ( FAILED( _pDevice->CreateBuffer( &Desc, &Data, &m_pVertices ) ) )
	{
		return false;
	}
	Desc.ByteWidth = static_cast<UINT>( Indices.size() * sizeof( uint32 ) );
	Desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	Data.pSysMem = Indices.data();
	return SUCCEEDED( _pDevice->CreateBuffer( &Desc, &Data, &m_pIndices ) );
}

bool SEToyPass::CreateAtlas( ID3D11Device* _pDevice, int _iTileSize, int _iTiles )
{
	if ( m_iTileSize == _iTileSize && m_iTiles == _iTiles )
	{
		return true;
	}
	m_iTileSize = 0;
	D3D11_TEXTURE2D_DESC Desc = {};
	Desc.Width = _iTileSize * _iTiles;
	Desc.Height = _iTileSize;
	Desc.MipLevels = 1;
	Desc.ArraySize = 1;
	Desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	Desc.SampleDesc.Count = 1;
	Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_TEXTURE2D_DESC ShadowDesc = Desc;
	ShadowDesc.Format = DXGI_FORMAT_R8G8_UNORM;
	ShadowDesc.BindFlags |= D3D11_BIND_RENDER_TARGET;
	D3D11_TEXTURE2D_DESC FineDesc = Desc;
	FineDesc.SampleDesc.Count = s_uiSmooth;
	FineDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
	D3D11_TEXTURE2D_DESC DepthDesc = FineDesc;
	DepthDesc.Format = DXGI_FORMAT_D32_FLOAT;
	DepthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> pShadows;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> pDepth;
	if ( FAILED( _pDevice->CreateTexture2D( &Desc, nullptr, m_pToys.ReleaseAndGetAddressOf() ) )
		|| FAILED( _pDevice->CreateShaderResourceView( m_pToys.Get(), nullptr, m_pToysView.ReleaseAndGetAddressOf() ) )
		|| FAILED( _pDevice->CreateTexture2D( &ShadowDesc, nullptr, &pShadows ) )
		|| FAILED( _pDevice->CreateShaderResourceView( pShadows.Get(), nullptr, m_pShadowView.ReleaseAndGetAddressOf() ) )
		|| FAILED( _pDevice->CreateRenderTargetView( pShadows.Get(), nullptr, m_pShadowTarget.ReleaseAndGetAddressOf() ) )
		|| FAILED( _pDevice->CreateTexture2D( &FineDesc, nullptr, m_pFine.ReleaseAndGetAddressOf() ) )
		|| FAILED( _pDevice->CreateRenderTargetView( m_pFine.Get(), nullptr, m_pFineTarget.ReleaseAndGetAddressOf() ) )
		|| FAILED( _pDevice->CreateTexture2D( &DepthDesc, nullptr, &pDepth ) )
		|| FAILED( _pDevice->CreateDepthStencilView( pDepth.Get(), nullptr, m_pDepth.ReleaseAndGetAddressOf() ) ) )
	{
		return false;
	}
	m_iTileSize = _iTileSize;
	m_iTiles = _iTiles;
	return true;
}

void SEToyPass::Draw( ID3D11DeviceContext* _pContext, const SEDrawToysDesc* _pDesc )
{
	const int iToys = static_cast<int>( _pDesc->m_pToys->size() );
	if ( iToys == 0 )
	{
		return;
	}
	float fScale = 0.0f;
	for ( const SEToyPose& Toy : *_pDesc->m_pToys )
	{
		fScale = (std::max)( fScale, Toy.m_Pose.m_fScale );
	}
	Microsoft::WRL::ComPtr<ID3D11Device> pDevice;
	_pContext->GetDevice( &pDevice );
	if ( !CreateAtlas( pDevice.Get(), 2 * static_cast<int>( std::ceil( s_fRoom * fScale ) ), iToys ) )
	{
		return;
	}

	const float fSize = static_cast<float>( m_iTileSize );
	const SEVec2 vMiddle = { 0.5f * _pDesc->m_fWidth, 0.5f * _pDesc->m_fHeight };
	const SEVec3 vEye = { vMiddle.x, vMiddle.y, 3.0f * std::hypot( vMiddle.x, vMiddle.y ) };
	const auto SetToy = [ & ]( int _iToy, bool _bFlat )
	{
		const SESolidPose* pPose = &( *_pDesc->m_pToys )[ _iToy ].m_Pose;
		SEToyConstants Constants = {};
		Constants.m_vAxisX = pPose->m_vX;
		Constants.m_vAxisY = pPose->m_vY;
		Constants.m_vAxisZ = pPose->m_vZ;
		Constants.m_fScale = pPose->m_fScale;
		Constants.m_fFlat = _bFlat ? 1.0f : 0.0f;
		Constants.m_fTileSize = fSize;
		Constants.m_vPosition = pPose->m_vPosition;
		Constants.m_fAtlasLeft = fSize * _iToy;
		Constants.m_vEye = vEye;
		Constants.m_vTile = { std::floor( pPose->m_vPosition.x - 0.5f * fSize ), std::floor( pPose->m_vPosition.y - 0.5f * fSize ) };
		Constants.m_vCanvasSize = { _pDesc->m_fWidth, _pDesc->m_fHeight };
		_pContext->UpdateSubresource( m_pConstants.Get(), 0, nullptr, &Constants, 0, 0 );
	};
	const auto DrawMeshes = [ & ]( bool _bFlat )
	{
		for ( int i = 0; i < iToys; ++i )
		{
			const D3D11_VIEWPORT Viewport = { fSize * i, 0.0f, fSize, fSize, 0.0f, 1.0f };
			const SEMesh* pMesh = &m_Meshes[ ( *_pDesc->m_pToys )[ i ].m_iToy ];
			_pContext->RSSetViewports( 1, &Viewport );
			SetToy( i, _bFlat );
			_pContext->DrawIndexed( pMesh->m_uiCount, pMesh->m_uiFirst, 0 );
		}
	};

	static constexpr float s_fNothing[ 4 ] = {};
	const UINT uiStride = sizeof( SEToyVertex );
	const UINT uiOffset = 0;
	_pContext->IASetInputLayout( m_pLayout.Get() );
	_pContext->IASetVertexBuffers( 0, 1, m_pVertices.GetAddressOf(), &uiStride, &uiOffset );
	_pContext->IASetIndexBuffer( m_pIndices.Get(), DXGI_FORMAT_R32_UINT, 0 );
	_pContext->IASetPrimitiveTopology( D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST );
	_pContext->RSSetState( m_pBothSides.Get() );
	_pContext->VSSetShader( m_pToyVertexShader.Get(), nullptr, 0 );
	_pContext->VSSetConstantBuffers( 0, 1, m_pConstants.GetAddressOf() );
	_pContext->PSSetConstantBuffers( 0, 1, m_pConstants.GetAddressOf() );

	_pContext->ClearRenderTargetView( m_pFineTarget.Get(), s_fNothing );
	_pContext->ClearDepthStencilView( m_pDepth.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0 );
	_pContext->OMSetRenderTargets( 1, m_pFineTarget.GetAddressOf(), m_pDepth.Get() );
	_pContext->PSSetShader( m_pToyPixelShader.Get(), nullptr, 0 );
	DrawMeshes( false );

	_pContext->ClearRenderTargetView( m_pShadowTarget.Get(), s_fNothing );
	_pContext->OMSetRenderTargets( 1, m_pShadowTarget.GetAddressOf(), nullptr );
	_pContext->OMSetBlendState( m_pHighest.Get(), nullptr, 0xFFFFFFFF );
	_pContext->PSSetShader( m_pShadowPixelShader.Get(), nullptr, 0 );
	DrawMeshes( true );

	const D3D11_VIEWPORT Viewport = { 0.0f, 0.0f, _pDesc->m_fWidth, _pDesc->m_fHeight, 0.0f, 1.0f };
	ID3D11ShaderResourceView* pInputs[] = { m_pToysView.Get(), m_pShadowView.Get(), _pDesc->m_pCanvas };
	_pContext->OMSetRenderTargets( 1, &_pDesc->m_pTarget, nullptr );
	_pContext->ResolveSubresource( m_pToys.Get(), 0, m_pFine.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM );
	_pContext->OMSetBlendState( m_pOver.Get(), nullptr, 0xFFFFFFFF );
	_pContext->RSSetViewports( 1, &Viewport );
	_pContext->IASetInputLayout( nullptr );
	_pContext->IASetPrimitiveTopology( D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP );
	_pContext->VSSetShader( m_pTileVertexShader.Get(), nullptr, 0 );
	_pContext->PSSetShader( m_pTilePixelShader.Get(), nullptr, 0 );
	_pContext->PSSetSamplers( 0, 1, m_pSampler.GetAddressOf() );
	_pContext->PSSetShaderResources( 0, 3, pInputs );
	for ( int i = 0; i < iToys; ++i )
	{
		SetToy( i, false );
		_pContext->Draw( 4, 0 );
	}

	// as the other passes expect it
	ID3D11ShaderResourceView* pNone[ 3 ] = {};
	_pContext->PSSetShaderResources( 0, 3, pNone );
	_pContext->OMSetRenderTargets( 0, nullptr, nullptr );
	_pContext->OMSetBlendState( nullptr, nullptr, 0xFFFFFFFF );
	_pContext->RSSetState( nullptr );
}
