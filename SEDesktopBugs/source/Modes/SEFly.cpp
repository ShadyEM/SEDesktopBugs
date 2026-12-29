// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SEFly.h>
#include <Modes/SEWing.h>

using namespace SECreatureTools;

namespace SEFlyTuning
{
	static constexpr float s_fScareDistance = 55.0f;
	static constexpr float s_fWalkSpeed = 30.0f;
	static constexpr float s_fFlySpeed = 215.0f;
	static constexpr float s_fStride = 4.2f;

	static const SELegPair s_Legs[ 3 ] = {
		{ { 3.2f, 1.4f }, { 7.0f, 4.4f }, { -0.3f, 1.0f }, 3.1f, 2.9f, 2.0f, 0.75f },
		{ { 1.6f, 1.9f }, { 0.9f, 7.4f }, { 1.0f, 0.3f }, 3.5f, 3.6f, 2.3f, 0.70f },
		{ { 0.2f, 1.8f }, { -5.8f, 6.2f }, { 0.2f, 1.0f }, 3.9f, 4.4f, 2.7f, 0.75f },
	};
}

using namespace SEFlyTuning;

void SEFly::Initialize( const SECrawlerDesc* _pDesc )
{
	InitializeCrawler( _pDesc );
	m_fStateTimer = m_Random.Range( 0.0f, 2.5f );
	m_fOrbit = m_Random.Range( -s_fPi, s_fPi );
	m_PaleColor = { 0.62f, 0.62f, 0.60f, 1.0f };
	m_fPaleAmount = 0.35f;
}

void SEFly::Arrive()
{
	m_eState = eSEState::Fly;
	m_fHeight = 1.0f;
	m_fStateTimer = 1.5f;
}

void SEFly::Squash()
{
	m_eState = eSEState::Rest;
	m_fHeight = 0.0f;
}

void SEFly::Update( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, SEBodySprites* _pSprites )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fDelta = _pContext->m_fDeltaTime;
	const int iType = PickType( pSettings->m_iTypes, m_iIndex ) % eSEFlyType_Count;
	m_pSpecies = SEFlySpecies::Get( iType );
	const float fScale = 1.9f * _pContext->m_fDpiScale * m_pSpecies->m_fSize * pSettings->m_iSize / 100.0f;
	// closer to the eye while it flies
	m_Frame.m_fScale = fScale * m_fSizeVariation * ( 1.0f + 0.30f * m_fHeight );
	m_fTime += fDelta;

	SEBuildBodySpriteDesc Sprite;
	Sprite.m_pSurface = SEFlySpecies::GetSurface;
	Sprite.m_pUser = m_pSpecies;
	Sprite.m_fBack = -7.5f;
	Sprite.m_fFront = 7.2f;
	Sprite.m_fHalfWidth = 3.5f;
	Sprite.m_fTexelsPerUnit = 1.2f * fScale;
	m_pSprite = _pSprites->Get( iType, &Sprite );
	SEFlySpecies::GetWing()->Describe( &Sprite );
	m_pWing = _pSprites->Get( iType + SEBodySprites::s_iWings, &Sprite );

	m_fStateTimer -= fDelta;
	const bool bStartled = IsStartled( _pContext );
	if ( bStartled && !IsFlying() )
	{
		TakeOff( _pContext, _pSurroundings, true );
	}
	if ( IsFlying() )
	{
		Steer( _pContext, _pSurroundings );
	}
	else if ( m_fStateTimer <= 0.0f )
	{
		Decide( _pContext, _pSurroundings );
	}
	if ( !IsFlying() )
	{
		m_fWantedSpeed = m_eState == eSEState::Walk ? s_fWalkSpeed * m_pSpecies->m_fSpeed : 0.0f;
		m_fHeight = 0.0f;
		m_fTurnSpeed = 9.0f;
		m_fAcceleration = 25.0f;
	}

	const SEVec2 vStill = {};
	Move( _pContext, IsFlying() ? &vStill : &_pSurroundings->m_vPush );
	const float fRub = (std::min)( 1.0f, 9.0f * fDelta );
	m_fRubFront += ( ( m_eState == eSEState::RubFront ? 1.0f : 0.0f ) - m_fRubFront ) * fRub;
	m_fRubHind += ( ( m_eState == eSEState::RubHind ? 1.0f : 0.0f ) - m_fRubHind ) * fRub;

	SELegsUpdateDesc Legs;
	Legs.m_pPairs = s_Legs;
	Legs.m_iPairs = 3;
	Legs.m_pFrame = &m_Frame;
	Legs.m_vVelocity = m_vVelocity;
	Legs.m_fStride = s_fStride;
	Legs.m_fCurl = IsFlying() ? 0.55f : 0.0f;
	Legs.m_fDeltaTime = fDelta;
	m_Legs.Update( &Legs );
	UpdateTint( _pContext );
	m_LastWindow = _pContext->m_ActiveWindow;
	m_vLastCursor = _pContext->m_vCursor;
}

