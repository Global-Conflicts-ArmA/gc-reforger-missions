enum WADE_ITD_EOutcome
{
	NONE,
	RESCUED,
	CAPTURED
}

enum WADE_ITD_EStage
{
	BEFORE_MATCH,
	ABOARD,
	FALLING,
	CRASHED,
	ESCAPING,
	DEFENDING,
	OVER
}

//! Into the Dust: a radio message, a task or a step of the mission that is due at some time.
class WADE_ITD_Cue
{
	float m_fTime;
	WADE_ITD_ECue m_eCue;
	FactionKey m_sFaction;
	string m_sTitle;
	string m_sText;
}

enum WADE_ITD_ECue
{
	RADIO,
	TASK,
	STEP
}

[ComponentEditorProps(category: "GC Missions/Wade", description: "Into the Dust: runs the crash, the radio calls, the rally point, the rescue convoy and the prison.")]
class WADE_ITD_DirectorComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Add to the mission's GC_LobbyGameMode. Runs on the server only. The timing follows the original mission's scripts.
class WADE_ITD_DirectorComponent : SCR_BaseGameModeComponent
{
	[Attribute("ITD_Helicopter1", UIWidgets.EditBox, "Helicopter that crashes with Delta Force aboard.")]
	protected string m_sCrashHelicopter;

	[Attribute("ITD_Helicopter2", UIWidgets.EditBox, "Helicopter that brings the Rangers.")]
	protected string m_sRangerHelicopter;

	[Attribute("ITD_Helicopter3", UIWidgets.EditBox, "Helicopter that flies over the rally point.")]
	protected string m_sGunship;

	[Attribute("", UIWidgets.ResourceNamePicker, "Door gunner of the helicopter that crashes.", "et")]
	protected ResourceName m_sCrewman;

	[Attribute("", UIWidgets.EditBox, "Names of the places where the helicopter can crash.")]
	protected ref array<string> m_aCrashSites;

	[Attribute("", UIWidgets.EditBox, "Names of the places that can become the rally point.")]
	protected ref array<string> m_aRallyPoints;

	[Attribute("", UIWidgets.EditBox, "Where the Ranger helicopter waits in the air: x y z.")]
	protected vector m_vRangerStart;

	[Attribute("ITD_Prison", UIWidgets.EditBox, "Middle of the prison.")]
	protected string m_sPrison;

	[Attribute("5.52 0 4.86", UIWidgets.EditBox, "Half the size of the prison: x y z.")]
	protected vector m_vPrisonSize;

	[Attribute("ITD_SearchArea", UIWidgets.EditBox, "Empty map shape for the area where the Americans were seen.")]
	protected string m_sSearchArea;

	[Attribute("", UIWidgets.Object, "Rescue convoy.")]
	protected ref WADE_ITD_Convoy m_Convoy;

	[Attribute("", UIWidgets.Object, "Civilian cars that drive around.")]
	protected ref array<ref WADE_ITD_Route> m_aRoutes;

	[Attribute("", UIWidgets.Object, "Parked civilian cars.")]
	protected ref array<ref WADE_ITD_ParkedCar> m_aParkedCars;

	[Attribute("", UIWidgets.ResourceNamePicker, "Night vision for the Americans in the evening.", "et")]
	protected ResourceName m_sNightVision;

	protected WADE_ITD_EStage m_eStage;
	protected WADE_ITD_EOutcome m_eOutcome;
	protected ref array<ref WADE_ITD_Cue> m_aCues = {};
	protected ref WADE_ITD_Passengers m_Delta;
	protected ref WADE_ITD_Passengers m_Rangers;
	protected WADE_ITD_FlightComponent m_Crasher;
	protected WADE_ITD_FlightComponent m_RangerFlight;
	protected WADE_ITD_FlightComponent m_GunshipFlight;
	protected WADE_ITD_ScreenComponent m_Screen;
	protected IEntity m_Gunner;
	protected vector m_vCrashSite;
	protected vector m_vRallyPoint;
	protected float m_fClock;
	protected float m_fUnloading;
	protected int m_iUnloadRounds;
	protected bool m_bEnginesOn;
	protected bool m_bRangersIn;

