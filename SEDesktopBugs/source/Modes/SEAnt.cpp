// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SECanvas.h>
#include <Desktop/SEDesktopPixels.h>
#include <Modes/SEAnt.h>
#include <Modes/SECreatureTools.h>

namespace SEAntTuning
{
	/// ground covered by a planted foot, in body units
	static constexpr float s_fStride = 1.0f;
	static constexpr float s_fScareDistance = 13.0f;
	static constexpr float s_fEdgeMargin = 5.0f;
	static constexpr float s_fMarchGap = 4.6f;
	static constexpr float s_fFadeTime = 1.5f;
	/// luminance spread that makes a spot worth biting
	static constexpr float s_fTastyContrast = 0.25f;

	static const SELegPair s_Legs[ 3 ] = {
		{ { 0.42f, 0.17f }, { 1.30f, 1.20f }, { 0.0f, 1.0f }, 0.76f, 0.60f, 0.50f, 0.40f },
		{ { 0.10f, 0.17f }, { -0.05f, 1.50f }, { 0.4f, 1.0f }, 0.76f, 0.62f, 0.52f, 0.30f },
		{ { -0.20f, 0.16f }, { -1.50f, 1.30f }, { 0.0f, 1.0f }, 0.92f, 0.80f, 0.60f, 0.40f },
	};
}

void SEAnt::Initialize( const SECrawlerDesc* _pDesc )
{
	InitializeCrawler( _pDesc );
	m_fBodyRadius = 1.6f;
	m_fTintReach = 1.4f;
	m_fPaleAmount = 0.8f;
	m_fSpeedVariation = m_Random.Range( 0.8f, 1.2f );
	m_fBiteTimer = m_Random.Range( 1.0f, 6.0f );
}

void SEAnt::ApplySettings( const SEModeContext* _pContext, SEBodySprites* _pSprites )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const int iType = SECreatureTools::PickType( pSettings->m_iTypes, m_iIndex );
	m_pSpecies = SEAntSpecies::Get( iType );
	m_PaleColor = m_pSpecies->m_PaleColor;
	const float fScale = 7.0f * _pContext->m_fDpiScale * m_pSpecies->m_fSize * pSettings->m_iSize / 100.0f;
	m_Frame.m_fScale = fScale * m_fSizeVariation;
	m_fCruiseSpeed = 11.5f * m_fSpeedVariation * m_pSpecies->m_fSpeed * ( 0.35f + 1.3f * pSettings->m_iActivity / 100.0f );

	SEBuildBodySpriteDesc Sprite;
	Sprite.m_pSurface = SEAntSpecies::GetSurface;
	Sprite.m_pUser = m_pSpecies;
	Sprite.m_fBack = m_pSpecies->GetTail() - 0.1f;
	Sprite.m_fFront = m_pSpecies->GetHeadFront() + 0.4f * m_pSpecies->m_fHead;
	Sprite.m_fHalfWidth = (std::max)( m_pSpecies->m_fHead, m_pSpecies->m_fAbdomen ) + 0.1f;
	Sprite.m_fTexelsPerUnit = fScale;
	m_pSprite = _pSprites->Get( iType, &Sprite );
	m_pWing = nullptr;
	if ( m_pSpecies->m_bWings )
	{
		SEAntSpecies::GetWing()->Describe( &Sprite );
		m_pWing = _pSprites->Get( iType + SEBodySprites::s_iWings, &Sprite );
	}
}

