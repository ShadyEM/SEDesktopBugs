// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <vector>
#include <Modes/SECreatureTools.h>
#include <Modes/SEToolShapes.h>

using namespace SECreatureTools;

namespace SEToolShapesTools
{
	enum eSEMaterial : int
	{
		eSEMaterial_Steel,
		eSEMaterial_BlackSteel,
		eSEMaterial_Wood,
		eSEMaterial_HammerGrip,
		eSEMaterial_Bit,
		eSEMaterial_Chuck,
		eSEMaterial_Collar,
		eSEMaterial_Case,
		eSEMaterial_Level,
		eSEMaterial_DrillGrip,
		eSEMaterial_Trigger,
		eSEMaterial_Battery,
		eSEMaterial_Wire,
		eSEMaterial_RacketFrame,
		eSEMaterial_RacketGrip,
		eSEMaterial_RacketButton
	};

	static constexpr SEColor s_Yellow = { 0.96f, 0.62f, 0.05f, 1.0f };
	static constexpr SEColor s_Rubber = { 0.075f, 0.078f, 0.085f, 1.0f };
	static constexpr SEColor s_Steel = { 0.60f, 0.62f, 0.65f, 1.0f };
	static constexpr SEColor s_Red = { 0.75f, 0.06f, 0.04f, 1.0f };

	static SEColor Shade( const SEColor* _pColor, float _fShade )
	{
		return { _pColor->r * _fShade, _pColor->g * _fShade, _pColor->b * _fShade, 1.0f };
	}

	/// a cross section along z
	static SESolidRing MakeRing( float _fZ, float _fHalfX, float _fHalfY, float _fSquare )
	{
		SESolidRing Ring;
		Ring.m_vCenter = { 0.0f, 0.0f, _fZ };
		Ring.m_vHalfU = { _fHalfX, 0.0f, 0.0f };
		Ring.m_vHalfV = { 0.0f, _fHalfY, 0.0f };
		Ring.m_fSquare = _fSquare;
		return Ring;
	}

	/// a cross section along x, for handles
	static SESolidRing MakeHandleRing( float _fX, float _fZ, float _fHalfY, float _fHalfZ, float _fSquare )
	{
		SESolidRing Ring;
		Ring.m_vCenter = { _fX, 0.0f, _fZ };
		Ring.m_vHalfU = { 0.0f, _fHalfY, 0.0f };
		Ring.m_vHalfV = { 0.0f, 0.0f, _fHalfZ };
		Ring.m_fSquare = _fSquare;
		return Ring;
	}

	static void Add( SESolid* _pSolid, const std::vector<SESolidRing>* _pRings, int _iMaterial, int _iSides, bool _bTurns = false )
	{
		SEAddSolidDesc Desc;
		Desc.m_pRings = _pRings->data();
		Desc.m_iRings = static_cast<int>( _pRings->size() );
		Desc.m_iMaterial = _iMaterial;
		Desc.m_iSides = _iSides;
		Desc.m_bTurns = _bTurns;
		_pSolid->Add( &Desc );
	}

	/// the claw bends towards the handle; _fSide is 0 where it is still in one piece
	static SESolidRing MakeClawRing( float _fClaw, float _fSide )
	{
		const float fSlope = 22.0f * _fClaw / 23.0f;
		const float fInvLength = 1.0f / std::sqrt( 1.0f + fSlope * fSlope );
		const float fThick = 6.6f - 5.7f * std::sqrt( _fClaw );
		const float fHalfY = _fSide == 0.0f ? 6.3f + 5.0f * _fClaw : 4.3f - 1.9f * _fClaw;
		SESolidRing Ring;
		Ring.m_vCenter = { 11.0f * _fClaw * _fClaw, _fSide * ( 3.1f + 3.4f * _fClaw ), 26.0f + 23.0f * _fClaw };
		Ring.m_vHalfU = { fThick * fInvLength, 0.0f, -fThick * fSlope * fInvLength };
		Ring.m_vHalfV = { 0.0f, fHalfY, 0.0f };
		Ring.m_fSquare = 3.5f;
		return Ring;
	}

