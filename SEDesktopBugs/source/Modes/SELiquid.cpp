// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SEDesktopPixels.h>
#include <Desktop/SEShading.h>
#include <Modes/SECreatureTools.h>
#include <Modes/SELiquid.h>
#include <Sound/SESounds.h>

using namespace SECreatureTools;

namespace SELiquidTuning
{
	static constexpr size_t s_uiMostDrops = 260;
	static constexpr int s_iTile = SECanvas::s_iTileSize;
	/// how often each wet tile is dried and drawn anew; water also shows what is behind it, so more often
	static constexpr float s_fBloodRefresh = 1.0f;
	static constexpr float s_fWaterRefresh = 0.4f;
}

using namespace SELiquidTuning;

struct SEFilmPoint
{
	int m_iX = 0;
	int m_iY = 0;
	float m_fHeight = 0.0f;
	float m_fFreshness = 1.0f;
	SEVec3 m_vNormal;
};

const wchar_t* SELiquid::GetTypeName( bool _bWater, int _iType )
{
	static const wchar_t* const s_wszBlood[ eSEBloodType_Count ] = { L"Drips", L"Splats", L"Spray", L"Handprints", L"Smears", L"From windows" };
	static const wchar_t* const s_wszWater[ eSERainType_Count ] = { L"Drizzle", L"Running drops", L"Heavy drops" };
	return _bWater ? s_wszWater[ _iType ] : s_wszBlood[ _iType ];
}

void SELiquid::Initialize( uint32 _uiSeed, bool _bWater )
{
	m_Random.Seed( _uiSeed );
	m_bWater = _bWater;
}

void SELiquid::StartOver( const SEModeContext* _pContext )
{
	m_Film.Resize( static_cast<int>( _pContext->m_fWidth ), static_cast<int>( _pContext->m_fHeight ) );
	m_Layer.Resize( static_cast<int>( _pContext->m_fWidth ), static_cast<int>( _pContext->m_fHeight ) );
	m_Drops.clear();
	m_iNextTile = 0;
	m_vLastCursor = _pContext->m_vCursor;
	if ( m_bWater && ( _pContext->m_pSettings->m_iTypes & 1 << eSERainType_Drizzle ) != 0 )
	{
		// it has been raining for a while
		for ( int i = 0; i < 7 * _pContext->m_pSettings->m_iCount; ++i )
		{
			const SEVec2 vPlace = { m_Random.Range( 0.0f, _pContext->m_fWidth ), m_Random.Range( 0.0f, _pContext->m_fHeight ) };
			for ( int iNear = 0; iNear < 2; ++iNear )
			{
				const SEVec2 vNear = { vPlace.x + m_Random.Range( -90.0f, 90.0f ) * m_fScale, vPlace.y + m_Random.Range( -90.0f, 90.0f ) * m_fScale };
				AddSpot( &vNear, m_fScale * 1.3f, 1.2f * m_fScale );
			}
			AddSpot( &vPlace, m_fScale * ( 1.6f + 6.0f * std::pow( m_Random.Range( 0.0f, 1.0f ), 3.0f ) ), 2.0f * m_fScale );
		}
	}
}

void SELiquid::Update( const SEModeContext* _pContext )
{
	const float fDelta = _pContext->m_fDeltaTime;
	m_fScale = _pContext->m_fDpiScale * _pContext->m_pSettings->m_iSize / 100.0f;
	m_fTime += fDelta;
	if ( m_Layer.GetWidth() != static_cast<int>( _pContext->m_fWidth ) || m_Layer.GetHeight() != static_cast<int>( _pContext->m_fHeight ) )
	{
		StartOver( _pContext );
	}
	else
	{
		m_Layer.KeepFrame();
	}

	if ( m_bWater && _pContext->m_pSounds != nullptr )
	{
		_pContext->m_pSounds->AddLoop( eSESoundLoop_Rain, (std::min)( 0.8f, 0.05f * std::sqrt( static_cast<float>( _pContext->m_pSettings->m_iCount ) ) ) );
	}
	FollowWindow( _pContext );
	for ( const SEDrop& Drop : m_Drops )
	{
		const RECT Area = GetArea( &Drop );
		m_Film.Touch( &Area );
	}

	const int iCount = _pContext->m_pSettings->m_iCount;
	m_fMessTimer -= fDelta;
	const float fRate = iCount * Mix( 0.004f, 0.05f, _pContext->m_pSettings->m_iActivity / 100.0f ) * ( m_bWater ? 11.0f : 1.0f );
	for ( int i = 0; i < 8 && m_fMessTimer <= 0.0f && iCount > 0; ++i )
	{
		m_fMessTimer += m_Random.Range( 0.4f, 1.6f ) / fRate;
		MakeMess( _pContext );
	}

	// one that hits the ground makes a splat, and with it more drops
	const size_t uiDrops = m_Drops.size();
	for ( size_t i = 0; i < uiDrops; ++i )
	{
		SEDrop Drop = m_Drops[ i ];
		if ( !UpdateDrop( _pContext, &Drop ) )
		{
			Drop.m_fRadius = 0.0f;
		}
		m_Drops[ i ] = Drop;
	}
	MergeDrops();
	std::erase_if( m_Drops, []( const SEDrop& _Drop )
	{
		return _Drop.m_fRadius <= 0.0f;
	} );
	UseMouse( _pContext );
	Age( _pContext );
	Paint( _pContext );
}

void SELiquid::FollowWindow( const SEModeContext* _pContext )
{
	const SEActiveWindow Window = _pContext->m_ActiveWindow;
	const SEActiveWindow Last = m_LastWindow;
	m_LastWindow = Window;
	if ( !Last.m_bValid )
	{
		return;
	}
	if ( !Window.m_bValid || Window.m_uiId != Last.m_uiId )
	{
		if ( !SEActiveWindow::IsShown( Last.m_uiId ) )
		{
			// what was on it goes with it
			m_Film.Clear( &Last.m_Rect );
		}
		return;
	}

	const int iX = Window.m_Rect.left - Last.m_Rect.left;
	const int iY = Window.m_Rect.top - Last.m_Rect.top;
	const bool bSameSize = Window.m_Rect.right - Last.m_Rect.right == iX && Window.m_Rect.bottom - Last.m_Rect.bottom == iY;
	if ( bSameSize && ( iX != 0 || iY != 0 ) )
	{
		m_Film.Move( &Last.m_Rect, iX, iY );
		for ( SEDrop& Drop : m_Drops )
		{
			if ( Drop.m_eState != eSEDropState::Fall && Last.Contains( &Drop.m_vPosition ) )
			{
				const RECT Area = GetArea( &Drop );
				m_Film.Touch( &Area );
				Drop.m_vPosition.x += iX;
				Drop.m_vPosition.y += iY;
			}
		}
	}
}

