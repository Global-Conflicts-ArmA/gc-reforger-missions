//! Ranger Raid: one through-route for civilian traffic, given as road points (X and Z; height is
//! taken from the terrain). The vehicle spawns on the first point facing the second, drives the
//! rest in order and is removed near the last one.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Traffic route")]
class WADE_RR_TrafficRoute
{
	[Attribute("", UIWidgets.EditBox, "Route points on roads as 'X Z; X Z; ...'. The first is the spawn point, well outside the AO; the last is where the vehicle is removed.")]
	string m_sPoints;

	ref array<vector> m_aPoints;
	ref array<AIWaypoint> m_aWaypoints;

	//------------------------------------------------------------------------------------------------
	//! Parses m_sPoints once; returns false when fewer than two points are readable.
	bool ParsePoints()
	{
		if (m_aPoints)
			return m_aPoints.Count() >= 2;

		m_aPoints = {};
		array<string> pairs = {};
		m_sPoints.Split(";", pairs, true);
		foreach (string pair : pairs)
		{
			array<string> parts = {};
			pair.Trim().Split(" ", parts, true);
			if (parts.Count() != 2)
				continue;
			m_aPoints.Insert(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat()));
		}
		return m_aPoints.Count() >= 2;
	}
}

//! Live bookkeeping for one spawned civilian vehicle.
class WADE_RR_TrafficEntry
{
	IEntity m_Vehicle;
	AIGroup m_Group;
	ref array<IEntity> m_aOccupants = {};
	vector m_vEnd;
	float m_fSpawnedAt;
	vector m_vLastPosition;
	float m_fLastMovedAt;
}

//! Ranger Raid: keeps civilian vehicles driving through the area for the whole match.
//! Spawns and removes vehicles only where no player is close enough to see it happen.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid civilian traffic")]
class WADE_RR_CivilianTrafficScript : GC_MissionScript
{
	[Attribute("", UIWidgets.Object, "Through-routes. Author both directions as separate routes.")]
	ref array<ref WADE_RR_TrafficRoute> m_aRoutes;

	[Attribute("", UIWidgets.ResourceNamePicker, "Civilian vehicle prefabs, picked at random.", "et")]
	ref array<ResourceName> m_aVehicles;

	[Attribute("", UIWidgets.ResourceNamePicker, "Civilian driver and passenger prefabs, picked at random.", "et")]
	ref array<ResourceName> m_aCharacters;

	[Attribute("{DF688F0BC937BFC7}Prefabs/Groups/CIV/Group_CIV_Base.et", UIWidgets.ResourceNamePicker, "Empty civilian group prefab that owns each vehicle's occupants.", "et")]
	ResourceName m_sGroupPrefab;

	[Attribute("4", UIWidgets.EditBox, "Most civilian vehicles driving at once.", params: "1 12")]
	int m_iMaxActive;

	[Attribute("40", UIWidgets.EditBox, "Shortest gap in seconds between new vehicles.", params: "5 3600")]
	float m_fMinInterval;

	[Attribute("110", UIWidgets.EditBox, "Longest gap in seconds between new vehicles.", params: "5 3600")]
	float m_fMaxInterval;

	[Attribute("0.35", UIWidgets.EditBox, "Chance that a vehicle also carries one passenger.", params: "0 1")]
	float m_fPassengerChance;

	[Attribute("300", UIWidgets.EditBox, "No spawn or removal while a player is closer than this, in metres.", params: "0 3000")]
	float m_fPlayerClearance;

	[Attribute("35", UIWidgets.EditBox, "Distance from the last waypoint that counts as arrived, in metres.", params: "5 500")]
	float m_fArriveRadius;

	[Attribute("120", UIWidgets.EditBox, "Seconds without moving 5 m before a vehicle counts as stuck and is removed.", params: "30 3600")]
	float m_fStuckSeconds;

	[Attribute("1200", UIWidgets.EditBox, "Seconds after which a vehicle is removed even if it never arrived.", params: "60 7200")]
	float m_fMaxLifetime;

	[Attribute("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et", UIWidgets.ResourceNamePicker, "Move waypoint prefab created on each route point.", "et")]
	ResourceName m_sWaypointPrefab;

	protected static ref WADE_RR_CivilianTrafficScript s_Config;
	protected static GC_LobbyManager s_Manager;
	protected static ref array<ref WADE_RR_TrafficEntry> s_aActive;
	protected static float s_fNextSpawnAt;

