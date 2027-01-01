// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <d3d11.h>
#include <wrl/client.h>
#include <Core/SETypes.h>
#include <Modes/SEToyShapes.h>

struct SEDrawToysDesc
{
	/// already has the water and the canvas
	ID3D11RenderTargetView* m_pTarget = nullptr;
	ID3D11ShaderResourceView* m_pCanvas = nullptr;
	const std::vector<SEToyPose>* m_pToys = nullptr;
	float m_fWidth = 0.0f;
	float m_fHeight = 0.0f;
};

/// Draws what floats on the water, between the water and the bugs. Each toy is drawn on a tile of its own, as smooth
/// edges for the whole desktop would take far more memory.
class SEToyPass
{
public:
	bool Initialize( ID3D11Device* _pDevice );
	void Draw( ID3D11DeviceContext* _pContext, const SEDrawToysDesc* _pDesc );

private:
	struct SEMesh
	{
		UINT m_uiFirst = 0;
		UINT m_uiCount = 0;
	};

	bool CreateMeshes( ID3D11Device* _pDevice );
	bool CreateAtlas( ID3D11Device* _pDevice, int _iTileSize, int _iTiles );

	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_pLayout;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_pToyVertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pToyPixelShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pShadowPixelShader;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_pTileVertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pTilePixelShader;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pConstants;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_pSampler;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_pBothSides;
	/// keeps the highest
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_pHighest;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_pOver;

	/// all toys in one buffer
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVertices;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIndices;
	SEMesh m_Meshes[ eSEToy_Count ];

	/// tiles side by side
	int m_iTileSize = 0;
	int m_iTiles = 0;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pFine;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pFineTarget;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_pDepth;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pToys;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pToysView;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pShadowTarget;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pShadowView;
};
