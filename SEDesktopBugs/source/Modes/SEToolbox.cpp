// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SEToolbox.h>
#include <Sound/SESounds.h>

using namespace SECreatureTools;

namespace SEToolboxTuning
{
	/// how far away the user's eye is, for each pixel from the middle of the screen to a corner. The less, the more a tool leans at the sides.
	static constexpr float s_fEyeDistance = 2.6f;
	/// the way the handles point on the screen
	static constexpr float s_fHammerAngle = 0.69f;
	static constexpr float s_fDrillAngle = 1.27f;
	/// radians that the hammer is lifted off the screen
	static constexpr float s_fLift = 0.80f;
	static constexpr float s_fFallTime = 0.075f;
	static constexpr float s_fRestTime = 0.05f;
	static constexpr float s_fSwingTime = 0.30f;
	static constexpr float s_fHammerRadius = 15.0f;
	static constexpr float s_fDrillRadius = 5.5f;
	/// units that the bit is off the glass, and then in it
	static constexpr float s_fDrillHover = 12.0f;
	static constexpr float s_fDrillDepth = 9.0f;
	static constexpr float s_fRacketAngle = 0.80f;
	static constexpr float s_fRacketLift = 0.50f;
	static constexpr float s_fSwatTime = 0.16f;
	/// seconds that the lightning around a dead bug lasts, and then its smoke
	static constexpr float s_fZapTime = 0.30f;
	static constexpr float s_fSmokeTime = 1.3f;
	static constexpr SEColor s_Glow = { 0.35f, 0.65f, 1.0f, 1.0f };
	/// dead bugs fade a little at a time after this many seconds
	static constexpr float s_fRemainsTime = 25.0f;
	static constexpr float s_fFadeStepTime = 1.5f;
}

using namespace SEToolboxTuning;

void SEToolbox::Initialize( uint32 _uiSeed )
{
	m_Random.Seed( _uiSeed );
	// they do nothing by themselves, only what the tool does
	m_CrackSettings = { .m_iCount = 0, .m_iActivity = 92, .m_iHabit = 62, .m_iMouse = eSECrackMouse_Ignore };
	m_GutsSettings = { .m_iCount = 0, .m_iActivity = 30, .m_iHabit = 45, .m_iColors = eSELiquidColors_Custom, .m_iCustomColor = 0xA8A03A, .m_iMouse = eSELiquidMouse_Ignore };
}

void SEToolbox::Take( const SEModeContext* _pContext, int _iTool )
{
	if ( m_iTool == _iTool )
	{
		return;
	}
	m_iTool = _iTool;
	m_fSwing = -1.0f;
	m_bAgain = false;
	m_bDrilling = false;
	m_fSpin = 0.0f;
	m_fRaise = 1.0f;
	m_fPush = 0.0f;
	m_bCharged = false;
	m_fSwat = 0.0f;
	if ( _iTool != eSETool_None )
	{
		SEToolShapes::Build( _iTool, &m_Solid );
		m_pPainter = std::make_unique<SESolidPainter>();
	}
	m_Hunt.m_bArmed = _iTool != eSETool_None;
	m_Hunt.m_Hits.clear();
	if ( m_Hunt.m_bArmed )
	{
		const SEPlayAtDesc Sound = { .m_iSound = eSESound_Swing, .m_vPosition = _pContext->m_vCursor, .m_fPitch = 0.7f };
		PlayAt( _pContext, &Sound );
	}
}

void SEToolbox::Update( const SEModeContext* _pContext, const SEMouseInput* _pInput )
{
	m_Hunt.m_Hits.clear();
	m_Hunt.m_Kills.clear();
	m_fTime += _pContext->m_fDeltaTime;
	m_vLastPosition = m_vPosition;
	m_vPosition = _pInput->m_vPosition;
	UpdateZaps( _pContext->m_fDeltaTime );
	if ( m_iTool == eSETool_None )
	{
		return;
	}
	m_fScale = 1.25f * _pContext->m_fDpiScale;
	m_vEye.x = 0.5f * _pContext->m_fWidth;
	m_vEye.y = 0.5f * _pContext->m_fHeight;
	m_vEye.z = s_fEyeDistance * std::hypot( m_vEye.x, m_vEye.y );
	OpenWounds( _pContext );
	if ( m_iTool == eSETool_Hammer )
	{
		SwingHammer( _pContext, _pInput );
	}
	else if ( m_iTool == eSETool_Drill )
	{
		RunDrill( _pContext, _pInput );
	}
	else
	{
		RunRacket( _pContext, _pInput );
	}
}

