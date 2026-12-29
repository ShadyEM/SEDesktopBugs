// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <vector>
#include <Core/SERandom.h>
#include <Modes/SEBodySprites.h>
#include <Modes/SECrawler.h>
#include <Modes/SECrowd.h>

/// Keeps as many crawlers as the settings ask for.
template<class TCrawler>
class SECrawlerMode : public SEMode
{
public:
	void Initialize( uint32 _uiSeed )
	{
		m_Random.Seed( _uiSeed );
		m_Crowd.Initialize( _uiSeed + 1 );
	}

	void Update( const SEModeContext* _pContext ) override
	{
		MatchCount( _pContext );
		Suffer( _pContext );
		m_Crowd.BeginFrame( _pContext );
		for ( const std::unique_ptr<TCrawler>& pCrawler : m_Crawlers )
		{
			const SEVec2 vPosition = pCrawler->GetPosition();
			m_Crowd.Add( &vPosition, pCrawler->GetRoom() );
		}
		SECrawlerSurroundings Surroundings;
		Surroundings.m_vGathering = m_Crowd.GetGathering();
		for ( size_t i = 0; i < m_Crawlers.size(); ++i )
		{
			Surroundings.m_vPush = m_Crowd.GetPush( i );
			m_Crawlers[ i ]->Update( _pContext, &Surroundings, &m_Sprites );
		}
	}

	void Draw( SECanvas* _pCanvas ) const override
	{
		for ( const std::unique_ptr<TCrawler>& pCrawler : m_Crawlers )
		{
			pCrawler->Draw( _pCanvas );
		}
	}

protected:
	/// another one comes in from the side
	void Replace( const SEModeContext* _pContext, size_t _uiIndex )
	{
		SECrawlerDesc Desc;
		Desc.m_uiSeed = m_Random.Next();
		Desc.m_iIndex = static_cast<int>( _uiIndex );
		Desc.m_vPosition.x = m_Random.Range( 0.0f, 1.0f ) < 0.5f ? 0.0f : _pContext->m_fWidth;
		Desc.m_vPosition.y = m_Random.Range( 0.1f, 0.9f ) * _pContext->m_fHeight;
		*m_Crawlers[ _uiIndex ] = TCrawler();
		m_Crawlers[ _uiIndex ]->Initialize( &Desc );
		m_Crawlers[ _uiIndex ]->Arrive();
	}

	std::vector<std::unique_ptr<TCrawler>> m_Crawlers;
	SERandom m_Random;

private:
	/// what the user's tool hits is dead
	void Suffer( const SEModeContext* _pContext )
	{
		SEHunt* pHunt = _pContext->m_pHunt;
		if ( pHunt == nullptr || pHunt->m_Hits.empty() )
		{
			return;
		}
		for ( size_t i = 0; i < m_Crawlers.size(); ++i )
		{
			const SEHit Body = { m_Crawlers[ i ]->GetPosition(), m_Crawlers[ i ]->GetBodyRadius() };
			if ( pHunt->IsHit( &Body ) )
			{
				m_Crawlers[ i ]->Squash();
				m_Crawlers[ i ]->Draw( pHunt->m_pRemains );
				pHunt->m_Kills.push_back( Body );
				Replace( _pContext, i );
			}
		}
	}

	void MatchCount( const SEModeContext* _pContext )
	{
		const size_t uiCount = static_cast<size_t>( _pContext->m_pSettings->m_iCount );
		if ( m_Crawlers.size() > uiCount )
		{
			m_Crawlers.resize( uiCount );
		}
		while ( m_Crawlers.size() < uiCount )
		{
			SECrawlerDesc Desc;
			Desc.m_uiSeed = m_Random.Next();
			Desc.m_iIndex = static_cast<int>( m_Crawlers.size() );
			Desc.m_vPosition.x = m_Random.Range( 0.1f, 0.9f ) * _pContext->m_fWidth;
			Desc.m_vPosition.y = m_Random.Range( 0.1f, 0.9f ) * _pContext->m_fHeight;
			m_Crawlers.push_back( std::make_unique<TCrawler>() );
			m_Crawlers.back()->Initialize( &Desc );
		}
	}

	SEBodySprites m_Sprites;
	SECrowd m_Crowd;
};
