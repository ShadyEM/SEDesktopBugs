// Copyright Split-E, LLC. All Rights Reserved.
#include <Modes/SEAntColony.h>
#include <Modes/SECockroach.h>
#include <Modes/SECracks.h>
#include <Modes/SECrawlerMode.h>
#include <Modes/SEFlySwarm.h>
#include <Modes/SELiquid.h>
#include <Modes/SESpider.h>
#include <Modes/SETogether.h>

std::unique_ptr<SEMode> SETogether::MakeMode( int _iMode, uint32 _uiSeed )
{
	switch ( _iMode )
	{
	case eSECreature_Spiders:
	{
		std::unique_ptr<SECrawlerMode<SESpider>> pSpiders = std::make_unique<SECrawlerMode<SESpider>>();
		pSpiders->Initialize( _uiSeed );
		return pSpiders;
	}
	case eSECreature_Cockroaches:
	{
		std::unique_ptr<SECrawlerMode<SECockroach>> pCockroaches = std::make_unique<SECrawlerMode<SECockroach>>();
		pCockroaches->Initialize( _uiSeed );
		return pCockroaches;
	}
	case eSECreature_Flies:
	{
		std::unique_ptr<SEFlySwarm> pFlies = std::make_unique<SEFlySwarm>();
		pFlies->Initialize( _uiSeed );
		return pFlies;
	}
	case eSECreature_Blood:
	case eSECreature_Rain:
	{
		std::unique_ptr<SELiquid> pLiquid = std::make_unique<SELiquid>();
		pLiquid->Initialize( _uiSeed, _iMode == eSECreature_Rain );
		return pLiquid;
	}
	case eSECreature_Cracks:
	{
		std::unique_ptr<SECracks> pCracks = std::make_unique<SECracks>();
		pCracks->Initialize( _uiSeed );
		return pCracks;
	}
	case eSEBugsMode_Together:
	{
		std::unique_ptr<SETogether> pTogether = std::make_unique<SETogether>();
		pTogether->Initialize( _uiSeed );
		return pTogether;
	}
	default:
	{
		std::unique_ptr<SEAntColony> pAnts = std::make_unique<SEAntColony>();
		pAnts->Initialize( _uiSeed );
		return pAnts;
	}
	}
}

void SETogether::Initialize( uint32 _uiSeed )
{
	for ( int i = 0; i < eSECreature_BugCount; ++i )
	{
		m_Parts[ i ] = MakeMode( i, _uiSeed + 100u * i );
	}
}

void SETogether::Update( const SEModeContext* _pContext )
{
	SEModeContext Context = *_pContext;
	Context.m_pWildlife = &m_Wildlife;
	for ( int i = 0; i < eSECreature_BugCount; ++i )
	{
		Context.m_pSettings = &_pContext->m_pAllSettings->m_Creatures[ i ];
		if ( i == eSECreature_Spiders )
		{
			m_Wildlife.m_Spiders.clear();
		}
		m_Parts[ i ]->Update( &Context );
	}
}

void SETogether::Draw( SECanvas* _pCanvas ) const
{
	// small ones first, the spiders over what crawls, and what flies over everything
	m_Parts[ eSECreature_Ants ]->Draw( _pCanvas );
	m_Parts[ eSECreature_Cockroaches ]->Draw( _pCanvas );
	m_Parts[ eSECreature_Spiders ]->Draw( _pCanvas );
	m_Parts[ eSECreature_Flies ]->Draw( _pCanvas );
}
