// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <Desktop/SEMaterialPass.h>
// made from platform/windows/shader by the build
#include <SEMaterialPS.h>
#include <SEMaterialVS.h>

namespace SEMaterialPassTools
{
	/// as in SEMaterialPS.hlsl
	struct SEMaterialConstants
	{
		SEVec2 m_vSize;
		SEVec2 m_vCursor;
		float m_fDpiScale;
		float m_fStrength;
		float m_fMouseLight;
		int m_iMaterial;
		SEVec2 m_vWaterScale;
		float m_fWaterHeight;
		float m_fTime;
	};
	static_assert( sizeof( SEMaterialConstants ) == 48 );

	/// no wave is higher
	static constexpr float s_fHighest = 40.0f;
}

using namespace SEMaterialPassTools;

bool SEMaterialPass::Initialize( ID3D11Device* _pDevice )
{
	// it belongs to the device before this one
	m_pWaterView.Reset();
	D3D11_BUFFER_DESC BufferDesc = {};
	BufferDesc.ByteWidth = sizeof( SEMaterialConstants );
	BufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	D3D11_SAMPLER_DESC SamplerDesc = {};
	SamplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	SamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	SamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	SamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	SamplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	SamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
	return SUCCEEDED( _pDevice->CreateVertexShader( g_SEMaterialVS, sizeof( g_SEMaterialVS ), nullptr, &m_pVertexShader ) )
		&& SUCCEEDED( _pDevice->CreatePixelShader( g_SEMaterialPS, sizeof( g_SEMaterialPS ), nullptr, &m_pPixelShader ) )
		&& SUCCEEDED( _pDevice->CreateBuffer( &BufferDesc, nullptr, &m_pConstants ) )
		&& SUCCEEDED( _pDevice->CreateSamplerState( &SamplerDesc, &m_pSampler ) );
}

bool SEMaterialPass::UploadWater( ID3D11DeviceContext* _pContext, const SEWater* _pWater )
{
	if ( m_pWaterView == nullptr || m_iWaterColumns != _pWater->GetColumns() || m_iWaterRows != _pWater->GetRows() )
	{
		m_iWaterColumns = _pWater->GetColumns();
		m_iWaterRows = _pWater->GetRows();
		m_pWaterView.Reset();
		D3D11_TEXTURE2D_DESC Desc = {};
		Desc.Width = m_iWaterColumns;
		Desc.Height = m_iWaterRows;
		Desc.MipLevels = 1;
		Desc.ArraySize = 1;
		// every graphics card can blend between these, which is not so for floats of 32 bits
		Desc.Format = DXGI_FORMAT_R16_SNORM;
		Desc.SampleDesc.Count = 1;
		Desc.Usage = D3D11_USAGE_DEFAULT;
		Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		Microsoft::WRL::ComPtr<ID3D11Device> pDevice;
		_pContext->GetDevice( &pDevice );
		if ( FAILED( pDevice->CreateTexture2D( &Desc, nullptr, m_pWater.ReleaseAndGetAddressOf() ) ) || FAILED( pDevice->CreateShaderResourceView( m_pWater.Get(), nullptr, &m_pWaterView ) ) )
		{
			return false;
		}
	}
	const std::vector<float>* pHeights = _pWater->GetHeights();
	m_WaterPixels.resize( pHeights->size() );
	const float fScale = 32767.0f / s_fHighest;
	for ( size_t i = 0; i < pHeights->size(); ++i )
	{
		m_WaterPixels[ i ] = static_cast<int16_t>( std::clamp( ( *pHeights )[ i ] * fScale, -32767.0f, 32767.0f ) );
	}
	_pContext->UpdateSubresource( m_pWater.Get(), 0, nullptr, m_WaterPixels.data(), m_iWaterColumns * sizeof( int16_t ), 0 );
	return true;
}

void SEMaterialPass::Draw( ID3D11DeviceContext* _pContext, const SEDrawMaterialDesc* _pDesc )
{
	SEMaterialConstants Constants = {};
	Constants.m_vSize = { _pDesc->m_fWidth, _pDesc->m_fHeight };
	Constants.m_vCursor = _pDesc->m_vCursor;
	Constants.m_fDpiScale = _pDesc->m_fDpiScale;
	Constants.m_fStrength = _pDesc->m_Settings.m_iStrength / 100.0f;
	Constants.m_fMouseLight = _pDesc->m_Settings.m_bMouseLight ? 1.0f : 0.0f;
	Constants.m_iMaterial = _pDesc->m_Settings.m_iMaterial;
	const bool bWater = _pDesc->m_pWater != nullptr && UploadWater( _pContext, _pDesc->m_pWater );
	if ( bWater )
	{
		const float fCell = _pDesc->m_pWater->GetCell();
		Constants.m_vWaterScale = { 1.0f / ( fCell * m_iWaterColumns ), 1.0f / ( fCell * m_iWaterRows ) };
		// heights are at 96 DPI and lengths are not
		Constants.m_fWaterHeight = s_fHighest * _pDesc->m_fDpiScale / fCell;
		Constants.m_fTime = _pDesc->m_pWater->GetTime();
	}
	_pContext->UpdateSubresource( m_pConstants.Get(), 0, nullptr, &Constants, 0, 0 );

	const D3D11_VIEWPORT Viewport = { 0.0f, 0.0f, _pDesc->m_fWidth, _pDesc->m_fHeight, 0.0f, 1.0f };
	ID3D11ShaderResourceView* pInputs[] = { _pDesc->m_pDesktop, _pDesc->m_pCanvas, bWater ? m_pWaterView.Get() : nullptr };
	_pContext->RSSetViewports( 1, &Viewport );
	_pContext->OMSetRenderTargets( 1, &_pDesc->m_pTarget, nullptr );
	_pContext->IASetPrimitiveTopology( D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST );
	_pContext->VSSetShader( m_pVertexShader.Get(), nullptr, 0 );
	_pContext->PSSetShader( m_pPixelShader.Get(), nullptr, 0 );
	_pContext->PSSetConstantBuffers( 0, 1, m_pConstants.GetAddressOf() );
	_pContext->PSSetSamplers( 0, 1, m_pSampler.GetAddressOf() );
	_pContext->PSSetShaderResources( 0, 3, pInputs );
	_pContext->Draw( 3, 0 );

	// both are written to again before the next draw
	ID3D11ShaderResourceView* pNone[ 3 ] = {};
	_pContext->PSSetShaderResources( 0, 3, pNone );
	_pContext->OMSetRenderTargets( 0, nullptr, nullptr );
}
