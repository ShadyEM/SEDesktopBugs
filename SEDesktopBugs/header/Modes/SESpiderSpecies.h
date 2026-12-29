// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SEBodySprite.h>
#include <Modes/SELegs.h>

enum eSESpiderType : int
{
	eSESpiderType_House,
	eSESpiderType_Jumping,
	eSESpiderType_Redback,
	eSESpiderType_Tarantula,
	eSESpiderType_Count
};

/// Lengths are in millimeters. The front of the head shield is at m_fHead + m_vHead.x.
struct SESpiderSpecies
{
	const wchar_t* m_wszName = nullptr;
	eSESpiderType m_eType = eSESpiderType_House;
	/// how much bigger than life it is drawn beside the others
	float m_fSize = 1.0f;
	float m_fWalk = 30.0f;
	float m_fRun = 200.0f;
	/// middle of the head shield, and half its length and width
	float m_fHead = 2.0f;
	SEVec2 m_vHead;
	/// middle of the abdomen, and half its length and width
	float m_fAbdomen = -6.0f;
	SEVec2 m_vAbdomen;
	/// from the middle of the body to each foot, front to back
	float m_fReach[ 4 ] = {};
	float m_fLeg = 0.5f;
	/// 0 is polished, 1 is furry
	float m_fFur = 0.2f;
	float m_fGloss = 0.3f;
	bool m_bHops = false;
	SEColor m_HeadColor;
	SEColor m_HeadEdge;
	SEColor m_AbdomenColor;
	SEColor m_Marking;
	SEColor m_LegColor;
	SEColor m_Knee;
	SEColor m_Band;

	static const SESpiderSpecies* Get( int _iType );
	/// an SEBodySurface for an SESpiderSpecies
	static SEBodyPoint GetSurface( const void* _pSpecies, float _fX, float _fY );
	void GetLegs( SELegPair* _pPairs ) const;
	float GetFront() const;
	float GetBack() const;

private:
	void AddAbdomen( SEBodyPoint* _pPoint, float _fX, float _fY ) const;
	void AddHead( SEBodyPoint* _pPoint, float _fX, float _fY ) const;
	void AddFace( SEBodyPoint* _pPoint, float _fX, float _fY ) const;
};