	protected static const int TICK_MS = 5000;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		if (!m_aRoutes || m_aRoutes.IsEmpty())
			return false;
		foreach (WADE_RR_TrafficRoute route : m_aRoutes)
		{
			if (!route || !route.ParsePoints())
				return false;
		}
		return !m_sWaypointPrefab.IsEmpty() && m_aVehicles && !m_aVehicles.IsEmpty()
			&& m_aCharacters && !m_aCharacters.IsEmpty() && m_fMaxInterval >= m_fMinInterval;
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
		s_aActive = {};
		// First vehicle shortly after Match starts, then on the random interval.
		s_fNextSpawnAt = Now() + 10;
		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
		PrintFormat("WADE_RR | Civilian traffic active: %1 routes, up to %2 vehicles", m_aRoutes.Count(), m_iMaxActive);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static bool StopTraffic(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !manager || s_Manager != manager || manager != GC_LobbyManager.GetManager())
			return false;

		if (!s_Config || !s_aActive)
			return true;

		s_Config.m_iMaxActive = 0;
		for (int i = s_aActive.Count() - 1; i >= 0; i--)
		{
			WADE_RR_TrafficEntry entry = s_aActive[i];
			if (!entry.m_Vehicle || PlayerWithin(entry.m_Vehicle.GetOrigin(), s_Config.m_fPlayerClearance))
				continue;

			Despawn(entry);
			s_aActive.Remove(i);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static float Now()
	{
		return GetGame().GetWorld().GetWorldTime() * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != s_Manager || !s_Config)
		{
			GetGame().GetCallqueue().Remove(Tick);
			s_Manager = null;
			s_Config = null;
			s_aActive = null;
			return;
		}

		// Traffic stops spawning once the match has ended; vehicles already out are left alone.
		if (manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		float now = Now();
		UpdateActive(now);

		if (now >= s_fNextSpawnAt && s_aActive.Count() < s_Config.m_iMaxActive)
		{
			if (TrySpawn(now))
				s_fNextSpawnAt = now + Math.RandomFloatInclusive(s_Config.m_fMinInterval, s_Config.m_fMaxInterval);
			else
				s_fNextSpawnAt = now + 15;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void UpdateActive(float now)
	{
		for (int i = s_aActive.Count() - 1; i >= 0; i--)
		{
			WADE_RR_TrafficEntry entry = s_aActive[i];
			if (!entry.m_Vehicle || IsWrecked(entry))
			{
				// Shot up or destroyed: leave the wreck where it is and stop counting it.
				s_aActive.Remove(i);
				continue;
			}

			vector position = entry.m_Vehicle.GetOrigin();
			if (vector.DistanceXZ(position, entry.m_vLastPosition) > 5)
			{
				entry.m_vLastPosition = position;
				entry.m_fLastMovedAt = now;
			}

			bool arrived = vector.DistanceXZ(position, entry.m_vEnd) <= s_Config.m_fArriveRadius;
			bool stuck = now - entry.m_fLastMovedAt > s_Config.m_fStuckSeconds;
			bool expired = now - entry.m_fSpawnedAt > s_Config.m_fMaxLifetime;
			if ((arrived || stuck || expired) && !PlayerWithin(position, s_Config.m_fPlayerClearance))
			{
				Despawn(entry);
				s_aActive.Remove(i);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsWrecked(WADE_RR_TrafficEntry entry)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entry.m_Vehicle);
		if (damage && damage.GetState() == EDamageState.DESTROYED)
			return true;

		foreach (IEntity occupant : entry.m_aOccupants)
		{
			if (!occupant)
				continue;
			CompartmentAccessComponent access = CompartmentAccessComponent.Cast(occupant.FindComponent(CompartmentAccessComponent));
			SCR_DamageManagerComponent occupantDamage = SCR_DamageManagerComponent.GetDamageManager(occupant);
			if (access && access.IsInCompartment() && occupantDamage && occupantDamage.GetState() != EDamageState.DESTROYED)
				return false;
		}

		// Nobody alive is left inside: the civilians have fled or been killed.
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool PlayerWithin(vector position, float radius)
	{
		if (radius <= 0)
			return false;

		array<int> playerIds = {};
		PlayerManager playerManager = GetGame().GetPlayerManager();
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			IEntity controlled = playerManager.GetPlayerControlledEntity(playerId);
			if (controlled && vector.DistanceXZ(controlled.GetOrigin(), position) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool TrySpawn(float now)
	{
		array<WADE_RR_TrafficRoute> candidates = {};
		foreach (WADE_RR_TrafficRoute route : s_Config.m_aRoutes)
		{
			vector start = route.m_aPoints[0];
			if (PlayerWithin(start, s_Config.m_fPlayerClearance) || TrafficWithin(start, 30))
				continue;

			candidates.Insert(route);
		}

		if (candidates.IsEmpty())
			return false;

		WADE_RR_TrafficRoute chosen = candidates.GetRandomElement();
		return SpawnOnRoute(chosen, now);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool TrafficWithin(vector position, float radius)
	{
		foreach (WADE_RR_TrafficEntry entry : s_aActive)
		{
			if (entry.m_Vehicle && vector.DistanceXZ(entry.m_Vehicle.GetOrigin(), position) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SpawnOnRoute(WADE_RR_TrafficRoute route, float now)
	{
		BaseWorld world = GetGame().GetWorld();
		if (!PrepareWaypoints(route))
			return false;

		array<AIWaypoint> waypoints = route.m_aWaypoints;
		Resource resource = Resource.Load(s_Config.m_aVehicles.GetRandomElement());
		if (!resource || !resource.IsValid())
			return false;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		vector from = OnSurface(route.m_aPoints[0]);
		vector towards = OnSurface(route.m_aPoints[1]);
		vector direction = towards - from;
		direction[1] = 0;
		Math3D.DirectionAndUpMatrix(direction.Normalized(), vector.Up, parameters.Transform);
		from[1] = from[1] + 0.5;
		parameters.Transform[3] = from;
		IEntity vehicle = GetGame().SpawnEntityPrefab(resource, world, parameters);
		if (!vehicle)
			return false;

		WADE_RR_TrafficEntry entry = new WADE_RR_TrafficEntry();
		entry.m_Vehicle = vehicle;
		entry.m_vEnd = waypoints[waypoints.Count() - 1].GetOrigin();
		entry.m_fSpawnedAt = now;
		entry.m_fLastMovedAt = now;
		entry.m_vLastPosition = vehicle.GetOrigin();

		if (!FillSeats(entry))
		{
			Despawn(entry);
			return false;
		}

		foreach (AIWaypoint waypoint : waypoints)
			entry.m_Group.AddWaypoint(waypoint);

		s_aActive.Insert(entry);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static vector OnSurface(vector point)
	{
		point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
		return point;
	}

	//------------------------------------------------------------------------------------------------
	//! Creates the route's Move waypoints once (every point after the spawn point) and reuses them.
	protected static bool PrepareWaypoints(WADE_RR_TrafficRoute route)
	{
		if (route.m_aWaypoints && !route.m_aWaypoints.IsEmpty())
		{
			foreach (AIWaypoint existing : route.m_aWaypoints)
			{
				if (!existing)
				{
					route.m_aWaypoints = null;
					break;
				}
			}
			if (route.m_aWaypoints)
				return true;
		}

		Resource resource = Resource.Load(s_Config.m_sWaypointPrefab);
		if (!resource || !resource.IsValid())
			return false;

		route.m_aWaypoints = {};
		for (int i = 1; i < route.m_aPoints.Count(); i++)
		{
			EntitySpawnParams parameters = new EntitySpawnParams();
			parameters.TransformMode = ETransformMode.WORLD;
			parameters.Transform[3] = OnSurface(route.m_aPoints[i]);
			AIWaypoint waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
			if (!waypoint)
			{
				Print("WADE_RR | Civilian traffic: could not create a route waypoint", LogLevel.WARNING);
				route.m_aWaypoints = null;
				return false;
			}
			waypoint.SetCompletionRadius(15);
			route.m_aWaypoints.Insert(waypoint);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FillSeats(WADE_RR_TrafficEntry entry)
	{
		SCR_BaseCompartmentManagerComponent compartments = SCR_BaseCompartmentManagerComponent.Cast(entry.m_Vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!compartments)
			return false;

		array<BaseCompartmentSlot> slots = {};
		compartments.GetCompartments(slots);
		bool wantPassenger = Math.RandomFloat01() < s_Config.m_fPassengerChance;
		bool hasDriver;
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.IsOccupied() || !slot.IsCompartmentAccessible())
				continue;

			ECompartmentType type = slot.GetType();
			if (type == ECompartmentType.PILOT && hasDriver)
				continue;
			if (type == ECompartmentType.CARGO && (!hasDriver || !wantPassenger))
				continue;
			if (type != ECompartmentType.PILOT && type != ECompartmentType.CARGO)
				continue;

			IEntity occupant = slot.SpawnCharacterInCompartment(s_Config.m_aCharacters.GetRandomElement(), entry.m_Group, s_Config.m_sGroupPrefab);
			if (!occupant)
				continue;

			entry.m_aOccupants.Insert(occupant);
			if (type == ECompartmentType.PILOT)
				hasDriver = true;
			else
				wantPassenger = false;
		}

		return hasDriver && entry.m_Group;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Despawn(WADE_RR_TrafficEntry entry)
	{
		foreach (IEntity occupant : entry.m_aOccupants)
		{
			if (occupant)
				SCR_EntityHelper.DeleteEntityAndChildren(occupant);
		}

		if (entry.m_Vehicle)
			SCR_EntityHelper.DeleteEntityAndChildren(entry.m_Vehicle);

		if (entry.m_Group)
			SCR_EntityHelper.DeleteEntityAndChildren(entry.m_Group);
	}
}
