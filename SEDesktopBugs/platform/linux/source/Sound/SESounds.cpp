// Copyright Split-E, LLC. All Rights Reserved.
#include <chrono>
#include <pulse/simple.h>
#include <Sound/SESounds.h>

SESounds::~SESounds()
{
	if ( m_Thread.joinable() )
	{
		{
			const std::lock_guard<std::mutex> Lock( m_Mutex );
			m_bStop = true;
		}
		m_WakeUp.notify_all();
		m_Thread.join();
	}
}

void SESounds::Initialize()
{
	m_Mixer.Initialize( SESoundMaker::s_iRate );
	m_Thread = std::thread( &SESounds::ThreadMain, this );
}

void SESounds::ThreadMain()
{
	static constexpr int s_iFrames = SESoundMaker::s_iRate / 100;
	static constexpr uint32_t s_uiFrameSize = 2 * sizeof( float );
	pa_sample_spec Format = {};
	Format.format = PA_SAMPLE_FLOAT32NE;
	Format.rate = SESoundMaker::s_iRate;
	Format.channels = 2;
	// a hammer has to be heard when it hits
	pa_buffer_attr Buffer = {};
	Buffer.maxlength = static_cast<uint32_t>( -1 );
	Buffer.tlength = 5 * s_iFrames * s_uiFrameSize;
	Buffer.prebuf = static_cast<uint32_t>( -1 );
	Buffer.minreq = static_cast<uint32_t>( -1 );
	Buffer.fragsize = static_cast<uint32_t>( -1 );

	while ( !m_bStop )
	{
		{
			std::unique_lock<std::mutex> Lock( m_Mutex );
			m_WakeUp.wait( Lock, [ this ]() { return m_bNeeded || m_bStop; } );
		}
		pa_simple* pStream = m_bStop ? nullptr : pa_simple_new( nullptr, "SE Desktop Bugs", PA_STREAM_PLAYBACK, nullptr, "Bugs", &Format, nullptr, &Buffer, nullptr );
		float fSamples[ 2 * s_iFrames ];
		bool bPlaying = pStream != nullptr;
		while ( bPlaying && m_bNeeded && !m_bStop )
		{
			m_Mixer.Render( fSamples, s_iFrames );
			// waits for the speakers
			bPlaying = pa_simple_write( pStream, fSamples, sizeof( fSamples ), nullptr ) >= 0;
		}
		if ( pStream != nullptr )
		{
			pa_simple_free( pStream );
		}
		if ( !bPlaying )
		{
			std::unique_lock<std::mutex> Lock( m_Mutex );
			m_WakeUp.wait_for( Lock, std::chrono::seconds( 2 ), [ this ]() { return m_bStop.load(); } );
		}
	}
}

void SESounds::SetVolume( int _iVolume )
{
	m_Mixer.SetVolume( _iVolume );
}

void SESounds::Play( const SEPlaySoundDesc* _pDesc )
{
	m_Mixer.Play( _pDesc );
}

void SESounds::AddLoop( int _iLoop, float _fVolume )
{
	m_Mixer.AddLoop( _iLoop, _fVolume );
}

void SESounds::SetLoopPitch( int _iLoop, float _fPitch )
{
	m_Mixer.SetLoopPitch( _iLoop, _fPitch );
}

void SESounds::Update( float _fDeltaTime )
{
	m_Mixer.Update( _fDeltaTime );
	const bool bNeeded = m_Mixer.IsNeeded();
	if ( bNeeded != m_bNeeded )
	{
		{
			const std::lock_guard<std::mutex> Lock( m_Mutex );
			m_bNeeded = bNeeded;
		}
		m_WakeUp.notify_all();
	}
}
