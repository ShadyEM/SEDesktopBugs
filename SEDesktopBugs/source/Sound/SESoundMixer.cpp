// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Sound/SESoundMixer.h>

void SESoundMixer::Initialize( int _iRate )
{
	m_fRateStep = static_cast<double>( SESoundMaker::s_iRate ) / _iRate;
	for ( int i = 0; i < eSESound_Count; ++i )
	{
		SESoundMaker::Make( i, &m_Sounds[ i ] );
	}
	for ( int i = 0; i < eSESoundLoop_Count; ++i )
	{
		SESoundMaker::MakeLoop( i, &m_LoopSounds[ i ] );
	}
	// so that Render never has to wait for memory
	m_Orders.m_NewVoices.reserve( s_iVoices );
}

void SESoundMixer::SetVolume( int _iVolume )
{
	m_iVolume = _iVolume;
}

void SESoundMixer::Play( const SEPlaySoundDesc* _pDesc )
{
	if ( m_iVolume == 0 || m_fTooSoon[ _pDesc->m_iSound ] > 0.0f )
	{
		return;
	}
	m_fTooSoon[ _pDesc->m_iSound ] = 0.05f;
	m_fQuietTime = 0.0f;
	const float fVolume = std::clamp( _pDesc->m_fVolume, 0.0f, 1.0f );
	const float fPan = 0.7f * std::clamp( _pDesc->m_fPan, -1.0f, 1.0f );
	SEVoice Voice;
	Voice.m_pSound = &m_Sounds[ _pDesc->m_iSound ];
	// never quite the same twice
	Voice.m_fStep = m_fRateStep * std::clamp( _pDesc->m_fPitch * m_Random.Range( 0.92f, 1.08f ), 0.51f, 1.99f );
	Voice.m_fLeft = fVolume * std::sqrt( 0.5f * ( 1.0f - fPan ) );
	Voice.m_fRight = fVolume * std::sqrt( 0.5f * ( 1.0f + fPan ) );
	const std::lock_guard<std::mutex> Lock( m_OrdersMutex );
	if ( m_Orders.m_NewVoices.size() < s_iVoices )
	{
		m_Orders.m_NewVoices.push_back( Voice );
	}
}

void SESoundMixer::AddLoop( int _iLoop, float _fVolume )
{
	m_Loops[ _iLoop ].m_fWanted += _fVolume;
}

void SESoundMixer::SetLoopPitch( int _iLoop, float _fPitch )
{
	m_Loops[ _iLoop ].m_fPitch = std::clamp( _fPitch, 0.51f, 1.99f );
}

void SESoundMixer::Update( float _fDeltaTime )
{
	for ( float& fTooSoon : m_fTooSoon )
	{
		fTooSoon -= _fDeltaTime;
	}
	m_fQuietTime += _fDeltaTime;
	for ( SELoop& Loop : m_Loops )
	{
		const float fWanted = m_iVolume > 0 ? (std::min)( 1.0f, Loop.m_fWanted ) : 0.0f;
		Loop.m_fWanted = 0.0f;
		Loop.m_fVolume += ( fWanted - Loop.m_fVolume ) * (std::min)( 1.0f, 14.0f * _fDeltaTime );
		m_fQuietTime = Loop.m_fVolume > 0.002f ? 0.0f : m_fQuietTime;
	}

	const std::lock_guard<std::mutex> Lock( m_OrdersMutex );
	for ( int i = 0; i < eSESoundLoop_Count; ++i )
	{
		m_Orders.m_fLoopVolumes[ i ] = m_Loops[ i ].m_fVolume > 0.002f ? m_Loops[ i ].m_fVolume : 0.0f;
		m_Orders.m_fLoopPitches[ i ] = m_Loops[ i ].m_fPitch;
	}
	// ears hear in steps like these
	const float fVolume = m_iVolume / 100.0f;
	m_Orders.m_fVolume = fVolume * fVolume;
}

