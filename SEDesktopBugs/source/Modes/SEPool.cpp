// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SEPool.h>

using namespace SECreatureTools;

namespace SEPoolTuning
{
	/// everything is at 96 DPI
	static constexpr float s_fToyScale = 1.25f;
	static constexpr float s_fMouseRadius = 15.0f;
	/// for each pixel that the mouse moves
	static constexpr float s_fMousePush = 11.0f;
	static constexpr float s_fClickPush = 1000.0f;
	/// how hard a slope pulls on what floats
	static constexpr float s_fGravity = 900.0f;
	static constexpr float s_fDrag = 0.75f;
	/// how stiff the water holds a toy up and straight, and how soon it stops wobbling
	static constexpr float s_fFloat = 90.0f;
	static constexpr float s_fFloatLoss = 3.2f;
	static constexpr float s_fRight = 62.0f;
	static constexpr float s_fRightLoss = 2.4f;
	static constexpr float s_fMostLean = 0.75f;
	/// toys are seen a little from below the screen, or only the tops of them would show
	static constexpr float s_fSlant = 0.50f;
	static constexpr int s_iToys[] = { eSEToy_Duck, eSEToy_Ball, eSEToy_Ring, eSEToy_Duck, eSEToy_Buoy };
}

using namespace SEPoolTuning;

void SEPool::Initialize( uint32 _uiSeed )
{
	m_Random.Seed( _uiSeed );
}

bool SEPool::Update( const SEUpdatePoolDesc* _pDesc )
{
	if ( !m_Water.IsFor( _pDesc->m_iWidth, _pDesc->m_iHeight ) || m_fDpiScale != _pDesc->m_fDpiScale )
	{
		m_fDpiScale = _pDesc->m_fDpiScale;
		m_Water.Initialize( _pDesc->m_iWidth, _pDesc->m_iHeight, m_fDpiScale );
		m_Toys.clear();
		m_bStirred = false;
	}
	if ( !_pDesc->m_bToys )
	{
		m_Toys.clear();
	}
	else if ( m_Toys.empty() )
	{
		AddToys( _pDesc );
	}

	const bool bHeard = StirWithMouse( _pDesc );
	StirWithWindow( _pDesc );
	m_Water.Update( _pDesc->m_fDeltaTime );
	for ( SEToy& Toy : m_Toys )
	{
		MoveToy( _pDesc, &Toy );
	}
	KeepApart( _pDesc );
	m_Poses.clear();
	for ( const SEToy& Toy : m_Toys )
	{
		m_Poses.push_back( GetPose( &Toy ) );
	}
	return bHeard;
}

void SEPool::AddToys( const SEUpdatePoolDesc* _pDesc )
{
	const int iCount = static_cast<int>( std::size( s_iToys ) );
	for ( int i = 0; i < iCount; ++i )
	{
		SEToy Toy;
		Toy.m_iKind = s_iToys[ i ];
		Toy.m_fRadius = SEToyShapes::GetRadius( Toy.m_iKind ) * s_fToyScale * m_fDpiScale;
		Toy.m_vPosition = { _pDesc->m_iWidth * ( i + m_Random.Range( 0.25f, 0.75f ) ) / iCount, _pDesc->m_iHeight * m_Random.Range( 0.2f, 0.8f ) };
		Toy.m_fHeading = m_Random.Range( -s_fPi, s_fPi );
		// they are dropped in
		Toy.m_fHeight = m_Random.Range( 10.0f, 40.0f );
		m_Toys.push_back( Toy );
		const SESplashDesc Splash = { Toy.m_vPosition, 0.8f * Toy.m_fRadius, 260.0f };
		m_Water.Splash( &Splash );
	}
}

