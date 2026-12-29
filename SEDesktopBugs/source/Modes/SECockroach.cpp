// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECockroach.h>
#include <Modes/SECreatureTools.h>
#include <Sound/SESounds.h>

namespace SECockroachTuning
{
	static constexpr float s_fScareDistance = 75.0f;
	static constexpr float s_fDashSpeed = 330.0f;
	static constexpr float s_fCreepSpeed = 38.0f;
	static constexpr float s_fStride = 13.0f;

	static const SELegPair s_Legs[ 3 ] = {
		{ { 9.0f, 2.8f }, { 19.0f, 11.5f }, { -0.4f, 1.0f }, 7.0f, 6.5f, 4.5f, 0.85f },
		{ { 4.0f, 3.6f }, { -1.5f, 18.5f }, { 1.0f, 0.3f }, 8.5f, 8.5f, 5.0f, 0.75f },
		{ { -1.0f, 3.6f }, { -20.0f, 16.0f }, { 0.2f, 1.0f }, 10.5f, 13.0f, 6.5f, 0.8f },
	};
}

using namespace SECockroachTuning;

void SECockroach::Initialize( const SECrawlerDesc* _pDesc )
{
	InitializeCrawler( _pDesc );
	m_fBodyRadius = 9.0f;
	m_fStateTimer = m_Random.Range( 0.0f, 1.5f );
	m_fTurnSpeed = 11.0f;
	m_fAcceleration = 22.0f;
}

void SECockroach::Squash()
{
	// the whole of it is seen, even under a window
	m_Hideout = SEActiveWindow();
}

void SECockroach::Update( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings, SEBodySprites* _pSprites )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fDelta = _pContext->m_fDeltaTime;
	const int iType = SECreatureTools::PickType( pSettings->m_iTypes, m_iIndex ) % eSECockroachType_Count;
	m_pSpecies = SECockroachSpecies::Get( iType );
	const float fScale = 1.5f * _pContext->m_fDpiScale * m_pSpecies->m_fSize * pSettings->m_iSize / 100.0f;
	m_Frame.m_fScale = fScale * m_fSizeVariation;
	m_fTime += fDelta;

	SEBuildBodySpriteDesc Sprite;
	Sprite.m_pSurface = SECockroachSpecies::GetSurface;
	Sprite.m_pUser = m_pSpecies;
	Sprite.m_fBack = -22.0f;
	Sprite.m_fFront = 19.0f;
	Sprite.m_fHalfWidth = 10.0f;
	Sprite.m_fTexelsPerUnit = fScale;
	m_pSprite = _pSprites->Get( iType, &Sprite );

	UpdateFear( _pContext );
	m_fStateTimer -= fDelta;
	m_fHideTimer -= fDelta;
	if ( m_fStateTimer <= 0.0f )
	{
		Decide( _pContext, _pSurroundings );
	}
	if ( pSettings->m_iMouse == eSEMouse_Follow && m_eState != eSEState::Freeze && GetDistance( &_pContext->m_vCursor ) > 40.0f * m_Frame.m_fScale )
	{
		m_fHeading = std::atan2( _pContext->m_vCursor.y - m_Frame.m_vPosition.y, _pContext->m_vCursor.x - m_Frame.m_vPosition.x );
	}

	const float fLively = 0.6f + 0.8f * pSettings->m_iActivity / 100.0f;
	m_fWantedSpeed = 0.0f;
	if ( m_eState == eSEState::Dash )
	{
		m_fWantedSpeed = s_fDashSpeed * m_pSpecies->m_fSpeed * ( m_bAfraid || m_fPanic > 0.0f ? 1.5f : fLively );
		if ( _pContext->m_pSounds != nullptr )
		{
			_pContext->m_pSounds->AddLoop( eSESoundLoop_Scurry, 0.16f );
		}
		// never quite straight
		m_fHeading += 1.6f * std::sin( m_fTime * 7.0f + m_iIndex ) * fDelta;
	}
	else if ( m_eState == eSEState::Creep )
	{
		m_fWantedSpeed = s_fCreepSpeed * fLively;
		m_fHeading += 1.2f * std::sin( m_fTime * 1.9f + m_iIndex ) * fDelta;
	}

	const SEVec2 vOld = m_Frame.m_vPosition;
	Move( _pContext, &_pSurroundings->m_vPush );
	UpdateHiding( _pContext, &vOld );

	SELegsUpdateDesc Legs;
	Legs.m_pPairs = s_Legs;
	Legs.m_iPairs = 3;
	Legs.m_pFrame = &m_Frame;
	Legs.m_vVelocity = m_vVelocity;
	Legs.m_fStride = s_fStride;
	Legs.m_fDeltaTime = fDelta;
	m_Legs.Update( &Legs );
	UpdateTint( _pContext );
}

