// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECreatureTools.h>
#include <Modes/SESpider.h>

namespace SESpiderTuning
{
	static constexpr float s_fScareDistance = 62.0f;
	static constexpr float s_fHuntDistance = 130.0f;
	static constexpr float s_fHopDuration = 0.24f;
}

using namespace SESpiderTuning;

void SESpider::Initialize( const SECrawlerDesc* _pDesc )
{
	InitializeCrawler( _pDesc );
	m_fBodyRadius = 7.0f;
	m_fStateTimer = m_Random.Range( 0.0f, 2.0f );
	m_fThreadTimer = m_Random.Range( 2.0f, 14.0f );
}

void SESpider::SetState( eSEState _eState, float _fTime )
{
	m_eState = _eState;
	m_fStateTimer = _fTime;
}

void SESpider::Squash()
{
	SetState( eSEState::Wait, 1.0f );
	m_fThreadFade = 0.0f;
	m_fHeight = 0.0f;
}

bool SESpider::IsOnThread() const
{
	return m_eState == eSEState::Lower || m_eState == eSEState::Dangle || m_eState == eSEState::Climb;
}

SEVec2 SESpider::GetMouth() const
{
	return m_Frame.ToCanvas( m_pSpecies->m_fHead + 1.4f * m_pSpecies->m_vHead.x, 0.0f );
}

void SESpider::Update( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, SEBodySprites* _pSprites )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fDelta = _pContext->m_fDeltaTime;
	const int iType = SECreatureTools::PickType( pSettings->m_iTypes, m_iIndex ) % eSESpiderType_Count;
	m_pSpecies = SESpiderSpecies::Get( iType );
	const float fScale = 1.5f * _pContext->m_fDpiScale * m_pSpecies->m_fSize * pSettings->m_iSize / 100.0f;
	m_Frame.m_fScale = fScale * m_fSizeVariation;
	m_fTime += fDelta;
	m_fHunger -= fDelta;
	m_fThreadFade = (std::max)( 0.0f, m_fThreadFade - 0.6f * fDelta );

	SEBuildBodySpriteDesc Sprite;
	Sprite.m_pSurface = SESpiderSpecies::GetSurface;
	Sprite.m_pUser = m_pSpecies;
	Sprite.m_fBack = m_pSpecies->GetBack();
	Sprite.m_fFront = m_pSpecies->GetFront();
	Sprite.m_fHalfWidth = 1.2f * (std::max)( m_pSpecies->m_vHead.y, m_pSpecies->m_vAbdomen.y ) + 0.3f;
	Sprite.m_fTexelsPerUnit = fScale;
	m_pSprite = _pSprites->Get( iType, &Sprite );

	FollowAnchor( _pContext );
	UpdateFear( _pContext );
	m_fStateTimer -= fDelta;
	const bool bBusy = IsOnThread() || m_eState == eSEState::Hop || m_eState == eSEState::Eat || m_bAfraid;
	const bool bHunting = !bBusy && Hunt( _pContext );
	if ( m_fStateTimer <= 0.0f && !bHunting )
	{
		Decide( _pContext, _pSurroundings );
	}

	if ( IsOnThread() )
	{
		MoveOnThread( _pContext );
	}
	else
	{
		const float fLively = 0.6f + 0.8f * pSettings->m_iActivity / 100.0f;
		m_fHeight = 0.0f;
		m_fTurnSpeed = 6.0f;
		m_fAcceleration = 12.0f;
		m_fWantedSpeed = 0.0f;
		switch ( m_eState )
		{
		case eSEState::Walk:
			m_fWantedSpeed = m_pSpecies->m_fWalk * fLively;
			m_fHeading += 0.7f * std::sin( m_fTime * 1.3f + m_iIndex ) * fDelta;
			break;
		case eSEState::Run:
			m_fWantedSpeed = m_pSpecies->m_fRun * ( m_bAfraid ? 1.4f : fLively );
			break;
		case eSEState::ToThread:
			m_fWantedSpeed = (std::max)( 0.7f * m_pSpecies->m_fRun, 90.0f );
			m_fHeading = std::atan2( m_vAnchor.y - m_Frame.m_vPosition.y, m_vAnchor.x - m_Frame.m_vPosition.x );
			if ( GetDistance( &m_vAnchor ) < 14.0f * m_Frame.m_fScale )
			{
				m_fThreadLength = (std::max)( 0.0f, m_Frame.m_vPosition.y - m_vAnchor.y );
				const float fRoom = _pContext->m_fHeight - m_vAnchor.y - 45.0f * m_Frame.m_fScale;
				m_fThreadGoal = (std::max)( m_fThreadLength, m_Random.Range( 0.25f, 0.85f ) * fRoom );
				SetState( eSEState::Lower, 60.0f );
			}
			break;
		case eSEState::Hop:
		{
			m_fHopTime += fDelta;
			const float fT = (std::min)( 1.0f, m_fHopTime / s_fHopDuration );
			m_fHeight = 26.0f * fT * ( 1.0f - fT );
			m_fWantedSpeed = m_fHopSpeed;
			m_fAcceleration = 1000.0f;
			if ( fT >= 1.0f )
			{
				m_fSpeed = 0.0f;
				SetState( eSEState::Wait, m_Random.Range( 0.2f, 1.2f ) );
			}
			break;
		}
		default:
			break;
		}
		Move( _pContext, &_pSurroundings->m_vPush );
	}

	SELegPair Pairs[ 4 ];
	m_pSpecies->GetLegs( Pairs );
	SELegsUpdateDesc Legs;
	Legs.m_pPairs = Pairs;
	Legs.m_iPairs = 4;
	Legs.m_pFrame = &m_Frame;
	Legs.m_vVelocity = m_vVelocity;
	Legs.m_fStride = 0.42f * m_pSpecies->m_fReach[ 2 ];
	Legs.m_fDeltaTime = fDelta;
	if ( IsOnThread() )
	{
		Legs.m_fCurl = 0.62f + 0.06f * std::sin( m_fTime * 2.0f );
	}
	else if ( m_eState == eSEState::Hop )
	{
		Legs.m_fCurl = 0.9f;
	}
	m_Legs.Update( &Legs );
	UpdateTint( _pContext );
	if ( _pContext->m_pWildlife != nullptr && !IsOnThread() )
	{
		_pContext->m_pWildlife->m_Spiders.push_back( m_Frame.m_vPosition );
	}
}

