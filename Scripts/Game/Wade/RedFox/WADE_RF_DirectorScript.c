//! Red Fox director. Runs once at Match start and then ticks on the server:
//! - Tracks the four objectives. An objective is entered when a living player is inside it and cleared
//!   when players hold it with few enemies left for a while.
//! - When the third objective is cleared, the officer and his escort appear at the remaining one,
//!   out of sight of the platoon, carrying the intel folder.
//! - Launches the QRF waves, which drive to the objective the platoon entered most recently, dismount
//!   short of it and hunt. Each time the platoon enters another objective, every QRF unit re-tasks there.
//! - Runs the vehicle patrols.
//! Other events read its progress through WADE_RF_StateCondition.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox director")]
class WADE_RF_DirectorScript : GC_MissionScript
{
	[Attribute("US", UIWidgets.EditBox, "Player faction key.")]
	string m_sPlayerFaction;

	[Attribute("USSR", UIWidgets.EditBox, "Enemy faction key.")]
	string m_sEnemyFaction;

	[Attribute("", UIWidgets.Object, "Objectives. Most are decoys: the officer turns up at the next site once enough have been searched.")]
	ref array<ref WADE_RF_Objective> m_aObjectives;

	[Attribute("4", UIWidgets.EditBox, "Fewest sites searched before the officer is found, his own site included.", params: "1 20")]
	int m_iMinSearches;

	[Attribute("5", UIWidgets.EditBox, "Most sites searched before the officer is found, his own site included.", params: "1 20")]
	int m_iMaxSearches;

	[Attribute("3", UIWidgets.EditBox, "The officer's site is picked at random from this many unsearched sites nearest the platoon.", params: "1 20")]
	int m_iOfficerChoices;

	[Attribute("2", UIWidgets.EditBox, "An objective can be cleared while no more than this many enemies are alive inside it.", params: "0 20")]
	int m_iClearThreshold;

	[Attribute("30", UIWidgets.EditBox, "Seconds players must hold an objective with few enemies left to clear it.", params: "0 600")]
	float m_fClearSeconds;

	[Attribute("RF_Marker_Base", UIWidgets.EditBox, "Named entity at the patrol base.")]
	string m_sBase;

	[Attribute("120", UIWidgets.EditBox, "Intel within this distance of the patrol base counts as returned, in metres.", params: "10 1000")]
	float m_fBaseRadius;

	[Attribute("", UIWidgets.ResourceNamePicker, "Officer group prefab (the officer alone).", "et")]
	ResourceName m_sOfficerGroup;

	[Attribute("", UIWidgets.ResourceNamePicker, "Escort group prefab that appears with the officer.", "et")]
	ResourceName m_sEscortGroup;

	[Attribute("150", UIWidgets.EditBox, "The officer only appears at a spot with no player this close, in metres.", params: "0 1000")]
	float m_fOfficerSafeDistance;

	[Attribute("120", UIWidgets.EditBox, "After this many seconds the officer appears at the spot farthest from the players even if all are watched.", params: "0 1800")]
	float m_fOfficerMaxWait;

	[Attribute("", UIWidgets.ResourceNamePicker, "Intel folder prefab carried by the officer.", "et")]
	ResourceName m_sIntelPrefab;

	[Attribute("RF_Intel", UIWidgets.EditBox, "Entity name given to the intel folder.")]
	string m_sIntelName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Empty enemy group prefab used for vehicle crews and squads.", "et")]
	ResourceName m_sEmptyGroup;

	[Attribute("{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et", UIWidgets.ResourceNamePicker, "Defend waypoint for the officer and escort.", "et")]
	ResourceName m_sDefendWaypoint;

	[Attribute("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et", UIWidgets.ResourceNamePicker, "Move waypoint for vehicles.", "et")]
	ResourceName m_sMoveWaypoint;

	[Attribute("{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et", UIWidgets.ResourceNamePicker, "Search and Destroy waypoint for dismounted squads.", "et")]
	ResourceName m_sSearchWaypoint;

	[Attribute("", UIWidgets.Object, "Roads the QRF can come in on. Each wave picks one at random.")]
	ref array<ref WADE_RF_Approach> m_aApproaches;

	[Attribute("", UIWidgets.Object, "QRF waves.")]
	ref array<ref WADE_RF_QrfWave> m_aWaves;

	[Attribute("", UIWidgets.Object, "Vehicle patrols that start with the match.")]
	ref array<ref WADE_RF_Patrol> m_aPatrols;

	[Attribute("350", UIWidgets.EditBox, "QRF vehicles stop and dismount this far from their objective, in metres.", params: "50 2000")]
	float m_fDismountDistance;

	[Attribute("400", UIWidgets.EditBox, "Dismounted squads go after players this close, instead of searching the objective, in metres.", params: "50 2000")]
	float m_fHuntReach;

	[Attribute("150", UIWidgets.EditBox, "Armed QRF vehicles stop this far short of their target and shoot from there, in metres.", params: "0 1000")]
	float m_fStandoff;

	[Attribute("0", UIWidgets.CheckBox, "Authoring test only: run before Match, clear all but one objective at once and launch every QRF wave against OBJ A. Never leave on.")]
	bool m_bDebug;

	[Attribute("", UIWidgets.EditBox, "Fixed tasks mode: the officer waits at this objective key (* for a random site each playthrough), and the intel is the named entity already in the world. Empty keeps the random officer hunt.")]
	string m_sFixedOfficerObjective;

	[Attribute("", UIWidgets.Object, "Fixed tasks. Each one finished sets done_<key> and done_count_<n>.")]
	ref array<ref WADE_RF_Task> m_aTasks;

	[Attribute("3", UIWidgets.EditBox, "Tasks needed before the platoon may extract.", params: "1 20")]
	int m_iTasksToExtract;

	protected int m_iTasksDone;

	[Attribute("", UIWidgets.Object, "Fixed tasks mode: RED FOX tours the sites in this vehicle, starting at the fixed officer objective. The first passenger is the officer.")]
	ref WADE_RF_VehicleTemplate m_TourVehicle;

	[Attribute("240", UIWidgets.EditBox, "Shortest stay at a site on the tour, in seconds.", params: "30 3600")]
	float m_fVisitMin;

	[Attribute("420", UIWidgets.EditBox, "Longest stay at a site on the tour, in seconds.", params: "30 3600")]
	float m_fVisitMax;

	[Attribute("", UIWidgets.EditBox, "Named map shape (GC_MapShapeComponent) drawn as a circle around RED FOX's rough position.")]
	string m_sTrackerShape;

	[Attribute("300", UIWidgets.EditBox, "Tracker circle radius, in metres.", params: "50 2000")]
	float m_fTrackerRadius;

	[Attribute("300", UIWidgets.EditBox, "Seconds between tracker circle updates.", params: "10 3600")]
	float m_fTrackerInterval;

	[Attribute("", UIWidgets.Auto, "Where RED FOX parks at each site, on a road: \"KEY x z\". Sites without one use the site center.")]
	ref array<string> m_aTourStops;

	[Attribute("", UIWidgets.Auto, "Road routes between tour stops: \"FROM TO x z;x z;...\". Without one he drives straight to the stop.")]
	ref array<string> m_aTourRoutes;

	[Attribute("", UIWidgets.Object, "Fixed tasks mode: the one QRF platoon. It comes in after the first finished task and then follows the players from task to task.")]
	ref array<ref WADE_RF_VehicleTemplate> m_aPlatoon;

	[Attribute("", UIWidgets.Auto, "Road routes for the platoon: \"FROM TO x z;x z;...\". FROM is an approach name or an objective key, TO an objective key.")]
	ref array<string> m_aPlatoonRoutes;

	[Attribute("60", UIWidgets.EditBox, "Shortest delay before the platoon sets out after the first finished task, in seconds.", params: "0 3600")]
	float m_fPlatoonDelayMin;

	[Attribute("150", UIWidgets.EditBox, "Longest delay before the platoon sets out, in seconds.", params: "0 3600")]
	float m_fPlatoonDelayMax;

	[Attribute("100", UIWidgets.EditBox, "The platoon dismounts this far short of the objective, in metres.", params: "30 1000")]
	float m_fPlatoonDismount;

	[Attribute("60", UIWidgets.EditBox, "The armored vehicles close to this distance from the objective to support the assault, in metres.", params: "0 500")]
	float m_fPlatoonSupport;

	[Attribute("300", UIWidgets.EditBox, "Seconds the platoon sweeps an objective before settling in to hold it.", params: "30 3600")]
	float m_fPlatoonSweep;

	[Attribute("180", UIWidgets.EditBox, "Seconds the platoon gets to walk back to its vehicles before stragglers are put aboard.", params: "30 3600")]
	float m_fPlatoonBoardTime;

	[Attribute("", UIWidgets.EditBox, "Named entity; other copies of its prefab within the declutter radius are removed when the director starts.")]
	string m_sDeclutterCenter;

	[Attribute("25", UIWidgets.EditBox, "Declutter radius, in metres.", params: "1 200")]
	float m_fDeclutterRadius;

	[Attribute("_RTO", UIWidgets.EditBox, "Only player characters whose prefab name contains this keep their radios. Empty leaves radios alone.")]
	string m_sRadioRole;

	protected ref array<ref WADE_RF_Unit> m_aPlatoonUnits = {};
	protected int m_iPlatoonState = -1;	// -1 not out, 0 driving, 1 sweeping, 2 holding, 3 boarding
	protected float m_fPlatoonStateSince;
	protected float m_fPlatoonLaunchAt = -1;
	protected vector m_vPlatoonTarget;
	protected bool m_bPlatoonNewTarget;
	protected vector m_vPlatoonNextTarget;
	protected string m_sPlatoonFrom;
	protected string m_sPlatoonTo;
	protected string m_sPlatoonNextTo;
	protected bool m_bPlatoonResume;
	protected ref array<vector> m_aPlatoonPath = {};
	protected ref array<int> m_aVisitsAfterDone = {};
	protected ref array<IEntity> m_aRadioChecked = {};
	protected ref map<IEntity, float> m_mRadioSeen = new map<IEntity, float>();
	protected ref array<vector> m_aTourPath;
	protected int m_iTourPathIndex;
	protected ref WADE_RF_Unit m_Tour;
	protected float m_fTrafficHoldUntil = -1;
	protected int m_iTourState;	// 0 driving, 1 visiting, 2 boarding, 3 on foot
	protected int m_iTourSite = -1;
	protected float m_fTourStateSince;
	protected float m_fTourStayUntil;
	protected float m_fNextTracker;
	protected GC_MapShapeComponent m_Tracker;

	protected GC_LobbyManager m_Manager;
	protected int m_iEntries;
	protected int m_iCleared;
	protected int m_iSearchesNeeded;
	protected int m_iTarget = -1;
	protected int m_iOfficerObjective = -1;
	protected float m_fOfficerPendingSince = -1;
	protected bool m_bOfficerPlaced;
	protected bool m_bOfficerFound;
	protected bool m_bIntelOnBody;
	protected SCR_AIGroup m_OfficerGroup;
	protected IEntity m_Officer;
	protected IEntity m_Intel;
	protected vector m_vOfficerPos;
	protected vector m_vIntelPos;
	protected vector m_vBase;
	protected ref array<ref WADE_RF_Unit> m_aQrf = {};
	protected ref array<ref WADE_RF_Unit> m_aPatrolUnits = {};
	protected ref set<string> m_States = new set<string>();
	protected int m_iQueryCount;