bool SEFly::IsStartled( const SEModeContext* _pContext )
{
	const SEActiveWindow* pWindow = &_pContext->m_ActiveWindow;
	if ( m_LastWindow.m_bValid && m_LastWindow.Contains( &m_Frame.m_vPosition ) )
	{
		// what it sits on is pulled away
		const bool bSame = pWindow->m_bValid && pWindow->m_uiId == m_LastWindow.m_uiId;
		if ( bSame && !EqualRect( &pWindow->m_Rect, &m_LastWindow.m_Rect ) )
		{
			return true;
		}
	}
	if ( _pContext->m_pWildlife != nullptr )
	{
		for ( const SEVec2& vSpider : _pContext->m_pWildlife->m_Spiders )
		{
			// it does not always see it coming
			if ( GetDistance( &vSpider ) < 38.0f * m_Frame.m_fScale && m_Random.Range( 0.0f, 1.0f ) < 0.9f * _pContext->m_fDeltaTime )
			{
				return true;
			}
		}
	}
	if ( _pContext->m_pSettings->m_iMouse != eSEMouse_RunAway )
	{
		return false;
	}
	// a hand that moves slowly gets closer
	const float fMoved = std::hypot( _pContext->m_vCursor.x - m_vLastCursor.x, _pContext->m_vCursor.y - m_vLastCursor.y );
	const float fQuick = (std::min)( 1.0f, fMoved / (std::max)( 0.001f, _pContext->m_fDeltaTime ) / ( 300.0f * _pContext->m_fDpiScale ) );
	return GetDistance( &_pContext->m_vCursor ) < s_fScareDistance * m_Frame.m_fScale * ( 0.35f + 0.65f * fQuick );
}

void SEFly::Decide( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fCalm = 1.0f - pSettings->m_iActivity / 100.0f;
	const bool bFarFromMouse = pSettings->m_iMouse == eSEMouse_Follow && GetDistance( &_pContext->m_vCursor ) > 70.0f * m_Frame.m_fScale;
	const float fFlying = pSettings->m_iHabit / 100.0f * ( bFarFromMouse ? 1.0f : 0.45f );
	if ( m_Random.Range( 0.0f, 1.0f ) < fFlying )
	{
		TakeOff( _pContext, _pSurroundings, false );
		return;
	}

	const float fMood = m_Random.Range( 0.0f, 1.0f );
	if ( m_eState != eSEState::Walk && fMood < 0.50f )
	{
		m_eState = eSEState::Walk;
		m_fStateTimer = m_Random.Range( 0.12f, 0.9f );
		SEPickHeadingDesc Pick;
		Pick.m_fLook = 45.0f;
		Pick.m_fTurn = 1.9f;
		Pick.m_vTarget = pSettings->m_iMouse == eSEMouse_Follow ? _pContext->m_vCursor : _pSurroundings->m_vGathering;
		const bool bTarget = pSettings->m_iMouse == eSEMouse_Follow || pSettings->m_iMovement == eSEFlyMovement_Group;
		Pick.m_fLikesTarget = bTarget ? 0.8f : 0.0f;
		PickHeading( _pContext, &Pick );
	}
	else if ( fMood < 0.78f )
	{
		m_eState = fMood < 0.68f ? eSEState::RubFront : eSEState::RubHind;
		m_fStateTimer = m_Random.Range( 0.8f, 2.8f );
	}
	else
	{
		m_eState = eSEState::Rest;
		m_fStateTimer = m_Random.Range( 0.15f, 0.5f + 3.5f * fCalm );
	}
}

void SEFly::TakeOff( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, bool _bAfraid )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	if ( pSettings->m_iHabit == 0 )
	{
		// this one only walks
		m_eState = eSEState::Walk;
		m_fStateTimer = 0.3f;
		m_fHeading = std::atan2( m_Frame.m_vPosition.y - _pContext->m_vCursor.y, m_Frame.m_vPosition.x - _pContext->m_vCursor.x );
		return;
	}
	m_eState = eSEState::Fly;
	m_bLanding = false;
	const bool bCircle = pSettings->m_iMovement == eSEFlyMovement_Circle;
	m_fStateTimer = m_Random.Range( 0.6f, 1.6f ) + ( bCircle ? 9.0f : 3.0f ) * m_Random.Range( 0.0f, 1.0f ) * pSettings->m_iHabit / 100.0f;
	m_fSteerTimer = _bAfraid ? 0.25f : 0.0f;
	PickTarget( _pContext, _pSurroundings );
	if ( _bAfraid )
	{
		m_fHeading = std::atan2( m_Frame.m_vPosition.y - _pContext->m_vCursor.y, m_Frame.m_vPosition.x - _pContext->m_vCursor.x ) + m_Random.Range( -0.7f, 0.7f );
	}
	m_fWantedSpeed = s_fFlySpeed * m_pSpecies->m_fSpeed;
}