void SEAnt::Update( const SEModeContext* _pContext, const SEAntSurroundings* _pSurroundings, SEBodySprites* _pSprites )
{
	const float fDelta = _pContext->m_fDeltaTime;
	m_fTime += fDelta;
	ApplySettings( _pContext, _pSprites );

	Steer( _pContext, _pSurroundings );
	UpdatePauses( _pContext );
	m_fSpeed += ( m_fWantedSpeed - m_fSpeed ) * (std::min)( 1.0f, 10.0f * fDelta );

	const SEVec2 vOld = m_Frame.m_vPosition;
	const float fDistance = m_fSpeed * m_Frame.m_fScale * fDelta;
	const float fPush = (std::min)( 1.0f, 4.0f * fDelta );
	m_Frame.m_vForward.x = std::cos( m_fAngle );
	m_Frame.m_vForward.y = std::sin( m_fAngle );
	const float fX = vOld.x + m_Frame.m_vForward.x * fDistance + _pSurroundings->m_vPush.x * fPush;
	const float fY = vOld.y + m_Frame.m_vForward.y * fDistance + _pSurroundings->m_vPush.y * fPush;
	m_Frame.m_vPosition.x = std::clamp( fX, 0.0f, _pContext->m_fWidth );
	m_Frame.m_vPosition.y = std::clamp( fY, 0.0f, _pContext->m_fHeight );
	const float fInvDelta = 1.0f / (std::max)( fDelta, 0.001f );
	m_vVelocity.x = ( m_Frame.m_vPosition.x - vOld.x ) * fInvDelta;
	m_vVelocity.y = ( m_Frame.m_vPosition.y - vOld.y ) * fInvDelta;

	SELegPair Pairs[ 3 ];
	for ( int i = 0; i < 3; ++i )
	{
		Pairs[ i ] = SEAntTuning::s_Legs[ i ];
		Pairs[ i ].m_vHip.y *= m_pSpecies->m_fChest / 0.26f;
		Pairs[ i ].m_vFoot.x *= m_pSpecies->m_fLegs;
		Pairs[ i ].m_vFoot.y *= m_pSpecies->m_fLegs;
		Pairs[ i ].m_fThigh *= m_pSpecies->m_fLegs;
		Pairs[ i ].m_fShin *= m_pSpecies->m_fLegs;
		Pairs[ i ].m_fFoot *= m_pSpecies->m_fLegs;
	}
	SELegsUpdateDesc Legs;
	Legs.m_pPairs = Pairs;
	Legs.m_iPairs = 3;
	Legs.m_pFrame = &m_Frame;
	Legs.m_vVelocity = m_vVelocity;
	Legs.m_fStride = SEAntTuning::s_fStride * m_pSpecies->m_fLegs;
	Legs.m_fDeltaTime = fDelta;
	m_Legs.Update( &Legs );

	UpdateCrumb( _pContext );
	UpdateTint( _pContext );
}