	protected static ref WADE_RF_DirectorScript s_Instance;

	//------------------------------------------------------------------------------------------------
	//! True when the running director has reached the named state, such as cleared_A or intel_home.
	static bool HasState(string state)
	{
		if (!s_Instance || !s_Instance.m_Manager || s_Instance.m_Manager != GC_LobbyManager.GetManager())
			return false;
		return s_Instance.m_States.Contains(state);
	}

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aObjectives && m_aObjectives.Count() >= 2 && !m_sEmptyGroup.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;
		if (s_Instance == this && m_Manager == manager)
			return true;
		if (s_Instance)
			s_Instance.Stop();

		BaseWorld world = GetGame().GetWorld();
		foreach (WADE_RF_Objective objective : m_aObjectives)
		{
			IEntity center = world.FindEntityByName(objective.m_sCenter);
			if (!center)
			{
				PrintFormat("WADE_RF | Objective %1 has no center entity %2", objective.m_sKey, objective.m_sCenter, level: LogLevel.ERROR);
				return false;
			}
			objective.m_vCenter = Ground(center.GetOrigin());
			objective.m_bEntered = false;
			objective.m_bPresent = false;
			objective.m_bCleared = false;
			objective.m_fClearSince = -1;
		}
		IEntity base = world.FindEntityByName(m_sBase);
		if (base)
			m_vBase = base.GetOrigin();
		else
			PrintFormat("WADE_RF | No patrol base entity %1", m_sBase, level: LogLevel.ERROR);

		if (m_aWaves)
		{
			foreach (WADE_RF_QrfWave wave : m_aWaves)
			{
				wave.m_bLaunched = false;
				wave.m_fLaunchAt = -1;
			}
		}

		m_Manager = manager;
		s_Instance = this;
		m_States.Clear();
		m_aQrf.Clear();
		m_aPatrolUnits.Clear();
		m_iEntries = 0;
		m_iCleared = 0;
		int low = Math.Min(m_iMinSearches, m_iMaxSearches);
		int high = Math.Max(m_iMinSearches, m_iMaxSearches);
		m_iSearchesNeeded = Math.Min(Math.RandomIntInclusive(low, high), m_aObjectives.Count());
		m_iTarget = -1;
		m_iOfficerObjective = -1;
		m_bOfficerPlaced = false;
		m_bOfficerFound = false;
		m_bIntelOnBody = false;

		m_iTasksDone = 0;
		if (!m_sFixedOfficerObjective.IsEmpty())
		{
			foreach (int index, WADE_RF_Objective objective : m_aObjectives)
			{
				if (objective.m_sKey == m_sFixedOfficerObjective)
					m_iOfficerObjective = index;
			}
			// "*" puts him at a different random site every playthrough.
			if (m_sFixedOfficerObjective == "*")
				m_iOfficerObjective = Math.RandomInt(0, m_aObjectives.Count());
			m_fOfficerPendingSince = Now();
			m_Intel = world.FindEntityByName(m_sIntelName);
			if (m_Intel)
				m_vIntelPos = m_Intel.GetOrigin();
			else if (HasTaskType(2))
				PrintFormat("WADE_RF | No intel entity %1", m_sIntelName, level: LogLevel.ERROR);
		}
		if (m_aTasks)
		{
			foreach (WADE_RF_Task task : m_aTasks)
			{
				task.m_bDone = false;
				task.m_Target = null;
				if (task.m_iType == 0)
				{
					task.m_Target = world.FindEntityByName(task.m_sEntity);
					if (!task.m_Target)
						PrintFormat("WADE_RF | Task %1 has no target %2", task.m_sKey, task.m_sEntity, level: LogLevel.ERROR);
				}
			}
		}

		m_Tour = null;
		m_aPlatoonUnits = {};
		m_iPlatoonState = -1;
		m_fPlatoonLaunchAt = -1;
		m_bPlatoonNewTarget = false;
		m_aRadioChecked = {};
		m_mRadioSeen = new map<IEntity, float>();
		m_aVisitsAfterDone = {};
		foreach (WADE_RF_Objective o : m_aObjectives)
			m_aVisitsAfterDone.Insert(0);
		m_fNextTracker = 0;
		m_Tracker = null;
		if (!m_sFixedOfficerObjective.IsEmpty() && m_TourVehicle && m_iOfficerObjective >= 0)
			m_bOfficerPlaced = true;	// the tour spawns him instead
		IEntity trackerEntity = world.FindEntityByName(m_sTrackerShape);
		if (trackerEntity)
			m_Tracker = GC_MapShapeComponent.Cast(trackerEntity.FindComponent(GC_MapShapeComponent));
		else if (!m_sTrackerShape.IsEmpty())
			PrintFormat("WADE_RF | No tracker shape %1", m_sTrackerShape, level: LogLevel.ERROR);