void SEFly::PickTarget( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fNear = 60.0f * m_Frame.m_fScale;
	if ( pSettings->m_iMouse == eSEMouse_Follow )
	{
		m_vTarget = { _pContext->m_vCursor.x + m_Random.Range( -fNear, fNear ), _pContext->m_vCursor.y + m_Random.Range( -fNear, fNear ) };
	}
	else if ( pSettings->m_iMovement == eSEFlyMovement_Group )
	{
		const SEVec2 vGathering = _pSurroundings->m_vGathering;
		m_vTarget = { vGathering.x + m_Random.Range( -fNear, fNear ), vGathering.y + m_Random.Range( -fNear, fNear ) };
	}
	else
	{
		m_vTarget = { m_Random.Range( 0.06f, 0.94f ) * _pContext->m_fWidth, m_Random.Range( 0.06f, 0.94f ) * _pContext->m_fHeight };
	}
}

void SEFly::Steer( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings )
{
	const float fDelta = _pContext->m_fDeltaTime;
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fLively = 0.6f + 0.8f * pSettings->m_iActivity / 100.0f;
	m_fTurnSpeed = 26.0f;
	m_fAcceleration = 9.0f;
	const float fClimb = m_bLanding ? -3.2f : 4.5f;
	m_fHeight = std::clamp( m_fHeight + fClimb * fDelta, 0.0f, 1.0f );

	const bool bCircle = pSettings->m_iMovement == eSEFlyMovement_Circle && pSettings->m_iMouse != eSEMouse_Follow;
	m_fSteerTimer -= fDelta;
	if ( m_fSteerTimer <= 0.0f && !m_bLanding )
	{
		// straight for a moment, then a sudden turn
		m_fSteerTimer = m_Random.Range( 0.05f, 0.28f );
		if ( bCircle && m_fStateTimer > 0.0f )
		{
			// round and round under a lamp that is not there
			m_fOrbit += ( m_iIndex % 2 == 0 ? 1.0f : -1.0f ) * m_Random.Range( 0.3f, 1.1f );
			const float fRadius = m_Random.Range( 0.08f, 0.24f ) * _pContext->m_fHeight;
			m_vTarget = { 0.5f * _pContext->m_fWidth + fRadius * std::cos( m_fOrbit ), 0.5f * _pContext->m_fHeight + fRadius * std::sin( m_fOrbit ) };
		}
		m_fHeading = std::atan2( m_vTarget.y - m_Frame.m_vPosition.y, m_vTarget.x - m_Frame.m_vPosition.x ) + m_Random.Range( -1.15f, 1.15f );
		m_fWantedSpeed = s_fFlySpeed * m_pSpecies->m_fSpeed * fLively * m_Random.Range( 0.45f, 1.25f );
	}

	const bool bThere = GetDistance( &m_vTarget ) < 26.0f * m_Frame.m_fScale;
	if ( !m_bLanding && ( ( bThere && !bCircle ) || m_fStateTimer <= -6.0f || ( bCircle && m_fStateTimer <= 0.0f ) ) )
	{
		if ( m_fStateTimer > 0.0f )
		{
			PickTarget( _pContext, _pSurroundings );
			return;
		}
		m_bLanding = true;
		m_fWantedSpeed = 0.28f * s_fFlySpeed;
	}
	if ( m_bLanding && m_fHeight <= 0.0f )
	{
		m_bLanding = false;
		m_eState = eSEState::Rest;
		m_fStateTimer = m_Random.Range( 0.2f, 1.2f );
		m_fSpeed = 0.0f;
	}
}