void SESpider::UpdateFear( const SEModeContext* _pContext )
{
	const float fScare = s_fScareDistance * m_Frame.m_fScale * ( m_bAfraid ? 1.8f : 1.0f );
	const bool bWasAfraid = m_bAfraid;
	m_bAfraid = _pContext->m_pSettings->m_iMouse == eSEMouse_RunAway && GetDistance( &_pContext->m_vCursor ) < fScare;
	if ( m_bAfraid && !bWasAfraid )
	{
		if ( IsOnThread() )
		{
			SetState( eSEState::Climb, 60.0f );
		}
		else if ( m_eState != eSEState::Hop )
		{
			m_fStateTimer = 0.0f;
		}
	}
}

void SESpider::LetGo()
{
	m_vThreadEnd = m_Frame.m_vPosition;
	m_fThreadFade = 1.0f;
	SetState( eSEState::Wait, 0.6f );
}

void SESpider::Hop( float _fDistance )
{
	m_fHopTime = 0.0f;
	m_fHopSpeed = _fDistance / s_fHopDuration;
	SetState( eSEState::Hop, 10.0f );
}

bool SESpider::Hunt( const SEModeContext* _pContext )
{
	SEWildlife* pWildlife = _pContext->m_pWildlife;
	if ( pWildlife == nullptr || m_fHunger > 0.0f )
	{
		return false;
	}
	const SEVec2 vMouth = GetMouth();
	float fNearest = s_fHuntDistance * m_Frame.m_fScale;
	SEPrey* pPrey = nullptr;
	size_t uiPrey = 0;
	for ( SEPrey* pKind : { &pWildlife->m_Ants, &pWildlife->m_Flies } )
	{
		for ( size_t i = 0; i < pKind->m_Places.size(); ++i )
		{
			const float fDistance = std::hypot( pKind->m_Places[ i ].x - vMouth.x, pKind->m_Places[ i ].y - vMouth.y );
			if ( fDistance < fNearest )
			{
				fNearest = fDistance;
				pPrey = pKind;
				uiPrey = i;
			}
		}
	}
	if ( pPrey == nullptr )
	{
		return false;
	}

	if ( fNearest < 7.0f * m_Frame.m_fScale )
	{
		pPrey->m_Caught.push_back( uiPrey );
		m_fHunger = m_Random.Range( 14.0f, 30.0f );
		SetState( eSEState::Eat, m_Random.Range( 4.0f, 8.0f ) );
		return true;
	}
	const SEVec2 vPrey = pPrey->m_Places[ uiPrey ];
	m_fHeading = std::atan2( vPrey.y - m_Frame.m_vPosition.y, vPrey.x - m_Frame.m_vPosition.x );
	const bool bFacing = std::fabs( SECreatureTools::WrapAngle( m_fHeading - m_fAngle ) ) < 0.25f;
	if ( m_pSpecies->m_bHops && bFacing && fNearest < 45.0f * m_Frame.m_fScale )
	{
		Hop( fNearest / m_Frame.m_fScale );
		return true;
	}
	// creep up on it, then rush
	SetState( fNearest < 0.6f * s_fHuntDistance * m_Frame.m_fScale ? eSEState::Run : eSEState::Walk, 0.3f );
	return true;
}

