// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERect.h>
#include <Core/SETypes.h>

class SEBodySprite;

/// A capsule whose radius blends from one end to the other.
struct SEDrawCapsuleDesc
{
	SEVec2 m_vStart;
	SEVec2 m_vEnd;
	float m_fStartRadius = 1.0f;
	float m_fEndRadius = 1.0f;
	SEColor m_Color;
	/// pixels over which the edge fades out; 1 is crisp
	float m_fSoftness = 1.0f;
	/// lit as a round rod instead of drawn flat
	bool m_bLit = false;
	float m_fGloss = 0.0f;
};

/// A square of opaque BGRA pixels, drawn as a disc.
struct SEDrawPatchDesc
{
	const uint32* m_pPixels = nullptr;
	int m_iSize = 0;
	SEVec2 m_vCenter;
	float m_fAngle = 0.0f;
	float m_fRadius = 0.0f;
	float m_fAlpha = 1.0f;
};

/// Recolors a body and keeps its markings.
struct SETint
{
	SEColor m_Color;
	/// 0 keeps the natural colors
	float m_fAmount = 0.0f;
	/// 1 is much paler, to be seen on a dark desktop
	float m_fPaleness = 0.0f;

	SEColor Apply( const SEColor* _pColor ) const;
};

struct SEDrawBodyDesc
{
	const SEBodySprite* m_pSprite = nullptr;
	SEVec2 m_vPosition;
	/// unit length, the way the body faces
	SEVec2 m_vForward;
	/// pixels per body unit
	float m_fScale = 1.0f;
	SETint m_Tint;
	float m_fAlpha = 1.0f;
	/// swaps left and right, so that one sprite does for both wings
	bool m_bMirrored = false;
};

/// CPU pixels ( premultiplied BGRA ) shown on top of the desktop. Every write marks its tile, so
/// only touched tiles are cleared and uploaded.
class SECanvas
{
public:
	static constexpr int s_iTileSize = 64;

	void Resize( int _iWidth, int _iHeight );
	/// erases what the previous frame drew
	void BeginFrame();
	/// for a layer, in place of BeginFrame: keeps what is on it and forgets what was new
	void KeepFrame();
	/// puts layers of the same size under what this frame draws, the first one lowest. Tiles that stay the same cost nothing.
	void ShowLayers( const std::vector<const SECanvas*>* _pLayers );
	/// all pixels of the canvas, to write those of one tile, which will be shown
	uint32* ChangeTile( int _iTileX, int _iTileY );
	/// makes everything on it more transparent; _fKeep is the share that stays
	void Fade( float _fKeep );
	/// rectangles to upload this frame: everything drawn now, plus everything erased
	void CollectDirtyRects( std::vector<RECT>* _pRects ) const;

	/// blends one pixel; _fCoverage scales the color's alpha
	void BlendPixel( int _iX, int _iY, const SEColor* _pColor, float _fCoverage );
	void DrawCapsule( const SEDrawCapsuleDesc* _pDesc );
	void DrawPatch( const SEDrawPatchDesc* _pDesc );

	void DrawBody( const SEDrawBodyDesc* _pDesc );

	/// nothing is drawn inside this rectangle until it is set to null: for creatures behind a window
	void SetHidden( const RECT* _pRect );

	const uint32* GetPixels() const
	{
		return m_Pixels.data();
	}

	int GetWidth() const
	{
		return m_iWidth;
	}

	int GetHeight() const
	{
		return m_iHeight;
	}

private:
	static constexpr byte s_uiDrawn = 1;
	static constexpr byte s_uiErased = 2;
	/// still shows what an earlier frame put there
	static constexpr byte s_uiKept = 4;

	RECT GetTile( int _iTileX, int _iTileY ) const;
	void ShowTile( const RECT* _pTile );

	std::vector<uint32> m_Pixels;
	std::vector<byte> m_Tiles;
	int m_iWidth = 0;
	int m_iHeight = 0;
	int m_iTilesX = 0;
	int m_iTilesY = 0;
	/// what was shown last
	std::vector<const SECanvas*> m_Layers;
	/// empty when nothing is hidden
	RECT m_Hidden = {};
};
