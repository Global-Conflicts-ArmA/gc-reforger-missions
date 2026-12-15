//! Ranger Raid: makes sure civilians and both sides treat each other as friendly, so AI never
//! engages civilians on sight. Players can still shoot them.
class WADE_RR_CivilianRelations
{
	static void Ensure(string civilianKey = "CIV")
	{
		SCR_FactionManager factionManager = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (!factionManager)
			return;

		SCR_Faction civilians = SCR_Faction.Cast(factionManager.GetFactionByKey(civilianKey));
		if (!civilians)
		{
			Print(string.Format("WADE_RR | Civilians: faction '%1' not found", civilianKey), LogLevel.WARNING);
			return;
		}

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction other = SCR_Faction.Cast(faction);
			if (!other || other == civilians || civilians.IsFactionFriendly(other))
				continue;

			factionManager.SetFactionsFriendly(civilians, other);
			PrintFormat("WADE_RR | Civilians: %1 now friendly with %2", civilianKey, other.GetFactionKey());
		}
	}
}

//! Ranger Raid: one populated place. Civilians spawn on its streets, some strolling between
//! street points and some just hanging around where they spawned.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Civilian area")]
class WADE_RR_CivilianArea
{
	[Attribute("0 0 0", UIWidgets.Coords, "Centre of the place, X 0 Z. Height is taken from the terrain.")]
	vector m_vCenter;

	[Attribute("150", UIWidgets.EditBox, "Radius in metres in which civilians spawn and walk.", params: "20 1000")]
	float m_fRadius;

	[Attribute("3", UIWidgets.EditBox, "Groups of one or two civilians that stroll between street points.", params: "0 20")]
	int m_iWalkers;

	[Attribute("2", UIWidgets.EditBox, "Groups of two or three civilians that wander slowly, lingering at each stop.", params: "0 20")]
	int m_iLoiterers;

	ref array<vector> m_aStreetPoints;
	ref array<AIWaypoint> m_aStrollWaypoints;
}

//! Ranger Raid: places civilians on foot in the towns once the match starts and keeps the
//! walkers moving for the rest of the match.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid civilians on foot")]
class WADE_RR_CivilianPopulationScript : GC_MissionScript
{
	[Attribute("", UIWidgets.Object, "Places to populate.")]
	ref array<ref WADE_RR_CivilianArea> m_aAreas;

	[Attribute("", UIWidgets.ResourceNamePicker, "Civilian character prefabs, picked at random.", "et")]
	ref array<ResourceName> m_aCharacters;

	[Attribute("{DF688F0BC937BFC7}Prefabs/Groups/CIV/Group_CIV_Base.et", UIWidgets.ResourceNamePicker, "Empty civilian group prefab.", "et")]
	ResourceName m_sGroupPrefab;

	[Attribute("{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et", UIWidgets.ResourceNamePicker, "Walking waypoint prefab used for strolls.", "et")]
	ResourceName m_sStrollWaypoint;

	[Attribute("6", UIWidgets.EditBox, "Street points per area that walkers stroll between.", params: "2 20")]
	int m_iStrollPoints;

	protected static ref WADE_RR_CivilianPopulationScript s_Config;
	protected static GC_LobbyManager s_Manager;
	protected static ref array<SCR_AIGroup> s_aWalkers;
	protected static ref array<int> s_aWalkerAreas;

	protected static const int TICK_MS = 10000;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aAreas && !m_aAreas.IsEmpty() && m_aCharacters && !m_aCharacters.IsEmpty()
			&& !m_sGroupPrefab.IsEmpty() && !m_sStrollWaypoint.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;

		if (s_Manager == manager && s_Config)
			return true;

		s_Config = this;
		s_Manager = manager;
		WADE_RR_CivilianRelations.Ensure();
		s_aWalkers = {};
		s_aWalkerAreas = {};