void SELiquid::UseMouse( const SEModeContext* _pContext )
{
	const SEVec2 vCursor = _pContext->m_vCursor;
	const bool bMoved = vCursor.x != m_vLastCursor.x || vCursor.y != m_vLastCursor.y;
	if ( _pContext->m_pSettings->m_iMouse == eSELiquidMouse_Wipe && bMoved && !_pContext->IsArmed() )
	{
		SEFilmStrokeDesc Cloth;
		Cloth.m_vStart = m_vLastCursor;
		Cloth.m_vEnd = vCursor;
		Cloth.m_fStartRadius = 17.0f * _pContext->m_fDpiScale;
		Cloth.m_fEndRadius = Cloth.m_fStartRadius;
		m_Film.Wipe( &Cloth );
		std::erase_if( m_Drops, [ &vCursor, &Cloth ]( const SEDrop& _Drop )
		{
			return std::hypot( _Drop.m_vPosition.x - vCursor.x, _Drop.m_vPosition.y - vCursor.y ) < Cloth.m_fEndRadius;
		} );
	}
	m_vLastCursor = vCursor;
}

void SELiquid::MakeMess( const SEModeContext* _pContext )
{
	const int iType = PickType( _pContext->m_pSettings->m_iTypes, static_cast<int>( m_Random.Next() % 1000u ) );
	SEVec2 vPlace = { m_Random.Range( 0.03f, 0.97f ) * _pContext->m_fWidth, m_Random.Range( 0.05f, 0.85f ) * _pContext->m_fHeight };
	if ( m_bWater )
	{
		switch ( iType )
		{
		case eSERainType_Running:
			// some start in the middle of the glass, most at the top
			vPlace.y = m_Random.Range( 0.0f, 1.0f ) < 0.6f ? 0.0f : vPlace.y;
			AddDrop( &vPlace, m_Random.Range( 3.6f, 6.5f ) * m_fScale, eSEDropState::Swell );
			break;
		case eSERainType_Heavy:
			AddSpot( &vPlace, m_Random.Range( 5.0f, 8.0f ) * m_fScale, 2.6f * m_fScale );
			for ( int i = 0; i < 7; ++i )
			{
				const float fAngle = m_Random.Range( -s_fPi, s_fPi );
				const float fFar = m_Random.Range( 8.0f, 24.0f ) * m_fScale;
				const SEVec2 vSpot = { vPlace.x + fFar * std::cos( fAngle ), vPlace.y + fFar * std::sin( fAngle ) };
				AddSpot( &vSpot, m_Random.Range( 0.8f, 2.0f ) * m_fScale, 1.6f * m_fScale );
			}
			AddDrop( &vPlace, m_Random.Range( 5.5f, 8.5f ) * m_fScale, eSEDropState::Run );
			break;
		default:
			for ( int iNear = 0; iNear < 2; ++iNear )
			{
				const SEVec2 vNear = { vPlace.x + m_Random.Range( -90.0f, 90.0f ) * m_fScale, vPlace.y + m_Random.Range( -90.0f, 90.0f ) * m_fScale };
				AddSpot( &vNear, m_fScale * 1.3f, 1.2f * m_fScale );
			}
			AddSpot( &vPlace, m_fScale * ( 1.6f + 6.0f * std::pow( m_Random.Range( 0.0f, 1.0f ), 3.0f ) ), 2.0f * m_fScale );
			break;
		}
		return;
	}

	SEPlayAtDesc Sound = { .m_iSound = eSESound_Splat, .m_vPosition = vPlace, .m_fVolume = 0.35f };
	switch ( iType )
	{
	case eSEBloodType_Splats:
		Sound.m_fVolume = 0.7f;
		AddSplat( &vPlace, m_Random.Range( 12.0f, 34.0f ) * m_fScale );
		break;
	case eSEBloodType_Spray:
		AddSpray( _pContext );
		break;
	case eSEBloodType_Hands:
		AddHand( &vPlace );
		break;
	case eSEBloodType_Smears:
		AddSmear( &vPlace );
		break;
	default:
	{
		// drops are only heard when they land
		Sound.m_fVolume = 0.0f;
		// a few side by side out of the same seam
		const RECT* pWindow = &_pContext->m_ActiveWindow.m_Rect;
		const bool bWindow = iType == eSEBloodType_Windows && _pContext->m_ActiveWindow.m_bValid;
		vPlace.x = bWindow ? static_cast<float>( pWindow->left ) + m_Random.Range( 0.04f, 0.96f ) * ( pWindow->right - pWindow->left ) : vPlace.x;
		vPlace.y = bWindow ? static_cast<float>( pWindow->top ) + 1.0f : 0.0f;
		const int iDrops = 1 + static_cast<int>( m_Random.Next() % 4u );
		for ( int i = 0; i < iDrops; ++i )
		{
			const float fRadius = m_Random.Range( 3.5f, 6.5f ) * m_fScale;
			AddSeam( &vPlace, fRadius );
			AddDrop( &vPlace, fRadius, eSEDropState::Swell );
			vPlace.x += m_Random.Range( 2.5f, 7.0f ) * fRadius;
		}
		break;
	}
	}
	if ( Sound.m_fVolume > 0.0f )
	{
		PlayAt( _pContext, &Sound );
	}
}

void SELiquid::AddDrop( const SEVec2* _pPosition, float _fRadius, eSEDropState _eState )
{
	if ( m_Drops.size() >= s_uiMostDrops )
	{
		return;
	}
	SEDrop Drop;
	Drop.m_vPosition = *_pPosition;
	Drop.m_eState = _eState;
	Drop.m_fFullRadius = _fRadius;
	Drop.m_fRadius = _eState == eSEDropState::Swell ? 0.4f * _fRadius : _fRadius;
	Drop.m_fTimer = _eState == eSEDropState::Swell ? m_Random.Range( 0.4f, 2.2f ) : m_Random.Range( 0.0f, 0.4f );
	Drop.m_fLoss = m_Random.Range( 0.0015f, 0.007f );
	Drop.m_fPhase = m_Random.Range( 0.0f, 500.0f );
	m_Drops.push_back( Drop );
}

