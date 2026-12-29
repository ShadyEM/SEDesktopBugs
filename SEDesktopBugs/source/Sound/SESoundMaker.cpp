// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Core/SERandom.h>
#include <Sound/SESoundMaker.h>

namespace SESoundMakerTools
{
	static constexpr float s_fTwoPi = 6.28318531f;
	static constexpr float s_fStep = 1.0f / SESoundMaker::s_iRate;

	/// Lets through what is around one frequency, and separately what is below it.
	struct SEFilter
	{
		float m_fLow = 0.0f;
		float m_fBand = 0.0f;

		void Step( float _fInput, float _fFrequency, float _fResonance )
		{
			const float fF = 2.0f * std::sin( 0.5f * s_fTwoPi * (std::min)( _fFrequency, 7000.0f ) * s_fStep );
			m_fLow += fF * m_fBand;
			m_fBand += fF * ( _fInput - m_fLow - m_fBand / _fResonance );
		}
	};

	/// A sine that dies away.
	struct SEPing
	{
		float m_fStart = 0.0f;
		float m_fFrequency = 440.0f;
		/// how many times a second it shrinks to about a third
		float m_fDecay = 20.0f;
		float m_fVolume = 1.0f;
	};

	static void AddPing( std::vector<float>* _pSamples, const SEPing* _pPing )
	{
		const size_t uiFirst = static_cast<size_t>( _pPing->m_fStart / s_fStep );
		const size_t uiCount = static_cast<size_t>( 7.0f / _pPing->m_fDecay / s_fStep );
		for ( size_t i = 0; i < uiCount && uiFirst + i < _pSamples->size(); ++i )
		{
			const float fTime = i * s_fStep;
			// a few samples to start, or it clicks
			const float fAttack = (std::min)( 1.0f, i / 24.0f );
			( *_pSamples )[ uiFirst + i ] += _pPing->m_fVolume * fAttack * std::exp( -_pPing->m_fDecay * fTime ) * std::sin( s_fTwoPi * _pPing->m_fFrequency * fTime );
		}
	}

	/// as loud as _fPeak at its loudest, and silent at the very end
	static void Finish( std::vector<float>* _pSamples, float _fPeak )
	{
		float fLoudest = 0.0001f;
		for ( const float fSample : *_pSamples )
		{
			fLoudest = (std::max)( fLoudest, std::fabs( fSample ) );
		}
		const size_t uiCount = _pSamples->size();
		for ( size_t i = 0; i < uiCount; ++i )
		{
			const float fEnd = (std::min)( 1.0f, static_cast<float>( uiCount - 1 - i ) / 400.0f );
			( *_pSamples )[ i ] *= fEnd * _fPeak / fLoudest;
		}
	}

	/// takes the extra samples at the end and blends them into the beginning
	static void CloseLoop( std::vector<float>* _pSamples, size_t _uiExtra )
	{
		const size_t uiCount = _pSamples->size() - _uiExtra;
		for ( size_t i = 0; i < _uiExtra; ++i )
		{
			// equal power, because the two are unrelated noise
			const float fIn = std::sin( 0.25f * s_fTwoPi * i / _uiExtra );
			const float fOut = std::cos( 0.25f * s_fTwoPi * i / _uiExtra );
			( *_pSamples )[ i ] = ( *_pSamples )[ i ] * fIn + ( *_pSamples )[ uiCount + i ] * fOut;
		}
		_pSamples->resize( uiCount );
	}

	static void Normalize( std::vector<float>* _pSamples, float _fPeak )
	{
		float fLoudest = 0.0001f;
		for ( const float fSample : *_pSamples )
		{
			fLoudest = (std::max)( fLoudest, std::fabs( fSample ) );
		}
		for ( float& fSample : *_pSamples )
		{
			fSample *= _fPeak / fLoudest;
		}
	}

	/// many short clicks, each through a filter of its own: breaking, crunching, scurrying
	struct SEClicksDesc
	{
		int m_iCount = 10;
		float m_fLength = 0.1f;
		/// above 1 crowds them at the beginning
		float m_fCrowding = 1.0f;
		float m_fLowest = 2000.0f;
		float m_fHighest = 6000.0f;
		float m_fDecay = 400.0f;
	};