		int spawned;
		foreach (int index, WADE_RR_CivilianArea area : m_aAreas)
			spawned += Populate(area, index);

		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
		PrintFormat("WADE_RR | Civilians on foot: %1 groups in %2 areas", spawned, m_aAreas.Count());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static int Populate(WADE_RR_CivilianArea area, int index)
	{
		if (!area)
			return 0;

		CollectStreetPoints(area);
		if (area.m_aStreetPoints.IsEmpty())
		{
			Print(string.Format("WADE_RR | Civilians on foot: no streets near %1", area.m_vCenter), LogLevel.WARNING);
			return 0;
		}

		CreateStrollWaypoints(area);

		int spawned;
		for (int i = 0; i < area.m_iWalkers; i++)
		{
			SCR_AIGroup group = SpawnGroup(RoadsidePoint(area), Math.RandomIntInclusive(1, 2));
			if (!group)
				continue;

			s_aWalkers.Insert(group);
			s_aWalkerAreas.Insert(index);
			GiveStroll(group, area);
			spawned++;
		}

		// Loiterers wander too, just in bigger, slower groups that linger longer at each stop.
		for (int i = 0; i < area.m_iLoiterers; i++)
		{
			SCR_AIGroup group = SpawnGroup(RoadsidePoint(area), Math.RandomIntInclusive(2, 3));
			if (!group)
				continue;

			s_aWalkers.Insert(group);
			s_aWalkerAreas.Insert(index);
			GiveStroll(group, area);
			spawned++;
		}

		return spawned;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectStreetPoints(WADE_RR_CivilianArea area)
	{
		area.m_aStreetPoints = {};
		ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld || !aiWorld.GetRoadNetworkManager())
			return;

		vector center = area.m_vCenter;
		float radius = area.m_fRadius;
		array<BaseRoad> roads = {};
		aiWorld.GetRoadNetworkManager().GetRoadsInAABB(
			Vector(center[0] - radius, -100, center[2] - radius),
			Vector(center[0] + radius, 1000, center[2] + radius), roads);

		array<vector> points = {};
		foreach (BaseRoad road : roads)
		{
			points.Clear();
			road.GetPoints(points);
			vector last = "-99999 0 -99999";
			foreach (vector point : points)
			{
				if (vector.DistanceXZ(point, center) > radius || vector.DistanceXZ(point, last) < 15)
					continue;

				area.m_aStreetPoints.Insert(point);
				last = point;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static vector OnSurface(vector point)
	{
		point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
		return point;
	}

	//------------------------------------------------------------------------------------------------
	//! A street point pushed a few metres to the side, so nobody spawns in the middle of the road.
	protected static vector RoadsidePoint(WADE_RR_CivilianArea area)
	{
		vector point = area.m_aStreetPoints.GetRandomElement();
		float angle = Math.RandomFloat(0, Math.PI2);
		float offset = Math.RandomFloatInclusive(4, 7);
		point[0] = point[0] + Math.Cos(angle) * offset;
		point[2] = point[2] + Math.Sin(angle) * offset;
		return OnSurface(point);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CreateStrollWaypoints(WADE_RR_CivilianArea area)
	{
		area.m_aStrollWaypoints = {};
		Resource resource = Resource.Load(s_Config.m_sStrollWaypoint);
		if (!resource || !resource.IsValid())
			return;

		array<vector> pool = {};
		pool.Copy(area.m_aStreetPoints);
		for (int i = 0; i < s_Config.m_iStrollPoints && !pool.IsEmpty(); i++)
		{
			int pick = pool.GetRandomIndex();
			EntitySpawnParams parameters = new EntitySpawnParams();
			parameters.TransformMode = ETransformMode.WORLD;
			parameters.Transform[3] = OnSurface(pool[pick]);
			pool.Remove(pick);

			AIWaypoint waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
			if (!waypoint)
				continue;

			waypoint.SetCompletionRadius(6);
			area.m_aStrollWaypoints.Insert(waypoint);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_AIGroup SpawnGroup(vector position, int size)
	{
		BaseWorld world = GetGame().GetWorld();
		Resource groupResource = Resource.Load(s_Config.m_sGroupPrefab);
		if (!groupResource || !groupResource.IsValid())
			return null;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[3] = position;
		SCR_AIGroup group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(groupResource, world, parameters));
		if (!group)
			return null;

		for (int i = 0; i < size; i++)
		{
			Resource characterResource = Resource.Load(s_Config.m_aCharacters.GetRandomElement());
			if (!characterResource || !characterResource.IsValid())
				continue;

			EntitySpawnParams characterParameters = new EntitySpawnParams();
			characterParameters.TransformMode = ETransformMode.WORLD;
			vector spot = position;
			spot[0] = spot[0] + i * 1.2;
			spot = OnSurface(spot);
			vector clear;
			if (SCR_WorldTools.FindEmptyTerrainPosition(clear, spot, 10, 0.6, 2))
				spot = clear;
			Math3D.AnglesToMatrix(Vector(Math.RandomFloat(0, 360), 0, 0), characterParameters.Transform);
			characterParameters.Transform[3] = spot;

			IEntity character = GetGame().SpawnEntityPrefab(characterResource, world, characterParameters);
			if (character)
				group.AddAIEntityToGroup(character);
		}

		if (group.GetAgentsCount() == 0)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(group);
			return null;
		}

		return group;
	}

	//------------------------------------------------------------------------------------------------
	protected static void GiveStroll(SCR_AIGroup group, WADE_RR_CivilianArea area)
	{
		if (!area.m_aStrollWaypoints || area.m_aStrollWaypoints.IsEmpty())
			return;

		AIWaypoint waypoint = area.m_aStrollWaypoints.GetRandomElement();
		if (waypoint)
			group.AddWaypoint(waypoint);
	}

	//------------------------------------------------------------------------------------------------
	//! Walkers that reached their street point pick another one after a short pause.
	protected static void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != s_Manager || !s_Config)
		{
			GetGame().GetCallqueue().Remove(Tick);
			s_Manager = null;
			s_Config = null;
			s_aWalkers = null;
			s_aWalkerAreas = null;
			return;
		}

		if (manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		for (int i = s_aWalkers.Count() - 1; i >= 0; i--)
		{
			SCR_AIGroup group = s_aWalkers[i];
			if (!group || group.GetAgentsCount() == 0)
			{
				s_aWalkers.Remove(i);
				s_aWalkerAreas.Remove(i);
				continue;
			}

			if (!group.GetCurrentWaypoint() && Math.RandomFloat01() < 0.6)
				GiveStroll(group, s_Config.m_aAreas[s_aWalkerAreas[i]]);
		}
	}
}
