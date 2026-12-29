// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <Sound/SESoundMixer.h>

/// Plays what SESoundMaker makes, through PulseAudio or PipeWire in its place. Silent when there is neither.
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
	void ThreadMain();

	SESoundMixer m_Mixer;
	std::thread m_Thread;
	std::mutex m_Mutex;
	std::condition_variable m_WakeUp;
	/// both change under the mutex, so that no wake-up gets lost
	std::atomic<bool> m_bNeeded = false;
	std::atomic<bool> m_bStop = false;
};