	static void AddClicks( std::vector<float>* _pSamples, const SEClicksDesc* _pDesc, SERandom* _pRandom )
	{
		for ( int iClick = 0; iClick < _pDesc->m_iCount; ++iClick )
		{
			const float fAt = std::pow( _pRandom->Range( 0.0f, 1.0f ), _pDesc->m_fCrowding );
			const size_t uiFirst = static_cast<size_t>( fAt * _pDesc->m_fLength / s_fStep );
			const float fFrequency = _pRandom->Range( _pDesc->m_fLowest, _pDesc->m_fHighest );
			const float fVolume = _pRandom->Range( 0.25f, 1.0f ) * ( 1.0f - 0.6f * fAt );
			const size_t uiCount = static_cast<size_t>( 6.0f / _pDesc->m_fDecay / s_fStep );
			SEFilter Filter;
			for ( size_t i = 0; i < uiCount && uiFirst + i < _pSamples->size(); ++i )
			{
				Filter.Step( _pRandom->Range( -1.0f, 1.0f ), fFrequency, 3.0f );
				( *_pSamples )[ uiFirst + i ] += fVolume * std::exp( -_pDesc->m_fDecay * i * s_fStep ) * Filter.m_fBand;
			}
		}
	}

	/// noise through a filter that slides from one frequency to another
	struct SERushDesc
	{
		float m_fFrom = 1000.0f;
		float m_fTo = 300.0f;
		float m_fResonance = 1.5f;
		float m_fDecay = 15.0f;
		float m_fVolume = 1.0f;
		/// swells instead of starting at once
		bool m_bSwell = false;
		/// how strongly it gurgles
		float m_fGurgle = 0.0f;
	};

	static void AddRush( std::vector<float>* _pSamples, const SERushDesc* _pDesc, SERandom* _pRandom )
	{
		SEFilter Filter;
		const float fPhase = _pRandom->Range( 0.0f, 6.0f );
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			const float fTime = i * s_fStep;
			const float fShare = static_cast<float>( i ) / _pSamples->size();
			const float fBubbles = std::sin( s_fTwoPi * 31.0f * fTime + fPhase + 2.0f * std::sin( s_fTwoPi * 13.0f * fTime ) );
			const float fFrequency = _pDesc->m_fFrom * std::pow( _pDesc->m_fTo / _pDesc->m_fFrom, fShare ) * ( 1.0f + 0.35f * _pDesc->m_fGurgle * fBubbles );
			Filter.Step( _pRandom->Range( -1.0f, 1.0f ), fFrequency, _pDesc->m_fResonance );
			const float fShape = _pDesc->m_bSwell ? std::pow( std::sin( 0.5f * s_fTwoPi * fShare ), 2.0f ) : std::exp( -_pDesc->m_fDecay * fTime ) * (std::min)( 1.0f, i / 60.0f );
			( *_pSamples )[ i ] += _pDesc->m_fVolume * fShape * Filter.m_fBand * ( 1.0f - 0.6f * _pDesc->m_fGurgle * ( 0.5f + 0.5f * fBubbles ) );
		}
	}

	/// a low knock whose pitch drops
	static void AddThump( std::vector<float>* _pSamples, const SEPing* _pPing )
	{
		float fPhase = 0.0f;
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			const float fTime = i * s_fStep;
			fPhase += s_fTwoPi * _pPing->m_fFrequency * ( 1.0f + 2.2f * std::exp( -55.0f * fTime ) ) * s_fStep;
			( *_pSamples )[ i ] += _pPing->m_fVolume * std::exp( -_pPing->m_fDecay * fTime ) * std::sin( fPhase );
		}
	}
}

using namespace SESoundMakerTools;