void SELiquid::AddSpot( const SEVec2* _pPosition, float _fRadius, float _fHeight )
{
	SEFilmStrokeDesc Spot;
	Spot.m_vStart = *_pPosition;
	Spot.m_vEnd = { _pPosition->x + 0.25f * _fRadius, _pPosition->y + 0.3f * _fRadius };
	Spot.m_fStartRadius = _fRadius;
	Spot.m_fEndRadius = 0.95f * _fRadius;
	Spot.m_fHeight = (std::min)( _fHeight, 0.8f * _fRadius );
	m_Film.AddStroke( &Spot );
}

void SELiquid::AddSeam( const SEVec2* _pPosition, float _fRadius )
{
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		const float fWide = m_Random.Range( 1.5f, 6.0f ) * _fRadius;
		SEFilmStrokeDesc Lump;
		Lump.m_vStart = *_pPosition;
		Lump.m_fStartRadius = 0.75f * _fRadius;
		float fWay = 0.0f;
		while ( fWay < fWide )
		{
			fWay += m_Random.Range( 0.4f, 1.1f ) * _fRadius;
			const float fThin = (std::max)( 0.12f, 1.0f - fWay / fWide );
			Lump.m_vEnd = { _pPosition->x + iSide * fWay, _pPosition->y };
			Lump.m_fEndRadius = _fRadius * m_Random.Range( 0.25f, 0.85f ) * std::sqrt( fThin );
			Lump.m_fHeight = 0.55f * (std::max)( Lump.m_fStartRadius, Lump.m_fEndRadius );
			m_Film.AddStroke( &Lump );
			Lump.m_vStart = Lump.m_vEnd;
			Lump.m_fStartRadius = Lump.m_fEndRadius;
		}
	}
}

void SELiquid::AddSplat( const SEVec2* _pPosition, float _fRadius )
{
	SEFilmStrokeDesc Blot;
	Blot.m_fHeight = 2.4f * m_fScale;
	Blot.m_fRagged = 1.0f;
	for ( int i = 0; i < 5; ++i )
	{
		Blot.m_vStart = { _pPosition->x + m_Random.Range( -0.45f, 0.45f ) * _fRadius, _pPosition->y + m_Random.Range( -0.45f, 0.45f ) * _fRadius };
		Blot.m_vEnd = { _pPosition->x + m_Random.Range( -0.3f, 0.3f ) * _fRadius, _pPosition->y + m_Random.Range( -0.3f, 0.3f ) * _fRadius };
		Blot.m_fStartRadius = m_Random.Range( 0.6f, 0.95f ) * _fRadius;
		Blot.m_fEndRadius = m_Random.Range( 0.6f, 1.0f ) * _fRadius;
		m_Film.AddStroke( &Blot );
	}

	const bool bSmall = _fRadius < 11.0f * m_fScale;
	const int iRays = ( bSmall ? 6 : 13 ) + static_cast<int>( m_Random.Next() % ( bSmall ? 5u : 12u ) );
	const float fThrown = m_Random.Range( -s_fPi, s_fPi );
	for ( int i = 0; i < iRays; ++i )
	{
		const float fAngle = 2.0f * s_fPi * ( i + m_Random.Range( -0.9f, 0.9f ) ) / iRays;
		const float fCos = std::cos( fAngle );
		const float fSin = std::sin( fAngle );
		// a few fly far, most do not
		const float fLuck = m_Random.Range( 0.0f, 1.0f );
		// it came from one side, so it goes further on the other
		const float fSide = 0.75f + 0.45f * std::cos( fAngle - fThrown );
		const float fLong = _fRadius * ( 0.85f + ( bSmall ? 0.5f : 1.5f ) * fLuck * fLuck * fLuck * fSide );
		SEFilmStrokeDesc Ray;
		Ray.m_vStart = { _pPosition->x + 0.6f * _fRadius * fCos, _pPosition->y + 0.6f * _fRadius * fSin };
		Ray.m_vEnd = { _pPosition->x + fLong * fCos, _pPosition->y + fLong * fSin };
		Ray.m_fStartRadius = m_Random.Range( 0.12f, 0.34f ) * _fRadius;
		Ray.m_fEndRadius = m_Random.Range( 0.02f, 0.06f ) * _fRadius;
		Ray.m_fHeight = 1.8f * m_fScale;
		m_Film.AddStroke( &Ray );
		const SEVec2 vEnd = Ray.m_vEnd;
		AddSpot( &vEnd, m_Random.Range( 0.05f, 0.12f ) * _fRadius, 2.2f * m_fScale );
		// spots further out, drawn out along the way they flew
		for ( int iSpot = 0; iSpot < ( bSmall ? 1 : 4 ); ++iSpot )
		{
			const float fFar = fLong + _fRadius * 3.0f * fSide * std::pow( m_Random.Range( 0.0f, 1.0f ), 2.0f );
			const float fTurn = fAngle + m_Random.Range( -0.12f, 0.12f );
			const float fSpot = m_Random.Range( 0.02f, 0.07f ) * _fRadius + 0.5f;
			SEFilmStrokeDesc Spot;
			Spot.m_vStart = { _pPosition->x + fFar * std::cos( fTurn ), _pPosition->y + fFar * std::sin( fTurn ) };
			Spot.m_vEnd = { Spot.m_vStart.x + 2.5f * fSpot * std::cos( fTurn ), Spot.m_vStart.y + 2.5f * fSpot * std::sin( fTurn ) };
			Spot.m_fStartRadius = fSpot;
			Spot.m_fEndRadius = 0.4f * fSpot;
			Spot.m_fHeight = (std::min)( 1.8f * m_fScale, fSpot );
			m_Film.AddStroke( &Spot );
		}
	}
	const int iRunning = 2 + static_cast<int>( m_Random.Next() % 4u );
	for ( int i = 0; i < iRunning && _fRadius > 7.0f * m_fScale; ++i )
	{
		const SEVec2 vFrom = { _pPosition->x + m_Random.Range( -0.8f, 0.8f ) * _fRadius, _pPosition->y + m_Random.Range( 0.3f, 0.7f ) * _fRadius };
		AddDrop( &vFrom, m_Random.Range( 2.2f, 4.8f ) * m_fScale, eSEDropState::Swell );
	}
}