void SECockroach::UpdateFear( const SEModeContext* _pContext )
{
	m_fPanic -= _pContext->m_fDeltaTime;
	const float fScare = s_fScareDistance * m_Frame.m_fScale * ( m_bAfraid ? 1.9f : 1.0f );
	const bool bWasAfraid = m_bAfraid;
	// it cannot see the mouse from under a window
	m_bAfraid = _pContext->m_pSettings->m_iMouse == eSEMouse_RunAway && !m_Hideout.m_bValid && GetDistance( &_pContext->m_vCursor ) < fScare;
	if ( m_bAfraid && ( !bWasAfraid || m_eState != eSEState::Dash ) )
	{
		m_fStateTimer = 0.0f;
	}
}

void SECockroach::Decide( const SEModeContext* _pContext, const SECrawlerSurroundings* _pSurroundings )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fShy = pSettings->m_iHabit / 100.0f;
	const float fCalm = 1.0f - pSettings->m_iActivity / 100.0f;
	SEPickHeadingDesc Pick;
	Pick.m_fLikesDark = 0.9f * fShy;
	Pick.m_fLikesEdges = pSettings->m_iMovement == eSECockroachMovement_Edges ? 1.1f : 0.0f;

	if ( m_bAfraid || m_fPanic > 0.0f )
	{
		m_eState = eSEState::Dash;
		m_fStateTimer = m_Random.Range( 0.15f, 0.35f );
		if ( _pContext->m_ActiveWindow.m_bValid && fShy > 0.0f && m_Random.Range( 0.0f, 1.0f ) < 0.35f + 0.6f * fShy
			&& !_pContext->m_ActiveWindow.Contains( &m_Frame.m_vPosition ) && !m_bAfraid )
		{
			HeadForWindow( _pContext, true );
			return;
		}
		Pick.m_vTarget = _pContext->m_vCursor;
		Pick.m_fLikesTarget = m_bAfraid ? -2.0f : 0.0f;
		PickHeading( _pContext, &Pick );
		return;
	}

	if ( m_Hideout.m_bValid )
	{
		// sit just under the rim, so that the feelers stick out, until it is time to leave
		if ( m_fHideTimer > 0.0f )
		{
			m_eState = m_eState == eSEState::Freeze && m_Random.Range( 0.0f, 1.0f ) < 0.4f ? eSEState::Creep : eSEState::Freeze;
			m_fStateTimer = m_eState == eSEState::Creep ? m_Random.Range( 0.2f, 0.5f ) : m_Random.Range( 0.8f, 3.0f );
			HeadForWindow( _pContext, false );
			return;
		}
		m_eState = eSEState::Dash;
		m_fStateTimer = 0.4f;
		HeadForWindow( _pContext, false );
		return;
	}

	const float fMood = m_Random.Range( 0.0f, 1.0f );
	if ( m_eState != eSEState::Freeze && fMood < 0.45f + 0.4f * fCalm )
	{
		m_eState = eSEState::Freeze;
		m_fStateTimer = m_Random.Range( 0.2f, 0.7f + 5.0f * fCalm );
		return;
	}
	m_eState = fMood < 0.35f + 0.3f * fCalm ? eSEState::Creep : eSEState::Dash;
	m_fStateTimer = m_eState == eSEState::Creep ? m_Random.Range( 0.5f, 2.0f ) : m_Random.Range( 0.15f, 0.8f );
	if ( _pContext->m_ActiveWindow.m_bValid && !_pContext->m_ActiveWindow.Contains( &m_Frame.m_vPosition ) && m_Random.Range( 0.0f, 1.0f ) < 0.3f * fShy )
	{
		m_eState = eSEState::Dash;
		m_fStateTimer = 0.8f;
		HeadForWindow( _pContext, true );
		return;
	}
	if ( pSettings->m_iMovement == eSECockroachMovement_Group )
	{
		Pick.m_vTarget = _pSurroundings->m_vGathering;
		Pick.m_fLikesTarget = GetDistance( &Pick.m_vTarget ) > 110.0f * m_Frame.m_fScale ? 1.5f : 0.0f;
	}
	PickHeading( _pContext, &Pick );
}