void SEToolbox::OpenWounds( const SEModeContext* _pContext )
{
	if ( m_pCracks == nullptr )
	{
		m_pCracks = std::make_unique<SECracks>();
		m_pCracks->Initialize( m_Random.Next() );
		m_pGuts = std::make_unique<SELiquid>();
		m_pGuts->Initialize( m_Random.Next(), false );
		m_pRemains = std::make_unique<SECanvas>();
		m_Hunt.m_pRemains = m_pRemains.get();
	}
	if ( m_pRemains->GetWidth() != static_cast<int>( _pContext->m_fWidth ) || m_pRemains->GetHeight() != static_cast<int>( _pContext->m_fHeight ) )
	{
		m_pRemains->Resize( static_cast<int>( _pContext->m_fWidth ), static_cast<int>( _pContext->m_fHeight ) );
	}
}

void SEToolbox::SwingHammer( const SEModeContext* _pContext, const SEMouseInput* _pInput )
{
	m_bAgain = m_bAgain || _pInput->m_iPresses > 0;
	if ( m_fSwing < 0.0f && ( m_bAgain || _pInput->m_bDown ) )
	{
		m_fSwing = 0.0f;
		m_bAgain = false;
		m_bStruck = false;
		const SEPlayAtDesc Sound = { .m_iSound = eSESound_Swing, .m_vPosition = m_vPosition, .m_fPitch = 1.3f };
		PlayAt( _pContext, &Sound );
	}
	if ( m_fSwing < 0.0f )
	{
		m_fRaise += ( 1.0f - m_fRaise ) * (std::min)( 1.0f, 10.0f * _pContext->m_fDeltaTime );
		return;
	}

	m_fSwing += _pContext->m_fDeltaTime;
	if ( m_fSwing < s_fFallTime )
	{
		const float fFall = m_fSwing / s_fFallTime;
		m_fRaise = 1.0f - fFall * fFall;
		return;
	}
	if ( !m_bStruck )
	{
		m_bStruck = true;
		m_fRaise = 0.0f;
		m_Hunt.m_Hits.push_back( { m_vPosition, s_fHammerRadius * m_fScale } );
	}
	m_fRaise = SmoothStep( s_fFallTime + s_fRestTime, s_fSwingTime, m_fSwing );
	if ( m_fSwing >= s_fSwingTime )
	{
		m_fSwing = -1.0f;
	}
}

void SEToolbox::RunDrill( const SEModeContext* _pContext, const SEMouseInput* _pInput )
{
	const float fDelta = _pContext->m_fDeltaTime;
	const float fWanted = _pInput->m_bDown || _pInput->m_iPresses > 0 ? 1.0f : 0.0f;
	m_fSpin += ( fWanted - m_fSpin ) * (std::min)( 1.0f, ( fWanted > 0.0f ? 9.0f : 5.0f ) * fDelta );
	m_fTurn += 11.0f * m_fSpin * fDelta;
	m_bDrilling = fWanted > 0.0f && m_fSpin > 0.35f;
	m_fPush += ( ( m_bDrilling ? 1.0f : 0.0f ) - m_fPush ) * (std::min)( 1.0f, 16.0f * fDelta );
	if ( m_bDrilling )
	{
		// everything on the way since the last frame
		const float fRadius = s_fDrillRadius * m_fScale;
		const float fWay = std::hypot( m_vPosition.x - m_vLastPosition.x, m_vPosition.y - m_vLastPosition.y );
		const int iSteps = 1 + (std::min)( 60, static_cast<int>( fWay / fRadius ) );
		for ( int i = 1; i <= iSteps; ++i )
		{
			const float fAt = static_cast<float>( i ) / iSteps;
			m_Hunt.m_Hits.push_back( { { Mix( m_vLastPosition.x, m_vPosition.x, fAt ), Mix( m_vLastPosition.y, m_vPosition.y, fAt ) }, fRadius } );
		}
	}
	if ( _pContext->m_pSounds != nullptr && m_fSpin > 0.03f )
	{
		// it slows down when it bites
		_pContext->m_pSounds->AddLoop( eSESoundLoop_Drill, 0.55f * (std::min)( 1.0f, 1.5f * m_fSpin ) );
		_pContext->m_pSounds->AddLoop( eSESoundLoop_Grind, m_bDrilling ? 0.55f : 0.0f );
		_pContext->m_pSounds->SetLoopPitch( eSESoundLoop_Drill, 0.55f + 0.75f * m_fSpin - ( m_bDrilling ? 0.12f + 0.05f * std::sin( 9.0f * m_fTime ) : 0.0f ) );
	}
}