	static void BuildHammer( SESolid* _pSolid )
	{
		const std::vector<SESolidRing> Face = { MakeRing( 0.0f, 7.2f, 7.2f, 2.0f ), MakeRing( 0.9f, 8.3f, 8.3f, 2.0f ), MakeRing( 6.8f, 8.4f, 8.4f, 2.0f ), MakeRing( 8.4f, 6.9f, 6.9f, 2.0f ) };
		Add( _pSolid, &Face, eSEMaterial_Steel, 40 );
		const std::vector<SESolidRing> Neck = { MakeRing( 7.0f, 5.7f, 5.7f, 2.0f ), MakeRing( 13.0f, 5.5f, 5.5f, 2.2f ), MakeRing( 15.0f, 7.4f, 6.6f, 4.0f ),
			MakeRing( 24.5f, 7.5f, 6.6f, 4.0f ), MakeRing( 26.5f, 6.6f, 6.3f, 3.5f ) };
		Add( _pSolid, &Neck, eSEMaterial_BlackSteel, 40 );
		std::vector<SESolidRing> Rings;
		for ( int i = 0; i <= 4; ++i )
		{
			Rings.push_back( MakeClawRing( 0.09f * i, 0.0f ) );
		}
		Add( _pSolid, &Rings, eSEMaterial_BlackSteel, 32 );
		for ( const float fSide : { -1.0f, 1.0f } )
		{
			Rings.clear();
			for ( int i = 0; i <= 10; ++i )
			{
				Rings.push_back( MakeClawRing( 0.25f + 0.075f * i, fSide ) );
			}
			Add( _pSolid, &Rings, eSEMaterial_Steel, 24 );
		}

		// the wood goes through the head and shows on the other side
		Rings.clear();
		for ( int i = 0; i <= 12; ++i )
		{
			const float fX = -8.4f + 63.4f * i / 12.0f;
			const float fHalf = 4.1f + 1.3f * fX / SEToolShapes::s_fHammerLength;
			Rings.push_back( MakeHandleRing( fX, SEToolShapes::s_fHammerFace, fHalf, 1.25f * fHalf, 2.3f ) );
		}
		Add( _pSolid, &Rings, eSEMaterial_Wood, 28 );
		Rings.clear();
		static constexpr int s_iRibs = 44;
		for ( int i = 0; i <= s_iRibs; ++i )
		{
			const float fAlong = 0.5f + 0.5f * i / s_iRibs;
			const float fEnd = std::sqrt( (std::max)( 0.12f, 1.0f - std::pow( (std::max)( 0.0f, ( fAlong - 0.955f ) / 0.045f ), 2.0f ) ) );
			const float fRib = fAlong > 0.54f && fAlong < 0.94f ? 0.28f * ( i % 2 ) : 0.0f;
			const float fHalf = ( 5.9f + 0.9f * std::sin( s_fPi * ( fAlong - 0.5f ) * 4.0f - 0.6f ) + fRib ) * fEnd;
			Rings.push_back( MakeHandleRing( fAlong * SEToolShapes::s_fHammerLength, SEToolShapes::s_fHammerFace, fHalf, 1.22f * fHalf, 2.3f ) );
		}
		Add( _pSolid, &Rings, eSEMaterial_HammerGrip, 28 );
	}

