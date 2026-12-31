//! Local movement state is discarded when the side force sleeps.
class TLP_Chernodomi_GuardRoute
{
	float Bearing;
	vector Destination;
	int NextCheck;
	int Deadline;
	bool Moving;
}

//! One Russian officer. Only a confirmed death with Coalition presence pays out.
class TLP_Chernodomi_HVT : TLP_Chernodomi_SideForce
{
	static const float RADIUS = 200;
	static const ResourceName OFFICER = "{EB49D94E5D51B5FE}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_PL.et";
	ref map<string, int> Reasons = new map<string, int>();
	bool Reject(string reason)
	{
		Reasons.Set(reason, Reasons.Get(reason) + 1);
		return false;
	}
	void Report(string stage)
	{
		string summary;
		foreach (string reason, int total : Reasons)
			summary += " " + reason + "=" + total.ToString();
		PrintFormat("HVT TEST | Rejected %1%2", stage, summary);
	}
	IEntity House;
	bool Killed;
	bool Invalid;
	protected static const int PATROL = 3;
	protected static const int UAZ_FALLBACK = 6;
	protected static const int BMP_FALLBACK = 7;
	protected static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	protected ref array<vector> m_aCircuit = {};
	protected int m_iLeg;
	protected int m_iAge;
	protected ref map<int, ref TLP_Chernodomi_GuardRoute> m_mRoutes = new map<int, ref TLP_Chernodomi_GuardRoute>();
	protected ref TLP_DominationWave m_Planner = new TLP_DominationWave();

