// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Core/SETypes.h>

class SERandom
{
public:
	void Seed( uint32 _uiSeed )
	{
		// scrambled, so that seeds close together do not start out alike; xorshift never leaves zero
		const uint32 uiMixed = ( _uiSeed ^ ( _uiSeed >> 16 ) ) * 0x45D9F3Bu;
		m_uiState = uiMixed != 0 ? uiMixed : 0x9E3779B9u;
	}

	uint32 Next()
	{
		m_uiState ^= m_uiState << 13;
		m_uiState ^= m_uiState >> 17;
		m_uiState ^= m_uiState << 5;
		return m_uiState;
	}

	float Range( float _fMin, float _fMax )
	{
		return _fMin + ( _fMax - _fMin ) * static_cast<float>( Next() >> 8 ) / 16777216.0f;
	}

private:
	uint32 m_uiState = 0x9E3779B9u;
};
