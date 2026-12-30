class TLP_DominationRemnant
{
	IEntity m_Entity;
	int m_iExpiry;
	bool m_bVehicle;
}

//! Server-owned across all four areas, including after the victory notification.
class TLP_DominationCleanup
{
	protected ref array<ref TLP_DominationRemnant> m_aPending = {};
	protected static const int CHECK_SECONDS = 30;
	protected static const int ABANDON_SECONDS = 1200;

	//------------------------------------------------------------------------------------------------
	protected void Track(IEntity entity, bool vehicle)
	{
		foreach (TLP_DominationRemnant existing : m_aPending)
		{
			if (existing.m_Entity == entity)
				return;
		}
		TLP_DominationRemnant item = new TLP_DominationRemnant();
		item.m_Entity = entity;
		item.m_bVehicle = vehicle;
		item.m_iExpiry = -1;
		m_aPending.Insert(item);
		if (m_aPending.Count() == 1)
			GetGame().GetCallqueue().CallLater(CheckPending, CHECK_SECONDS * 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	void RetireVehicle(IEntity vehicle)
	{
		if (TLP_DominationWave.PlayerAboard(vehicle))
			Track(vehicle, true);
		else
			SCR_EntityHelper.DeleteEntityAndChildren(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	void RetireDefender(IEntity unit)
	{
		if (!unit || EntityUtils.IsPlayer(unit))
			return;
		if (!TLP_DominationWave.RemoveDefender(unit))
		{
			Print("Domination | Character deregistration failed, retrying cleanup", LogLevel.WARNING);
			Track(unit, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckPending()
	{
		for (int i = m_aPending.Count() - 1; i >= 0; i--)
		{
			TLP_DominationRemnant item = m_aPending[i];
			IEntity entity = item.m_Entity;
			if (entity && item.m_bVehicle)
			{
				if (TLP_DominationWave.PlayerAboard(entity))
				{
					item.m_iExpiry = -1;
					continue;
				}
				if (item.m_iExpiry < 0)
					item.m_iExpiry = ABANDON_SECONDS;
				else
					item.m_iExpiry -= CHECK_SECONDS;
				if (item.m_iExpiry > 0)
					continue;
				PrintFormat("Domination | Removing abandoned captured vehicle at %1", entity.GetOrigin());
				SCR_EntityHelper.DeleteEntityAndChildren(entity);
			}
			else if (entity && !EntityUtils.IsPlayer(entity) && !TLP_DominationWave.RemoveDefender(entity))
				continue;
			m_aPending.Remove(i);
		}
		if (m_aPending.IsEmpty())
			GetGame().GetCallqueue().Remove(CheckPending);
	}
}

class TLP_DominationWave
{
	TLP_DominationCleanup m_Cleanup;
	ref array<IEntity> m_aProps = {};
	ref array<IEntity> m_aNests = {};
	ref array<vector> m_aBunkers = {};
	ref array<IEntity> m_aFlags = {};
	ref array<bool> m_aBlue = {};
	IEntity m_Tower;
	vector m_vTower;
	vector m_vCentre;
	vector m_vCore;
	protected int m_iNextWave = 90;
	protected ref TLP_DominationMortars m_Mortars = new TLP_DominationMortars();
	protected static const float CAPTURE_RADIUS = 800;
	protected static const float FOOT_PATROL_RADIUS = 1100;
	protected static const int WITHDRAWAL_SECONDS = 300;

	protected static const ResourceName DRIVER = "{B53700BBF8DC1401}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewDriver.et";
	protected static const ResourceName GUNNER = "{521CA75BD02B1DAC}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewGunner.et";
	protected static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	protected static const ResourceName SQUAD = "{35AE837C9A63A3C7}Prefabs/Groups/OPFOR/Russia/2000s/Motor Rifles 2008/Group_AFRF_MSV_2008_RifleSquad.et";
	protected static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";

	//! The active roster is bounded by the garrison. Corpses and empty vehicles have a separate cleanup queue.
	protected ref array<ref TLP_DominationGroup> m_aTeams = {};
	protected ref array<ref TLP_DominationRemnant> m_aRemnants = {};
	protected int m_iInboundGroups;
	protected int m_iInboundUnits;
	protected int m_iActive;
	protected int m_iPatrolCount;
	protected ref TLP_DominationTown m_Town;
	protected int m_iInboundLimit;
	protected int m_iCooldown;
	protected int m_iCircuits;
	ref TLP_DominationPerimeter m_Perimeter = new TLP_DominationPerimeter();
	protected int m_iCheckpoints;
	protected ref array<int> m_aFleet = {};
	int m_iTownGroups;
	int m_iPostTarget;
	vector m_vFirstCheckpoint;
	protected ref TLP_DominationField m_Field;
	int m_iBudget;
	protected int m_iCheckpointStage;
	protected static const int PERIMETER_RADIUS = 12;
	int m_iSpawned;
	int m_iSquads;
	int m_iVehicles;

	//------------------------------------------------------------------------------------------------
	protected void Retain(IEntity entity, int age, bool vehicle = false)
	{
		if (!entity)
			return;
		TLP_DominationRemnant item = new TLP_DominationRemnant();
		item.m_Entity = entity;
		item.m_iExpiry = age + 300;
		item.m_bVehicle = vehicle;
		m_aRemnants.Insert(item);
	}

	//------------------------------------------------------------------------------------------------
	protected void Sweep(int age, bool finalPass)
	{
		for (int i = m_aRemnants.Count() - 1; i >= 0; i--)
		{
			TLP_DominationRemnant item = m_aRemnants[i];
			IEntity entity = item.m_Entity;
			if (entity && !finalPass && age < item.m_iExpiry)
				continue;
			if (entity && item.m_bVehicle)
				m_Cleanup.RetireVehicle(entity);
			else if (entity)
				m_Cleanup.RetireDefender(entity);
			m_aRemnants.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ReleaseTeam(TLP_DominationGroup team, int age, bool immediate)
	{
		team.Enrol(age);
		foreach (TLP_DominationMember member : team.m_aMembers)
		{
			if (member.m_bSentry)
				member.ReleasePost();
			m_Cleanup.RetireDefender(member.m_Unit);
		}
		if (team.m_Crew && team.m_Crew.m_Vehicle)
		{
			IEntity vehicle = team.m_Crew.m_Vehicle;
			if (!immediate)
				Retain(vehicle, age, true);
			else
				m_Cleanup.RetireVehicle(vehicle);
		}
		team.Release();
	}

	//------------------------------------------------------------------------------------------------
	//! Count only live defenders inside the AO for capture. Account for all live members when reserving capacity.
	int SampleDefenders(int age)
	{
		int inside;
		m_iActive = 0;
		m_iInboundGroups = 0;
		m_iInboundUnits = 0;
		for (int i = m_aTeams.Count() - 1; i >= 0; i--)
		{
			TLP_DominationGroup team = m_aTeams[i];
			team.Enrol(age);
			float withdrawalRadius = CAPTURE_RADIUS;
			if (team.m_Route && team.m_Route.m_bFoot)
				withdrawalRadius = FOOT_PATROL_RADIUS;

			float closest = 1000000;
			vector nearest;
			for (int j = team.m_aMembers.Count() - 1; j >= 0; j--)
			{
				TLP_DominationMember member = team.m_aMembers[j];
				IEntity unit = member.m_Unit;
				if (!unit || EntityUtils.IsPlayer(unit))
				{
					if (member.m_bSentry)
						member.ReleasePost();
					team.m_aMembers.Remove(j);
					continue;
				}
				SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(unit);
				SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(unit);
				if ((body && body.GetCharacterController().IsDead()) || (damage && damage.IsDestroyed()))
				{
					if (member.m_bSentry)
						member.ReleasePost();
					Retain(unit, age);
					team.m_aMembers.Remove(j);
					continue;
				}

				if (member.m_bSentry)
					member.HoldPost();

				vector position = unit.GetOrigin();
				if ((age == 1 || age == 15 || age == 60) && team.m_vPerimeterCentre != vector.Zero)
					PrintFormat("Domination | Sentry age=%1 post=%2 member=%3 position=%4 radius=%5", age, team.m_vPerimeterCentre, j, position, vector.DistanceXZ(position, team.m_vPerimeterCentre));
				float distance = vector.DistanceXZ(position, m_vCentre);
				// External patrols remain active without contributing to zone control.
				if (distance <= CAPTURE_RADIUS)
					inside++;

				if (distance <= withdrawalRadius)
					member.m_iOutsideSince = -1;
				else if (!team.m_bInbound)
				{
					if (member.m_iOutsideSince < 0)
						member.m_iOutsideSince = age;
					else if (age - member.m_iOutsideSince >= WITHDRAWAL_SECONDS && RemoveDefender(unit))
					{
						team.m_aMembers.Remove(j);
						continue;
					}
				}
				if (distance < closest)
				{
					closest = distance;
					nearest = position;
				}
			}

			int count = team.m_aMembers.Count();
			if (!count && !team.Pending())
			{
				ReleaseTeam(team, age, false);
				m_aTeams.Remove(i);
				continue;
			}
			if (count && team.CheckApproach(this, age, nearest, closest))
			{
				ReleaseTeam(team, age, true);
				m_aTeams.Remove(i);
				continue;
			}
			if (team.m_bInbound)
			{
				m_iInboundGroups++;
				m_iInboundUnits += count;
			}
			else
				m_iActive += count;

			if (team.m_Crew)
				team.m_Crew.Update();
			if (team.m_Route && !team.m_bInbound)
				team.m_Route.Update(this, age);
		}
		if (age % 30 == 0)
			Sweep(age, false);
		if (age == 1 || age % 300 == 0)
			PrintFormat("Domination | Roster age=%1 active=%2 inbound=%3 in AO=%4 groups=%5 pending cleanup=%6", age, m_iActive, m_iInboundUnits, inside, m_aTeams.Count(), m_aRemnants.Count());
		return inside;
	}

	//------------------------------------------------------------------------------------------------
	IEntity Spawn(ResourceName prefab, vector point, float yaw = 0, IEntity alignment = null)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		if (alignment)
			alignment.GetTransform(params.Transform);
		else
			Math3D.AnglesToMatrix(Vector(yaw, 0, 0), params.Transform);
		params.Transform[3] = point;
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	int CountCoalition()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		int inside;
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter body = GC_LobbyPlayerController.ResolvePlayingCharacter(players, id);
			if (body && body.GetFactionKey() == "COAL" && vector.DistanceXZ(body.GetOrigin(), m_vCentre) <= CAPTURE_RADIUS)
				inside++;
		}
		return inside;
	}

	//------------------------------------------------------------------------------------------------
	static bool RemoveDefender(IEntity unit)
	{
		if (!unit || EntityUtils.IsPlayer(unit))
			return false;

		// Direct deletion bypasses TILW's OnDeath character deregistration.
		typename triggerType = "TILW_TriggerSystem".ToType();
		GameSystem system;
		if (triggerType)
			system = GameSystem.Cast(GetGame().GetWorld().FindSystem(triggerType));
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(unit);
		if (system && character)
		{
			if (!GetGame().GetScriptModule().Call(system, "RemoveCharacter", false, null, character))
				return false;
		}
		SCR_EntityHelper.DeleteEntityAndChildren(unit);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool SetFlag(int index, bool held)
	{
		if (index < m_aFlags.Count() && m_aFlags[index] && m_aBlue[index] == held)
			return true;

		ResourceName prefab = "{6EDAC82F356D1000}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/TLP_Chernodomi_DomFlagRed.et";
		if (held)
			prefab = "{6EDAC82F356D1001}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/TLP_Chernodomi_DomFlagBlue.et";

		IEntity pole = Spawn(prefab, m_aBunkers[index]);
		if (!pole)
			return false;
		if (index == m_aFlags.Count())
		{
			m_aFlags.Insert(pole);
			m_aBlue.Insert(held);
			return true;
		}

		if (m_aFlags[index])
			SCR_EntityHelper.DeleteEntityAndChildren(m_aFlags[index]);
		m_aFlags[index] = pole;
		m_aBlue[index] = held;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool BuildTower()
	{
		m_Tower = Spawn("{6EDAC82F356D1002}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/TLP_Chernodomi_DomTransmitter.et", m_vTower);
		if (!m_Tower)
			return false;
		m_vTower = m_Tower.GetOrigin();
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Tower);
		if (damage && TLP_DominationTowerHitZone.Cast(damage.GetDefaultHitZone()))
			return true;
		Print("Domination | Missing explosive-only tower hit zone", LogLevel.ERROR);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool Online()
	{
		if (!m_Tower)
			return false;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Tower);
		return damage && !damage.IsDestroyed() && damage.GetDefaultHitZone().GetHealth() > 0;
	}

	//------------------------------------------------------------------------------------------------
	bool ClearOfPlayers(vector site, float minimum)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			IEntity body = players.GetPlayerControlledEntity(id);
			if (body && vector.DistanceXZ(body.GetOrigin(), site) < minimum)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindDeployment(bool inbound, bool mounted, out vector site)
	{
		float clearance = 3;
		if (mounted)
			clearance = 6;
		for (int i; i < 48; i++)
		{
			float angle = Math.RandomFloat(0, Math.PI2);
			float distance = Math.RandomFloat(90, 680);
			if (inbound)
				distance = Math.RandomFloat(1250, 1650);

			vector point = m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * distance;
			point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			if (!SCR_WorldTools.FindEmptyTerrainPosition(site, point, 24, clearance, 5))
				continue;

			if (ValidDeployment(site, inbound, mounted))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected vector m_vVehicleProbe;
	protected int m_iNearbyTrees;
	protected bool m_bTreeBlocked;

	//------------------------------------------------------------------------------------------------
	protected bool CheckVehicleTree(IEntity entity)
	{
		if (!Tree.Cast(entity))
			return true;
		float distance = vector.DistanceXZ(entity.GetOrigin(), m_vVehicleProbe);
		if (distance > 26)
			return true;
		m_iNearbyTrees++;
		if (distance < 16 || m_iNearbyTrees >= 5)
		{
			m_bTreeBlocked = true;
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OpenVehicleSite(vector site)
	{
		m_vVehicleProbe = site;
		m_iNearbyTrees = 0;
		m_bTreeBlocked = false;
		GetGame().GetWorld().QueryEntitiesBySphere(site, 27, CheckVehicleTree, null, EQueryEntitiesFlags.STATIC);
		return !m_bTreeBlocked;
	}

	//------------------------------------------------------------------------------------------------
	bool ValidDeployment(vector site, bool inbound, bool mounted)
	{
		// Reserve a formation margin outside the 1150 m airfield exclusion.
		if (site[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), site) || vector.DistanceXZ(site, m_vCore) <= 1230)
			return false;
		if (inbound)
		{
			if (vector.DistanceXZ(site, m_vCentre) < 1200 || !ClearOfPlayers(site, 680))
				return false;
		}
		else if (vector.DistanceXZ(site, m_vCentre) > 720 || !ClearOfPlayers(site, 180))
			return false;

		if (mounted && (!Level(site) || !OpenVehicleSite(site)))
			return false;
		if (Math.AbsFloat(site[1] - GetGame().GetWorld().GetSurfaceY(site[0], site[2])) > 0.5)
			return false;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool Level(vector site)
	{
		for (int j; j < 8; j++)
		{
			float a = j * Math.PI2 / 8;
			float y = GetGame().GetWorld().GetSurfaceY(site[0] + Math.Cos(a) * 6, site[2] + Math.Sin(a) * 6);
			if (Math.AbsFloat(y - site[1]) > 0.85)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Replace the failed approach with a different dry entry point on the near side of the AO.
	bool Redirect(TLP_DominationGroup team, vector origin, int bunker)
	{
		vector delta = origin - m_vCentre;
		float bearing = Math.Atan2(delta[2], delta[0]);
		float clearance = 3;
		if (team.m_Crew)
			clearance = 6;
		for (int i; i < 16; i++)
		{
			float shift = 0.24 + 0.15 * (i / 2);
			if (i % 2 == 0)
				shift = -shift;
			float angle = bearing + shift;
			vector point = m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * 630;
			point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			vector entry;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(entry, point, 24, clearance, 5))
				continue;
			if (vector.DistanceXZ(entry, m_vCore) <= 1230 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), entry))
				continue;
			if (team.m_Crew && !Level(entry))
				continue;
			team.ClearOrders();
			if (!team.Order(this, MOVE, entry))
				return false;
			if (!team.m_Crew)
				team.Order(this, DEFEND, m_aBunkers[bunker]);
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected ref TLP_DominationTank m_Tank;

	//------------------------------------------------------------------------------------------------
	protected ref TLP_DominationCheckpoint m_Checkpoint;

	bool PreparePosts()
	{
		if (!m_Field)
			m_Field = new TLP_DominationField(this);
		return m_Field.PreparePosts();
	}

	//------------------------------------------------------------------------------------------------
	void Configure(int budget)
	{
		array<int> levels = {75, 90, 110, 125, 150, 200};
		int tier = levels.Find(budget);
		if (tier < 0)
			tier = 2;
		array<int> sentries = {2, 3, 3, 4, 4, 6};
		array<int> circuits = {2, 2, 2, 2, 3, 4};
		array<int> towns = {1, 2, 2, 3, 3, 4};
		array<int> patrolGroups = {3, 3, 4, 4, 5, 7};
		array<int> patrolMen = {16, 20, 25, 29, 34, 45};
		array<int> cooldowns = {120, 105, 90, 90, 75, 60};
		array<int> limits = {1, 2, 2, 2, 3, 3};
		m_iBudget = levels[tier];
		m_iPostTarget = sentries[tier];
		m_iCircuits = circuits[tier];
		m_iTownGroups = towns[tier];
		m_iPatrolCount = patrolMen[tier];
		m_iCooldown = cooldowns[tier];
		m_iNextWave = m_iCooldown;
		m_iInboundLimit = limits[tier];
		m_iCheckpoints = 1;

		// Mount indices: UAZ 0, ZU-23 1, BRDM 2, BTR 3, BMP 4/5, T-72 6.
		int scout = Math.RandomInt(0, 2) * 2;
		m_aFleet.Insert(scout);
		if (tier >= 2)
			m_aFleet.Insert(1);
		m_aFleet.Insert(3);
		if (tier >= 1)
			m_aFleet.Insert(Math.RandomInt(4, 6));
		m_aFleet.Insert(6);
		if (tier >= 3)
			m_aFleet.Insert(2 - scout);
		if (tier >= 4)
		{
			m_iCheckpoints = 2;
			m_aFleet.Insert(3);
		}
		if (tier == 5)
		{
			m_aFleet.Insert(Math.RandomInt(4, 6));
			m_aFleet.Insert(6);
		}
		m_iCheckpointStage = FleetSize() + 3 + patrolGroups[tier];
		PrintFormat("Domination | Tier plan vehicles=%1 posts=%2 checkpoints=%3 circuits=%4 town=%5 patrols=%6 cooldown=%7 inbound=%8", FleetSize(), m_iPostTarget, m_iCheckpoints, m_iCircuits, m_iTownGroups, patrolGroups[tier], m_iCooldown, m_iInboundLimit);
	}

	//------------------------------------------------------------------------------------------------
	int FleetSize()
	{
		return m_aFleet.Count();
	}

	//------------------------------------------------------------------------------------------------
	bool SkipOptional(int index)
	{
		if (index < FleetSize())
			return true;
		if (index <= m_iCheckpointStage)
			return false;
		if (index < m_iCheckpointStage + m_iCheckpoints)
			return true;
		int circuit = index - m_iCheckpointStage - m_iCheckpoints;
		if (circuit < m_iCircuits)
			return true; // An unusable coastline must not invalidate an otherwise complete AO.
		if (!m_Field.NeedsPost())
			return false;
		m_Field.Commit();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool PrepareGarrison(int index)
	{
		if (index == m_iCheckpointStage + m_iCheckpoints)
			return m_Perimeter.Advance(this, m_aTeams);
		if (index >= m_iCheckpointStage && index < m_iCheckpointStage + m_iCheckpoints)
		{
			if (!m_Checkpoint)
				m_Checkpoint = new TLP_DominationCheckpoint(this);
			return m_Checkpoint.Advance();
		}
		if (index >= FleetSize() || m_aFleet[index] != 6)
			return true;
		if (!m_Tank)
			m_Tank = new TLP_DominationTank(this);
		return m_Tank.Advance();
	}

	//------------------------------------------------------------------------------------------------
	protected bool Deploy(int type, int bunker, int age)
	{
		bool inbound = age > 0;
		IEntity trench;
		vector site;
		vector target = m_aBunkers[bunker];
		if (type == 6 && !inbound)
		{
			if (!m_Tank || !m_Tank.Ready())
			{
				m_Tank = null;
				return false;
			}
			target = m_Tank.m_vTarget;
			trench = m_Tank.SpawnTrench();
			site = m_Tank.m_vSite;
			m_Tank = null;
			if (!trench)
				return false;
		}
		else if (!FindDeployment(inbound, type >= 0, site))
			return false;
		TLP_DominationGroup team = new TLP_DominationGroup();
		if (type < 0)
		{
			team.m_Group = SCR_AIGroup.Cast(Spawn(SQUAD, site));
			if (!team.m_Group)
				return false;
		}
		else
		{
			if (!Mount(team, type, site, target, trench))
			{
				if (trench)
					SCR_EntityHelper.DeleteEntityAndChildren(trench);
				return false;
			}
			if (trench)
				m_aProps.Insert(trench);
		}

		if (inbound)
		{
			team.BeginApproach(age, bunker, vector.DistanceXZ(site, m_vCentre));
			vector approach = target + (site - target).Normalized() * 80;
			approach[1] = GetGame().GetWorld().GetSurfaceY(approach[0], approach[2]);
			if (!team.Order(this, MOVE, approach) || (type < 0 && !team.Order(this, DEFEND, target)))
			{
				ReleaseTeam(team, age, true);
				return false;
			}
		}
		if (type == 0 || type == 2 || (type >= 3 && type <= 5))
			team.m_Route = new TLP_DominationRoute(team.m_Group, team.m_Crew, type >= 3);
		m_aTeams.Insert(team);
		if (!inbound)
		{
			m_iSpawned += team.m_aMembers.Count();
			m_iVehicles++;
		}
		PrintFormat("Domination | Deployment age=%1 type=%2 site=%3 bunker=%4", age, type, site, bunker + 1);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Mount(TLP_DominationGroup team, int type, vector site, vector target, IEntity trench)
	{
		array<ResourceName> fleet = {
			"{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et",
			"{FD109F3702AAB392}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_ZU23.et",
			"{9AEDF323A812F9ED}Prefabs/Vehicles/Wheeled/BRDM2/BRDM2_AFRF.et",
			"{447CFE8D73F95C3E}Prefabs/Vehicles/Wheeled/BTR70/BTR70_AFRF.et",
			"{6307F39383D2EEB9}Prefabs/Vehicles/Tracked/BMP1/BMP1_Green.et",
			"{D0C221AB104B740A}IFV/BMP2/BMP2_Olive_taloshatchtest.et",
			"{2BBEDCA4AF118A09}Prefabs/Vehicles/Tracked/T72A/T72A_Green.et"
		};
		vector direction = target - site;
		IEntity vehicle = Spawn(fleet[type], site + vector.Up * 0.3, Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG, trench);
		if (!vehicle)
			return false;

		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		array<BaseCompartmentSlot> slots = {};
		if (seats)
			seats.GetCompartments(slots);
		AIGroup group;
		array<IEntity> crew = {};
		TLP_DominationCrew watch = new TLP_DominationCrew();
		watch.m_Vehicle = vehicle;
		if (trench)
			watch.ParkTank(site);
		bool driver;
		bool gunner;
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.IsOccupied() || !slot.IsCompartmentAccessible())
				continue;

			// Several vehicles call both seats TurretCompartment. Prefer their unique role.
			string name = slot.GetCompartmentName(true);
			if (slot.GetUIInfo())
				name += " " + slot.GetUIInfo().GetName();
			if (slot.GetOwner() && slot.GetOwner().GetPrefabData())
				name += " " + slot.GetOwner().GetPrefabData().GetPrefabName();
			name.ToLower();
			ResourceName character = GUNNER;
			if (slot.GetType() == ECompartmentType.PILOT)
				character = DRIVER;
			else if (name.Contains("commander") || name.Contains("_cmd_"))
				character = "{F4635BF67C86B32E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewCommander.et";
			else if (slot.GetType() != ECompartmentType.TURRET)
				continue;

			IEntity soldier = slot.SpawnCharacterInCompartment(character, group);
			if (!soldier)
				continue;
			crew.Insert(soldier);
			watch.Watch(soldier, slot, character == GUNNER);
			PrintFormat("Domination | Seat type=%1 name=%2 gunner=%3", type, name, character == GUNNER);
			if (character == DRIVER)
			{
				driver = true;
				continue;
			}
			if (character == GUNNER)
				gunner = true;
			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
			if (combat)
				combat.GC_KeepSpawnedGunnerSeated();
		}

		if (!group || !driver || !gunner)
		{
			PrintFormat("Domination | Cannot crew %1", fleet[type], level: LogLevel.WARNING);
			foreach (IEntity member : crew)
				m_Cleanup.RetireDefender(member);
			if (group)
				SCR_EntityHelper.DeleteEntityAndChildren(group);
			SCR_EntityHelper.DeleteEntityAndChildren(vehicle);
			return false;
		}

		foreach (IEntity member : crew)
			team.Add(member);
		team.m_Group = group;
		team.m_Crew = watch;
		return true;
	}

	protected static const ResourceName EMPTY = "{CF909E9A9490A227}Prefabs/Groups/OPFOR/Russia/2025/Group_AFRF_2025_Base.et";

	//------------------------------------------------------------------------------------------------
	//! Only the five initial bunker sentries may overlap the protected airfield.
	protected bool BunkerPosts(int bunker, int count, array<vector> positions, out int inside)
	{
		IEntity nest = m_aNests[bunker];
		if (!nest)
			return false;

		BaseWorld world = nest.GetWorld();
		vector centre = nest.GetOrigin();
		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		ray.LayerMask = EPhysicsLayerDefs.Projectile;
		TraceBox body = new TraceBox();
		body.Flags = ray.Flags;
		body.LayerMask = ray.LayerMask;
		body.Mins = "-0.35 0 -0.35";
		body.Maxs = "0.35 1.75 0.35";

		// Probe the actual roof and floor before using posts immediately outside.
		inside = 0;
		float bearing = Math.RandomFloat(0, 360);
		// Two interleaved passes keep accepted posts. Never reserve slots for outdoor guards.
		for (int i; i < 240 && positions.Count() < count; i++)
		{
			bool interior = i < 160;
			if (i == 80 || i == 160)
				bearing += 23;
			int ring = i % 5;
			float radius = 1.1 + ring * 0.55;
			if (!interior)
			{
				ring = i % 4;
				radius = 4.5 + ring * 0.75;
			}

			vector point = centre + vector.FromYaw(bearing + i * 137.508) * radius;
			point[1] = world.GetSurfaceY(point[0], point[2]);
			if (vector.DistanceXZ(point, m_vCentre) > 800 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, point))
				continue;

			bool crowded = false;
			foreach (vector other : positions)
			{
				if (vector.DistanceXZ(point, other) < 1.5)
				{
					crowded = true;
					break;
				}
			}
			if (crowded)
				continue;

			ray.Start = point + vector.Up * 1.35;
			ray.End = point - vector.Up * 0.25;
			float hit = world.TraceMove(ray, null);
			if (hit >= 1 || ray.TraceNorm[1] < 0.9 || (ray.TraceEnt && ray.TraceEnt != nest))
				continue;

			vector floorPoint = vector.Lerp(ray.Start, ray.End, hit);
			if (floorPoint[1] - point[1] > 0.65)
				continue;

			body.Start = floorPoint + vector.Up * 0.12;
			body.End = body.Start + vector.Up * 0.05;
			if (world.TraceMove(body, null) < 1)
				continue;

			ray.Start = floorPoint + vector.Up * 1.85;
			ray.End = ray.Start + vector.Up * 3;
			bool sheltered = world.TraceMove(ray, null) < 1 && ray.TraceEnt == nest;
			if (interior && !sheltered)
				continue;
			if (!ClearOfPlayers(floorPoint, 180))
				continue;
			if (sheltered)
				inside++;
			positions.Insert(floorPoint + vector.Up * 0.03);
		}

		return inside > 0 && positions.Count() == count;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Formation(int count, array<vector> positions, out vector site)
	{
		for (int attempt; attempt < 8; attempt++)
		{
			positions.Clear();
			if (!FindDeployment(false, false, site))
				continue;
			// Patrols deploy before the defence survey and keep their original placement.
			if (m_Town && !m_Town.Spaced(site, 150))
				continue;
			if (m_Field.Spread(count, site, positions, attempt >= 6))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Section(int count, int bunker, bool patrol)
	{
		vector site;
		bool town = false;
		array<vector> positions = {};
		if (bunker >= 0)
		{
			site = m_aBunkers[bunker];
			int inside;
			if (!BunkerPosts(bunker, count, positions, inside))
			{
				PrintFormat("Domination | Bunker %1 posts unavailable: %2 inside, %3 total", bunker + 1, inside, positions.Count());
				return false;
			}
			PrintFormat("Domination | Bunker %1 sentries: %2 inside, %3 close", bunker + 1, inside, count - inside);
		}
		else if (!patrol)
		{
			if (!m_Town)
				m_Town = new TLP_DominationTown(this);
			town = m_Town.Plan(count, positions, site);
			if (!town && !Formation(count, positions, site))
				return false;
		}
		else if (!Formation(count, positions, site))
			return false;

		return CreateSection(positions, site, bunker, patrol, town, false);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Perimeter(bool checkpoint = false)
	{
		vector site;
		array<vector> positions = {};
		array<IEntity> props = {};
		float approach = -999;
		bool ready;
		if (checkpoint)
		{
			ready = m_Checkpoint.Build(m_Field, props);
			site = m_Checkpoint.m_vSite;
			approach = m_Checkpoint.m_fYaw;
			positions.Copy(m_Checkpoint.m_aGuards);
			if (ready)
			{
				// The mobile AT man leads. The two anchored guards keep their own arcs.
				positions.InsertAt(m_Checkpoint.m_vAT, 0);
				PrintFormat("Domination | Checkpoint AT=%1 guards=%2 and %3", positions[0], positions[1], positions[2]);
			}
			m_Checkpoint = null;
		}
		else
			ready = m_Field.Post(site, positions, props);
		if (ready && CreateSection(positions, site, -1, false, false, true, approach))
		{
			if (!checkpoint)
				m_Field.Commit();
			else if (m_vFirstCheckpoint == vector.Zero)
				m_vFirstCheckpoint = site;
			foreach (IEntity prop : props)
				m_aProps.Insert(prop);
			return true;
		}
		foreach (IEntity failed : props)
			SCR_EntityHelper.DeleteEntityAndChildren(failed);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CreateSection(array<vector> positions, vector site, int bunker, bool patrol, bool town, bool post, float approach = -999, int circuit = -1)
	{
		// Roadside posts and moving circuit pairs supply their own starting heading.
		bool perimeter = post && approach == -999;
		bool checkpoint = post && !perimeter;
		bool fixedGuard = bunker >= 0;
		int count = positions.Count();
		SCR_AIGroup group = SCR_AIGroup.Cast(Spawn(EMPTY, site));
		if (!group)
			return false;
		TLP_DominationGroup team = new TLP_DominationGroup();
		team.m_Group = group;
		array<ResourceName> roles = {
			"{725760D740B6846E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_SL.et",
			"{4DC84FD21C7D329E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_MG.et",
			"{3460EFDE6FFC22B7}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_Rifleman.et",
			"{C777F8090BBB3821}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AT.et",
			"{BE8CE55D35BD9836}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AAT.et",
			"{0F4F8C2F2525B8F7}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_SR.et"
		};
		for (int i; i < count; i++)
		{
			int role = i;
			if (role >= roles.Count())
				role = 2;
			float yaw = Math.RandomFloat(0, 360);
			if (checkpoint)
			{
				if (i == 0)
					role = 3;
				else if (i == 1)
					role = 2;
				else
					role = 1;
				yaw = approach;
				if (i == 2)
					yaw += 180;
			}
			else if (post)
			{
				vector outward = site - m_vCentre;
				yaw = Math.Atan2(outward[0], outward[2]) * Math.RAD2DEG;
				if (i == 0)
					role = 2;
			}
			else if (circuit >= 0)
			{
				yaw = approach;
				if (i == 1)
					role = 2;
			}
			else if (bunker >= 0)
			{
				vector direction = positions[i] - site;
				yaw = Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG;
			}
			IEntity soldier = Spawn(roles[role], positions[i], yaw);
			team.Add(soldier, fixedGuard || (checkpoint && i > 0));
			if (!soldier || !group.AddAIEntityToGroup(soldier))
			{
				ReleaseTeam(team, 0, true);
				return false;
			}
		}

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility)
		{
			if (perimeter || checkpoint)
				utility.SetMaxAutonomousDistance(PERIMETER_RADIUS);
			else
				utility.SetMaxAutonomousDistance(50);
		}
		if (patrol)
			team.m_Route = new TLP_DominationRoute(group, null, false, circuit);
		else if (!fixedGuard)
		{
			int radius = 80;
			if (perimeter || checkpoint)
				radius = PERIMETER_RADIUS;
			if (checkpoint)
				site = positions[0];
			else if (town)
				radius = 35;
			if (!team.Order(this, DEFEND, site, radius))
			{
				ReleaseTeam(team, 0, true);
				return false;
			}
			if (perimeter)
				team.m_vPerimeterCentre = site;
			else if (!checkpoint)
				m_Town.Commit(site, positions, town);
		}
		m_aTeams.Insert(team);
		m_iSpawned += count;
		m_iSquads++;
		PrintFormat("Domination | Infantry=%1 bunker=%2 patrol=%3 site=%4", count, bunker + 1, patrol, site);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Actual crew and optional post counts determine the remaining infantry budget.
	bool Garrison(int index)
	{
		if (index < FleetSize())
			return Deploy(m_aFleet[index], index % 3, 0);
		if (index < FleetSize() + 3)
			return Section(5, index - FleetSize(), false);

		int infantry = m_iBudget - m_iSpawned;
		if (index < m_iCheckpointStage)
		{
			int size = m_iPatrolCount / (m_iCheckpointStage - index);
			if (!Section(size, -1, true))
				return false;
			m_iPatrolCount -= size;
			return true;
		}
		if (index < m_iCheckpointStage + m_iCheckpoints)
			return Perimeter(true);
		int circuitIndex = index - m_iCheckpointStage - m_iCheckpoints;
		if (circuitIndex < m_iCircuits)
		{
			array<vector> pair = {};
			float yaw;
			int start = m_Perimeter.Start(this, circuitIndex, m_iCircuits, pair, yaw);
			if (start < 0 || !CreateSection(pair, pair[0], -1, true, false, false, yaw, start))
				return false;
			m_Perimeter.Commit(start);
			return true;
		}
		if (m_Field.NeedsPost())
			return Perimeter();
		int groups = Math.Ceil(infantry / 8.0);
		bool deployed = Section(infantry / groups, -1, false);
		if (m_iSpawned == m_iBudget)
		{
			m_Town = null;
			m_Field = null;
		}
		return deployed;
	}

	//------------------------------------------------------------------------------------------------
	void Support(int age)
	{
		if (age >= m_iNextWave && m_iInboundGroups < m_iInboundLimit && m_iBudget - m_iActive - m_iInboundUnits >= 8)
		{
			// Retry later if the approaches are occupied. Never relax the exclusion distance.
			m_iNextWave = age + 15;
			int type = -1;
			if (Math.RandomInt(0, 3) == 0)
				type = Math.RandomInt(0, 7);
			if (Deploy(type, Math.RandomInt(0, 3), age))
				m_iNextWave = age + m_iCooldown;
		}

		m_Mortars.Update(this, m_aTeams, age);
	}

	//------------------------------------------------------------------------------------------------
	static bool PlayerAboard(IEntity vehicle)
	{
		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!seats)
			return false;
		array<IEntity> occupants = {};
		seats.GetOccupants(occupants);
		foreach (IEntity occupant : occupants)
		{
			if (occupant && EntityUtils.IsPlayer(occupant))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void StandDown()
	{
		if (m_Tower)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Tower);
		foreach (TLP_DominationGroup team : m_aTeams)
			ReleaseTeam(team, 0, true);
		m_aTeams.Clear();
		m_Perimeter = null;
		Sweep(0, true);
	}

	//------------------------------------------------------------------------------------------------
	void Cleanup()
	{
		foreach (IEntity pole : m_aFlags)
		{
			if (pole)
				SCR_EntityHelper.DeleteEntityAndChildren(pole);
		}
		foreach (IEntity prop : m_aProps)
		{
			if (prop)
				SCR_EntityHelper.DeleteEntityAndChildren(prop);
		}
	}
}