	static void BuildDrill( SESolid* _pSolid )
	{
		std::vector<SESolidRing> Rings;
		for ( int i = 0; i <= 40; ++i )
		{
			const float fZ = 1.05f * i;
			const float fHalf = 3.1f * (std::min)( 1.0f, 0.1f + fZ / 4.0f );
			SESolidRing Ring = MakeRing( fZ, fHalf, fHalf, 2.0f );
			Ring.m_fGroove = 0.42f * SmoothStep( 40.0f, 36.0f, fZ );
			Ring.m_fTwist = 2.0f * s_fPi * fZ / 21.0f;
			Rings.push_back( Ring );
		}
		Add( _pSolid, &Rings, eSEMaterial_Bit, 24, true );
		Rings = { MakeRing( 38.5f, 4.4f, 4.4f, 2.0f ), MakeRing( 40.0f, 5.0f, 5.0f, 2.0f ), MakeRing( 48.0f, 9.0f, 9.0f, 2.0f ), MakeRing( 50.0f, 9.6f, 9.6f, 2.0f ), MakeRing( 58.0f, 9.6f, 9.6f, 2.0f ), MakeRing( 59.0f, 9.0f, 9.0f, 2.0f ) };
		Add( _pSolid, &Rings, eSEMaterial_Chuck, 48, true );
		Rings = { MakeRing( 58.0f, 11.5f, 11.5f, 2.0f ), MakeRing( 59.5f, 13.4f, 13.4f, 2.0f ), MakeRing( 68.0f, 14.9f, 14.9f, 2.1f ), MakeRing( 70.0f, 14.6f, 14.6f, 2.1f ) };
		Add( _pSolid, &Rings, eSEMaterial_Collar, 48 );
		Rings = { MakeRing( 69.0f, 14.6f, 13.8f, 2.2f ), MakeRing( 71.0f, 15.6f, 14.8f, 2.2f ), MakeRing( 95.0f, 16.0f, 15.0f, 2.3f ), MakeRing( 118.0f, 15.8f, 15.0f, 2.3f ), MakeRing( 123.0f, 15.0f, 14.3f, 2.2f ),
			MakeRing( 127.0f, 13.4f, 12.8f, 2.1f ), MakeRing( 129.8f, 11.0f, 10.6f, 2.0f ), MakeRing( 131.2f, 8.6f, 8.4f, 2.0f ), MakeRing( 131.8f, 7.0f, 7.0f, 2.0f ) };
		Add( _pSolid, &Rings, eSEMaterial_Case, 48 );
		// a bubble level looks at the user, and says that it is held straight
		Rings = { MakeRing( 130.0f, 6.4f, 6.4f, 2.0f ), MakeRing( 133.2f, 6.4f, 6.4f, 2.0f ), MakeRing( 134.0f, 5.7f, 5.7f, 2.0f ) };
		Add( _pSolid, &Rings, eSEMaterial_Level, 36 );

		// the grip slants back; the battery clicks on under it
		Rings.clear();
		for ( int i = 0; i <= 12; ++i )
		{
			const float fDown = i / 12.0f;
			const float fNarrow = 1.6f * std::sin( s_fPi * fDown );
			Rings.push_back( MakeHandleRing( 8.0f + 58.0f * fDown, 98.0f + 9.0f * fDown, 8.8f - fNarrow, 11.0f - fNarrow, 2.5f ) );
		}
		Add( _pSolid, &Rings, eSEMaterial_DrillGrip, 32 );
		Rings = { MakeHandleRing( 15.0f, 86.0f, 3.2f, 3.0f, 3.0f ), MakeHandleRing( 18.0f, 84.5f, 3.8f, 5.0f, 3.0f ), MakeHandleRing( 25.0f, 86.0f, 3.8f, 5.0f, 3.0f ), MakeHandleRing( 31.0f, 85.0f, 3.2f, 3.6f, 3.0f ) };
		Add( _pSolid, &Rings, eSEMaterial_Trigger, 20 );
		Rings = { MakeHandleRing( 62.5f, 105.0f, 10.5f, 18.0f, 4.0f ), MakeHandleRing( 64.5f, 104.5f, 12.6f, 21.8f, 5.0f ), MakeHandleRing( 66.5f, 104.0f, 13.2f, 23.0f, 5.0f ), MakeHandleRing( 80.0f, 104.0f, 13.2f, 23.0f, 5.0f ),
			MakeHandleRing( 82.0f, 104.0f, 12.6f, 22.2f, 5.0f ), MakeHandleRing( 83.0f, 104.0f, 11.4f, 21.0f, 5.0f ) };
		Add( _pSolid, &Rings, eSEMaterial_Battery, 48 );
	}

