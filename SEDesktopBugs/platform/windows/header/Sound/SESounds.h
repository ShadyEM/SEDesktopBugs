// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERandom.h>
#include <Sound/SEPlaySoundDesc.h>
#include <Sound/SESoundMaker.h>

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;

/// Plays what SESoundMaker makes. Silent when the computer has nothing to play it on.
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
	static constexpr int s_iVoices = 20;

	struct SELoop
	{
		IXAudio2SourceVoice* m_pVoice = nullptr;
		float m_fWanted = 0.0f;
		float m_fVolume = 0.0f;
		bool m_bPlaying = false;
	};

	IXAudio2SourceVoice* MakeVoice() const;
	void WakeUp();

	IXAudio2* m_pEngine = nullptr;
	IXAudio2MasteringVoice* m_pOutput = nullptr;
	IXAudio2SourceVoice* m_pVoices[ s_iVoices ] = {};
	SELoop m_Loops[ eSESoundLoop_Count ];
	std::vector<float> m_Sounds[ eSESound_Count ];
	std::vector<float> m_LoopSounds[ eSESoundLoop_Count ];
	/// seconds until each sound may be heard again
	float m_fTooSoon[ eSESound_Count ] = {};
	SERandom m_Random;
	int m_iVolume = 0;
	int m_iChannels = 2;
	float m_fQuietTime = 0.0f;
	bool m_bAwake = false;
};