void SEToolbox::RunRacket( const SEModeContext* _pContext, const SEMouseInput* _pInput )
{
	const float fDelta = _pContext->m_fDeltaTime;
	if ( _pInput->m_iPresses > 0 )
	{
		m_fSwat = s_fSwatTime;
		const SEPlayAtDesc Sound = { .m_iSound = eSESound_Swing, .m_vPosition = m_vPosition, .m_fPitch = 1.15f };
		PlayAt( _pContext, &Sound );
	}
	const bool bDown = _pInput->m_bDown || m_fSwat > 0.0f;
	m_fSwat -= fDelta;
	m_fPush += ( ( bDown ? 1.0f : 0.0f ) - m_fPush ) * (std::min)( 1.0f, ( bDown ? 32.0f : 11.0f ) * fDelta );
	m_bCharged = bDown && m_fPush > 0.6f;
	if ( !m_bCharged )
	{
		return;
	}
	if ( _pContext->m_pSounds != nullptr )
	{
		_pContext->m_pSounds->AddLoop( eSESoundLoop_Buzz, 0.45f );
		_pContext->m_pSounds->SetLoopPitch( eSESoundLoop_Buzz, 1.0f + 0.04f * std::sin( 23.0f * m_fTime ) );
	}

	// three circles are close enough to an oval; everything on the way since the last frame
	const float fRadius = 0.88f * SEToolShapes::s_fRacketHalfY * m_fScale;
	const float fApart = ( SEToolShapes::s_fRacketHalfX - 0.88f * SEToolShapes::s_fRacketHalfY ) * m_fScale;
	const float fWay = std::hypot( m_vPosition.x - m_vLastPosition.x, m_vPosition.y - m_vLastPosition.y );
	const int iSteps = 1 + (std::min)( 30, static_cast<int>( fWay / fRadius ) );
	for ( int i = 1; i <= iSteps; ++i )
	{
		const float fAt = static_cast<float>( i ) / iSteps;
		for ( const float fSide : { -1.0f, 0.0f, 1.0f } )
		{
			const SEVec2 vHit = { Mix( m_vLastPosition.x, m_vPosition.x, fAt ) + fSide * fApart * std::cos( s_fRacketAngle ), Mix( m_vLastPosition.y, m_vPosition.y, fAt ) + fSide * fApart * std::sin( s_fRacketAngle ) };
			m_Hunt.m_Hits.push_back( { vHit, fSide == 0.0f ? fRadius : 0.92f * fRadius } );
		}
	}
}

void SEToolbox::Zap( const SEModeContext* _pContext, const SEHit* _pKill )
{
	const SEPlayAtDesc Sound = { .m_iSound = eSESound_Zap, .m_vPosition = _pKill->m_vPosition, .m_fPitch = m_Random.Range( 0.85f, 1.2f ) };
	PlayAt( _pContext, &Sound );
	m_Zaps.push_back( { _pKill->m_vPosition, _pKill->m_fRadius } );
	for ( int i = 0; i < 14; ++i )
	{
		const float fAngle = m_Random.Range( 0.0f, 2.0f * s_fPi );
		const float fSpeed = m_Random.Range( 60.0f, 330.0f ) * m_fScale;
		m_Sparks.push_back( { _pKill->m_vPosition, { fSpeed * std::cos( fAngle ), fSpeed * std::sin( fAngle ) }, 0.0f, m_Random.Range( 0.15f, 0.5f ) } );
	}

	// burnt black, with some soot around it
	SEDrawCapsuleDesc Soot;
	Soot.m_vStart = _pKill->m_vPosition;
	Soot.m_vEnd = _pKill->m_vPosition;
	Soot.m_fStartRadius = 0.95f * _pKill->m_fRadius;
	Soot.m_fEndRadius = Soot.m_fStartRadius;
	Soot.m_fSoftness = 1.4f * _pKill->m_fRadius;
	Soot.m_Color = { 0.03f, 0.025f, 0.02f, 0.62f };
	m_pRemains->DrawCapsule( &Soot );
}