void SESpider::Decide( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fCalm = 1.0f - pSettings->m_iActivity / 100.0f;
	SEPickHeadingDesc Pick;
	Pick.m_fTurn = 1.6f;
	Pick.m_fLook = 45.0f;

	if ( m_eState == eSEState::Lower )
	{
		SetState( eSEState::Dangle, 1.0f );
		return;
	}
	if ( m_eState == eSEState::Dangle )
	{
		if ( m_Random.Range( 0.0f, 1.0f ) < 0.55f || _pContext->m_fHeight - m_Frame.m_vPosition.y < 60.0f * m_Frame.m_fScale )
		{
			SetState( eSEState::Climb, 60.0f );
			return;
		}
		// let go, and go on from here
		LetGo();
		return;
	}

	if ( m_bAfraid )
	{
		Pick.m_fTurn = SECreatureTools::s_fPi;
		Pick.m_vTarget = _pContext->m_vCursor;
		Pick.m_fLikesTarget = -2.0f;
		PickHeading( _pContext, &Pick );
		if ( m_pSpecies->m_bHops )
		{
			m_fAngle = m_fHeading;
			Hop( m_Random.Range( 35.0f, 60.0f ) );
			return;
		}
		SetState( eSEState::Run, m_Random.Range( 0.25f, 0.5f ) );
		return;
	}

	m_fThreadTimer -= m_eState == eSEState::Wait ? 2.0f : 1.0f;
	if ( pSettings->m_iHabit > 0 && m_fThreadTimer <= 0.0f )
	{
		m_fThreadTimer = m_Random.Range( 0.6f, 1.4f ) * ( 1.0f + 0.35f * ( 100 - pSettings->m_iHabit ) );
		ChooseAnchor( _pContext );
		SetState( eSEState::ToThread, 14.0f );
		return;
	}

	const bool bLurks = pSettings->m_iMovement == eSESpiderMovement_Lurk;
	if ( m_eState != eSEState::Wait && m_Random.Range( 0.0f, 1.0f ) < ( bLurks ? 1.0f : 0.55f + 0.35f * fCalm ) )
	{
		const float fPatience = bLurks ? 5.0f : 1.0f;
		SetState( eSEState::Wait, m_Random.Range( 0.4f, 1.2f + 7.0f * fCalm ) * fPatience );
		return;
	}

	const bool bFollows = pSettings->m_iMouse == eSEMouse_Follow && GetDistance( &_pContext->m_vCursor ) > 45.0f * m_Frame.m_fScale;
	if ( bFollows )
	{
		Pick.m_fTurn = SECreatureTools::s_fPi;
		Pick.m_vTarget = _pContext->m_vCursor;
		Pick.m_fLikesTarget = 2.0f;
	}
	else if ( pSettings->m_iMovement == eSESpiderMovement_Group && GetDistance( &_pSurroundings->m_vGathering ) > 120.0f * m_Frame.m_fScale )
	{
		Pick.m_fTurn = SECreatureTools::s_fPi;
		Pick.m_vTarget = _pSurroundings->m_vGathering;
		Pick.m_fLikesTarget = 1.5f;
	}
	PickHeading( _pContext, &Pick );
	if ( m_pSpecies->m_bHops && m_Random.Range( 0.0f, 1.0f ) < 0.35f )
	{
		Hop( m_Random.Range( 18.0f, 45.0f ) );
		return;
	}
	const bool bRuns = bFollows || m_Random.Range( 0.0f, 1.0f ) < 0.15f + 0.3f * ( 1.0f - fCalm );
	SetState( bRuns ? eSEState::Run : eSEState::Walk, bRuns ? m_Random.Range( 0.25f, 0.8f ) : m_Random.Range( 0.8f, 3.5f ) );
}

