//! A driven military vehicle managed by the base life script.
class WADE_RR_BaseVehicle
{
	IEntity m_Vehicle;
	AIGroup m_Group;
	ref array<IEntity> m_aOccupants = {};
	ref array<vector> m_aRoute = {};
	bool m_bPatrol;        //!< true: drives the route back and forth for the whole match
	int m_iStage;          //!< visitors: 0 driving in, 1 parked, 2 driving out
	float m_fStageAt;
	vector m_vTarget;
}

//! Ranger Raid: makes the objective look lived in. Parks empty vehicles in the base's garages and
//! sheds, walks an officer around the command trucks, drives military vehicles in and out of the base
//! and sends a couple of UAZs on patrol along the roads in the AO.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid base life")]
class WADE_RR_BaseLifeScript : GC_MissionScript
{
	[Attribute("7600 0 4930", UIWidgets.Coords, "Centre of the base, X 0 Z.")]
	vector m_vBaseCenter;

	[Attribute("260", UIWidgets.EditBox, "Radius of the base in metres, used to find garages and sheds.", params: "50 1000")]
	float m_fBaseRadius;

	[Attribute("", UIWidgets.EditBox, "Words that mark a garage, shed or hangar in a building's prefab name.")]
	ref array<string> m_aShelterWords;

	[Attribute("", UIWidgets.ResourceNamePicker, "Empty vehicles parked in the garages, picked at random.", "et")]
	ref array<ResourceName> m_aParkedVehicles;

	[Attribute("4", UIWidgets.EditBox, "Most empty vehicles to park.", params: "0 20")]
	int m_iMaxParked;

	[Attribute("", UIWidgets.ResourceNamePicker, "Officer character.", "et")]
	ResourceName m_sOfficer;

	[Attribute("", UIWidgets.EditBox, "Points the officer walks between, as 'X Z; X Z; ...'.")]
	string m_sOfficerPoints;

	[Attribute("", UIWidgets.ResourceNamePicker, "Driver and passenger characters for military vehicles.", "et")]
	ref array<ResourceName> m_aCrew;

	[Attribute("", UIWidgets.ResourceNamePicker, "Vehicles that drive in and out of the base.", "et")]
	ref array<ResourceName> m_aVisitorVehicles;

	[Attribute("", UIWidgets.EditBox, "Routes into the base, each 'X Z; X Z; ...' from outside the AO to a parking spot. Separate routes with '|'.")]
	string m_sVisitorRoutes;

	[Attribute("150", UIWidgets.EditBox, "Shortest gap in seconds between visiting vehicles.", params: "30 3600")]
	float m_fVisitorMinGap;

	[Attribute("300", UIWidgets.EditBox, "Longest gap in seconds between visiting vehicles.", params: "30 3600")]
	float m_fVisitorMaxGap;

	[Attribute("120", UIWidgets.EditBox, "Seconds a visiting vehicle stays parked before leaving.", params: "10 3600")]
	float m_fVisitorStay;

	[Attribute("", UIWidgets.ResourceNamePicker, "Patrol vehicles, one per patrol route.", "et")]
	ref array<ResourceName> m_aPatrolVehicles;

	[Attribute("", UIWidgets.EditBox, "Patrol routes, each 'X Z; X Z; ...', driven back and forth. Separate routes with '|'.")]
	string m_sPatrolRoutes;

	[Attribute("{DF688F0BC937BFC7}Prefabs/Groups/CIV/Group_CIV_Base.et", UIWidgets.ResourceNamePicker, "Empty group prefab of the garrison's faction.", "et")]
	ResourceName m_sGroupPrefab;

	[Attribute("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et", UIWidgets.ResourceNamePicker, "Move waypoint prefab.", "et")]
	ResourceName m_sMovePrefab;

	[Attribute("{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et", UIWidgets.ResourceNamePicker, "Walking waypoint prefab for the officer.", "et")]
	ResourceName m_sWalkPrefab;

	protected GC_LobbyManager m_Manager;
	protected ref array<ref WADE_RR_BaseVehicle> m_aDriven = {};
	protected ref array<ref array<vector>> m_aVisitorRouteList = {};
	protected float m_fNextVisitor;
	protected SCR_AIGroup m_Officer;
	protected ref array<vector> m_aOfficerPoints = {};
	protected ref array<IEntity> m_aSpawnedWaypoints = {};

