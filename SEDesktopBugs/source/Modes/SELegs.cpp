// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SELegs.h>

void SELegs::Update( const SELegsUpdateDesc* _pDesc )
{
	const int iLegs = _pDesc->m_iPairs * 2;
	if ( m_iLegs != iLegs )
	{
		m_iLegs = iLegs;
		for ( int i = 0; i < iLegs; ++i )
		{
			const SEVec2 vRest = _pDesc->m_pPairs[ i / 2 ].m_vFoot;
			m_Feet[ i ].m_vPosition = _pDesc->m_pFrame->ToCanvas( vRest.x, i % 2 == 0 ? -vRest.y : vRest.y );
			m_Feet[ i ].m_fStep = -1.0f;
		}
	}

	if ( _pDesc->m_fCurl > 0.0f )
	{
		HoldFeet( _pDesc );
	}
	else
	{
		StepFeet( _pDesc );
	}
	for ( int i = 0; i < m_iLegs; ++i )
	{
		Bend( _pDesc, i );
	}
}

void SELegs::HoldFeet( const SELegsUpdateDesc* _pDesc )
{
	const float fFollow = (std::min)( 1.0f, 14.0f * _pDesc->m_fDeltaTime );
	for ( int i = 0; i < m_iLegs; ++i )
	{
		const SELegPair* pPair = &_pDesc->m_pPairs[ i / 2 ];
		const float fSide = i % 2 == 0 ? -1.0f : 1.0f;
		const float fX = pPair->m_vHip.x + ( pPair->m_vFoot.x - pPair->m_vHip.x ) * _pDesc->m_fCurl;
		const float fY = pPair->m_vHip.y + ( pPair->m_vFoot.y - pPair->m_vHip.y ) * _pDesc->m_fCurl;
		const SEVec2 vWanted = _pDesc->m_pFrame->ToCanvas( fX, fY * fSide );
		SEFoot* pFoot = &m_Feet[ i ];
		pFoot->m_vPosition.x += _pDesc->m_vVelocity.x * _pDesc->m_fDeltaTime;
		pFoot->m_vPosition.y += _pDesc->m_vVelocity.y * _pDesc->m_fDeltaTime;
		pFoot->m_vPosition.x += ( vWanted.x - pFoot->m_vPosition.x ) * fFollow;
		pFoot->m_vPosition.y += ( vWanted.y - pFoot->m_vPosition.y ) * fFollow;
		pFoot->m_fStep = -1.0f;
		m_Poses[ i ].m_fFootHeight = 0.0f;
	}
}

void SELegs::StepFeet( const SELegsUpdateDesc* _pDesc )
{
	const float fStride = _pDesc->m_fStride * _pDesc->m_pFrame->m_fScale;
	const float fSpeed = std::hypot( _pDesc->m_vVelocity.x, _pDesc->m_vVelocity.y );
	const float fHurry = (std::min)( 1.0f, fSpeed / ( 2.0f * fStride ) );
	// a foot lands half a stride ahead of its place and is lifted half a stride behind it
	const float fLead = fSpeed > 0.01f ? 0.5f * fStride * fHurry / fSpeed : 0.0f;
	const float fTolerance = fStride * ( 0.35f + 0.65f * fHurry );
	const float fDuration = std::clamp( 0.45f * fStride / (std::max)( fSpeed, 1.0f ), 0.03f, 0.16f );

	SEVec2 vWanted[ s_iMaxLegs ];
	float fErrors[ s_iMaxLegs ] = {};
	bool bStepping[ 2 ] = {};
	float fWorst[ 2 ] = {};
	for ( int i = 0; i < m_iLegs; ++i )
	{
		const SEVec2 vRest = _pDesc->m_pPairs[ i / 2 ].m_vFoot;
		const int iGroup = ( i / 2 + i ) % 2;
		vWanted[ i ] = _pDesc->m_pFrame->ToCanvas( vRest.x, i % 2 == 0 ? -vRest.y : vRest.y );
		vWanted[ i ].x += _pDesc->m_vVelocity.x * fLead;
		vWanted[ i ].y += _pDesc->m_vVelocity.y * fLead;
		fErrors[ i ] = std::hypot( vWanted[ i ].x - m_Feet[ i ].m_vPosition.x, vWanted[ i ].y - m_Feet[ i ].m_vPosition.y );
		bStepping[ iGroup ] = bStepping[ iGroup ] || m_Feet[ i ].m_fStep >= 0.0f;
		fWorst[ iGroup ] = (std::max)( fWorst[ iGroup ], fErrors[ i ] );
	}

	// one group at a time, the one that is further behind
	const int iNext = fWorst[ 0 ] >= fWorst[ 1 ] ? 0 : 1;
	const bool bStart = !bStepping[ 0 ] && !bStepping[ 1 ] && fWorst[ iNext ] > fTolerance;
	for ( int i = 0; i < m_iLegs; ++i )
	{
		SEFoot* pFoot = &m_Feet[ i ];
		const int iGroup = ( i / 2 + i ) % 2;
		const bool bLeftBehind = fErrors[ i ] > 1.7f * fTolerance;
		if ( pFoot->m_fStep < 0.0f && ( ( bStart && iGroup == iNext && fErrors[ i ] > 0.25f * fTolerance ) || bLeftBehind ) )
		{
			pFoot->m_fStep = 0.0f;
			pFoot->m_vFrom = pFoot->m_vPosition;
		}
		m_Poses[ i ].m_fFootHeight = 0.0f;
		if ( pFoot->m_fStep >= 0.0f )
		{
			pFoot->m_fStep += _pDesc->m_fDeltaTime / fDuration;
			const float fT = (std::min)( 1.0f, pFoot->m_fStep );
			const float fEase = fT * fT * ( 3.0f - 2.0f * fT );
			pFoot->m_vPosition.x = pFoot->m_vFrom.x + ( vWanted[ i ].x - pFoot->m_vFrom.x ) * fEase;
			pFoot->m_vPosition.y = pFoot->m_vFrom.y + ( vWanted[ i ].y - pFoot->m_vFrom.y ) * fEase;
			m_Poses[ i ].m_fFootHeight = 0.7f * fStride * fT * ( 1.0f - fT );
			pFoot->m_fStep = fT >= 1.0f ? -1.0f : pFoot->m_fStep;
		}
	}
}

