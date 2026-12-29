// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SECrawlerMode.h>
#include <Modes/SEFly.h>

/// Flies that spiders can catch while they sit.
class SEFlySwarm : public SECrawlerMode<SEFly>
{
public:
	void Update( const SEModeContext* _pContext ) override;

private:
	void ReplaceCaught( const SEModeContext* _pContext );
};