void SESpider::ChooseAnchor( const SEModeContext* _pContext )
{
	const float fSide = 30.0f * m_Frame.m_fScale;
	const SEActiveWindow* pWindow = &_pContext->m_ActiveWindow;
	m_uiAnchorWindow = 0;
	m_vAnchor.x = m_Frame.m_vPosition.x + m_Random.Range( -200.0f, 200.0f ) * m_Frame.m_fScale;
	m_vAnchor.y = 0.0f;
	const float fLeft = (std::max)( 0.0f, static_cast<float>( pWindow->m_Rect.left ) ) + fSide;
	const float fRight = (std::min)( _pContext->m_fWidth, static_cast<float>( pWindow->m_Rect.right ) ) - fSide;
	if ( pWindow->m_bValid && pWindow->m_Rect.bottom < 0.75f * _pContext->m_fHeight && fRight > fLeft && m_Random.Range( 0.0f, 1.0f ) < 0.7f )
	{
		m_uiAnchorWindow = pWindow->m_uiId;
		m_vAnchor.x = std::clamp( m_vAnchor.x, fLeft, fRight );
		m_vAnchor.y = static_cast<float>( pWindow->m_Rect.bottom );
		m_vAnchorOnWindow.x = m_vAnchor.x - pWindow->m_Rect.left;
		m_vAnchorOnWindow.y = 0.0f;
	}
	m_vAnchor.x = std::clamp( m_vAnchor.x, (std::min)( fSide, 0.5f * _pContext->m_fWidth ), (std::max)( _pContext->m_fWidth - fSide, 0.5f * _pContext->m_fWidth ) );
}

void SESpider::FollowAnchor( const SEModeContext* _pContext )
{
	if ( m_uiAnchorWindow == 0 || ( !IsOnThread() && m_eState != eSEState::ToThread ) )
	{
		return;
	}
	// a window that is dragged takes the thread and the spider along, and one that goes away drops them
	const SEActiveWindow* pWindow = &_pContext->m_ActiveWindow;
	if ( !pWindow->m_bValid || pWindow->m_uiId != m_uiAnchorWindow )
	{
		if ( IsOnThread() )
		{
			LetGo();
		}
		else
		{
			SetState( eSEState::Wait, 0.4f );
		}
	}
	else
	{
		m_vAnchor.x = pWindow->m_Rect.left + m_vAnchorOnWindow.x;
		m_vAnchor.y = static_cast<float>( pWindow->m_Rect.bottom );
	}
}

