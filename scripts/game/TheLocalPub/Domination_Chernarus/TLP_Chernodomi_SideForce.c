//! One entry per individual character or empty vehicle. Never use auto-populating groups.
class TLP_Chernodomi_SideSlot
{
	ResourceName Prefab;
	vector Site;
	float Yaw;
	int VehicleIndex = -1;
	int SeatIndex = -1;
	int Squad;
	bool Lost;
	bool Optional;
	IEntity Entity;
	ref TLP_DominationCrew Crew;
	protected ref map<string, float> m_PartHealth;

	// Snapshot only when streaming out. Restore after seating so a disabled
	// turret cannot cause a crew spawn failure and remove the whole vehicle.
	void SyncDamage(bool restore)
	{
		if (Lost || !Entity || (restore && !m_PartHealth))
			return;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(Entity);
		if (!damage)
			return;
		if (!restore)
			m_PartHealth = new map<string, float>();

		array<HitZone> zones = {};
		damage.GetAllHitZonesInHierarchy(zones);
		map<string, int> occurrences = new map<string, int>();
		foreach (HitZone zone : zones)
		{
			SCR_HitZone hit = SCR_HitZone.Cast(zone);
			if (!hit || SCR_ChimeraCharacter.Cast(hit.GetOwner()))
				continue;
			string name = hit.GetName();
			name.ToLower();
			int group = hit.GetHitZoneGroup();
			string key = group.ToString() + "/" + name;
			if (group == EVehicleHitZoneGroup.WHEELS)
			{
				SCR_WheelHitZone wheel = SCR_WheelHitZone.Cast(hit);
				if (!wheel || wheel.GetWheelIndex() < 0)
					continue;
				key = "wheel/" + wheel.GetWheelIndex().ToString();
			}
			else if (group != EVehicleHitZoneGroup.ENGINE && group != EVehicleHitZoneGroup.FUEL_TANKS
				&& group != EVehicleHitZoneGroup.TURRET && !name.Contains("track") && !name.Contains("turret"))
				continue;

			int ordinal = occurrences.Get(key);
			occurrences.Set(key, ordinal + 1);
			key += "/" + ordinal.ToString();
			if (!restore)
				m_PartHealth.Set(key, hit.GetHealthScaled());
			else if (m_PartHealth.Contains(key) && m_PartHealth.Get(key) < hit.GetHealthScaled())
				hit.SetHealthScaled(m_PartHealth.Get(key));
		}
	}
}

//! The objective owns one force, supplies validated spawn sites and calls Stop on completion.
//! Register vehicles before their crew. Each crewman also needs a safe dismounted fallback site.
class TLP_Chernodomi_SideForce
{
	protected static const float RANGE = 3000;
	static const float MAIN_SEPARATION = 5000;
	protected static const ResourceName EMPTY_GROUP = "{CF909E9A9490A227}Prefabs/Groups/OPFOR/Russia/2025/Group_AFRF_2025_Base.et";
	protected static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	protected ref array<ref TLP_Chernodomi_SideSlot> m_aVehicles = {};
	protected ref array<ref TLP_Chernodomi_SideSlot> m_aTroops = {};
	protected ref map<int, ref TLP_DominationGroup> m_mGroups = new map<int, ref TLP_DominationGroup>();
	protected ref TLP_DominationCleanup m_Cleanup = new TLP_DominationCleanup();
	protected GC_LobbyManager m_Manager;
	protected vector m_vCentre;
	protected bool m_bStarted;
	protected bool m_bActive;
	protected bool m_bStopped;
	protected bool m_bCompleted;
	protected bool m_bFailed;

	//------------------------------------------------------------------------------------------------
	int AddVehicle(ResourceName prefab, vector site, float yaw)
	{
		if (m_bStarted || prefab.IsEmpty())
			return -1;

		TLP_Chernodomi_SideSlot entry = new TLP_Chernodomi_SideSlot();
		entry.Prefab = prefab;
		entry.Site = site;
		entry.Yaw = yaw;
		m_aVehicles.Insert(entry);
		return m_aVehicles.Count() - 1;
	}