void SEToolbox::UpdateZaps( float _fDeltaTime )
{
	for ( SEZap& Zap : m_Zaps )
	{
		Zap.m_fAge += _fDeltaTime;
	}
	std::erase_if( m_Zaps, []( const SEZap& _Zap ) { return _Zap.m_fAge > s_fSmokeTime; } );
	const float fKeep = std::exp( -3.0f * _fDeltaTime );
	for ( SESpark& Spark : m_Sparks )
	{
		Spark.m_fAge += _fDeltaTime;
		Spark.m_vPosition.x += Spark.m_vVelocity.x * _fDeltaTime;
		Spark.m_vPosition.y += Spark.m_vVelocity.y * _fDeltaTime;
		Spark.m_vVelocity.x *= fKeep;
		Spark.m_vVelocity.y = Spark.m_vVelocity.y * fKeep + 520.0f * m_fScale * _fDeltaTime;
	}
	std::erase_if( m_Sparks, []( const SESpark& _Spark ) { return _Spark.m_fAge > _Spark.m_fLife; } );
}

void SEToolbox::DoDamage( const SEModeContext* _pContext )
{
	if ( m_pCracks == nullptr )
	{
		return;
	}
	const float fDelta = _pContext->m_fDeltaTime;
	m_pRemains->KeepFrame();
	SEModeContext Context = *_pContext;
	Context.m_pSettings = &m_CrackSettings;
	m_pCracks->Update( &Context );
	// guts are on the glass, not on a window, and the squish is all there is to hear of them
	Context.m_pSettings = &m_GutsSettings;
	Context.m_ActiveWindow = SEActiveWindow();
	Context.m_pSounds = nullptr;
	m_pGuts->Update( &Context );

	Context.m_pSettings = &m_CrackSettings;
	Context.m_pSounds = _pContext->m_pSounds;
	if ( m_iTool == eSETool_Hammer && !m_Hunt.m_Hits.empty() )
	{
		SEPlayAtDesc Sound = { .m_iSound = eSESound_Hammer, .m_vPosition = m_vPosition };
		PlayAt( _pContext, &Sound );
		const SEBreakDesc Break = { .m_vCenter = m_vPosition, .m_iType = m_Random.Next() % 5u == 0u ? eSECrackType_Long : eSECrackType_Shatter, .m_fSize = 0.62f };
		m_pCracks->Break( &Context, &Break );
	}
	if ( m_bDrilling && !m_Hunt.m_Hits.empty() )
	{
		SEDrawCapsuleDesc Cut;
		Cut.m_vStart = m_vLastPosition;
		Cut.m_vEnd = m_vPosition;
		Cut.m_fStartRadius = s_fDrillRadius * m_fScale;
		Cut.m_fEndRadius = Cut.m_fStartRadius;
		m_pCracks->Cut( &Context, &Cut );
		m_fCrackTimer -= fDelta;
		if ( m_fCrackTimer <= 0.0f )
		{
			// now and then the glass gives
			m_fCrackTimer = m_Random.Range( 0.35f, 1.1f );
			const SEBreakDesc Break = { .m_vCenter = m_vPosition, .m_iType = eSECrackType_Bullet, .m_fSize = m_Random.Range( 0.8f, 1.6f ) };
			m_pCracks->Break( &Context, &Break );
		}
	}

	for ( const SEHit& Kill : m_Hunt.m_Kills )
	{
		m_fCleanTime = 0.0f;
		if ( m_iTool == eSETool_Racket )
		{
			Zap( _pContext, &Kill );
			continue;
		}
		m_pGuts->Splash( &Kill );
		const SEPlayAtDesc Sound = { .m_iSound = eSESound_Squish, .m_vPosition = Kill.m_vPosition, .m_fPitch = std::clamp( 1.45f - 0.018f * Kill.m_fRadius / _pContext->m_fDpiScale, 0.7f, 1.4f ) };
		PlayAt( _pContext, &Sound );
	}

	m_fCleanTime += fDelta;
	m_fFadeTimer -= fDelta;
	if ( m_fCleanTime > s_fRemainsTime && m_fCleanTime < s_fRemainsTime + 60.0f && m_fFadeTimer <= 0.0f )
	{
		m_fFadeTimer = s_fFadeStepTime;
		m_pRemains->Fade( 0.86f );
	}
	if ( m_iTool == eSETool_None && m_pCracks->IsWhole() && m_pGuts->IsDry() && m_fCleanTime > s_fRemainsTime + 60.0f )
	{
		m_Hunt.m_pRemains = nullptr;
		m_pCracks.reset();
		m_pGuts.reset();
		m_pRemains.reset();
	}
}

