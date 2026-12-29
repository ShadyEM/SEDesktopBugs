// Copyright Split-E, LLC. All Rights Reserved.
#include <App/SECreatureTexts.h>
#include <Modes/SEAntSpecies.h>
#include <Modes/SECockroachSpecies.h>
#include <Modes/SECracks.h>
#include <Modes/SEFlySpecies.h>
#include <Modes/SELiquid.h>
#include <Modes/SESpiderSpecies.h>

namespace SECreatureTextsConstants
{
	/// in the order of the enums
	static const wchar_t* const s_wszBugColors[ eSEColors_Count ] = { L"By type, easy to see", L"By type, natural", L"Camouflage", L"Rainbow", L"My color" };
	static const wchar_t* const s_wszBugMouse[ eSEMouse_Count ] = { L"Run away from it", L"Follow it", L"Ignore it" };
	static const wchar_t* const s_wszCrackColors[ eSEColors_Count ] = { L"Glass", L"Stone", L"Lava", L"Rainbow", L"My color" };
	static const wchar_t* const s_wszCrackMouse[ eSEMouse_Count ] = { L"Break where I click", L"Break at the pointer", L"Ignore it" };

	static const wchar_t* const s_wszBloodColors[ eSEColors_Count ] = { L"Fresh", L"Dark", L"Green slime", L"Rainbow", L"My color" };
	static const wchar_t* const s_wszRainColors[ eSEColors_Count ] = { L"Clear", L"Dirty", L"Blue", L"Rainbow", L"My color" };
	static const wchar_t* const s_wszLiquidMouse[ eSEMouse_Count ] = { L"Wipe it off", L"Flow towards it", L"Ignore it" };

	/// in the order of eSECreature
	static const SECreatureTexts s_Creatures[ eSECreature_Count ] = {
		{ L"Ants", L"Biting", { L"Wander alone", L"March in lines", L"Stay in a swarm" }, s_wszBugColors, s_wszBugMouse, L"10 more ants", L"10 fewer ants", 10, eSEAntType_Count, 7, 1.0f },
		{ L"Spiders", L"Threads", { L"Prowl", L"Sit and wait", L"Stay in a group" }, s_wszBugColors, s_wszBugMouse, L"2 more spiders", L"2 fewer spiders", 2, eSESpiderType_Count, 4, 0.55f },
		{ L"Cockroaches", L"Hiding", { L"Keep to the edges", L"Wander alone", L"Stay in a group" }, s_wszBugColors, s_wszBugMouse, L"2 more cockroaches", L"2 fewer cockroaches", 2, eSECockroachType_Count, 4, 0.6f },
		{ L"Flies", L"Flying", { L"Go anywhere", L"Circle in the middle", L"Stay in a group" }, s_wszBugColors, s_wszBugMouse, L"5 more flies", L"5 fewer flies", 5, eSEFlyType_Count, 5, 0.8f },
		{ L"Blood", L"Staying", { L"Run down", L"Meander", L"Blown by the wind" }, s_wszBloodColors, s_wszLiquidMouse, L"More blood", L"Less blood", 5, eSEBloodType_Count, 14, 0.4f },
		{ L"Rain", L"Staying", { L"Run down", L"Meander", L"Blown by the wind" }, s_wszRainColors, s_wszLiquidMouse, L"More rain", L"Less rain", 20, eSERainType_Count, 20, 0.6f },
		{ L"Cracks", L"Falling", { L"Anywhere", L"From the edges", L"Spread from one place" }, s_wszCrackColors, s_wszCrackMouse, L"5 more blows", L"5 fewer blows", 5, eSECrackType_Count, 5, 0.35f },
	};
}

const SECreatureTexts* SECreatureTexts::Get( int _iCreature )
{
	return &SECreatureTextsConstants::s_Creatures[ _iCreature ];
}

const wchar_t* SECreatureTexts::GetTypeName( int _iCreature, int _iType )
{
	switch ( _iCreature )
	{
	case eSECreature_Spiders:
		return SESpiderSpecies::Get( _iType )->m_wszName;
	case eSECreature_Cockroaches:
		return SECockroachSpecies::Get( _iType )->m_wszName;
	case eSECreature_Flies:
		return SEFlySpecies::Get( _iType )->m_wszName;
	case eSECreature_Blood:
	case eSECreature_Rain:
		return SELiquid::GetTypeName( _iCreature == eSECreature_Rain, _iType );
	case eSECreature_Cracks:
		return SECracks::GetTypeName( _iType );
	default:
		return SEAntSpecies::Get( _iType )->m_wszName;
	}
}