	protected static const int UPDATE_MS = 1000;
	//! Seconds the players get to take their seats before the helicopters go to their places.
	protected static const float BOARDING = 8;
	protected static const float BLACKOUT = 60;
	protected static const float CRASH_TIME = 62;
	protected static const float CRASH_HEIGHT = 25;
	protected static const float CRASH_HEADING = 235;
	protected static const float RANGER_HEADING = 270.5;
	protected static const float UNLOAD_SECONDS = 2;
	//! How often those who are still aboard are asked again.
	protected static const int UNLOAD_ROUNDS = 5;
	protected static const float RALLY_RADIUS = 15;
	protected static const float SEARCH_RADIUS = 65;
	protected static const float SEARCH_OFFSET = 35;
	protected static const int SEARCH_COLOR = 0xFFD96600;
	protected static const int SEARCH_FILL = 0x50D96600;
	protected static const ResourceName ICONS = "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset";
	protected static const ResourceName ICONS_GLOW = "{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset";

	//------------------------------------------------------------------------------------------------
	static WADE_ITD_DirectorComponent GetInstance()
	{
		BaseGameMode mode = GetGame().GetGameMode();
		if (!mode)
			return null;

		return WADE_ITD_DirectorComponent.Cast(mode.FindComponent(WADE_ITD_DirectorComponent));
	}

	//------------------------------------------------------------------------------------------------
	WADE_ITD_EOutcome GetOutcome()
	{
		return m_eOutcome;
	}

	//------------------------------------------------------------------------------------------------
	WADE_ITD_EStage GetStage()
	{
		return m_eStage;
	}

	//------------------------------------------------------------------------------------------------
	protected void Radio(float delay, FactionKey faction, string text)
	{
		AddCue(delay, WADE_ITD_ECue.RADIO, faction, "", text);
	}

	//------------------------------------------------------------------------------------------------
	protected void Task(float delay, FactionKey faction, string title, string text = "")
	{
		AddCue(delay, WADE_ITD_ECue.TASK, faction, title, text);
	}