void SEAnt::Steer( const SEModeContext* _pContext, const SEAntSurroundings* _pSurroundings )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const float fDelta = _pContext->m_fDeltaTime;
	const float fMouseDistance = std::hypot( m_Frame.m_vPosition.x - _pContext->m_vCursor.x, m_Frame.m_vPosition.y - _pContext->m_vCursor.y );
	SEVec2 vThreat;
	const float fThreatDistance = FindThreat( _pContext, &vThreat );
	m_fWantedSpeed = m_fCruiseSpeed;

	// a scared ant keeps running a little past the distance that scared it
	const float fScare = SEAntTuning::s_fScareDistance * m_Frame.m_fScale * ( m_bFleeing ? 1.8f : 1.0f );
	const bool bWasFleeing = m_bFleeing;
	m_bFleeing = fThreatDistance < fScare;
	if ( m_bFleeing && !bWasFleeing )
	{
		DropCrumb();
	}

	const float fMargin = (std::min)( SEAntTuning::s_fEdgeMargin * m_Frame.m_fScale, 0.25f * (std::min)( _pContext->m_fWidth, _pContext->m_fHeight ) );
	const bool bAtEdge = m_Frame.m_vPosition.x < fMargin || m_Frame.m_vPosition.y < fMargin
		|| m_Frame.m_vPosition.x > _pContext->m_fWidth - fMargin || m_Frame.m_vPosition.y > _pContext->m_fHeight - fMargin;
	if ( m_bFleeing )
	{
		m_fWantedSpeed *= 3.0f;
	}
	if ( bAtEdge )
	{
		// straight in from the nearest edge, not to the middle: that is far away on a wide screen
		SEVec2 vInside;
		vInside.x = std::clamp( m_Frame.m_vPosition.x, fMargin * 3.0f, (std::max)( fMargin * 3.0f, _pContext->m_fWidth - fMargin * 3.0f ) );
		vInside.y = std::clamp( m_Frame.m_vPosition.y, fMargin * 1.9f, (std::max)( fMargin * 1.9f, _pContext->m_fHeight - fMargin * 1.9f ) );
		TurnTowards( &vInside, ( m_bFleeing ? 12.0f : 4.0f ) * fDelta );
		return;
	}
	if ( m_bFleeing )
	{
		SEVec2 vAway;
		vAway.x = 2.0f * m_Frame.m_vPosition.x - vThreat.x;
		vAway.y = 2.0f * m_Frame.m_vPosition.y - vThreat.y;
		TurnTowards( &vAway, 12.0f * fDelta );
		return;
	}

	if ( pSettings->m_iMouse == eSEMouse_Follow )
	{
		if ( fMouseDistance > _pSurroundings->m_fGatheringRadius * 0.6f )
		{
			m_fWantedSpeed *= 1.6f;
			TurnTowards( &_pContext->m_vCursor, 5.0f * fDelta );
		}
		Wander( fDelta );
		return;
	}

	if ( pSettings->m_iMovement == eSEAntMovement_March && _pSurroundings->m_pLeader != nullptr )
	{
		const SEVec2 vLeader = _pSurroundings->m_pLeader->GetPosition();
		const float fGap = SEAntTuning::s_fMarchGap * 0.5f * ( m_Frame.m_fScale + _pSurroundings->m_pLeader->GetScale() );
		const float fDistance = std::hypot( vLeader.x - m_Frame.m_vPosition.x, vLeader.y - m_Frame.m_vPosition.y );
		m_fWantedSpeed *= std::clamp( ( fDistance / fGap - 0.6f ) * 2.5f, 0.0f, 2.5f );
		TurnTowards( &vLeader, 7.0f * fDelta );
		return;
	}

	if ( pSettings->m_iMovement == eSEAntMovement_Swarm )
	{
		const float fX = m_Frame.m_vPosition.x - _pSurroundings->m_vGathering.x;
		const float fY = m_Frame.m_vPosition.y - _pSurroundings->m_vGathering.y;
		if ( std::hypot( fX, fY ) > _pSurroundings->m_fGatheringRadius )
		{
			TurnTowards( &_pSurroundings->m_vGathering, 3.0f * fDelta );
		}
	}
	Wander( fDelta );
}

float SEAnt::FindThreat( const SEModeContext* _pContext, SEVec2* _pThreat ) const
{
	float fNearest = 1000000.0f;
	if ( _pContext->m_pSettings->m_iMouse == eSEMouse_RunAway )
	{
		*_pThreat = _pContext->m_vCursor;
		fNearest = std::hypot( m_Frame.m_vPosition.x - _pThreat->x, m_Frame.m_vPosition.y - _pThreat->y );
	}
	if ( _pContext->m_pWildlife != nullptr )
	{
		for ( const SEVec2& vSpider : _pContext->m_pWildlife->m_Spiders )
		{
			// ants notice a spider late, or it would never catch one
			const float fDistance = 1.9f * std::hypot( m_Frame.m_vPosition.x - vSpider.x, m_Frame.m_vPosition.y - vSpider.y );
			if ( fDistance < fNearest )
			{
				fNearest = fDistance;
				*_pThreat = vSpider;
			}
		}
	}
	return fNearest;
}

void SEAnt::Wander( float _fDeltaTime )
{
	m_fTurnTimer -= _fDeltaTime;
	if ( m_fTurnTimer <= 0.0f )
	{
		m_fTurnTimer = m_Random.Range( 0.2f, 0.9f );
		m_fTurnRate = m_Random.Range( -2.2f, 2.2f ) * m_pSpecies->m_fRestless;
	}
	// turning only while moving, otherwise a paused ant spins on the spot
	m_fAngle += m_fTurnRate * (std::min)( 1.0f, m_fSpeed / m_fCruiseSpeed ) * _fDeltaTime;
}