bool SEPool::StirWithMouse( const SEUpdatePoolDesc* _pDesc )
{
	const SEVec2 vCursor = _pDesc->m_vCursor;
	const bool bInside = vCursor.x >= 0.0f && vCursor.y >= 0.0f && vCursor.x < _pDesc->m_iWidth && vCursor.y < _pDesc->m_iHeight;
	const SEVec2 vWay = { vCursor.x - m_vCursor.x, vCursor.y - m_vCursor.y };
	const float fWay = std::hypot( vWay.x, vWay.y );
	m_vCursorSpeed = SEVec2();
	if ( bInside && m_bStirred && fWay > 0.0f )
	{
		const float fInvTime = 1.0f / (std::max)( 0.001f, _pDesc->m_fDeltaTime );
		m_vCursorSpeed = { vWay.x * fInvTime, vWay.y * fInvTime };
		// a finger drawn through the water; a jump across the screen is no more than a quick one
		const float fRadius = s_fMouseRadius * m_fDpiScale;
		const int iSteps = std::clamp( static_cast<int>( std::ceil( fWay / ( 0.6f * fRadius ) ) ), 1, 60 );
		const float fPush = s_fMousePush * (std::min)( fWay / ( iSteps * m_fDpiScale ), 14.0f );
		for ( int i = 1; i <= iSteps; ++i )
		{
			const float fAt = static_cast<float>( i ) / iSteps;
			const SESplashDesc Splash = { { m_vCursor.x + vWay.x * fAt, m_vCursor.y + vWay.y * fAt }, fRadius, fPush };
			m_Water.Splash( &Splash );
		}
	}
	m_vCursor = vCursor;
	m_bStirred = bInside;

	const bool bPressed = bInside && _pDesc->m_bButtonDown && !m_bWasDown;
	m_bWasDown = _pDesc->m_bButtonDown;
	if ( bPressed )
	{
		const SESplashDesc Splash = { vCursor, 20.0f * m_fDpiScale, s_fClickPush };
		m_Water.Splash( &Splash );
		for ( SEToy& Toy : m_Toys )
		{
			// pushed under, and it leans to where it was touched
			const SEVec2 vOff = { vCursor.x - Toy.m_vPosition.x, vCursor.y - Toy.m_vPosition.y };
			if ( std::hypot( vOff.x, vOff.y ) < 1.2f * Toy.m_fRadius )
			{
				Toy.m_fRise -= 170.0f;
				Toy.m_vLeanSpeed.x += 5.0f * vOff.x / Toy.m_fRadius;
				Toy.m_vLeanSpeed.y += 5.0f * vOff.y / Toy.m_fRadius;
			}
		}
	}
	return bPressed;
}

void SEPool::StirWithWindow( const SEUpdatePoolDesc* _pDesc )
{
	const SEActiveWindow Old = m_Window;
	m_Window = _pDesc->m_ActiveWindow;
	if ( !m_Window.m_bValid || !Old.m_bValid || Old.m_uiId != m_Window.m_uiId )
	{
		return;
	}
	const RECT* pRect = &m_Window.m_Rect;
	// what each side moved outwards
	const float fSides[ 4 ] = { static_cast<float>( Old.m_Rect.left - pRect->left ), static_cast<float>( Old.m_Rect.top - pRect->top ),
		static_cast<float>( pRect->right - Old.m_Rect.right ), static_cast<float>( pRect->bottom - Old.m_Rect.bottom ) };
	const float fApart = 26.0f * m_fDpiScale;
	for ( int iSide = 0; iSide < 4; ++iSide )
	{
		if ( fSides[ iSide ] == 0.0f )
		{
			continue;
		}
		const bool bUpright = iSide % 2 == 0;
		const float fLength = static_cast<float>( bUpright ? pRect->bottom - pRect->top : pRect->right - pRect->left );
		const float fAcross = static_cast<float>( iSide == 0 ? pRect->left : iSide == 1 ? pRect->top : iSide == 2 ? pRect->right : pRect->bottom );
		const int iCount = std::clamp( static_cast<int>( fLength / fApart ), 1, 300 );
		// up in front of it and down behind it
		const float fPush = -7.0f * std::clamp( fSides[ iSide ] / m_fDpiScale, -14.0f, 14.0f );
		for ( int i = 0; i < iCount; ++i )
		{
			const float fAlong = ( bUpright ? pRect->top : pRect->left ) + ( i + 0.5f ) * fLength / iCount;
			const SESplashDesc Splash = { bUpright ? SEVec2{ fAcross, fAlong } : SEVec2{ fAlong, fAcross }, 18.0f * m_fDpiScale, fPush };
			m_Water.Splash( &Splash );
		}
	}
}

