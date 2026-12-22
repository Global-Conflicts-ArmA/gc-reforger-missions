enum WADE_RR_EMortarState
{
	RIDING,
	MOVING,
	SETTING_UP,
	DRAWING_SHELLS,
	READY,
	FIRING,
	DONE
}

//! Ranger Raid: QRF mortar team. Rides in a convoy truck, carries the tube a short way off when it
//! dismounts and sets it up. Shells are real items stocked in the convoy trucks: the crew walks to the
//! nearest truck and draws them, so wrecked trucks or an empty load stop the fire. Every fire mission goes
//! onto the last place a Russian soldier actually saw a Ranger, and the target is updated between missions.
//! Part of WADE_RR_ConvoyScript, which starts it and tells it when to dismount.
[BaseContainerProps(), BaseContainerCustomStringTitleField("QRF mortar team")]
class WADE_RR_MortarTeam
{
	[Attribute("", UIWidgets.EditBox, "Entity name of the AI group that crews the mortar.")]
	string m_sGroup;

	[Attribute("", UIWidgets.EditBox, "Entity names of the trucks that carry the shells.")]
	ref array<string> m_aTrucks;

	[Attribute("12", UIWidgets.EditBox, "Shells stocked in each truck.", params: "0 100")]
	int m_iShellsPerTruck;

	[Attribute("6", UIWidgets.EditBox, "Rounds in one fire mission.", params: "1 20")]
	int m_iRounds;

	[Attribute("120", UIWidgets.EditBox, "Seconds between fire missions. The target is updated each time.", params: "30 900")]
	float m_fInterval;

	[Attribute("300", UIWidgets.EditBox, "Hold fire when nobody has seen the enemy for this long, in seconds.", params: "30 3600")]
	float m_fMaxSightingAge;

	[Attribute("30", UIWidgets.EditBox, "Random error applied to each fire mission, in metres.", params: "0 300")]
	float m_fScatter;

	[Attribute("60", UIWidgets.EditBox, "Hold fire while friendly soldiers are this close to the target, in metres.", params: "0 500")]
	float m_fSafeDistance;

	[Attribute("120", UIWidgets.EditBox, "Closest target the mortar fires at, in metres.", params: "80 1000")]
	float m_fMinRange;

	[Attribute("20", UIWidgets.EditBox, "Seconds the crew needs to set up the tube.", params: "0 300")]
	float m_fSetupSeconds;

	[Attribute("RHS_USAF", UIWidgets.EditBox, "Faction the mortar fires at.")]
	string m_sTargetFaction;

	[Attribute("RHS_AFRF", UIWidgets.EditBox, "Faction whose soldiers report sightings.")]
	string m_sOwnFaction;

	[Attribute("{D1FFE458E8AC4BDB}Prefabs/Weapons/Mortars/2B14/Mortar_2B14.et", UIWidgets.ResourceNamePicker, "Mortar set up by the crew.", "et")]
	ResourceName m_sMortarPrefab;

	[Attribute("{98EC9C526AFBA282}Prefabs/Weapons/Ammo/Ammo_Shell_82mm_HE_O832DU.et", UIWidgets.ResourceNamePicker, "Shell stocked in the trucks. Must be the mortar's high explosive shell.", "et")]
	ResourceName m_sShellPrefab;

	[Attribute("WP_QRF_SAD", UIWidgets.EditBox, "Search waypoint used when the crew runs out of work and joins the hunt.")]
	string m_sFallbackWaypoint;

	protected static const ResourceName MOVE_WAYPOINT = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	protected static const ResourceName FIRE_WAYPOINT = "{C524700A27CFECDD}Prefabs/AI/Waypoints/AIWaypoint_ArtillerySupport.et";
	protected static const float TRUCK_REACH = 9;
	protected static const float TUBE_REACH = 7;
	protected static const int SHELLS_IN_HAND = 3;

	protected GC_LobbyManager m_Manager;
	protected WADE_RR_EMortarState m_eState = WADE_RR_EMortarState.RIDING;
	protected float m_fStateSince;
	protected float m_fNextLook;
	protected float m_fNextFire;
	protected ref set<string> m_sStocked = new set<string>();
	protected IEntity m_Tube;
	protected AIWaypoint m_Waypoint;
	protected vector m_vPosition;
	protected string m_sSupplyTruck;
	protected int m_iCarried;
	protected int m_iToHand;
	protected int m_iHanded;
	protected IEntity m_Gunner;
	protected bool m_bHeld;