void SEAnt::TurnTowards( const SEVec2* _pTarget, float _fMaxTurn )
{
	const float fWanted = std::atan2( _pTarget->y - m_Frame.m_vPosition.y, _pTarget->x - m_Frame.m_vPosition.x );
	const float fError = SECreatureTools::WrapAngle( fWanted - m_fAngle );
	m_fAngle = SECreatureTools::WrapAngle( m_fAngle + std::clamp( fError, -_fMaxTurn, _fMaxTurn ) );
}

void SEAnt::UpdatePauses( const SEModeContext* _pContext )
{
	const float fCalm = 1.0f - _pContext->m_pSettings->m_iActivity / 100.0f;
	if ( m_bFleeing )
	{
		m_fPauseTimer = 0.0f;
	}
	else if ( m_fPauseTimer > 0.0f )
	{
		m_fPauseTimer -= _pContext->m_fDeltaTime;
		m_fWantedSpeed = 0.0f;
	}
	else if ( m_Random.Range( 0.0f, 1.0f ) < 0.6f * fCalm * fCalm * _pContext->m_fDeltaTime )
	{
		m_fPauseTimer = m_Random.Range( 0.3f, 0.6f + 3.0f * fCalm );
	}
}

void SEAnt::UpdateCrumb( const SEModeContext* _pContext )
{
	const int iAppetite = _pContext->m_pSettings->m_iHabit;
	switch ( m_eCrumbState )
	{
	case eSECrumbState::None:
		m_fBiteTimer -= _pContext->m_fDeltaTime;
		if ( m_fBiteTimer <= 0.0f && !m_bFleeing && iAppetite > 0 )
		{
			TryBite( _pContext );
		}
		break;

	case eSECrumbState::Carried:
		m_vCrumb = GetJaws();
		m_fCrumbAngle = m_fAngle;
		m_fCrumbTimer -= _pContext->m_fDeltaTime;
		if ( m_fCrumbTimer <= 0.0f || iAppetite == 0 )
		{
			DropCrumb();
		}
		break;

	case eSECrumbState::Dropped:
		m_fCrumbTimer -= _pContext->m_fDeltaTime;
		if ( m_fCrumbTimer <= 0.0f )
		{
			m_eCrumbState = eSECrumbState::None;
			m_fBiteTimer = m_Random.Range( 0.4f, 1.6f ) * ( 0.3f + 13.0f * ( 100 - iAppetite ) / 100.0f );
		}
		break;
	}
}

void SEAnt::TryBite( const SEModeContext* _pContext )
{
	// not found anything yet: sniff again a few steps further on
	m_fBiteTimer = 0.1f;
	if ( _pContext->m_pCapture == nullptr || !_pContext->m_pCapture->IsReady() )
	{
		return;
	}

	const SEVec2 vJaws = GetJaws();
	const int iRadius = static_cast<int>( GetCrumbRadius() );
	const int iX = static_cast<int>( vJaws.x );
	const int iY = static_cast<int>( vJaws.y );
	float fDarkest = 1.0f;
	float fBrightest = 0.0f;
	for ( int iOffsetY = -iRadius; iOffsetY <= iRadius; ++iOffsetY )
	{
		for ( int iOffsetX = -iRadius; iOffsetX <= iRadius; ++iOffsetX )
		{
			const float fLuminance = _pContext->m_pCapture->GetLuminance( iX + iOffsetX, iY + iOffsetY );
			fDarkest = (std::min)( fDarkest, fLuminance );
			fBrightest = (std::max)( fBrightest, fLuminance );
		}
	}
	if ( fBrightest - fDarkest < SEAntTuning::s_fTastyContrast )
	{
		return;
	}

	SECopyPatchDesc Patch;
	Patch.m_iX = iX;
	Patch.m_iY = iY;
	Patch.m_iSize = s_iCrumbSize;
	Patch.m_pPixels = m_CrumbPixels;
	_pContext->m_pCapture->CopyPatch( &Patch );
	m_eCrumbState = eSECrumbState::Carried;
	m_vHole = vJaws;
	m_vCrumb = vJaws;
	m_fCrumbAngle = m_fAngle;
	m_fCrumbRadius = GetCrumbRadius();
	m_fCrumbTimer = m_Random.Range( 5.0f, 12.0f );
	m_fPauseTimer = 0.5f;
}