void SECockroach::HeadForWindow( const SEModeContext* _pContext, bool _bInside )
{
	const RECT* pRect = _bInside ? &_pContext->m_ActiveWindow.m_Rect : &m_Hideout.m_Rect;
	SEVec2 vTarget = m_Frame.m_vPosition;
	if ( _bInside )
	{
		// a little way in from the nearest point of the rim
		const float fIn = 22.0f * m_Frame.m_fScale;
		vTarget.x = std::clamp( vTarget.x, pRect->left + fIn, (std::max)( pRect->left + fIn, pRect->right - fIn ) );
		vTarget.y = std::clamp( vTarget.y, pRect->top + fIn, (std::max)( pRect->top + fIn, pRect->bottom - fIn ) );
	}
	else
	{
		// straight out over the nearest side that is on the screen
		const float fSides[ 4 ] = { vTarget.x - pRect->left, pRect->right - vTarget.x, vTarget.y - pRect->top, pRect->bottom - vTarget.y };
		const bool bOpen[ 4 ] = { pRect->left > 20, pRect->right < _pContext->m_fWidth - 20.0f, pRect->top > 20, pRect->bottom < _pContext->m_fHeight - 20.0f };
		static constexpr float s_fAngles[ 4 ] = { SECreatureTools::s_fPi, 0.0f, -0.5f * SECreatureTools::s_fPi, 0.5f * SECreatureTools::s_fPi };
		int iBest = -1;
		for ( int i = 0; i < 4; ++i )
		{
			if ( bOpen[ i ] && ( iBest < 0 || fSides[ i ] < fSides[ iBest ] ) )
			{
				iBest = i;
			}
		}
		if ( iBest >= 0 )
		{
			m_fHeading = s_fAngles[ iBest ];
		}
		return;
	}
	m_fHeading = std::atan2( vTarget.y - m_Frame.m_vPosition.y, vTarget.x - m_Frame.m_vPosition.x );
}

void SECockroach::UpdateHiding( const SEModeContext* _pContext, const SEVec2* _pOldPosition )
{
	const SEActiveWindow* pWindow = &_pContext->m_ActiveWindow;
	if ( m_Hideout.m_bValid )
	{
		if ( !pWindow->m_bValid || pWindow->m_uiId != m_Hideout.m_uiId || !EqualRect( &pWindow->m_Rect, &m_Hideout.m_Rect ) )
		{
			// the roof is gone
			m_Hideout = SEActiveWindow();
			m_fPanic = m_Random.Range( 1.0f, 2.2f );
			m_fStateTimer = m_Random.Range( 0.0f, 0.12f );
		}
		else if ( !m_Hideout.Contains( &m_Frame.m_vPosition ) )
		{
			m_Hideout = SEActiveWindow();
		}
		else
		{
			// turn round and wait near the rim once it is all the way in
			const RECT* pRect = &m_Hideout.m_Rect;
			const float fDeep = (std::min)( (std::min)( m_Frame.m_vPosition.x - pRect->left, pRect->right - m_Frame.m_vPosition.x ),
				(std::min)( m_Frame.m_vPosition.y - pRect->top, pRect->bottom - m_Frame.m_vPosition.y ) ) / m_Frame.m_fScale;
			if ( m_fHideTimer > 0.0f && m_eState == eSEState::Dash && fDeep > 24.0f )
			{
				m_eState = eSEState::Creep;
				m_fStateTimer = 0.5f;
				HeadForWindow( _pContext, false );
			}
			if ( m_fHideTimer > 0.0f && m_eState == eSEState::Creep && fDeep < 17.0f && std::fabs( SECreatureTools::WrapAngle( m_fHeading - m_fAngle ) ) < 0.4f )
			{
				m_eState = eSEState::Freeze;
				m_fStateTimer = m_Random.Range( 0.8f, 3.0f );
			}
		}
	}
	else if ( pWindow->m_bValid && m_LastWindow.m_bValid && pWindow->m_uiId == m_LastWindow.m_uiId && EqualRect( &pWindow->m_Rect, &m_LastWindow.m_Rect )
		&& pWindow->Contains( &m_Frame.m_vPosition ) && !pWindow->Contains( _pOldPosition ) )
	{
		// it walked in over the rim: under the window, or on top of it like any other creature
		const float fShy = _pContext->m_pSettings->m_iHabit / 100.0f;
		if ( fShy > 0.0f && m_Random.Range( 0.0f, 1.0f ) < 0.4f + 0.6f * fShy )
		{
			m_Hideout = *pWindow;
			m_fHideTimer = m_Random.Range( 3.0f, 5.0f + 14.0f * fShy );
		}
	}
	m_LastWindow = *pWindow;
}