void SELiquid::AddSpray( const SEModeContext* _pContext )
{
	// thrown off something that swings: a bent line of spots, larger ones first
	SEVec2 vPlace = { m_Random.Range( 0.05f, 0.95f ) * _pContext->m_fWidth, m_Random.Range( 0.1f, 0.8f ) * _pContext->m_fHeight };
	float fAngle = m_Random.Range( -s_fPi, s_fPi );
	const float fBend = m_Random.Range( -0.07f, 0.07f );
	const int iSpots = 26 + static_cast<int>( m_Random.Next() % 24u );
	for ( int i = 0; i < iSpots; ++i )
	{
		const float fLate = static_cast<float>( i ) / iSpots;
		fAngle += fBend;
		const float fStep = m_Random.Range( 5.0f, 19.0f ) * m_fScale;
		vPlace.x += fStep * std::cos( fAngle );
		vPlace.y += fStep * std::sin( fAngle );
		const float fSpot = m_Random.Range( 0.8f, 5.0f ) * ( 1.0f - 0.7f * fLate ) * m_fScale;
		const float fAside = m_Random.Range( -12.0f, 12.0f ) * m_fScale;
		SEFilmStrokeDesc Spot;
		Spot.m_vStart = { vPlace.x - fAside * std::sin( fAngle ), vPlace.y + fAside * std::cos( fAngle ) };
		const float fTail = fSpot * m_Random.Range( 1.5f, 4.5f );
		Spot.m_vEnd = { Spot.m_vStart.x + fTail * std::cos( fAngle ), Spot.m_vStart.y + fTail * std::sin( fAngle ) };
		Spot.m_fStartRadius = fSpot;
		Spot.m_fEndRadius = 0.25f * fSpot;
		Spot.m_fHeight = (std::min)( 2.2f * m_fScale, 0.8f * fSpot );
		m_Film.AddStroke( &Spot );
		if ( fSpot > 3.2f * m_fScale )
		{
			AddDrop( &Spot.m_vStart, 0.7f * fSpot, eSEDropState::Swell );
		}
	}
}

void SELiquid::AddHand( const SEVec2* _pPosition )
{
	// for a right hand that is 100 long: start and end of each part, and the radius there
	static constexpr float s_fParts[][ 6 ] = {
		{ -11.0f, 22.0f, -6.0f, 40.0f, 15.0f, 13.0f }, { 9.0f, 20.0f, 8.0f, 38.0f, 15.0f, 13.0f }, { -12.0f, 10.0f, 13.0f, 9.0f, 9.0f, 9.0f },
		{ -20.0f, -6.0f, -23.0f, -16.0f, 5.6f, 5.4f }, { -24.0f, -21.0f, -26.5f, -30.0f, 5.2f, 5.6f },
		{ -7.0f, -10.0f, -8.0f, -24.0f, 6.0f, 5.7f }, { -8.5f, -30.0f, -9.5f, -43.0f, 5.4f, 5.9f },
		{ 6.5f, -11.0f, 7.0f, -27.0f, 6.0f, 5.7f }, { 7.2f, -33.0f, 7.8f, -47.0f, 5.4f, 6.0f },
		{ 19.0f, -7.0f, 21.5f, -21.0f, 5.8f, 5.6f }, { 22.5f, -27.0f, 24.5f, -39.0f, 5.3f, 5.8f },
		{ 25.0f, 24.0f, 34.0f, 12.0f, 7.0f, 6.0f }, { 37.0f, 7.0f, 42.0f, -3.0f, 5.6f, 6.4f },
	};
	const float fSize = 1.15f * m_fScale;
	const float fTurn = m_Random.Range( -0.6f, 0.6f );
	const float fMirror = m_Random.Next() % 2u == 0u ? 1.0f : -1.0f;
	const float fCos = std::cos( fTurn ) * fSize;
	const float fSin = std::sin( fTurn ) * fSize;
	// some slide down before they let go
	const float fSlide = m_Random.Range( 0.0f, 1.0f ) < 0.45f ? m_Random.Range( 40.0f, 170.0f ) * m_fScale : 0.0f;
	for ( const auto& fPart : s_fParts )
	{
		SEFilmStrokeDesc Part;
		Part.m_vStart = { _pPosition->x + fPart[ 0 ] * fMirror * fCos - fPart[ 1 ] * fSin, _pPosition->y + fPart[ 0 ] * fMirror * fSin + fPart[ 1 ] * fCos };
		Part.m_vEnd = { _pPosition->x + fPart[ 2 ] * fMirror * fCos - fPart[ 3 ] * fSin, _pPosition->y + fPart[ 2 ] * fMirror * fSin + fPart[ 3 ] * fCos };
		Part.m_fStartRadius = fPart[ 4 ] * fSize;
		Part.m_fEndRadius = fPart[ 5 ] * fSize;
		Part.m_fHeight = 1.7f * m_fScale;
		Part.m_fRagged = 0.25f;
		Part.m_fPatchy = 0.62f;
		m_Film.AddStroke( &Part );
		for ( int i = 0; i < 4 && fSlide > 0.0f; ++i )
		{
			const float fAside = m_Random.Range( -0.8f, 0.8f ) * Part.m_fEndRadius;
			SEFilmStrokeDesc Streak;
			Streak.m_vStart = { Part.m_vEnd.x + fAside, Part.m_vEnd.y };
			Streak.m_vEnd = { Streak.m_vStart.x + 0.08f * fSlide, Streak.m_vStart.y + fSlide * m_Random.Range( 0.6f, 1.1f ) };
			Streak.m_fStartRadius = m_Random.Range( 0.8f, 2.4f ) * m_fScale;
			Streak.m_fEndRadius = 0.4f * m_fScale;
			Streak.m_fHeight = m_Random.Range( 0.7f, 1.3f ) * m_fScale;
			Streak.m_fPatchy = 0.45f;
			m_Film.AddStroke( &Streak );
		}
	}
	for ( int i = 0; i < 2; ++i )
	{
		const SEVec2 vFrom = { _pPosition->x + m_Random.Range( -18.0f, 18.0f ) * fSize, _pPosition->y + m_Random.Range( 30.0f, 46.0f ) * fSize };
		AddDrop( &vFrom, m_Random.Range( 2.4f, 4.0f ) * m_fScale, eSEDropState::Swell );
	}
}

