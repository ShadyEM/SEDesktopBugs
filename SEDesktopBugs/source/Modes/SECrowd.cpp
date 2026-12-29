// Copyright Split-E, LLC. All Rights Reserved.
#include <cmath>
#include <Modes/SECrowd.h>

void SECrowd::Initialize( uint32 _uiSeed )
{
	m_Random.Seed( _uiSeed );
}

void SECrowd::BeginFrame( const SEModeContext* _pContext )
{
	m_Members.clear();
	m_fGatheringTimer -= _pContext->m_fDeltaTime;
	if ( m_fGatheringTimer <= 0.0f )
	{
		m_fGatheringTimer = m_Random.Range( 10.0f, 25.0f );
		m_vGathering.x = m_Random.Range( 0.15f, 0.85f ) * _pContext->m_fWidth;
		m_vGathering.y = m_Random.Range( 0.15f, 0.85f ) * _pContext->m_fHeight;
	}
}

void SECrowd::Add( const SEVec2* _pPosition, float _fRadius )
{
	SEMember Member;
	Member.m_vPosition = *_pPosition;
	Member.m_fRadius = _fRadius;
	m_Members.push_back( Member );
}

SEVec2 SECrowd::GetPush( size_t _uiMember ) const
{
	const SEMember* pSelf = &m_Members[ _uiMember ];
	SEVec2 vPush;
	for ( size_t i = 0; i < m_Members.size(); ++i )
	{
		const float fX = pSelf->m_vPosition.x - m_Members[ i ].m_vPosition.x;
		const float fY = pSelf->m_vPosition.y - m_Members[ i ].m_vPosition.y;
		const float fReach = pSelf->m_fRadius + m_Members[ i ].m_fRadius;
		const float fDistanceSq = fX * fX + fY * fY;
		if ( i != _uiMember && fDistanceSq < fReach * fReach && fDistanceSq > 0.01f )
		{
			const float fDistance = std::sqrt( fDistanceSq );
			vPush.x += fX / fDistance * ( fReach - fDistance );
			vPush.y += fY / fDistance * ( fReach - fDistance );
		}
	}
	return vPush;
}