	//------------------------------------------------------------------------------------------------
	//! Validate the roster before announcing the objective. No units are created here.
	bool Plan(vector centre, vector core, vector main, int difficulty)
	{
		m_Planner.m_vCentre = centre;
		m_Planner.m_vCore = core;
		float bearing = Math.RandomFloat(0, Math.PI2);
		int strength = 8;
		if (difficulty == 75)
			strength = 4;
		Reasons.Clear();
		if (!Squad(1, strength, m_aTroops[0].Site, main, bearing))
		{
			Report("squad1 legs=" + m_aCircuit.Count().ToString());
			return false;
		}
		Reasons.Clear();
		if (difficulty >= 150 && !Squad(2, 8, m_aTroops[0].Site, main, bearing + Math.PI))
		{
			Report("squad2 legs=" + m_aCircuit.Count().ToString());
			return false;
		}

		for (int i; i < 12; i++)
		{
			float angle = bearing + Math.PI2 * i / 12;
			vector seed = centre + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * (RADIUS - 30);
			vector leg;
			if (Position(seed, 22, false, main, leg))
				m_aCircuit.Insert(leg);
		}
		Reasons.Clear();
		if (m_aCircuit.Count() < 8 || !Squad(PATROL, 2, m_aCircuit[0], main, bearing))
		{
			Report("patrol legs=" + m_aCircuit.Count().ToString());
			return false;
		}

		Reasons.Clear();
		bool replaceUAZ, replaceBMP;
		if (difficulty >= 125 && !Mount(4, "{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et", main, replaceUAZ))
		{
			Report("UAZ legs=" + m_aCircuit.Count().ToString());
		}
		Reasons.Clear();
		if (difficulty >= 200 && !Mount(5, "{6307F39383D2EEB9}Prefabs/Vehicles/Tracked/BMP1/BMP1_Green.et", main, replaceBMP))
		{
			Report("BMP legs=" + m_aCircuit.Count().ToString());
		}
		// Reserve both vehicle sites before any replacement infantry take up space.
		if (replaceUAZ)
			ReplacementSquad(UAZ_FALLBACK, main, bearing + Math.PI * 0.5);
		if (replaceBMP)
			ReplacementSquad(BMP_FALLBACK, main, bearing - Math.PI * 0.5);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Position(vector seed, float radius, bool mounted, vector main, out vector site)
	{
		float clearance = 1;
		if (mounted)
			clearance = 6;
		seed[1] = GetGame().GetWorld().GetSurfaceY(seed[0], seed[2]);
		if (!SCR_WorldTools.FindEmptyTerrainPosition(site, seed, radius, clearance, 5))
			return Reject("noSpace");
		if (vector.DistanceXZ(site, m_Planner.m_vCentre) > RADIUS - 5 || vector.DistanceXZ(site, main) < MAIN_SEPARATION)
			return Reject("radiusOrMain");
		foreach (TLP_Chernodomi_SideSlot vehicle : m_aVehicles)
		{
			if (vector.DistanceXZ(site, vehicle.Site) < clearance + 6)
				return Reject("vehicleSpacing");
		}
		foreach (TLP_Chernodomi_SideSlot unit : m_aTroops)
		{
			if (vector.DistanceXZ(site, unit.Site) < clearance + 1.5)
				return Reject("unitSpacing");
		}
		if (m_Planner.ValidDeployment(site, false, mounted))
			return true;
		if (site[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), site))
			return Reject("water");
		if (vector.DistanceXZ(site, m_Planner.m_vCore) <= 1230)
			return Reject("airfield");
		if (!m_Planner.ClearOfPlayers(site, 180))
			return Reject("player");
		if (mounted && !m_Planner.Level(site))
			return Reject("slope");
		if (Math.AbsFloat(site[1] - GetGame().GetWorld().GetSurfaceY(site[0], site[2])) > 0.5)
			return Reject("height");
		return Reject("trees");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Squad(int squadId, int count, vector origin, vector main, float bearing)
	{
		array<ResourceName> roles = {
			"{725760D740B6846E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_SL.et",
			"{3460EFDE6FFC22B7}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_Rifleman.et",
			"{4DC84FD21C7D329E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_MG.et",
			"{C777F8090BBB3821}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AT.et",
			"{BE8CE55D35BD9836}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AAT.et"
		};
		vector anchor = origin;
		if (squadId != PATROL)
			anchor += Vector(Math.Sin(bearing), 0, Math.Cos(bearing)) * 27;
		if (squadId != PATROL && vector.DistanceXZ(anchor, m_Planner.m_vCentre) > RADIUS - 20)
			anchor = vector.Lerp(origin, m_Planner.m_vCentre, 0.17);
		int placed;
		for (int i; i < count * 6 && placed < count; i++)
		{
			float angle = Math.RandomFloat(0, Math.PI2);
			vector site;
			if (!Position(anchor + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * Math.RandomFloat(3, 14), 9, false, main, site))
				continue;
			int role = placed;
			if (role >= roles.Count())
				role = 1;
			if (!AddSoldier(roles[role], site, Math.RandomFloat(0, 360), squadId))
				return false;
			placed++;
		}
		return placed == count;
	}

	//------------------------------------------------------------------------------------------------
	protected void ReplacementSquad(int id, vector main, float bearing)
	{
		int first = m_aTroops.Count();
		Reasons.Clear();
		for (int attempt; attempt < 4; attempt++)
		{
			float angle = bearing + attempt * Math.PI * 0.5;
			vector origin = m_Planner.m_vCentre + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * 55;
			if (Squad(id, 4, origin, main, angle))
			{
				for (int i = first; i < m_aTroops.Count(); i++)
					m_aTroops[i].Optional = true;
				PrintFormat("HVT TEST | Planned four replacement infantry for squad %1 at %2", id, m_aTroops[first].Site);
				return;
			}
			// Discard partial plans before trying a different sector.
			while (m_aTroops.Count() > first)
				m_aTroops.Remove(m_aTroops.Count() - 1);
		}
		Report("replacement infantry " + id.ToString());
	}

	protected bool Mount(int squadId, ResourceName prefab, vector main, out bool exhausted)
	{
		exhausted = false;
		for (int i; i < 48; i++)
		{
			float angle = Math.RandomFloat(0, Math.PI2);
			vector seed = m_Planner.m_vCentre + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * Math.RandomFloat(45, RADIUS - 25);
			vector site;
			if (!Position(seed, 20, true, main, site))
				continue;
			vector driver;
			vector gunner;
			if (!Position(site + "10 0 0", 2, false, main, driver) || !Position(site - "10 0 0", 2, false, main, gunner))
				continue;
			int vehicle = AddVehicle(prefab, site, Math.RandomFloat(0, 360));
			if (vehicle < 0)
				return false;
			if (AddSoldier("{B53700BBF8DC1401}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewDriver.et", driver, 0, squadId, vehicle, 0)
				&& AddSoldier("{521CA75BD02B1DAC}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewGunner.et", gunner, 0, squadId, vehicle, 1))
				return true;
			while (m_aTroops.Count() > 0 && m_aTroops[m_aTroops.Count() - 1].VehicleIndex == vehicle)
				m_aTroops.Remove(m_aTroops.Count() - 1);
			m_aVehicles.Remove(vehicle);
			return false;
		}
		exhausted = true;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Resolve the role again after waking. Seat ordering varies between the UAZ and BMP.
	override protected BaseCompartmentSlot CrewSeat(array<BaseCompartmentSlot> slots, int index)
	{
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.IsOccupied() || !slot.IsCompartmentAccessible())
				continue;
			if (index == 0 && slot.GetType() == ECompartmentType.PILOT)
				return slot;
			if (index != 1 || slot.GetType() != ECompartmentType.TURRET)
				continue;
			string label = slot.GetCompartmentName(true);
			if (slot.GetUIInfo())
				label += slot.GetUIInfo().GetName();
			if (slot.GetOwner() && slot.GetOwner().GetPrefabData())
				label += slot.GetOwner().GetPrefabData().GetPrefabName();
			label.ToLower();
			if (!label.Contains("commander") && !label.Contains("_cmd_"))
				return slot;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OrderTeam(TLP_DominationGroup team, TLP_DominationWave spawner, TLP_Chernodomi_SideSlot soldier)
	{
		if (soldier.Squad == 1 || soldier.Squad == 2 || soldier.Optional)
			return true;
		if (soldier.Squad != PATROL)
			return super.OrderTeam(team, spawner, soldier);
		m_iLeg = 1;
		return team.Order(spawner, MOVE, m_aCircuit[m_iLeg], 10);
	}

	//------------------------------------------------------------------------------------------------
	//! Squad 1 stays close to the officer. Squad 2 screens the approaches.
	protected void MoveTeam(int id, TLP_DominationGroup team)
	{
		if (!team || !team.m_Group || team.m_Group.GetAgentsCount() == 0)
			return;
		bool mounted = team.m_Crew != null;
		bool outerGuard = id == 2 || id == UAZ_FALLBACK || id == BMP_FALLBACK;
		if (!mounted && id != 1 && !outerGuard)
			return;
		TLP_Chernodomi_GuardRoute route = m_mRoutes.Get(id);
		if (!route)
		{
			route = new TLP_Chernodomi_GuardRoute();
			route.Bearing = Math.RandomFloat(0, Math.PI2);
			m_mRoutes.Set(id, route);
		}
		if (m_iAge < route.NextCheck)
			return;
		route.NextCheck = m_iAge + 4;
		AIAgent leader = team.m_Group.GetLeaderAgent();
		if (!leader || !leader.GetControlledEntity())
			return;
		IEntity unit = leader.GetControlledEntity();
		vector position = unit.GetOrigin();
		float radius = 8;
		if (mounted)
		{
			IEntity vehicle = team.m_Crew.m_Vehicle;
			if (!vehicle || team.m_Crew.m_bImmobile || TLP_DominationWave.PlayerAboard(vehicle))
			{
				team.ClearOrders();
				route.Moving = false;
				return;
			}
			position = vehicle.GetOrigin();
			radius = 18;
		}
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(unit.FindComponent(SCR_AICombatComponent));
		if (combat && combat.GetCurrentTarget())
			return;
		if (route.Moving)
		{
			bool arrived = vector.DistanceXZ(position, route.Destination) <= radius + 3;
			if (!arrived && team.m_Group.GetCurrentWaypoint() && m_iAge < route.Deadline)
				return;
			team.ClearOrders();
			route.Moving = false;
			if (arrived && id == 5)
			{
				route.NextCheck = m_iAge + Math.RandomInt(45, 91);
				return;
			}
			if (arrived && outerGuard)
			{
				team.Order(m_Planner, DEFEND, position, 22);
				route.NextCheck = m_iAge + Math.RandomInt(25, 46);
				return;
			}
		}

		BaseWorld world = GetGame().GetWorld();
		for (int attempt; attempt < 12; attempt++)
		{
			float bearing = route.Bearing + Math.RandomFloat(0.8, 1.7) + attempt * 0.52;
			vector anchor = m_aTroops[0].Site;
			float distance = Math.RandomFloat(25, 55);
			float clearance = 1;
			if (outerGuard)
				distance = Math.RandomFloat(75, 135);
			if (mounted)
			{
				anchor = m_vCentre;
				distance = Math.RandomFloat(75, RADIUS - 25);
				clearance = 6;
			}
			vector seed = anchor + Vector(Math.Sin(bearing), 0, Math.Cos(bearing)) * distance;
			seed[1] = world.GetSurfaceY(seed[0], seed[2]);
			vector site;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(site, seed, 15, clearance, 5))
				continue;
			if (vector.DistanceXZ(site, m_vCentre) > RADIUS - 10 || vector.DistanceXZ(site, m_Planner.m_vCore) <= 1230)
				continue;
			if (site[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, site) || vector.DistanceXZ(site, position) < radius * 3)
				continue;
			if (mounted && !m_Planner.Level(site))
				continue;
			team.ClearOrders();
			if (team.Order(m_Planner, MOVE, site, radius))
			{
				route.Bearing = bearing;
				route.Destination = site;
				route.Deadline = m_iAge + 150;
				route.Moving = true;
			}
			return;
		}
		route.NextCheck = m_iAge + 12;
	}

	//------------------------------------------------------------------------------------------------
	void UpdateDefenders()
	{
		if (!m_bActive)
			return;
		UpdateCrews();
		m_iAge++;
		foreach (int id, TLP_DominationGroup group : m_mGroups)
		{
			if (id != 0 && id != PATROL)
				MoveTeam(id, group);
		}
		if (m_aCircuit.IsEmpty())
			return;
		TLP_DominationGroup team = m_mGroups.Get(PATROL);
		if (!team || !team.m_Group)
			return;
		AIAgent leader = team.m_Group.GetLeaderAgent();
		if (!leader || !leader.GetControlledEntity())
			return;
		if (team.m_Group.GetCurrentWaypoint() && vector.DistanceXZ(leader.GetControlledEntity().GetOrigin(), m_aCircuit[m_iLeg]) > 12)
			return;
		team.ClearOrders();
		m_iLeg = (m_iLeg + 1) % m_aCircuit.Count();
		team.Order(m_Planner, MOVE, m_aCircuit[m_iLeg], 10);
	}


	//------------------------------------------------------------------------------------------------
	override protected bool Deploy()
	{
		m_mRoutes.Clear();
		if (!House || Invalid || Killed || m_aTroops[0].Lost || !super.Deploy())
			return false;

		SCR_ChimeraCharacter officer = SCR_ChimeraCharacter.Cast(m_aTroops[0].Entity);
		if (!officer || !officer.GetCharacterController())
			return false;
		officer.GetCharacterController().SetDisableMovementControls(true);
		PrintFormat("HVT TEST | Active officer at %1 troops=%2 vehicles=%3 legs=%4", officer.GetOrigin(), Survivors(), Survivors(true), m_aCircuit.Count());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void CheckTarget()
	{
		if (Killed || Invalid)
			return;
		if (m_bActive)
		{
			SCR_ChimeraCharacter officer = SCR_ChimeraCharacter.Cast(m_aTroops[0].Entity);
			if (!officer || !officer.GetCharacterController() || EntityUtils.IsPlayer(officer))
				Invalid = true;
			else if (officer.GetCharacterController().IsDead())
			{
				Killed = CanComplete();
				m_bCompleted = Killed;
				Invalid = !Killed;
				return;
			}
		}
		if (!House || m_bFailed)
			Invalid = true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsStopped()
	{
		return m_bStopped;
	}

	//------------------------------------------------------------------------------------------------
	bool Covers(vector site)
	{
		return vector.DistanceXZ(m_vCentre, site) < RADIUS * 2;
	}

	//------------------------------------------------------------------------------------------------
	override protected void RecordLosses()
	{
		// Preserve a death even when the proximity check unloads the force on this frame.
		CheckTarget();
		super.RecordLosses();
	}
}

//! Server-owned, independent of the main AO roster, mortar reports and reinforcement budget.
class TLP_Chernodomi_SideObjectives
{
	protected static const string MARKER = "TLP_Chernodomi_HVT";
	protected TLP_DominationArea m_Owner;
	protected GC_LobbyManager m_Manager;
	protected IEntity m_Core;
	protected ref TLP_Chernodomi_HVT m_Target;
	protected ref array<ref TLP_Chernodomi_HVT> m_aRemainingForces = {};
	protected vector m_vMain;
	protected vector m_vSite;
	protected vector m_vPrevious;
	protected bool m_bMainReady;
	protected bool m_bFinished;
	ref map<string, int> Reasons = new map<string, int>();
	bool Reject(string reason)
	{
		Reasons.Set(reason, Reasons.Get(reason) + 1);
		return false;
	}
	void Report(string stage)
	{
		string summary;
		foreach (string reason, int total : Reasons)
			summary += " " + reason + "=" + total.ToString();
		PrintFormat("HVT TEST | Rejected %1%2", stage, summary);
	}
	protected int m_iDelay;
	protected ref TLP_Chernodomi_Rewards m_Rewards;
	protected ref array<IEntity> m_aHouses = {};
	protected ref array<IEntity> m_aPreferred = {};
	protected int m_iDifficulty;
	protected GC_MapShapeComponent m_Ring;
	protected ref array<vector> m_aCentres = {};
	protected ref array<int> m_aUsed = {};
	protected ref array<int> m_aAttempted = {};

	//------------------------------------------------------------------------------------------------
	void TLP_Chernodomi_SideObjectives(TLP_DominationArea owner, GC_LobbyManager manager, IEntity core, int difficulty)
	{
		m_iDifficulty = difficulty;
		BaseWorld world = GetGame().GetWorld();
		IEntity ring = world.FindEntityByName("TLP_Chernodomi_HVTRing");
		if (ring)
			m_Ring = GC_MapShapeComponent.Cast(ring.FindComponent(GC_MapShapeComponent));
		for (int i = 1; i <= 256; i++)
		{
			IEntity point = world.FindEntityByName("HVTSpawn" + i.ToString());
			if (point)
				m_aCentres.Insert(point.GetOrigin());
		}
		m_Owner = owner;
		m_Rewards = new TLP_Chernodomi_Rewards(owner);
		m_Manager = manager;
		m_Core = core;
		GetGame().GetCallqueue().CallLater(Tick, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	void MainReady(vector centre)
	{
		m_aAttempted.Clear();
		m_vMain = centre;
		m_bMainReady = true;
	}

	//------------------------------------------------------------------------------------------------
	bool AllowsMain(vector centre)
	{
		return !m_Target || vector.DistanceXZ(centre, m_vSite) >= TLP_Chernodomi_SideForce.MAIN_SEPARATION;
	}

	//------------------------------------------------------------------------------------------------
	void MainSecured(bool finalObjective)
	{
		m_bMainReady = false;
		if (!finalObjective)
			return;
		m_bFinished = true;
		if (m_Target)
		{
			m_Target.CheckTarget();
			EndTarget();
		}
		if (!m_Rewards.HasWork() && m_aRemainingForces.IsEmpty())
			GetGame().GetCallqueue().Remove(Tick);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		if (!m_Manager || !m_Owner || !m_Core || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
		{
			if (m_Target)
				m_Target.Stop();
			foreach (TLP_Chernodomi_HVT remaining : m_aRemainingForces)
				remaining.Stop();
			m_aRemainingForces.Clear();
			HideMarker();
			GetGame().GetCallqueue().Remove(Tick);
			return;
		}
		if (m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		m_Rewards.Tick();
		for (int i = m_aRemainingForces.Count() - 1; i >= 0; i--)
		{
			TLP_Chernodomi_HVT force = m_aRemainingForces[i];
			if (force.IsStopped())
			{
				m_aRemainingForces.Remove(i);
				continue;
			}
			force.UpdateDefenders();
		}
		if (m_bFinished)
		{
			if (!m_Rewards.HasWork() && m_aRemainingForces.IsEmpty())
				GetGame().GetCallqueue().Remove(Tick);
			return;
		}

		if (m_Target)
		{
			m_Target.CheckTarget();
			if (m_Target.Killed || m_Target.Invalid)
				EndTarget();
			else
			{
				m_Target.UpdateDefenders();
			}
			return;
		}

		if (m_iDelay > 0)
			m_iDelay--;
		if (!m_iDelay && m_bMainReady)
			Search();
	}

	//------------------------------------------------------------------------------------------------
	protected void EndTarget()
	{
		bool success = m_Target.Killed;
		HideMarker();
		if (success)
			m_aRemainingForces.Insert(m_Target);
		else
			m_Target.Stop();
		m_Target = null;
		m_vPrevious = m_vSite;
		if (success)
		{
			m_iDelay = 1200;
			m_Rewards.Award(false);
		}
		else if (!m_bFinished)
		{
			m_iDelay = 1;
			m_Owner.NotifyAll("HVT location lost. Intelligence is searching for a new target.");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsTent(string path)
	{
		return path.Contains("/tent") || path.Contains("_tent") || path.Contains("/tents/");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!entity.GetPrefabData())
			return true;
		string path = entity.GetPrefabData().GetPrefabName();
		path.ToLower();
		if (path.Contains("greenhouse") || path.Contains("ruin") || path.Contains("wreck") || path.Contains("_dst") || path.Contains("/parts/") || path.Contains("preview"))
			return true;
		if (path.Contains("canopy") || path.Contains("gas station cover") || path.Contains("camonet") || path.Contains("/awnings/"))
			return true;
		bool tent = IsTent(path);
		bool military = path.Contains("/military/") || path.Contains("barrack") || path.Contains("mil_") || path.Contains("commandpost") || path.Contains("headquarter");
		if (!tent && !Building.Cast(entity) && !military && !path.Contains("hangar") && !path.Contains("warehouse") && !path.Contains("office"))
			return true;
		vector low, high;
		entity.GetBounds(low, high);
		vector size = high - low;
		if (size[0] < 2.5 || size[2] < 2.5 || size[1] < 2)
			return true;
		if (tent || military)
			m_aPreferred.Insert(entity);
		else
			m_aHouses.Insert(entity);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool PartOf(IEntity hit, IEntity shelter)
	{
		while (hit)
		{
			if (hit == shelter)
				return true;
			hit = hit.GetParent();
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Prefer a direct, crouch-height passage to open ground. Test beyond the local bounds.
	protected bool HasEntrance(IEntity shelter, vector site, vector origin, vector low, vector high)
	{
		BaseWorld world = GetGame().GetWorld();
		TraceBox passage = new TraceBox();
		passage.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		passage.LayerMask = EPhysicsLayerDefs.Projectile;
		passage.Mins = "-0.28 0.32 -0.28";
		passage.Maxs = "0.28 1.55 0.28";
		passage.Start = site;
		// Reject open roofs on posts. Check for shelter walls at torso height.
		TraceParam wall = new TraceParam();
		wall.Flags = TraceFlags.ENTS;
		wall.LayerMask = passage.LayerMask;
		wall.Start = site + vector.Up * 1.25;
		int covered;
		for (int sampleIndex; sampleIndex < 12; sampleIndex++)
		{
			float angle = Math.PI2 * sampleIndex / 12;
			wall.End = wall.Start + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * 24;
			if (world.TraceMove(wall, null) < 1 && PartOf(wall.TraceEnt, shelter))
				covered++;
			if (covered >= 4)
				break;
		}
		if (covered < 4)
			return Reject("walls");
		for (int i; i < 24; i++)
		{
			int axis = i % 2;
			axis = axis * 2;
			int across = 2 - axis;
			vector edge = origin;
			edge[axis] = low[axis] - 0.85;
			if (i % 4 >= 2)
				edge[axis] = high[axis] + 0.85;
			int sample = i / 4;
			if (sample > 0)
				edge[across] = low[across] + (high[across] - low[across]) * (sample - 0.5) / 5;
			vector outside = shelter.CoordToParent(edge);
			float ground = world.GetSurfaceY(outside[0], outside[2]);
			if (Math.AbsFloat(ground - site[1]) > 1.1 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, outside))
				continue;
			outside[1] = Math.Max(site[1], ground + 0.05);
			passage.End = outside;
			if (world.TraceMove(passage, null) >= 1)
				return true;
		}
		return Reject("entrance");
	}

	//------------------------------------------------------------------------------------------------
	protected void HideMarker()
	{
		if (m_Ring)
			m_Ring.SetEnabled(false);
		if (m_Manager)
			m_Manager.RemoveBriefingMarker(MARKER);
	}

	//------------------------------------------------------------------------------------------------
	protected bool DrawRing(vector centre)
	{
		array<vector> points = {};
		for (int i; i < 96; i++)
		{
			float angle = Math.PI2 * i / 96;
			points.Insert(centre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * TLP_Chernodomi_HVT.RADIUS);
		}
		return m_Ring && m_Ring.SetPolygon(points) && m_Ring.SetStyle(0xFFFF0000, 5, false, false, 0) && m_Ring.SetEnabled(true);
	}

	//------------------------------------------------------------------------------------------------
	protected bool StillOccupied(vector centre)
	{
		foreach (TLP_Chernodomi_HVT remaining : m_aRemainingForces)
		{
			if (remaining.Covers(centre))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Search()
	{
		m_iDelay = 1;
		if (!m_Ring || m_aCentres.IsEmpty())
			return;
		array<int> eligible = {};
		for (int i; i < m_aCentres.Count(); i++)
		{
			vector candidate = m_aCentres[i];
			if (StillOccupied(candidate))
				continue;
			if (vector.DistanceXZ(candidate, m_vMain) < TLP_Chernodomi_SideForce.MAIN_SEPARATION || vector.DistanceXZ(candidate, m_Core.GetOrigin()) <= 1150)
				continue;
			eligible.Insert(i);
		}
		if (eligible.IsEmpty())
		{
			m_iDelay = 30;
			return;
		}
		// Exhaust every eligible centre before retrying, preferring unused sites within a pass.
		array<int> remaining = {};
		foreach (int id : eligible)
		{
			if (!m_aAttempted.Contains(id))
				remaining.Insert(id);
		}
		if (remaining.IsEmpty())
		{
			m_aAttempted.Clear();
			remaining = eligible;
		}
		// Count before filtering by preference. A successful target sets its own cooldown on completion.
		if (remaining.Count() == 1)
			m_iDelay = 30;
		array<int> fresh = {};
		foreach (int candidateId : remaining)
		{
			if (!m_aUsed.Contains(candidateId))
				fresh.Insert(candidateId);
		}
		if (!fresh.IsEmpty())
			remaining = fresh;
		else if (m_aAttempted.IsEmpty())
			m_aUsed.Clear();
		int index = remaining.GetRandomElement();
		if (remaining.Count() > 1 && m_aCentres[index] == m_vPrevious)
		{
			remaining.RemoveItem(index);
			index = remaining.GetRandomElement();
		}
		m_aAttempted.Insert(index);
		vector centre = m_aCentres[index];
		Reasons.Clear();
		PrintFormat("HVT TEST | Search %1 passIndex=%2 eligible=%3", centre, m_aAttempted.Count(), eligible.Count());
		m_aHouses.Clear();
		m_aPreferred.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(centre, TLP_Chernodomi_HVT.RADIUS, Collect, null, EQueryEntitiesFlags.STATIC);
		PrintFormat("HVT TEST | Candidates preferred=%1 other=%2", m_aPreferred.Count(), m_aHouses.Count());
		vector site;
		IEntity house;
		// Sample without replacement. Give preferred shelters three chances in four.
		for (int attempt; attempt < 10; attempt++)
		{
			array<IEntity> pool = m_aHouses;
			if (!m_aPreferred.IsEmpty() && (m_aHouses.IsEmpty() || Math.RandomInt(0, 4) < 3))
				pool = m_aPreferred;
			if (pool.IsEmpty())
				break;
			int pick = Math.RandomInt(0, pool.Count());
			IEntity building = pool[pick];
			pool.Remove(pick);
			if (!Interior(building, site))
				continue;
			if (vector.DistanceXZ(site, centre) > TLP_Chernodomi_HVT.RADIUS)
			{
				Reject("radius");
				continue;
			}
			if (vector.DistanceXZ(site, m_vMain) < TLP_Chernodomi_SideForce.MAIN_SEPARATION || vector.DistanceXZ(site, m_Core.GetOrigin()) <= 1150)
			{
				Reject("separation");
				continue;
			}
			house = building;
			break;
		}
		m_aHouses.Clear();
		m_aPreferred.Clear();
		if (!house)
		{
			Report("no eligible interior");
			return;
		}

		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			IEntity player = players.GetPlayerControlledEntity(id);
			if (player && vector.DistanceXZ(player.GetOrigin(), site) < 180)
			{
				Report("player nearby");
				return;
			}
		}

		TLP_Chernodomi_HVT target = new TLP_Chernodomi_HVT();
		target.House = house;
		PrintFormat("HVT TEST | Valid structure %1", house.GetPrefabData().GetPrefabName());
		if (!target.AddSoldier(TLP_Chernodomi_HVT.OFFICER, site, Math.RandomFloat(0, 360), 0)
			|| !target.Plan(centre, m_Core.GetOrigin(), m_vMain, m_iDifficulty) || !target.Start(m_Manager, centre, m_vMain))
			return;
		GC_BriefingMarker marker = new GC_BriefingMarker();
		marker.Set(MARKER, "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset",
			"{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset", "objective-marker",
			centre, 0, false, 38, 0, "Kill the HVT", null, SCR_EGameModeState.GAME, false, true, 0xFFFF0000);
		if (!DrawRing(centre) || !m_Manager.UpsertBriefingMarker(marker))
		{
			Report("ring or marker");
			HideMarker();
			target.Stop();
			return;
		}
		m_Target = target;
		PrintFormat("HVT TEST | Marker at %1 officer=%2", centre, site);
		m_vSite = centre;
		m_aAttempted.Clear();
		if (!m_aUsed.Contains(index))
			m_aUsed.Insert(index);
		m_Owner.NotifyAll("Side objective: Eliminate the Russian officer in the red circle to earn an armed Humvee.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Interior(IEntity house, out vector site)
	{
		if (!house)
			return false;
		BaseWorld world = GetGame().GetWorld();
		vector low;
		vector high;
		house.GetBounds(low, high);
		vector size = high - low;
		string path = house.GetPrefabData().GetPrefabName();
		path.ToLower();
		bool tent = IsTent(path);
		if (!tent && (size[0] < 4 || size[2] < 4 || size[1] < 3))
			return Reject("dimensions");

		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		ray.LayerMask = EPhysicsLayerDefs.Projectile;
		TraceBox body = new TraceBox();
		body.Flags = ray.Flags;
		body.LayerMask = ray.LayerMask;
		body.Mins = "-0.4 0 -0.4";
		body.Maxs = "0.4 1.9 0.4";
		for (int i; i < 16; i++)
		{
			vector localPoint = (low + high) * 0.5;
			localPoint[0] = localPoint[0] + size[0] * Math.RandomFloat(-0.27, 0.27);
			localPoint[2] = localPoint[2] + size[2] * Math.RandomFloat(-0.27, 0.27);
			vector point = house.CoordToParent(localPoint);
			point[1] = world.GetSurfaceY(point[0], point[2]);
			if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, point))
			{
				Reject("water");
				continue;
			}
			ray.Start = point + vector.Up * 1.6;
			ray.End = point - vector.Up * 0.25;
			float hit = world.TraceMove(ray, null);
			if (hit >= 1 || ray.TraceNorm[1] < 0.98)
			{
				if (hit >= 1)
					Reject("floorMissing");
				else
					Reject("floorSlope");
				continue;
			}
			vector floorPoint = vector.Lerp(ray.Start, ray.End, hit);
			bool terrain = tent && !ray.TraceEnt && Math.AbsFloat(floorPoint[1] - point[1]) < 0.15;
			if (!terrain && !PartOf(ray.TraceEnt, house))
			{
				Reject("floorOwner");
				continue;
			}
			site = floorPoint + vector.Up * 0.05;
			body.Start = site;
			body.End = site + vector.Up * 0.05;
			if (world.TraceMove(body, null) < 1)
			{
				Reject("clearance");
				continue;
			}
			ray.Start = site + vector.Up * 1.95;
			ray.End = ray.Start + vector.Up * Math.Clamp(size[1], 3, 18);
			if (world.TraceMove(ray, null) >= 1 || !PartOf(ray.TraceEnt, house))
			{
				Reject("roof");
				continue;
			}
			if (HasEntrance(house, site, localPoint, low, high))
				return true;
		}
		return false;
	}
}