	//------------------------------------------------------------------------------------------------
	//! \param step Name of one of this component's own steps, see TakeStep.
	protected void Step(float delay, string step)
	{
		AddCue(delay, WADE_ITD_ECue.STEP, "", "", step);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddCue(float delay, WADE_ITD_ECue kind, FactionKey faction, string title, string text)
	{
		WADE_ITD_Cue cue = new WADE_ITD_Cue();
		cue.m_fTime = m_fClock + delay;
		cue.m_eCue = kind;
		cue.m_sFaction = faction;
		cue.m_sTitle = title;
		cue.m_sText = text;
		m_aCues.Insert(cue);
	}

	//------------------------------------------------------------------------------------------------
	protected void PlayCues()
	{
		array<ref WADE_ITD_Cue> due = {};
		for (int i = m_aCues.Count() - 1; i >= 0; i--)
		{
			WADE_ITD_Cue cue = m_aCues[i];
			if (cue.m_fTime > m_fClock)
				continue;

			due.InsertAt(cue, 0);
			m_aCues.RemoveOrdered(i);
		}

		foreach (WADE_ITD_Cue cue : due)
		{
			switch (cue.m_eCue)
			{
				case WADE_ITD_ECue.RADIO:
					m_Screen.Say(cue.m_sFaction, cue.m_sText);
					break;

				case WADE_ITD_ECue.TASK:
					WADE_ITD_Tools.ShowTask(cue.m_sFaction, cue.m_sTitle, cue.m_sText);
					break;

				case WADE_ITD_ECue.STEP:
					TakeStep(cue.m_sText);
					break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeStep(string step)
	{
		PrintFormat("WADE_ITD | %1 s: %2", m_fClock, step);
		switch (step)
		{
			case "take off":
				TakeOff();
				break;

			case "end blackout":
				m_Screen.SetBlackout(false);
				break;

			case "crash":
				Crash();
				break;

			case "survived":
				SendEscapeOrders();
				break;

			case "get out":
				PutDeltaOut();
				break;

			case "check who is still aboard":
				if (m_Delta.IsAnyoneAboard())
					PutDeltaOut();
				break;

			case "wreck burns":
				m_Delta.MakeVulnerable();
				m_Screen.SetWreck(m_Crasher.GetOwner().GetOrigin());
				break;

			case "mark rally point":
				MarkRallyPoint();
				break;

			case "reached rally point":
				ReachRallyPoint();
				break;

			case "mark search area":
				MarkSearchArea();
				break;

			case "check rally point":
				CheckRallyPoint();
				break;

			case "check convoy":
				CheckConvoy();
				break;

			case "check prison":
				CheckPrison();
				break;

			case "rescued":
				End(WADE_ITD_EOutcome.RESCUED);
				break;

			case "captured":
				End(WADE_ITD_EOutcome.CAPTURED);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartMatch()
	{
		m_eStage = WADE_ITD_EStage.ABOARD;
		BaseWorld world = GetGame().GetWorld();
		m_vCrashSite = WADE_ITD_Tools.Ground(world.FindEntityByName(m_aCrashSites.GetRandomElement()).GetOrigin());
		m_vRallyPoint = world.FindEntityByName(m_aRallyPoints.GetRandomElement()).GetOrigin();
		PrintFormat("WADE_ITD | Crash site %1, rally point %2", m_vCrashSite, m_vRallyPoint);

		m_Screen.SetBlackout(true);
		m_Delta = new WADE_ITD_Passengers(m_Crasher.GetOwner(), "ITD_Delta");
		m_Rangers = new WADE_ITD_Passengers(m_RangerFlight.GetOwner(), "ITD_Ranger");
		AIGroup crew;
		m_Gunner = WADE_ITD_Tools.SeatSoldier(m_Crasher.GetOwner(), ECompartmentType.TURRET, m_sCrewman, crew);
		WADE_ITD_Tools.MakeInvincible(m_Gunner);
		m_Convoy.Board();

		foreach (WADE_ITD_Route route : m_aRoutes)
		{
			route.Start();
		}

		foreach (WADE_ITD_ParkedCar car : m_aParkedCars)
		{
			car.Start();
		}

		if (IsEvening())
			HandOutNightVision();

		Task(1, WADE_ITD_Tools.US, "New task: Survive the Crash", "Survive the helicopter crash, remember to move away from the helicopter as it may explode in a ball of fire. Wait for further orders from command...");
		Task(1, WADE_ITD_Tools.LOCALS, "New task: Find the enemy", "Find the helicopter crash site. Capture or kill any American forces you encounter, don't let them escape!");
		Task(1, WADE_ITD_Tools.CIVILIANS, "New task: Routine Task", "Carry out your daily routine and conduct business around Zargabad.");
		Task(5, WADE_ITD_Tools.LOCALS, "Remember", "Ambient civilians and vehicles are present! Please respect these entities.");
		Task(5, WADE_ITD_Tools.CIVILIANS, "Remember", "Do not kill BLUFOR or OPFOR, you are a CIVILIAN! Do not possess or acquire any firearms, explosives, ammunition, or military gear.");
		Step(BOARDING, "take off");
		Step(BLACKOUT, "end blackout");
		Step(CRASH_TIME, "crash");
		Step(1, "check prison");
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeOff()
	{
		m_Crasher.HoldAt(m_vCrashSite + Vector(0, CRASH_HEIGHT, 0), CRASH_HEADING);
		m_RangerFlight.HoldAt(m_vRangerStart, RANGER_HEADING);
		m_RangerFlight.Fly(0);
	}

	//------------------------------------------------------------------------------------------------
	protected void Crash()
	{
		m_eStage = WADE_ITD_EStage.FALLING;
		m_Screen.Explode(m_Crasher.GetOwner().GetOrigin() + Vector(0, 10, 0));
		m_Crasher.Crash();
	}

	//------------------------------------------------------------------------------------------------
	protected void HitGround()
	{
		m_eStage = WADE_ITD_EStage.CRASHED;
		vector wreck = m_Crasher.GetOwner().GetOrigin();
		m_Screen.CrashSound(wreck);
		WADE_ITD_Tools.Kill(m_Crasher.GetPilot());
		WADE_ITD_Tools.Kill(m_Gunner);
		// The third man of the crew has no seat in this aircraft, so he is found beside it.
		vector beside = m_Crasher.GetOwner().CoordToParent("3.5 0 1");
		IEntity crewChief = WADE_ITD_Tools.Spawn(m_sCrewman, WADE_ITD_Tools.Ground(beside), 0);
		GetGame().GetCallqueue().CallLater(WADE_ITD_Tools.Kill, 500, false, crewChief);
		Step(15, "survived");
		Step(20, "get out");
		Step(30, "wreck burns");
	}

	//------------------------------------------------------------------------------------------------
	protected void PutDeltaOut()
	{
		m_Delta.Forget();
		while (m_Delta.PutOutNext())
		{
			continue;
		}

		if (m_eStage != WADE_ITD_EStage.OVER)
			Step(4, "check who is still aboard");
	}

	//------------------------------------------------------------------------------------------------
	protected void SendEscapeOrders()
	{
		m_eStage = WADE_ITD_EStage.ESCAPING;
		FactionKey us = WADE_ITD_Tools.US;
		Task(0, us, "Task complete: Survive the Crash");
		Radio(5, us, "REAPER this is RENEGADE, OVER.");
		Radio(8, us, "REAPER: Send, OVER.");
		Radio(11, us, "RENEGADE: CSAR has been activated, move to the Rally Point located in west Zargabad, once there hold and await rescue. Check your map, OVER.");
		Radio(17, us, "REAPER: Acknowledged, OVER.");
		Radio(20, us, "RENEGADE: Good luck, OUT.");
		Task(20, us, "New task: Escape and Evade", "Move to the Rally Point marked on your map located in west Zargabad, once there set up a defense and await further orders from command on CSAR extraction. Move quick, enemies are converging on the crash site.");
		Step(20, "mark rally point");
		Step(20, "check rally point");
	}

	//------------------------------------------------------------------------------------------------
	protected void MarkRallyPoint()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager)
			manager.SetBriefingMarker("ITD_RallyPointMarker", ICONS, ICONS_GLOW, "flag", m_vRallyPoint, 0, true, 40, 26, "Rally Point", {WADE_ITD_Tools.US}, SCR_EGameModeState.GAME, false, true, 0xFF031DA1);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckRallyPoint()
	{
		array<IEntity> americans = {};
		WADE_ITD_Tools.GetPlayers(WADE_ITD_Tools.US, americans);
		foreach (IEntity american : americans)
		{
			if (vector.Distance(american.GetOrigin(), m_vRallyPoint) >= RALLY_RADIUS)
				continue;

			Step(5, "reached rally point");
			return;
		}

		Step(10, "check rally point");
	}

	//------------------------------------------------------------------------------------------------
	protected void ReachRallyPoint()
	{
		m_eStage = WADE_ITD_EStage.DEFENDING;
		FactionKey us = WADE_ITD_Tools.US;
		Task(0, us, "Task complete: Escape and Evade");
		m_Convoy.SetOff(m_vRallyPoint);
		if (m_GunshipFlight)
			m_GunshipFlight.Fly(0);

		Radio(5, us, "RENEGADE this is REAPER: Currently located at the Rally Point, OVER.");
		Radio(5, WADE_ITD_Tools.LOCALS, "Cell 1 this is Gutaale: Civilians have spotted American soldiers inside buildings in west Zargabad, find them now!");
		Step(5, "mark search area");
		Radio(10, us, "RENEGADE: Roger, CSAR is en route to the rally point, ETA 5 minutes, defend in place until the convoy arrives, OVER.");
		Radio(16, us, "REAPER: Acknowledged, OVER.");
		Radio(19, us, "RENEGADE: Convoy will approach from the northwest, OUT.");
		Task(19, us, "New task: Await Rescue", "Defend in place until the rescue convoy arrives, extraction is en route.");
		Step(19, "check convoy");
	}

	//------------------------------------------------------------------------------------------------
	protected void MarkSearchArea()
	{
		IEntity entity = GetGame().GetWorld().FindEntityByName(m_sSearchArea);
		if (!entity)
			return;

		GC_MapShapeComponent shape = GC_MapShapeComponent.Cast(entity.FindComponent(GC_MapShapeComponent));
		if (!shape)
			return;

		float east = Math.Sin(Math.RandomFloat(0, Math.PI2)) * SEARCH_OFFSET;
		float north = Math.Cos(Math.RandomFloat(0, Math.PI2)) * SEARCH_OFFSET;
		vector center = m_vRallyPoint + Vector(east, 0, north);
		array<vector> corners = {};
		for (int i = 0; i < 32; i++)
		{
			float angle = i * Math.PI2 / 32;
			corners.Insert(center + Vector(Math.Cos(angle) * SEARCH_RADIUS, 0, Math.Sin(angle) * SEARCH_RADIUS));
		}

		shape.SetPolygon(corners);
		shape.SetStyle(SEARCH_COLOR, 3, false, true, SEARCH_FILL);
		shape.SetEnabled(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckConvoy()
	{
		if (m_Convoy.GetState() != WADE_ITD_EConvoyState.THERE)
		{
			Step(10, "check convoy");
			return;
		}

		Task(61, WADE_ITD_Tools.US, "Task complete: Await Rescue");
		Step(71, "rescued");
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckPrison()
	{
		IEntity prison = GetGame().GetWorld().FindEntityByName(m_sPrison);
		array<IEntity> americans = {};
		WADE_ITD_Tools.GetPlayers(WADE_ITD_Tools.US, americans);
		foreach (IEntity american : americans)
		{
			vector shift = american.GetOrigin() - prison.GetOrigin();
			if (Math.AbsFloat(shift[0]) > m_vPrisonSize[0] || Math.AbsFloat(shift[2]) > m_vPrisonSize[2])
				continue;

			FactionKey locals = WADE_ITD_Tools.LOCALS;
			Radio(0, locals, "General this is Cell 1: We have captured an American soldier, we will bring him to you right away!");
			Radio(5, locals, "General: Good job soldier, this is a major victory for our cause!");
			Task(10, locals, "Task complete: Find the enemy");
			Step(15, "captured");
			return;
		}

		Step(30, "check prison");
	}

	//------------------------------------------------------------------------------------------------
	protected void End(WADE_ITD_EOutcome outcome)
	{
		if (m_eOutcome != WADE_ITD_EOutcome.NONE)
			return;

		m_eOutcome = outcome;
		m_eStage = WADE_ITD_EStage.OVER;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsEvening()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return false;

		GC_LobbyParameterValue value = manager.GC_ReadAdminParameter("daytime");
		return value && value.GetNormalizedValue() == "evening";
	}

	//------------------------------------------------------------------------------------------------
	//! The original adds night vision to the Americans' gear when the evening is chosen.
	protected void HandOutNightVision()
	{
		array<IEntity> americans = {};
		WADE_ITD_Tools.GetPlayers(WADE_ITD_Tools.US, americans);
		foreach (IEntity american : americans)
		{
			if (!WADE_ITD_Passengers.IsOne(american, "ITD_Delta") && !WADE_ITD_Passengers.IsOne(american, "ITD_Ranger_SL") && !WADE_ITD_Passengers.IsOne(american, "ITD_Ranger_TL"))
				continue;

			SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(american.FindComponent(SCR_InventoryStorageManagerComponent));
			if (inventory && !inventory.TrySpawnPrefabToStorage(m_sNightVision))
				PrintFormat("WADE_ITD | No room for night vision on %1", american.GetPrefabData().GetPrefabName(), level: LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Rangers get out one after another while the helicopter hovers low, then it leaves.
	protected void UpdateRangers()
	{
		if (m_bRangersIn || m_eStage == WADE_ITD_EStage.BEFORE_MATCH || m_fClock < BOARDING + 2)
			return;

		if (m_RangerFlight.GetState() != WADE_ITD_EFlightState.HOLDING)
			return;

		m_fUnloading += UPDATE_MS / 1000;
		if (m_fUnloading < UNLOAD_SECONDS)
			return;

		m_fUnloading = 0;
		if (m_Rangers.PutOutNext())
			return;

		if (m_Rangers.IsAnyoneAboard() && m_iUnloadRounds < UNLOAD_ROUNDS)
		{
			m_iUnloadRounds++;
			m_Rangers.Forget();
			return;
		}

		m_bRangersIn = true;
		GetGame().GetCallqueue().CallLater(m_Rangers.MakeVulnerable, 5000);
		m_RangerFlight.Fly(1);
		PrintFormat("WADE_ITD | %1 s: Rangers are on the ground", m_fClock);
	}

	//------------------------------------------------------------------------------------------------
	//! A helicopter that has flown its last flight disappears far outside the city.
	protected void RemoveLeavers()
	{
		if (m_bRangersIn && m_RangerFlight && m_RangerFlight.GetState() == WADE_ITD_EFlightState.HOLDING)
			WADE_ITD_Tools.RemoveWithCrew(m_RangerFlight.GetOwner());

		if (m_GunshipFlight && m_GunshipFlight.GetState() == WADE_ITD_EFlightState.HOLDING)
			WADE_ITD_Tools.RemoveWithCrew(m_GunshipFlight.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	protected static WADE_ITD_FlightComponent FindFlight(string name)
	{
		IEntity helicopter = GetGame().GetWorld().FindEntityByName(name);
		if (helicopter)
			return WADE_ITD_FlightComponent.Cast(helicopter.FindComponent(WADE_ITD_FlightComponent));

		PrintFormat("WADE_ITD | Helicopter %1 is missing", name, level: LogLevel.ERROR);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;

		SCR_EGameModeState phase = manager.GetLobbyPhase();
		if (phase == SCR_EGameModeState.BRIEFING && !m_bEnginesOn)
		{
			m_bEnginesOn = true;
			m_Crasher.StartEngine();
			m_RangerFlight.StartEngine();
			m_GunshipFlight.StartEngine();
		}

		if (phase != SCR_EGameModeState.GAME || m_eStage == WADE_ITD_EStage.OVER)
			return;

		if (m_eStage == WADE_ITD_EStage.BEFORE_MATCH)
			StartMatch();

		m_fClock += UPDATE_MS / 1000;
		if (m_eStage == WADE_ITD_EStage.ABOARD && m_fClock < CRASH_TIME - 3)
			m_Delta.Board();

		if (m_fClock < BOARDING + 6)
			m_Rangers.Board();

		if (m_eStage == WADE_ITD_EStage.FALLING && m_Crasher.GetState() == WADE_ITD_EFlightState.DOWN)
			HitGround();

		PlayCues();
		UpdateRangers();
		RemoveLeavers();
		m_Convoy.Update();
		foreach (WADE_ITD_Route route : m_aRoutes)
		{
			route.Update();
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode() || !Replication.IsServer())
			return;

		m_Screen = WADE_ITD_ScreenComponent.Cast(GetOwner().FindComponent(WADE_ITD_ScreenComponent));
		m_Crasher = FindFlight(m_sCrashHelicopter);
		m_RangerFlight = FindFlight(m_sRangerHelicopter);
		m_GunshipFlight = FindFlight(m_sGunship);
		if (!m_Screen || !m_Crasher || !m_RangerFlight || !m_GunshipFlight)
			return;

		WADE_ITD_Tools.MakeCiviliansNeutral();
		GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Update);
		super.OnDelete(owner);
	}
}