void SELiquid::AddSmear( const SEVec2* _pPosition )
{
	// a broad brush of many hairs along a bend, running dry towards the end
	static constexpr int s_iHairs = 22;
	static constexpr int s_iSteps = 14;
	const float fWidth = m_Random.Range( 16.0f, 34.0f ) * m_fScale;
	const float fStep = m_Random.Range( 12.0f, 24.0f ) * m_fScale;
	const float fStart = m_Random.Range( -0.7f, 0.7f ) + ( m_Random.Next() % 2u == 0u ? 0.0f : s_fPi );
	const float fBend = m_Random.Range( -0.09f, 0.09f );
	for ( int iHair = 0; iHair < s_iHairs; ++iHair )
	{
		const float fAside = fWidth * ( 2.0f * ( iHair + 0.5f ) / s_iHairs - 1.0f );
		const int iLast = s_iSteps - static_cast<int>( m_Random.Next() % 9u );
		SEVec2 vMiddle = *_pPosition;
		float fAngle = fStart;
		SEFilmStrokeDesc Hair;
		Hair.m_vStart = { vMiddle.x - fAside * std::sin( fAngle ), vMiddle.y + fAside * std::cos( fAngle ) };
		const float fThick = fWidth * m_Random.Range( 0.05f, 0.11f );
		for ( int i = 0; i < iLast; ++i )
		{
			const float fLate = static_cast<float>( i ) / s_iSteps;
			fAngle += fBend;
			vMiddle.x += fStep * std::cos( fAngle );
			vMiddle.y += fStep * std::sin( fAngle );
			Hair.m_vEnd = { vMiddle.x - fAside * std::sin( fAngle ), vMiddle.y + fAside * std::cos( fAngle ) };
			Hair.m_fStartRadius = fThick * ( 1.0f - 0.5f * fLate );
			Hair.m_fEndRadius = fThick * ( 0.95f - 0.5f * fLate );
			Hair.m_fHeight = ( 1.7f - 0.9f * fLate ) * m_fScale;
			Hair.m_fPatchy = 0.25f + 0.6f * fLate;
			m_Film.AddStroke( &Hair );
			Hair.m_vStart = Hair.m_vEnd;
		}
	}
	AddSplat( _pPosition, 0.8f * fWidth );
}

RECT SELiquid::GetArea( const SEDrop* _pDrop )
{
	const float fReach = 1.3f * _pDrop->m_fRadius + 2.0f;
	return { static_cast<int>( _pDrop->m_vPosition.x - fReach ), static_cast<int>( _pDrop->m_vPosition.y - 1.6f * fReach ),
		static_cast<int>( _pDrop->m_vPosition.x + fReach ) + 1, static_cast<int>( _pDrop->m_vPosition.y + fReach ) + 1 };
}

bool SELiquid::UpdateDrop( const SEModeContext* _pContext, SEDrop* _pDrop )
{
	const float fDelta = _pContext->m_fDeltaTime;
	_pDrop->m_fTimer -= fDelta;
	switch ( _pDrop->m_eState )
	{
	case eSEDropState::Swell:
		_pDrop->m_fRadius += ( _pDrop->m_fFullRadius - _pDrop->m_fRadius ) * (std::min)( 1.0f, 1.8f * fDelta );
		_pDrop->m_eState = _pDrop->m_fTimer <= 0.0f ? eSEDropState::Run : eSEDropState::Swell;
		_pDrop->m_fTimer = (std::max)( 0.0f, _pDrop->m_fTimer );
		break;

	case eSEDropState::Run:
		RunDrop( _pContext, _pDrop );
		break;

	case eSEDropState::Hang:
		if ( _pDrop->m_fTimer <= 0.0f )
		{
			_pDrop->m_eState = eSEDropState::Fall;
			_pDrop->m_vVelocity = SEVec2();
			_pDrop->m_fFloor = _pDrop->m_vPosition.y + m_Random.Range( 0.1f, 1.1f ) * ( _pContext->m_fHeight - _pDrop->m_vPosition.y );
		}
		break;

	case eSEDropState::Fall:
		_pDrop->m_vVelocity.y += 1300.0f * _pContext->m_fDpiScale * fDelta;
		_pDrop->m_vPosition.y += _pDrop->m_vVelocity.y * fDelta;
		if ( _pDrop->m_vPosition.y >= _pDrop->m_fFloor && _pDrop->m_vPosition.y < _pContext->m_fHeight )
		{
			const SEVec2 vHit = _pDrop->m_vPosition;
			const float fRadius = _pDrop->m_fRadius;
			const SEPlayAtDesc Sound = { .m_iSound = eSESound_Drip, .m_vPosition = vHit, .m_fVolume = 0.8f, .m_fPitch = m_bWater ? 1.2f : 0.7f };
			PlayAt( _pContext, &Sound );
			if ( m_bWater )
			{
				AddSpot( &vHit, 1.1f * fRadius, 2.4f * m_fScale );
			}
			else
			{
				AddSplat( &vHit, 1.4f * fRadius );
			}
			if ( fRadius > 2.6f * m_fScale )
			{
				AddDrop( &vHit, 0.75f * fRadius, eSEDropState::Swell );
			}
			return false;
		}
		break;
	}

	const RECT Area = GetArea( _pDrop );
	m_Film.Touch( &Area );
	return _pDrop->m_vPosition.y < _pContext->m_fHeight + 3.0f * _pDrop->m_fRadius && _pDrop->m_fRadius > 0.0f;
}