void SELegs::Bend( const SELegsUpdateDesc* _pDesc, int _iLeg )
{
	const SELegPair* pPair = &_pDesc->m_pPairs[ _iLeg / 2 ];
	const SEBodyFrame* pFrame = _pDesc->m_pFrame;
	const float fSide = _iLeg % 2 == 0 ? -1.0f : 1.0f;
	SELegPose* pPose = &m_Poses[ _iLeg ];
	pPose->m_vHip = pFrame->ToCanvas( pPair->m_vHip.x, pPair->m_vHip.y * fSide );
	pPose->m_vFoot = m_Feet[ _iLeg ].m_vPosition;

	const float fThigh = pPair->m_fThigh * pFrame->m_fScale;
	const float fRest = ( pPair->m_fShin + pPair->m_fFoot ) * pFrame->m_fScale;
	float fX = pPose->m_vFoot.x - pPose->m_vHip.x;
	float fY = pPose->m_vFoot.y - pPose->m_vHip.y;
	const float fApart = (std::max)( 0.001f, std::hypot( fX, fY ) );
	const float fReach = std::clamp( fApart, std::fabs( fThigh - fRest ) + 0.02f * fRest, ( fThigh + fRest ) * 0.985f );
	fX /= fApart;
	fY /= fApart;
	// a foot out of reach comes along rather than stretching the leg
	pPose->m_vFoot.x = pPose->m_vHip.x + fX * fReach;
	pPose->m_vFoot.y = pPose->m_vHip.y + fY * fReach;

	// the knee of a triangle with known sides, turned out of the ground by the splay
	const float fAlong = ( fThigh * fThigh + fReach * fReach - fRest * fRest ) / ( 2.0f * fReach );
	const float fBend = std::sqrt( (std::max)( 0.0f, fThigh * fThigh - fAlong * fAlong ) );
	const float fKneeX = pFrame->m_vForward.x * pPair->m_vKnee.x - pFrame->m_vForward.y * pPair->m_vKnee.y * fSide;
	const float fKneeY = pFrame->m_vForward.y * pPair->m_vKnee.x + pFrame->m_vForward.x * pPair->m_vKnee.y * fSide;
	const float fTurn = fKneeX * -fY + fKneeY * fX >= 0.0f ? 1.0f : -1.0f;
	const float fOut = fBend * pPair->m_fSplay * fTurn;
	pPose->m_vKnee.x = pPose->m_vHip.x + fX * fAlong - fY * fOut;
	pPose->m_vKnee.y = pPose->m_vHip.y + fY * fAlong + fX * fOut;
	pPose->m_fKneeHeight = fBend * ( 1.0f - pPair->m_fSplay ) + 0.5f * pPose->m_fFootHeight;

	// the last joint bulges a little to the same side
	const float fShare = pPair->m_fShin / ( pPair->m_fShin + pPair->m_fFoot );
	const float fBulge = 0.10f * fRest * pPair->m_fSplay * fTurn;
	pPose->m_vAnkle.x = pPose->m_vKnee.x + ( pPose->m_vFoot.x - pPose->m_vKnee.x ) * fShare - fY * fBulge;
	pPose->m_vAnkle.y = pPose->m_vKnee.y + ( pPose->m_vFoot.y - pPose->m_vKnee.y ) * fShare + fX * fBulge;
	pPose->m_fAnkleHeight = pPose->m_fKneeHeight * ( 1.0f - fShare ) + pPose->m_fFootHeight * fShare;
}
