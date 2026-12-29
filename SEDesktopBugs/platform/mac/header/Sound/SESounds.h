// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <AudioToolbox/AudioToolbox.h>
#include <dispatch/dispatch.h>
#include <Sound/SESoundMixer.h>

/// Plays what SESoundMaker makes, on whatever the user listens to. Silent when the computer has nothing to play it on.
class SESounds
{
public:
	SESounds() = default;
	~SESounds();
	SESounds( const SESounds& ) = delete;
	SESounds& operator=( const SESounds& ) = delete;

	void Initialize();
	/// percent; 0 does no work at all
	void SetVolume( int _iVolume );
	/// the same sound several times at once is only heard once
	void Play( const SEPlaySoundDesc* _pDesc );
	/// has to be asked for in every frame; what different creatures ask for adds up
	void AddLoop( int _iLoop, float _fVolume );
	void SetLoopPitch( int _iLoop, float _fPitch );
	/// once a frame, after everything has asked
	void Update( float _fDeltaTime );

private:
	static OSStatus Render( void* _pUser, AudioUnitRenderActionFlags* _pFlags, const AudioTimeStamp* _pTime, UInt32 _uiBus, UInt32 _uiFrames, AudioBufferList* _pBuffers );

	SESoundMixer m_Mixer;
	/// null when there is nothing to play on
	AudioUnit m_pOutput = nullptr;
	/// starting and stopping the speakers takes longer than a frame
	dispatch_queue_t m_pQueue = nullptr;
	bool m_bAwake = false;
};