SELegPose SEFly::GetPose( int _iLeg ) const
{
	SELegPose Pose = *m_Legs.GetPose( _iLeg );
	const float fRub = _iLeg < 2 ? m_fRubFront : _iLeg >= 4 ? m_fRubHind : 0.0f;
	if ( fRub < 0.01f )
	{
		return Pose;
	}
	const float fSide = _iLeg % 2 == 0 ? -1.0f : 1.0f;
	// the two slide along each other, one forth while the other goes back
	const float fSlide = 0.75f * fSide * std::sin( m_fTime * 21.0f );
	const bool bFront = _iLeg < 2;
	const SEVec2 vKnee = bFront ? m_Frame.ToCanvas( 5.6f, 2.9f * fSide ) : m_Frame.ToCanvas( -3.4f, 3.7f * fSide );
	const SEVec2 vAnkle = bFront ? m_Frame.ToCanvas( 7.7f + 0.5f * fSlide, 1.0f * fSide ) : m_Frame.ToCanvas( -7.4f + 0.5f * fSlide, 1.2f * fSide );
	const SEVec2 vFoot = bFront ? m_Frame.ToCanvas( 9.4f + fSlide, -0.25f * fSide ) : m_Frame.ToCanvas( -10.0f + fSlide, -0.25f * fSide );
	Pose.m_vKnee = { Mix( Pose.m_vKnee.x, vKnee.x, fRub ), Mix( Pose.m_vKnee.y, vKnee.y, fRub ) };
	Pose.m_vAnkle = { Mix( Pose.m_vAnkle.x, vAnkle.x, fRub ), Mix( Pose.m_vAnkle.y, vAnkle.y, fRub ) };
	Pose.m_vFoot = { Mix( Pose.m_vFoot.x, vFoot.x, fRub ), Mix( Pose.m_vFoot.y, vFoot.y, fRub ) };
	Pose.m_fFootHeight += 1.6f * fRub * m_Frame.m_fScale;
	Pose.m_fAnkleHeight += 1.2f * fRub * m_Frame.m_fScale;
	return Pose;
}

void SEFly::DrawShadow( SECanvas* _pCanvas ) const
{
	const float fScale = m_Frame.m_fScale;
	// the higher it is, the further away and the softer
	const float fAway = ( 1.1f + 30.0f * m_fHeight ) * fScale;
	SEDrawCapsuleDesc Shadow;
	Shadow.m_vStart = m_Frame.ToCanvas( -4.2f, 0.0f );
	Shadow.m_vEnd = m_Frame.ToCanvas( 4.4f, 0.0f );
	Shadow.m_vStart.x += 0.58f * fAway;
	Shadow.m_vStart.y += 0.82f * fAway;
	Shadow.m_vEnd.x += 0.58f * fAway;
	Shadow.m_vEnd.y += 0.82f * fAway;
	Shadow.m_fStartRadius = 2.6f * m_pSpecies->m_fWidth * fScale;
	Shadow.m_fEndRadius = 2.2f * m_pSpecies->m_fWidth * fScale;
	Shadow.m_fSoftness = 1.0f + ( 1.6f + 4.5f * m_fHeight ) * fScale;
	Shadow.m_Color.a = 0.42f - 0.24f * m_fHeight;
	_pCanvas->DrawCapsule( &Shadow );
	for ( int i = 0; i < m_Legs.GetCount() && !IsFlying(); ++i )
	{
		const SELegPose Pose = GetPose( i );
		DrawLegShadow( _pCanvas, &Pose, 0.3f * fScale );
	}
}

void SEFly::DrawLegs( SECanvas* _pCanvas ) const
{
	const float fScale = m_Frame.m_fScale;
	SEDrawRodDesc Rod;
	Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_Leg );
	Rod.m_fGloss = 0.4f;
	for ( int i = 0; i < m_Legs.GetCount(); ++i )
	{
		const SELegPose Pose = GetPose( i );
		Rod.m_vStart = Pose.m_vAnkle;
		Rod.m_vEnd = Pose.m_vFoot;
		Rod.m_fStartRadius = 0.19f * fScale;
		Rod.m_fEndRadius = 0.14f * fScale;
		DrawRod( _pCanvas, &Rod );
		Rod.m_vStart = Pose.m_vKnee;
		Rod.m_vEnd = Pose.m_vAnkle;
		Rod.m_fStartRadius = 0.30f * fScale;
		Rod.m_fEndRadius = 0.21f * fScale;
		DrawRod( _pCanvas, &Rod );

		// a few bristles on the shin
		const float fX = Pose.m_vAnkle.x - Pose.m_vKnee.x;
		const float fY = Pose.m_vAnkle.y - Pose.m_vKnee.y;
		const float fInvLength = fScale / (std::max)( 0.01f, std::hypot( fX, fY ) );
		for ( int iHair = 0; iHair < 4; ++iHair )
		{
			const float fAt = 0.3f + 0.2f * iHair;
			const float fOut = iHair % 2 == 0 ? 0.75f : -0.75f;
			Rod.m_vStart = { Pose.m_vKnee.x + fX * fAt, Pose.m_vKnee.y + fY * fAt };
			Rod.m_vEnd.x = Rod.m_vStart.x + ( 0.6f * fX - fY * fOut ) * fInvLength;
			Rod.m_vEnd.y = Rod.m_vStart.y + ( 0.6f * fY + fX * fOut ) * fInvLength;
			Rod.m_fStartRadius = 0.08f * fScale;
			Rod.m_fEndRadius = 0.04f * fScale;
			DrawRod( _pCanvas, &Rod );
		}

		Rod.m_vStart = Pose.m_vHip;
		Rod.m_vEnd = Pose.m_vKnee;
		Rod.m_fStartRadius = 0.50f * fScale;
		Rod.m_fEndRadius = 0.34f * fScale;
		DrawRod( _pCanvas, &Rod );
	}
}

