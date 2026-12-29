// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SETypes.h>

/// One point of a body: how far it sticks out of the screen, and what it is made of. Transparent where a is 0.
struct SEBodyPoint
{
	float m_fHeight = 0.0f;
	SEColor m_Color = { 0.0f, 0.0f, 0.0f, 0.0f };
	float m_fGloss = 0.0f;
};

/// _fX runs forward and _fY to the side, both in the body's own units
typedef SEBodyPoint ( *SEBodySurface )( const void* _pUser, float _fX, float _fY );

struct SEBuildBodySpriteDesc
{
	SEBodySurface m_pSurface = nullptr;
	const void* m_pUser = nullptr;
	float m_fBack = 0.0f;
	float m_fFront = 0.0f;
	/// the body is drawn from -m_fHalfWidth to m_fHalfWidth
	float m_fHalfWidth = 0.0f;
	float m_fTexelsPerUnit = 1.0f;
};

/// color times alpha, normal times alpha, so that they blend well between texels
struct SEBodyTexel
{
	float m_fR = 0.0f;
	float m_fG = 0.0f;
	float m_fB = 0.0f;
	float m_fA = 0.0f;
	float m_fNormalX = 0.0f;
	float m_fNormalY = 0.0f;
	float m_fNormalZ = 0.0f;
	float m_fGloss = 0.0f;
};

/// A body worked out once in detail, unlit, so that it can turn under a lamp that stays where it is.
class SEBodySprite
{
public:
	void Build( const SEBuildBodySpriteDesc* _pDesc );
	/// false outside the body
	bool Sample( float _fX, float _fY, SEBodyTexel* _pTexel ) const;

	/// half the size of the upright box around the body when it faces _pForward, and where its middle is; body units
	void GetBox( const SEVec2* _pForward, SEVec2* _pMiddle, SEVec2* _pHalf ) const;

private:
	std::vector<SEBodyTexel> m_Texels;
	int m_iWidth = 0;
	int m_iHeight = 0;
	float m_fBack = 0.0f;
	float m_fFront = 0.0f;
	float m_fHalfWidth = 0.0f;
	float m_fTexelsPerUnit = 1.0f;
};