void SEAnt::DropCrumb()
{
	if ( m_eCrumbState == eSECrumbState::Carried )
	{
		m_eCrumbState = eSECrumbState::Dropped;
		m_fCrumbTimer = SEAntTuning::s_fFadeTime;
	}
}

float SEAnt::GetCrumbRadius() const
{
	// no bigger than the pixels that a crumb holds
	return (std::min)( 0.75f * m_Frame.m_fScale, s_iCrumbSize * 0.5f );
}

SEVec2 SEAnt::GetJaws() const
{
	return m_Frame.ToCanvas( m_pSpecies->GetHeadFront() + ( m_pSpecies->m_bJaws ? 0.95f : 0.55f ), 0.0f );
}

void SEAnt::DrawGround( SECanvas* _pCanvas ) const
{
	if ( m_eCrumbState == eSECrumbState::None )
	{
		return;
	}
	const bool bDropped = m_eCrumbState == eSECrumbState::Dropped;

	SEDrawCapsuleDesc Hole;
	Hole.m_vStart = m_vHole;
	Hole.m_vEnd = m_vHole;
	Hole.m_fStartRadius = m_fCrumbRadius;
	Hole.m_fEndRadius = m_fCrumbRadius;
	Hole.m_Color.a = bDropped ? m_fCrumbTimer / SEAntTuning::s_fFadeTime : 1.0f;
	_pCanvas->DrawCapsule( &Hole );

	if ( bDropped )
	{
		DrawCrumb( _pCanvas );
	}
}

void SEAnt::DrawCrumb( SECanvas* _pCanvas ) const
{
	SEDrawPatchDesc Patch;
	Patch.m_pPixels = m_CrumbPixels;
	Patch.m_iSize = s_iCrumbSize;
	Patch.m_vCenter = m_vCrumb;
	Patch.m_fAngle = m_fCrumbAngle;
	Patch.m_fRadius = m_fCrumbRadius;
	Patch.m_fAlpha = m_eCrumbState == eSECrumbState::Dropped ? m_fCrumbTimer / SEAntTuning::s_fFadeTime : 1.0f;
	_pCanvas->DrawPatch( &Patch );
}

void SEAnt::DrawShadow( SECanvas* _pCanvas ) const
{
	const float fScale = m_Frame.m_fScale;
	const float fAbdomen = m_pSpecies->m_fAbdomen;
	for ( int i = 0; i < m_Legs.GetCount(); ++i )
	{
		DrawLegShadow( _pCanvas, m_Legs.GetPose( i ), 0.07f * fScale );
	}
	const float fEnds[ 2 ][ 2 ] = { { m_pSpecies->GetTail() + fAbdomen, -0.70f - fAbdomen }, { -0.2f, m_pSpecies->GetHeadMiddle() } };
	const float fRadii[ 2 ][ 2 ] = { { 0.92f * fAbdomen, fAbdomen }, { m_pSpecies->m_fChest, m_pSpecies->m_fHead } };
	SEDrawCapsuleDesc Shadow;
	Shadow.m_fSoftness = 1.0f + 0.4f * fScale;
	Shadow.m_Color.a = 0.40f;
	for ( int i = 0; i < 2; ++i )
	{
		Shadow.m_vStart = m_Frame.ToCanvas( fEnds[ i ][ 0 ], 0.0f );
		Shadow.m_vEnd = m_Frame.ToCanvas( fEnds[ i ][ 1 ], 0.0f );
		Shadow.m_vStart.x += 0.22f * fScale;
		Shadow.m_vStart.y += 0.32f * fScale;
		Shadow.m_vEnd.x += 0.22f * fScale;
		Shadow.m_vEnd.y += 0.32f * fScale;
		Shadow.m_fStartRadius = fRadii[ i ][ 0 ] * fScale;
		Shadow.m_fEndRadius = fRadii[ i ][ 1 ] * fScale;
		_pCanvas->DrawCapsule( &Shadow );
	}
}

