[ComponentEditorProps(category: "GC Missions/Lovely Stroll", description: "Picks the area, the start and the enemy of Lovely Stroll for each match.")]
class GEORGE_IM_SetupComponentClass : GC_LobbySetupGateComponentClass
{
}

//! Before slotting it picks one of the areas and a start, and places the platoon, map markers, boundary and briefing.
//! When the match starts it brings in the enemy.
class GEORGE_IM_SetupComponent : GC_LobbySetupGateComponent
{
	[Attribute("GC_CAF", UIWidgets.EditBox, "Faction of the players.")]
	protected FactionKey m_sPlayers;

	[Attribute("0", UIWidgets.EditBox, "Area to use, counted from 1. Zero picks one at random for each match.", params: "0 100")]
	protected int m_iArea;

	[Attribute("", UIWidgets.Object, "Areas to choose from.")]
	protected ref array<ref GEORGE_IM_Area> m_aAreas;

	[Attribute("", UIWidgets.ResourceAssignArray, "Groups of the platoon, headquarters first.", "et")]
	protected ref array<ResourceName> m_aPlatoon;

	[Attribute("", UIWidgets.Object, "Vehicles for the platoon, one set of which is used.")]
	protected ref array<ref GEORGE_IM_MotorPool> m_aMotorPools;

	[Attribute("", UIWidgets.EditBox, "Names of the area entities, one for each objective.")]
	protected ref array<string> m_aAreaEntities;

	[Attribute("", UIWidgets.EditBox, "Code names of the objectives.")]
	protected ref array<string> m_aCodeNames;

	[Attribute("", UIWidgets.EditBox, "Name of the mission boundary.")]
	protected string m_sBoundary;

	[Attribute("150", UIWidgets.EditBox, "Radius of an objective in meters.", params: "20 500")]
	protected float m_fObjectiveRadius;

	[Attribute("0", UIWidgets.EditBox, "Seconds to take an objective, the same as in the mission conditions. Shows the capture icons. Zero shows none.", params: "0 86400")]
	protected float m_fCaptureSeconds;

	[Attribute("RHS_AFRF", UIWidgets.EditBox, "Faction that holds the objectives.")]
	protected FactionKey m_sDefenders;

	[Attribute("11", UIWidgets.EditBox, "Radius of the clearing for the start in meters. Down to half of that is taken if there is none.", params: "4 60")]
	protected float m_fClearing;

	[Attribute("5", UIWidgets.EditBox, "Groups that stand side by side at the start.", params: "1 10")]
	protected int m_iGroupsPerRow;

	[Attribute("900", UIWidgets.EditBox, "Shortest way from the start to any objective in meters.", params: "300 3000")]
	protected float m_fMinStart;

	[Attribute("1300", UIWidgets.EditBox, "Longest way from the start to the nearest objective in meters.", params: "300 3000")]
	protected float m_fMaxStart;

	[Attribute("", UIWidgets.Object, "Trench systems for objectives without a town. Leave empty for none.")]
	protected ref GEORGE_IM_FobConfig m_Fobs;

	[Attribute("", UIWidgets.Object, "The Russian side.")]
	protected ref GEORGE_IM_EnemyConfig m_Enemy;

	[Attribute("", UIWidgets.Object, "What the random events are made of. Which ones happen is drawn by the mission events of the lobby manager.")]
	protected ref GEORGE_IM_EventConfig m_Events;

	[Attribute("", UIWidgets.Object, "Vehicles that come with every group of soldiers who return. Leave empty for none.")]
	protected ref GEORGE_IM_MotorPool m_Support;

	[Attribute("", UIWidgets.Object, "What the briefing says.")]
	protected ref GEORGE_IM_BriefingConfig m_Briefing;

	protected static const ResourceName ICONS = "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset";
	protected static const ResourceName ICONS_GLOW = "{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset";
	protected static const ResourceName BLUFOR_SYMBOLS = "{1228936E5DB30403}UI/Textures/GroupManagement/FlagIcons/GroupFlagsBlufor.imageset";
	protected static const ResourceName OPFOR_SYMBOLS = "{7CD99D22C7AE8195}UI/Textures/GroupManagement/FlagIcons/GroupFlagsOpfor.imageset";
	protected static const float SYMBOL_SIZE = 40;
	//! Bringing in soldiers takes many small steps. Everything else is looked at once a second.
	protected static const int ARRIVING_MS = 250;
	protected static const int QUIET_MS = 1000;
	//! How long nobody of the platoon may be alive until the match is lost.
	protected static const float LOST_SECONDS = 20;

