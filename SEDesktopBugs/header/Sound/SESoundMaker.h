// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SETypes.h>

enum eSESound : int
{
	eSESound_Swing,
	eSESound_Hammer,
	eSESound_Crack,
	eSESound_Shatter,
	eSESound_Squish,
	eSESound_Splat,
	eSESound_Drip,
	eSESound_Zap,
	eSESound_Count
};

/// Goes on for as long as something asks for it.
enum eSESoundLoop : int
{
	eSESoundLoop_Drill,
	eSESoundLoop_Grind,
	eSESoundLoop_Flies,
	eSESoundLoop_Rain,
	eSESoundLoop_Scurry,
	eSESoundLoop_Buzz,
	eSESoundLoop_Count
};

/// Works sounds out from noise and sine waves, so that the app needs no sound files. Mono, from -1 to 1.
namespace SESoundMaker
{
	static constexpr int s_iRate = 44100;

	void Make( int _iSound, std::vector<float>* _pSamples );
	/// the end runs on into the beginning
	void MakeLoop( int _iLoop, std::vector<float>* _pSamples );
}