		GetGame().GetCallqueue().CallLater(StartPatrols, 2000, false);
		GetGame().GetCallqueue().CallLater(Tick, 2000, true);
		GetGame().GetCallqueue().CallLater(TourTraffic, 500, true);
		if (!m_sDeclutterCenter.IsEmpty())
			GetGame().GetCallqueue().CallLater(Declutter, 1000, false);
		if (m_bDebug)
			GetGame().GetCallqueue().CallLater(DebugKick, 5000, false);
		PrintFormat("WADE_RF | Director running: %1 objectives, officer after %4 searches, %2 waves, %3 patrols", m_aObjectives.Count(), CountOf(m_aWaves), CountOf(m_aPatrols), m_iSearchesNeeded);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountOf(array<ref WADE_RF_QrfWave> waves)
	{
		if (!waves)
			return 0;
		return waves.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected int CountOf(array<ref WADE_RF_Patrol> patrols)
	{
		if (!patrols)
			return 0;
		return patrols.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().Remove(TourTraffic);
		GetGame().GetCallqueue().Remove(StartPatrols);
		m_Manager = null;
		if (s_Instance == this)
			s_Instance = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetState(string state)
	{
		if (m_States.Contains(state))
			return;
		m_States.Insert(state);
		PrintFormat("WADE_RF | State %1", state);
	}

	//------------------------------------------------------------------------------------------------
	protected float Now()
	{
		return GetGame().GetWorld().GetWorldTime() * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || !PhaseOk(manager))
		{
			Stop();
			return;
		}

		array<IEntity> players = {};
		CollectPlayers(players);
		UpdateObjectives(players);
		UpdateOfficer(players);
		UpdateIntel();
		UpdateTasks(players);
		UpdateTour();
		UpdateTracker();
		UpdateWaves();
		UpdateQrf(players);
		UpdatePlatoon(players);
		UpdateRadios(players);
		UpdatePatrols();
		if (m_bDebug)
			DebugReport();
	}

	//------------------------------------------------------------------------------------------------
	protected float m_fNextReport;
	protected void DebugReport()
	{
		if (Now() < m_fNextReport)
			return;
		m_fNextReport = Now() + 20;
		array<ref WADE_RF_Unit> all = {};
		foreach (WADE_RF_Unit u : m_aQrf) { all.Insert(u); }
		foreach (WADE_RF_Unit u : m_aPatrolUnits) { all.Insert(u); }
		foreach (WADE_RF_Unit u : m_aPlatoonUnits) { all.Insert(u); }
		if (m_iPlatoonState >= 0)
			PrintFormat("WADE_RF | DEBUG platoon state %1 %2 to %3 path %4", m_iPlatoonState, m_sPlatoonFrom, m_sPlatoonTo, m_aPlatoonPath.Count());
		if (m_Tour)
		{
			all.Insert(m_Tour);
			PrintFormat("WADE_RF | DEBUG RED FOX state %1 site %2 officer at %3 alive %4", m_iTourState, m_iTourSite, OfficerPosition(), IsAlive(m_Officer));
		}
		foreach (WADE_RF_Unit unit : all)
		{
			vector pos = GroupPosition(unit.m_Squad);
			if (unit.m_Vehicle)
				pos = unit.m_Vehicle.GetOrigin();
			int men;
			if (unit.m_Squad) men += unit.m_Squad.GetAgentsCount();
			if (unit.m_Crew) men += unit.m_Crew.GetAgentsCount();
			if (unit.m_Gunner) men += unit.m_Gunner.GetAgentsCount();
			int inside, outside;
			if (unit.m_Squad)
			{
				array<AIAgent> agents = {};
				unit.m_Squad.GetAgents(agents);
				foreach (AIAgent agent : agents)
				{
					ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
					if (character && character.IsInVehicle())
						inside++;
					else
						outside++;
				}
			}
			PrintFormat("WADE_RF | DEBUG %1 at %2 alive %3 men %4 halted %5 dismounted %6 squad in %7 out %8", unit.m_sLabel, pos, IsAlive(unit.m_Vehicle), men, unit.m_fHaltedAt >= 0, unit.m_bDismounted, inside, outside);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool PhaseOk(GC_LobbyManager manager)
	{
		SCR_EGameModeState phase = manager.GetLobbyPhase();
		return phase == SCR_EGameModeState.GAME || (m_bDebug && phase == SCR_EGameModeState.PREGAME);
	}

	//------------------------------------------------------------------------------------------------
	//! Authoring test: exercises the officer, QRF and patrols without players.
	protected void DebugKick()
	{
		Print("WADE_RF | DEBUG: clearing objectives and launching all waves", LogLevel.WARNING);
		m_iTarget = 0;
		m_iEntries = 99;
		foreach (WADE_RF_QrfWave wave : m_aWaves)
		{
			wave.m_fLaunchAt = Now() + 3;
		}
		for (int i = 0; i < m_iSearchesNeeded - 1; i++)
		{
			ClearObjective(i);
		}
		int killAfter = 60000;
		if (m_TourVehicle)
			killAfter = 1200000;
		GetGame().GetCallqueue().CallLater(DebugKillOfficer, killAfter, false);
		GetGame().GetCallqueue().CallLater(DebugCountRadars, 20000, false);
		if (m_aTasks && !m_aTasks.IsEmpty())
			GetGame().GetCallqueue().CallLater(DebugWreckTargets, 30000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity m_DeclutterCenter;
	protected ref array<IEntity> m_aDeclutter = {};
	//! Removes other copies of the center entity's prefab around it, such as map radars next to the radar target.
	protected void Declutter()
	{
		m_DeclutterCenter = GetGame().GetWorld().FindEntityByName(m_sDeclutterCenter);
		if (!m_DeclutterCenter || !m_DeclutterCenter.GetPrefabData())
			return;
		m_aDeclutter = {};
		GetGame().GetWorld().QueryEntitiesBySphere(m_DeclutterCenter.GetOrigin(), m_fDeclutterRadius, AddDeclutter, null, EQueryEntitiesFlags.ALL);
		foreach (IEntity entity : m_aDeclutter)
		{
			RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
			if (rpl)
				RplComponent.DeleteRplEntity(entity, false);
			else
				SCR_EntityHelper.DeleteEntityAndChildren(entity);
		}
		PrintFormat("WADE_RF | Removed %1 duplicate(s) around %2", m_aDeclutter.Count(), m_sDeclutterCenter);
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddDeclutter(IEntity entity)
	{
		if (entity == m_DeclutterCenter || entity.GetParent() || !entity.GetPrefabData())
			return true;
		if (entity.GetPrefabData().GetPrefabName() == m_DeclutterCenter.GetPrefabData().GetPrefabName())
			m_aDeclutter.Insert(entity);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected int m_iRadars;
	protected void DebugCountRadars()
	{
		IEntity radar = GetGame().GetWorld().FindEntityByName("RF_J_Radar");
		if (!radar)
			return;
		m_iRadars = 0;
		GetGame().GetWorld().QueryEntitiesBySphere(radar.GetOrigin(), 40, AddRadar, null, EQueryEntitiesFlags.ALL);
		PrintFormat("WADE_RF | DEBUG radars within 40 m of the target: %1", m_iRadars);
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddRadar(IEntity entity)
	{
		EntityPrefabData data = entity.GetPrefabData();
		if (data && data.GetPrefabName().Contains("ApproachRadar_RPL5"))
		{
			m_iRadars++;
			PrintFormat("WADE_RF | DEBUG radar %1 at %2 prefab %3 parent %4 rpl %5", entity.GetName(), entity.GetOrigin(), data.GetPrefabName(), entity.GetParent(), entity.FindComponent(RplComponent) != null);
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void DebugKillOfficer()
	{
		if (!m_Officer)
		{
			Print("WADE_RF | DEBUG: no officer to kill", LogLevel.WARNING);
			return;
		}
		CharacterControllerComponent controller = CharacterControllerComponent.Cast(m_Officer.FindComponent(CharacterControllerComponent));
		if (controller)
			controller.ForceDeath();
		Print("WADE_RF | DEBUG: officer killed", LogLevel.WARNING);
	}

	//================================================================================================
	// Objectives
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void UpdateObjectives(array<IEntity> players)
	{
		float now = Now();
		foreach (int index, WADE_RF_Objective objective : m_aObjectives)
		{
			bool present = AnyNear(players, objective.m_vCenter, objective.m_fRadius) != null;
			if (present && !objective.m_bPresent)
			{
				// Fresh arrival: every QRF unit re-tasks to this objective.
				if (m_iTarget != index)
				{
					m_iTarget = index;
					PrintFormat("WADE_RF | QRF re-tasked to OBJ %1", objective.m_sKey);
				}
				if (!objective.m_bEntered)
				{
					objective.m_bEntered = true;
					m_iEntries++;
					SetState("entered_" + objective.m_sKey);
				}
			}
			objective.m_bPresent = present;

			if (objective.m_bCleared || m_iOfficerObjective >= 0)
				continue;
			if (!present)
			{
				objective.m_fClearSince = -1;
				continue;
			}
			int enemies = CountEnemies(objective.m_vCenter, objective.m_fRadius);
			if (enemies > m_iClearThreshold)
			{
				objective.m_fClearSince = -1;
				continue;
			}
			if (objective.m_fClearSince < 0)
			{
				objective.m_fClearSince = now;
				PrintFormat("WADE_RF | OBJ %1 nearly clear (%2 enemies left)", objective.m_sKey, enemies);
			}
			if (now - objective.m_fClearSince >= m_fClearSeconds)
				ClearObjective(index);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearObjective(int index)
	{
		WADE_RF_Objective objective = m_aObjectives[index];
		objective.m_bCleared = true;
		m_iCleared++;
		SetState("cleared_" + objective.m_sKey);
		SetState("searched_" + objective.m_sKey);
		if (m_iCleared < m_iSearchesNeeded - 1 || !m_sFixedOfficerObjective.IsEmpty())
			return;
		PickOfficerObjective(objective.m_vCenter);
	}

	//------------------------------------------------------------------------------------------------
	//! The officer goes to one of the unsearched sites closest to where the platoon is now, never
	//! one with players already inside it.
	protected void PickOfficerObjective(vector from)
	{
		array<int> order = {};
		array<float> distances = {};
		foreach (int index, WADE_RF_Objective candidate : m_aObjectives)
		{
			if (candidate.m_bCleared || candidate.m_bPresent)
				continue;
			float distance = vector.DistanceXZ(from, candidate.m_vCenter);
			int at = 0;
			while (at < distances.Count() && distances[at] < distance)
				at++;
			order.InsertAt(index, at);
			distances.InsertAt(distance, at);
		}
		if (order.IsEmpty())
		{
			foreach (int index, WADE_RF_Objective candidate : m_aObjectives)
			{
				if (!candidate.m_bCleared)
					order.Insert(index);
			}
		}
		if (order.IsEmpty())
			return;

		int pick = order[Math.RandomInt(0, Math.Min(Math.Max(m_iOfficerChoices, 1), order.Count()))];
		m_iOfficerObjective = pick;
		m_fOfficerPendingSince = Now();
		SetState("officer_" + m_aObjectives[pick].m_sKey);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountEnemies(vector center, float radius)
	{
		m_iQueryCount = 0;
		GetGame().GetWorld().QueryEntitiesBySphere(center, radius, AddEnemy, null, EQueryEntitiesFlags.DYNAMIC);
		return m_iQueryCount;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddEnemy(IEntity entity)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		if (!character || !IsAlive(character))
			return true;
		Faction faction = character.GetFaction();
		if (faction && faction.GetFactionKey() == m_sEnemyFaction)
			m_iQueryCount++;
		return true;
	}

	//================================================================================================
	// Officer and intel
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void UpdateOfficer(array<IEntity> players)
	{
		if (m_iOfficerObjective < 0)
			return;

		if (!m_bOfficerPlaced)
		{
			PlaceOfficer(players);
			return;
		}

		if (!m_bOfficerFound)
		{
			FindOfficer();
			return;
		}

		if (m_Officer && IsAlive(m_Officer))
		{
			m_vOfficerPos = m_Officer.GetOrigin();
			return;
		}

		if (!HasState("officer_dead"))
		{
			SetState("officer_dead");
			if (m_bIntelOnBody)
				SpawnIntel(m_vOfficerPos + Vector(0.6, 0, 0.4), null);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void PlaceOfficer(array<IEntity> players)
	{
		WADE_RF_Objective objective = m_aObjectives[m_iOfficerObjective];
		array<vector> spots = {};
		if (objective.m_aOfficerSpots)
		{
			foreach (string text : objective.m_aOfficerSpots)
			{
				vector spot;
				if (ParsePoint(text, spot))
					spots.Insert(spot);
			}
		}
		if (spots.IsEmpty())
			spots.Insert(objective.m_vCenter);

		// Pick a spot no player can see the officer appear at, at random.
		array<vector> safe = {};
		vector farthest = spots[0];
		float farthestDistance = -1;
		foreach (vector spot : spots)
		{
			float distance = NearestDistance(players, spot);
			if (distance >= m_fOfficerSafeDistance)
				safe.Insert(spot);
			if (distance > farthestDistance)
			{
				farthestDistance = distance;
				farthest = spot;
			}
		}

		vector chosen;
		if (!safe.IsEmpty())
			chosen = safe.GetRandomElement();
		else if (Now() - m_fOfficerPendingSince >= m_fOfficerMaxWait)
			chosen = farthest;
		else
			return;

		chosen = Ground(chosen);
		m_bOfficerPlaced = true;
		m_vOfficerPos = chosen;
		m_OfficerGroup = SpawnGroup(m_sOfficerGroup, chosen);
		SCR_AIGroup escort = SpawnGroup(m_sEscortGroup, Ground(chosen + Vector(4, 0, 4)));
		if (m_OfficerGroup)
			GiveOrder(m_OfficerGroup, m_sDefendWaypoint, chosen);
		if (escort)
			GiveOrder(escort, m_sDefendWaypoint, chosen);
		SetState("officer_spawned");
		PrintFormat("WADE_RF | Officer placed at OBJ %1 %2 (%3 m from the nearest player)", objective.m_sKey, chosen, NearestDistance(players, chosen));
		if (!m_OfficerGroup)
			Print("WADE_RF | Officer group failed to spawn", LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! Group members spawn over the next frames, so look for the officer until he is there.
	protected void FindOfficer()
	{
		if (m_Tour)
		{
			FindTourOfficer();
			return;
		}
		if (!m_OfficerGroup)
			return;
		array<AIAgent> agents = {};
		m_OfficerGroup.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity character = agent.GetControlledEntity();
			if (!character)
				continue;
			m_Officer = character;
			m_bOfficerFound = true;
			m_vOfficerPos = character.GetOrigin();
			character.SetName("RF_Officer");
			if (m_sFixedOfficerObjective.IsEmpty())
			{
				SpawnIntel(character.GetOrigin() + Vector(0, 1, 0), character);
				Print("WADE_RF | Officer is on the ground with the intel");
			}
			else
			{
				Print("WADE_RF | Officer is on the ground");
			}
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the folder in the carrier's inventory, or on the ground when there is no carrier or no room.
	protected void SpawnIntel(vector position, IEntity carrier)
	{
		Resource resource = Resource.Load(m_sIntelPrefab);
		if (!resource || !resource.IsValid())
		{
			Print("WADE_RF | Intel prefab missing", LogLevel.ERROR);
			return;
		}
		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		position[1] = Math.Max(position[1], GetGame().GetWorld().GetSurfaceY(position[0], position[2]) + 0.1);
		parameters.Transform[3] = position;
		IEntity folder = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters);
		if (!folder)
			return;
		folder.SetName(m_sIntelName);
		m_Intel = folder;
		m_vIntelPos = position;
		m_bIntelOnBody = false;
		if (!carrier)
		{
			PrintFormat("WADE_RF | Intel on the ground at %1", position);
			return;
		}
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(carrier.FindComponent(InventoryStorageManagerComponent));
		if (inventory && inventory.TryInsertItem(folder))
		{
			Print("WADE_RF | Intel in the officer's inventory");
			return;
		}
		// No room on him: it drops beside the body when he dies.
		SCR_EntityHelper.DeleteEntityAndChildren(folder);
		m_Intel = null;
		m_bIntelOnBody = true;
		Print("WADE_RF | Officer has no room for the intel; it drops when he dies");
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateIntel()
	{
		bool fixed = !m_sFixedOfficerObjective.IsEmpty();
		if ((!m_bOfficerFound && !fixed) || m_bIntelOnBody || HasState("intel_home"))
			return;
		if (fixed && !HasTaskType(2))
			return;	// no intel task in this mission
		if (!m_Intel)
		{
			// Bodies and dropped items get cleaned up: put the folder back where it was last seen.
			if (HasState("officer_dead") || (fixed && HasState("intel_taken")))
			{
				Print("WADE_RF | Intel was deleted, putting it back where it was last seen");
				SpawnIntel(m_vIntelPos + Vector(0, 0.3, 0), null);
			}
			return;
		}

		IEntity holder = SCR_EntityHelper.GetMainParent(m_Intel, true);
		m_vIntelPos = holder.GetOrigin();
		if (GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(holder) > 0)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(holder);
			if (character && character.GetFaction() && character.GetFaction().GetFactionKey() == m_sPlayerFaction)
				SetState("intel_taken");
		}
		if (HasState("intel_taken") && vector.DistanceXZ(m_vIntelPos, m_vBase) <= m_fBaseRadius)
			SetState("intel_home");
	}

	//================================================================================================
	// RED FOX's tour: drive to a random site, get out and walk around, get back in, repeat
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void UpdateTour()
	{
		if (!m_TourVehicle || m_sFixedOfficerObjective.IsEmpty() || m_iOfficerObjective < 0 || HasState("officer_dead"))
			return;
		float now = Now();
		if (!m_Tour)
		{
			vector start = TourStop(m_iOfficerObjective);
			vector facing = m_aObjectives[m_iOfficerObjective].m_vCenter - start;
			m_Tour = SpawnUnit(m_TourVehicle, start, facing, "RED FOX");
			if (!m_Tour)
				return;
			m_OfficerGroup = m_Tour.m_Squad;
			m_iTourSite = m_iOfficerObjective;
			SetHandBrake(m_Tour.m_Vehicle, true);
			StartVisit(now, true);
			SetState("officer_spawned");
			return;
		}
		if (!m_bOfficerFound)
			return;

		bool vehicleOk = IsAlive(m_Tour.m_Vehicle) && m_Tour.m_Crew && m_Tour.m_Crew.GetAgentsCount() > 0;
		if (!vehicleOk && m_iTourState != 3)
		{
			m_iTourState = 3;
			GetOut(m_Tour.m_Squad);
			WADE_RF_Objective nearest = m_aObjectives[NearestObjective(OfficerPosition())];
			m_Tour.m_SquadOrder = ReplaceOrder(m_Tour.m_Squad, m_Tour.m_SquadOrder, m_sDefendWaypoint, nearest.m_vCenter);
			PrintFormat("WADE_RF | RED FOX lost his car, holding at OBJ %1 on foot", nearest.m_sKey);
			return;
		}

		if (m_iTourState == 0)
		{
			vector target = TourStop(m_iTourSite);
			vector car = m_Tour.m_Vehicle.GetOrigin();
			if (m_aTourPath && m_iTourPathIndex < m_aTourPath.Count() - 1 && vector.DistanceXZ(car, m_aTourPath[m_iTourPathIndex]) < 60)
			{
				m_iTourPathIndex++;
				m_Tour.m_CrewOrder = ReplaceOrder(m_Tour.m_Crew, m_Tour.m_CrewOrder, m_sMoveWaypoint, m_aTourPath[m_iTourPathIndex]);
			}
			if (vector.DistanceXZ(car, m_Tour.m_vLastPos) > 5)
			{
				m_Tour.m_vLastPos = car;
				m_Tour.m_fLastMoved = now;
			}
			bool arrived = vector.DistanceXZ(car, target) < 40;
			bool stuck = now - m_Tour.m_fLastMoved > 90;
			if (arrived || stuck)
			{
				Halt(m_Tour, now);
				GetOut(m_Tour.m_Squad);
				StartVisit(now, false);
				string how = "stopped short";
				if (arrived)
					how = "arrived";
				PrintFormat("WADE_RF | RED FOX %1 at OBJ %2", how, m_aObjectives[m_iTourSite].m_sKey);
			}
		}
		else if (m_iTourState == 1)
		{
			if (now >= m_fTourStayUntil)
			{
				m_iTourState = 2;
				m_fTourStateSince = now;
				m_Tour.m_SquadOrder = ReplaceOrder(m_Tour.m_Squad, m_Tour.m_SquadOrder, m_sMoveWaypoint, m_Tour.m_Vehicle.GetOrigin());
				return;
			}
			// Getting out can fail right after a spawn or while the car still rolls; keep asking.
			if (GetOut(m_Tour.m_Squad) > 0)
				m_Tour.m_fSquadOrderTime = now - 80;
			if (!m_Tour.m_Squad.GetCurrentWaypoint() || now - m_Tour.m_fSquadOrderTime > 90)
			{
				m_Tour.m_fSquadOrderTime = now;
				m_Tour.m_SquadOrder = ReplaceOrder(m_Tour.m_Squad, m_Tour.m_SquadOrder, m_sMoveWaypoint, Scatter(m_aObjectives[m_iTourSite].m_vCenter, 45));
			}
		}
		else if (m_iTourState == 2)
		{
			if (Board(now - m_fTourStateSince > 180))
			{
				ClearOrders(m_Tour.m_Squad);
				int next = PickTourSite();
				if (next < 0)
				{
					// Nowhere left he is willing to go: he stays a while longer.
					m_iTourState = 1;
					m_fTourStayUntil = now + m_fVisitMin;
					ClearOrders(m_Tour.m_Squad);
					return;
				}
				if (HasState("done_" + m_aObjectives[next].m_sKey))
					m_aVisitsAfterDone[next] = m_aVisitsAfterDone[next] + 1;
				BuildTourPath(m_iTourSite, next);
				m_iTourSite = next;
				m_iTourState = 0;
				m_fTourStateSince = now;
				m_Tour.m_fLastMoved = now;
				m_Tour.m_vLastPos = m_Tour.m_Vehicle.GetOrigin();
				SetHandBrake(m_Tour.m_Vehicle, false);
				m_Tour.m_CrewOrder = ReplaceOrder(m_Tour.m_Crew, m_Tour.m_CrewOrder, m_sMoveWaypoint, m_aTourPath[0]);
				PrintFormat("WADE_RF | RED FOX driving to OBJ %1", m_aObjectives[next].m_sKey);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Military trucks and BTRs flatten a UAZ head-on. RED FOX's driver stops and lets them pass.
	protected void TourTraffic()
	{
		if (!m_Tour || m_iTourState != 0 || !IsAlive(m_Tour.m_Vehicle) || HasState("officer_dead"))
			return;
		vector car = m_Tour.m_Vehicle.GetOrigin();
		vector carVelocity;
		if (m_Tour.m_Vehicle.GetPhysics())
			carVelocity = m_Tour.m_Vehicle.GetPhysics().GetVelocity();
		bool danger;
		array<ref WADE_RF_Unit> others = {};
		foreach (WADE_RF_Unit u : m_aQrf) { others.Insert(u); }
		foreach (WADE_RF_Unit u : m_aPatrolUnits) { others.Insert(u); }
		foreach (WADE_RF_Unit other : others)
		{
			if (!other.m_Vehicle || !IsAlive(other.m_Vehicle))
				continue;
			vector away = car - other.m_Vehicle.GetOrigin();
			away[1] = 0;
			float distance = away.Length();
			if (distance > 55 || distance < 0.1)
				continue;
			vector otherVelocity;
			if (other.m_Vehicle.GetPhysics())
				otherVelocity = other.m_Vehicle.GetPhysics().GetVelocity();
			away.Normalize();
			if (vector.Dot(otherVelocity - carVelocity, away) > 1)
			{
				if (m_fTrafficHoldUntil < 0)
					PrintFormat("WADE_RF | RED FOX pulls up for %1", other.m_sLabel);
				danger = true;
				break;
			}
		}
		float now = Now();
		if (danger)
		{
			if (m_fTrafficHoldUntil < 0)
				SetHandBrake(m_Tour.m_Vehicle, true);
			m_fTrafficHoldUntil = now + 4;
			m_Tour.m_fLastMoved = now;
		}
		else if (m_fTrafficHoldUntil >= 0 && now > m_fTrafficHoldUntil)
		{
			m_fTrafficHoldUntil = -1;
			SetHandBrake(m_Tour.m_Vehicle, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A random other site. A site the players have finished is visited at most once more.
	protected int PickTourSite()
	{
		array<int> choices = {};
		foreach (int index, WADE_RF_Objective objective : m_aObjectives)
		{
			if (index == m_iTourSite)
				continue;
			if (HasState("done_" + objective.m_sKey) && m_aVisitsAfterDone[index] >= 1)
				continue;
			choices.Insert(index);
		}
		if (choices.IsEmpty())
			return -1;
		return choices.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartVisit(float now, bool seated)
	{
		m_iTourState = 1;
		m_fTourStateSince = now;
		m_fTourStayUntil = now + Math.RandomFloat(m_fVisitMin, m_fVisitMax);
		if (seated)
			GetOut(m_Tour.m_Squad);
		m_Tour.m_fSquadOrderTime = now - 80;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts everyone near the car into a free seat. Returns true once the whole party is aboard.
	protected bool Board(bool force)
	{
		return BoardUnit(m_Tour, force);
	}

	//------------------------------------------------------------------------------------------------
	protected bool BoardUnit(WADE_RF_Unit unit, bool force)
	{
		if (!unit.m_Squad || !IsAlive(unit.m_Vehicle))
			return true;
		array<AIAgent> agents = {};
		unit.m_Squad.GetAgents(agents);
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(unit.m_Vehicle, seats);
		bool all = true;
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character || !IsAlive(character))
				continue;
			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access)
				continue;
			if (access.IsInCompartment())
				continue;
			all = false;
			if (!force && vector.Distance(character.GetOrigin(), unit.m_Vehicle.GetOrigin()) > 8)
				continue;
			if (TakeCargoSeat(access, unit.m_Vehicle, seats) || !force || unit == m_Tour)
				continue;
			// Own vehicle full (someone else's man took a seat): any platoon vehicle will do.
			foreach (WADE_RF_Unit other : m_aPlatoonUnits)
			{
				if (other == unit || !CanDrive(other))
					continue;
				array<BaseCompartmentSlot> otherSeats = {};
				CollectSeats(other.m_Vehicle, otherSeats);
				if (TakeCargoSeat(access, other.m_Vehicle, otherSeats))
					break;
			}
		}
		return all;
	}

	//------------------------------------------------------------------------------------------------
	protected bool TakeCargoSeat(CompartmentAccessComponent access, IEntity vehicle, array<BaseCompartmentSlot> seats)
	{
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat && !seat.IsOccupied() && seat.GetType() == ECompartmentType.CARGO)
				return access.GetInVehicle(vehicle, seat, true, -1, ECloseDoorAfterActions.INVALID, false);
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void FindTourOfficer()
	{
		if (!m_Tour.m_Squad || !m_TourVehicle.m_aPassengers || m_TourVehicle.m_aPassengers.IsEmpty())
			return;
		array<AIAgent> agents = {};
		m_Tour.m_Squad.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity character = agent.GetControlledEntity();
			if (!character || !character.GetPrefabData())
				continue;
			string got = character.GetPrefabData().GetPrefabName();
			string want = m_TourVehicle.m_aPassengers[0];
			if (got.IsEmpty() || (got != want && !want.Contains(got) && !got.Contains(want)))
				continue;
			m_Officer = character;
			m_bOfficerFound = true;
			character.SetName("RF_Officer");
			Print("WADE_RF | RED FOX is on his tour");
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector OfficerPosition()
	{
		if (!m_Officer)
			return m_vOfficerPos;
		vector transform[4];
		m_Officer.GetWorldTransform(transform);
		return transform[3];
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildTourPath(int from, int to)
	{
		m_aTourPath = {};
		m_iTourPathIndex = 0;
		string prefix = m_aObjectives[from].m_sKey + " " + m_aObjectives[to].m_sKey + " ";
		if (m_aTourRoutes)
		{
			foreach (string line : m_aTourRoutes)
			{
				if (!line.StartsWith(prefix))
					continue;
				array<string> points = {};
				line.Substring(prefix.Length(), line.Length() - prefix.Length()).Split(";", points, true);
				foreach (string text : points)
				{
					array<string> parts = {};
					text.Split(" ", parts, true);
					if (parts.Count() == 2)
						m_aTourPath.Insert(Ground(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat())));
				}
				break;
			}
		}
		m_aTourPath.Insert(TourStop(to));
	}

	//------------------------------------------------------------------------------------------------
	protected vector TourStop(int index)
	{
		WADE_RF_Objective objective = m_aObjectives[index];
		if (m_aTourStops)
		{
			foreach (string line : m_aTourStops)
			{
				array<string> parts = {};
				line.Split(" ", parts, true);
				if (parts.Count() == 3 && parts[0] == objective.m_sKey)
					return Ground(Vector(parts[1].ToFloat(), 0, parts[2].ToFloat()));
			}
		}
		return objective.m_vCenter;
	}

	//------------------------------------------------------------------------------------------------
	protected int NearestObjective(vector position)
	{
		int best;
		float bestDistance = float.MAX;
		foreach (int index, WADE_RF_Objective objective : m_aObjectives)
		{
			float distance = vector.DistanceXZ(position, objective.m_vCenter);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				best = index;
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! A red circle on the players' map that contains RED FOX, but never centered on him.
	protected void UpdateTracker()
	{
		if (!m_Tracker)
			return;
		if (HasState("officer_dead"))
		{
			if (m_fNextTracker >= 0)
			{
				m_Tracker.SetEnabled(false);
				m_fNextTracker = -1;
			}
			return;
		}
		if (!m_bOfficerFound || m_fNextTracker < 0 || Now() < m_fNextTracker)
			return;
		m_fNextTracker = Now() + m_fTrackerInterval;
		vector officer = OfficerPosition();
		float angle = Math.RandomFloat(0, Math.PI2);
		float offset = m_fTrackerRadius * Math.Sqrt(Math.RandomFloat(0.05, 0.55));
		vector center = officer + Vector(Math.Cos(angle) * offset, 0, Math.Sin(angle) * offset);
		array<vector> points = {};
		for (int i = 0; i < 24; i++)
		{
			float a = i * Math.PI2 / 24;
			points.Insert(Vector(center[0] + Math.Cos(a) * m_fTrackerRadius, 0, center[2] + Math.Sin(a) * m_fTrackerRadius));
		}
		m_Tracker.SetPolygon(points);
		m_Tracker.SetEnabled(true);
		PrintFormat("WADE_RF | Tracker circle at %1 (%2 m off RED FOX)", center, offset);
	}

	//================================================================================================
	// The QRF platoon: follows the players from finished task to finished task, always a step behind
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected bool HasTaskType(int type)
	{
		if (!m_aTasks)
			return false;
		foreach (WADE_RF_Task task : m_aTasks)
		{
			if (task.m_iType == type)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected vector TaskPosition(WADE_RF_Task task)
	{
		if (task.m_iType == 1)
			return OfficerPosition();
		if (task.m_iType == 0 && task.m_Target)
			return task.m_Target.GetOrigin();
		foreach (WADE_RF_Objective objective : m_aObjectives)
		{
			if (objective.m_sKey == task.m_sKey)
				return objective.m_vCenter;
		}
		return m_vBase;
	}

	//------------------------------------------------------------------------------------------------
	protected void PlatoonRespond(string key, vector position)
	{
		if (!m_aPlatoon || m_aPlatoon.IsEmpty())
			return;
		position = Ground(position);
		if (m_iPlatoonState < 0)
		{
			m_vPlatoonTarget = position;
			m_sPlatoonTo = key;
			if (m_fPlatoonLaunchAt < 0)
			{
				float delay = Math.RandomFloat(m_fPlatoonDelayMin, Math.Max(m_fPlatoonDelayMin, m_fPlatoonDelayMax));
				if (m_bDebug)
					delay = 5;
				m_fPlatoonLaunchAt = Now() + delay;
				PrintFormat("WADE_RF | QRF platoon sets out in %1 s for %2", delay, position);
			}
			return;
		}
		m_vPlatoonNextTarget = position;
		m_sPlatoonNextTo = key;
		m_bPlatoonNewTarget = true;
		PrintFormat("WADE_RF | QRF platoon called to %1", position);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnPlatoon()
	{
		if (!m_aApproaches || m_aApproaches.IsEmpty())
			return;
		WADE_RF_Approach best;
		float bestDistance = float.MAX;
		foreach (WADE_RF_Approach approach : m_aApproaches)
		{
			vector first;
			if (approach.m_aPoints.IsEmpty() || !ParsePoint(approach.m_aPoints[0], first))
				continue;
			float distance = vector.DistanceXZ(first, m_vPlatoonTarget);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				best = approach;
			}
		}
		if (!best)
			return;
		array<vector> points = {};
		foreach (string text : best.m_aPoints)
		{
			vector point;
			if (ParsePoint(text, point))
				points.Insert(point);
		}
		foreach (int index, WADE_RF_VehicleTemplate template : m_aPlatoon)
		{
			int slot = Math.Min(index, points.Count() - 1);
			vector position = points[slot];
			if (index >= points.Count())
			{
				vector back = position - m_vPlatoonTarget;
				back[1] = 0;
				back.Normalize();
				float extra = 25 * (index - slot);
				position = position + back * extra;
			}
			vector facing = m_vPlatoonTarget - position;
			if (slot > 0)
				facing = points[slot - 1] - points[slot];
			WADE_RF_Unit unit = SpawnUnit(template, position, facing, string.Format("Platoon-%1", index + 1));
			if (unit)
				m_aPlatoonUnits.Insert(unit);
		}
		SetState("qrf_platoon");
		m_sPlatoonFrom = best.m_sName;
		PrintFormat("WADE_RF | QRF platoon in from %1 with %2 vehicles", best.m_sName, m_aPlatoonUnits.Count());
		StartPlatoonDrive(Now());
	}

	//------------------------------------------------------------------------------------------------
	protected bool UnitAlive(WADE_RF_Unit unit)
	{
		return (unit.m_Squad && unit.m_Squad.GetAgentsCount() > 0) || (unit.m_Crew && unit.m_Crew.GetAgentsCount() > 0) || (unit.m_Gunner && unit.m_Gunner.GetAgentsCount() > 0);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanDrive(WADE_RF_Unit unit)
	{
		return IsAlive(unit.m_Vehicle) && unit.m_Crew && unit.m_Crew.GetAgentsCount() > 0;
	}

	//------------------------------------------------------------------------------------------------
	protected vector DismountPoint(WADE_RF_Unit unit)
	{
		vector from = GroupPosition(unit.m_Squad);
		if (unit.m_Vehicle)
			from = unit.m_Vehicle.GetOrigin();
		if (!m_aPlatoonPath.IsEmpty())
			from = m_aPlatoonPath[m_aPlatoonPath.Count() - 1];
		vector away = from - m_vPlatoonTarget;
		away[1] = 0;
		if (away.LengthSq() < 1)
			away = vector.Forward;
		away.Normalize();
		return Ground(m_vPlatoonTarget + away * m_fPlatoonDismount);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartPlatoonDrive(float now)
	{
		m_iPlatoonState = 0;
		m_fPlatoonStateSince = now;
		BuildPlatoonPath();
		int order;
		foreach (WADE_RF_Unit unit : m_aPlatoonUnits)
		{
			unit.m_bDismounted = false;
			unit.m_fHaltedAt = -1;
			unit.m_fDismountedAt = -1;
			unit.m_fLastMoved = now;
			unit.m_iStuckTries = 0;
			if (unit.m_Squad)
				ClearOrders(unit.m_Squad);
			if (unit.m_SquadOrder)
				SCR_EntityHelper.DeleteEntityAndChildren(unit.m_SquadOrder);
			unit.m_SquadOrder = null;
			if (CanDrive(unit))
			{
				// Vehicles set off one after another so the column does not jam.
				unit.m_vLastPos = unit.m_Vehicle.GetOrigin();
				unit.m_fGoAt = now + 12 * order;
				unit.m_iPathIndex = ClosestPathIndex(unit.m_Vehicle.GetOrigin());
				order++;
				ClearOrders(unit.m_Crew);
				if (unit.m_CrewOrder)
					SCR_EntityHelper.DeleteEntityAndChildren(unit.m_CrewOrder);
				unit.m_CrewOrder = null;
			}
			else if (unit.m_Squad && unit.m_Squad.GetAgentsCount() > 0)
			{
				// No ride: they walk, and sweep when they get there.
				unit.m_bDismounted = true;
				unit.m_fDismountedAt = now;
				unit.m_SquadOrder = ReplaceOrder(unit.m_Squad, unit.m_SquadOrder, m_sSearchWaypoint, Scatter(m_vPlatoonTarget, 40));
			}
		}
		PrintFormat("WADE_RF | QRF platoon driving %1 to %2 (%3 road points)", m_sPlatoonFrom, m_sPlatoonTo, m_aPlatoonPath.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePlatoon(array<IEntity> players)
	{
		float now = Now();
		if (m_iPlatoonState < 0)
		{
			if (m_fPlatoonLaunchAt >= 0 && now >= m_fPlatoonLaunchAt)
				SpawnPlatoon();
			return;
		}
		bool anyAlive;
		foreach (WADE_RF_Unit u : m_aPlatoonUnits)
		{
			if (UnitAlive(u))
				anyAlive = true;
		}
		if (!anyAlive)
		{
			if (m_iPlatoonState != 9)
			{
				m_iPlatoonState = 9;
				SetState("qrf_platoon_destroyed");
				Print("WADE_RF | QRF platoon destroyed");
			}
			return;
		}
		if (m_iPlatoonState == 9)
			return;

		// A new task finished somewhere: drop what they are doing and go.
		if (m_bPlatoonNewTarget && m_iPlatoonState != 3)
		{
			m_bPlatoonNewTarget = false;
			if (m_iPlatoonState != 0 && !m_bPlatoonResume)
				m_sPlatoonFrom = m_sPlatoonTo;
			m_bPlatoonResume = false;
			m_vPlatoonTarget = m_vPlatoonNextTarget;
			m_sPlatoonTo = m_sPlatoonNextTo;
			if (m_iPlatoonState == 0)
			{
				StartPlatoonDrive(now);
				return;
			}
			m_iPlatoonState = 3;
			m_fPlatoonStateSince = now;
			foreach (WADE_RF_Unit b : m_aPlatoonUnits)
			{
				if (!b.m_Squad || b.m_Squad.GetAgentsCount() == 0)
					continue;
				if (CanDrive(b))
				{
					b.m_SquadOrder = ReplaceOrder(b.m_Squad, b.m_SquadOrder, m_sMoveWaypoint, b.m_Vehicle.GetOrigin());
					if (b.m_CrewOrder)
						SCR_EntityHelper.DeleteEntityAndChildren(b.m_CrewOrder);
					b.m_CrewOrder = null;
					ClearOrders(b.m_Crew);
					SetHandBrake(b.m_Vehicle, true);
				}
			}
			Print("WADE_RF | QRF platoon mounting up");
			return;
		}

		if (m_iPlatoonState == 3)
		{
			bool force = now - m_fPlatoonStateSince > m_fPlatoonBoardTime;
			bool all = true;
			foreach (WADE_RF_Unit c : m_aPlatoonUnits)
			{
				if (!CanDrive(c))
					continue;
				if (force && c.m_Squad && c.m_SquadOrder)
				{
					// A walking order would pull the men straight back out after they are put aboard.
					ClearOrders(c.m_Squad);
					SCR_EntityHelper.DeleteEntityAndChildren(c.m_SquadOrder);
					c.m_SquadOrder = null;
				}
				if (!BoardUnit(c, force))
					all = false;
			}
			if (all || now - m_fPlatoonStateSince > m_fPlatoonBoardTime + 45)
				StartPlatoonDrive(now);
			return;
		}

		foreach (WADE_RF_Unit unit : m_aPlatoonUnits)
		{
			if (!UnitAlive(unit))
				continue;
			if (!unit.m_bDismounted)
			{
				if (!CanDrive(unit))
				{
					PlatoonDismount(unit, now, "vehicle lost");
					continue;
				}
				vector position = unit.m_Vehicle.GetOrigin();
				if (now < unit.m_fGoAt)
				{
					unit.m_fLastMoved = now;
					unit.m_vLastPos = position;
					continue;
				}
				// Follow the road route point by point, then make for the dismount point.
				bool advance;
				while (unit.m_iPathIndex < m_aPlatoonPath.Count() && vector.DistanceXZ(position, m_aPlatoonPath[unit.m_iPathIndex]) < 50)
				{
					unit.m_iPathIndex++;
					unit.m_iStuckTries = 0;
					advance = true;
				}
				if (advance || !unit.m_Crew.GetCurrentWaypoint())
				{
					SetHandBrake(unit.m_Vehicle, false);
					unit.m_CrewOrder = ReplaceOrder(unit.m_Crew, unit.m_CrewOrder, m_sMoveWaypoint, PlatoonDriveGoal(unit));
				}
				if (vector.DistanceXZ(position, unit.m_vLastPos) > 8)
				{
					unit.m_vLastPos = position;
					unit.m_fLastMoved = now;
				}
				if (vector.DistanceXZ(position, m_vPlatoonTarget) < m_fPlatoonDismount + 20)
					PlatoonDismount(unit, now, "short of the objective");
				else if (PlatoonHit(unit) && AnyNear(players, position, 400))
					PlatoonDismount(unit, now, "in contact");
				else if (now - unit.m_fLastMoved > 45)
				{
					// Kick the crew with a fresh order a few times before giving up on the vehicle.
					unit.m_iStuckTries++;
					unit.m_fLastMoved = now;
					if (unit.m_iStuckTries > 3)
						PlatoonDismount(unit, now, "stuck");
					else
					{
						ClearOrders(unit.m_Crew);
						SetHandBrake(unit.m_Vehicle, false);
						vector nudge = PlatoonDriveGoal(unit);
						if (unit.m_iStuckTries == 2)
							nudge = Ground(unit.m_Vehicle.GetOrigin() - unit.m_Vehicle.GetTransformAxis(2) * 30);
						unit.m_CrewOrder = ReplaceOrder(unit.m_Crew, unit.m_CrewOrder, m_sMoveWaypoint, nudge);
						PrintFormat("WADE_RF | %1 not moving, new order (%2)", unit.m_sLabel, unit.m_iStuckTries);
					}
				}
				continue;
			}

			// Infantry: hunt players close by, otherwise sweep, then hold the objective.
			if (unit.m_Squad && unit.m_Squad.GetAgentsCount() > 0)
			{
				bool quiet = !AnyNear(players, m_vPlatoonTarget, 400);
				if (m_iPlatoonState == 2 && !quiet)
					m_iPlatoonState = 1;
				if (m_iPlatoonState == 2)
				{
					if (!unit.m_SquadOrder || unit.m_fSquadOrderTime < m_fPlatoonStateSince)
					{
						unit.m_fSquadOrderTime = now;
						unit.m_SquadOrder = ReplaceOrder(unit.m_Squad, unit.m_SquadOrder, m_sDefendWaypoint, Scatter(m_vPlatoonTarget, 30));
					}
				}
				else
					HuntOrder(unit, players, m_vPlatoonTarget, now);
			}

			// Armor creeps up behind the infantry and supports them from close range.
			if (unit.m_Gunner && CanDrive(unit) && unit.m_fDismountedAt >= 0 && now - unit.m_fDismountedAt > 20
				&& vector.DistanceXZ(unit.m_Vehicle.GetOrigin(), m_vPlatoonTarget) < m_fPlatoonDismount + 150)
			{
				vector point = Ground(Standoff(unit.m_Vehicle.GetOrigin(), m_vPlatoonTarget, m_fPlatoonSupport));
				if (!unit.m_CrewOrder || vector.DistanceXZ(unit.m_CrewOrder.GetOrigin(), point) > 40)
				{
					if (vector.DistanceXZ(unit.m_Vehicle.GetOrigin(), point) > 25)
					{
						SetHandBrake(unit.m_Vehicle, false);
						unit.m_CrewOrder = ReplaceOrder(unit.m_Crew, unit.m_CrewOrder, m_sMoveWaypoint, point);
					}
				}
			}
		}

		if (m_iPlatoonState == 0)
		{
			bool allOut = true;
			foreach (WADE_RF_Unit d : m_aPlatoonUnits)
			{
				if (UnitAlive(d) && !d.m_bDismounted)
					allOut = false;
			}
			if (allOut)
			{
				m_iPlatoonState = 1;
				m_fPlatoonStateSince = now;
				Print("WADE_RF | QRF platoon sweeping the objective");
			}
		}
		else if (m_iPlatoonState == 1 && PlatoonShort() && now - m_fPlatoonStateSince > 45 && !PlayersNearPlatoon(players, 400))
		{
			// Stopped by contact on the way and the fight is over: mount up and carry on.
			m_vPlatoonNextTarget = m_vPlatoonTarget;
			m_sPlatoonNextTo = m_sPlatoonTo;
			m_bPlatoonResume = true;
			m_bPlatoonNewTarget = true;
			m_iPlatoonState = 2;
			Print("WADE_RF | QRF platoon clear of contact, carrying on");
		}
		else if (m_iPlatoonState == 1 && now - m_fPlatoonStateSince > m_fPlatoonSweep && !AnyNear(players, m_vPlatoonTarget, 400))
		{
			m_iPlatoonState = 2;
			m_fPlatoonStateSince = now;
			Print("WADE_RF | QRF platoon holding the objective");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Index of the route point to head for from here: the nearest one, or the one after it if that is closer to the end.
	protected int ClosestPathIndex(vector position)
	{
		int best;
		float bestDistance = float.MAX;
		foreach (int index, vector point : m_aPlatoonPath)
		{
			float distance = vector.DistanceXZ(position, point);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				best = index;
			}
		}
		if (best + 1 < m_aPlatoonPath.Count() && vector.DistanceXZ(position, m_aPlatoonPath[best + 1]) < vector.DistanceXZ(m_aPlatoonPath[best], m_aPlatoonPath[best + 1]))
			best++;
		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected vector PlatoonDriveGoal(WADE_RF_Unit unit)
	{
		if (unit.m_iPathIndex < m_aPlatoonPath.Count())
			return m_aPlatoonPath[unit.m_iPathIndex];
		return DismountPoint(unit);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildPlatoonPath()
	{
		m_aPlatoonPath = {};
		if (!m_aPlatoonRoutes || m_sPlatoonFrom.IsEmpty() || m_sPlatoonFrom == m_sPlatoonTo)
			return;
		string prefix = m_sPlatoonFrom + " " + m_sPlatoonTo + " ";
		foreach (string line : m_aPlatoonRoutes)
		{
			if (!line.StartsWith(prefix))
				continue;
			array<string> points = {};
			line.Substring(prefix.Length(), line.Length() - prefix.Length()).Split(";", points, true);
			foreach (string text : points)
			{
				array<string> parts = {};
				text.Split(" ", parts, true);
				if (parts.Count() != 2)
					continue;
				vector point = Ground(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat()));
				// Stop following the road once it is this close: the last leg goes to the dismount point.
				if (vector.DistanceXZ(point, m_vPlatoonTarget) > m_fPlatoonDismount + 60)
					m_aPlatoonPath.Insert(point);
			}
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlatoonHit(WADE_RF_Unit unit)
	{
		bool crew = GroupHit(unit.m_Crew, unit.m_iCrewSeen);
		bool gunner = GroupHit(unit.m_Gunner, unit.m_iGunnerSeen);
		bool squad = GroupHit(unit.m_Squad, unit.m_iSquadSeen);
		if (crew || gunner || squad)
			return true;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(unit.m_Vehicle);
		return damage && damage.GetHealthScaled() < 0.8;
	}

	//------------------------------------------------------------------------------------------------
	//! Most of the platoon is still well short of its objective.
	protected bool PlatoonShort()
	{
		int near, far;
		foreach (WADE_RF_Unit unit : m_aPlatoonUnits)
		{
			if (!UnitAlive(unit))
				continue;
			vector position = GroupPosition(unit.m_Squad);
			if (!unit.m_Squad || unit.m_Squad.GetAgentsCount() == 0)
				position = unit.m_Vehicle.GetOrigin();
			if (vector.DistanceXZ(position, m_vPlatoonTarget) > m_fPlatoonDismount + 200)
				far++;
			else
				near++;
		}
		return far > near;
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlayersNearPlatoon(array<IEntity> players, float range)
	{
		foreach (WADE_RF_Unit unit : m_aPlatoonUnits)
		{
			if (!UnitAlive(unit))
				continue;
			if (unit.m_Squad && unit.m_Squad.GetAgentsCount() > 0 && AnyNear(players, GroupPosition(unit.m_Squad), range))
				return true;
			if (unit.m_Vehicle && AnyNear(players, unit.m_Vehicle.GetOrigin(), range))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void PlatoonDismount(WADE_RF_Unit unit, float now, string reason)
	{
		Halt(unit, now);
		unit.m_bDismounted = true;
		unit.m_fDismountedAt = now;
		int count;
		if (unit.m_Squad)
		{
			ClearOrders(unit.m_Squad);
			count = GetOut(unit.m_Squad);
		}
		if (unit.m_Crew && !IsAlive(unit.m_Vehicle))
		{
			GetOut(unit.m_Crew);
			MergeDriver(unit);
		}
		PrintFormat("WADE_RF | %1 dismounting %2 soldiers: %3", unit.m_sLabel, count, reason);
	}

	//================================================================================================
	// Radios: only the radio operators keep theirs
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void UpdateRadios(array<IEntity> players)
	{
		if (m_sRadioRole.IsEmpty())
			return;
		float now = Now();
		foreach (IEntity player : players)
		{
			if (m_aRadioChecked.Contains(player))
				continue;
			// Give the loadout a few seconds to settle before looking.
			if (!m_mRadioSeen.Contains(player))
			{
				m_mRadioSeen.Insert(player, now);
				continue;
			}
			if (now - m_mRadioSeen.Get(player) < 6)
				continue;
			m_aRadioChecked.Insert(player);
			EntityPrefabData data = player.GetPrefabData();
			if (data && data.GetPrefabName().Contains(m_sRadioRole))
				continue;
			InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(player.FindComponent(InventoryStorageManagerComponent));
			if (!inventory)
				continue;
			array<IEntity> items = {};
			inventory.GetItems(items);
			int removed;
			foreach (IEntity item : items)
			{
				if (item && item.FindComponent(BaseRadioComponent) && inventory.TryDeleteItem(item))
					removed++;
			}
			if (removed > 0)
				PrintFormat("WADE_RF | Took %1 radio(s) from %2", removed, data.GetPrefabName());
		}
	}

	//================================================================================================
	// Fixed tasks and extraction
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void UpdateTasks(array<IEntity> players)
	{
		if (!m_aTasks || m_aTasks.IsEmpty())
			return;
		foreach (WADE_RF_Task task : m_aTasks)
		{
			if (task.m_bDone || !TaskDone(task))
				continue;
			task.m_bDone = true;
			m_iTasksDone++;
			vector taskPosition = TaskPosition(task);
			string routeKey = task.m_sKey;
			if (task.m_iType == 1)
			{
				// RED FOX dies wherever he is: route to the nearest site.
				int nearest = NearestObjective(taskPosition);
				if (nearest >= 0)
					routeKey = m_aObjectives[nearest].m_sKey;
			}
			PlatoonRespond(routeKey, taskPosition);
			SetState("done_" + task.m_sKey);
			SetState("done_count_" + m_iTasksDone);
		}
		if (m_iTasksDone < m_iTasksToExtract || players.IsEmpty() || HasState("extracted"))
			return;
		foreach (IEntity player : players)
		{
			if (vector.DistanceXZ(player.GetOrigin(), m_vBase) > m_fBaseRadius)
				return;
		}
		SetState("extracted");
	}

	//------------------------------------------------------------------------------------------------
	protected bool TaskDone(WADE_RF_Task task)
	{
		if (task.m_iType == 1)
			return HasState("officer_dead");
		if (task.m_iType == 2)
			return HasState("intel_taken");
		return IsWrecked(task.m_Target);
	}

	//------------------------------------------------------------------------------------------------
	//! Gone, destroyed, or knocked into a damaged phase (radar antennas break apart in phases).
	protected static bool IsWrecked(IEntity target)
	{
		if (!target)
			return true;
		SCR_DestructionMultiPhaseComponent phases = SCR_DestructionMultiPhaseComponent.Cast(target.FindComponent(SCR_DestructionMultiPhaseComponent));
		if (phases && phases.GetDamagePhase() > 0)
			return true;
		DamageManagerComponent damage = DamageManagerComponent.Cast(target.FindComponent(DamageManagerComponent));
		return damage && damage.GetState() == EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! Wrecks one destroy target per call, so the QRF platoon has to move from site to site.
	protected void DebugWreckTargets()
	{
		foreach (WADE_RF_Task task : m_aTasks)
		{
			if (!task.m_Target || task.m_bDone || !IsAlive(task.m_Target))
				continue;
			DamageManagerComponent damage = DamageManagerComponent.Cast(task.m_Target.FindComponent(DamageManagerComponent));
			if (damage && damage.GetDefaultHitZone())
				damage.GetDefaultHitZone().SetHealthScaled(0);
			PrintFormat("WADE_RF | DEBUG: wrecked %1", task.m_sEntity, level: LogLevel.WARNING);
			GetGame().GetCallqueue().CallLater(DebugWreckTargets, 240000, false);
			return;
		}
	}

	//================================================================================================
	// QRF
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void UpdateWaves()
	{
		if (!m_aWaves)
			return;
		float now = Now();
		if (m_bDebug)
			m_iEntries = Math.Max(m_iEntries, 99);
		foreach (WADE_RF_QrfWave wave : m_aWaves)
		{
			if (wave.m_bLaunched || m_iEntries < wave.m_iEntries)
				continue;
			if (wave.m_fLaunchAt < 0)
			{
				wave.m_fLaunchAt = now + Math.RandomFloat(wave.m_fDelayMin, Math.Max(wave.m_fDelayMin, wave.m_fDelayMax));
				PrintFormat("WADE_RF | QRF %1 launches in %2 s", wave.m_sName, wave.m_fLaunchAt - now);
			}
			if (now >= wave.m_fLaunchAt)
				LaunchWave(wave);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void LaunchWave(WADE_RF_QrfWave wave)
	{
		wave.m_bLaunched = true;
		if (!m_aApproaches || m_aApproaches.IsEmpty() || !wave.m_aVehicles)
			return;
		WADE_RF_Approach approach = m_aApproaches.GetRandomElement();
		array<vector> points = {};
		foreach (string text : approach.m_aPoints)
		{
			vector point;
			if (ParsePoint(text, point))
				points.Insert(point);
		}
		if (points.IsEmpty())
			return;

		foreach (int index, WADE_RF_VehicleTemplate template : wave.m_aVehicles)
		{
			int slot = Math.Min(index, points.Count() - 1);
			vector position = points[slot];
			if (index >= points.Count())
				position = position + Vector(6 * (index - slot), 0, 0);
			vector facing;
			if (slot > 0)
				facing = points[slot - 1] - points[slot];
			else if (points.Count() > 1)
				facing = points[0] - points[1];
			else if (m_iTarget >= 0)
				facing = m_aObjectives[m_iTarget].m_vCenter - position;
			else
				facing = vector.Forward;

			WADE_RF_Unit unit = SpawnUnit(template, position, facing, string.Format("%1-%2", wave.m_sName, index + 1));
			if (unit)
				m_aQrf.Insert(unit);
		}
		SetState("qrf_" + wave.m_sName);
		PrintFormat("WADE_RF | QRF %1 launched from %2 with %3 vehicles", wave.m_sName, approach.m_sName, wave.m_aVehicles.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateQrf(array<IEntity> players)
	{
		if (m_iTarget < 0)
			return;
		vector target = m_aObjectives[m_iTarget].m_vCenter;
		float now = Now();
		foreach (WADE_RF_Unit unit : m_aQrf)
		{
			if (!unit.m_bDismounted)
			{
				if (unit.m_fHaltedAt < 0)
				{
					string reason = HaltReason(unit, target, players, now);
					if (!reason.IsEmpty())
					{
						Halt(unit, now);
						PrintFormat("WADE_RF | %1 halting: %2", unit.m_sLabel, reason);
					}
					else
						DriveTo(unit, target);
					continue;
				}
				if (!unit.m_Vehicle || IsStopped(unit.m_Vehicle) || now - unit.m_fHaltedAt > 10)
					Dismount(unit, now);
				continue;
			}

			if (!unit.m_bDriverMerged && unit.m_fDismountedAt >= 0 && now - unit.m_fDismountedAt > 8 && (!unit.m_Gunner || !IsAlive(unit.m_Vehicle)))
				MergeDriver(unit);

			if (unit.m_Squad && unit.m_Squad.GetAgentsCount() > 0)
				HuntOrder(unit, players, target, now);

			if (unit.m_Gunner && IsAlive(unit.m_Vehicle) && unit.m_Crew && unit.m_Crew.GetAgentsCount() > 0 && now - unit.m_fDismountedAt > 15)
				StandoffOrder(unit, players, target);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Why a QRF vehicle should stop now, or empty to keep driving.
	protected string HaltReason(WADE_RF_Unit unit, vector target, array<IEntity> players, float now)
	{
		if (!unit.m_Vehicle || !IsAlive(unit.m_Vehicle))
			return "vehicle lost";
		vector position = unit.m_Vehicle.GetOrigin();
		if (vector.DistanceXZ(position, target) < m_fDismountDistance)
			return "at the objective";
		if (GroupHit(unit.m_Crew, unit.m_iCrewSeen) || GroupHit(unit.m_Gunner, unit.m_iGunnerSeen) || GroupHit(unit.m_Squad, unit.m_iSquadSeen))
			return "in contact";
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(unit.m_Vehicle);
		if (damage && damage.GetHealthScaled() < 0.8 && NearestDistance(players, position) < 700)
			return "vehicle hit";
		if (vector.DistanceXZ(position, unit.m_vLastPos) > 8)
		{
			unit.m_vLastPos = position;
			unit.m_fLastMoved = now;
		}
		else if (now - unit.m_fLastMoved > 45)
			return "stuck";
		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! In combat, or lost a man since the last check.
	protected bool GroupHit(SCR_AIGroup group, inout int seen)
	{
		if (!group)
			return false;
		if (InCombat(group))
			return true;
		int count = group.GetAgentsCount();
		if (count < seen)
			return true;
		seen = count;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void DriveTo(WADE_RF_Unit unit, vector target)
	{
		if (!unit.m_Crew || unit.m_Crew.GetAgentsCount() == 0)
			return;
		if (unit.m_iDriveTarget == m_iTarget && unit.m_Crew.GetCurrentWaypoint())
			return;
		unit.m_iDriveTarget = m_iTarget;
		SetHandBrake(unit.m_Vehicle, false);
		unit.m_CrewOrder = ReplaceOrder(unit.m_Crew, unit.m_CrewOrder, m_sMoveWaypoint, target);
	}

	//------------------------------------------------------------------------------------------------
	protected void Halt(WADE_RF_Unit unit, float now)
	{
		unit.m_fHaltedAt = now;
		if (unit.m_Crew)
			ClearOrders(unit.m_Crew);
		if (unit.m_CrewOrder)
			SCR_EntityHelper.DeleteEntityAndChildren(unit.m_CrewOrder);
		unit.m_CrewOrder = null;
		SetHandBrake(unit.m_Vehicle, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The squad gets out and fights. A truck driver gets out too and joins the squad a little later.
	//! An armed vehicle keeps its crew aboard and moves to a firing position.
	protected void Dismount(WADE_RF_Unit unit, float now)
	{
		unit.m_bDismounted = true;
		unit.m_fDismountedAt = now;
		int count;
		if (unit.m_Squad)
		{
			ClearOrders(unit.m_Squad);
			count = GetOut(unit.m_Squad);
		}
		if (unit.m_Crew && (!unit.m_Gunner || !IsAlive(unit.m_Vehicle)))
			GetOut(unit.m_Crew);
		PrintFormat("WADE_RF | %1 dismounted %2 soldiers", unit.m_sLabel, count);
	}

	//------------------------------------------------------------------------------------------------
	protected void MergeDriver(WADE_RF_Unit unit)
	{
		unit.m_bDriverMerged = true;
		if (!unit.m_Crew || !unit.m_Squad || unit.m_Squad.GetAgentsCount() == 0)
		{
			// No squad to join: the crew hunts on its own.
			if (unit.m_Crew && !unit.m_Squad)
			{
				unit.m_Squad = unit.m_Crew;
				unit.m_iSquadSeen = unit.m_Crew.GetAgentsCount();
				unit.m_Crew = null;
			}
			return;
		}
		array<AIAgent> agents = {};
		unit.m_Crew.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			unit.m_Crew.RemoveAgent(agent);
			unit.m_Squad.AddAgent(agent);
		}
		unit.m_iSquadSeen = unit.m_Squad.GetAgentsCount();
		unit.m_Crew = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Squads go after players close to them, otherwise they search the objective. Fresh orders are
	//! given when the aim point moves, the old order is done, or the platoon hits a new objective.
	protected void HuntOrder(WADE_RF_Unit unit, array<IEntity> players, vector target, float now)
	{
		vector leader = GroupPosition(unit.m_Squad);
		IEntity prey = AnyNear(players, leader, m_fHuntReach);
		vector aim = target;
		float scatter = 80;
		if (prey)
		{
			prey = Nearest(players, leader);
			aim = prey.GetOrigin();
			scatter = 30;
		}

		bool idle = !unit.m_Squad.GetCurrentWaypoint();
		float shift = 100000;
		if (unit.m_SquadOrder)
			shift = vector.DistanceXZ(unit.m_SquadOrder.GetOrigin(), aim);
		if (shift < 50 + scatter && !(idle && now - unit.m_fSquadOrderTime > 20))
			return;
		unit.m_fSquadOrderTime = now;
		unit.m_SquadOrder = ReplaceOrder(unit.m_Squad, unit.m_SquadOrder, m_sSearchWaypoint, Scatter(aim, scatter));
	}

	//------------------------------------------------------------------------------------------------
	//! Armed vehicles drive to a point short of the nearest player (or of the objective) and shoot from there.
	protected void StandoffOrder(WADE_RF_Unit unit, array<IEntity> players, vector target)
	{
		vector position = unit.m_Vehicle.GetOrigin();
		vector aim = target;
		IEntity prey = AnyNear(players, position, 700);
		if (prey)
			aim = Nearest(players, position).GetOrigin();
		vector point = Ground(Standoff(position, aim, m_fStandoff));

		if (unit.m_CrewOrder && vector.DistanceXZ(unit.m_CrewOrder.GetOrigin(), point) < 80)
			return;
		if (!unit.m_CrewOrder && vector.DistanceXZ(position, point) < 40)
			return;
		SetHandBrake(unit.m_Vehicle, false);
		unit.m_CrewOrder = ReplaceOrder(unit.m_Crew, unit.m_CrewOrder, m_sMoveWaypoint, point);
	}

	//================================================================================================
	// Patrols
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void StartPatrols()
	{
		if (!m_aPatrols)
			return;
		foreach (WADE_RF_Patrol patrol : m_aPatrols)
		{
			array<vector> route = {};
			foreach (string text : patrol.m_aRoute)
			{
				vector point;
				if (ParsePoint(text, point))
					route.Insert(Ground(point));
			}
			if (route.Count() < 2 || !patrol.m_Vehicle)
				continue;
			WADE_RF_Unit unit = SpawnUnit(patrol.m_Vehicle, route[0], route[1] - route[0], patrol.m_sName);
			if (!unit)
				continue;
			unit.m_aRoute = {};
			for (int i = 1; i <= route.Count(); i++)
			{
				AIWaypoint waypoint = SpawnWaypoint(m_sMoveWaypoint, route[i % route.Count()]);
				if (waypoint)
					unit.m_aRoute.Insert(waypoint);
			}
			m_aPatrolUnits.Insert(unit);
			PrintFormat("WADE_RF | Patrol %1 out with %2 route points", patrol.m_sName, route.Count());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! When a patrol finishes its loop it gets the whole route again.
	protected void UpdatePatrols()
	{
		foreach (WADE_RF_Unit unit : m_aPatrolUnits)
		{
			if (!unit.m_Crew || unit.m_Crew.GetAgentsCount() == 0 || !unit.m_aRoute)
				continue;
			if (unit.m_Crew.GetCurrentWaypoint() || InCombat(unit.m_Crew))
				continue;
			foreach (IEntity point : unit.m_aRoute)
			{
				AIWaypoint waypoint = AIWaypoint.Cast(point);
				if (waypoint)
					unit.m_Crew.AddWaypoint(waypoint);
			}
		}
	}

	//================================================================================================
	// Spawning
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Spawns a vehicle on the ground facing the given direction, with its driver, gunner and squad
	//! each in a group of their own. The gunner stays on the gun.
	protected WADE_RF_Unit SpawnUnit(WADE_RF_VehicleTemplate template, vector position, vector facing, string label)
	{
		Resource resource = Resource.Load(template.m_sVehicle);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("WADE_RF | %1: vehicle prefab missing", label, level: LogLevel.ERROR);
			return null;
		}
		position = Ground(position);
		position[1] = position[1] + 0.5;
		facing[1] = 0;
		if (facing.LengthSq() < 0.01)
			facing = vector.Forward;
		facing.Normalize();

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[0] = Vector(facing[2], 0, -facing[0]);
		parameters.Transform[1] = vector.Up;
		parameters.Transform[2] = facing;
		parameters.Transform[3] = position;
		IEntity vehicle = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters);
		if (!vehicle)
			return null;

		WADE_RF_Unit unit = new WADE_RF_Unit();
		unit.m_sLabel = label;
		unit.m_Vehicle = vehicle;
		unit.m_vLastPos = position;
		unit.m_fLastMoved = Now();

		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		int passenger;
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (!seat || seat.IsOccupied() || !seat.IsCompartmentAccessible())
				continue;
			ECompartmentType type = seat.GetType();
			if (type == ECompartmentType.PILOT && !unit.m_Crew && !template.m_sDriver.IsEmpty())
			{
				unit.m_Crew = SpawnGroup(m_sEmptyGroup, position);
				Seat(seat, template.m_sDriver, unit.m_Crew);
			}
			else if (type == ECompartmentType.TURRET && !unit.m_Gunner && !template.m_sGunner.IsEmpty())
			{
				unit.m_Gunner = SpawnGroup(m_sEmptyGroup, position);
				IEntity gunner = Seat(seat, template.m_sGunner, unit.m_Gunner);
				if (gunner)
				{
					SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(gunner.FindComponent(SCR_AICombatComponent));
					if (combat)
						combat.GC_KeepSpawnedGunnerSeated();
				}
			}
			else if (type == ECompartmentType.CARGO && template.m_aPassengers && passenger < template.m_aPassengers.Count())
			{
				if (!unit.m_Squad)
					unit.m_Squad = SpawnGroup(m_sEmptyGroup, position);
				Seat(seat, template.m_aPassengers[passenger], unit.m_Squad);
				passenger++;
			}
		}
		if (unit.m_Crew)
			unit.m_iCrewSeen = unit.m_Crew.GetAgentsCount();
		if (unit.m_Gunner)
			unit.m_iGunnerSeen = unit.m_Gunner.GetAgentsCount();
		if (unit.m_Squad)
			unit.m_iSquadSeen = unit.m_Squad.GetAgentsCount();
		int squad;
		if (unit.m_Squad)
			squad = unit.m_Squad.GetAgentsCount();
		PrintFormat("WADE_RF | %1 spawned at %2 with driver %3, gunner %4, %5 riders", label, position, unit.m_Crew != null, unit.m_Gunner != null, squad);
		return unit;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity Seat(BaseCompartmentSlot seat, ResourceName character, SCR_AIGroup group)
	{
		if (!group || character.IsEmpty())
			return null;
		AIGroup target = group;
		return seat.SpawnCharacterInCompartment(character, target);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup SpawnGroup(ResourceName prefab, vector position)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[3] = position;
		return SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint SpawnWaypoint(ResourceName prefab, vector position)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[3] = position;
		return AIWaypoint.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveOrder(SCR_AIGroup group, ResourceName prefab, vector position)
	{
		AIWaypoint waypoint = SpawnWaypoint(prefab, position);
		if (waypoint)
			group.AddWaypoint(waypoint);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity ReplaceOrder(SCR_AIGroup group, IEntity old, ResourceName prefab, vector position)
	{
		AIWaypoint waypoint = SpawnWaypoint(prefab, position);
		if (!waypoint)
			return old;
		ClearOrders(group);
		group.AddWaypoint(waypoint);
		if (old)
			SCR_EntityHelper.DeleteEntityAndChildren(old);
		return waypoint;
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
	//! Gets every member out of the vehicle they ride in, and stops the group boarding it again.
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

	//================================================================================================
	// Helpers
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void CollectPlayers(notnull array<IEntity> players)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> ids = {};
		playerManager.GetPlayers(ids);
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(id));
			if (!character || !IsAlive(character))
				continue;
			Faction faction = character.GetFaction();
			if (!faction || faction.GetFactionKey() != m_sPlayerFaction)
				continue;
			players.Insert(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsAlive(IEntity entity)
	{
		if (!entity)
			return false;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entity);
		return !damage || damage.GetState() != EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity AnyNear(array<IEntity> entities, vector position, float range)
	{
		foreach (IEntity entity : entities)
		{
			if (vector.DistanceXZ(entity.GetOrigin(), position) <= range)
				return entity;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity Nearest(array<IEntity> entities, vector position)
	{
		IEntity best;
		float bestDistance = float.MAX;
		foreach (IEntity entity : entities)
		{
			float distance = vector.DistanceXZ(entity.GetOrigin(), position);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				best = entity;
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected static float NearestDistance(array<IEntity> entities, vector position)
	{
		IEntity nearest = Nearest(entities, position);
		if (!nearest)
			return float.MAX;
		return vector.DistanceXZ(nearest.GetOrigin(), position);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector GroupPosition(AIGroup group)
	{
		if (!group)
			return vector.Zero;
		AIAgent leader = group.GetLeaderAgent();
		if (leader && leader.GetControlledEntity())
			return leader.GetControlledEntity().GetOrigin();
		return group.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool InCombat(AIGroup group)
	{
		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
		return info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsStopped(IEntity vehicle)
	{
		Physics physics = vehicle.GetPhysics();
		return !physics || physics.GetVelocity().Length() < 1;
	}

	//------------------------------------------------------------------------------------------------
	protected static void SetHandBrake(IEntity vehicle, bool on)
	{
		if (!vehicle)
			return;
		CarControllerComponent controller = CarControllerComponent.Cast(vehicle.FindComponent(CarControllerComponent));
		if (controller)
			controller.SetPersistentHandBrake(on);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector Ground(vector position)
	{
		position[1] = GetGame().GetWorld().GetSurfaceY(position[0], position[2]);
		return position;
	}

	//------------------------------------------------------------------------------------------------
	protected static vector Scatter(vector position, float radius)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = Math.RandomFloat(0, radius);
		return Ground(position + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance));
	}

	//------------------------------------------------------------------------------------------------
	protected static vector Standoff(vector from, vector target, float standoff)
	{
		vector offset = from - target;
		offset[1] = 0;
		float distance = offset.Length();
		if (distance <= standoff || distance < 1)
			return from;
		return target + offset * (standoff / distance);
	}

	//------------------------------------------------------------------------------------------------
	//! Reads "X Z" (or "X Y Z") world coordinates.
	protected static bool ParsePoint(string text, out vector point)
	{
		array<string> parts = {};
		text.Split(" ", parts, true);
		if (parts.Count() == 2)
		{
			point = Vector(parts[0].ToFloat(), 0, parts[1].ToFloat());
			return true;
		}
		if (parts.Count() == 3)
		{
			point = Vector(parts[0].ToFloat(), parts[1].ToFloat(), parts[2].ToFloat());
			return true;
		}
		return false;
	}
}

//! Red Fox: passes once the director has reached a state, such as cleared_A, officer_D, officer_dead,
//! intel_taken or intel_home. Read-only.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox state")]
class WADE_RF_StateCondition : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "State set by the Red Fox director.")]
	string m_sState;

	[Attribute("0", UIWidgets.CheckBox, "Pass while the state has NOT been reached.")]
	bool m_bInvert;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sState.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		bool reached = WADE_RF_DirectorScript.HasState(m_sState);
		if (m_bInvert)
			return !reached;
		return reached;
	}
}
