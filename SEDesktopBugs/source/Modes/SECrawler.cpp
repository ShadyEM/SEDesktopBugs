// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SECrawler.h>
#include <Modes/SECreatureTools.h>

void SECrawler::InitializeCrawler( const SECrawlerDesc* _pDesc )
{
	m_Random.Seed( _pDesc->m_uiSeed );
	m_iIndex = _pDesc->m_iIndex;
	m_Frame.m_vPosition = _pDesc->m_vPosition;
	m_fSizeVariation = m_Random.Range( 0.85f, 1.12f );
	m_fAngle = m_Random.Range( -SECreatureTools::s_fPi, SECreatureTools::s_fPi );
	m_fHeading = m_fAngle;
	m_fTime = m_Random.Range( 0.0f, 100.0f );
	m_fHue = m_Random.Range( 0.0f, 1.0f );
}

float SECrawler::GetDistance( const SEVec2* _pPoint ) const
{
	return std::hypot( _pPoint->x - m_Frame.m_vPosition.x, _pPoint->y - m_Frame.m_vPosition.y );
}

void SECrawler::PickHeading( const SEModeContext* _pContext, const SEPickHeadingDesc* _pDesc )
{
	static constexpr int s_iTries = 14;
	const float fLook = _pDesc->m_fLook * m_Frame.m_fScale;
	const float fTargetDistance = GetDistance( &_pDesc->m_vTarget );
	float fBest = -1000.0f;
	for ( int i = 0; i < s_iTries; ++i )
	{
		const float fHeading = m_fAngle + m_Random.Range( -_pDesc->m_fTurn, _pDesc->m_fTurn );
		SEVec2 vAhead;
		vAhead.x = m_Frame.m_vPosition.x + std::cos( fHeading ) * fLook;
		vAhead.y = m_Frame.m_vPosition.y + std::sin( fHeading ) * fLook;
		float fScore = m_Random.Range( 0.0f, _pDesc->m_fWhim );

		const float fEdge = (std::min)( (std::min)( vAhead.x, _pContext->m_fWidth - vAhead.x ), (std::min)( vAhead.y, _pContext->m_fHeight - vAhead.y ) );
		if ( fEdge < 0.0f )
		{
			fScore -= 1.0f - fEdge / fLook;
		}
		fScore += _pDesc->m_fLikesEdges * ( 1.0f - (std::min)( 1.0f, std::fabs( fEdge ) / ( 2.0f * fLook ) ) );
		if ( _pDesc->m_fLikesDark > 0.0f )
		{
			const SEColor Behind = SECreatureTools::GetColorBehind( _pContext, &vAhead, 0.3f * fLook );
			fScore += _pDesc->m_fLikesDark * ( 1.0f - SECreatureTools::GetLuminance( &Behind ) );
		}
		if ( _pDesc->m_fLikesTarget != 0.0f )
		{
			const float fCloser = ( fTargetDistance - std::hypot( _pDesc->m_vTarget.x - vAhead.x, _pDesc->m_vTarget.y - vAhead.y ) ) / fLook;
			fScore += _pDesc->m_fLikesTarget * fCloser;
		}
		if ( fScore > fBest )
		{
			fBest = fScore;
			m_fHeading = fHeading;
		}
	}
}

void SECrawler::Move( const SEModeContext* _pContext, const SEVec2* _pPush )
{
	const float fDelta = _pContext->m_fDeltaTime;
	m_fSpeed += ( m_fWantedSpeed - m_fSpeed ) * (std::min)( 1.0f, m_fAcceleration * fDelta );
	const float fError = SECreatureTools::WrapAngle( m_fHeading - m_fAngle );
	// legs have to carry the body round, so it turns little while it stands
	const float fMostTurn = m_fTurnSpeed * fDelta * (std::min)( 1.0f, 0.02f + m_fSpeed / 20.0f );
	m_fAngle = SECreatureTools::WrapAngle( m_fAngle + std::clamp( fError * (std::min)( 1.0f, 12.0f * fDelta ), -fMostTurn, fMostTurn ) );
	m_Frame.m_vForward.x = std::cos( m_fAngle );
	m_Frame.m_vForward.y = std::sin( m_fAngle );

	const SEVec2 vOld = m_Frame.m_vPosition;
	const float fPush = (std::min)( 1.0f, 3.0f * fDelta );
	const float fDistance = m_fSpeed * m_Frame.m_fScale * fDelta;
	const float fX = vOld.x + m_Frame.m_vForward.x * fDistance + _pPush->x * fPush;
	const float fY = vOld.y + m_Frame.m_vForward.y * fDistance + _pPush->y * fPush;
	const float fMargin = (std::min)( 7.0f * m_Frame.m_fScale, 0.2f * (std::min)( _pContext->m_fWidth, _pContext->m_fHeight ) );
	m_Frame.m_vPosition.x = std::clamp( fX, fMargin, _pContext->m_fWidth - fMargin );
	m_Frame.m_vPosition.y = std::clamp( fY, fMargin, _pContext->m_fHeight - fMargin );
	m_bAtEdge = m_Frame.m_vPosition.x != fX || m_Frame.m_vPosition.y != fY;
	if ( m_bAtEdge )
	{
		// carry on along the edge, whichever way is less of a turn
		const float fAlongX = m_Frame.m_vPosition.x != fX ? 0.0f : std::cos( m_fHeading );
		const float fAlongY = m_Frame.m_vPosition.y != fY ? 0.0f : std::sin( m_fHeading );
		if ( std::fabs( fAlongX ) + std::fabs( fAlongY ) > 0.05f )
		{
			m_fHeading = std::atan2( fAlongY, fAlongX );
		}
		else
		{
			m_fHeading = std::atan2( _pContext->m_fHeight * 0.5f - fY, _pContext->m_fWidth * 0.5f - fX );
		}
	}
	const float fInvDelta = 1.0f / (std::max)( fDelta, 0.001f );
	m_vVelocity.x = ( m_Frame.m_vPosition.x - vOld.x ) * fInvDelta;
	m_vVelocity.y = ( m_Frame.m_vPosition.y - vOld.y ) * fInvDelta;
}