void SELiquid::RunDrop( const SEModeContext* _pContext, SEDrop* _pDrop )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fDelta = _pContext->m_fDeltaTime;
	const float fUsual = ( m_bWater ? 5.0f : 4.5f ) * m_fScale;
	const float fQuick = pSettings->m_iActivity / 100.0f;
	const float fMost = ( m_bWater ? Mix( 50.0f, 620.0f, fQuick ) : Mix( 14.0f, 210.0f, fQuick ) ) * _pContext->m_fDpiScale;
	// it sticks, gives way, and sticks again; heavy ones less so
	const float fHeavy = (std::min)( 2.2f, _pDrop->m_fRadius / fUsual );
	const float fGrip = GetNoise( _pDrop->m_fPhase + 0.9f * m_fTime, _pDrop->m_fPhase );
	const float fWanted = _pDrop->m_fTimer > 0.0f ? 0.0f : fMost * fHeavy * fHeavy * SmoothStep( 0.30f, 0.75f, fGrip + 0.12f * ( fHeavy - 1.0f ) );
	_pDrop->m_vVelocity.y += ( fWanted - _pDrop->m_vVelocity.y ) * (std::min)( 1.0f, 5.0f * fDelta );

	const SEVec2 vOld = _pDrop->m_vPosition;
	float fLean = 0.35f * ( GetNoise( _pDrop->m_fPhase, 0.021f * vOld.y / m_fScale + _pDrop->m_fPhase ) - 0.5f );
	if ( pSettings->m_iMovement == eSELiquidMovement_Meander )
	{
		fLean = 1.5f * ( GetNoise( _pDrop->m_fPhase, 0.028f * vOld.y / m_fScale ) - 0.5f );
	}
	else if ( pSettings->m_iMovement == eSELiquidMovement_Wind )
	{
		fLean += 0.35f + 0.5f * GetNoise( 0.3f * m_fTime, 7.0f );
	}
	if ( pSettings->m_iMouse == eSELiquidMouse_Follow )
	{
		fLean += std::clamp( ( _pContext->m_vCursor.x - vOld.x ) / (std::max)( 120.0f, std::fabs( _pContext->m_vCursor.y - vOld.y ) ), -1.6f, 1.6f );
	}
	// liquid goes where it is wet already
	const int iAhead = static_cast<int>( vOld.y + 1.2f * _pDrop->m_fRadius );
	const float fLeft = m_Film.GetHeight( static_cast<int>( vOld.x - 1.3f * _pDrop->m_fRadius ), iAhead );
	const float fRight = m_Film.GetHeight( static_cast<int>( vOld.x + 1.3f * _pDrop->m_fRadius ), iAhead );
	fLean += std::clamp( 0.5f * ( fRight - fLeft ) / m_fScale, -0.6f, 0.6f );
	_pDrop->m_vVelocity.x += ( fLean * _pDrop->m_vVelocity.y - _pDrop->m_vVelocity.x ) * (std::min)( 1.0f, 8.0f * fDelta );
	_pDrop->m_vPosition.x += _pDrop->m_vVelocity.x * fDelta;
	_pDrop->m_vPosition.y += _pDrop->m_vVelocity.y * fDelta;

	const SEActiveWindow* pWindow = &_pContext->m_ActiveWindow;
	if ( pWindow->m_bValid && pWindow->Contains( &vOld ) && _pDrop->m_vPosition.y >= pWindow->m_Rect.bottom )
	{
		// it gathers at the lower edge until it is too heavy
		_pDrop->m_vPosition.y = static_cast<float>( pWindow->m_Rect.bottom );
		_pDrop->m_eState = eSEDropState::Hang;
		_pDrop->m_fTimer = m_Random.Range( 0.4f, 1.8f );
	}
	else if ( pWindow->m_bValid && !pWindow->Contains( &vOld ) && pWindow->Contains( &_pDrop->m_vPosition ) && vOld.y < pWindow->m_Rect.top )
	{
		// and stops at the upper one, where some of it runs along the edge
		const SEVec2 vEdge = { vOld.x, pWindow->m_Rect.top + 1.0f };
		AddSeam( &vEdge, 0.8f * _pDrop->m_fRadius );
		_pDrop->m_fTimer = m_Random.Range( 0.2f, 0.9f );
	}

	const float fWay = std::hypot( _pDrop->m_vPosition.x - vOld.x, _pDrop->m_vPosition.y - vOld.y );
	if ( fWay < 0.01f )
	{
		return;
	}
	SEFilmStrokeDesc Trail;
	// water wipes its own way clear first, so its trail starts behind that
	const float fBehind = ( m_bWater ? 1.5f : 0.3f ) * _pDrop->m_fRadius;
	Trail.m_vStart = { vOld.x, vOld.y - fBehind };
	Trail.m_vEnd = { _pDrop->m_vPosition.x, _pDrop->m_vPosition.y - fBehind };
	if ( m_bWater )
	{
		// takes in the drops in its way, and leaves small ones behind
		const float fFound = m_Film.GetHeight( static_cast<int>( vOld.x ), iAhead );
		_pDrop->m_fRadius = (std::min)( 11.0f * m_fScale, _pDrop->m_fRadius + 0.10f * fFound );
		SEFilmStrokeDesc Path;
		Path.m_vStart = vOld;
		Path.m_vEnd = _pDrop->m_vPosition;
		Path.m_fStartRadius = 1.05f * _pDrop->m_fRadius;
		Path.m_fEndRadius = Path.m_fStartRadius;
		m_Film.Wipe( &Path );
		if ( pSettings->m_iHabit > 0 && m_Random.Range( 0.0f, 1.0f ) < 0.05f * fWay / m_fScale )
		{
			const SEVec2 vLeft = { vOld.x + m_Random.Range( -0.3f, 0.3f ) * _pDrop->m_fRadius, vOld.y - 1.9f * _pDrop->m_fRadius };
			AddSpot( &vLeft, m_Random.Range( 0.15f, 0.42f ) * _pDrop->m_fRadius, 2.0f * m_fScale );
		}
		Trail.m_fHeight = 0.55f * m_fScale;
	}
	else
	{
		Trail.m_fHeight = 0.30f * _pDrop->m_fRadius;
	}
	if ( pSettings->m_iHabit > 0 )
	{
		const float fWide = 0.45f + 0.25f * GetNoise( _pDrop->m_fPhase + 9.0f, 0.05f * vOld.y / m_fScale );
		Trail.m_fStartRadius = fWide * _pDrop->m_fRadius;
		Trail.m_fEndRadius = Trail.m_fStartRadius;
		m_Film.AddStroke( &Trail );
	}

	_pDrop->m_fRadius -= _pDrop->m_fLoss * fWay;
	if ( _pDrop->m_fRadius < 0.42f * fUsual )
	{
		// nothing left to run
		AddSpot( &_pDrop->m_vPosition, _pDrop->m_fRadius, 0.6f * _pDrop->m_fRadius );
		_pDrop->m_fRadius = 0.0f;
	}
}

void SELiquid::MergeDrops()
{
	for ( size_t i = 0; i < m_Drops.size(); ++i )
	{
		for ( size_t iOther = i + 1; iOther < m_Drops.size(); ++iOther )
		{
			SEDrop* pDrop = &m_Drops[ i ];
			SEDrop* pOther = &m_Drops[ iOther ];
			const float fX = pDrop->m_vPosition.x - pOther->m_vPosition.x;
			const float fY = pDrop->m_vPosition.y - pOther->m_vPosition.y;
			const float fTouch = 0.75f * ( pDrop->m_fRadius + pOther->m_fRadius );
			const bool bBothRun = pDrop->m_eState == eSEDropState::Run && pOther->m_eState == eSEDropState::Run;
			if ( bBothRun && pDrop->m_fRadius > 0.0f && pOther->m_fRadius > 0.0f && fX * fX + fY * fY < fTouch * fTouch )
			{
				const float fA = pDrop->m_fRadius;
				const float fB = pOther->m_fRadius;
				pDrop->m_fRadius = (std::min)( 11.0f * m_fScale, std::cbrt( fA * fA * fA + fB * fB * fB ) );
				pDrop->m_vPosition.y = (std::max)( pDrop->m_vPosition.y, pOther->m_vPosition.y );
				pOther->m_fRadius = 0.0f;
			}
		}
	}
}