void SEFly::DrawHairs( SECanvas* _pCanvas ) const
{
	// feelers and bristles for one side: where they start and where they end
	static constexpr float s_fHairs[][ 4 ] = {
		{ 6.5f, 0.35f, 7.6f, 0.75f }, { 7.1f, 0.6f, 8.0f, 1.5f }, { 4.0f, 1.7f, 4.6f, 3.1f }, { 2.6f, 2.4f, 2.5f, 3.6f }, { 0.4f, 2.3f, -0.4f, 3.4f },
		{ 2.3f, 0.9f, 1.3f, 1.2f }, { 0.6f, 0.9f, -0.5f, 1.2f }, { -1.0f, 0.8f, -2.5f, 1.0f }, { -5.0f, 2.0f, -6.3f, 2.8f }, { -6.4f, 1.0f, -7.8f, 1.5f },
	};
	SEDrawRodDesc Hair;
	Hair.m_Color = m_Tint.Apply( &m_pSpecies->m_Dark );
	for ( size_t i = 0; i < std::size( s_fHairs ); ++i )
	{
		for ( int iSide = -1; iSide <= 1; iSide += 2 )
		{
			const float fWide = iSide * m_pSpecies->m_fWidth;
			Hair.m_vStart = m_Frame.ToCanvas( s_fHairs[ i ][ 0 ], s_fHairs[ i ][ 1 ] * fWide );
			Hair.m_vEnd = m_Frame.ToCanvas( s_fHairs[ i ][ 2 ], s_fHairs[ i ][ 3 ] * fWide );
			Hair.m_fStartRadius = ( i == 0 ? 0.24f : 0.10f ) * m_Frame.m_fScale;
			Hair.m_fEndRadius = ( i == 0 ? 0.16f : 0.04f ) * m_Frame.m_fScale;
			DrawRod( _pCanvas, &Hair );
		}
	}
}

void SEFly::DrawWings( SECanvas* _pCanvas ) const
{
	// they beat far faster than any screen can show, so several beats are seen at once
	static constexpr int s_iBeats = 5;
	const bool bBeating = IsFlying();
	SEDrawBodyDesc Wing;
	Wing.m_pSprite = m_pWing;
	Wing.m_fScale = m_Frame.m_fScale;
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		Wing.m_vPosition = m_Frame.ToCanvas( 1.5f, 1.9f * m_pSpecies->m_fWidth * iSide );
		Wing.m_bMirrored = iSide < 0;
		for ( int i = 0; i < ( bBeating ? s_iBeats : 1 ); ++i )
		{
			const float fBeat = std::sin( m_fTime * 97.0f + 1.27f * i );
			const float fBack = bBeating ? 1.62f + 0.62f * fBeat : s_fPi - 0.30f;
			const float fAngle = m_fAngle + iSide * fBack;
			Wing.m_vForward = { std::cos( fAngle ), std::sin( fAngle ) };
			Wing.m_fAlpha = bBeating ? 0.42f : 1.0f;
			_pCanvas->DrawBody( &Wing );
		}
	}
}

void SEFly::Draw( SECanvas* _pCanvas ) const
{
	if ( m_pSprite == nullptr )
	{
		return;
	}
	DrawShadow( _pCanvas );
	DrawLegs( _pCanvas );
	SEDrawBodyDesc Body;
	Body.m_pSprite = m_pSprite;
	Body.m_vPosition = m_Frame.m_vPosition;
	Body.m_vForward = m_Frame.m_vForward;
	Body.m_fScale = m_Frame.m_fScale;
	Body.m_Tint = m_Tint;
	_pCanvas->DrawBody( &Body );
	DrawHairs( _pCanvas );
	DrawWings( _pCanvas );
}