void SEPool::MoveToy( const SEUpdatePoolDesc* _pDesc, SEToy* _pToy )
{
	const float fDelta = _pDesc->m_fDeltaTime;
	const float fTime = m_Water.GetTime() + 7.3f * _pToy->m_fRadius;
	const SEVec2 vSlope = m_Water.GetSlope( &_pToy->m_vPosition );

	// downhill, and a slow current that keeps them from lying still
	_pToy->m_vVelocity.x += ( -s_fGravity * vSlope.x + 5.0f * std::sin( 0.21f * fTime ) ) * m_fDpiScale * fDelta;
	_pToy->m_vVelocity.y += ( -s_fGravity * vSlope.y + 4.0f * std::cos( 0.17f * fTime ) ) * m_fDpiScale * fDelta;

	// the pointer shoves them
	const SEVec2 vOff = { _pToy->m_vPosition.x - m_vCursor.x, _pToy->m_vPosition.y - m_vCursor.y };
	const float fOff = std::hypot( vOff.x, vOff.y );
	const float fTouch = _pToy->m_fRadius + 4.0f * m_fDpiScale;
	const float fMouse = std::hypot( m_vCursorSpeed.x, m_vCursorSpeed.y );
	if ( m_bStirred && fOff < fTouch && fMouse > 0.0f )
	{
		const float fInvOff = 1.0f / (std::max)( 1.0f, fOff );
		const float fHard = (std::min)( 1.0f, 12.0f * fDelta ) * ( 1.0f - 0.5f * fOff / fTouch );
		const float fSpeed = (std::min)( fMouse, 1400.0f * m_fDpiScale );
		const SEVec2 vWanted = { 0.65f * fSpeed * m_vCursorSpeed.x / fMouse + 0.35f * fSpeed * vOff.x * fInvOff, 0.65f * fSpeed * m_vCursorSpeed.y / fMouse + 0.35f * fSpeed * vOff.y * fInvOff };
		const SEVec2 vKick = { ( vWanted.x - _pToy->m_vVelocity.x ) * fHard, ( vWanted.y - _pToy->m_vVelocity.y ) * fHard };
		_pToy->m_vVelocity.x += vKick.x;
		_pToy->m_vVelocity.y += vKick.y;
		// the bottom goes first and the top is left behind
		_pToy->m_vLeanSpeed.x -= 0.012f * vKick.x / m_fDpiScale;
		_pToy->m_vLeanSpeed.y -= 0.012f * vKick.y / m_fDpiScale;
		_pToy->m_fSpin += 0.006f * ( vOff.x * vKick.y - vOff.y * vKick.x ) * fInvOff / m_fDpiScale;
	}

	const float fKeep = std::exp( -s_fDrag * fDelta );
	_pToy->m_vVelocity.x *= fKeep;
	_pToy->m_vVelocity.y *= fKeep;
	_pToy->m_vPosition.x += _pToy->m_vVelocity.x * fDelta;
	_pToy->m_vPosition.y += _pToy->m_vVelocity.y * fDelta;

	const float fBefore = _pToy->m_fRise;
	_pToy->m_fRise += ( s_fFloat * ( m_Water.GetHeight( &_pToy->m_vPosition ) - _pToy->m_fHeight ) - s_fFloatLoss * _pToy->m_fRise ) * fDelta;
	_pToy->m_fHeight = std::clamp( _pToy->m_fHeight + _pToy->m_fRise * fDelta, -26.0f, 45.0f );

	// it stands square on the water, and swings past it
	const SEVec2 vWanted = { -1.7f * vSlope.x + 0.045f * std::sin( 1.13f * fTime ), -1.7f * vSlope.y + 0.045f * std::cos( 0.91f * fTime ) };
	_pToy->m_vLeanSpeed.x += ( s_fRight * ( vWanted.x - _pToy->m_vLean.x ) - s_fRightLoss * _pToy->m_vLeanSpeed.x ) * fDelta;
	_pToy->m_vLeanSpeed.y += ( s_fRight * ( vWanted.y - _pToy->m_vLean.y ) - s_fRightLoss * _pToy->m_vLeanSpeed.y ) * fDelta;
	_pToy->m_vLean.x = std::clamp( _pToy->m_vLean.x + _pToy->m_vLeanSpeed.x * fDelta, -s_fMostLean, s_fMostLean );
	_pToy->m_vLean.y = std::clamp( _pToy->m_vLean.y + _pToy->m_vLeanSpeed.y * fDelta, -s_fMostLean, s_fMostLean );
	_pToy->m_fSpin = std::clamp( _pToy->m_fSpin, -7.0f, 7.0f ) * std::exp( -0.8f * fDelta );
	_pToy->m_fHeading = WrapAngle( _pToy->m_fHeading + ( _pToy->m_fSpin + 0.05f * std::sin( 0.3f * fTime ) ) * fDelta );

	// what moves makes waves of its own: a wake, and rings when it bobs hard
	const float fSpeed = std::hypot( _pToy->m_vVelocity.x, _pToy->m_vVelocity.y ) / m_fDpiScale;
	const float fJolt = std::fabs( _pToy->m_fRise - fBefore );
	const float fPush = 0.030f * (std::max)( 0.0f, fSpeed - 25.0f ) * 60.0f * fDelta + 0.9f * (std::max)( 0.0f, fJolt - 6.0f );
	if ( fPush > 0.05f )
	{
		const SESplashDesc Splash = { _pToy->m_vPosition, 0.75f * _pToy->m_fRadius, (std::min)( fPush, 60.0f ) };
		m_Water.Splash( &Splash );
	}
}