	//------------------------------------------------------------------------------------------------
	bool AddSoldier(ResourceName prefab, vector site, float yaw, int squad, int vehicleIndex = -1, int seatIndex = -1)
	{
		if (m_bStarted || prefab.IsEmpty() || vehicleIndex < -1 || vehicleIndex >= m_aVehicles.Count())
			return false;
		if ((vehicleIndex >= 0) != (seatIndex >= 0))
			return false;

		TLP_Chernodomi_SideSlot entry = new TLP_Chernodomi_SideSlot();
		entry.Prefab = prefab;
		entry.Site = site;
		entry.Yaw = yaw;
		entry.Squad = squad;
		entry.VehicleIndex = vehicleIndex;
		entry.SeatIndex = seatIndex;
		m_aTroops.Insert(entry);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool Start(GC_LobbyManager manager, vector centre, vector mainCentre)
	{
		if (!Replication.IsServer() || !manager || m_bStarted || (m_aTroops.IsEmpty() && m_aVehicles.IsEmpty()))
			return false;

		IEntity core = GetGame().GetWorld().FindEntityByName("Blufor_Airfield_core");
		if (!core || vector.DistanceXZ(centre, core.GetOrigin()) <= 1150 || vector.DistanceXZ(centre, mainCentre) < MAIN_SEPARATION)
			return false;
		foreach (TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
		{
			if (vector.DistanceXZ(vehicle.Site, core.GetOrigin()) <= 1150 || vector.DistanceXZ(vehicle.Site, mainCentre) < MAIN_SEPARATION)
				return false;
		}
		foreach (TLP_Chernodomi_SideSlot soldier : m_aTroops)
		{
			if (vector.DistanceXZ(soldier.Site, core.GetOrigin()) <= 1150 || vector.DistanceXZ(soldier.Site, mainCentre) < MAIN_SEPARATION)
				return false;
		}

		m_Manager = manager;
		m_vCentre = centre;
		m_bStarted = true;
		GetGame().GetCallqueue().CallLater(Update, 30000, true);
		Update();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Nearby(float radius = RANGE, bool coalitionOnly = true)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter body = GC_LobbyPlayerController.ResolvePlayingCharacter(players, id);
			if (body && (!coalitionOnly || body.GetFactionKey() == "COAL") && vector.DistanceXZ(body.GetOrigin(), m_vCentre) <= radius)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Require this before accepting objective success. An asleep or failed spawn is never a kill.
	bool CanComplete()
	{
		// The last nearby player may die alongside the target.
		return m_bActive && m_Manager && m_Manager.GetLobbyPhase() == SCR_EGameModeState.GAME;
	}

	//------------------------------------------------------------------------------------------------
	int Survivors(bool vehicles = false)
	{
		if (m_bActive)
			RecordLosses();
		array<ref TLP_Chernodomi_SideSlot> roster = m_aTroops;
		if (vehicles)
			roster = m_aVehicles;
		int count;
		foreach (TLP_Chernodomi_SideSlot entry : roster)
		{
			if (!entry.Lost)
				count++;
		}
		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		if (!m_Manager || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
		{
			Stop();
			return;
		}

		if (m_bActive)
			RecordLosses();

		// Keep the same 30-second poll after completion, but never deploy this force again.
		if (m_bCompleted)
		{
			if (!Nearby(1000, false))
				Stop();
			return;
		}

		if (m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME || !Nearby())
		{
			m_bFailed = false;
			if (m_bActive)
			{
				foreach (TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
					vehicle.SyncDamage(false);
				Unload();
			}
			return;
		}

		if (m_bActive || m_bFailed)
			return;

		// Commit the entire surviving roster together. Never refill a live force.
		if (Deploy())
			m_bActive = true;
		else
		{
			Unload();
			m_bFailed = true;
			PrintFormat("Domination | Side force deployment failed at %1. Check roster and crew seats.", m_vCentre, level: LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlayerDriving(IEntity vehicle)
	{
		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!seats)
			return false;
		array<BaseCompartmentSlot> slots = {};
		seats.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.GetType() != ECompartmentType.PILOT)
				continue;
			IEntity driver = slot.GetOccupant();
			if (driver && EntityUtils.IsPlayer(driver))
				return true;
		}
		return false;
	}

	protected bool ReleaseCaptured(TLP_Chernodomi_SideSlot vehicle)
	{
		if (vehicle.Lost || !vehicle.Entity || !PlayerDriving(vehicle.Entity))
			return false;
		if (vehicle.Crew)
			vehicle.Crew.m_Vehicle = null;
		vehicle.Lost = true;
		vehicle.Entity = null;
		return true;
	}

	protected void RecordLosses()
	{
		foreach (TLP_Chernodomi_SideSlot soldier : m_aTroops)
		{
			if (soldier.Lost)
				continue;
			SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(soldier.Entity);
			if (!body || !body.GetCharacterController() || body.GetCharacterController().IsDead() || EntityUtils.IsPlayer(body))
				soldier.Lost = true;
		}
		foreach (TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
		{
			if (vehicle.Lost || ReleaseCaptured(vehicle))
				continue;
			if (!vehicle.Entity)
			{
				vehicle.Lost = true;
				continue;
			}
			SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(vehicle.Entity);
			if (damage && damage.IsDestroyed())
				vehicle.Lost = true;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the objective's existing one-second server tick.
	void UpdateCrews()
	{
		if (!m_bActive)
			return;
		foreach (TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
		{
			if (vehicle.Crew && vehicle.Entity && !ReleaseCaptured(vehicle))
				vehicle.Crew.Update();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool OrderTeam(TLP_DominationGroup team, TLP_DominationWave spawner, TLP_Chernodomi_SideSlot soldier)
	{
		return team.Order(spawner, DEFEND, soldier.Site, 35);
	}

	//------------------------------------------------------------------------------------------------
	protected BaseCompartmentSlot CrewSeat(array<BaseCompartmentSlot> slots, int index)
	{
		if (index < 0 || index >= slots.Count())
			return null;
		return slots[index];
	}

	//------------------------------------------------------------------------------------------------
	protected bool Deploy()
	{
		// Use the existing prefab and waypoint helpers without registering with the main AO.
		TLP_DominationWave spawner = new TLP_DominationWave();
		foreach (int vehicleIndex, TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
		{
			if (vehicle.Lost)
				continue;
			vehicle.Entity = spawner.Spawn(vehicle.Prefab, vehicle.Site, vehicle.Yaw);
			if (!vehicle.Entity || !SCR_DamageManagerComponent.GetDamageManager(vehicle.Entity))
			{
				OmitVehicle(vehicleIndex);
				continue;
			}
			vehicle.Crew = new TLP_DominationCrew();
			vehicle.Crew.m_Vehicle = vehicle.Entity;
		}

		foreach (TLP_Chernodomi_SideSlot soldier : m_aTroops)
		{
			if (soldier.Lost)
				continue;

			bool dismounted = soldier.VehicleIndex >= 0 && m_aVehicles[soldier.VehicleIndex].Lost;
			bool newOptionalGroup = (dismounted || soldier.Optional) && !m_mGroups.Contains(soldier.Squad);
			if (DeploySoldier(spawner, soldier))
				continue;

			if (soldier.VehicleIndex < 0 && !soldier.Optional)
				return false;
			if (dismounted || soldier.Optional)
			{
				// Keep any previously deployed survivor and their defend order.
				if (soldier.Entity)
					m_Cleanup.RetireDefender(soldier.Entity);
				soldier.Entity = null;
				soldier.Lost = true;
				if (newOptionalGroup)
				{
					TLP_DominationGroup emptyTeam = m_mGroups.Get(soldier.Squad);
					if (emptyTeam)
						emptyTeam.Release();
					m_mGroups.Remove(soldier.Squad);
				}
				PrintFormat("Domination | Omitted optional defender after deployment failure %1", soldier.Prefab, level: LogLevel.WARNING);
				continue;
			}
			OmitVehicle(soldier.VehicleIndex);
		}
		foreach (TLP_Chernodomi_SideSlot restored : m_aVehicles)
			restored.SyncDamage(true);
		return true;
	}

	// Only failed deployments retire the whole crew. Combat losses still allow survivors on foot.
	protected void OmitVehicle(int index)
	{
		TLP_Chernodomi_SideSlot vehicle = m_aVehicles[index];
		vehicle.Lost = true;
		foreach (TLP_Chernodomi_SideSlot member : m_aTroops)
		{
			if (member.VehicleIndex != index)
				continue;
			member.Lost = true;
			if (member.Entity)
				m_Cleanup.RetireDefender(member.Entity);
			member.Entity = null;
			TLP_DominationGroup team = m_mGroups.Get(member.Squad);
			if (team)
			{
				team.Release();
				m_mGroups.Remove(member.Squad);
			}
		}
		vehicle.Crew = null;
		if (vehicle.Entity)
			SCR_EntityHelper.DeleteEntityAndChildren(vehicle.Entity);
		vehicle.Entity = null;
		PrintFormat("Domination | Omitted side objective vehicle and crew after deployment failure %1", vehicle.Prefab, level: LogLevel.WARNING);
	}

	protected bool DeploySoldier(TLP_DominationWave spawner, TLP_Chernodomi_SideSlot soldier)
	{
		bool mounted = soldier.VehicleIndex >= 0 && !m_aVehicles[soldier.VehicleIndex].Lost;
		TLP_DominationGroup team = m_mGroups.Get(soldier.Squad);
		if (!team)
		{
			team = new TLP_DominationGroup();
			team.m_Group = SCR_AIGroup.Cast(spawner.Spawn(EMPTY_GROUP, soldier.Site));
			if (!team.m_Group)
				return false;
			m_mGroups.Set(soldier.Squad, team);
			if (!mounted && !OrderTeam(team, spawner, soldier))
				return false;
		}

		if (mounted)
		{
			IEntity truck = m_aVehicles[soldier.VehicleIndex].Entity;
			SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(truck.FindComponent(SCR_BaseCompartmentManagerComponent));
			if (!seats)
				return false;
			array<BaseCompartmentSlot> slots = {};
			seats.GetCompartments(slots);
			BaseCompartmentSlot slot = CrewSeat(slots, soldier.SeatIndex);
			if (!slot || slot.IsOccupied() || !slot.IsCompartmentAccessible())
				return false;
			AIGroup group = team.m_Group;
			soldier.Entity = slot.SpawnCharacterInCompartment(soldier.Prefab, group);
			if (!soldier.Entity)
				return false;
			bool gunner = slot.GetType() == ECompartmentType.TURRET;
			team.m_Crew = m_aVehicles[soldier.VehicleIndex].Crew;
			team.m_Crew.Watch(soldier.Entity, slot, gunner);
			if (gunner)
			{
				SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.Entity.FindComponent(SCR_AICombatComponent));
				if (combat)
					combat.GC_KeepSpawnedGunnerSeated();
			}
		}
		else
		{
			soldier.Entity = spawner.Spawn(soldier.Prefab, soldier.Site, soldier.Yaw);
			SCR_AIGroup squadGroup = SCR_AIGroup.Cast(team.m_Group);
			if (!soldier.Entity || !squadGroup || !squadGroup.AddAIEntityToGroup(soldier.Entity))
				return false;
		}

		return SCR_ChimeraCharacter.Cast(soldier.Entity) != null;
	}

	//----------------------------------------------------------------------------------------------------------------
	protected void Unload()
	{
		m_bActive = false;
		foreach (TLP_Chernodomi_SideSlot soldier : m_aTroops)
		{
			if (soldier.Entity)
				m_Cleanup.RetireDefender(soldier.Entity);
			soldier.Entity = null;
		}
		foreach (int id, TLP_DominationGroup team : m_mGroups)
			team.Release();
		m_mGroups.Clear();
		foreach (TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
		{
			vehicle.Crew = null;
			if (vehicle.Entity)
			{
				// Never delete an occupied vehicle or duplicate it on reactivation.
				if (TLP_DominationWave.PlayerAboard(vehicle.Entity))
					vehicle.Lost = true;
				m_Cleanup.RetireVehicle(vehicle.Entity);
			}
			vehicle.Entity = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		if (!m_bStarted || m_bStopped)
			return;
		m_bStopped = true;
		GetGame().GetCallqueue().Remove(Update);
		if (m_bActive)
			Unload();
		m_Manager = null;
	}
}