void SEToolbox::AddLayers( std::vector<const SECanvas*>* _pLayers ) const
{
	if ( m_pCracks != nullptr )
	{
		_pLayers->push_back( m_pCracks->GetLayer() );
		_pLayers->push_back( m_pGuts->GetLayer() );
		_pLayers->push_back( m_pRemains.get() );
	}
}

void SEToolbox::Draw( SECanvas* _pCanvas ) const
{
	if ( m_pCracks != nullptr )
	{
		m_pCracks->Draw( _pCanvas );
	}
	if ( m_iTool == eSETool_None )
	{
		DrawZaps( _pCanvas );
		return;
	}
	SEDrawSolidDesc Desc;
	Desc.m_pSolid = &m_Solid;
	if ( m_iTool == eSETool_Drill )
	{
		Desc.m_Pose = GetDrillPose();
	}
	else
	{
		const bool bHammer = m_iTool == eSETool_Hammer;
		const SEVec2 vHand = bHammer ? SEVec2{ SEToolShapes::s_fHammerLength, SEToolShapes::s_fHammerFace } : SEVec2{ SEToolShapes::s_fRacketLength, 0.0f };
		Desc.m_Pose = GetSwungPose( &vHand, bHammer ? s_fHammerAngle : s_fRacketAngle, bHammer ? s_fLift * m_fRaise : s_fRacketLift * ( 1.0f - m_fPush ) );
	}
	Desc.m_vEye = m_vEye;
	Desc.m_pPaint = SEToolShapes::Paint;
	m_pPainter->Place( &Desc );
	m_pPainter->DrawShadow( _pCanvas, 0.42f );
	DrawMark( _pCanvas );
	m_pPainter->Draw( _pCanvas );
	if ( m_bCharged )
	{
		DrawCharge( _pCanvas );
	}
	DrawZaps( _pCanvas );
}

void SEToolbox::DrawArc( SECanvas* _pCanvas, const SEVec2* _pFrom, const SEVec2* _pTo, float _fSeed ) const
{
	static constexpr int s_iJoints = 6;
	const SEVec2 vWay = { _pTo->x - _pFrom->x, _pTo->y - _pFrom->y };
	SEVec2 vJoints[ s_iJoints + 1 ];
	for ( int i = 0; i <= s_iJoints; ++i )
	{
		const float fAlong = static_cast<float>( i ) / s_iJoints;
		const float fAside = i == 0 || i == s_iJoints ? 0.0f : 0.55f * ( GetNoise( 3.7f * i, _fSeed ) - 0.5f );
		vJoints[ i ] = { _pFrom->x + vWay.x * fAlong - vWay.y * fAside, _pFrom->y + vWay.y * fAlong + vWay.x * fAside };
	}
	SEDrawCapsuleDesc Bolt;
	for ( const bool bCore : { false, true } )
	{
		Bolt.m_fStartRadius = ( bCore ? 0.65f : 1.6f ) * m_fScale;
		Bolt.m_fEndRadius = Bolt.m_fStartRadius;
		Bolt.m_fSoftness = bCore ? 1.0f : 3.0f * m_fScale;
		Bolt.m_Color = bCore ? SEColor{ 0.93f, 0.97f, 1.0f, 1.0f } : SEColor{ s_Glow.r, s_Glow.g, s_Glow.b, 0.45f };
		for ( int i = 0; i < s_iJoints; ++i )
		{
			Bolt.m_vStart = vJoints[ i ];
			Bolt.m_vEnd = vJoints[ i + 1 ];
			_pCanvas->DrawCapsule( &Bolt );
		}
	}
}

