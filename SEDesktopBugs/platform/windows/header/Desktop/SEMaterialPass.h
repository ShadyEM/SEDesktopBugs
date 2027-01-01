// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <d3d11.h>
#include <wrl/client.h>
#include <Core/SETypes.h>
#include <Desktop/SEWater.h>
#include <Modes/SEBugsSettings.h>

struct SEDrawMaterialDesc
{
	ID3D11RenderTargetView* m_pTarget = nullptr;
	/// with all its mips
	ID3D11ShaderResourceView* m_pDesktop = nullptr;
	/// goes on top, unlit
	ID3D11ShaderResourceView* m_pCanvas = nullptr;
	SEMaterialSettings m_Settings;
	/// null for what is not water
	const SEWater* m_pWater = nullptr;
	SEVec2 m_vCursor;
	float m_fWidth = 0.0f;
	float m_fHeight = 0.0f;
	float m_fDpiScale = 1.0f;
};

/// Draws the whole desktop again as if it were made of something.
class SEMaterialPass
{
public:
	bool Initialize( ID3D11Device* _pDevice );
	void Draw( ID3D11DeviceContext* _pContext, const SEDrawMaterialDesc* _pDesc );

private:
	bool UploadWater( ID3D11DeviceContext* _pContext, const SEWater* _pWater );

	/// heights as a share of s_fHighest
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pWater;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pWaterView;
	std::vector<int16_t> m_WaterPixels;
	int m_iWaterColumns = 0;
	int m_iWaterRows = 0;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_pVertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShader;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pConstants;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_pSampler;
};
