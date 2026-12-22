//! One vehicle in a Ranger Raid QRF convoy: who drives it, who rides in the back, where they get out
//! and where the crew goes afterwards.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Convoy vehicle")]
class WADE_RR_ConvoyVehicle
{
	[Attribute("", UIWidgets.EditBox, "Entity name of the vehicle.")]
	string m_sVehicle;

	[Attribute("", UIWidgets.EditBox, "AI group that drives (and for a Tigr, the crew that stays with the vehicle).")]
	string m_sCrewGroup;

	[Attribute("", UIWidgets.EditBox, "AI groups riding in the back that get out and fight.")]
	ref array<string> m_aDismountGroups;

	[Attribute("", UIWidgets.EditBox, "Named entity marking the planned drop point.")]
	string m_sDropPoint;

	[Attribute("0", UIWidgets.CheckBox, "The crew gets out with the dismounts and joins the first dismount group (truck drivers).")]
	bool m_bCrewDismounts;

	[Attribute("", UIWidgets.EditBox, "Named waypoints the crew drives to after the drop, before it starts hunting.")]
	ref array<string> m_aCrewWaypoints;

	bool m_bDropped;
	bool m_bSeen;
	bool m_bInPlace;
	float m_fHaltedAt = -1;
}

//! Ranger Raid: runs a QRF convoy. Each vehicle drives to its drop point and its dismounts get out
//! there. If the convoy is hit on the way (any group in contact, a vehicle damaged or a man lost),
//! every vehicle that has not dropped yet stops where it is and its dismounts get out and fight.
//! Dismounts then hunt. Tigr crews keep their gunner on the gun, drive to their position and then hunt.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid QRF convoy")]
class WADE_RR_ConvoyScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Name used in log lines.")]
	string m_sName;

	[Attribute("", UIWidgets.Object, "Vehicles in the convoy.")]
	ref array<ref WADE_RR_ConvoyVehicle> m_aVehicles;

	[Attribute("45", UIWidgets.EditBox, "A vehicle this close to its drop point drops its dismounts, in metres.", params: "5 500")]
	float m_fDropRadius;

	[Attribute("15", UIWidgets.EditBox, "Seconds a Tigr waits for its dismounts before driving on.", params: "0 300")]
	float m_fCrewMoveDelay;

	[Attribute("200", UIWidgets.EditBox, "Tigrs hunting in their vehicle stop this far short of the enemy and shoot from there, in metres.", params: "0 800")]
	float m_fCrewStandoff;

	[Attribute("WP_QRF_SAD", UIWidgets.EditBox, "Fallback search waypoint for hunting groups.")]
	string m_sFallbackWaypoint;

	[Attribute("{76FA9013E35E604A}worlds/Wade/RangerRaid/Prefabs/Groups/RR_Group_AFRF_Empty.et", UIWidgets.ResourceNamePicker, "Empty AI group prefab used to give each vehicle gunner a group of his own.", "et")]
	ResourceName m_sGunnerGroupPrefab;

	[Attribute("", UIWidgets.Object, "Optional mortar team. Its group also goes in the dismount groups of the truck it rides in, after the squad.")]
	ref WADE_RR_MortarScript m_Mortar;

	protected GC_LobbyManager m_Manager;
	protected bool m_bAmbushed;
	protected float m_fStartedAt;
	protected ref map<string, SCR_AIGroup> m_mGunners = new map<string, SCR_AIGroup>();
	protected ref map<string, int> m_mStrength = new map<string, int>();
	protected ref array<ref WADE_RR_HuntScript> m_aHunts = {};

	protected static ref array<ref WADE_RR_ConvoyScript> s_aRunning;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aVehicles && !m_aVehicles.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;
		if (!s_aRunning)
			s_aRunning = {};
		if (s_aRunning.Contains(this))
			return true;

		m_Manager = manager;
		m_fStartedAt = GetGame().GetWorld().GetWorldTime();
		s_aRunning.Insert(this);
		GetGame().GetCallqueue().CallLater(Tick, 2000, true);
		GetGame().GetCallqueue().CallLater(GunTick, 3000, true);
		if (m_Mortar)
			m_Mortar.Run(manager);
		PrintFormat("WADE_RR | Convoy %1 rolling with %2 vehicles", m_sName, m_aVehicles.Count());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().Remove(GunTick);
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

		BaseWorld world = GetGame().GetWorld();
		if (!m_bAmbushed && DetectAmbush(world))
		{
			m_bAmbushed = true;
			PrintFormat("WADE_RR | Convoy %1 in contact, dismounting in place", m_sName);
		}

		bool pending;
		foreach (WADE_RR_ConvoyVehicle vehicle : m_aVehicles)
		{
			if (vehicle.m_bDropped)
				continue;
			IEntity truck = world.FindEntityByName(vehicle.m_sVehicle);
			IEntity drop = world.FindEntityByName(vehicle.m_sDropPoint);
			pending = true;
			if (truck)
				vehicle.m_bSeen = true;
			// The vehicles spawn a few seconds apart. One that has not appeared yet is not a wreck.
			if (!vehicle.m_bSeen && world.GetWorldTime() - m_fStartedAt < 60000)
				continue;
			if (vehicle.m_fHaltedAt < 0)
			{
				bool arrived = truck && drop && vector.DistanceXZ(truck.GetOrigin(), drop.GetOrigin()) < m_fDropRadius;
				if ((arrived || m_bAmbushed || !truck) && CrewReady(world, vehicle))
					Halt(world, vehicle, truck, !arrived);
				continue;
			}
			// Nobody gets out until the vehicle has stopped (or 10 s have passed).
			if (!truck || IsStopped(truck) || world.GetWorldTime() - vehicle.m_fHaltedAt > 10000)
			{
				Drop(world, vehicle, vehicle.m_bInPlace);
				pending = false;
				foreach (WADE_RR_ConvoyVehicle other : m_aVehicles)
				{
					if (!other.m_bDropped)
						pending = true;
				}
			}
		}
		if (!pending)
			GetGame().GetCallqueue().Remove(Tick);
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps a crewman on each vehicle gun for the whole mission. If the turret is empty and one of the
	//! vehicle's own crew sits elsewhere in it, he moves onto the gun and is told to stay there.
	protected void GunTick()
	{
		if (!m_Manager || m_Manager != GC_LobbyManager.GetManager() || m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}
		BaseWorld world = GetGame().GetWorld();
		foreach (WADE_RR_ConvoyVehicle vehicle : m_aVehicles)
		{
			if (vehicle.m_bCrewDismounts)
				continue;
			IEntity truck = world.FindEntityByName(vehicle.m_sVehicle);
			AIGroup crew = AIGroup.Cast(world.FindEntityByName(vehicle.m_sCrewGroup));
			if (truck && crew)
				ManGun(truck, crew, vehicle.m_sVehicle);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void CollectSeats(IEntity entity, notnull array<BaseCompartmentSlot> seats)
	{
		if (!entity)
			return;
		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(entity.FindComponent(BaseCompartmentManagerComponent));
		if (manager)
		{
			array<BaseCompartmentSlot> own = {};
			manager.GetCompartments(own);
			foreach (BaseCompartmentSlot seat : own)
			{
				if (seat && !seats.Contains(seat))
					seats.Insert(seat);
			}
		}
		IEntity child = entity.GetChildren();
		while (child)
		{
			CollectSeats(child, seats);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ManGun(IEntity vehicle, AIGroup crew, string label)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(vehicle);
		if (damage && damage.GetState() == EDamageState.DESTROYED)
			return;
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		BaseCompartmentSlot turret;
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() != ECompartmentType.TURRET)
				continue;
			IEntity occupant = seat.GetOccupant();
			if (occupant)
			{
				// Someone is on the gun: make sure he is in his own group, away from the crew's orders.
				DetachGunner(occupant, label);
				return;
			}
			if (!turret && seat.IsCompartmentAccessible())
				turret = seat;
		}
		if (!turret)
			return;

		// Gun is empty. The gunner who got off comes back first, then any crewman still in the vehicle.
		SCR_AIGroup gunnerGroup = m_mGunners.Get(label);
		if (gunnerGroup && Remount(vehicle, turret, gunnerGroup, seats, true, label))
			return;
		Remount(vehicle, turret, crew, seats, false, label);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Remount(IEntity vehicle, BaseCompartmentSlot turret, AIGroup group, array<BaseCompartmentSlot> seats, bool fromOutside, string label)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character)
				continue;
			SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.GetCompartmentAccessComponent());
			if (!access)
				continue;
			if (fromOutside)
			{
				if (access.IsInCompartment() || vector.Distance(character.GetOrigin(), vehicle.GetOrigin()) > 30)
					continue;
			}
			else
			{
				if (!access.IsInCompartment())
					continue;
				BaseCompartmentSlot current = access.GetCompartment();
				if (!current || current.GetType() == ECompartmentType.PILOT || !seats.Contains(current))
					continue;
			}
			if (access.MoveInVehicle(vehicle, ECompartmentType.TURRET, false, turret))
			{
				SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(character.FindComponent(SCR_AICombatComponent));
				if (combat)
					combat.GC_KeepSpawnedGunnerSeated();
				PrintFormat("WADE_RR | Convoy %1: put a gunner back on %2", m_sName, label);
				return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A gunner with no waypoints of his own is not pulled out when his crew decides to get out.
	protected void DetachGunner(IEntity gunner, string label)
	{
		AIControlComponent control = AIControlComponent.Cast(gunner.FindComponent(AIControlComponent));
		if (!control)
			return;
		AIAgent agent = control.GetControlAIAgent();
		if (!agent)
			return;
		AIGroup current = agent.GetParentGroup();
		SCR_AIGroup own = m_mGunners.Get(label);
		if (own && current == own)
			return;
		if (!own)
		{
			Resource resource = Resource.Load(m_sGunnerGroupPrefab);
			if (!resource || !resource.IsValid())
				return;
			EntitySpawnParams parameters = new EntitySpawnParams();
			parameters.TransformMode = ETransformMode.WORLD;
			parameters.Transform[3] = gunner.GetOrigin();
			own = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
			if (!own)
				return;
			m_mGunners.Set(label, own);
		}
		if (current)
		{
			current.RemoveAgent(agent);
			// Moving the gunner out is not a loss, so the ambush check must not count it as one.
			string currentName = current.GetName();
			if (m_mStrength.Contains(currentName))
				m_mStrength.Set(currentName, current.GetAgentsCount());
		}
		own.AddAgent(agent);
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(gunner.FindComponent(SCR_AICombatComponent));
		if (combat)
			combat.GC_KeepSpawnedGunnerSeated();
		PrintFormat("WADE_RR | Convoy %1: %2 gunner has his own group", m_sName, label);
	}

	//------------------------------------------------------------------------------------------------
	//! The crew component seats Tigr crews a frame after the vehicle spawns, so wait for the groups.
	protected bool CrewReady(BaseWorld world, WADE_RR_ConvoyVehicle vehicle)
	{
		if (!world.FindEntityByName(vehicle.m_sVehicle))
			return true;
		return world.FindEntityByName(vehicle.m_sCrewGroup) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool DetectAmbush(BaseWorld world)
	{
		foreach (WADE_RR_ConvoyVehicle vehicle : m_aVehicles)
		{
			if (vehicle.m_bDropped)
				continue;
			IEntity truck = world.FindEntityByName(vehicle.m_sVehicle);
			if (truck)
			{
				SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(truck);
				// Crashes and bumps also damage vehicles, so damage only counts with Rangers close by.
				if (damage && damage.GetHealthScaled() < 0.8 && EnemyNear(truck.GetOrigin(), 700))
				{
					PrintFormat("WADE_RR | Convoy %1: %2 badly damaged", m_sName, vehicle.m_sVehicle);
					return true;
				}
			}
			if (GroupHit(world, vehicle.m_sCrewGroup))
			{
				PrintFormat("WADE_RR | Convoy %1: %2 under fire", m_sName, vehicle.m_sCrewGroup);
				return true;
			}
			if (vehicle.m_aDismountGroups)
			{
				foreach (string name : vehicle.m_aDismountGroups)
				{
					if (GroupHit(world, name))
					{
						PrintFormat("WADE_RR | Convoy %1: %2 under fire", m_sName, name);
						return true;
					}
				}
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool EnemyNear(vector position, float range)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(players.GetPlayerControlledEntity(id));
			if (!character || !character.GetFaction() || character.GetFaction().GetFactionKey() != "RHS_USAF")
				continue;
			if (vector.DistanceXZ(character.GetOrigin(), position) < range)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! In contact, or has lost a man since it was first seen. Only counts with Rangers within reach,
	//! so a bump or a stray alarm on the road does not empty the convoy.
	protected bool GroupHit(BaseWorld world, string name)
	{
		AIGroup group = AIGroup.Cast(world.FindEntityByName(name));
		if (!group)
			return false;
		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
		IEntity leader = group.GetLeaderEntity();
		vector position = group.GetOrigin();
		if (leader)
			position = leader.GetOrigin();
		if (info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS && EnemyNear(position, 1000))
			return true;
		int count = group.GetAgentsCount();
		int seen;
		if (!m_mStrength.Find(name, seen) || count > seen)
		{
			m_mStrength.Set(name, count);
			return false;
		}
		return count < seen && EnemyNear(position, 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! Stops the vehicle: the crew loses its driving orders and the handbrake goes on.
	protected void Halt(BaseWorld world, WADE_RR_ConvoyVehicle vehicle, IEntity truck, bool inPlace)
	{
		vehicle.m_fHaltedAt = world.GetWorldTime();
		vehicle.m_bInPlace = inPlace;
		AIGroup crew = AIGroup.Cast(world.FindEntityByName(vehicle.m_sCrewGroup));
		if (crew)
			ClearOrders(crew);
		SetHandBrake(truck, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SetHandBrake(IEntity truck, bool on)
	{
		if (!truck)
			return;
		CarControllerComponent controller = CarControllerComponent.Cast(truck.FindComponent(CarControllerComponent));
		if (controller)
			controller.SetPersistentHandBrake(on);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsStopped(IEntity truck)
	{
		Physics physics = truck.GetPhysics();
		return !physics || physics.GetVelocity().Length() < 1;
	}

	//------------------------------------------------------------------------------------------------
	//! The passengers get out first. Truck drivers follow a few seconds later and join the first squad.
	protected void Drop(BaseWorld world, WADE_RR_ConvoyVehicle vehicle, bool inPlace)
	{
		vehicle.m_bDropped = true;
		AIGroup crew = AIGroup.Cast(world.FindEntityByName(vehicle.m_sCrewGroup));
		if (crew && vehicle.m_bCrewDismounts)
			GetGame().GetCallqueue().CallLater(DriverOut, 8000, false, vehicle);

		int dropped;
		array<string> hunters = {};
		if (vehicle.m_aDismountGroups)
		{
			foreach (string name : vehicle.m_aDismountGroups)
			{
				SCR_AIGroup group = SCR_AIGroup.Cast(world.FindEntityByName(name));
				if (!group)
					continue;
				ClearOrders(group);
				dropped += GetOut(group);
				// The mortar team sets up its tube instead of hunting.
				if (m_Mortar && name == m_Mortar.m_sGroup)
					m_Mortar.Dismounted();
				else
					hunters.Insert(name);
			}
		}
		StartHunt(hunters, m_sFallbackWaypoint, false, false);

		if (crew && !vehicle.m_bCrewDismounts)
			GetGame().GetCallqueue().CallLater(MoveCrew, m_fCrewMoveDelay * 1000, false, vehicle);

		IEntity truck = world.FindEntityByName(vehicle.m_sVehicle);
		float speed;
		if (truck && truck.GetPhysics())
			speed = truck.GetPhysics().GetVelocity().Length();
		string where = "at the drop point";
		if (inPlace)
			where = "in place";
		PrintFormat("WADE_RR | Convoy %1: %2 dropped %3 soldiers %4 (speed %5 m/s)", m_sName, vehicle.m_sVehicle, dropped, where, speed);
	}

	//------------------------------------------------------------------------------------------------
	protected void DriverOut(WADE_RR_ConvoyVehicle vehicle)
	{
		if (!m_Manager || m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;
		BaseWorld world = GetGame().GetWorld();
		AIGroup crew = AIGroup.Cast(world.FindEntityByName(vehicle.m_sCrewGroup));
		SCR_AIGroup firstDismount;
		if (vehicle.m_aDismountGroups && !vehicle.m_aDismountGroups.IsEmpty())
			firstDismount = SCR_AIGroup.Cast(world.FindEntityByName(vehicle.m_aDismountGroups[0]));
		if (!crew || !firstDismount)
			return;

		array<AIAgent> drivers = {};
		crew.GetAgents(drivers);
		string crewName = crew.GetName();
		foreach (AIAgent driver : drivers)
		{
			crew.RemoveAgent(driver);
			firstDismount.AddAgent(driver);
		}
		// Moving the drivers is not a casualty.
		m_mStrength.Set(crewName, 0);
		m_mStrength.Set(firstDismount.GetName(), firstDismount.GetAgentsCount());
		PrintFormat("WADE_RR | Convoy %1: %2 driver out last, %3 got out", m_sName, vehicle.m_sVehicle, GetOut(firstDismount));
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveCrew(WADE_RR_ConvoyVehicle vehicle)
	{
		if (!m_Manager || m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;
		AIGroup crew = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(vehicle.m_sCrewGroup));
		if (!crew || crew.GetAgentsCount() == 0)
			return;
		SetHandBrake(GetGame().GetWorld().FindEntityByName(vehicle.m_sVehicle), false);

		string fallback = m_sFallbackWaypoint;
		if (vehicle.m_aCrewWaypoints && !vehicle.m_aCrewWaypoints.IsEmpty())
		{
			GC_WaypointOrders.Apply(crew, vehicle.m_aCrewWaypoints, true, true);
			fallback = vehicle.m_aCrewWaypoints[vehicle.m_aCrewWaypoints.Count() - 1];
		}
		StartHunt({vehicle.m_sCrewGroup}, fallback, true, true);
		PrintFormat("WADE_RR | Convoy %1: %2 crew moving to position, then hunting", m_sName, vehicle.m_sVehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! Dismounts search on foot. Tigr crews only drive: a search order makes the crew get out, so they get
	//! move orders to a firing position short of the enemy and the gunner works from there.
	protected void StartHunt(array<string> groups, string fallback, bool whenIdle, bool mounted)
	{
		if (!groups || groups.IsEmpty())
			return;
		WADE_RR_HuntScript hunt = new WADE_RR_HuntScript();
		hunt.m_aGroups = {};
		hunt.m_aGroups.Copy(groups);
		hunt.m_sTargetFaction = "RHS_USAF";
		hunt.m_sFallbackWaypoint = fallback;
		hunt.m_fReach = 3000;
		if (mounted)
		{
			hunt.m_sWaypointPrefab = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
			hunt.m_fStandoff = m_fCrewStandoff;
			hunt.m_fScatter = 40;
			hunt.m_fMinShift = 80;
		}
		else
		{
			hunt.m_sWaypointPrefab = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
			hunt.m_fScatter = 60;
			hunt.m_fMinShift = 40;
		}
		hunt.m_fRefreshSeconds = 30;
		hunt.m_bStartWhenIdle = whenIdle;
		m_aHunts.Insert(hunt);
		hunt.Run(m_Manager);
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearOrders(AIGroup group)
	{
		array<AIWaypoint> orders = {};
		group.GetWaypoints(orders);
		foreach (AIWaypoint order : orders)
		{
			group.RemoveWaypoint(order);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Gets every member out of the vehicle they ride in, and stops the group re-boarding it.
	protected int GetOut(SCR_AIGroup group)
	{
		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		int count;
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character)
				continue;
			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access || !access.IsInCompartment())
				continue;
			BaseCompartmentSlot seat = access.GetCompartment();
			if (seat && utility)
			{
				IEntity vehicle = SCR_EntityHelper.GetMainParent(seat.GetOwner(), true);
				SCR_AIVehicleUsageComponent usage;
				if (vehicle)
					usage = SCR_AIVehicleUsageComponent.Cast(vehicle.FindComponent(SCR_AIVehicleUsageComponent));
				if (usage)
					utility.RemoveUsableVehicle(usage);
			}
			if (access.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false))
				count++;
		}
		return count;
	}
}