void SECrawler::UpdateTint( const SEModeContext* _pContext )
{
	SETint Wanted;
	Wanted.m_Color = m_Tint.m_Color;
	switch ( _pContext->m_pSettings->m_iColors )
	{
	case eSEColors_Visible:
	{
		const SEColor Behind = SECreatureTools::GetColorBehind( _pContext, &m_Frame.m_vPosition, m_fTintReach * m_Frame.m_fScale );
		Wanted.m_fPaleness = 1.0f - SECreatureTools::SmoothStep( 0.12f, 0.35f, SECreatureTools::GetLuminance( &Behind ) );
		if ( m_fPaleAmount > 0.0f )
		{
			Wanted.m_Color = m_PaleColor;
			Wanted.m_fAmount = m_fPaleAmount * Wanted.m_fPaleness;
		}
		break;
	}
	case eSEColors_Camouflage:
		Wanted.m_Color = SECreatureTools::GetColorBehind( _pContext, &m_Frame.m_vPosition, m_fTintReach * m_Frame.m_fScale );
		Wanted.m_fAmount = 0.9f;
		break;
	case eSEColors_Rainbow:
		Wanted.m_Color = SECreatureTools::GetHueColor( m_fHue + m_fTime * 0.05f );
		Wanted.m_fAmount = 0.9f;
		break;
	case eSEColors_Custom:
		Wanted.m_Color = SECreatureTools::GetCustomColor( _pContext->m_pSettings );
		Wanted.m_fAmount = 0.9f;
		break;
	}
	const float fFollow = m_bHasTint ? (std::min)( 1.0f, 4.0f * _pContext->m_fDeltaTime ) : 1.0f;
	m_bHasTint = true;
	m_Tint.m_Color = SECreatureTools::MixColors( &m_Tint.m_Color, &Wanted.m_Color, fFollow );
	m_Tint.m_fAmount += ( Wanted.m_fAmount - m_Tint.m_fAmount ) * fFollow;
	m_Tint.m_fPaleness += ( Wanted.m_fPaleness - m_Tint.m_fPaleness ) * fFollow;
}

void SECrawler::DrawRod( SECanvas* _pCanvas, const SEDrawRodDesc* _pDesc )
{
	static constexpr float s_fThinnest = 0.5f;
	const float fThickness = 0.5f * ( _pDesc->m_fStartRadius + _pDesc->m_fEndRadius );
	SEDrawCapsuleDesc Rod;
	Rod.m_vStart = _pDesc->m_vStart;
	Rod.m_vEnd = _pDesc->m_vEnd;
	Rod.m_fStartRadius = (std::max)( s_fThinnest, _pDesc->m_fStartRadius );
	Rod.m_fEndRadius = (std::max)( s_fThinnest, _pDesc->m_fEndRadius );
	Rod.m_Color = _pDesc->m_Color;
	Rod.m_Color.a *= (std::min)( 1.0f, fThickness / s_fThinnest );
	Rod.m_fGloss = _pDesc->m_fGloss;
	Rod.m_bLit = true;
	_pCanvas->DrawCapsule( &Rod );
}

void SECrawler::DrawLegShadow( SECanvas* _pCanvas, const SELegPose* _pPose, float _fRadius )
{
	const SEVec2 vJoints[ 4 ] = { _pPose->m_vHip, _pPose->m_vKnee, _pPose->m_vAnkle, _pPose->m_vFoot };
	const float fHeights[ 4 ] = { 2.0f * _fRadius, _pPose->m_fKneeHeight, _pPose->m_fAnkleHeight, _pPose->m_fFootHeight };
	SEDrawCapsuleDesc Shadow;
	for ( int i = 0; i < 3; ++i )
	{
		Shadow.m_vStart.x = vJoints[ i ].x + 0.42f * fHeights[ i ];
		Shadow.m_vStart.y = vJoints[ i ].y + 0.58f * fHeights[ i ];
		Shadow.m_vEnd.x = vJoints[ i + 1 ].x + 0.42f * fHeights[ i + 1 ];
		Shadow.m_vEnd.y = vJoints[ i + 1 ].y + 0.58f * fHeights[ i + 1 ];
		Shadow.m_fStartRadius = _fRadius;
		Shadow.m_fEndRadius = _fRadius * 0.7f;
		Shadow.m_fSoftness = 1.5f + _fRadius + 0.25f * fHeights[ i ];
		Shadow.m_Color.a = 0.17f;
		_pCanvas->DrawCapsule( &Shadow );
	}
}