void SESpider::MoveOnThread( const SEModeContext* _pContext )
{
	const float fDelta = _pContext->m_fDeltaTime;
	const float fScale = m_Frame.m_fScale;
	float fSpeed = 0.0f;
	if ( m_eState == eSEState::Lower )
	{
		// in runs, with little stops
		fSpeed = 75.0f * SECreatureTools::SmoothStep( -0.5f, 0.2f, std::sin( m_fTime * 1.7f + m_iIndex ) );
		if ( m_fThreadLength >= m_fThreadGoal )
		{
			SetState( eSEState::Dangle, m_Random.Range( 2.0f, 8.0f ) );
		}
	}
	else if ( m_eState == eSEState::Climb )
	{
		fSpeed = m_bAfraid ? -230.0f : -60.0f;
		if ( m_fThreadLength <= 9.0f * fScale )
		{
			SetState( eSEState::Wait, m_Random.Range( 0.5f, 2.0f ) );
		}
	}
	m_fThreadLength = (std::max)( 0.0f, m_fThreadLength + fSpeed * fScale * fDelta );

	// a pendulum that swings slower the longer it gets, and slowly turns
	const float fSwing = 0.035f * std::sin( m_fTime * 6.0f / std::sqrt( 1.0f + m_fThreadLength / ( 60.0f * fScale ) ) );
	const SEVec2 vOld = m_Frame.m_vPosition;
	SEVec2 vWanted;
	vWanted.x = m_vAnchor.x + std::sin( fSwing ) * m_fThreadLength;
	vWanted.y = m_vAnchor.y + std::cos( fSwing ) * m_fThreadLength;
	const float fFollow = (std::min)( 1.0f, 9.0f * fDelta );
	m_Frame.m_vPosition.x += ( vWanted.x - vOld.x ) * fFollow;
	m_Frame.m_vPosition.y += ( vWanted.y - vOld.y ) * fFollow;
	const float fInvDelta = 1.0f / (std::max)( fDelta, 0.001f );
	m_vVelocity.x = ( m_Frame.m_vPosition.x - vOld.x ) * fInvDelta;
	m_vVelocity.y = ( m_Frame.m_vPosition.y - vOld.y ) * fInvDelta;

	const float fFace = m_eState == eSEState::Climb ? -0.5f : 0.5f;
	m_fHeading = fFace * SECreatureTools::s_fPi - fSwing + 0.12f * std::sin( m_fTime * 0.8f );
	m_fAngle = SECreatureTools::WrapAngle( m_fAngle + SECreatureTools::WrapAngle( m_fHeading - m_fAngle ) * (std::min)( 1.0f, 7.0f * fDelta ) );
	m_Frame.m_vForward.x = std::cos( m_fAngle );
	m_Frame.m_vForward.y = std::sin( m_fAngle );
	m_fSpeed = 0.0f;
	m_fHeight += ( 9.0f - m_fHeight ) * (std::min)( 1.0f, 3.0f * fDelta );
}

void SESpider::DrawThread( SECanvas* _pCanvas ) const
{
	const bool bHanging = IsOnThread();
	if ( !bHanging && m_fThreadFade <= 0.0f )
	{
		return;
	}
	SEDrawCapsuleDesc Thread;
	Thread.m_vStart = m_vAnchor;
	Thread.m_vEnd = m_vThreadEnd;
	if ( bHanging )
	{
		const float fHold = m_eState == eSEState::Climb ? m_pSpecies->GetFront() : m_pSpecies->GetBack() + 0.5f;
		Thread.m_vEnd = m_Frame.ToCanvas( fHold, 0.0f );
	}
	const float fStrength = bHanging ? 1.0f : m_fThreadFade;
	Thread.m_fStartRadius = 0.5f;
	Thread.m_fEndRadius = 0.5f;
	// a dark line beside a bright one, to be seen on any desktop
	Thread.m_Color = { 0.0f, 0.0f, 0.0f, 0.22f * fStrength };
	Thread.m_vStart.x += 1.0f;
	Thread.m_vEnd.x += 1.0f;
	_pCanvas->DrawCapsule( &Thread );
	Thread.m_Color = { 0.93f, 0.95f, 0.98f, 0.62f * fStrength };
	Thread.m_vStart.x -= 1.0f;
	Thread.m_vEnd.x -= 1.0f;
	_pCanvas->DrawCapsule( &Thread );
}