void SEAnt::DrawLegs( SECanvas* _pCanvas ) const
{
	const float fScale = m_Frame.m_fScale;
	SEDrawRodDesc Rod;
	Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_LegColor );
	Rod.m_fGloss = 0.6f * m_pSpecies->m_fGloss;
	for ( int i = 0; i < m_Legs.GetCount(); ++i )
	{
		const SELegPose* pPose = m_Legs.GetPose( i );
		Rod.m_vStart = pPose->m_vAnkle;
		Rod.m_vEnd = pPose->m_vFoot;
		Rod.m_fStartRadius = 0.05f * fScale;
		Rod.m_fEndRadius = 0.035f * fScale;
		DrawRod( _pCanvas, &Rod );
		// the shin is thinnest at the knee
		Rod.m_vStart = pPose->m_vKnee;
		Rod.m_vEnd = pPose->m_vAnkle;
		Rod.m_fStartRadius = 0.055f * fScale;
		Rod.m_fEndRadius = 0.075f * fScale;
		DrawRod( _pCanvas, &Rod );
		Rod.m_vStart = pPose->m_vHip;
		Rod.m_vEnd = pPose->m_vKnee;
		Rod.m_fStartRadius = 0.115f * fScale;
		Rod.m_fEndRadius = 0.07f * fScale;
		DrawRod( _pCanvas, &Rod );
	}
}

void SEAnt::DrawFace( SECanvas* _pCanvas ) const
{
	static constexpr int s_iBeads = 5;
	const float fScale = m_Frame.m_fScale;
	const float fHead = m_pSpecies->m_fHead;
	const float fFront = m_pSpecies->GetHeadFront();
	SEDrawRodDesc Rod;
	Rod.m_fGloss = 0.6f * m_pSpecies->m_fGloss;
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		const float fSide = static_cast<float>( iSide );
		if ( m_pSpecies->m_bJaws )
		{
			// two sickles that open and close a little
			const float fOpen = 0.06f + 0.05f * std::sin( m_fTime * 1.7f );
			const SEVec2 vJaw[ 4 ] = {
				m_Frame.ToCanvas( fFront - 0.12f, 0.50f * fHead * fSide ), m_Frame.ToCanvas( fFront + 0.28f, ( 0.78f * fHead + fOpen ) * fSide ),
				m_Frame.ToCanvas( fFront + 0.62f, ( 0.58f * fHead + fOpen ) * fSide ), m_Frame.ToCanvas( fFront + 0.80f, ( 0.12f * fHead + fOpen ) * fSide ),
			};
			const SEColor Jaw = { 0.75f * m_pSpecies->m_HeadColor.r, 0.55f * m_pSpecies->m_HeadColor.g, 0.5f * m_pSpecies->m_HeadColor.b, 1.0f };
			Rod.m_Color = m_Tint.Apply( &Jaw );
			for ( int i = 0; i < 3; ++i )
			{
				Rod.m_vStart = vJaw[ i ];
				Rod.m_vEnd = vJaw[ i + 1 ];
				Rod.m_fStartRadius = ( 0.15f - 0.035f * i ) * fScale;
				Rod.m_fEndRadius = ( 0.115f - 0.04f * i ) * fScale;
				DrawRod( _pCanvas, &Rod );
			}
		}

		// a long straight joint, an elbow, and a row of beads that get thicker
		Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_LegColor );
		const float fWave = 0.22f * std::sin( m_fTime * 6.0f + 1.4f * fSide ) + 0.10f * std::sin( m_fTime * 13.0f + fSide );
		float fX = fFront - 0.45f * fHead;
		float fY = 0.34f * fHead;
		float fNextX = fX + 0.42f;
		float fNextY = fY + 0.62f + 0.3f * fWave;
		Rod.m_vStart = m_Frame.ToCanvas( fX, fY * fSide );
		Rod.m_vEnd = m_Frame.ToCanvas( fNextX, fNextY * fSide );
		Rod.m_fStartRadius = 0.055f * fScale;
		Rod.m_fEndRadius = 0.05f * fScale;
		DrawRod( _pCanvas, &Rod );
		float fAngle = 0.15f + fWave;
		for ( int i = 0; i < s_iBeads; ++i )
		{
			fX = fNextX;
			fY = fNextY;
			fNextX = fX + 0.19f * std::cos( fAngle );
			fNextY = fY + 0.19f * std::sin( fAngle );
			fAngle -= 0.09f;
			Rod.m_vStart = m_Frame.ToCanvas( fX, fY * fSide );
			Rod.m_vEnd = m_Frame.ToCanvas( fNextX, fNextY * fSide );
			Rod.m_fStartRadius = ( 0.040f + 0.007f * i ) * fScale;
			Rod.m_fEndRadius = ( 0.052f + 0.007f * i ) * fScale;
			DrawRod( _pCanvas, &Rod );
		}
	}
}

