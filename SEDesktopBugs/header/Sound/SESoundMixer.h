// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <mutex>
#include <vector>
#include <Core/SERandom.h>
#include <Sound/SEPlaySoundDesc.h>
#include <Sound/SESoundMaker.h>

/// Mixes what SESoundMaker makes into one stereo stream, for systems that only take that. Windows has XAudio2 for it.
/// Render belongs to the thread that feeds the speakers, everything else to the bugs' thread.
class SESoundMixer
{
public:
	/// _iRate is that of the stream, in samples per second
	void Initialize( int _iRate );
	/// percent
	void SetVolume( int _iVolume );
	/// the same sound several times at once is only heard once
	void Play( const SEPlaySoundDesc* _pDesc );
	/// has to be asked for in every frame; what different creatures ask for adds up
	void AddLoop( int _iLoop, float _fVolume );
	void SetLoopPitch( int _iLoop, float _fPitch );
	/// once a frame, after everything has asked
	void Update( float _fDeltaTime );

	/// false once it has been quiet for longer than the longest sound, when the speakers may as well stop
	bool IsNeeded() const
	{
		return m_fQuietTime < 3.0f;
	}

	/// left and right take turns; from -1 to 1
	void Render( float* _pSamples, int _iFrames );

private:
	static constexpr int s_iVoices = 20;

	struct SEVoice
	{
		/// null when it is free
		const std::vector<float>* m_pSound = nullptr;
		double m_fPosition = 0.0;
		double m_fStep = 1.0;
		float m_fLeft = 0.0f;
		float m_fRight = 0.0f;
	};

	struct SELoop
	{
		float m_fWanted = 0.0f;
		float m_fVolume = 0.0f;
		float m_fPitch = 1.0f;
	};

	/// what the bugs' thread hands over
	struct SEOrders
	{
		std::vector<SEVoice> m_NewVoices;
		float m_fLoopVolumes[ eSESoundLoop_Count ] = {};
		float m_fLoopPitches[ eSESoundLoop_Count ] = {};
		float m_fVolume = 0.0f;
	};

	/// between two samples; _bLoops goes on from the end to the beginning
	static float GetSample( const std::vector<float>* _pSound, double _fPosition, bool _bLoops );
	void TakeOrders();

	std::vector<float> m_Sounds[ eSESound_Count ];
	std::vector<float> m_LoopSounds[ eSESoundLoop_Count ];
	/// samples of a sound for each one of the stream
	double m_fRateStep = 1.0;

	/// only for the bugs' thread
	SELoop m_Loops[ eSESoundLoop_Count ];
	/// seconds until each sound may be heard again
	float m_fTooSoon[ eSESound_Count ] = {};
	SERandom m_Random;
	int m_iVolume = 0;
	float m_fQuietTime = 3.0f;

	std::mutex m_OrdersMutex;
	SEOrders m_Orders;

	/// only for Render
	SEVoice m_Voices[ s_iVoices ];
	double m_fLoopPositions[ eSESoundLoop_Count ] = {};
	float m_fLoopVolumes[ eSESoundLoop_Count ] = {};
	float m_fLoopTargets[ eSESoundLoop_Count ] = {};
	float m_fLoopPitches[ eSESoundLoop_Count ] = {};
	float m_fVolume = 0.0f;
	float m_fTargetVolume = 0.0f;
};