void SEPool::KeepApart( const SEUpdatePoolDesc* _pDesc )
{
	for ( size_t i = 0; i < m_Toys.size(); ++i )
	{
		SEToy* pA = &m_Toys[ i ];
		for ( size_t j = i + 1; j < m_Toys.size(); ++j )
		{
			SEToy* pB = &m_Toys[ j ];
			const SEVec2 vWay = { pB->m_vPosition.x - pA->m_vPosition.x, pB->m_vPosition.y - pA->m_vPosition.y };
			const float fWay = (std::max)( 0.01f, std::hypot( vWay.x, vWay.y ) );
			const float fInside = pA->m_fRadius + pB->m_fRadius - fWay;
			if ( fInside <= 0.0f )
			{
				continue;
			}
			const SEVec2 vOut = { vWay.x / fWay, vWay.y / fWay };
			pA->m_vPosition = { pA->m_vPosition.x - 0.5f * fInside * vOut.x, pA->m_vPosition.y - 0.5f * fInside * vOut.y };
			pB->m_vPosition = { pB->m_vPosition.x + 0.5f * fInside * vOut.x, pB->m_vPosition.y + 0.5f * fInside * vOut.y };
			const float fMeet = ( pA->m_vVelocity.x - pB->m_vVelocity.x ) * vOut.x + ( pA->m_vVelocity.y - pB->m_vVelocity.y ) * vOut.y;
			if ( fMeet > 0.0f )
			{
				const float fKick = 0.85f * fMeet;
				const float fLean = 0.010f * fKick / m_fDpiScale;
				pA->m_vVelocity = { pA->m_vVelocity.x - fKick * vOut.x, pA->m_vVelocity.y - fKick * vOut.y };
				pB->m_vVelocity = { pB->m_vVelocity.x + fKick * vOut.x, pB->m_vVelocity.y + fKick * vOut.y };
				pA->m_vLeanSpeed = { pA->m_vLeanSpeed.x + fLean * vOut.x, pA->m_vLeanSpeed.y + fLean * vOut.y };
				pB->m_vLeanSpeed = { pB->m_vLeanSpeed.x - fLean * vOut.x, pB->m_vLeanSpeed.y - fLean * vOut.y };
			}
		}
	}
	for ( SEToy& Toy : m_Toys )
	{
		const SEVec2 vMost = { _pDesc->m_iWidth - Toy.m_fRadius, _pDesc->m_iHeight - Toy.m_fRadius };
		if ( Toy.m_vPosition.x < Toy.m_fRadius || Toy.m_vPosition.x > vMost.x )
		{
			Toy.m_vVelocity.x = std::copysign( 0.7f * Toy.m_vVelocity.x, vMost.x * 0.5f - Toy.m_vPosition.x );
			Toy.m_vPosition.x = std::clamp( Toy.m_vPosition.x, Toy.m_fRadius, (std::max)( Toy.m_fRadius, vMost.x ) );
		}
		if ( Toy.m_vPosition.y < Toy.m_fRadius || Toy.m_vPosition.y > vMost.y )
		{
			Toy.m_vVelocity.y = std::copysign( 0.7f * Toy.m_vVelocity.y, vMost.y * 0.5f - Toy.m_vPosition.y );
			Toy.m_vPosition.y = std::clamp( Toy.m_vPosition.y, Toy.m_fRadius, (std::max)( Toy.m_fRadius, vMost.y ) );
		}
	}
}

