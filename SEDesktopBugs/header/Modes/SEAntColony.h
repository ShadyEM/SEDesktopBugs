// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <memory>
#include <vector>
#include <Core/SERandom.h>
#include <Modes/SEAnt.h>
#include <Modes/SECrowd.h>
#include <Modes/SEMode.h>

/// The ants mode: keeps as many ants as the settings ask for, and what they do together.
class SEAntColony : public SEMode
{
public:
	void Initialize( uint32 _uiSeed );
	void Update( const SEModeContext* _pContext ) override;
	void Draw( SECanvas* _pCanvas ) const override;

private:
	/// ants that walk behind one another
	static constexpr size_t s_uiLineLength = 14;

	void ReplaceCaught( const SEModeContext* _pContext );
	/// what the user's tool hits is dead
	void Suffer( const SEModeContext* _pContext );
	void Replace( const SEModeContext* _pContext, size_t _uiIndex );
	void MatchCount( const SEModeContext* _pContext );

	std::vector<std::unique_ptr<SEAnt>> m_Ants;
	SEBodySprites m_Sprites;
	SERandom m_Random;
	SECrowd m_Crowd;
};
