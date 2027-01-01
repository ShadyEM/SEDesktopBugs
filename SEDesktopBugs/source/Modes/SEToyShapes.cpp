// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <vector>
#include <Modes/SECreatureTools.h>
#include <Modes/SEToyShapes.h>

using namespace SECreatureTools;

namespace SEToyShapesTools
{
	static constexpr float s_fBallCenter = 13.0f;
	static constexpr SEVec3 s_vDuckHead = { 16.0f, 0.0f, 33.0f };

	static void Add( SESolid* _pSolid, const std::vector<SESolidRing>* _pRings, int _iMaterial, int _iSides )
	{
		SEAddSolidDesc Desc;
		Desc.m_pRings = _pRings->data();
		Desc.m_iRings = static_cast<int>( _pRings->size() );
		Desc.m_iMaterial = _iMaterial;
		Desc.m_iSides = _iSides;
		_pSolid->Add( &Desc );
	}

	static void AddBall( SESolid* _pSolid, const SEVec3* _pCenter, const SEVec3* _pHalf, int _iMaterial )
	{
		static constexpr int s_iRings = 18;
		std::vector<SESolidRing> Rings;
		for ( int i = 0; i <= s_iRings; ++i )
		{
			const float fAngle = Mix( 0.04f, s_fPi - 0.04f, static_cast<float>( i ) / s_iRings );
			SESolidRing Ring;
			Ring.m_vCenter = { _pCenter->x, _pCenter->y, _pCenter->z - _pHalf->z * std::cos( fAngle ) };
			Ring.m_vHalfU = { _pHalf->x * std::sin( fAngle ), 0.0f, 0.0f };
			Ring.m_vHalfV = { 0.0f, _pHalf->y * std::sin( fAngle ), 0.0f };
			Rings.push_back( Ring );
		}
		Add( _pSolid, &Rings, _iMaterial, 32 );
	}

	static void BuildDuck( SESolid* _pSolid )
	{
		std::vector<SESolidRing> Rings;
		for ( int i = 0; i <= 22; ++i )
		{
			// from the tail, which points up, to the breast
			const float fAlong = -std::cos( Mix( 0.10f, s_fPi - 0.06f, i / 22.0f ) );
			const float fRound = std::sqrt( (std::max)( 0.0f, 1.0f - fAlong * fAlong ) );
			const float fTail = std::pow( (std::max)( 0.0f, -fAlong ), 3.0f );
			SESolidRing Ring;
			Ring.m_vCenter = { 33.0f * fAlong - 5.0f * fTail, 0.0f, 4.0f + 19.0f * fTail };
			Ring.m_vHalfU = { 0.0f, 23.0f * fRound * ( 1.0f - 0.25f * fTail ), 0.0f };
			Ring.m_vHalfV = { 0.0f, 0.0f, 17.0f * fRound * ( 1.0f - 0.35f * fTail ) };
			Rings.push_back( Ring );
		}
		Add( _pSolid, &Rings, eSEToyMaterial_Duck, 32 );
		const SEVec3 vHead = { 14.5f, 14.5f, 14.0f };
		AddBall( _pSolid, &s_vDuckHead, &vHead, eSEToyMaterial_DuckHead );
		const SEVec3 vBeakAt = { 31.5f, 0.0f, 30.0f };
		const SEVec3 vBeak = { 9.0f, 8.0f, 3.4f };
		AddBall( _pSolid, &vBeakAt, &vBeak, eSEToyMaterial_Beak );
		for ( const float fSide : { -1.0f, 1.0f } )
		{
			const SEVec3 vWingAt = { -5.0f, 19.0f * fSide, 11.0f };
			const SEVec3 vWing = { 16.0f, 6.0f, 9.0f };
			AddBall( _pSolid, &vWingAt, &vWing, eSEToyMaterial_Duck );
		}
	}

	static void BuildRing( SESolid* _pSolid )
	{
		static constexpr int s_iRings = 48;
		std::vector<SESolidRing> Rings;
		for ( int i = 0; i <= s_iRings; ++i )
		{
			const float fAngle = 2.0f * s_fPi * i / s_iRings;
			SESolidRing Ring;
			Ring.m_vCenter = { 30.0f * std::cos( fAngle ), 30.0f * std::sin( fAngle ), 3.0f };
			Ring.m_vHalfU = { 11.5f * std::cos( fAngle ), 11.5f * std::sin( fAngle ), 0.0f };
			Ring.m_vHalfV = { 0.0f, 0.0f, 11.0f };
			Rings.push_back( Ring );
		}
		Add( _pSolid, &Rings, eSEToyMaterial_Ring, 24 );
	}

	static void BuildBuoy( SESolid* _pSolid )
	{
		// height and radius
		static constexpr float s_fProfile[][ 2 ] = { { -12.0f, 17.0f }, { -6.0f, 23.0f }, { 1.0f, 25.0f }, { 6.0f, 24.0f }, { 9.0f, 20.0f }, { 11.0f, 15.0f }, { 22.0f, 11.5f }, { 34.0f, 8.0f }, { 44.0f, 5.5f }, { 46.0f, 5.0f } };
		std::vector<SESolidRing> Rings;
		for ( const auto& fRing : s_fProfile )
		{
			SESolidRing Ring;
			Ring.m_vCenter = { 0.0f, 0.0f, fRing[ 0 ] };
			Ring.m_vHalfU = { fRing[ 1 ], 0.0f, 0.0f };
			Ring.m_vHalfV = { 0.0f, fRing[ 1 ], 0.0f };
			Rings.push_back( Ring );
		}
		Add( _pSolid, &Rings, eSEToyMaterial_Buoy, 32 );
		const SEVec3 vLampAt = { 0.0f, 0.0f, 50.0f };
		const SEVec3 vLamp = { 6.0f, 6.0f, 6.5f };
		AddBall( _pSolid, &vLampAt, &vLamp, eSEToyMaterial_Lamp );
	}
}

using namespace SEToyShapesTools;

void SEToyShapes::Build( int _iToy, SESolid* _pSolid )
{
	*_pSolid = SESolid();
	switch ( _iToy )
	{
	case eSEToy_Duck:
		BuildDuck( _pSolid );
		break;
	case eSEToy_Ball:
	{
		const SEVec3 vCenter = { 0.0f, 0.0f, s_fBallCenter };
		const SEVec3 vHalf = { 31.0f, 31.0f, 31.0f };
		AddBall( _pSolid, &vCenter, &vHalf, eSEToyMaterial_Ball );
		break;
	}
	case eSEToy_Ring:
		BuildRing( _pSolid );
		break;
	default:
		BuildBuoy( _pSolid );
		break;
	}
}

float SEToyShapes::GetRadius( int _iToy )
{
	static constexpr float s_fRadii[ eSEToy_Count ] = { 32.0f, 31.0f, 41.0f, 25.0f };
	return s_fRadii[ _iToy ];
}
