// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <windows.h>
#include <xaudio2.h>
#include <Sound/SESounds.h>

SESounds::~SESounds()
{
	if ( m_pEngine != nullptr )
	{
		// takes the voices with it
		m_pEngine->Release();
	}
}

void SESounds::Initialize()
{
	if ( FAILED( XAudio2Create( &m_pEngine, 0, XAUDIO2_DEFAULT_PROCESSOR ) ) )
	{
		m_pEngine = nullptr;
		return;
	}
	if ( FAILED( m_pEngine->CreateMasteringVoice( &m_pOutput ) ) )
	{
		m_pEngine->Release();
		m_pEngine = nullptr;
		return;
	}
	XAUDIO2_VOICE_DETAILS Details = {};
	m_pOutput->GetVoiceDetails( &Details );
	m_iChannels = static_cast<int>( Details.InputChannels );

	for ( int i = 0; i < eSESound_Count; ++i )
	{
		SESoundMaker::Make( i, &m_Sounds[ i ] );
	}
	for ( IXAudio2SourceVoice*& pVoice : m_pVoices )
	{
		pVoice = MakeVoice();
	}
	for ( int i = 0; i < eSESoundLoop_Count; ++i )
	{
		SESoundMaker::MakeLoop( i, &m_LoopSounds[ i ] );
		m_Loops[ i ].m_pVoice = MakeVoice();
		if ( m_Loops[ i ].m_pVoice != nullptr )
		{
			XAUDIO2_BUFFER Buffer = {};
			Buffer.AudioBytes = static_cast<UINT32>( m_LoopSounds[ i ].size() * sizeof( float ) );
			Buffer.pAudioData = reinterpret_cast<const BYTE*>( m_LoopSounds[ i ].data() );
			Buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
			m_Loops[ i ].m_pVoice->SubmitSourceBuffer( &Buffer );
			m_Loops[ i ].m_pVoice->SetVolume( 0.0f );
		}
	}
	m_pEngine->StopEngine();
}

IXAudio2SourceVoice* SESounds::MakeVoice() const
{
	WAVEFORMATEX Format = {};
	Format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
	Format.nChannels = 1;
	Format.nSamplesPerSec = SESoundMaker::s_iRate;
	Format.wBitsPerSample = 32;
	Format.nBlockAlign = 4;
	Format.nAvgBytesPerSec = 4 * Format.nSamplesPerSec;
	IXAudio2SourceVoice* pVoice = nullptr;
	return SUCCEEDED( m_pEngine->CreateSourceVoice( &pVoice, &Format ) ) ? pVoice : nullptr;
}

void SESounds::SetVolume( int _iVolume )
{
	if ( m_pEngine != nullptr && m_iVolume != _iVolume )
	{
		m_iVolume = _iVolume;
		// ears hear in steps like these
		const float fVolume = _iVolume / 100.0f;
		m_pOutput->SetVolume( fVolume * fVolume );
	}
}

void SESounds::WakeUp()
{
	m_fQuietTime = 0.0f;
	if ( !m_bAwake )
	{
		m_bAwake = SUCCEEDED( m_pEngine->StartEngine() );
	}
}

void SESounds::Play( const SEPlaySoundDesc* _pDesc )
{
	if ( m_pEngine == nullptr || m_iVolume == 0 || m_fTooSoon[ _pDesc->m_iSound ] > 0.0f )
	{
		return;
	}
	for ( IXAudio2SourceVoice* pVoice : m_pVoices )
	{
		XAUDIO2_VOICE_STATE State = {};
		if ( pVoice != nullptr )
		{
			pVoice->GetState( &State, XAUDIO2_VOICE_NOSAMPLESPLAYED );
		}
		if ( pVoice == nullptr || State.BuffersQueued > 0 )
		{
			continue;
		}
		WakeUp();
		m_fTooSoon[ _pDesc->m_iSound ] = 0.05f;
		const std::vector<float>* pSound = &m_Sounds[ _pDesc->m_iSound ];
		XAUDIO2_BUFFER Buffer = {};
		Buffer.Flags = XAUDIO2_END_OF_STREAM;
		Buffer.AudioBytes = static_cast<UINT32>( pSound->size() * sizeof( float ) );
		Buffer.pAudioData = reinterpret_cast<const BYTE*>( pSound->data() );
		// never quite the same twice
		pVoice->SetFrequencyRatio( std::clamp( _pDesc->m_fPitch * m_Random.Range( 0.92f, 1.08f ), 0.51f, 1.99f ) );
		pVoice->SetVolume( std::clamp( _pDesc->m_fVolume, 0.0f, 1.0f ) );
		if ( m_iChannels >= 2 && m_iChannels <= 8 )
		{
			const float fPan = 0.7f * std::clamp( _pDesc->m_fPan, -1.0f, 1.0f );
			const float fLevels[ 8 ] = { std::sqrt( 0.5f * ( 1.0f - fPan ) ), std::sqrt( 0.5f * ( 1.0f + fPan ) ) };
			pVoice->SetOutputMatrix( m_pOutput, 1, static_cast<UINT32>( m_iChannels ), fLevels );
		}
		pVoice->SubmitSourceBuffer( &Buffer );
		pVoice->Start();
		return;
	}
}

void SESounds::AddLoop( int _iLoop, float _fVolume )
{
	m_Loops[ _iLoop ].m_fWanted += _fVolume;
}

void SESounds::SetLoopPitch( int _iLoop, float _fPitch )
{
	if ( m_Loops[ _iLoop ].m_pVoice != nullptr )
	{
		m_Loops[ _iLoop ].m_pVoice->SetFrequencyRatio( std::clamp( _fPitch, 0.51f, 1.99f ) );
	}
}

void SESounds::Update( float _fDeltaTime )
{
	if ( m_pEngine == nullptr )
	{
		return;
	}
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
		if ( Loop.m_pVoice == nullptr )
		{
			continue;
		}
		const bool bPlay = Loop.m_fVolume > 0.002f;
		if ( bPlay )
		{
			WakeUp();
			Loop.m_pVoice->SetVolume( Loop.m_fVolume );
		}
		if ( bPlay != Loop.m_bPlaying )
		{
			Loop.m_bPlaying = bPlay;
			bPlay ? Loop.m_pVoice->Start() : Loop.m_pVoice->Stop();
		}
	}
	// longer than the longest sound
	if ( m_bAwake && m_fQuietTime > 3.0f )
	{
		m_pEngine->StopEngine();
		m_bAwake = false;
	}
}