	//! A new body and the phase of the match need a moment before the icons can be shown.
	protected static const int HUD_DELAY_MS = 250;
	protected static const int HUD_TRIES = 12;
	//! A little less than a tick, so that no tick is skipped.
	protected static const float CAPTURE_SECONDS = 0.9;
	//! Each objective takes this many steps of the replicated number.
	protected static const int CAPTURE_STEP = 128;

	//! Percent of every objective that the platoon holds, packed into one number.
	[RplProp(onRplName: "OnCapturesChanged")]
	protected int m_iCaptures;

	protected float m_fNextCapture;
	protected int m_iHudTries;
	protected SCR_PlayerController m_LocalController;

	protected ref array<ref GEORGE_IM_CaptureCounter> m_aCaptures = {};
	protected ref GEORGE_IM_CaptureHud m_Hud;
	protected GC_LobbyManager m_Manager;
	protected ref array<GEORGE_IM_Town> m_aTowns = {};
	protected ref array<vector> m_aCenters = {};
	//! What each objective is called. The bases, or null for towns, are in the same order.
	protected ref array<string> m_aNames = {};
	protected ref array<ref GEORGE_IM_Fob> m_aFobs = {};
	protected ref GEORGE_IM_EnemyForce m_Force;
	protected ref GEORGE_IM_LostWeapons m_LostWeapons = new GEORGE_IM_LostWeapons();
	protected ref GEORGE_IM_Director m_Director;
	protected vector m_vStart;
	protected bool m_bReady;
	protected bool m_bPlatoonSeen;
	protected float m_fEmptySince = -1;

