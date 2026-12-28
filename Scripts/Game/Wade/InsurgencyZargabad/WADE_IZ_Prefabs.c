//! Insurgency on Zargabad: what the mission spawns.
class WADE_IZ_Prefabs
{
	static const ResourceName FIGHTER_GROUP = "{8CAFDCB911AB3AC8}Prefabs/Groups/OPFOR/GC_INSURGENT/Group_INS_Base.et";
	static const ResourceName WALK = "{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et";
	static const ResourceName CYCLE = "{35BD6541CBB8AC08}Prefabs/AI/Waypoints/AIWaypoint_Cycle.et";

	static const ResourceName CACHE = "{DC9DAD93A598B849}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Cache.et";
	static const ResourceName SUITCASE = "{7DEEF64AF0ED6D6F}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Suitcase.et";
	static const ResourceName BLAST = "{BCE4E0823FCFBCB7}Prefabs/Weapons/Warheads/Explosions/Explosion_AmmoRack_Large.et";
	static const ResourceName BOMBER = "{EDD3E14E481BDA62}Prefabs/Vehicles/Airplanes/FA18A/FA18A_GBU_CAS.et";
	static const ResourceName ARMOR = "{C012BB3488BEA0C2}Prefabs/Vehicles/Wheeled/BTR70/BTR70.et";

	protected static const ref array<ResourceName> CARS = {
		"{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et",
		"{3F069520019E9C84}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_AGS.et",
		"{16A674FE31B0921C}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_uncovered.et"
	};

	//! The nine types of the Arma 3 mission, four of them riflemen.
	protected static const ref array<ResourceName> MEN = {
		"{756CF0BB5ACB956E}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_SL.et",
		"{C04C686511C62921}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_AT.et",
		"{1400710845635A54}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Machinegunner.et",
		"{1C36EE8051909A81}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Character_GC_INSURGENT_GL.et",
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{4897891FB9800F99}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Medic.et"
	};

	//! The same men, but they stay where they are put.
	protected static const ref array<ResourceName> GUARDS = {
		"{96F4838152A32B83}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_SL.et",
		"{67F2243636D2560F}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_AT.et",
		"{097B60497025E109}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_MG.et",
		"{47513B385F25A95A}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_GL.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{83CA9F3407236800}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Medic.et"
	};

	//------------------------------------------------------------------------------------------------
	//! Any kind of fighter, as in the Arma 3 mission.
	static ResourceName GetMan()
	{
		return MEN.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	//! Any kind of fighter who holds a room.
	static ResourceName GetGuard()
	{
		return GUARDS.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GetCar()
	{
		return CARS.GetRandomElement();
	}
}
