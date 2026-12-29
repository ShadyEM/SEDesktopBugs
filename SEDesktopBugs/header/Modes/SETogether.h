// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <Modes/SEMode.h>

/// Every kind of bug at once, each with its own settings. Spiders hunt the ants, and the ants know it.
class SETogether : public SEMode
{
public:
	/// the mode for an eSECreature or an eSEBugsMode
	static std::unique_ptr<SEMode> MakeMode( int _iMode, uint32 _uiSeed );

	void Initialize( uint32 _uiSeed );
	void Update( const SEModeContext* _pContext ) override;
	void Draw( SECanvas* _pCanvas ) const override;

private:
	std::unique_ptr<SEMode> m_Parts[ eSECreature_BugCount ];
	SEWildlife m_Wildlife;
};