void SELiquid::Age( const SEModeContext* _pContext )
{
	const float fStay = _pContext->m_pSettings->m_iHabit / 100.0f;
	const float fRefresh = m_bWater ? s_fWaterRefresh : s_fBloodRefresh;
	SEFilmAgeDesc Aging;
	Aging.m_fTime = fRefresh;
	Aging.m_fDryTime = m_bWater ? 100000.0f : Mix( 2.0f, 160.0f, fStay * fStay );
	Aging.m_fEvaporation = m_bWater ? m_fScale * Mix( 0.5f, 0.003f, std::pow( fStay, 0.35f ) ) : 0.0f;
	Aging.m_fFlaking = m_fScale * Mix( 1.5f, 0.012f, std::sqrt( fStay ) );

	// a few tiles in each frame, all of them within the refresh time
	m_fTilesOwed += m_Film.GetTileCount() * (std::min)( 1.0f, _pContext->m_fDeltaTime / fRefresh );
	while ( m_fTilesOwed >= 1.0f )
	{
		m_fTilesOwed -= 1.0f;
		m_iNextTile = ( m_iNextTile + 1 ) % m_Film.GetTileCount();
		if ( m_Film.IsWet( m_iNextTile ) )
		{
			m_Film.AgeTile( m_iNextTile, &Aging );
		}
	}
}

void SELiquid::Paint( const SEModeContext* _pContext )
{
	for ( int i = 0; i < m_Film.GetTileCount(); ++i )
	{
		if ( !IsRectEmpty( m_Film.GetChanged( i ) ) )
		{
			PaintTile( _pContext, i );
		}
	}
	m_Film.ForgetChanges();
}

void SELiquid::PaintTile( const SEModeContext* _pContext, int _iTile )
{
	static constexpr int s_iSide = s_iTile + 2;
	const int iTileX = _iTile % m_Film.GetTilesX();
	const int iTileY = _iTile / m_Film.GetTilesX();
	// only what changed, with a border of one pixel for the slopes
	const RECT Area = *m_Film.GetChanged( _iTile );
	const int iLeft = Area.left - 1;
	const int iTop = Area.top - 1;
	const int iColumns = Area.right - Area.left + 2;
	const int iRows = Area.bottom - Area.top + 2;
	float fHeights[ s_iSide * s_iSide ] = {};
	bool bAnything = m_Film.IsWet( _iTile );
	for ( int iY = 0; iY < iRows; ++iY )
	{
		for ( int iX = 0; iX < iColumns; ++iX )
		{
			fHeights[ iY * s_iSide + iX ] = m_Film.GetHeight( iLeft + iX, iTop + iY );
		}
	}
	bool bDrops[ s_iSide * s_iSide ] = {};
	for ( const SEDrop& Drop : m_Drops )
	{
		// round below and drawn out above, the more the faster it goes
		const float fLong = 1.25f + (std::min)( 0.9f, 0.0016f * Drop.m_vVelocity.y / _pContext->m_fDpiScale );
		const float fInvRadius = 1.0f / Drop.m_fRadius;
		const int iFirstX = (std::max)( 0, static_cast<int>( Drop.m_vPosition.x - Drop.m_fRadius ) - iLeft );
		const int iLastX = (std::min)( iColumns - 1, static_cast<int>( Drop.m_vPosition.x + Drop.m_fRadius ) + 1 - iLeft );
		const int iFirstY = (std::max)( 0, static_cast<int>( Drop.m_vPosition.y - fLong * Drop.m_fRadius ) - iTop );
		const int iLastY = (std::min)( iRows - 1, static_cast<int>( Drop.m_vPosition.y + Drop.m_fRadius ) + 1 - iTop );
		for ( int iY = iFirstY; iY <= iLastY; ++iY )
		{
			float fY = ( iTop + iY + 0.5f - Drop.m_vPosition.y ) * fInvRadius;
			const float fNarrow = fY < 0.0f ? 1.0f + 0.25f * fY / fLong : 1.0f;
			fY = fY < 0.0f ? fY / fLong : fY;
			for ( int iX = iFirstX; iX <= iLastX; ++iX )
			{
				const float fX = ( iLeft + iX + 0.5f - Drop.m_vPosition.x ) * fInvRadius / fNarrow;
				const float fEdge = fX * fX + fY * fY;
				if ( fEdge < 1.0f )
				{
					const float fDome = 0.85f * Drop.m_fRadius * std::sqrt( 1.0f - fEdge );
					float* pHeight = &fHeights[ iY * s_iSide + iX ];
					*pHeight = std::sqrt( *pHeight * *pHeight + fDome * fDome );
					bDrops[ iY * s_iSide + iX ] = true;
					bAnything = true;
				}
			}
		}
	}

	uint32* pPixels = m_Layer.ChangeTile( iTileX, iTileY );
	for ( int iY = Area.top; iY < Area.bottom; ++iY )
	{
		uint32* pRow = pPixels + static_cast<size_t>( iY ) * m_Layer.GetWidth();
		if ( !bAnything )
		{
			std::fill( pRow + Area.left, pRow + Area.right, 0u );
			continue;
		}
		for ( int iX = Area.left; iX < Area.right; ++iX )
		{
			const int iCell = ( iY - iTop ) * s_iSide + iX - iLeft;
			SEFilmPoint Point;
			Point.m_fHeight = fHeights[ iCell ];
			if ( Point.m_fHeight < 0.05f )
			{
				pRow[ iX ] = 0u;
				continue;
			}
			const float fSlopeX = 0.5f * ( fHeights[ iCell + 1 ] - fHeights[ iCell - 1 ] );
			const float fSlopeY = 0.5f * ( fHeights[ iCell + s_iSide ] - fHeights[ iCell - s_iSide ] );
			const float fInvLength = 1.0f / std::sqrt( fSlopeX * fSlopeX + fSlopeY * fSlopeY + 1.0f );
			Point.m_iX = iX;
			Point.m_iY = iY;
			Point.m_vNormal = { -fSlopeX * fInvLength, -fSlopeY * fInvLength, fInvLength };
			Point.m_fFreshness = bDrops[ iCell ] ? 1.0f : m_Film.GetFreshness( iX, iY );
			const SEColor Color = m_bWater ? GetWaterColor( _pContext, &Point ) : GetBloodColor( _pContext, &Point );
			const float fAlpha = 255.0f * Color.a;
			pRow[ iX ] = static_cast<uint32>( Color.b * fAlpha ) | static_cast<uint32>( Color.g * fAlpha ) << 8
				| static_cast<uint32>( Color.r * fAlpha ) << 16 | static_cast<uint32>( fAlpha ) << 24;
		}
	}
}