void SECockroach::DrawLegs( SECanvas* _pCanvas ) const
{
	const float fScale = m_Frame.m_fScale;
	SEDrawRodDesc Rod;
	Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_Leg );
	Rod.m_fGloss = 0.5f;
	const SEColor Spine = { Rod.m_Color.r * 0.55f, Rod.m_Color.g * 0.55f, Rod.m_Color.b * 0.55f, 1.0f };
	const SEColor Leg = Rod.m_Color;
	for ( int i = 0; i < m_Legs.GetCount(); ++i )
	{
		const SELegPose* pPose = m_Legs.GetPose( i );
		Rod.m_Color = Leg;
		Rod.m_vStart = pPose->m_vAnkle;
		Rod.m_vEnd = pPose->m_vFoot;
		Rod.m_fStartRadius = 0.34f * fScale;
		Rod.m_fEndRadius = 0.20f * fScale;
		DrawRod( _pCanvas, &Rod );

		// spines along the shin, slanting towards the foot
		const float fX = pPose->m_vAnkle.x - pPose->m_vKnee.x;
		const float fY = pPose->m_vAnkle.y - pPose->m_vKnee.y;
		const float fInvLength = 1.0f / (std::max)( 0.01f, std::hypot( fX, fY ) );
		Rod.m_Color = Spine;
		for ( int iSpine = 0; iSpine < 8; ++iSpine )
		{
			const float fAt = 0.18f + 0.105f * iSpine;
			const float fOut = ( iSpine % 2 == 0 ? 1.7f : -1.7f ) * fScale;
			Rod.m_vStart.x = pPose->m_vKnee.x + fX * fAt;
			Rod.m_vStart.y = pPose->m_vKnee.y + fY * fAt;
			Rod.m_vEnd.x = Rod.m_vStart.x + ( fX * 1.3f * fScale - fY * fOut ) * fInvLength;
			Rod.m_vEnd.y = Rod.m_vStart.y + ( fY * 1.3f * fScale + fX * fOut ) * fInvLength;
			Rod.m_fStartRadius = 0.16f * fScale;
			Rod.m_fEndRadius = 0.06f * fScale;
			DrawRod( _pCanvas, &Rod );
		}

		Rod.m_Color = Leg;
		Rod.m_vStart = pPose->m_vKnee;
		Rod.m_vEnd = pPose->m_vAnkle;
		Rod.m_fStartRadius = 0.62f * fScale;
		Rod.m_fEndRadius = 0.40f * fScale;
		DrawRod( _pCanvas, &Rod );
		Rod.m_vStart = pPose->m_vHip;
		Rod.m_vEnd = pPose->m_vKnee;
		Rod.m_fStartRadius = 1.25f * fScale;
		Rod.m_fEndRadius = 0.72f * fScale;
		DrawRod( _pCanvas, &Rod );
	}
}