void SESpider::DrawLeg( SECanvas* _pCanvas, int _iLeg ) const
{
	const SELegPose* pPose = m_Legs.GetPose( _iLeg );
	const float fThick = m_pSpecies->m_fLeg * m_Frame.m_fScale;
	const SEColor Leg = m_Tint.Apply( &m_pSpecies->m_LegColor );
	const SEColor Knee = m_Tint.Apply( &m_pSpecies->m_Knee );
	const SEColor Band = m_Tint.Apply( &m_pSpecies->m_Band );
	const SEVec2 vJoints[ 4 ] = { pPose->m_vHip, pPose->m_vKnee, pPose->m_vAnkle, pPose->m_vFoot };

	// hairs on a leg this thin would only be a blur
	if ( m_pSpecies->m_fFur > 0.3f && fThick > 1.1f )
	{
		// fine hairs, always the same ones for a leg
		SERandom Hairs;
		Hairs.Seed( static_cast<uint32>( _iLeg + 1 ) );
		SEDrawRodDesc Hair;
		Hair.m_Color = { Band.r * 0.8f, Band.g * 0.8f, Band.b * 0.8f, 0.55f * m_pSpecies->m_fFur };
		const int iHairs = static_cast<int>( 5.0f + 9.0f * m_pSpecies->m_fFur );
		for ( int iPart = 0; iPart < 3; ++iPart )
		{
			const float fX = vJoints[ iPart + 1 ].x - vJoints[ iPart ].x;
			const float fY = vJoints[ iPart + 1 ].y - vJoints[ iPart ].y;
			const float fInvLength = 1.0f / (std::max)( 0.01f, std::hypot( fX, fY ) );
			const float fRadius = fThick * ( 1.0f - 0.22f * iPart );
			for ( int i = 0; i < iHairs; ++i )
			{
				const float fAt = Hairs.Range( 0.05f, 0.95f );
				const float fOut = Hairs.Range( 1.5f, 2.3f ) * fRadius * ( i % 2 == 0 ? 1.0f : -1.0f );
				const float fLean = Hairs.Range( 0.2f, 1.0f ) * fRadius;
				Hair.m_vStart.x = vJoints[ iPart ].x + fX * fAt;
				Hair.m_vStart.y = vJoints[ iPart ].y + fY * fAt;
				Hair.m_vEnd.x = Hair.m_vStart.x + ( fX * fLean - fY * fOut ) * fInvLength;
				Hair.m_vEnd.y = Hair.m_vStart.y + ( fY * fLean + fX * fOut ) * fInvLength;
				Hair.m_fStartRadius = 0.12f * fThick;
				Hair.m_fEndRadius = 0.05f * fThick;
				DrawRod( _pCanvas, &Hair );
			}
		}
	}

	// from the foot up, so that each part lies over the one below it
	const struct
	{
		int m_iPart;
		float m_fFrom;
		float m_fTo;
		float m_fStartRadius;
		float m_fEndRadius;
		const SEColor* m_pColor;
	} Parts[] = {
		{ 2, 0.0f, 1.0f, 0.50f, 0.26f, &Leg },
		{ 2, 0.0f, 0.22f, 0.54f, 0.50f, &Band },
		{ 1, 0.0f, 1.0f, 0.86f, 0.54f, &Leg },
		{ 1, 0.52f, 0.76f, 0.74f, 0.66f, &Band },
		{ 0, 0.0f, 1.0f, 1.08f, 0.92f, &Leg },
		{ 0, 0.55f, 0.72f, 1.02f, 0.98f, &Band },
		{ 0, 0.86f, 1.0f, 0.97f, 1.00f, &Knee },
		{ 1, 0.0f, 0.22f, 1.00f, 0.86f, &Knee },
	};
	SEDrawRodDesc Rod;
	Rod.m_fGloss = m_pSpecies->m_fGloss;
	for ( const auto& Part : Parts )
	{
		const SEVec2 vA = vJoints[ Part.m_iPart ];
		const SEVec2 vB = vJoints[ Part.m_iPart + 1 ];
		Rod.m_vStart = { vA.x + ( vB.x - vA.x ) * Part.m_fFrom, vA.y + ( vB.y - vA.y ) * Part.m_fFrom };
		Rod.m_vEnd = { vA.x + ( vB.x - vA.x ) * Part.m_fTo, vA.y + ( vB.y - vA.y ) * Part.m_fTo };
		Rod.m_fStartRadius = Part.m_fStartRadius * fThick;
		Rod.m_fEndRadius = Part.m_fEndRadius * fThick;
		Rod.m_Color = *Part.m_pColor;
		DrawRod( _pCanvas, &Rod );
	}
}