	static void BuildRacket( SESolid* _pSolid )
	{
		// all the way round, so that both ends are inside
		std::vector<SESolidRing> Rings;
		static constexpr int s_iCorners = 56;
		for ( int i = 0; i <= s_iCorners; ++i )
		{
			const float fAngle = 2.0f * s_fPi * i / s_iCorners;
			const SEVec2 vOut = { std::cos( fAngle ) / SEToolShapes::s_fRacketHalfX, std::sin( fAngle ) / SEToolShapes::s_fRacketHalfY };
			const float fThick = 2.7f / std::hypot( vOut.x, vOut.y );
			SESolidRing Ring;
			Ring.m_vCenter = { SEToolShapes::s_fRacketHalfX * std::cos( fAngle ), SEToolShapes::s_fRacketHalfY * std::sin( fAngle ), 4.0f };
			Ring.m_vHalfU = { fThick * vOut.x, fThick * vOut.y, 0.0f };
			Ring.m_vHalfV = { 0.0f, 0.0f, 4.0f };
			Ring.m_fSquare = 2.6f;
			Rings.push_back( Ring );
		}
		Add( _pSolid, &Rings, eSEMaterial_RacketFrame, 16 );

		// two layers of wires, which is where the spark jumps
		static constexpr float s_fSpacing = 5.5f;
		static constexpr float s_fWire = 0.42f;
		for ( int i = -5; i <= 5; ++i )
		{
			const float fY = i * s_fSpacing;
			const float fEnd = SEToolShapes::s_fRacketHalfX * std::sqrt( 1.0f - fY * fY / ( SEToolShapes::s_fRacketHalfY * SEToolShapes::s_fRacketHalfY ) );
			Rings = { MakeHandleRing( -fEnd, 2.4f, s_fWire, s_fWire, 2.0f ), MakeHandleRing( fEnd, 2.4f, s_fWire, s_fWire, 2.0f ) };
			Rings[ 0 ].m_vCenter.y = fY;
			Rings[ 1 ].m_vCenter.y = fY;
			Add( _pSolid, &Rings, eSEMaterial_Wire, 6 );
		}
		for ( int i = -7; i <= 7; ++i )
		{
			const float fX = i * s_fSpacing;
			const float fEnd = SEToolShapes::s_fRacketHalfY * std::sqrt( 1.0f - fX * fX / ( SEToolShapes::s_fRacketHalfX * SEToolShapes::s_fRacketHalfX ) );
			Rings.clear();
			for ( const float fY : { -fEnd, fEnd } )
			{
				SESolidRing Ring;
				Ring.m_vCenter = { fX, fY, 5.4f };
				Ring.m_vHalfU = { s_fWire, 0.0f, 0.0f };
				Ring.m_vHalfV = { 0.0f, 0.0f, s_fWire };
				Rings.push_back( Ring );
			}
			Add( _pSolid, &Rings, eSEMaterial_Wire, 6 );
		}

		// two arms hold the frame
		for ( const float fSide : { -1.0f, 1.0f } )
		{
			Rings.clear();
			for ( int i = 0; i <= 8; ++i )
			{
				const float fAlong = i / 8.0f;
				SESolidRing Ring = MakeHandleRing( 36.0f + 32.0f * fAlong, 4.0f + 1.5f * fAlong, 2.6f, 3.4f, 2.6f );
				Ring.m_vCenter.y = fSide * ( 17.0f * ( 1.0f - fAlong ) * ( 1.0f - 0.25f * fAlong ) + 1.5f );
				Rings.push_back( Ring );
			}
			Add( _pSolid, &Rings, eSEMaterial_RacketFrame, 16 );
		}
		Rings = { MakeHandleRing( 60.0f, 5.5f, 3.6f, 4.0f, 2.6f ), MakeHandleRing( 64.0f, 5.8f, 5.6f, 5.2f, 2.6f ), MakeHandleRing( 72.0f, 6.2f, 7.4f, 6.2f, 2.6f ),
			MakeHandleRing( 96.0f, 6.2f, 7.4f, 6.2f, 2.6f ), MakeHandleRing( 98.0f, 6.2f, 6.8f, 5.8f, 2.6f ) };
		Add( _pSolid, &Rings, eSEMaterial_RacketFrame, 32 );
		Rings.clear();
		static constexpr int s_iRibs = 28;
		for ( int i = 0; i <= s_iRibs; ++i )
		{
			const float fAlong = static_cast<float>( i ) / s_iRibs;
			const float fEnd = std::sqrt( (std::max)( 0.15f, 1.0f - std::pow( (std::max)( 0.0f, ( fAlong - 0.93f ) / 0.07f ), 2.0f ) ) );
			const float fHalf = ( 6.9f + 0.6f * std::sin( s_fPi * fAlong ) + ( fAlong < 0.9f ? 0.35f * ( i % 2 ) : 0.0f ) ) * fEnd;
			Rings.push_back( MakeHandleRing( 97.0f + 58.0f * fAlong, 6.2f, fHalf, 0.84f * fHalf, 2.6f ) );
		}
		Add( _pSolid, &Rings, eSEMaterial_RacketGrip, 28 );
		Rings = { MakeRing( 11.0f, 4.0f, 3.0f, 2.4f ), MakeRing( 13.4f, 3.8f, 2.8f, 2.4f ), MakeRing( 14.0f, 3.0f, 2.1f, 2.4f ) };
		for ( SESolidRing& Ring : Rings )
		{
			Ring.m_vCenter.x = 90.0f;
		}
		Add( _pSolid, &Rings, eSEMaterial_RacketButton, 24 );
	}

