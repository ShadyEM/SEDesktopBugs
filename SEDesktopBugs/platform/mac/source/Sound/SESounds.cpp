// Copyright Split-E, LLC. All Rights Reserved.
#include <Sound/SESounds.h>

SESounds::~SESounds()
{
	if ( m_pQueue != nullptr )
	{
		// what was asked for before comes first
		dispatch_sync_f( m_pQueue, this, []( void* _pUser )
		{
			const AudioUnit pOutput = static_cast<SESounds*>( _pUser )->m_pOutput;
			AudioOutputUnitStop( pOutput );
			AudioUnitUninitialize( pOutput );
			AudioComponentInstanceDispose( pOutput );
		} );
		dispatch_release( m_pQueue );
	}
}

void SESounds::Initialize()
{
	m_Mixer.Initialize( SESoundMaker::s_iRate );
	AudioComponentDescription Wanted = {};
	Wanted.componentType = kAudioUnitType_Output;
	// goes along when the user changes to other speakers
	Wanted.componentSubType = kAudioUnitSubType_DefaultOutput;
	Wanted.componentManufacturer = kAudioUnitManufacturer_Apple;
	const AudioComponent pComponent = AudioComponentFindNext( nullptr, &Wanted );
	AudioUnit pOutput = nullptr;
	if ( pComponent == nullptr || AudioComponentInstanceNew( pComponent, &pOutput ) != noErr )
	{
		return;
	}

	AudioStreamBasicDescription Format = {};
	Format.mFormatID = kAudioFormatLinearPCM;
	Format.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
	Format.mSampleRate = SESoundMaker::s_iRate;
	Format.mChannelsPerFrame = 2;
	Format.mBitsPerChannel = 32;
	Format.mFramesPerPacket = 1;
	Format.mBytesPerFrame = 2 * sizeof( float );
	Format.mBytesPerPacket = Format.mBytesPerFrame;
	const AURenderCallbackStruct Callback = { Render, this };
	if ( AudioUnitSetProperty( pOutput, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &Format, sizeof( Format ) ) != noErr
		|| AudioUnitSetProperty( pOutput, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &Callback, sizeof( Callback ) ) != noErr
		|| AudioUnitInitialize( pOutput ) != noErr )
	{
		AudioComponentInstanceDispose( pOutput );
		return;
	}
	m_pOutput = pOutput;
	m_pQueue = dispatch_queue_create( "SESounds", DISPATCH_QUEUE_SERIAL );
}

OSStatus SESounds::Render( void* _pUser, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 _uiFrames, AudioBufferList* _pBuffers )
{
	static_cast<SESounds*>( _pUser )->m_Mixer.Render( static_cast<float*>( _pBuffers->mBuffers[ 0 ].mData ), static_cast<int>( _uiFrames ) );
	return noErr;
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
	if ( m_pOutput == nullptr || m_Mixer.IsNeeded() == m_bAwake )
	{
		return;
	}
	m_bAwake = !m_bAwake;
	dispatch_async_f( m_pQueue, m_pOutput, m_bAwake ? []( void* _pOutput )
	{
		AudioOutputUnitStart( static_cast<AudioUnit>( _pOutput ) );
	} : []( void* _pOutput )
	{
		AudioOutputUnitStop( static_cast<AudioUnit>( _pOutput ) );
	} );
}