	//------------------------------------------------------------------------------------------------
	static GEORGE_IM_SetupComponent GetActive()
	{
		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		if (!mode)
			return null;

		return GEORGE_IM_SetupComponent.Cast(mode.FindComponent(GEORGE_IM_SetupComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool IsLobbySetupReady()
	{
		return m_bReady;
	}

	//------------------------------------------------------------------------------------------------
	bool HasEnemyLost(float share)
	{
		return m_Force && m_Force.IsComplete() && m_Force.CountKilled() >= share * m_Force.CountSoldiers();
	}

	//------------------------------------------------------------------------------------------------
	GEORGE_IM_Director GetDirector()
	{
		return m_Director;
	}

	//------------------------------------------------------------------------------------------------
	bool ExecuteEvent(GEORGE_IM_EEventOrder order)
	{
		if (!m_Director)
			return false;

		if (order == GEORGE_IM_EEventOrder.BRING_SUPPORT_VEHICLES)
			return PlaceSupport();

		array<IEntity> players = {};
		GEORGE_IM_Tools.CollectPlayers(m_sPlayers, players);
		bool done = m_Director.Execute(order, players);
		PrintFormat("GEORGE_IM | Event %1: %2", typename.EnumToString(GEORGE_IM_EEventOrder, order), done);
		if (done && order == GEORGE_IM_EEventOrder.START_COMMANDER)
			MarkCommander();

		return done;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the platoon where the commander set out. The marker does not follow.
	protected void MarkCommander()
	{
		array<string> platoon = {m_sPlayers};
		GC_BriefingMarker marker = new GC_BriefingMarker();
		marker.Set("IM_Marker_Commander", ICONS, ICONS_GLOW, "circle-2", m_Director.GetCommanderPlace(), 0, true, 60, 36, "Russian commander, last seen here", platoon, SCR_EGameModeState.PREGAME, false, true, Color.RED);
		m_Manager.UpsertBriefingMarker(marker);
	}

	//------------------------------------------------------------------------------------------------
	bool IsPlatoonLost()
	{
		return m_fEmptySince >= 0 && GEORGE_IM_Tools.Now() - m_fEmptySince > LOST_SECONDS;
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		// Everyone with a screen shows the icons.
		if (!SCR_Global.IsEditMode() && m_fCaptureSeconds > 0 && RplSession.Mode() != RplMode.Dedicated && GC_LobbyGameMode.GetGameMode() == GetOwner())
			GetGame().GetCallqueue().CallLater(BindHud, HUD_DELAY_MS, false);

		if (SCR_Global.IsEditMode() || !Replication.IsServer() || GC_LobbyGameMode.GetGameMode() != GetOwner())
			return;

		// Groups that players can join have to wait until the world is up.
		GetGame().GetCallqueue().CallLater(SetUp, 100, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetUp()
	{
		m_Manager = GC_LobbyManager.GetManager();
		if (!m_Manager || !m_aAreas || m_aAreas.IsEmpty() || !m_aPlatoon || m_aPlatoon.IsEmpty() || !m_Enemy || !m_Enemy.IsValid() || !m_Briefing)
		{
			Print("GEORGE_IM | Settings are incomplete. The mission cannot start.", LogLevel.ERROR);
			return;
		}

		array<int> order = {};
		foreach (int index, GEORGE_IM_Area area : m_aAreas)
		{
			if (m_iArea != 0 && m_iArea != index + 1)
				continue;

			order.Insert(index);
			order.SwapItems(order.Count() - 1, Math.RandomInt(0, order.Count()));
		}

		foreach (int index : order)
		{
			vector start;
			if (!ReadArea(m_aAreas[index]) || !FindStart(start))
			{
				PrintFormat("GEORGE_IM | No start found for area %1", m_aAreas[index].m_sName, level: LogLevel.WARNING);
				continue;
			}

			m_vStart = start;
			m_bReady = Publish(start);
			PrintFormat("GEORGE_IM | Area %1, start %2, ready: %3", m_aAreas[index].m_sName, start, m_bReady);
			return;
		}

		Print("GEORGE_IM | No area could be used. The mission cannot start.", LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the towns in random order, so that the code names move around as well.
	protected bool ReadArea(GEORGE_IM_Area area)
	{
		m_aTowns.Clear();
		m_aCenters.Clear();
		m_aNames.Clear();
		m_aFobs.Clear();
		if (!area.m_aTowns || area.m_aTowns.Count() != m_aAreaEntities.Count() || area.m_aTowns.Count() != m_aCodeNames.Count())
			return false;

		foreach (GEORGE_IM_Town town : area.m_aTowns)
		{
			m_aTowns.Insert(town);
			m_aTowns.SwapItems(m_aTowns.Count() - 1, Math.RandomInt(0, m_aTowns.Count()));
		}

		foreach (GEORGE_IM_Town town : m_aTowns)
		{
			m_aCenters.Insert(GEORGE_IM_Tools.Ground(town.m_vCenter));
			m_aNames.Insert(town.m_sName);
			m_aFobs.Insert(null);
		}

		if (m_Fobs && m_Fobs.m_aLayouts && !m_Fobs.m_aLayouts.IsEmpty())
			PlanFobs();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Places without a town get a trench system. Now and then one in open country takes the place of a town as well.
	protected void PlanFobs()
	{
		int found;
		int offset = Math.RandomInt(0, m_Fobs.m_aLayouts.Count());
		foreach (int i, GEORGE_IM_Town town : m_aTowns)
		{
			if (!town.m_bOpen)
				continue;

			vector site;
			if (!GEORGE_IM_Fob.FindSite(m_aCenters[i], m_Fobs.m_fReach, OtherCenters(i), 600, 5000, null, site))
				continue;

			AddFob(i, site, "trenches near " + town.m_sName, offset + found);
			found++;
		}

		if (found == 0 && Math.RandomFloat01() < m_Fobs.m_fChance)
		{
			array<vector> towns = {};
			foreach (GEORGE_IM_Area area : m_aAreas)
			{
				foreach (GEORGE_IM_Town place : area.m_aTowns)
					towns.Insert(place.m_vCenter);
			}

			foreach (int i, GEORGE_IM_Town town : m_aTowns)
			{
				if (town.m_bFixed)
					continue;

				array<vector> others = OtherCenters(i);
				vector middle = vector.Zero;
				foreach (vector other : others)
					middle += other;

				middle = middle * (1.0 / others.Count());
				vector site;
				if (!GEORGE_IM_Fob.FindSite(middle, m_Fobs.m_fSpread, others, m_Fobs.m_fApart, m_Fobs.m_fSpread, towns, site))
					continue;

				int east = site[0] / 100;
				int north = site[2] / 100;
				AddFob(i, site, string.Format("trenches at grid %1 %2", east.ToString(3), north.ToString(3)), offset);
				found++;
				break;
			}
		}

		PrintFormat("GEORGE_IM | Trench systems: %1", found);
	}

	//------------------------------------------------------------------------------------------------
	protected array<vector> OtherCenters(int excluded)
	{
		array<vector> others = {};
		foreach (int index, vector center : m_aCenters)
		{
			if (index != excluded)
				others.Insert(center);
		}

		return others;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddFob(int index, vector site, string name, int layout)
	{
		m_aCenters[index] = site;
		m_aNames[index] = name;
		m_aFobs[index] = new GEORGE_IM_Fob(m_Fobs.m_aLayouts[layout % m_Fobs.m_aLayouts.Count()], site);
		PrintFormat("GEORGE_IM | %1 (%2) at %3", name, m_aFobs[index].m_Layout.m_sName, site);
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetMiddle()
	{
		vector sum;
		foreach (vector center : m_aCenters)
			sum += center;

		return GEORGE_IM_Tools.Ground(sum * (1.0 / m_aCenters.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Open ground for everyone, away from every objective. Smaller clearings are taken if there is no large one.
	protected bool FindStart(out vector start)
	{
		array<float> clearings = {m_fClearing, m_fClearing * 0.75, m_fClearing * 0.5};
		foreach (float clear : clearings)
		{
			for (int attempt = 0; attempt < 150; attempt++)
			{
				vector candidate = GEORGE_IM_Tools.Around(m_aCenters.GetRandomElement(), m_fMinStart, m_fMaxStart);
				if (!IsFarEnough(candidate) || GEORGE_IM_Tools.IsWater(candidate) || GEORGE_IM_Tools.Steepness(candidate, 15) > 0.18)
					continue;

				vector clearing;
				if (!SCR_WorldTools.FindEmptyTerrainPosition(clearing, candidate, 45, clear, 3))
					continue;

				candidate = GEORGE_IM_Tools.Ground(clearing);
				if (!IsFarEnough(candidate) || GEORGE_IM_Tools.IsWater(candidate) || GEORGE_IM_Tools.Steepness(candidate, 15) > 0.22)
					continue;

				start = candidate;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFarEnough(vector place)
	{
		if (place[0] < 300 || place[2] < 300 || place[0] > 15000 || place[2] > 15000)
			return false;

		foreach (vector center : m_aCenters)
		{
			if (vector.DistanceXZ(place, center) < m_fMinStart)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Publish(vector start)
	{
		foreach (int index, string name : m_aAreaEntities)
		{
			GC_RadiusAreaEntity area = GC_RadiusAreaEntity.Cast(GetOwner().GetWorld().FindEntityByName(name));
			if (!area || !area.SetRadius(m_fObjectiveRadius))
			{
				PrintFormat("GEORGE_IM | Area entity missing: %1", name, level: LogLevel.ERROR);
				return false;
			}

			area.SetOrigin(m_aCenters[index]);
			area.Update();
		}

		foreach (int number, GEORGE_IM_Fob fob : m_aFobs)
		{
			// The front looks toward the platoon, but not exactly.
			if (fob && !fob.Build(GEORGE_IM_Tools.Heading(m_aCenters[number], start) + Math.RandomFloat(-45, 45)))
				return false;
		}

		if (!PlacePlatoon(start) || !PlaceBoundary(start))
			return false;

		string vehicles = PlaceVehicles(start);
		SetEnvironment();
		return PublishMarkers(start) && PublishBriefing(vehicles);
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlacePlatoon(vector start)
	{
		vector middle = GetMiddle();
		float heading = GEORGE_IM_Tools.Heading(start, middle);
		vector forward = vector.FromYaw(heading);
		vector right = vector.FromYaw(heading + 90);
		foreach (int index, ResourceName prefab : m_aPlatoon)
		{
			// The groups stand side by side in files, facing the objectives.
			int row = index / m_iGroupsPerRow;
			int column = index - row * m_iGroupsPerRow;
			int width = Math.Min(m_iGroupsPerRow, m_aPlatoon.Count() - row * m_iGroupsPerRow);
			vector place = start + forward * (9 - 20.0 * row) + right * (4.0 * column - 2.0 * (width - 1));
			SCR_AIGroup group = SCR_AIGroup.Cast(GEORGE_IM_Tools.Spawn(prefab, GEORGE_IM_Tools.Ground(place), heading));
			if (!group || !m_Manager.GetRegisteredGroups().Contains(group) || m_Manager.GetSlotsForGroup(group).IsEmpty())
			{
				PrintFormat("GEORGE_IM | Group could not be placed: %1", prefab, level: LogLevel.ERROR);
				return false;
			}

			AIFormationComponent formation = AIFormationComponent.Cast(group.FindComponent(AIFormationComponent));
			if (formation)
				formation.SetFormation("File");
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Returns how the briefing describes the vehicles.
	protected string PlaceVehicles(vector start)
	{
		if (!m_aMotorPools || m_aMotorPools.IsEmpty())
			return string.Empty;

		GEORGE_IM_MotorPool pool = m_aMotorPools.GetRandomElement();
		int placed = PlacePool(pool, start);
		if (placed < pool.m_aVehicles.Count())
			PrintFormat("GEORGE_IM | Only %1 of %2 vehicles found a place", placed, pool.m_aVehicles.Count(), level: LogLevel.WARNING);

		if (placed == 0)
			return string.Empty;

		return pool.m_sName;
	}

	//------------------------------------------------------------------------------------------------
	//! Parks the vehicles behind the groups. Returns how many found a place.
	protected int PlacePool(notnull GEORGE_IM_MotorPool pool, vector start)
	{
		float heading = GEORGE_IM_Tools.Heading(start, GetMiddle());
		int rows = (m_aPlatoon.Count() + m_iGroupsPerRow - 1) / m_iGroupsPerRow;
		vector behind = start - vector.FromYaw(heading) * (10.0 + 20.0 * rows);
		array<vector> taken = {start};
		int placed;
		foreach (ResourceName prefab : pool.m_aVehicles)
		{
			vector place;
			if (!GEORGE_IM_Tools.FindPlace(behind, 0, 25, 5, taken, place) && !GEORGE_IM_Tools.FindPlace(behind, 0, 90, 4.5, taken, place, 150) && !GEORGE_IM_Tools.FindPlace(behind, 0, 220, 4.5, taken, place, 250))
				continue;

			IEntity vehicle = GEORGE_IM_Tools.Spawn(prefab, place + "0 0.3 0", heading);
			if (!vehicle)
				continue;

			GEORGE_IM_Tools.SetHandBrake(vehicle, true);
			placed++;
		}

		return placed;
	}

	//------------------------------------------------------------------------------------------------
	//! Fresh vehicles at the start for soldiers who return.
	bool PlaceSupport()
	{
		if (!m_Support || !m_Director)
			return false;

		int placed = PlacePool(m_Support, m_vStart);
		PrintFormat("GEORGE_IM | Support vehicles at the start: %1 of %2", placed, m_Support.m_aVehicles.Count());
		return placed > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Russian vehicles with squads attack one objective, counted from 1.
	bool AttackObjective(int objective, notnull array<ResourceName> vehicles)
	{
		if (!m_Director)
			return false;

		array<IEntity> players = {};
		GEORGE_IM_Tools.CollectPlayers(m_sPlayers, players);
		return m_Director.Attack(objective - 1, vehicles, players);
	}

	//------------------------------------------------------------------------------------------------
	//! A circle around the objectives and the start.
	protected bool PlaceBoundary(vector start)
	{
		GC_AOLimitEntity boundary = GC_AOLimitEntity.Cast(GetOwner().GetWorld().FindEntityByName(m_sBoundary));
		if (!boundary)
		{
			PrintFormat("GEORGE_IM | Boundary missing: %1", m_sBoundary, level: LogLevel.ERROR);
			return false;
		}

		vector middle = GetMiddle();
		float radius = vector.DistanceXZ(middle, start) + 200;
		foreach (vector center : m_aCenters)
			radius = Math.Max(radius, vector.DistanceXZ(middle, center) + 500);

		array<vector> points = {};
		for (int i = 0; i < 32; i++)
		{
			float angle = Math.PI2 * i / 32;
			points.Insert(Vector(middle[0] + Math.Cos(angle) * radius, 0, middle[2] + Math.Sin(angle) * radius));
		}

		GC_MapShapeComponent shape = GC_MapShapeComponent.Cast(boundary.FindComponent(GC_MapShapeComponent));
		if (!shape || !boundary.SetPolygon(points, false, "") || !boundary.SetEnabled(true) || !shape.SetEnabled(true))
		{
			Print("GEORGE_IM | Boundary could not be set", LogLevel.ERROR);
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A random summer day between sunrise and late afternoon, with random weather.
	protected void SetEnvironment()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (!world)
			return;

		TimeAndWeatherManagerEntity weather = world.GetTimeAndWeatherManager();
		if (!weather)
			return;

		weather.SetDate(2025, Math.RandomIntInclusive(5, 9), Math.RandomIntInclusive(1, 28), true);
		float sunrise, sunset;
		if (!weather.GetSunriseHour(sunrise) || !weather.GetSunsetHour(sunset) || sunset - sunrise < 6)
		{
			sunrise = 6;
			sunset = 20;
		}

		weather.SetTimeOfTheDay(Math.RandomFloat(sunrise, sunset - 3), true);
		array<ref WeatherState> states = {};
		weather.GetWeatherStatesList(states);
		if (states.IsEmpty())
			return;

		WeatherState state = states.GetRandomElement();
		if (state)
			weather.ForceWeatherTo(false, state.GetStateName());
	}

	//------------------------------------------------------------------------------------------------
	protected bool PublishMarkers(vector start)
	{
		foreach (int index, vector center : m_aCenters)
		{
			// Only one of the two images carries the text, or the lines would overlap.
			string areaLabel = string.Format("OBJ %1 (%2)", m_aCodeNames[index], m_aNames[index]);
			if (!m_Briefing.m_sEnemyLabel.IsEmpty())
				areaLabel = string.Empty;

			GC_BriefingMarker marker = new GC_BriefingMarker();
			marker.Set("IM_Marker_" + (index + 1).ToString(), ICONS, ICONS_GLOW, "circle-2", center, 0, true, m_fObjectiveRadius, 44,
				areaLabel, {m_sPlayers}, SCR_EGameModeState.PREGAME, false, true, Color.BLACK);
			if (!m_Manager.UpsertBriefingMarker(marker))
				return false;

			if (!m_Briefing.m_sEnemyLabel.IsEmpty() && !PublishSymbol("IM_Marker_Enemy_" + (index + 1).ToString(), OPFOR_SYMBOLS, m_Briefing.m_sEnemySymbol, center, 0, string.Format("OBJ %1: %2", m_aCodeNames[index], m_Briefing.m_sEnemyLabel)))
				return false;
		}

		string startLabel = "Start";
		if (!m_Briefing.m_sOwnLabel.IsEmpty())
			startLabel = string.Empty;

		GC_BriefingMarker home = new GC_BriefingMarker();
		home.Set("IM_Marker_Start", ICONS, ICONS_GLOW, "circle-2", start, 0, true, 60, 36, startLabel, {m_sPlayers}, SCR_EGameModeState.PREGAME, false, true, Color.BLACK);
		if (!m_Manager.UpsertBriefingMarker(home))
			return false;

		vector middle = GetMiddle();
		if (!m_Briefing.m_sPatrolLabel.IsEmpty() && !PublishSymbol("IM_Marker_Patrols", OPFOR_SYMBOLS, m_Briefing.m_sEnemySymbol, middle, 0, m_Briefing.m_sPatrolLabel))
			return false;

		if (m_Briefing.m_sOwnLabel.IsEmpty())
			return true;

		// The main attack leads from the start toward the objectives. The arrow on the image points to the right.
		GC_BriefingMarker attack = new GC_BriefingMarker();
		attack.Set("IM_Marker_Attack", ICONS, ICONS_GLOW, "direction-of-attack-main", vector.Lerp(start, middle, 0.25), GEORGE_IM_Tools.Heading(start, middle) - 90, false, 64, 64, "", {m_sPlayers}, SCR_EGameModeState.PREGAME, false, true, Color.BLUE);
		return PublishSymbol("IM_Marker_Own", BLUFOR_SYMBOLS, m_Briefing.m_sOwnSymbol, start, 0, m_Briefing.m_sOwnLabel) && m_Manager.UpsertBriefingMarker(attack);
	}

	//------------------------------------------------------------------------------------------------
	//! A NATO unit symbol that keeps its size on the map.
	protected bool PublishSymbol(string name, ResourceName symbols, string symbol, vector place, float rotation, string label)
	{
		GC_BriefingMarker marker = new GC_BriefingMarker();
		marker.Set(name, symbols, string.Empty, symbol, place, rotation, false, SYMBOL_SIZE, SYMBOL_SIZE, label, {m_sPlayers}, SCR_EGameModeState.PREGAME, false, true, Color.WHITE);
		return m_Manager.UpsertBriefingMarker(marker);
	}

	//------------------------------------------------------------------------------------------------
	protected bool PublishBriefing(string vehicles)
	{
		array<string> listed = {};
		foreach (int index, string name : m_aNames)
			listed.Insert(string.Format("<marker name=\"IM_Marker_%1\">OBJ %2 (%3)</marker>", index + 1, m_aCodeNames[index], name));

		string objectives = string.Format("%1, %2 and %3", listed[0], listed[1], listed[2]);
		string support = m_Briefing.m_sSupport;
		if (!vehicles.IsEmpty())
			support += string.Format("<br/><br/>Parked at the start: %1.", vehicles);

		array<string> everyone = {};
		array<string> platoon = {m_sPlayers};
		SCR_EGameModeState always = SCR_EGameModeState.PREGAME;
		return m_Manager.SetBriefing(0, "Summary", string.Format("%1 attacks three Russian-held places in Chernarus: %2, %3 and %4.", m_Briefing.m_sAttacker, m_aNames[0], m_aNames[1], m_aNames[2]), everyone, always, false, true, GC_EBriefingAudience.LISTED_AND_UNASSIGNED)
			&& m_Manager.SetBriefing(1, "1. Situation", string.Format("<b>Enemy</b><br/>%1<br/><br/><b>Friendly</b><br/>%2", m_Briefing.m_sEnemy, m_Briefing.m_sFriendly), platoon, always)
			&& m_Manager.SetBriefing(2, "2. Mission", string.Format("<p>%1 will seize %2, in any order, and hold them to end the Russian grip on the area.</p><br/>An objective is ours once we have outnumbered the enemy on it for five minutes. They can take it back the same way.<br/><br/>The mission also succeeds once 80 percent of the Russian force has been killed.", m_Briefing.m_sAttacker, objectives), platoon, always)
			&& m_Manager.SetBriefing(3, "3. Execution", m_Briefing.m_sExecution, platoon, always)
			&& m_Manager.SetBriefing(4, "4. Service and Support", support, platoon, always)
			&& m_Manager.SetBriefing(5, "5. Command and Signal", m_Briefing.m_sComsig, platoon, always)
			&& m_Manager.SetBriefing(10, "Mission Notes", m_Briefing.m_sNotes, platoon, always);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStateChanged(SCR_EGameModeState state)
	{
		super.OnGameStateChanged(state);
		QueueHud();
		if (!Replication.IsServer() || !m_bReady)
			return;

		if (state == SCR_EGameModeState.GAME)
			StartEnemy();
		else
			StopEnemy();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartEnemy()
	{
		if (m_Force)
			return;

		m_Force = new GEORGE_IM_EnemyForce(m_Enemy, m_aCenters, m_aFobs, m_vStart, m_sPlayers);
		m_Director = new GEORGE_IM_Director(m_Events, m_Enemy, m_Force, m_aCenters, m_fObjectiveRadius);
		GetGame().GetCallqueue().CallLater(Tick, ARRIVING_MS, false);
		StartCaptures();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartCaptures()
	{
		if (m_fCaptureSeconds <= 0)
			return;

		m_aCaptures.Clear();
		foreach (string name : m_aAreaEntities)
			m_aCaptures.Insert(new GEORGE_IM_CaptureCounter(GC_RadiusAreaEntity.Cast(GetOwner().GetWorld().FindEntityByName(name)), m_fCaptureSeconds));

		m_fNextCapture = GEORGE_IM_Tools.Now() + CAPTURE_SECONDS;
	}

	//------------------------------------------------------------------------------------------------
	//! The mission conditions decide. The icon follows them if it is a moment behind.
	void MarkTaken(int objective)
	{
		if (m_aCaptures.IsIndexValid(objective))
			m_aCaptures[objective].MarkTaken();
	}

	//------------------------------------------------------------------------------------------------
	protected void SampleCaptures(notnull array<IEntity> players)
	{
		m_fNextCapture = GEORGE_IM_Tools.Now() + CAPTURE_SECONDS;
		int packed;
		int step = 1;
		foreach (GEORGE_IM_CaptureCounter capture : m_aCaptures)
		{
			// The conditions count one second for each check as well, however late it is.
			capture.Update(players, m_Force.GetSoldiers(), 1);
			int percent = Math.Floor(capture.GetShare() * 100);
			packed += Math.ClampInt(percent, 0, 100) * step;
			step *= CAPTURE_STEP;
		}

		if (packed == m_iCaptures)
			return;

		m_iCaptures = packed;
		Replication.BumpMe();
		OnCapturesChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the platoon one short line under the capture icons.
	bool ShowNote(string text)
	{
		if (!Replication.IsServer() || text.IsEmpty())
			return false;

		Rpc(RpcDo_ShowNote, text);
		RpcDo_ShowNote(text);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_ShowNote(string text)
	{
		if (m_Hud)
			m_Hud.SetNote(text);
	}

	//------------------------------------------------------------------------------------------------
	//! On every machine with a screen. Waits for the player, then listens for a new body instead of asking for it.
	protected void BindHud()
	{
		m_LocalController = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!m_LocalController)
		{
			GetGame().GetCallqueue().CallLater(BindHud, HUD_DELAY_MS, false);
			return;
		}

		m_Hud = new GEORGE_IM_CaptureHud();
		m_LocalController.m_OnControlledEntityChanged.Insert(OnBodyChanged);
		QueueHud();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBodyChanged(IEntity from, IEntity to)
	{
		QueueHud();
	}

	//------------------------------------------------------------------------------------------------
	//! Runs on clients when a new number arrives. The server calls it itself for a player who hosts.
	protected void OnCapturesChanged()
	{
		if (m_Hud)
			UpdateHud();
	}

	//------------------------------------------------------------------------------------------------
	protected void QueueHud()
	{
		if (!m_Hud)
			return;

		m_iHudTries = HUD_TRIES;
		GetGame().GetCallqueue().Remove(UpdateHud);
		GetGame().GetCallqueue().CallLater(UpdateHud, HUD_DELAY_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Only a living soldier of the platoon sees the icons, and only during the match.
	protected void UpdateHud()
	{
		if (!m_Hud)
			return;

		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!mode || mode.GetState() != SCR_EGameModeState.GAME || !character || character.GetFactionKey() != m_sPlayers || !GEORGE_IM_Tools.IsAlive(character))
		{
			m_Hud.Close();
			RetryHud();
			return;
		}

		array<int> percent = {};
		int packed = m_iCaptures;
		for (int i = 0; i < m_aAreaEntities.Count(); i++)
		{
			int rest = packed / CAPTURE_STEP;
			percent.Insert(packed - rest * CAPTURE_STEP);
			packed = rest;
		}

		if (!m_Hud.Update(percent, m_aCodeNames))
			RetryHud();
	}

	//------------------------------------------------------------------------------------------------
	//! A new body can take a while to get its side. After a few looks only the next event counts.
	protected void RetryHud()
	{
		if (m_iHudTries <= 0)
			return;

		m_iHudTries--;
		GetGame().GetCallqueue().Remove(UpdateHud);
		GetGame().GetCallqueue().CallLater(UpdateHud, HUD_DELAY_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		int next = QUIET_MS;
		if (m_Force.IsArriving())
			next = ARRIVING_MS;

		GetGame().GetCallqueue().CallLater(Tick, next, false);
		array<IEntity> players = {};
		GEORGE_IM_Tools.CollectPlayers(m_sPlayers, players);
		if (!players.IsEmpty())
		{
			m_bPlatoonSeen = true;
			m_fEmptySince = -1;
		}
		else if (m_bPlatoonSeen && m_fEmptySince < 0)
		{
			m_fEmptySince = GEORGE_IM_Tools.Now();
		}

		m_Force.Update(players);
		m_Director.Update(players);
		m_LostWeapons.Update(players);
		if (!m_aCaptures.IsEmpty() && GEORGE_IM_Tools.Now() >= m_fNextCapture)
			SampleCaptures(players);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopEnemy()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameEnd()
	{
		StopEnemy();
		super.OnGameEnd();
	}

	//------------------------------------------------------------------------------------------------
	void ~GEORGE_IM_SetupComponent()
	{
		if (m_LocalController)
			m_LocalController.m_OnControlledEntityChanged.Remove(OnBodyChanged);

		if (m_Hud)
			m_Hud.Close();

		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(SetUp);
		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().Remove(BindHud);
		GetGame().GetCallqueue().Remove(UpdateHud);
	}
}