	/// true on a bolt of lightning, 12 units long
	static bool IsBolt( float _fX, float _fY )
	{
		const float fAlong = _fX / 12.0f;
		if ( fAlong < 0.0f || fAlong > 1.0f )
		{
			return false;
		}
		const bool bFirst = fAlong < 0.5f;
		const float fMiddle = bFirst ? 2.4f - 5.0f * fAlong : 2.6f - 5.0f * ( fAlong - 0.5f ) - 0.2f;
		const float fHalf = bFirst ? 0.5f + 2.4f * fAlong : 2.4f * ( 1.0f - fAlong ) + 0.3f;
		return std::fabs( _fY - fMiddle + 1.2f ) < fHalf;
	}

	static SESolidPaint PaintCase( const SEVec3* _pPosition )
	{
		const float fX = _pPosition->x;
		const float fY = _pPosition->y;
		const float fZ = _pPosition->z;
		const float fAngle = std::atan2( fY, fX );
		// slots to breathe through: along the sides, and like rays around the back
		const float fSide = SmoothStep( 0.35f, 0.6f, std::sin( fZ * 1.45f ) ) * SmoothStep( 105.0f, 107.0f, fZ ) * SmoothStep( 121.0f, 119.0f, fZ ) * SmoothStep( 9.0f, 7.5f, std::fabs( fX ) );
		const float fRadius = std::hypot( fX, fY );
		const float fBack = SmoothStep( 0.30f, 0.55f, std::cos( 18.0f * fAngle ) ) * SmoothStep( 124.5f, 125.5f, fZ ) * SmoothStep( 8.6f, 9.2f, fRadius );
		const float fSlot = (std::max)( fSide, fBack );
		const float fBand = SmoothStep( 1.6f, 0.9f, std::fabs( fZ - 102.2f ) );
		const SEColor Shell = MixColors( &s_Yellow, &s_Rubber, fBand );
		SESolidPaint Paint = { Shade( &Shell, 1.0f - 0.9f * fSlot ), ( 0.75f - 0.4f * fBand ) * ( 1.0f - fSlot ) };
		// a label on each side, too small to read
		if ( fZ > 75.0f && fZ < 98.0f && std::fabs( fX + 1.0f ) < 4.2f )
		{
			const bool bLetter = std::fabs( fX + 1.0f ) < 1.9f && GetNoise( fZ * 0.9f, 4.0f ) > 0.45f;
			Paint.m_Color = bLetter ? SEColor{ 0.9f, 0.9f, 0.9f, 1.0f } : s_Rubber;
		}
		return Paint;
	}

	static SESolidPaint PaintLevel( const SEVec3* _pPosition )
	{
		const float fRadius = std::hypot( _pPosition->x, _pPosition->y );
		const SEColor Liquid = { 0.55f, 0.90f, 0.10f, 1.0f };
		const SEColor Bubble = { 0.90f, 1.0f, 0.62f, 1.0f };
		const SEColor Color = MixColors( &Bubble, &Liquid, SmoothStep( 1.2f, 1.7f, fRadius ) );
		const SEColor Marked = Shade( &Color, 1.0f - 0.75f * SmoothStep( 0.55f, 0.10f, std::fabs( fRadius - 2.5f ) ) );
		const float fRim = SmoothStep( 4.2f, 4.9f, fRadius );
		return { MixColors( &Marked, &s_Rubber, fRim ), 1.0f - 0.5f * fRim };
	}

	static SESolidPaint PaintBattery( const SEVec3* _pPosition )
	{
		const float fX = _pPosition->x;
		const float fY = _pPosition->y;
		const SEColor Pack = MixColors( &s_Rubber, &s_Yellow, SmoothStep( 1.7f, 0.9f, std::fabs( fX - 76.5f ) ) );
		if ( _pPosition->z < 125.0f || std::fabs( fY ) > 8.0f )
		{
			return { Pack, 0.5f };
		}
		// four lamps show how full it is
		const float fLamp = 4.0f * std::fabs( fY / 4.0f - std::floor( fY / 4.0f ) - 0.5f );
		const float fLit = SmoothStep( 1.5f, 0.8f, fLamp ) * SmoothStep( 1.7f, 0.8f, std::fabs( fX - 71.0f ) );
		const SEColor Green = { 0.25f, 1.0f, 0.35f, 1.0f };
		return { MixColors( &Pack, &Green, fLit ), 0.5f };
	}
}

