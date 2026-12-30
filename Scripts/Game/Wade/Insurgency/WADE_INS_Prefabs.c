//! Insurgency: what the mission spawns.
class WADE_INS_Prefabs
{
	static const ResourceName PATROL = "{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et";
	static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	static const ResourceName SEARCH = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	static const ResourceName CYCLE = "{35BD6541CBB8AC08}Prefabs/AI/Waypoints/AIWaypoint_Cycle.et";

	static const ResourceName FIGHTER_GROUP = "{8CAFDCB911AB3AC8}Prefabs/Groups/OPFOR/GC_INSURGENT/Group_INS_Base.et";
	static const ResourceName FRIENDLY_GROUP = "{EE8D60FCE6D3B856}Prefabs/Groups/BLUFOR/RHS_USAF/RHS_USAF_USMC_MEF/Group_USAF_USMC_MEF_Base.et";
	static const ResourceName CIVILIAN_GROUP = "{DF688F0BC937BFC7}Prefabs/Groups/CIV/Group_CIV_Base.et";
	static const ResourceName TECHNICAL = "{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et";
	static const ResourceName TECHNICAL_HEAVY = "{3F069520019E9C84}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_AGS.et";
	static const ResourceName AMMO_TRUCK = "{3336BE330C4F355B}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_ammo.et";
	static const ResourceName MORTAR = "{D1FFE458E8AC4BDB}Prefabs/Weapons/Mortars/2B14/Mortar_2B14.et";
	static const ResourceName SHELL = "{98EC9C526AFBA282}Prefabs/Weapons/Ammo/Ammo_Shell_82mm_HE_O832DU.et";
	static const ResourceName BLAST_AIR = "{2F690C7C59FB4DBF}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Small.et";
	static const ResourceName PISTOL = "{C0F7DD85A86B2900}Prefabs/Weapons/Handguns/PM/Handgun_PM.et";
	static const ResourceName PISTOL_ROUNDS = "{8B853CDD11BA916E}Prefabs/Weapons/Magazines/Magazine_9x18_PM_8rnd_Ball.et";
	static const ResourceName SUPPLY_TRUCK = "{81FDAD5EB644CC3D}Prefabs/Vehicles/Wheeled/M923A1/M923A1_transport_covered.et";

	static const ref array<ResourceName> CARS = {
		"{54C3CC22DEBD57BE}Prefabs/Vehicles/Wheeled/S105/S105_beige.et",
		"{63880E311299A016}Prefabs/Vehicles/Wheeled/S105/S105_white.et",
		"{8000A0F649FB4B0D}Prefabs/Vehicles/Wheeled/S105/S105_darkred.et",
		"{23B8C20ACAEC164B}Prefabs/Vehicles/Wheeled/S1203/S1203_transport_white.et",
		"{543799AC5C52989C}Prefabs/Vehicles/Wheeled/S1203/S1203_transport_beige.et",
		"{780FA841BFE4077F}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_transport_CIV_grey.et",
		"{270F23D61238ABC7}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_uncovered_CIV_brown.et"
	};

	static const ResourceName BLAST_BOMB = "{72BEEF40AF179763}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Large.et";
	static const ResourceName BLAST_CACHE = "{BCE4E0823FCFBCB7}Prefabs/Weapons/Warheads/Explosions/Explosion_AmmoRack_Large.et";

	static const ref array<ResourceName> MINES = {
		"{779460F63017D1F8}Prefabs/Weapons/Explosives/Mine_PMN4/Mine_PMN4_Armed.et",
		"{779460F63017D1F8}Prefabs/Weapons/Explosives/Mine_PMN4/Mine_PMN4_Armed.et",
		"{2A6B00B39AAA8E83}Prefabs/Weapons/Explosives/Mine_TM62M/Mine_TM62M_Armed.et"
	};

	//! The middle of a patrol base, with the actions the platoon has there.
	static const ResourceName GENERATOR = "{E831E72BC7EBD822}worlds/Wade/Insurgency/Prefabs/INS_PatrolPost.et";
	static const ResourceName SANDBAG = "{F4D64AB901079497}worlds/Wade/Insurgency/Prefabs/INS_Sandbag.et";
}