	protected static ref array<ref WADE_RR_BaseLifeScript> s_aRunning;
	protected static ref array<IEntity> s_aShelters;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;
		if (!s_aRunning)
			s_aRunning = {};
		if (s_aRunning.Contains(this))
			return true;
		s_aRunning.Insert(this);
		m_Manager = manager;

		int parked = ParkVehicles();
		SpawnOfficer();

		array<string> routes = {};
		m_sVisitorRoutes.Split("|", routes, true);
		foreach (string route : routes)
		{
			array<vector> points = ParsePoints(route);
			if (points.Count() >= 2)
				m_aVisitorRouteList.Insert(points);
		}

		routes.Clear();
		m_sPatrolRoutes.Split("|", routes, true);
		int patrols;
		foreach (int i, string route : routes)
		{
			if (!m_aPatrolVehicles || m_aPatrolVehicles.IsEmpty())
				break;
			array<vector> points = ParsePoints(route);
			if (points.Count() >= 2 && SpawnDriven(m_aPatrolVehicles[i % m_aPatrolVehicles.Count()], points, true))
				patrols++;
		}

		m_fNextVisitor = Now() + Math.RandomFloatInclusive(60, 120);
		GetGame().GetCallqueue().CallLater(Tick, 5000, true);
		PrintFormat("WADE_RR | Base life: %1 parked vehicles, %2 patrols, %3 visitor routes", parked, patrols, m_aVisitorRouteList.Count());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected float Now()
	{
		return GetGame().GetWorld().GetWorldTime() / 1000;
	}