void SESpider::DrawPalps( SECanvas* _pCanvas ) const
{
	const SEVec2 vHead = m_pSpecies->m_vHead;
	const float fFront = m_pSpecies->m_fHead + 0.8f * vHead.x;
	SEDrawRodDesc Rod;
	Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_LegColor );
	Rod.m_fGloss = m_pSpecies->m_fGloss;
	const float fThick = m_pSpecies->m_fLeg * m_Frame.m_fScale;
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		const float fSide = static_cast<float>( iSide );
		// busy while it eats, and twitching now and then otherwise
		const float fPace = m_eState == eSEState::Eat ? 11.0f : 3.1f;
		const float fMove = 0.10f * vHead.x * std::sin( m_fTime * fPace + 1.7f * fSide );
		Rod.m_vStart = m_Frame.ToCanvas( fFront, 0.42f * vHead.y * fSide );
		Rod.m_vEnd = m_Frame.ToCanvas( fFront + 0.55f * vHead.x, 0.62f * vHead.y * fSide );
		Rod.m_fStartRadius = 0.50f * fThick;
		Rod.m_fEndRadius = 0.44f * fThick;
		DrawRod( _pCanvas, &Rod );
		Rod.m_vStart = Rod.m_vEnd;
		Rod.m_vEnd = m_Frame.ToCanvas( fFront + 1.15f * vHead.x + fMove, 0.42f * vHead.y * fSide );
		Rod.m_fEndRadius = 0.46f * fThick;
		DrawRod( _pCanvas, &Rod );
	}
	if ( m_eState == eSEState::Eat )
	{
		// what is left of the ant, wrapped in silk
		Rod.m_vStart = m_Frame.ToCanvas( fFront + 0.75f * vHead.x, -0.35f * vHead.y );
		Rod.m_vEnd = m_Frame.ToCanvas( fFront + 0.75f * vHead.x, 0.35f * vHead.y );
		Rod.m_fStartRadius = 0.30f * vHead.y * m_Frame.m_fScale;
		Rod.m_fEndRadius = 0.24f * vHead.y * m_Frame.m_fScale;
		Rod.m_Color = { 0.66f, 0.63f, 0.58f, 1.0f };
		DrawRod( _pCanvas, &Rod );
	}
}

void SESpider::Draw( SECanvas* _pCanvas ) const
{
	if ( m_pSprite == nullptr )
	{
		return;
	}
	const float fScale = m_Frame.m_fScale;
	DrawThread( _pCanvas );
	for ( int i = 0; i < m_Legs.GetCount() && m_fHeight < 1.0f; ++i )
	{
		DrawLegShadow( _pCanvas, m_Legs.GetPose( i ), m_pSpecies->m_fLeg * fScale );
	}

	const SEVec2 vRounds[ 2 ] = { m_Frame.ToCanvas( m_pSpecies->m_fAbdomen, 0.0f ), m_Frame.ToCanvas( m_pSpecies->m_fHead, 0.0f ) };
	const float fRadii[ 2 ] = { m_pSpecies->m_vAbdomen.y, m_pSpecies->m_vHead.y };
	const float fLift = ( 0.55f * m_pSpecies->m_vHead.y + 0.8f * m_fHeight ) * fScale;
	SEDrawCapsuleDesc Shadow;
	for ( int i = 0; i < 2; ++i )
	{
		Shadow.m_vStart = { vRounds[ i ].x + 0.7f * fLift, vRounds[ i ].y + fLift };
		Shadow.m_vEnd = Shadow.m_vStart;
		Shadow.m_fStartRadius = 1.05f * fRadii[ i ] * fScale;
		Shadow.m_fEndRadius = Shadow.m_fStartRadius;
		Shadow.m_fSoftness = 1.0f + 1.1f * fLift;
		Shadow.m_Color.a = 0.36f / ( 1.0f + 0.12f * m_fHeight );
		_pCanvas->DrawCapsule( &Shadow );
	}

	for ( int i = 0; i < m_Legs.GetCount(); ++i )
	{
		DrawLeg( _pCanvas, i );
	}
	DrawPalps( _pCanvas );
	SEDrawBodyDesc Body;
	Body.m_pSprite = m_pSprite;
	Body.m_vPosition = m_Frame.m_vPosition;
	Body.m_vForward = m_Frame.m_vForward;
	Body.m_fScale = fScale;
	Body.m_Tint = m_Tint;
	_pCanvas->DrawBody( &Body );
}