float SESoundMixer::GetSample( const std::vector<float>* _pSound, double _fPosition, bool _bLoops )
{
	const size_t uiSample = static_cast<size_t>( _fPosition );
	const size_t uiNext = uiSample + 1 < _pSound->size() ? uiSample + 1 : _bLoops ? 0 : uiSample;
	const float fPart = static_cast<float>( _fPosition - static_cast<double>( uiSample ) );
	return ( *_pSound )[ uiSample ] * ( 1.0f - fPart ) + ( *_pSound )[ uiNext ] * fPart;
}

void SESoundMixer::TakeOrders()
{
	// a late sound is better than a gap in all of them
	const std::unique_lock<std::mutex> Lock( m_OrdersMutex, std::try_to_lock );
	if ( !Lock.owns_lock() )
	{
		return;
	}
	for ( const SEVoice& New : m_Orders.m_NewVoices )
	{
		for ( SEVoice& Voice : m_Voices )
		{
			if ( Voice.m_pSound == nullptr )
			{
				Voice = New;
				break;
			}
		}
	}
	m_Orders.m_NewVoices.clear();
	std::copy_n( m_Orders.m_fLoopVolumes, static_cast<int>( eSESoundLoop_Count ), m_fLoopTargets );
	std::copy_n( m_Orders.m_fLoopPitches, static_cast<int>( eSESoundLoop_Count ), m_fLoopPitches );
	m_fTargetVolume = m_Orders.m_fVolume;
}

void SESoundMixer::Render( float* _pSamples, int _iFrames )
{
	std::fill_n( _pSamples, 2 * _iFrames, 0.0f );
	if ( _iFrames <= 0 )
	{
		return;
	}
	TakeOrders();
	for ( SEVoice& Voice : m_Voices )
	{
		for ( int i = 0; i < _iFrames && Voice.m_pSound != nullptr; ++i )
		{
			if ( Voice.m_fPosition >= static_cast<double>( Voice.m_pSound->size() ) )
			{
				Voice.m_pSound = nullptr;
				break;
			}
			const float fSample = GetSample( Voice.m_pSound, Voice.m_fPosition, false );
			_pSamples[ 2 * i ] += fSample * Voice.m_fLeft;
			_pSamples[ 2 * i + 1 ] += fSample * Voice.m_fRight;
			Voice.m_fPosition += Voice.m_fStep;
		}
	}
	for ( int iLoop = 0; iLoop < eSESoundLoop_Count; ++iLoop )
	{
		const std::vector<float>* pSound = &m_LoopSounds[ iLoop ];
		float fVolume = m_fLoopVolumes[ iLoop ];
		m_fLoopVolumes[ iLoop ] = m_fLoopTargets[ iLoop ];
		if ( pSound->empty() || ( fVolume == 0.0f && m_fLoopTargets[ iLoop ] == 0.0f ) )
		{
			continue;
		}
		// gradually, or every frame of the bugs would be heard as a click
		const float fChange = ( m_fLoopTargets[ iLoop ] - fVolume ) / _iFrames;
		double fPosition = m_fLoopPositions[ iLoop ];
		for ( int i = 0; i < _iFrames; ++i )
		{
			fVolume += fChange;
			// as loud on each side as a sound from the middle
			const float fSample = GetSample( pSound, fPosition, true ) * fVolume * 0.70710678f;
			_pSamples[ 2 * i ] += fSample;
			_pSamples[ 2 * i + 1 ] += fSample;
			fPosition = std::fmod( fPosition + m_fRateStep * m_fLoopPitches[ iLoop ], static_cast<double>( pSound->size() ) );
		}
		m_fLoopPositions[ iLoop ] = fPosition;
	}
	const float fChange = ( m_fTargetVolume - m_fVolume ) / _iFrames;
	for ( int i = 0; i < _iFrames; ++i )
	{
		m_fVolume += fChange;
		_pSamples[ 2 * i ] = std::clamp( _pSamples[ 2 * i ] * m_fVolume, -1.0f, 1.0f );
		_pSamples[ 2 * i + 1 ] = std::clamp( _pSamples[ 2 * i + 1 ] * m_fVolume, -1.0f, 1.0f );
	}
	m_fVolume = m_fTargetVolume;
}