void SEToolbox::DrawCharge( SECanvas* _pCanvas ) const
{
	// it crackles here and there between the wires
	const float fTick = std::floor( 24.0f * m_fTime );
	for ( int i = 0; i < 3; ++i )
	{
		const float fSeed = 1.31f * fTick + 17.7f * i;
		if ( GetNoise( fSeed, 5.5f ) < 0.45f )
		{
			continue;
		}
		const float fAngle = 40.0f * GetNoise( fSeed, 11.3f );
		const float fOut = 0.75f * GetNoise( fSeed, 23.9f );
		const float fX = fOut * std::cos( fAngle ) * SEToolShapes::s_fRacketHalfX;
		const float fY = fOut * std::sin( fAngle ) * SEToolShapes::s_fRacketHalfY;
		const float fCos = std::cos( s_fRacketAngle ) * m_fScale;
		const float fSin = std::sin( s_fRacketAngle ) * m_fScale;
		const SEVec2 vFrom = { m_vPosition.x + fX * fCos - fY * fSin, m_vPosition.y + fX * fSin + fY * fCos };
		const float fWay = 40.0f * GetNoise( fSeed, 31.1f );
		const SEVec2 vTo = { vFrom.x + 9.0f * m_fScale * std::cos( fWay ), vFrom.y + 9.0f * m_fScale * std::sin( fWay ) };
		DrawArc( _pCanvas, &vFrom, &vTo, fSeed );
	}
}

void SEToolbox::DrawZaps( SECanvas* _pCanvas ) const
{
	SEDrawCapsuleDesc Dot;
	for ( const SEZap& Zap : m_Zaps )
	{
		// smoke goes up from it
		const float fGone = Zap.m_fAge / s_fSmokeTime;
		for ( int i = 0; i < 3; ++i )
		{
			const float fRise = ( 16.0f + 34.0f * fGone ) * fGone * ( 0.55f + 0.3f * i ) * m_fScale;
			Dot.m_vStart = { Zap.m_vPosition.x + 3.5f * m_fScale * std::sin( 5.0f * Zap.m_fAge + 2.1f * i ), Zap.m_vPosition.y - fRise };
			Dot.m_vEnd = Dot.m_vStart;
			Dot.m_fStartRadius = ( 2.5f + 6.0f * fGone ) * m_fScale;
			Dot.m_fEndRadius = Dot.m_fStartRadius;
			Dot.m_fSoftness = 6.0f * m_fScale;
			Dot.m_Color = { 0.55f, 0.55f, 0.57f, 0.30f * SmoothStep( 0.0f, 0.15f, fGone ) * ( 1.0f - fGone ) };
			_pCanvas->DrawCapsule( &Dot );
		}
		if ( Zap.m_fAge > s_fZapTime )
		{
			continue;
		}
		const float fStrong = 1.0f - Zap.m_fAge / s_fZapTime;
		const float fReach = Zap.m_fRadius + 13.0f * m_fScale;
		Dot.m_vStart = Zap.m_vPosition;
		Dot.m_vEnd = Dot.m_vStart;
		Dot.m_fStartRadius = 0.6f * fReach;
		Dot.m_fEndRadius = Dot.m_fStartRadius;
		Dot.m_fSoftness = 1.1f * fReach;
		Dot.m_Color = { 0.62f, 0.82f, 1.0f, 0.75f * fStrong * fStrong };
		_pCanvas->DrawCapsule( &Dot );
		const float fTick = std::floor( 30.0f * m_fTime );
		for ( int i = 0; i < 4; ++i )
		{
			const float fSeed = 1.31f * fTick + 9.1f * i + 0.37f * Zap.m_vPosition.x;
			const float fAngle = 0.5f * s_fPi * i + 2.5f * GetNoise( fSeed, 7.7f );
			const float fLength = fReach * ( 0.6f + 0.7f * GetNoise( fSeed, 13.1f ) );
			const SEVec2 vTo = { Zap.m_vPosition.x + fLength * std::cos( fAngle ), Zap.m_vPosition.y + fLength * std::sin( fAngle ) };
			DrawArc( _pCanvas, &Zap.m_vPosition, &vTo, fSeed );
		}
	}
	for ( const SESpark& Spark : m_Sparks )
	{
		const float fLeft = 1.0f - Spark.m_fAge / Spark.m_fLife;
		Dot.m_vStart = Spark.m_vPosition;
		Dot.m_vEnd = { Spark.m_vPosition.x - 0.02f * Spark.m_vVelocity.x, Spark.m_vPosition.y - 0.02f * Spark.m_vVelocity.y };
		Dot.m_fStartRadius = ( 0.5f + 0.6f * fLeft ) * m_fScale;
		Dot.m_fEndRadius = 0.3f * m_fScale;
		Dot.m_fSoftness = 1.0f;
		Dot.m_Color = { 1.0f, 0.55f + 0.4f * fLeft, 0.15f + 0.7f * fLeft * fLeft, (std::min)( 1.0f, 2.0f * fLeft ) };
		_pCanvas->DrawCapsule( &Dot );
	}
}