	protected bool m_bSighted;
	protected vector m_vSighting;
	protected float m_fSightingTime;
	protected ref array<vector> m_aSpots = {};
	protected ref array<float> m_aSpotTimes = {};
	protected static const float SPOT_SIZE = 40;
	protected static const int MAX_SPOTS = 24;
	protected ref WADE_RR_HuntScript m_Hunt;

	protected static ref array<ref WADE_RR_MortarTeam> s_aRunning;

	//------------------------------------------------------------------------------------------------
	protected bool IsValid()
	{
		return !m_sGroup.IsEmpty() && m_aTrucks && !m_aTrucks.IsEmpty() && !m_sMortarPrefab.IsEmpty() && !m_sShellPrefab.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! Starts with the convoy, so the trucks are stocked and sightings are remembered before the drop.
	void Start(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return;
		if (!s_aRunning)
			s_aRunning = {};
		if (s_aRunning.Contains(this))
			return;
		m_Manager = manager;
		s_aRunning.Insert(this);
		GetGame().GetCallqueue().CallLater(Tick, 2000, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the convoy when the truck carrying the crew has stopped and the crew is getting out.
	void Dismounted()
	{
		if (m_eState != WADE_RR_EMortarState.RIDING)
			return;
		SCR_AIGroup group = Crew();
		if (!group)
			return;
		vector from = CrewPosition(group);
		m_vPosition = FindPosition(from);
		Order(group, MOVE_WAYPOINT, m_vPosition, 3);
		SetState(WADE_RR_EMortarState.MOVING);
		PrintFormat("WADE_RR | Mortar %1: dismounted, setting up %2 m away", m_sGroup, vector.DistanceXZ(from, m_vPosition));
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Tick);
		DeleteWaypoint();
		if (s_aRunning)
			s_aRunning.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		StockTrucks();
		float now = GetGame().GetWorld().GetWorldTime();
		if (now >= m_fNextLook)
		{
			m_fNextLook = now + 5000;
			UpdateSighting();
		}
		if (m_eState == WADE_RR_EMortarState.RIDING)
			return;

		SCR_AIGroup group = Crew();
		if (!group || group.GetAgentsCount() == 0)
		{
			PrintFormat("WADE_RR | Mortar %1: crew is dead", m_sGroup);
			Stop();
			return;
		}
		if (m_eState > WADE_RR_EMortarState.SETTING_UP && !TubeUsable())
		{
			Finish(group, "tube lost");
			return;
		}

		float seconds = (now - m_fStateSince) / 1000;
		switch (m_eState)
		{
			case WADE_RR_EMortarState.MOVING:
				if (NearestCrewman(group, m_vPosition, TUBE_REACH))
					SetState(WADE_RR_EMortarState.SETTING_UP);
				else if (seconds > 90)
				{
					// Pinned down on the way: set up near where the crew is now.
					m_vPosition = FindPosition(CrewPosition(group));
					Order(group, MOVE_WAYPOINT, m_vPosition, 3);
					SetState(WADE_RR_EMortarState.MOVING);
				}
				break;

			case WADE_RR_EMortarState.SETTING_UP:
				if (seconds >= m_fSetupSeconds)
					SetUpTube(group);
				break;

			case WADE_RR_EMortarState.DRAWING_SHELLS:
				DrawShells(group, seconds);
				break;

			case WADE_RR_EMortarState.READY:
				if (now >= m_fNextFire)
					TryFire(group, now);
				break;

			case WADE_RR_EMortarState.FIRING:
				UpdateFire(group, seconds);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetState(WADE_RR_EMortarState state)
	{
		m_eState = state;
		m_fStateSince = GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup Crew()
	{
		return SCR_AIGroup.Cast(GetGame().GetWorld().FindEntityByName(m_sGroup));
	}

	//------------------------------------------------------------------------------------------------
	protected vector CrewPosition(SCR_AIGroup group)
	{
		IEntity leader = group.GetLeaderEntity();
		if (leader)
			return leader.GetOrigin();
		return group.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity NearestCrewman(SCR_AIGroup group, vector position, float reach)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		IEntity nearest;
		float best = reach;
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;
			IEntity soldier = agent.GetControlledEntity();
			if (!soldier || !IsAlive(soldier))
				continue;
			float distance = vector.Distance(soldier.GetOrigin(), position);
			if (distance > best)
				continue;
			best = distance;
			nearest = soldier;
		}
		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsAlive(IEntity entity)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entity);
		return !damage || damage.GetState() != EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	protected bool TubeUsable()
	{
		return m_Tube && IsAlive(m_Tube);
	}

	//------------------------------------------------------------------------------------------------
	// Sightings
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	//! Newest sighting in the memory of any friendly AI group. It is kept here, so it outlives the soldier
	//! who made it. Player positions are never read.
	protected void UpdateSighting()
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		if (!aiWorld)
			return;
		array<AIAgent> agents = {};
		aiWorld.GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_AIGroup group = SCR_AIGroup.Cast(agent);
			if (!group || !group.GetFaction() || group.GetFaction().GetFactionKey() != m_sOwnFaction)
				continue;
			SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
			if (!utility || !utility.m_Perception)
				continue;
			foreach (SCR_AITargetInfo target : utility.m_Perception.m_aTargets)
			{
				if (!target || !target.m_Faction || target.m_Faction.GetFactionKey() != m_sTargetFaction)
					continue;
				if (target.m_eCategory == EAITargetInfoCategory.DESTROYED || target.m_eCategory == EAITargetInfoCategory.DISARMED)
					continue;
				if (target.m_vWorldPos == vector.Zero)
					continue;
				RememberSpot(target.m_vWorldPos, target.m_fTimestamp);
				if (m_bSighted && target.m_fTimestamp <= m_fSightingTime)
					continue;
				m_bSighted = true;
				m_vSighting = target.m_vWorldPos;
				m_fSightingTime = target.m_fTimestamp;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the latest sighting for each spot, so there is another target when friendlies are on the newest one.
	protected void RememberSpot(vector position, float time)
	{
		foreach (int i, vector spot : m_aSpots)
		{
			if (vector.DistanceXZ(spot, position) > SPOT_SIZE)
				continue;
			if (time > m_aSpotTimes[i])
			{
				m_aSpots[i] = position;
				m_aSpotTimes[i] = time;
			}
			return;
		}
		if (m_aSpots.Count() >= MAX_SPOTS)
		{
			int oldest;
			foreach (int j, float seen : m_aSpotTimes)
			{
				if (seen < m_aSpotTimes[oldest])
					oldest = j;
			}
			if (time <= m_aSpotTimes[oldest])
				return;
			m_aSpots.RemoveOrdered(oldest);
			m_aSpotTimes.RemoveOrdered(oldest);
		}
		m_aSpots.Insert(position);
		m_aSpotTimes.Insert(time);
	}

	//------------------------------------------------------------------------------------------------
	//! The most recent sighting the mortar can hit without friendlies next to it.
	protected bool PickTarget(out vector target, out float age, out bool blocked)
	{
		PerceptionManager perception = GetGame().GetPerceptionManager();
		if (!perception)
			return false;
		float now = perception.GetTime();
		bool found;
		foreach (int i, vector spot : m_aSpots)
		{
			float seen = now - m_aSpotTimes[i];
			if (seen > m_fMaxSightingAge || (found && seen >= age) || vector.DistanceXZ(spot, m_vPosition) < m_fMinRange)
				continue;
			if (FriendliesNear(spot))
			{
				blocked = true;
				continue;
			}
			target = spot;
			age = seen;
			found = true;
		}
		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected float SightingAge()
	{
		PerceptionManager perception = GetGame().GetPerceptionManager();
		if (!m_bSighted || !perception)
			return float.MAX;
		return perception.GetTime() - m_fSightingTime;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FriendliesNear(vector position)
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		if (!aiWorld)
			return false;
		array<AIAgent> agents = {};
		aiWorld.GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraCharacter soldier = SCR_ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !soldier.GetFaction() || soldier.GetFaction().GetFactionKey() != m_sOwnFaction || !IsAlive(soldier))
				continue;
			if (vector.DistanceXZ(soldier.GetOrigin(), position) < m_fSafeDistance)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	// Setting up
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	//! Level ground near the truck with open sky, on the far side from the enemy when he has been seen.
	protected vector FindPosition(vector center)
	{
		vector best = center;
		float bestScore = -1;
		for (int i = 0; i < 40; i++)
		{
			float angle = Math.RandomFloat(0, Math.PI2);
			float radius = Math.RandomFloat(15, 40);
			vector point = center + Vector(Math.Cos(angle) * radius, 0, Math.Sin(angle) * radius);
			point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			if (!IsOpenGround(point))
				continue;
			float score = 1;
			if (m_bSighted)
				score = vector.DistanceXZ(point, m_vSighting);
			if (score <= bestScore)
				continue;
			bestScore = score;
			best = point;
			if (!m_bSighted)
				break;
		}
		if (bestScore < 0)
			PrintFormat("WADE_RR | Mortar %1: no open ground near %2", m_sGroup, center);
		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOpenGround(vector point)
	{
		BaseWorld world = GetGame().GetWorld();
		if (point[1] < 1)
			return false;
		for (int side = 0; side < 4; side++)
		{
			float angle = side * Math.PI_HALF;
			float height = world.GetSurfaceY(point[0] + Math.Cos(angle) * 1.5, point[2] + Math.Sin(angle) * 1.5);
			if (Math.AbsFloat(height - point[1]) > 0.35)
				return false;
		}
		TraceSphere trace = new TraceSphere();
		trace.Radius = 1.2;
		trace.Start = point + "0 40 0";
		trace.End = point + "0 1.5 0";
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		if (world.TraceMove(trace, null) < 1)
			return false;
		if (!m_bSighted)
			return true;

		// Keep the line of fire clear of trees and roofs.
		vector direction = m_vSighting - point;
		direction[1] = 0;
		direction.Normalize();
		TraceParam line = new TraceParam();
		line.Start = point + "0 1.6 0";
		line.End = line.Start + direction * 40 + "0 45 0";
		line.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		line.LayerMask = EPhysicsLayerPresets.Projectile;
		return world.TraceMove(line, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetUpTube(SCR_AIGroup group)
	{
		Resource resource = Resource.Load(m_sMortarPrefab);
		if (!resource || !resource.IsValid())
		{
			Finish(group, "mortar prefab missing");
			return;
		}
		vector forward = "0 0 1";
		if (m_bSighted)
		{
			forward = m_vSighting - m_vPosition;
			forward[1] = 0;
			forward.Normalize();
		}
		vector transform[4];
		Math3D.DirectionAndUpMatrix(forward, vector.Up, transform);
		transform[3] = m_vPosition;
		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform = transform;
		m_Tube = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters);
		if (!m_Tube)
		{
			Finish(group, "mortar did not spawn");
			return;
		}
		PrintFormat("WADE_RR | Mortar %1: tube is up at %2", m_sGroup, m_vPosition);
		SetState(WADE_RR_EMortarState.READY);
		Resupply(group);
	}

	//------------------------------------------------------------------------------------------------
	// Shells
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageManagerComponent Inventory(IEntity entity)
	{
		if (!entity)
			return null;
		return InventoryStorageManagerComponent.Cast(entity.FindComponent(InventoryStorageManagerComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_PrefabNamePredicate ShellFilter()
	{
		SCR_PrefabNamePredicate filter = new SCR_PrefabNamePredicate();
		filter.prefabName = m_sShellPrefab;
		return filter;
	}

	//------------------------------------------------------------------------------------------------
	protected void StockTrucks()
	{
		if (m_sStocked.Count() == m_aTrucks.Count())
			return;
		foreach (string name : m_aTrucks)
		{
			if (m_sStocked.Contains(name))
				continue;
			IEntity truck = GetGame().GetWorld().FindEntityByName(name);
			InventoryStorageManagerComponent inventory = Inventory(truck);
			if (!inventory)
				continue;
			m_sStocked.Insert(name);
			int loaded;
			for (int i = 0; i < m_iShellsPerTruck; i++)
			{
				if (inventory.TrySpawnPrefabToStorage(m_sShellPrefab))
					loaded++;
			}
			PrintFormat("WADE_RR | Mortar %1: %2 shells in %3", m_sGroup, loaded, name);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int ShellsIn(IEntity entity)
	{
		InventoryStorageManagerComponent inventory = Inventory(entity);
		if (!inventory)
			return 0;
		array<IEntity> shells = {};
		return inventory.FindItems(shells, ShellFilter(), EStoragePurpose.PURPOSE_ANY);
	}

	//------------------------------------------------------------------------------------------------
	protected int TakeShells(IEntity entity, int limit)
	{
		InventoryStorageManagerComponent inventory = Inventory(entity);
		if (!inventory)
			return 0;
		array<IEntity> shells = {};
		inventory.FindItems(shells, ShellFilter(), EStoragePurpose.PURPOSE_ANY);
		int taken;
		foreach (IEntity shell : shells)
		{
			if (taken >= limit)
				break;
			if (shell && inventory.TryDeleteItem(shell))
				taken++;
		}
		return taken;
	}

	//------------------------------------------------------------------------------------------------
	//! Nearest truck that still runs a load of shells, within walking distance of the tube.
	protected IEntity SupplyTruck()
	{
		IEntity nearest;
		float best = 250;
		foreach (string name : m_aTrucks)
		{
			IEntity truck = GetGame().GetWorld().FindEntityByName(name);
			if (!truck || !IsAlive(truck) || ShellsIn(truck) == 0)
				continue;
			float distance = vector.DistanceXZ(truck.GetOrigin(), m_vPosition);
			if (distance >= best)
				continue;
			best = distance;
			nearest = truck;
			m_sSupplyTruck = name;
		}
		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the crew for shells when it does not hold a full fire mission.
	protected void Resupply(SCR_AIGroup group)
	{
		if (m_iCarried >= m_iRounds)
			return;
		IEntity truck = SupplyTruck();
		if (truck)
		{
			Order(group, MOVE_WAYPOINT, truck.GetOrigin(), 6);
			SetState(WADE_RR_EMortarState.DRAWING_SHELLS);
			return;
		}
		if (m_iCarried == 0)
			Finish(group, "out of shells");
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawShells(SCR_AIGroup group, float seconds)
	{
		IEntity truck = GetGame().GetWorld().FindEntityByName(m_sSupplyTruck);
		if (truck && IsAlive(truck))
		{
			// A truck is long, so give the crew more room once it has had time to get there.
			float reach = TRUCK_REACH;
			if (seconds > 60)
				reach = 25;
			if (!NearestCrewman(group, truck.GetOrigin(), reach))
			{
				if (seconds < 150)
					return;
				Order(group, MOVE_WAYPOINT, truck.GetOrigin(), 6);
				SetState(WADE_RR_EMortarState.DRAWING_SHELLS);
				return;
			}
			int drawn = TakeShells(truck, m_iRounds - m_iCarried);
			m_iCarried += drawn;
			PrintFormat("WADE_RR | Mortar %1: drew %2 shells from %3, %4 left in it", m_sGroup, drawn, m_sSupplyTruck, ShellsIn(truck));
		}
		SetState(WADE_RR_EMortarState.READY);
		Resupply(group);
		if (m_eState == WADE_RR_EMortarState.READY)
			Order(group, MOVE_WAYPOINT, m_vPosition, 3);
	}

	//------------------------------------------------------------------------------------------------
	// Fire missions
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	protected void TryFire(SCR_AIGroup group, float now)
	{
		if (m_iCarried == 0 || SightingAge() > m_fMaxSightingAge)
			return;
		IEntity gunner = NearestCrewman(group, m_vPosition, TUBE_REACH);
		if (!gunner)
		{
			if (!group.GetCurrentWaypoint())
				Order(group, MOVE_WAYPOINT, m_vPosition, 3);
			return;
		}
		vector spot;
		float age;
		bool blocked;
		if (!PickTarget(spot, age, blocked))
		{
			if (blocked && !m_bHeld)
				PrintFormat("WADE_RR | Mortar %1: holding, friendlies near every target", m_sGroup);
			m_bHeld = blocked;
			return;
		}
		m_bHeld = false;

		m_Gunner = gunner;
		m_iHanded = 0;
		m_iToHand = Math.Min(m_iCarried, m_iRounds);
		int rounds = m_iToHand;
		m_iCarried -= m_iToHand;
		HandShells();
		if (m_iHanded == 0)
		{
			m_iCarried += m_iToHand;
			m_fNextFire = now + 15000;
			PrintFormat("WADE_RR | Mortar %1: gunner has no room for a shell", m_sGroup);
			return;
		}

		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(m_Tube.FindComponent(SCR_AIVehicleUsageComponent));
		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (!usage || !utility)
		{
			Finish(group, "tube cannot be crewed");
			return;
		}
		utility.AddUsableVehicle(usage);

		vector target = Scatter(spot);
		SCR_AIWaypointArtillerySupport order = SCR_AIWaypointArtillerySupport.Cast(Order(group, FIRE_WAYPOINT, target, 5, rounds));
		if (!order)
		{
			Finish(group, "no fire order");
			return;
		}
		m_fNextFire = now + m_fInterval * 1000;
		SetState(WADE_RR_EMortarState.FIRING);
		PrintFormat("WADE_RR | Mortar %1: %2 rounds at %3, range %4 m, seen %5 s ago", m_sGroup, rounds, target, vector.DistanceXZ(target, m_vPosition), age);
	}

	//------------------------------------------------------------------------------------------------
	//! The gunner fires the shells he has on him, so he is topped up as he goes.
	protected void HandShells()
	{
		InventoryStorageManagerComponent inventory = Inventory(m_Gunner);
		if (!inventory)
			return;
		int held = ShellsIn(m_Gunner);
		while (m_iToHand > 0 && held < SHELLS_IN_HAND)
		{
			if (!inventory.TrySpawnPrefabToStorage(m_sShellPrefab, null, -1, EStoragePurpose.PURPOSE_DEPOSIT))
				break;
			held++;
			m_iHanded++;
			m_iToHand--;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFire(SCR_AIGroup group, float seconds)
	{
		bool gunnerUp = m_Gunner && IsAlive(m_Gunner);
		if (gunnerUp)
			HandShells();

		array<AIWaypoint> orders = {};
		group.GetWaypoints(orders);
		if (gunnerUp && m_Waypoint && orders.Contains(m_Waypoint) && seconds < m_fInterval - 10)
			return;

		int left;
		if (gunnerUp)
			left = TakeShells(m_Gunner, m_iHanded);
		PrintFormat("WADE_RR | Mortar %1: fire mission over, %2 fired in %3 s", m_sGroup, m_iHanded - left, seconds);
		m_iCarried += left + m_iToHand;
		m_iToHand = 0;
		LeaveTube(group);
		SetState(WADE_RR_EMortarState.READY);
		Order(group, MOVE_WAYPOINT, m_vPosition, 3);
		Resupply(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Between missions the tube is not a group vehicle, so the crew walks and fights as infantry.
	protected void LeaveTube(SCR_AIGroup group)
	{
		m_Gunner = null;
		if (!m_Tube)
			return;
		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(m_Tube.FindComponent(SCR_AIVehicleUsageComponent));
		if (!usage)
			return;
		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility)
			utility.RemoveUsableVehicle(usage);
		TurretCompartmentSlot seat = usage.GetTurretCompartmentSlot();
		if (!seat)
			return;
		ChimeraCharacter occupant = ChimeraCharacter.Cast(seat.GetOccupant());
		if (!occupant || !occupant.GetCompartmentAccessComponent())
			return;
		occupant.GetCompartmentAccessComponent().GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
	}

	//------------------------------------------------------------------------------------------------
	protected vector Scatter(vector target)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float radius = Math.RandomFloat(0, m_fScatter);
		vector point = target + Vector(Math.Cos(angle) * radius, 0, Math.Sin(angle) * radius);
		point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
		return point;
	}

	//------------------------------------------------------------------------------------------------
	//! No tube or no shells: the crew picks up its rifles and hunts like the other squads.
	protected void Finish(SCR_AIGroup group, string reason)
	{
		PrintFormat("WADE_RR | Mortar %1: out of action (%2), joining the hunt", m_sGroup, reason);
		LeaveTube(group);
		SetState(WADE_RR_EMortarState.DONE);
		ClearOrders(group);
		m_Hunt = new WADE_RR_HuntScript();
		m_Hunt.m_aGroups = {m_sGroup};
		m_Hunt.m_sTargetFaction = m_sTargetFaction;
		m_Hunt.m_sFallbackWaypoint = m_sFallbackWaypoint;
		m_Hunt.m_sWaypointPrefab = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
		m_Hunt.m_fReach = 3000;
		m_Hunt.m_fScatter = 60;
		m_Hunt.m_fMinShift = 40;
		m_Hunt.m_fRefreshSeconds = 30;
		m_Hunt.Run(m_Manager);
		Stop();
	}

	//------------------------------------------------------------------------------------------------
	// Orders
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	protected void ClearOrders(SCR_AIGroup group)
	{
		array<AIWaypoint> orders = {};
		group.GetWaypoints(orders);
		foreach (AIWaypoint order : orders)
		{
			group.RemoveWaypoint(order);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteWaypoint()
	{
		if (m_Waypoint)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Waypoint);
		m_Waypoint = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces the crew's orders. Fire orders get their shell and round count before the crew sees them.
	protected AIWaypoint Order(SCR_AIGroup group, ResourceName prefab, vector position, float radius, int rounds = 0)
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
		SCR_AIWaypointArtillerySupport fire = SCR_AIWaypointArtillerySupport.Cast(waypoint);
		if (fire)
		{
			fire.SetTargetShotCount(rounds, false);
			fire.SetAmmoType(SCR_EAIArtilleryAmmoType.HIGH_EXPLOSIVE, false);
		}
		ClearOrders(group);
		DeleteWaypoint();
		group.AddWaypoint(waypoint);
		m_Waypoint = waypoint;
		return waypoint;
	}
}