void SECockroach::DrawAntennae( SECanvas* _pCanvas ) const
{
	static constexpr int s_iParts = 14;
	const float fScale = m_Frame.m_fScale;
	const float fPart = m_pSpecies->m_fAntennae / s_iParts;
	// swept back a little by the wind of running
	const float fRun = (std::min)( 1.0f, m_fSpeed / s_fDashSpeed );
	SEDrawRodDesc Rod;
	Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_Leg );
	Rod.m_Color = { Rod.m_Color.r * 0.7f, Rod.m_Color.g * 0.7f, Rod.m_Color.b * 0.7f, 1.0f };
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		const float fSide = static_cast<float>( iSide );
		const float fFeel = 0.42f * std::sin( m_fTime * 2.3f + fSide * 1.3f + m_iIndex ) + 0.16f * std::sin( m_fTime * 7.1f + fSide * 2.0f );
		float fAngle = 0.55f + ( 1.0f - 0.7f * fRun ) * fFeel;
		float fX = 16.8f;
		float fY = 1.5f * m_pSpecies->m_fWidth;
		for ( int i = 0; i < s_iParts; ++i )
		{
			const float fNextX = fX + std::cos( fAngle ) * fPart;
			const float fNextY = fY + std::sin( fAngle ) * fPart;
			const float fAlong = static_cast<float>( i ) / s_iParts;
			Rod.m_vStart = m_Frame.ToCanvas( fX, fY * fSide );
			Rod.m_vEnd = m_Frame.ToCanvas( fNextX, fNextY * fSide );
			Rod.m_fStartRadius = ( 0.36f - 0.22f * fAlong ) * fScale;
			Rod.m_fEndRadius = Rod.m_fStartRadius;
			DrawRod( _pCanvas, &Rod );
			fX = fNextX;
			fY = fNextY;
			fAngle += 0.035f + 0.075f * fRun + 0.05f * std::sin( m_fTime * 5.0f - i * 0.5f + fSide );
		}
	}
}

void SECockroach::Draw( SECanvas* _pCanvas ) const
{
	if ( m_pSprite == nullptr )
	{
		return;
	}
	if ( m_Hideout.m_bValid )
	{
		_pCanvas->SetHidden( &m_Hideout.m_Rect );
	}

	const float fScale = m_Frame.m_fScale;
	for ( int i = 0; i < m_Legs.GetCount(); ++i )
	{
		DrawLegShadow( _pCanvas, m_Legs.GetPose( i ), 0.6f * fScale );
	}
	SEDrawCapsuleDesc Shadow;
	Shadow.m_vStart = m_Frame.ToCanvas( -12.5f, 0.0f );
	Shadow.m_vEnd = m_Frame.ToCanvas( 9.5f, 0.0f );
	Shadow.m_vStart.x += 1.3f * fScale;
	Shadow.m_vStart.y += 1.8f * fScale;
	Shadow.m_vEnd.x += 1.3f * fScale;
	Shadow.m_vEnd.y += 1.8f * fScale;
	Shadow.m_fStartRadius = 6.8f * m_pSpecies->m_fWidth * fScale;
	Shadow.m_fEndRadius = Shadow.m_fStartRadius;
	Shadow.m_fSoftness = 1.0f + 3.6f * fScale;
	Shadow.m_Color.a = 0.42f;
	_pCanvas->DrawCapsule( &Shadow );

	DrawLegs( _pCanvas );
	DrawAntennae( _pCanvas );
	SEDrawRodDesc Cercus;
	Cercus.m_Color = m_Tint.Apply( &m_pSpecies->m_AbdomenEdge );
	Cercus.m_fStartRadius = 0.42f * fScale;
	Cercus.m_fEndRadius = 0.08f * fScale;
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		Cercus.m_vStart = m_Frame.ToCanvas( -17.0f, 3.0f * iSide );
		Cercus.m_vEnd = m_Frame.ToCanvas( -22.3f, 5.0f * iSide );
		DrawRod( _pCanvas, &Cercus );
	}

	SEDrawBodyDesc Body;
	Body.m_pSprite = m_pSprite;
	Body.m_vPosition = m_Frame.m_vPosition;
	Body.m_vForward = m_Frame.m_vForward;
	Body.m_fScale = fScale;
	Body.m_Tint = m_Tint;
	_pCanvas->DrawBody( &Body );
	_pCanvas->SetHidden( nullptr );
}