SEColor SELiquid::GetBaseColor( const SEModeContext* _pContext, int _iX, int _iY ) const
{
	switch ( _pContext->m_pSettings->m_iColors )
	{
	case eSELiquidColors_Dark:
		return m_bWater ? SEColor{ 0.50f, 0.42f, 0.28f, 1.0f } : SEColor{ 0.30f, 0.012f, 0.015f, 1.0f };
	case eSELiquidColors_Odd:
		return m_bWater ? SEColor{ 0.35f, 0.62f, 0.90f, 1.0f } : SEColor{ 0.28f, 0.72f, 0.08f, 1.0f };
	case eSELiquidColors_Rainbow:
		return GetHueColor( ( _iX + 0.4f * _iY ) / _pContext->m_fHeight + 0.02f * m_fTime );
	case eSELiquidColors_Custom:
		return GetCustomColor( _pContext->m_pSettings );
	default:
		return m_bWater ? SEColor{ 1.0f, 1.0f, 1.0f, 1.0f } : SEColor{ 0.52f, 0.006f, 0.010f, 1.0f };
	}
}

SEColor SELiquid::GetBloodColor( const SEModeContext* _pContext, const SEFilmPoint* _pPoint ) const
{
	const SEColor Base = GetBaseColor( _pContext, _pPoint->m_iX, _pPoint->m_iY );
	const float fThick = SmoothStep( 0.2f, 4.2f, _pPoint->m_fHeight / m_fScale );
	const float fFresh = _pPoint->m_fFreshness;
	// thick blood is almost black, dry blood is brown
	const float fDeep = 1.0f - 0.70f * fThick;
	const SEColor Wet = { Base.r * fDeep, Base.g * fDeep, Base.b * fDeep, 1.0f };
	const SEColor Dry = { 0.36f * Base.r + 0.03f, 0.36f * Base.g + 0.022f, 0.36f * Base.b + 0.012f, 1.0f };
	const SEColor Skin = MixColors( &Dry, &Wet, SmoothStep( 0.0f, 0.7f, fFresh ) );
	SEColor Lit = SEShading::Light( &Skin, &_pPoint->m_vNormal, 0.05f + 0.85f * fFresh );
	const float fCover = SmoothStep( 0.05f, 0.75f, _pPoint->m_fHeight );
	Lit.a = fCover * ( 0.80f + 0.18f * fThick );
	return Lit;
}

SEColor SELiquid::GetWaterColor( const SEModeContext* _pContext, const SEFilmPoint* _pPoint ) const
{
	// each drop is a lens that shows what is behind it upside down
	const float fBend = ( 5.0f + 5.0f * _pPoint->m_fHeight / m_fScale ) * m_fScale;
	const int iX = _pPoint->m_iX - static_cast<int>( std::lround( _pPoint->m_vNormal.x * -fBend ) );
	const int iY = _pPoint->m_iY - static_cast<int>( std::lround( _pPoint->m_vNormal.y * -fBend ) );
	const SEVec3 vNormal = _pPoint->m_vNormal;
	const SEColor Base = GetBaseColor( _pContext, _pPoint->m_iX, _pPoint->m_iY );
	const float fTint = _pContext->m_pSettings->m_iColors == eSELiquidColors_Fresh ? 0.0f : 0.25f + 0.5f * SmoothStep( 0.0f, 3.0f, _pPoint->m_fHeight / m_fScale );
	// the sky is above, so a drop is dark at the top and bright at the bottom, with a glint of the lamp
	const float fSky = 0.30f * vNormal.y + 0.10f * vNormal.x;
	const float fRim = ( 1.0f - vNormal.z ) * ( 1.0f - vNormal.z );
	float fGlint = (std::max)( 0.0f, vNormal.x * SEShading::s_fHalfX + vNormal.y * SEShading::s_fHalfY + vNormal.z * SEShading::s_fHalfZ );
	fGlint *= fGlint;
	fGlint *= fGlint;
	fGlint *= fGlint;
	fGlint *= fGlint;
	fGlint *= fGlint;
	fGlint *= fGlint;
	const float fThick = SmoothStep( 0.4f, 1.8f, _pPoint->m_fHeight / m_fScale );
	const float fAdd = 0.80f * fGlint * fThick + 0.42f * (std::max)( 0.0f, fSky ) + 0.22f * fRim;
	const float fShade = 1.0f + 1.1f * fSky - 0.80f * fRim;
	const float fCover = SmoothStep( 0.05f, 0.7f, _pPoint->m_fHeight );
	SEColor Water;

	// a desktop that is captured with the drops on it would show them in each other
	const bool bLens = _pContext->m_pCapture != nullptr && _pContext->m_pCapture->IsReady() && !_pContext->m_pAllSettings->m_bShowInScreenshots;
	if ( !bLens )
	{
		const float fLight = fAdd + 0.8f * (std::max)( 0.0f, fShade - 1.0f );
		const float fDark = (std::max)( 0.0f, 1.0f - fShade );
		const float fTotal = std::clamp( fLight + fDark + fTint, 0.004f, 1.0f );
		Water.r = std::clamp( ( fLight + fTint * Base.r ) / fTotal, 0.0f, 1.0f );
		Water.g = std::clamp( ( fLight + fTint * Base.g ) / fTotal, 0.0f, 1.0f );
		Water.b = std::clamp( ( fLight + fTint * Base.b ) / fTotal, 0.0f, 1.0f );
		Water.a = fCover * fTotal;
		return Water;
	}
	const uint32 uiBehind = _pContext->m_pCapture->GetPixel( iX, iY );
	const SEColor Behind = { ( ( uiBehind >> 16 ) & 0xFF ) / 255.0f, ( ( uiBehind >> 8 ) & 0xFF ) / 255.0f, ( uiBehind & 0xFF ) / 255.0f, 1.0f };
	Water.r = std::clamp( Mix( Behind.r, Behind.r * Base.r + 0.25f * Base.r, fTint ) * fShade + fAdd, 0.0f, 1.0f );
	Water.g = std::clamp( Mix( Behind.g, Behind.g * Base.g + 0.25f * Base.g, fTint ) * fShade + fAdd, 0.0f, 1.0f );
	Water.b = std::clamp( Mix( Behind.b, Behind.b * Base.b + 0.25f * Base.b, fTint ) * fShade + fAdd, 0.0f, 1.0f );
	Water.a = fCover;
	return Water;
}

void SELiquid::Splash( const SEHit* _pFrom )
{
	AddSplat( &_pFrom->m_vPosition, _pFrom->m_fRadius );
}

bool SELiquid::IsDry() const
{
	for ( int i = 0; i < m_Film.GetTileCount(); ++i )
	{
		if ( m_Film.IsWet( i ) )
		{
			return false;
		}
	}
	return m_Drops.empty();
}