void SESoundMaker::Make( int _iSound, std::vector<float>* _pSamples )
{
	static constexpr float s_fLengths[ eSESound_Count ] = { 0.20f, 0.45f, 0.45f, 1.30f, 0.32f, 0.26f, 0.22f, 0.42f };
	_pSamples->assign( static_cast<size_t>( s_fLengths[ _iSound ] * s_iRate ), 0.0f );
	SERandom Random;
	Random.Seed( 77u + _iSound );
	SERushDesc Rush;
	SEClicksDesc Clicks;
	SEPing Ping;
	switch ( _iSound )
	{
	case eSESound_Swing:
		Rush = { .m_fFrom = 350.0f, .m_fTo = 1300.0f, .m_fResonance = 2.0f, .m_bSwell = true };
		AddRush( _pSamples, &Rush, &Random );
		Finish( _pSamples, 0.25f );
		break;

	case eSESound_Hammer:
		Ping = { .m_fFrequency = 62.0f, .m_fDecay = 15.0f, .m_fVolume = 1.0f };
		AddThump( _pSamples, &Ping );
		Rush = { .m_fFrom = 1900.0f, .m_fTo = 500.0f, .m_fResonance = 1.0f, .m_fDecay = 65.0f, .m_fVolume = 1.3f };
		AddRush( _pSamples, &Rush, &Random );
		// the steel rings a little
		for ( const float fPartial : { 1240.0f, 2210.0f, 3470.0f, 5120.0f } )
		{
			Ping = { .m_fFrequency = fPartial, .m_fDecay = 22.0f + fPartial * 0.006f, .m_fVolume = 0.11f };
			AddPing( _pSamples, &Ping );
		}
		Finish( _pSamples, 0.95f );
		break;

	case eSESound_Crack:
		Clicks = { .m_iCount = 26, .m_fLength = 0.36f, .m_fCrowding = 2.4f, .m_fLowest = 1800.0f, .m_fHighest = 6500.0f, .m_fDecay = 420.0f };
		AddClicks( _pSamples, &Clicks, &Random );
		Finish( _pSamples, 0.7f );
		break;

	case eSESound_Shatter:
		Clicks = { .m_iCount = 34, .m_fLength = 0.5f, .m_fCrowding = 2.2f, .m_fLowest = 3000.0f, .m_fHighest = 7000.0f, .m_fDecay = 260.0f };
		AddClicks( _pSamples, &Clicks, &Random );
		for ( int i = 0; i < 60; ++i )
		{
			const float fLate = std::pow( Random.Range( 0.0f, 1.0f ), 1.7f );
			Ping = { .m_fStart = 0.95f * fLate, .m_fFrequency = Random.Range( 2100.0f, 9000.0f ), .m_fDecay = Random.Range( 18.0f, 70.0f ), .m_fVolume = Random.Range( 0.05f, 0.30f ) * ( 1.0f - 0.7f * fLate ) };
			AddPing( _pSamples, &Ping );
		}
		Finish( _pSamples, 0.7f );
		break;

	case eSESound_Squish:
		Rush = { .m_fFrom = 1300.0f, .m_fTo = 260.0f, .m_fResonance = 3.0f, .m_fDecay = 11.0f, .m_fVolume = 1.0f, .m_fGurgle = 1.0f };
		AddRush( _pSamples, &Rush, &Random );
		// the shell gives way first
		Clicks = { .m_iCount = 9, .m_fLength = 0.05f, .m_fCrowding = 1.2f, .m_fLowest = 1200.0f, .m_fHighest = 3800.0f, .m_fDecay = 300.0f };
		AddClicks( _pSamples, &Clicks, &Random );
		Ping = { .m_fFrequency = 85.0f, .m_fDecay = 30.0f, .m_fVolume = 0.5f };
		AddThump( _pSamples, &Ping );
		Finish( _pSamples, 0.8f );
		break;

	case eSESound_Splat:
		Rush = { .m_fFrom = 1500.0f, .m_fTo = 320.0f, .m_fResonance = 1.6f, .m_fDecay = 22.0f, .m_fVolume = 1.0f, .m_fGurgle = 0.5f };
		AddRush( _pSamples, &Rush, &Random );
		Ping = { .m_fFrequency = 105.0f, .m_fDecay = 38.0f, .m_fVolume = 0.6f };
		AddThump( _pSamples, &Ping );
		Finish( _pSamples, 0.7f );
		break;

	case eSESound_Drip:
	{
		// the bubble closes, so its pitch goes up
		float fPhase = 0.0f;
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			const float fTime = i * s_fStep;
			fPhase += s_fTwoPi * ( 620.0f + 900.0f * ( 1.0f - std::exp( -26.0f * fTime ) ) ) * s_fStep;
			( *_pSamples )[ i ] = std::exp( -24.0f * fTime ) * (std::min)( 1.0f, i / 90.0f ) * std::sin( fPhase );
		}
		Finish( _pSamples, 0.35f );
		break;
	}

	case eSESound_Zap:
		// one loud snap, then it sizzles
		Rush = { .m_fFrom = 5200.0f, .m_fTo = 1700.0f, .m_fResonance = 1.0f, .m_fDecay = 60.0f, .m_fVolume = 2.0f };
		AddRush( _pSamples, &Rush, &Random );
		Clicks = { .m_iCount = 70, .m_fLength = 0.36f, .m_fCrowding = 1.6f, .m_fLowest = 2500.0f, .m_fHighest = 7000.0f, .m_fDecay = 520.0f };
		AddClicks( _pSamples, &Clicks, &Random );
		for ( const float fPartial : { 120.0f, 360.0f, 600.0f, 1080.0f } )
		{
			Ping = { .m_fFrequency = fPartial, .m_fDecay = 13.0f, .m_fVolume = 0.35f };
			AddPing( _pSamples, &Ping );
		}
		Finish( _pSamples, 0.85f );
		break;
	}
}