	//------------------------------------------------------------------------------------------------
	protected array<vector> ParsePoints(string text)
	{
		array<vector> points = {};
		array<string> pairs = {};
		text.Split(";", pairs, true);
		foreach (string pair : pairs)
		{
			array<string> parts = {};
			pair.Trim().Split(" ", parts, true);
			if (parts.Count() < 2)
				continue;
			points.Insert(OnSurface(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat())));
		}
		return points;
	}

	//------------------------------------------------------------------------------------------------
	protected vector OnSurface(vector point)
	{
		point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
		return point;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CollectShelter(IEntity entity)
	{
		s_aShelters.Insert(entity);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts an empty vehicle inside each garage-like building in the base, up to the limit.
	protected int ParkVehicles()
	{
		if (!m_aParkedVehicles || m_aParkedVehicles.IsEmpty() || !m_aShelterWords || m_aShelterWords.IsEmpty() || m_iMaxParked <= 0)
			return 0;

		s_aShelters = {};
		vector center = OnSurface(m_vBaseCenter);
		vector extent = Vector(m_fBaseRadius, m_fBaseRadius, m_fBaseRadius);
		GetGame().GetWorld().QueryEntitiesByAABB(center - extent, center + extent, CollectShelter, null, EQueryEntitiesFlags.STATIC);

		int parked;
		foreach (IEntity building : s_aShelters)
		{
			if (parked >= m_iMaxParked)
				break;
			if (!building || vector.DistanceSq(center, building.GetOrigin()) > m_fBaseRadius * m_fBaseRadius)
				continue;
			EntityPrefabData data = building.GetPrefabData();
			if (!data)
				continue;
			string name = data.GetPrefabName();
			name.ToLower();
			bool match;
			foreach (string word : m_aShelterWords)
			{
				string lower = word;
				lower.ToLower();
				if (name.Contains(lower))
				{
					match = true;
					break;
				}
			}
			if (!match)
				continue;

			vector mins, maxs;
			building.GetBounds(mins, maxs);
			vector size = maxs - mins;
			if (Math.Max(size[0], size[2]) < 7 || Math.Min(size[0], size[2]) < 3.5)
				continue;

			vector transform[4];
			building.GetWorldTransform(transform);
			// Face the vehicle along the building's long side.
			vector forward = transform[2];
			if (size[0] > size[2])
				forward = transform[0];
			forward[1] = 0;
			vector centre = building.CoordToParent((mins + maxs) * 0.5);
			centre = OnSurface(centre);
			centre[1] = centre[1] + 0.3;

			Resource resource = Resource.Load(m_aParkedVehicles.GetRandomElement());
			if (!resource || !resource.IsValid())
				continue;
			EntitySpawnParams parameters = new EntitySpawnParams();
			parameters.TransformMode = ETransformMode.WORLD;
			Math3D.DirectionAndUpMatrix(forward.Normalized(), vector.Up, parameters.Transform);
			parameters.Transform[3] = centre;
			if (GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters))
			{
				parked++;
				PrintFormat("WADE_RR | Base life: parked a vehicle in %1 at %2", data.GetPrefabName(), centre);
			}
		}
		s_aShelters = null;
		return parked;
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnOfficer()
	{
		m_aOfficerPoints = ParsePoints(m_sOfficerPoints);
		if (m_sOfficer.IsEmpty() || m_aOfficerPoints.IsEmpty())
			return;

		Resource groupResource = Resource.Load(m_sGroupPrefab);
		Resource officerResource = Resource.Load(m_sOfficer);
		if (!groupResource || !groupResource.IsValid() || !officerResource || !officerResource.IsValid())
			return;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[3] = m_aOfficerPoints[0];
		m_Officer = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(groupResource, GetGame().GetWorld(), parameters));
		if (!m_Officer)
			return;
		IEntity officer = GetGame().SpawnEntityPrefab(officerResource, GetGame().GetWorld(), parameters);
		if (officer)
			m_Officer.AddAIEntityToGroup(officer);
		WalkOfficer();
	}

	//------------------------------------------------------------------------------------------------
	protected void WalkOfficer()
	{
		if (!m_Officer || m_Officer.GetAgentsCount() == 0 || m_Officer.GetCurrentWaypoint())
			return;
		AIWaypoint waypoint = MakeWaypoint(m_sWalkPrefab, m_aOfficerPoints.GetRandomElement(), 4);
		if (waypoint)
			m_Officer.AddWaypoint(waypoint);
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint MakeWaypoint(ResourceName prefab, vector position, float radius)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[3] = position;
		AIWaypoint waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
		if (!waypoint)
			return null;
		waypoint.SetCompletionRadius(radius);
		m_aSpawnedWaypoints.Insert(waypoint);
		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SpawnDriven(ResourceName prefab, array<vector> route, bool patrol)
	{
		if (!m_aCrew || m_aCrew.IsEmpty())
			return false;
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return false;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		vector from = route[0];
		vector direction = route[1] - from;
		direction[1] = 0;
		Math3D.DirectionAndUpMatrix(direction.Normalized(), vector.Up, parameters.Transform);
		from[1] = from[1] + 0.5;
		parameters.Transform[3] = from;
		IEntity vehicle = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters);
		if (!vehicle)
			return false;

		WADE_RR_BaseVehicle entry = new WADE_RR_BaseVehicle();
		entry.m_Vehicle = vehicle;
		entry.m_bPatrol = patrol;
		entry.m_aRoute.Copy(route);
		entry.m_fStageAt = Now();

		SCR_BaseCompartmentManagerComponent compartments = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		array<BaseCompartmentSlot> slots = {};
		if (compartments)
			compartments.GetCompartments(slots);
		bool hasDriver;
		int seated;
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.IsOccupied() || !slot.IsCompartmentAccessible() || seated >= 2)
				continue;
			ECompartmentType type = slot.GetType();
			if (type == ECompartmentType.PILOT && hasDriver)
				continue;
			if (type != ECompartmentType.PILOT && !hasDriver)
				continue;
			IEntity occupant = slot.SpawnCharacterInCompartment(m_aCrew.GetRandomElement(), entry.m_Group, m_sGroupPrefab);
			if (!occupant)
				continue;
			entry.m_aOccupants.Insert(occupant);
			seated++;
			if (type == ECompartmentType.PILOT)
				hasDriver = true;
		}
		if (!hasDriver || !entry.m_Group)
		{
			Despawn(entry);
			return false;
		}

		Drive(entry, route, 1);
		m_aDriven.Insert(entry);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Drive(WADE_RR_BaseVehicle entry, array<vector> route, int first)
	{
		array<AIWaypoint> old = {};
		entry.m_Group.GetWaypoints(old);
		foreach (AIWaypoint waypoint : old)
			entry.m_Group.RemoveWaypoint(waypoint);
		for (int i = first; i < route.Count(); i++)
		{
			AIWaypoint waypoint = MakeWaypoint(m_sMovePrefab, route[i], 15);
			if (waypoint)
				entry.m_Group.AddWaypoint(waypoint);
		}
		entry.m_vTarget = route[route.Count() - 1];
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			GetGame().GetCallqueue().Remove(Tick);
			if (s_aRunning)
				s_aRunning.RemoveItem(this);
			return;
		}

		WalkOfficer();
		float now = Now();

		for (int i = m_aDriven.Count() - 1; i >= 0; i--)
		{
			WADE_RR_BaseVehicle entry = m_aDriven[i];
			if (!entry.m_Vehicle || !entry.m_Group || entry.m_Group.GetAgentsCount() == 0 || InCombat(entry.m_Group))
			{
				// Shot up, abandoned or fighting: leave it to the AI from here on.
				m_aDriven.Remove(i);
				continue;
			}
			bool arrived = vector.DistanceXZ(entry.m_Vehicle.GetOrigin(), entry.m_vTarget) < 20 || !entry.m_Group.GetCurrentWaypoint();
			if (entry.m_bPatrol)
			{
				if (arrived)
				{
					array<vector> back = {};
					for (int p = entry.m_aRoute.Count() - 1; p >= 0; p--)
						back.Insert(entry.m_aRoute[p]);
					entry.m_aRoute = back;
					Drive(entry, back, 1);
				}
				continue;
			}

			if (entry.m_iStage == 0 && arrived)
			{
				entry.m_iStage = 1;
				entry.m_fStageAt = now;
			}
			else if (entry.m_iStage == 1 && now - entry.m_fStageAt > m_fVisitorStay)
			{
				array<vector> leave = {};
				for (int p = entry.m_aRoute.Count() - 1; p >= 0; p--)
					leave.Insert(entry.m_aRoute[p]);
				Drive(entry, leave, 1);
				entry.m_iStage = 2;
				entry.m_fStageAt = now;
			}
			else if (entry.m_iStage == 2 && arrived && !PlayerWithin(entry.m_Vehicle.GetOrigin(), 300))
			{
				Despawn(entry);
				m_aDriven.Remove(i);
			}
		}

		if (now >= m_fNextVisitor && !m_aVisitorRouteList.IsEmpty() && m_aVisitorVehicles && !m_aVisitorVehicles.IsEmpty())
		{
			array<vector> route = m_aVisitorRouteList.GetRandomElement();
			if (!PlayerWithin(route[0], 300))
				SpawnDriven(m_aVisitorVehicles.GetRandomElement(), route, false);
			m_fNextVisitor = now + Math.RandomFloatInclusive(m_fVisitorMinGap, m_fVisitorMaxGap);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool InCombat(AIGroup group)
	{
		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
		return info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS;
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlayerWithin(vector position, float radius)
	{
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
	protected void Despawn(WADE_RR_BaseVehicle entry)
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

//! Ranger Raid: moves a named waypoint next to a named entity before anything uses it, so guards
//! defend the command truck wherever it has been parked in the editor.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid: move waypoint to entity")]
class WADE_RR_AnchorScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Waypoint to move.")]
	string m_sWaypoint;

	[Attribute("", UIWidgets.EditBox, "Entity to move it next to.")]
	string m_sAnchor;

	[Attribute("6", UIWidgets.EditBox, "Distance beside the entity, in metres.", params: "0 50")]
	float m_fOffset;

	[Attribute("20", UIWidgets.EditBox, "Completion radius given to the waypoint, in metres.", params: "2 200")]
	float m_fRadius;

	override bool Run(GC_LobbyManager manager)
	{
		BaseWorld world = GetGame().GetWorld();
		AIWaypoint waypoint = AIWaypoint.Cast(world.FindEntityByName(m_sWaypoint));
		IEntity anchor = world.FindEntityByName(m_sAnchor);
		if (!waypoint || !anchor)
		{
			PrintFormat("WADE_RR | Anchor: missing %1 or %2", m_sWaypoint, m_sAnchor);
			return false;
		}
		vector transform[4];
		anchor.GetWorldTransform(transform);
		vector position = transform[3] + transform[0] * m_fOffset;
		position[1] = world.GetSurfaceY(position[0], position[2]);
		waypoint.SetOrigin(position);
		waypoint.SetCompletionRadius(m_fRadius);
		PrintFormat("WADE_RR | Anchor: %1 moved beside %2 at %3", m_sWaypoint, m_sAnchor, position);
		return true;
	}
}
