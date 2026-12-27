//! Living war: which real soldiers and orders stand in for the groups of the war.
class WADE_LW_Soldiers
{
	static const ResourceName PATROL = "{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et";
	static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	static const ResourceName FORCED_MOVE = "{06E1B6EBD480C6E0}Prefabs/AI/Waypoints/AIWaypoint_ForcedMove.et";
	static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	static const ResourceName SEARCH = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	static const ResourceName CYCLE = "{35BD6541CBB8AC08}Prefabs/AI/Waypoints/AIWaypoint_Cycle.et";

	protected static const ResourceName ARMY_GROUP = "{CF1973477149D919}Prefabs/Groups/INDFOR/GC_TKA/Group_TKA_base.et";
	protected static const ResourceName INSURGENT_GROUP = "{8CAFDCB911AB3AC8}Prefabs/Groups/OPFOR/GC_INSURGENT/Group_INS_Base.et";

	//! The first one leads. The others are filled in from the top, so small groups still have a machine gun.
	protected static const ref array<ResourceName> ARMY = {
		"{92E1FCD527319EC9}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_SL.et",
		"{23AFF7E5ACF2A14A}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_AutoRifleman.et",
		"{21A1481C0C4345AF}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_Rifleman.et",
		"{581D9CB4D35A3203}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_AT1.et",
		"{2C2031FC799B0EEC}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_SrRifleman.et",
		"{CD2268B63B26C735}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_Medic.et",
		"{21A1481C0C4345AF}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_Rifleman.et",
		"{3449A8546F9EBD2D}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_AT2.et",
		"{21A1481C0C4345AF}Prefabs/Characters/Factions/INDFOR/GC_TKA/Takistan Army 1992-2012 (TKA)/Character_GC_TKA_Rifleman.et"
	};

	protected static const ResourceName INSURGENT_LEADER = "{756CF0BB5ACB956E}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_SL.et";
	//! Every cell starts at another point of this list, so no two next to each other are alike.
	protected static const ref array<ResourceName> INSURGENT = {
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{1400710845635A54}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Machinegunner.et",
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{C04C686511C62921}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_AT.et",
		"{AC48642EC0048861}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman_RPO.et",
		"{656C3D2563E79F50}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Sapper.et",
		"{194436870AE9258D}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Rifleman.et",
		"{E5F99A8C0A000A59}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Machinegunner_RPD.et",
		"{4897891FB9800F99}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Medic.et",
		"{4BFFCBD48269E89A}Prefabs/Characters/Factions/OPFOR/GC_INSURGENT/Afghan Insurgents/Character_GC_INS_Afghan_Marksman.et"
	};

	//------------------------------------------------------------------------------------------------
	static ResourceName GetGroup(int side)
	{
		if (side == WADE_LW_ESide.ARMY)
			return ARMY_GROUP;

		return INSURGENT_GROUP;
	}

	//------------------------------------------------------------------------------------------------
	//! The man who fills a spot in a group. The same group looks the same every time it wakes.
	static ResourceName GetMan(int side, int group, int index)
	{
		if (side == WADE_LW_ESide.ARMY)
			return ARMY[index % ARMY.Count()];

		if (index == 0)
			return INSURGENT_LEADER;

		return INSURGENT[(group * 3 + index) % INSURGENT.Count()];
	}
}