using namespace SEToolShapesTools;

void SEToolShapes::Build( int _iTool, SESolid* _pSolid )
{
	*_pSolid = SESolid();
	switch ( _iTool )
	{
	case eSETool_Hammer:
		BuildHammer( _pSolid );
		break;
	case eSETool_Drill:
		BuildDrill( _pSolid );
		break;
	default:
		BuildRacket( _pSolid );
		break;
	}
}

SESolidPaint SEToolShapes::Paint( int _iMaterial, const SEVec3* _pPosition )
{
	const float fX = _pPosition->x;
	const float fY = _pPosition->y;
	const float fZ = _pPosition->z;
	switch ( _iMaterial )
	{
	case eSEMaterial_Steel:
	case eSEMaterial_BlackSteel:
	{
		const SEColor Black = { 0.13f, 0.135f, 0.15f, 1.0f };
		const SEColor Metal = _iMaterial == eSEMaterial_Steel ? s_Steel : Black;
		return { Shade( &Metal, 0.84f + 0.30f * GetNoise( fX * 0.5f + 0.9f * fZ, fY * 0.5f + 0.06f * fZ + 9.0f ) ), _iMaterial == eSEMaterial_Steel ? 1.0f : 0.6f };
	}
	case eSEMaterial_Wood:
	{
		const SEColor Light = { 0.80f, 0.60f, 0.36f, 1.0f };
		const SEColor Dark = { 0.55f, 0.35f, 0.17f, 1.0f };
		return { MixColors( &Light, &Dark, GetNoise( fX * 0.05f, fY * 1.5f + 0.4f * fZ + 1.2f * GetNoise( fX * 0.04f, 3.0f ) ) ), 0.45f };
	}
	case eSEMaterial_HammerGrip:
	{
		const SEColor Band = { 0.72f, 0.10f, 0.06f, 1.0f };
		return { MixColors( &Band, &s_Rubber, SmoothStep( 57.2f, 57.9f, fX ) ), 0.25f };
	}
	case eSEMaterial_Bit:
		return { { 0.58f, 0.60f, 0.63f, 1.0f }, 1.0f };
	case eSEMaterial_Chuck:
	{
		const float fAngle = std::atan2( fY, fX );
		const SEColor Metal = { 0.42f, 0.44f, 0.47f, 1.0f };
		const float fRidge = fZ > 49.0f ? 0.5f + 0.5f * std::sin( 26.0f * fAngle ) : 0.45f + 0.4f * std::fabs( std::sin( 1.5f * fAngle ) );
		return { Shade( &Metal, 0.45f + 0.7f * fRidge ), 1.0f };
	}
	case eSEMaterial_Case:
		return PaintCase( _pPosition );
	case eSEMaterial_Level:
		return PaintLevel( _pPosition );
	case eSEMaterial_DrillGrip:
	{
		// yellow down the sides, and knobs where the palm goes
		const float fYellow = SmoothStep( 4.8f, 5.6f, std::fabs( fY ) ) * SmoothStep( 60.4f, 59.6f, fX );
		const SEColor Palm = Shade( &s_Rubber, 1.0f + 1.4f * (std::max)( 0.0f, std::sin( fX * 1.7f ) * std::sin( fY * 1.7f ) ) );
		return { MixColors( &Palm, &s_Yellow, fYellow ), 0.25f + 0.45f * fYellow };
	}
	case eSEMaterial_Trigger:
		return { s_Red, 0.6f };
	case eSEMaterial_Battery:
		return PaintBattery( _pPosition );
	case eSEMaterial_Wire:
		return { { 0.70f, 0.72f, 0.76f, 1.0f }, 0.8f };
	case eSEMaterial_RacketFrame:
	{
		const SEColor Blue = { 0.05f, 0.30f, 0.85f, 1.0f };
		const SEColor Bolt = { 1.0f, 0.85f, 0.10f, 1.0f };
		return { fZ > 8.0f && IsBolt( fX - 70.0f, fY ) ? Bolt : Blue, 0.8f };
	}
	case eSEMaterial_RacketButton:
		return { s_Red, 0.9f };
	default:
		return { s_Rubber, 0.35f };
	}
}
