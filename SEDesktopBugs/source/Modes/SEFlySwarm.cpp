// Copyright Split-E, LLC. All Rights Reserved.
#include <cmath>
#include <Modes/SEFlySwarm.h>
#include <Sound/SESounds.h>

void SEFlySwarm::Update( const SEModeContext* _pContext )
{
	SEWildlife* pWildlife = _pContext->m_pWildlife;
	if ( pWildlife != nullptr )
	{
		ReplaceCaught( _pContext );
	}
	SECrawlerMode<SEFly>::Update( _pContext );
	if ( _pContext->m_pSounds != nullptr )
	{
		int iFlying = 0;
		for ( const std::unique_ptr<SEFly>& pFly : m_Crawlers )
		{
			iFlying += pFly->IsFlying() ? 1 : 0;
		}
		_pContext->m_pSounds->AddLoop( eSESoundLoop_Flies, 0.22f * std::sqrt( static_cast<float>( iFlying ) ) );
	}
	if ( pWildlife != nullptr )
	{
		// out of anyone's reach, but still in its place in the list
		static constexpr SEVec2 s_vInTheAir = { -1.0e6f, -1.0e6f };
		pWildlife->m_Flies.m_Places.clear();
		for ( const std::unique_ptr<SEFly>& pFly : m_Crawlers )
		{
			pWildlife->m_Flies.m_Places.push_back( pFly->IsFlying() ? s_vInTheAir : pFly->GetPosition() );
		}
	}
}

void SEFlySwarm::ReplaceCaught( const SEModeContext* _pContext )
{
	for ( const size_t uiCaught : _pContext->m_pWildlife->m_Flies.m_Caught )
	{
		if ( uiCaught < m_Crawlers.size() )
		{
			Replace( _pContext, uiCaught );
		}
	}
	_pContext->m_pWildlife->m_Flies.m_Caught.clear();
}
