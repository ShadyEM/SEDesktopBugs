// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Desktop/SEBodySprite.h>
#include <Modes/SEWing.h>

enum eSEAntType : int
{
	eSEAntType_Garden,
	eSEAntType_Fire,
	eSEAntType_Carpenter,
	eSEAntType_Soldier,
	eSEAntType_Leafcutter,
	eSEAntType_Queen,
	eSEAntType_Count
};

/// Lengths are in body units, see SEAnt.
struct SEAntSpecies
{
	const wchar_t* m_wszName = nullptr;
	float m_fSize = 1.0f;
	float m_fSpeed = 1.0f;
	/// how sharply it changes its mind while wandering
	float m_fRestless = 1.0f;
	/// half the width of the head
	float m_fHead = 0.36f;
	/// half the width of the chest
	float m_fChest = 0.26f;
	/// half the width and the whole length of the abdomen
	float m_fAbdomen = 0.50f;
	float m_fAbdomenLength = 1.45f;
	float m_fLegs = 1.0f;
	float m_fGloss = 0.6f;
	/// silky hairs on the abdomen
	float m_fFur = 0.2f;
	bool m_bJaws = false;
	bool m_bSpines = false;
	bool m_bWings = false;
	SEColor m_HeadColor;
	SEColor m_ChestColor;
	SEColor m_AbdomenColor;
	/// the skin that shows between the plates of the abdomen
	SEColor m_BandColor;
	SEColor m_LegColor;
	/// for dark backgrounds
	SEColor m_PaleColor;

	static const SEAntSpecies* Get( int _iType );
	/// an SEBodySurface for an SEAntSpecies
	static SEBodyPoint GetSurface( const void* _pSpecies, float _fX, float _fY );
	static const SEWing* GetWing();

	float GetHeadMiddle() const
	{
		return 0.70f + 1.1f * m_fHead;
	}

	float GetHeadFront() const
	{
		return 0.70f + 2.15f * m_fHead;
	}

	float GetTail() const
	{
		return -0.70f - m_fAbdomenLength;
	}

private:
	void AddAbdomen( SEBodyPoint* _pPoint, float _fX, float _fY ) const;
	void AddChest( SEBodyPoint* _pPoint, float _fX, float _fY ) const;
	void AddHead( SEBodyPoint* _pPoint, float _fX, float _fY ) const;
};