SEToyPose SEPool::GetPose( const SEToy* _pToy ) const
{
	const float fInvUp = 1.0f / std::sqrt( 1.0f + _pToy->m_vLean.x * _pToy->m_vLean.x + _pToy->m_vLean.y * _pToy->m_vLean.y );
	const SEVec3 vUp = { _pToy->m_vLean.x * fInvUp, _pToy->m_vLean.y * fInvUp, fInvUp };
	const SEVec2 vHeading = { std::cos( _pToy->m_fHeading ), std::sin( _pToy->m_fHeading ) };
	const float fAlong = vHeading.x * vUp.x + vHeading.y * vUp.y;
	SEVec3 vFront = { vHeading.x - vUp.x * fAlong, vHeading.y - vUp.y * fAlong, -vUp.z * fAlong };
	const float fInvFront = 1.0f / std::sqrt( vFront.x * vFront.x + vFront.y * vFront.y + vFront.z * vFront.z );
	vFront = { vFront.x * fInvFront, vFront.y * fInvFront, vFront.z * fInvFront };
	const SEVec3 vSide = { vUp.y * vFront.z - vUp.z * vFront.y, vUp.z * vFront.x - vUp.x * vFront.z, vUp.x * vFront.y - vUp.y * vFront.x };

	// what is above the water is shifted up the screen, which shows the side and leaves the waterline where it is
	const float fUp = _pToy->m_fHeight * m_fDpiScale;
	SEToyPose Pose;
	Pose.m_iToy = _pToy->m_iKind;
	Pose.m_Pose.m_fScale = s_fToyScale * m_fDpiScale;
	Pose.m_Pose.m_vPosition = { _pToy->m_vPosition.x, _pToy->m_vPosition.y - s_fSlant * fUp, fUp };
	Pose.m_Pose.m_vX = { vFront.x, vFront.y - s_fSlant * vFront.z, vFront.z };
	Pose.m_Pose.m_vY = { vSide.x, vSide.y - s_fSlant * vSide.z, vSide.z };
	Pose.m_Pose.m_vZ = { vUp.x, vUp.y - s_fSlant * vUp.z, vUp.z };
	return Pose;
}
