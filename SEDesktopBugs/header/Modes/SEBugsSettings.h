// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Core/SETypes.h>

enum eSECreature : int
{
	eSECreature_Ants,
	eSECreature_Spiders,
	eSECreature_Cockroaches,
	/// from here on nothing is alive, but it has the same knobs
	eSECreature_Flies,
	eSECreature_BugCount,
	eSECreature_Blood = eSECreature_BugCount,
	eSECreature_Rain,
	eSECreature_Cracks,
	eSECreature_Count
};

enum eSEBugsMode : int
{
	/// up to here each mode is an eSECreature
	eSEBugsMode_Together = eSECreature_Count,
	eSEBugsMode_Count
};

enum eSEColors : int
{
	/// each type's own color, paler over dark parts of the desktop
	eSEColors_Visible,
	eSEColors_Natural,
	eSEColors_Camouflage,
	eSEColors_Rainbow,
	eSEColors_Custom,
	eSEColors_Count
};

enum eSEAntMovement : int
{
	eSEAntMovement_Wander,
	eSEAntMovement_March,
	eSEAntMovement_Swarm,
	eSEAntMovement_Count
};

enum eSEMouse : int
{
	eSEMouse_RunAway,
	eSEMouse_Follow,
	eSEMouse_Ignore,
	eSEMouse_Count
};

/// what the colors and the mouse mean for eSECreature_Cracks
enum eSECrackColors : int
{
	eSECrackColors_Glass,
	eSECrackColors_Stone,
	eSECrackColors_Lava,
	eSECrackColors_Rainbow,
	eSECrackColors_Custom
};

enum eSECrackMouse : int
{
	eSECrackMouse_Click,
	eSECrackMouse_Pointer,
	eSECrackMouse_Ignore
};

/// the same for eSECreature_Blood and eSECreature_Rain
enum eSELiquidColors : int
{
	eSELiquidColors_Fresh,
	eSELiquidColors_Dark,
	eSELiquidColors_Odd,
	eSELiquidColors_Rainbow,
	eSELiquidColors_Custom
};

enum eSELiquidMovement : int
{
	eSELiquidMovement_Down,
	eSELiquidMovement_Meander,
	eSELiquidMovement_Wind
};

enum eSELiquidMouse : int
{
	eSELiquidMouse_Wipe,
	eSELiquidMouse_Follow,
	eSELiquidMouse_Ignore
};

/// The same knobs for every creature; what the habit, types and movement mean is up to each.
struct SECreatureSettings
{
	static constexpr int s_iMaxCount = 200;
	static constexpr int s_iMinSize = 50;
	static constexpr int s_iMaxSize = 300;
	static constexpr int s_iMaxTypes = 6;
	static constexpr int s_iMovements = 3;

	int m_iCount = 12;
	/// percent
	int m_iSize = 100;
	/// 0 is sleepy, 100 is frantic
	int m_iActivity = 50;
	/// how often it does what it is known for: ants bite the desktop, spiders
	/// hang on threads, cockroaches hide, flies fly, liquids stay, broken glass falls out; 0 is never
	int m_iHabit = 50;
	/// one bit for each type
	int m_iTypes = 0x7;
	int m_iColors = eSEColors_Visible;
	/// 0xRRGGBB, for eSEColors_Custom
	int m_iCustomColor = 0x2E9BE6;
	int m_iMovement = 0;
	int m_iMouse = eSEMouse_RunAway;
};

enum eSEDesktopMaterial : int
{
	eSEDesktopMaterial_BrushedMetal,
	eSEDesktopMaterial_Wood,
	eSEDesktopMaterial_Water,
	/// water with things that float on it
	eSEDesktopMaterial_WaterToys,
	eSEDesktopMaterial_Count
};

/// What the desktop looks as if it were made of. Only on Windows so far.
struct SEMaterialSettings
{
	/// with or without the bugs
	bool m_bOn = false;
	/// an eSEDesktopMaterial
	int m_iMaterial = eSEDesktopMaterial_BrushedMetal;
	/// percent
	int m_iStrength = 80;
	/// a lamp that goes where the mouse goes
	bool m_bMouseLight = true;

	bool IsWater() const
	{
		return m_bOn && ( m_iMaterial == eSEDesktopMaterial_Water || m_iMaterial == eSEDesktopMaterial_WaterToys );
	}
};

struct SEBugsSettings
{
	/// false when only the material is there; not saved with the rest
	bool m_bBugs = true;
	/// an eSECreature or an eSEBugsMode
	int m_iMode = eSECreature_Ants;
	bool m_bShowInScreenshots = false;
	/// percent; 0 is off
	int m_iVolume = 60;
	SEMaterialSettings m_Material;
	SECreatureSettings m_Creatures[ eSECreature_Count ] = {
		{},
		{ .m_iCount = 4, .m_iHabit = 40, .m_iTypes = 0xF },
		{ .m_iCount = 6, .m_iTypes = 0xF },
		{ .m_iCount = 5, .m_iTypes = 0xF },
		{ .m_iCount = 14, .m_iHabit = 60, .m_iTypes = 0x3F },
		{ .m_iCount = 60, .m_iTypes = 0x7 },
		{ .m_iCount = 14, .m_iHabit = 60, .m_iTypes = 0x7 },
	};
};