void SEAnt::DrawSpines( SECanvas* _pCanvas ) const
{
	// where they stand on the back, and where they point
	static constexpr float s_fSpines[ 4 ][ 4 ] = { { 0.50f, 0.17f, 0.42f, 0.44f }, { 0.12f, 0.13f, -0.02f, 0.40f }, { -0.26f, 0.11f, -0.52f, 0.34f }, { 0.86f, 0.30f, 0.68f, 0.50f } };
	SEDrawRodDesc Rod;
	Rod.m_Color = m_Tint.Apply( &m_pSpecies->m_ChestColor );
	Rod.m_fStartRadius = 0.085f * m_Frame.m_fScale;
	Rod.m_fEndRadius = 0.015f * m_Frame.m_fScale;
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		for ( const auto& fSpine : s_fSpines )
		{
			Rod.m_vStart = m_Frame.ToCanvas( fSpine[ 0 ], fSpine[ 1 ] * iSide );
			Rod.m_vEnd = m_Frame.ToCanvas( fSpine[ 2 ], fSpine[ 3 ] * iSide );
			DrawRod( _pCanvas, &Rod );
		}
	}
}

void SEAnt::DrawWings( SECanvas* _pCanvas ) const
{
	SEDrawBodyDesc Wing;
	Wing.m_pSprite = m_pWing;
	Wing.m_fScale = m_Frame.m_fScale;
	for ( int iSide = -1; iSide <= 1; iSide += 2 )
	{
		// folded back over the abdomen, front edge outwards
		const float fAngle = m_fAngle + iSide * ( SECreatureTools::s_fPi - 0.17f );
		Wing.m_vPosition = m_Frame.ToCanvas( 0.15f, 0.30f * iSide );
		Wing.m_vForward = { std::cos( fAngle ), std::sin( fAngle ) };
		Wing.m_bMirrored = iSide < 0;
		_pCanvas->DrawBody( &Wing );
	}
}

void SEAnt::DrawBody( SECanvas* _pCanvas ) const
{
	DrawShadow( _pCanvas );
	DrawLegs( _pCanvas );
	DrawFace( _pCanvas );
	SEDrawBodyDesc Body;
	Body.m_pSprite = m_pSprite;
	Body.m_vPosition = m_Frame.m_vPosition;
	Body.m_vForward = m_Frame.m_vForward;
	Body.m_fScale = m_Frame.m_fScale;
	Body.m_Tint = m_Tint;
	_pCanvas->DrawBody( &Body );
	if ( m_pSpecies->m_bSpines )
	{
		DrawSpines( _pCanvas );
	}
	if ( m_pWing != nullptr )
	{
		DrawWings( _pCanvas );
	}
	if ( m_eCrumbState == eSECrumbState::Carried )
	{
		DrawCrumb( _pCanvas );
	}
}