void SEToolbox::DrawMark( SECanvas* _pCanvas ) const
{
	// where it will land, since the pointer itself is hidden; not once the bit is in there
	const float fShown = 1.0f - m_fPush;
	SEDrawCapsuleDesc Mark;
	Mark.m_vStart = m_vPosition;
	Mark.m_vEnd = m_vPosition;
	Mark.m_fStartRadius = 3.4f * m_fScale;
	Mark.m_fEndRadius = Mark.m_fStartRadius;
	Mark.m_Color = { 0.0f, 0.0f, 0.0f, 0.65f * fShown };
	_pCanvas->DrawCapsule( &Mark );
	Mark.m_fStartRadius = 2.0f * m_fScale;
	Mark.m_fEndRadius = Mark.m_fStartRadius;
	Mark.m_Color = { 1.0f, 0.25f, 0.15f, fShown };
	_pCanvas->DrawCapsule( &Mark );
}

SESolidPose SEToolbox::GetSwungPose( const SEVec2* _pHand, float _fAngle, float _fLift ) const
{
	const float fCos = std::cos( _fAngle );
	const float fSin = std::sin( _fAngle );
	SESolidPose Pose;
	Pose.m_fScale = m_fScale;
	Pose.m_vX = { fCos * std::cos( _fLift ), fSin * std::cos( _fLift ), -std::sin( _fLift ) };
	Pose.m_vY = { -fSin, fCos, 0.0f };
	Pose.m_vZ = { fCos * std::sin( _fLift ), fSin * std::sin( _fLift ), std::cos( _fLift ) };
	const float fHandX = _pHand->x;
	const float fHandZ = _pHand->y;
	Pose.m_vPosition.x = m_vPosition.x + m_fScale * ( fCos * fHandX - Pose.m_vX.x * fHandX - Pose.m_vZ.x * fHandZ );
	Pose.m_vPosition.y = m_vPosition.y + m_fScale * ( fSin * fHandX - Pose.m_vX.y * fHandX - Pose.m_vZ.y * fHandZ );
	Pose.m_vPosition.z = m_fScale * ( fHandZ - Pose.m_vX.z * fHandX - Pose.m_vZ.z * fHandZ );
	return Pose;
}

SESolidPose SEToolbox::GetDrillPose() const
{
	const float fShake = ( 0.25f * m_fSpin + 0.65f * m_fPush ) * m_fScale;
	SESolidPose Pose;
	Pose.m_fScale = m_fScale;
	Pose.m_vPosition.x = m_vPosition.x + fShake * std::sin( 71.0f * m_fTime );
	Pose.m_vPosition.y = m_vPosition.y + fShake * std::sin( 93.0f * m_fTime + 1.0f );
	// straight into the screen
	Pose.m_vPosition.z = Mix( s_fDrillHover, -s_fDrillDepth, m_fPush ) * m_fScale;
	Pose.m_vX = { std::cos( s_fDrillAngle ), std::sin( s_fDrillAngle ), 0.0f };
	Pose.m_vY = { -Pose.m_vX.y, Pose.m_vX.x, 0.0f };
	Pose.m_fTurn = 2.0f * s_fPi * ( m_fTurn - std::floor( m_fTurn ) );
	return Pose;
}
