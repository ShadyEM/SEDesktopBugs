// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SEAntColony.h>

void SEAntColony::Initialize( uint32 _uiSeed )
{
	m_Random.Seed( _uiSeed );
	m_Crowd.Initialize( _uiSeed + 1 );
}

void SEAntColony::Update( const SEModeContext* _pContext )
{
	if ( _pContext->m_pWildlife != nullptr )
	{
		ReplaceCaught( _pContext );
	}
	MatchCount( _pContext );
	if ( _pContext->m_pHunt != nullptr )
	{
		Suffer( _pContext );
	}
	m_Crowd.BeginFrame( _pContext );
	for ( const std::unique_ptr<SEAnt>& pAnt : m_Ants )
	{
		const SEVec2 vPosition = pAnt->GetPosition();
		m_Crowd.Add( &vPosition, 1.3f * pAnt->GetScale() );
	}

	SEAntSurroundings Surroundings;
	Surroundings.m_vGathering = m_Crowd.GetGathering();
	for ( size_t i = 0; i < m_Ants.size(); ++i )
	{
		Surroundings.m_pLeader = i % s_uiLineLength != 0 ? m_Ants[ i - 1 ].get() : nullptr;
		Surroundings.m_vPush = m_Crowd.GetPush( i );
		Surroundings.m_fGatheringRadius = m_Ants[ i ]->GetScale() * ( 5.0f + 2.5f * std::sqrt( static_cast<float>( m_Ants.size() ) ) );
		m_Ants[ i ]->Update( _pContext, &Surroundings, &m_Sprites );
	}
	if ( _pContext->m_pWildlife != nullptr )
	{
		_pContext->m_pWildlife->m_Ants.m_Places.clear();
		for ( const std::unique_ptr<SEAnt>& pAnt : m_Ants )
		{
			_pContext->m_pWildlife->m_Ants.m_Places.push_back( pAnt->GetPosition() );
		}
	}
}

void SEAntColony::ReplaceCaught( const SEModeContext* _pContext )
{
	for ( const size_t uiCaught : _pContext->m_pWildlife->m_Ants.m_Caught )
	{
		if ( uiCaught < m_Ants.size() )
		{
			Replace( _pContext, uiCaught );
		}
	}
	_pContext->m_pWildlife->m_Ants.m_Caught.clear();
}

void SEAntColony::Suffer( const SEModeContext* _pContext )
{
	SEHunt* pHunt = _pContext->m_pHunt;
	for ( size_t i = 0; i < m_Ants.size() && !pHunt->m_Hits.empty(); ++i )
	{
		const SEHit Body = { m_Ants[ i ]->GetPosition(), m_Ants[ i ]->GetBodyRadius() };
		if ( pHunt->IsHit( &Body ) )
		{
			m_Ants[ i ]->DrawBody( pHunt->m_pRemains );
			pHunt->m_Kills.push_back( Body );
			Replace( _pContext, i );
		}
	}
}

void SEAntColony::Replace( const SEModeContext* _pContext, size_t _uiIndex )
{
	// a new one walks in from the side
	SECrawlerDesc Desc;
	Desc.m_uiSeed = m_Random.Next();
	Desc.m_iIndex = static_cast<int>( _uiIndex );
	Desc.m_vPosition.x = m_Random.Range( 0.0f, 1.0f ) < 0.5f ? 0.0f : _pContext->m_fWidth;
	Desc.m_vPosition.y = m_Random.Range( 0.1f, 0.9f ) * _pContext->m_fHeight;
	*m_Ants[ _uiIndex ] = SEAnt();
	m_Ants[ _uiIndex ]->Initialize( &Desc );
}

void SEAntColony::MatchCount( const SEModeContext* _pContext )
{
	const size_t uiCount = static_cast<size_t>( (std::max)( 0, _pContext->m_pSettings->m_iCount ) );
	if ( m_Ants.size() > uiCount )
	{
		m_Ants.resize( uiCount );
	}
	while ( m_Ants.size() < uiCount )
	{
		SECrawlerDesc Desc;
		Desc.m_uiSeed = m_Random.Next();
		Desc.m_iIndex = static_cast<int>( m_Ants.size() );
		Desc.m_vPosition.x = m_Random.Range( 0.05f, 0.95f ) * _pContext->m_fWidth;
		Desc.m_vPosition.y = m_Random.Range( 0.05f, 0.95f ) * _pContext->m_fHeight;
		m_Ants.push_back( std::make_unique<SEAnt>() );
		m_Ants.back()->Initialize( &Desc );
	}
}

void SEAntColony::Draw( SECanvas* _pCanvas ) const
{
	for ( const std::unique_ptr<SEAnt>& pAnt : m_Ants )
	{
		pAnt->DrawGround( _pCanvas );
	}
	for ( const std::unique_ptr<SEAnt>& pAnt : m_Ants )
	{
		pAnt->DrawBody( _pCanvas );
	}
}