void SESoundMaker::MakeLoop( int _iLoop, std::vector<float>* _pSamples )
{
	// what repeats within a loop fits a whole number of times into it
	static constexpr float s_fLengths[ eSESoundLoop_Count ] = { 1.0f, 1.0f, 2.0f, 4.0f, 2.0f, 1.0f };
	const size_t uiExtra = _iLoop == eSESoundLoop_Drill || _iLoop == eSESoundLoop_Flies || _iLoop == eSESoundLoop_Buzz ? 0 : 6000;
	const float fLength = s_fLengths[ _iLoop ];
	_pSamples->assign( static_cast<size_t>( fLength * s_iRate ) + uiExtra, 0.0f );
	SERandom Random;
	Random.Seed( 990u + _iLoop );
	SEFilter Filter;
	switch ( _iLoop )
	{
	case eSESoundLoop_Drill:
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			const float fTurn = s_fTwoPi * i * s_fStep;
			float fSample = 0.0f;
			for ( int iPartial = 1; iPartial <= 14; ++iPartial )
			{
				fSample += std::sin( fTurn * 118.0f * iPartial + 0.6f * iPartial * iPartial ) / std::pow( static_cast<float>( iPartial ), 0.85f );
			}
			// the gears whine on top, unevenly
			fSample += 0.55f * std::sin( fTurn * 1534.0f + 1.4f * std::sin( fTurn * 59.0f ) ) + 0.3f * std::sin( fTurn * 2596.0f + std::sin( fTurn * 118.0f ) );
			( *_pSamples )[ i ] = fSample * ( 1.0f + 0.22f * std::sin( fTurn * 59.0f ) + 0.08f * std::sin( fTurn * 7.0f ) );
		}
		Normalize( _pSamples, 0.5f );
		break;

	case eSESoundLoop_Grind:
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			const float fTurn = s_fTwoPi * i * s_fStep;
			Filter.Step( Random.Range( -1.0f, 1.0f ), 3300.0f + 1100.0f * std::sin( fTurn * 5.0f ), 2.2f );
			( *_pSamples )[ i ] = Filter.m_fBand * ( 0.55f + 0.45f * std::sin( fTurn * 47.0f ) );
		}
		CloseLoop( _pSamples, uiExtra );
		Normalize( _pSamples, 0.55f );
		break;

	case eSESoundLoop_Flies:
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			// the pitch of the wings wavers as it turns
			const float fTurn = s_fTwoPi * i * s_fStep;
			const float fPhase = fTurn * 192.0f + 14.0f * std::sin( fTurn * 0.5f ) + 3.0f * std::sin( fTurn * 2.5f + 1.0f );
			float fSample = 0.0f;
			for ( int iPartial = 1; iPartial <= 12; ++iPartial )
			{
				fSample += std::sin( iPartial * fPhase ) / iPartial * ( iPartial % 2 == 0 ? 1.2f : 0.8f );
			}
			( *_pSamples )[ i ] = fSample * ( 0.72f + 0.18f * std::sin( fTurn * 1.5f ) + 0.10f * std::sin( fTurn * 11.0f ) );
		}
		Normalize( _pSamples, 0.4f );
		break;

	case eSESoundLoop_Rain:
	{
		SEFilter Soft;
		for ( float& fSample : *_pSamples )
		{
			const float fNoise = Random.Range( -1.0f, 1.0f );
			Filter.Step( fNoise, 2600.0f, 0.7f );
			Soft.Step( fNoise, 500.0f, 0.7f );
			fSample = 0.30f * Filter.m_fBand + 0.35f * Soft.m_fLow;
		}
		const SEClicksDesc Drops = { .m_iCount = 520, .m_fLength = fLength + 0.12f, .m_fCrowding = 1.0f, .m_fLowest = 900.0f, .m_fHighest = 5200.0f, .m_fDecay = 330.0f };
		AddClicks( _pSamples, &Drops, &Random );
		CloseLoop( _pSamples, uiExtra );
		Normalize( _pSamples, 0.5f );
		break;
	}

	case eSESoundLoop_Buzz:
	{
		for ( size_t i = 0; i < _pSamples->size(); ++i )
		{
			const float fTurn = s_fTwoPi * i * s_fStep;
			float fSample = 0.0f;
			for ( int iPartial = 1; iPartial <= 15; iPartial += 2 )
			{
				fSample += std::sin( fTurn * 120.0f * iPartial ) / iPartial;
			}
			( *_pSamples )[ i ] = 0.35f * fSample * ( 1.0f + 0.15f * std::sin( fTurn * 9.0f ) );
		}
		// none that would be cut off at the end
		const SEClicksDesc Crackle = { .m_iCount = 45, .m_fLength = fLength - 0.02f, .m_fCrowding = 1.0f, .m_fLowest = 2500.0f, .m_fHighest = 7000.0f, .m_fDecay = 600.0f };
		AddClicks( _pSamples, &Crackle, &Random );
		Normalize( _pSamples, 0.4f );
		break;
	}

	default:
	{
		const SEClicksDesc Steps = { .m_iCount = 85, .m_fLength = fLength + 0.12f, .m_fCrowding = 1.0f, .m_fLowest = 2400.0f, .m_fHighest = 6800.0f, .m_fDecay = 700.0f };
		AddClicks( _pSamples, &Steps, &Random );
		CloseLoop( _pSamples, uiExtra );
		Normalize( _pSamples, 0.4f );
		break;
	}
	}
}
