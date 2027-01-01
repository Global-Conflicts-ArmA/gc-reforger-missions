//! Omaha Beach — Easy Red / Fox Green (June 6, 1944 — 06:30 hrs, 16th Infantry Regiment, 1st Infantry Division)
//! Author: Huska
//!
//! Server-authoritative mission director for the Omaha Beach amphibious assault:
//! - Zero compile-time references to optional mods (Finest Hour, etc.); compiles cleanly on GC baseline alone.
//! - Uses base-game physics surf autopilot keeping Finest Hour AI coxswains at the helm
//!   to drive LCVPs straight across shallow sandbars, beach, and lower bow ramps.
//! - Boards Wave 1 players into their assigned LCVP Higgins boats at Match start, with retry for late spawners.
//! - Protects AI coxswains and hulls during the open-water crossing plus a 3.5s ramp-drop grace window.
//! - Verifies bow ramp is lowered after beaching (failsafe via SignalsManagerComponent "Ramp" signal).
//! - Delivers unlimited pre-OBJ-2 reinforcement waves via dynamically spawned LCVPs + AI coxswains.
//! - Spawns varied fallen US beach and surf casualties hidden behind the opening black title card.
//! - Extends the black title card to hide respawn wave teleports into offshore landing craft.
//! - Cleans up all scheduled callbacks and spawned temporary entities on Match exit or entity deletion.

//------------------------------------------------------------------------------------------------
class HUSKA_OMAHA_TrackedBoat
{
	IEntity m_Boat;
	SCR_AIGroup m_CoxswainGroup;
	IEntity m_Coxswain;
	vector m_vBeachGoal;
	bool m_bBeached;
	bool m_bRampChecked;
	bool m_bAutopilotActive;
	bool m_bStopInSurf;
	bool m_bIsAIBoat;
	bool m_bDisembarked;
	SCR_AIGroup m_PassengerGroup;
	ref array<IEntity> m_aPassengers;
	float m_fSurfStopDist;
	float m_fLaunchTimeSec;
	float m_fBeachedTimeSec;
	vector m_vLastProgressPos;
	float m_fLastProgressTimeSec;
}

//------------------------------------------------------------------------------------------------
class HUSKA_OMAHA_CasualtyEntry
{
	IEntity m_Entity;
	int m_iPoseStyle; // 0=prone flat, 1=prone side-roll, 2=crouch slump, 3=crouch side-curl, 4=stand supine back, 5=stand sprawled diagonal
	float m_fYawDeg;
	bool m_bInWater;
}

//------------------------------------------------------------------------------------------------
[ComponentEditorProps(category: "GameScripted/BloodyOmaha", description: "Server-authoritative director for Omaha Beach LCVP landings, reinforcement waves, and beach casualties")]
class HUSKA_OMAHA_DirectorComponentClass : ScriptComponentClass
{
}

class HUSKA_OMAHA_DirectorComponent : ScriptComponent
{
	protected static const ResourceName PREFAB_LCVP_TRANSPORT = "{7341FA3BC9214DDA}Prefabs/Vehicles/Boats/LCVP/LCVP_Transport.et";
	protected static const ResourceName PREFAB_COXSWAIN_AI = "{6F44060619441016}worlds/Huska/BloodyOmaha/Loadouts/US_Coxswain_AI.et";
	protected static const ResourceName PREFAB_BEACH_CASUALTY = "{6F44060619441024}worlds/Huska/BloodyOmaha/Loadouts/US_BeachCasualty.et";
	protected static const ResourceName PREFAB_US_AI_ASSAULT = "{6F44060619441025}worlds/Huska/BloodyOmaha/Loadouts/US_4ID_AI_Assault.et";
	protected static const ResourceName PREFAB_AI_GROUP = "{EACD97CF4A702FAE}Prefabs/Groups/BLUFOR/Group_US_Base.et";
	protected static const ResourceName PREFAB_WP_MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	protected static const ResourceName PREFAB_WP_DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	protected static const ResourceName PREFAB_MORTAR_HEAVY = "{A980770B3B28CE51}PrefabsEditable/EffectsModules/Mortar/EffectModule_MortarShell_Heavy.et";
	protected static const ResourceName PREFAB_MORTAR_WP = "{C965FE8FBC7D34FB}PrefabsEditable/EffectsModules/Mortar/EffectModule_MortarShell_WP.et";
	protected static const ResourceName PREFAB_HOWITZER_SMOKE = "{03C2531355DA64B1}PrefabsEditable/EffectsModules/Artillery/EffectModule_FieldHowitzerShell_Smoke.et";
	protected static const ResourceName PREFAB_FLARE_RED = "{89F50D13BFA8567F}Prefabs/Weapons/Ammo/Flares/FlareEffect_Signal_Ground_Red.et";
	protected static const ResourceName PREFAB_FLARE_GREEN = "{A7B86E6AEAAC9DAA}Prefabs/Weapons/Ammo/Flares/FlareEffect_Signal_Ground_Green.et";
	protected static const ResourceName PREFAB_FLARE_GER_WHITE = "{80601A9F4175A753}Prefabs/Weapons/Ammo/Flares/FlareEffect_26mm_FLeuchtPatr_White.et";
	protected static const ResourceName PREFAB_FLARE_GER_AMBER = "{327EAF7C7155CE3D}Prefabs/Weapons/Ammo/Flares/FlareEffect_Signal_Ground_Amber.et";

	protected static const int AUTOPILOT_TICK_MS = 100;
	protected static const int WAVE1_BOAT_COUNT = 5;
	protected static const float BEACH_ARRIVE_DIST = 6.5;
	protected static const int RAMP_FAILSAFE_MS = 2500;
	protected static const float CROSSING_PROTECT_MAX_SEC = 150.0;
	protected static const float REINF_SEARCH_RADIUS = 65.0;
	protected static const int REINF_BOAT_CAPACITY = 24;
	protected static const int STATIC_MG_COUNT = 14;
	protected static const int SEAWALL_MG_COUNT = 6;
	protected static const int MAX_REINF_BOATS = 4;
	protected static const int AI_BOAT_PASSENGER_COUNT = 6;
	protected static const int AI_BOAT_DISEMBARK_DELAY_MS = 1800;
	protected static const int AI_BOAT_DISEMBARK_STEP_MS = 350;
	protected static const int SPLASH_SHELL_COUNT = 4;
	protected static const int SPLASH_INTERVAL_MS = 6500;
	protected static const int BLUFF_MG_DELAY_MS = 18000;
	protected static const int MG_WATCHDOG_MS = 15000;
	protected static const int MG_SPREAD_AMMO_TICK_MS = 600;
	protected static const int MG_HANDHELD_AMMO_TICK_MS = 2000;
	protected static const float MG_SWAY_YAW_DEG = 2.6;
	protected static const float MG_SWAY_PITCH_DEG = 1.4;
	protected static const int HEAVY_GUN_DELAY_MS = 65000;
	protected static const int BEACH_MORTAR_FIRST_MS = 75000;
	protected static const int RAMP_DAMAGE_GRACE_MS = 3500;
	protected static const int CONTAINMENT_TICK_MS = 2000;
	protected static const float SEAWALL_SOFT_Z = 4520.0;
	protected static const float SEAWALL_MAX_Z = 4526.0;
	protected static const float BLUFF_SOFT_Z = 4462.0;
	protected static const float BLUFF_MAX_Z = 4468.0;
	protected static const float US_AI_WIRE_SOFT_Z = 4614.0;
	protected static const float US_AI_WIRE_MIN_Z = 4603.5;

	protected static HUSKA_OMAHA_DirectorComponent s_Instance;

	protected ref array<ref HUSKA_OMAHA_TrackedBoat> m_aTrackedBoats = {};
	protected ref array<ref HUSKA_OMAHA_TrackedBoat> m_aReinfBoats = {};
	protected ref array<ref HUSKA_OMAHA_TrackedBoat> m_aLatestReinfBoats = {};
	protected ref array<IEntity> m_aSpawnedCasualties = {};
	protected ref array<ref HUSKA_OMAHA_CasualtyEntry> m_aPendingCasualties = {};
	protected ref array<IEntity> m_aSpawnedTemp = {};
	protected ref array<int> m_aBoardedWave1 = {};
	protected ref map<int, float> m_mStagingFirstSeenSec = new map<int, float>();
	protected ref map<int, int> m_mLastTurretAmmo = new map<int, int>();
	protected ref array<ref GC_StaticSentryPost> m_aGunnerPosts = {};
	protected ref array<IEntity> m_aGunnerPostOwners = {};
	protected ref array<IEntity> m_aWireQueryHits = {};
	protected ref array<IEntity> m_aAssaultAISoldiers = {};
	protected ref array<SCR_AIGroup> m_aAssaultAIGroups = {};
	protected ref array<IEntity> m_aAssaultAIWaypoints = {};
	protected ref array<IEntity> m_aCachedTurrets = {};
	protected ref array<TurretControllerComponent> m_aCachedTurretControllers = {};
	protected ref array<IEntity> m_aCachedGunners = {};
	protected ref array<IEntity> m_aCachedSentryMGs = {};
	protected ref array<SCR_AIGroup> m_aCachedSeawallGroups = {};
	protected ref array<SCR_AIGroup> m_aCachedBluffGroups = {};
	protected bool m_bWave2AIBoatsLaunched;
	protected bool m_bRearWireStripped;
	protected bool m_bDefendersActivated;
	protected bool m_bRearBunkersAwake;
	protected bool m_bActive;
	protected bool m_bAssaultLaunched;
	protected bool m_bAutopilotRunning;
	protected bool m_bBeachSeizedFired;
	protected bool m_bBunkersSecured;
	protected bool m_bVictoryFired;
	protected int m_iRetryCount;
	protected int m_iReinfSerial;
	protected int m_iWaveNumber;
	protected int m_iWaveTriggerCount;
	protected int m_iTotalSettledCasualties;
	protected int m_iSplashStep;
	protected int m_iNavalSmokeStep;
	protected int m_iMortarCount;
	protected int m_iGerFlareIndex;
	protected int m_iFogStep;

	//------------------------------------------------------------------------------------------------
	static HUSKA_OMAHA_DirectorComponent GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_Instance = this;
		if (!Replication.IsServer())
			return;

		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		s_Instance = this;
		if (Replication.IsServer() && GetGame() && GetGame().InPlayMode() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().CallLater(FreezeGermanAIForPregame, 100, false);
			GetGame().GetCallqueue().CallLater(KillStaticBeachCasualtiesImmediate, 150, false);
			GetGame().GetCallqueue().CallLater(ApplyOnshoreWind, 500, false);
			GetGame().GetCallqueue().CallLater(StripRearFortificationWire, 600, false);
			GetGame().GetCallqueue().CallLater(LockDecorativeEmplacementsFromAI, 650, false);
			GetGame().GetCallqueue().CallLater(FreezeGermanAIForPregame, 1800, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyOnshoreWind()
	{
		if (!Replication.IsServer() || !GetOwner())
			return;
		ChimeraWorld cw = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (!cw)
			return;
		TimeAndWeatherManagerEntity tw = cw.GetTimeAndWeatherManager();
		if (!tw)
			return;
		tw.SetWindSpeedOverride(true, 18.0);
		tw.SetWindDirectionOverride(true, 180.0);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		StopAll();
		if (s_Instance == this)
			s_Instance = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	void StopAll()
	{
		m_bActive = false;
		m_bAutopilotRunning = false;

		ScriptCallQueue q = GetGame().GetCallqueue();
		if (q)
		{
			q.Remove(VerifyBoatRampLowered);
			q.Remove(TickBoatAutopilot);
			q.Remove(RetryBoardWave1);
			q.Remove(RetryBoardReinforcementWave);
			q.Remove(DeleteTempEntity);
			q.Remove(KillSettledBeachCasualties);
			q.Remove(NudgeBeachCasualtyRagdolls);
			q.Remove(SleepSettledBeachCasualties);
			q.Remove(StartBoatOrders);
			q.Remove(SeatAllMGGunners);
			q.Remove(SeatStaticMGGunners);
			q.Remove(SeatBluffMGGunners);
			q.Remove(ActivateBluffMGGunners);
			q.Remove(TickMGWatchdog);
			q.Remove(ApplyMGSkillToAllGermanMGs);
			q.Remove(TickMGTurretSpreadAndAmmo);
			q.Remove(TickHandheldMGAmmo);
			q.Remove(SeatHeavyGunner);
			q.Remove(TickOffshoreSplashes);
			q.Remove(TickNavalSmokeScreen);
			q.Remove(TickBeachMortars);
			q.Remove(TickGermanIllumFlares);
			q.Remove(StartSingleBoatAutopilot);
			q.Remove(TickStagingRescue);
			q.Remove(UnlockBeachedBoatDamage);
			q.Remove(TickFogBurnOff);
			q.Remove(RedirectSeawallFallback);
			q.Remove(ApplyOnshoreWind);
			q.Remove(StripRearFortificationWire);
			q.Remove(LockDecorativeEmplacementsFromAI);
			q.Remove(ApplyGermanAIContainment);
			q.Remove(TickGermanAIContainment);
			q.Remove(KillStaticBeachCasualtiesImmediate);
			q.Remove(FreezeGermanAIForPregame);
			q.Remove(ActivateGermanDefendersAfterCasualties);
			q.Remove(SeatAIBoatPassengers);
			q.Remove(VerifyAIBoatPassengersSeated);
			q.Remove(DisembarkAIBoatPassengers);
			q.Remove(DisembarkSingleAISoldier);
			q.Remove(OrderAIGroupUpBeach);
		}

		foreach (GC_StaticSentryPost post : m_aGunnerPosts)
		{
			if (post)
				post.Stop();
		}
		m_aGunnerPosts.Clear();
		m_aGunnerPostOwners.Clear();
		m_aWireQueryHits.Clear();
		m_aCachedTurrets.Clear();
		m_aCachedTurretControllers.Clear();
		m_aCachedGunners.Clear();
		m_aCachedSentryMGs.Clear();
		m_aCachedSeawallGroups.Clear();
		m_aCachedBluffGroups.Clear();
		m_bRearWireStripped = false;
		m_bDefendersActivated = false;

		foreach (IEntity cas : m_aSpawnedCasualties)
		{
			if (cas && !cas.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(cas);
		}
		foreach (IEntity tmp : m_aSpawnedTemp)
		{
			if (tmp && !tmp.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(tmp);
		}
		foreach (IEntity aiSol : m_aAssaultAISoldiers)
		{
			if (aiSol && !aiSol.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(aiSol);
		}
		foreach (IEntity aiWp : m_aAssaultAIWaypoints)
		{
			if (aiWp && !aiWp.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(aiWp);
		}
		foreach (SCR_AIGroup aiGrp : m_aAssaultAIGroups)
		{
			if (aiGrp && !aiGrp.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(aiGrp);
		}
		foreach (HUSKA_OMAHA_TrackedBoat tbClean : m_aTrackedBoats)
		{
			if (!tbClean)
				continue;
			if (tbClean.m_Coxswain && !tbClean.m_Coxswain.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(tbClean.m_Coxswain);
			if (tbClean.m_CoxswainGroup && !tbClean.m_CoxswainGroup.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(tbClean.m_CoxswainGroup);
			if ((tbClean.m_bIsAIBoat || m_aReinfBoats.Contains(tbClean)) && tbClean.m_Boat && !tbClean.m_Boat.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(tbClean.m_Boat);
		}
		m_aSpawnedCasualties.Clear();
		m_aPendingCasualties.Clear();
		m_aAssaultAISoldiers.Clear();
		m_aAssaultAIWaypoints.Clear();
		m_aAssaultAIGroups.Clear();
		m_aTrackedBoats.Clear();
		m_aReinfBoats.Clear();
		m_aLatestReinfBoats.Clear();
		m_aBoardedWave1.Clear();
		m_mStagingFirstSeenSec.Clear();
		m_mLastTurretAmmo.Clear();
		m_aSpawnedTemp.Clear();
		m_iRetryCount = 0;
		m_iReinfSerial = 0;
		m_iTotalSettledCasualties = 0;
		m_iSplashStep = 0;
		m_iNavalSmokeStep = 0;
		m_iMortarCount = 0;
		m_iGerFlareIndex = 0;
		m_iFogStep = 0;
		m_iWaveNumber = 0;
		m_iWaveTriggerCount = 0;
		m_bAssaultLaunched = false;
		m_bWave2AIBoatsLaunched = false;
		m_bRearBunkersAwake = false;
		m_bBeachSeizedFired = false;
		m_bBunkersSecured = false;
		m_bVictoryFired = false;
		HUSKA_OMAHA_IntroSequenceComponent.ClearRespawnWave();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsMatchActive()
	{
		SCR_BaseGameMode gm = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gm)
			return false;
		return gm.GetState() == SCR_EGameModeState.GAME;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetServerTimeSec()
	{
		if (!GetOwner())
			return 0.0;
		ChimeraWorld cw = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (!cw)
			return 0.0;
		return cw.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetDamageEnabled(IEntity ent, bool enabled)
	{
		if (!ent)
			return;
		SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.GetDamageManager(ent);
		if (dmg)
			dmg.EnableDamageHandling(enabled);
	}

	//------------------------------------------------------------------------------------------------
	protected void CacheWorldEntities(BaseWorld world)
	{
		m_aCachedTurrets.Clear();
		m_aCachedTurretControllers.Clear();
		m_aCachedGunners.Clear();
		m_aCachedSentryMGs.Clear();
		m_aCachedSeawallGroups.Clear();
		m_aCachedBluffGroups.Clear();

		if (!world)
			return;

		for (int i = 1; i <= STATIC_MG_COUNT; i++)
		{
			IEntity turret = world.FindEntityByName(string.Format("MG42_Turret_%1", i));
			IEntity gunner = world.FindEntityByName(string.Format("MG42_Gunner_%1", i));
			TurretControllerComponent ctrl = null;
			if (turret)
				ctrl = FindTurretControllerInHierarchy(turret);
			m_aCachedTurrets.Insert(turret);
			m_aCachedTurretControllers.Insert(ctrl);
			m_aCachedGunners.Insert(gunner);
		}

		for (int s = 1; s <= 10; s++)
			m_aCachedSentryMGs.Insert(world.FindEntityByName(string.Format("Sentry_MG_%1", s)));

		string seawallGroups[3] = { "OPFOR_Seawall_1", "OPFOR_Seawall_2", "OPFOR_Seawall_3" };
		for (int sg = 0; sg < 3; sg++)
		{
			SCR_AIGroup sGrp = SCR_AIGroup.Cast(world.FindEntityByName(seawallGroups[sg]));
			if (sGrp)
				m_aCachedSeawallGroups.Insert(sGrp);
		}

		string bluffGroups[8] = {
			"OPFOR_Bluff_1", "OPFOR_Bluff_2", "OPFOR_Bluff_3",
			"OPFOR_Bunker_1", "OPFOR_Bunker_6", "OPFOR_Bunker_Gun", "OPFOR_Bunker_Long",
			"OPFOR_Bluff_Reserve"
		};
		for (int bg = 0; bg < 8; bg++)
		{
			SCR_AIGroup bGrp = SCR_AIGroup.Cast(world.FindEntityByName(bluffGroups[bg]));
			if (bGrp)
				m_aCachedBluffGroups.Insert(bGrp);
		}
	}

	//------------------------------------------------------------------------------------------------
	void LaunchInitialAssault()
	{
		if (!Replication.IsServer() || m_bAssaultLaunched)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		CacheWorldEntities(world);

		// Ensure wind and Channel waves blow straight south (180 deg Enfusion vector = North wind onshore) onto Bloody Omaha
		ApplyOnshoreWind();

		// Wave 2 arrives after 1.5 minutes (90s), Wave 3 after another 1.5 minutes (180s), then 3 minutes recurring
		HUSKA_OMAHA_IntroSequenceComponent.SetNextRespawnWave(90.0, false, 1);

		m_bActive = true;
		m_bAssaultLaunched = true;
		m_iRetryCount = 0;
		m_iWaveNumber = 1;
		m_iWaveTriggerCount = 0;
		m_aBoardedWave1.Clear();

		float nowSec = GetServerTimeSec();

		for (int i = 1; i <= WAVE1_BOAT_COUNT; i++)
		{
			IEntity boat = world.FindEntityByName(string.Format("LCVP_Wave1_%1", i));
			IEntity wpEnt = world.FindEntityByName(string.Format("WP_Boat%1_Beach", i));
			if (!boat || !wpEnt)
			{
				PrintFormat("HUSKA_OMAHA | Missing Wave 1 boat or waypoint for lane %1", i);
				continue;
			}

			// Protect boat hull during open-water crossing
			SetDamageEnabled(boat, false);

			vector boatPos = boat.GetOrigin();
			float boatYaw = boat.GetYawPitchRoll()[0];
			SCR_AIGroup coxGrp = SCR_AIGroup.Cast(SpawnEntityAt(PREFAB_AI_GROUP, boatPos, boatYaw));
			IEntity coxswain = null;
			if (coxGrp)
			{
				coxswain = SpawnEntityAt(PREFAB_COXSWAIN_AI, boatPos + Vector(0, 1.5, 0), boatYaw);
				if (coxswain)
				{
					SilenceCharacterVoice(coxswain);
					AIControlComponent cAic = AIControlComponent.Cast(coxswain.FindComponent(AIControlComponent));
					if (cAic)
					{
						cAic.ActivateAI();
						AIAgent cAgent = cAic.GetAIAgent();
						if (cAgent)
							coxGrp.AddAgent(cAgent);
					}
					SetDamageEnabled(coxswain, false);
					EnsureCoxswainSeated(coxGrp, boat);
				}
			}

			// Drive straight down each verified obstacle-free lane centerline
			vector goalPos = wpEnt.GetOrigin();

			HUSKA_OMAHA_TrackedBoat tb = new HUSKA_OMAHA_TrackedBoat();
			tb.m_Boat = boat;
			tb.m_CoxswainGroup = coxGrp;
			tb.m_Coxswain = coxswain;
			tb.m_vBeachGoal = goalPos;
			tb.m_bStopInSurf = (Math.RandomFloat01() < 0.50);
			tb.m_fSurfStopDist = Math.RandomFloat(20.0, 32.0);
			tb.m_fLaunchTimeSec = nowSec;
			m_aTrackedBoats.Insert(tb);
		}

		// Guarantee a mix of surf-stop and full-beach landings on Wave 1
		if (m_aTrackedBoats.Count() >= 2)
		{
			int surfCount = 0;
			foreach (HUSKA_OMAHA_TrackedBoat checkTb : m_aTrackedBoats)
			{
				if (checkTb && checkTb.m_bStopInSurf)
					surfCount++;
			}
			if (surfCount == 0 || surfCount == m_aTrackedBoats.Count())
			{
				int flipIdx = Math.RandomInt(0, m_aTrackedBoats.Count());
				m_aTrackedBoats[flipIdx].m_bStopInSurf = !m_aTrackedBoats[flipIdx].m_bStopInSurf;
			}
		}

		// #80 Immobilize/knock out all 7 US WW2 beach vehicle wrecks + ragdoll fallen US casualties
		KnockOutSwampedArmor();
		KillStaticBeachCasualtiesImmediate();
		SetAllGermanAIActive(false, true, true);
		SettleBeachCasualties();

		// Strip hidden barbed wire from rear German fortifications and lock unmanned heavy weapons
		StripRearFortificationWire();
		LockDecorativeEmplacementsFromAI();

		// Seat all 14 static MG42/MG34 gunners immediately, then keep ALL German AI frozen
		// while dynamic US beach casualties settle and die (+1.1s/+1.2s), activating at +1.5s
		SeatAllMGGunners();
		SetAllGermanAIActive(false, true, true);
		GetGame().GetCallqueue().CallLater(ActivateGermanDefendersAfterCasualties, 1500, false);
		GetGame().GetCallqueue().CallLater(SeatAllMGGunners, 4000, false);
		GetGame().GetCallqueue().CallLater(ActivateBluffMGGunners, BLUFF_MG_DELAY_MS, false);
		GetGame().GetCallqueue().CallLater(TickMGWatchdog, MG_WATCHDOG_MS, true);

		// Contain all German squads behind the seawall / bluff so they never walk into barbed wire belts
		ApplyGermanAIContainment();
		GetGame().GetCallqueue().CallLater(ApplyGermanAIContainment, 2500, false);
		GetGame().GetCallqueue().CallLater(TickGermanAIContainment, CONTAINMENT_TICK_MS, true);

		// Lower German MG accuracy (ROOKIE skill + turret aim sway) and keep all MG belts/drums topped up
		ApplyMGSkillToAllGermanMGs();
		GetGame().GetCallqueue().CallLater(ApplyMGSkillToAllGermanMGs, 2500, false);
		GetGame().GetCallqueue().CallLater(TickMGTurretSpreadAndAmmo, MG_SPREAD_AMMO_TICK_MS, true);
		GetGame().GetCallqueue().CallLater(TickHandheldMGAmmo, MG_HANDHELD_AMMO_TICK_MS, true);

		// Board living US players immediately, then retry briefly for any late-spawning clients
		BoardWave1Players();
		GetGame().GetCallqueue().CallLater(RetryBoardWave1, 1200, false);

		// Spawn Wave 1 scripted flanking US AI assault boats (independent of player slots)
		LaunchUSAssaultAIBoats(1);

		// Give boats 2.0s for players & AI coxswains to finish seating before pushing throttles forward
		GetGame().GetCallqueue().CallLater(StartBoatOrders, 2200, false);

		// #128 Offshore surf water-geyser splashes synced with #113 staggered boat wedge (T+9s..28.5s, zero hull damage)
		m_iSplashStep = 0;
		GetGame().GetCallqueue().CallLater(TickOffshoreSplashes, 9000, false);

		// Delayed bluff PaK 36 gunner (T+65s so it never spawn-camps boats offshore)
		GetGame().GetCallqueue().CallLater(SeatHeavyGunner, HEAVY_GUN_DELAY_MS, false);

		// Periodic ambient German mortar splashes on mid-beach open sand (stops when OBJ 2 falls)
		GetGame().GetCallqueue().CallLater(TickBeachMortars, BEACH_MORTAR_FIRST_MS, false);

		// #97 Wave 1 offshore destroyer naval smoke screen (3 rounds on mid-beach obstacle band Z=4595..4615)
		// Synced to T+28s so smoke blooms across the obstacle band right as Wave 1 ramps drop
		m_iNavalSmokeStep = 0;
		GetGame().GetCallqueue().CallLater(TickNavalSmokeScreen, 28000, false);

		// #115 Dedicated 4s offshore staging straggler rescue failsafe (never lets JIP/late players hit AO soft-kill)
		GetGame().GetCallqueue().CallLater(TickStagingRescue, 4000, true);

		// #93 Periodic German bluff illumination/signal flares while OBJ 2 holds
		GetGame().GetCallqueue().CallLater(TickGermanIllumFlares, 180000, false);

		PrintFormat("HUSKA_OMAHA | Initial assault initialized (%1 Wave 1 boats)", m_aTrackedBoats.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected void KnockOutSwampedArmor()
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		string armorNames[7] = {
			"Swamped_Armor_West", "Swamped_Armor_East",
			"Wreck_US_Halftrack_Center", "Wreck_US_Willys_Mid",
			"Wreck_US_Ambulance_SW", "Wreck_US_WC63_East", "Wreck_US_CCKW_West"
		};
		for (int i = 0; i < 7; i++)
		{
			IEntity hull = world.FindEntityByName(armorNames[i]);
			if (!hull || hull.IsDeleted())
				continue;
			CarControllerComponent car = CarControllerComponent.Cast(hull.FindComponent(CarControllerComponent));
			if (car)
				car.SetPersistentHandBrake(true);
			SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.GetDamageManager(hull);
			if (dmg)
			{
				dmg.EnableDamageHandling(true);
				dmg.Kill(Instigator.CreateInstigator(null));
			}
			PrintFormat("HUSKA_OMAHA | Knocked out US WW2 beach wreck %1", armorNames[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFarEnoughFromPlaced(float x, float z, array<vector> placed, float minDist)
	{
		float minDistSq = minDist * minDist;
		foreach (vector p : placed)
		{
			float dx = p[0] - x;
			float dz = p[2] - z;
			if ((dx * dx + dz * dz) < minDistSq)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void SilenceCharacterVoice(IEntity ent)
	{
		if (!ent || ent.IsDeleted())
			return;
		SCR_CommunicationSoundComponent comm = SCR_CommunicationSoundComponent.Cast(ent.FindComponent(SCR_CommunicationSoundComponent));
		if (comm)
			comm.Deactivate(ent);
	}

	//------------------------------------------------------------------------------------------------
	protected void PrepareCasualtyForDeath(IEntity body, int poseStyle, float yawDeg, bool inWater)
	{
		if (!body || body.IsDeleted())
			return;

		SilenceCharacterVoice(body);

		AIControlComponent aic = AIControlComponent.Cast(body.FindComponent(AIControlComponent));
		if (aic)
			aic.DeactivateAI();

		SCR_GarbageSystem garbage = SCR_GarbageSystem.GetByEntityWorld(body);
		if (garbage)
			garbage.UpdateBlacklist(body, true);

		SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.GetDamageManager(body);
		if (dmg)
			dmg.EnableDamageHandling(true);

		SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(body);
		if (ch)
		{
			CharacterControllerComponent cc = ch.GetCharacterController();
			if (cc)
			{
				if (poseStyle <= 1)
					cc.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOPRONE);
				else if (poseStyle <= 3)
					cc.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOCROUCH);
				// poseStyle 4..5 remain erect (default) so ragdoll impulses blast them supine/diagonal
			}
		}

		HUSKA_OMAHA_CasualtyEntry entry = new HUSKA_OMAHA_CasualtyEntry();
		entry.m_Entity = body;
		entry.m_iPoseStyle = poseStyle;
		entry.m_fYawDeg = yawDeg;
		entry.m_bInWater = inWater;
		m_aPendingCasualties.Insert(entry);
	}

	//------------------------------------------------------------------------------------------------
	protected bool SpawnCasualtyAt(ResourceName prefab, float x, float y, float z, float yawDeg, int poseStyle, bool inWater, array<vector> placed)
	{
		vector pos = Vector(x, y, z);
		IEntity body = SpawnEntityAt(prefab, pos, yawDeg);
		if (!body)
			return false;

		m_aSpawnedCasualties.Insert(body);
		placed.Insert(pos);
		PrepareCasualtyForDeath(body, poseStyle, yawDeg, inWater);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void SettleBeachCasualties()
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		m_aPendingCasualties.Clear();
		m_iTotalSettledCasualties = 0;

		array<vector> placed = {};
		int staticCount = 0;

		for (int i = 1; i <= 18; i++)
		{
			IEntity body = world.FindEntityByName(string.Format("BeachCasualty_%1", i));
			if (!body || body.IsDeleted())
				continue;
			placed.Insert(body.GetOrigin());
			SCR_ChimeraCharacter bCh = SCR_ChimeraCharacter.Cast(body);
			if (bCh && bCh.GetCharacterController() && bCh.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
				continue;
			PrepareCasualtyForDeath(body, i % 6, body.GetYawPitchRoll()[0], false);
			staticCount++;
		}

		int spawnedCount = 0;
		int waterCount = 0;
		int seq = 0;

		// Zone 1: Shallow Water & Breaking Surf (8 lightweight bodies, visible depth -0.52m..-0.02m)
		float waterXs[8] = { 4305, 4345, 4385, 4425, 4465, 4505, 4550, 4605 };
		float targetDepths[3] = { -0.08, -0.22, -0.42 };
		for (int w = 0; w < 8; w++)
		{
			float wx = waterXs[w] + Math.RandomFloat(-3.0, 3.0);
			float targetD = targetDepths[w % 3];
			float bestZ = -1.0;
			float bestY = 0.0;
			float bestDiff = 999.0;

			for (float pz = 4650.0; pz <= 4716.0; pz += 2.0)
			{
				float gy = world.GetSurfaceY(wx, pz);
				if (gy >= -0.52 && gy <= -0.02 && IsFarEnoughFromPlaced(wx, pz, placed, 2.2))
				{
					float d = Math.AbsFloat(gy - targetD);
					if (d < bestDiff)
					{
						bestDiff = d;
						bestZ = pz;
						bestY = gy;
					}
				}
			}

			if (bestZ > 0.0)
			{
				float yaw = Math.RandomFloat(0.0, 360.0);
				if (SpawnCasualtyAt(PREFAB_BEACH_CASUALTY, wx, bestY + 0.05, bestZ, yaw, seq % 6, true, placed))
				{
					spawnedCount++;
					waterCount++;
				}
				seq++;
			}
		}

		// Zone 2: Wet Sand / Waterline Lip (6 lightweight bodies, 0.02m..0.70m)
		float lipXs[6] = { 4315, 4370, 4425, 4480, 4535, 4595 };
		for (int l = 0; l < 6; l++)
		{
			float lx = lipXs[l] + Math.RandomFloat(-3.0, 3.0);
			float bestZ = -1.0;
			float bestY = 0.0;
			float bestDiff = 999.0;
			int lipMod = l % 4;
			float wantY = 0.12 + lipMod * 0.14;

			for (float pz = 4632.0; pz <= 4684.0; pz += 2.0)
			{
				float gy = world.GetSurfaceY(lx, pz);
				if (gy >= 0.02 && gy <= 0.70 && IsFarEnoughFromPlaced(lx, pz, placed, 2.2))
				{
					float d = Math.AbsFloat(gy - wantY);
					if (d < bestDiff)
					{
						bestDiff = d;
						bestZ = pz;
						bestY = gy;
					}
				}
			}

			if (bestZ > 0.0)
			{
				float yaw = Math.RandomFloat(0.0, 360.0);
				if (SpawnCasualtyAt(PREFAB_BEACH_CASUALTY, lx, bestY + 0.05, bestZ, yaw, seq % 6, false, placed))
					spawnedCount++;
				seq++;
			}
		}

		// Zone 3: Obstacle & Wreck Band (4 lightweight bodies, X=4325..4615, Z=4608..4642)
		float obsXs[4] = { 4345, 4430, 4510, 4590 };
		float obsZs[4] = { 4618, 4636, 4614, 4634 };
		for (int o = 0; o < 4; o++)
		{
			float ox = obsXs[o] + Math.RandomFloat(-3.5, 3.5);
			float oz = obsZs[o] + Math.RandomFloat(-3.5, 3.5);
			float gy = world.GetSurfaceY(ox, oz);
			if (gy >= 0.15 && gy <= 3.5 && IsFarEnoughFromPlaced(ox, oz, placed, 2.2))
			{
				float yaw = Math.RandomFloat(0.0, 360.0);
				if (SpawnCasualtyAt(PREFAB_BEACH_CASUALTY, ox, gy + 0.05, oz, yaw, seq % 6, false, placed))
					spawnedCount++;
				seq++;
			}
		}

		// Zone 4: Barbed Wire & Crater Band (4 lightweight bodies, X=4345..4600, Z=4554..4592)
		float wireXs[4] = { 4355, 4440, 4520, 4585 };
		float wireZs[4] = { 4564, 4586, 4558, 4580 };
		for (int b = 0; b < 4; b++)
		{
			float bx = wireXs[b] + Math.RandomFloat(-3.5, 3.5);
			float bz = wireZs[b] + Math.RandomFloat(-3.5, 3.5);
			float gy = world.GetSurfaceY(bx, bz);
			if (gy >= 0.5 && gy <= 4.5 && IsFarEnoughFromPlaced(bx, bz, placed, 2.2))
			{
				float yaw = Math.RandomFloat(0.0, 360.0);
				if (SpawnCasualtyAt(PREFAB_BEACH_CASUALTY, bx, gy + 0.05, bz, yaw, seq % 6, false, placed))
					spawnedCount++;
				seq++;
			}
		}

		// Zone 5: Shingle Bank & Seawall Base (2 lightweight bodies, X=4390..4560, Z=4533..4541)
		float shXs[2] = { 4415, 4540 };
		float shZs[2] = { 4534, 4540 };
		for (int s = 0; s < 2; s++)
		{
			float sx = shXs[s] + Math.RandomFloat(-2.5, 2.5);
			float sz = shZs[s] + Math.RandomFloat(-2.0, 2.0);
			float gy = world.GetSurfaceY(sx, sz);
			if (gy >= 1.5 && gy <= 5.5 && IsFarEnoughFromPlaced(sx, sz, placed, 2.2))
			{
				float yaw = Math.RandomFloat(0.0, 360.0);
				if (SpawnCasualtyAt(PREFAB_BEACH_CASUALTY, sx, gy + 0.05, sz, yaw, seq % 6, false, placed))
					spawnedCount++;
				seq++;
			}
		}

		PrintFormat("HUSKA_OMAHA | Prepared fallen US beach casualties: static=%1 spawned=%2 (inWater=%3) — killing at +1.1s behind intro card",
			staticCount, spawnedCount, waterCount);

		ScriptCallQueue q = GetGame().GetCallqueue();
		if (q)
		{
			q.CallLater(KillSettledBeachCasualties, 1100, false);
			q.CallLater(NudgeBeachCasualtyRagdolls, 1200, false);
			q.CallLater(SleepSettledBeachCasualties, 3500, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SleepSettledBeachCasualties()
	{
		if (!Replication.IsServer() || !m_bActive)
			return;
		BaseWorld world = GetGame().GetWorld();
		int slept = 0;
		if (world)
		{
			for (int i = 1; i <= 18; i++)
			{
				IEntity body = world.FindEntityByName(string.Format("BeachCasualty_%1", i));
				if (!body || body.IsDeleted())
					continue;
				Physics phys = body.GetPhysics();
				if (phys)
				{
					phys.SetActive(ActiveState.INACTIVE);
					slept++;
				}
			}
		}
		foreach (IEntity sBody : m_aSpawnedCasualties)
		{
			if (!sBody || sBody.IsDeleted())
				continue;
			Physics sPhys = sBody.GetPhysics();
			if (sPhys)
			{
				sPhys.SetActive(ActiveState.INACTIVE);
				slept++;
			}
		}
		PrintFormat("HUSKA_OMAHA | Put %1 settled beach casualty ragdolls to sleep", slept);
	}

	//------------------------------------------------------------------------------------------------
	protected void KillSettledBeachCasualties()
	{
		if (!Replication.IsServer() || !m_bActive)
			return;

		int killed = 0;
		int waterKilled = 0;
		foreach (HUSKA_OMAHA_CasualtyEntry entry : m_aPendingCasualties)
		{
			if (!entry || !entry.m_Entity || entry.m_Entity.IsDeleted())
				continue;

			IEntity body = entry.m_Entity;
			SCR_GarbageSystem garbage = SCR_GarbageSystem.GetByEntityWorld(body);
			if (garbage)
				garbage.UpdateBlacklist(body, true);

			SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.GetDamageManager(body);
			if (dmg)
			{
				SilenceCharacterVoice(body);
				dmg.EnableDamageHandling(true);
				dmg.Kill(Instigator.CreateInstigator(null));
				killed++;
				if (entry.m_bInWater)
					waterKilled++;
			}
		}

		m_iTotalSettledCasualties = killed;
		PrintFormat("HUSKA_OMAHA | Settled fallen US beach casualties: %1 killed (inWater=%2, spawnedTracked=%3)",
			killed, waterKilled, m_aSpawnedCasualties.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected void NudgeBeachCasualtyRagdolls()
	{
		if (!Replication.IsServer() || !m_bActive)
		{
			m_aPendingCasualties.Clear();
			return;
		}

		int nudged = 0;
		foreach (HUSKA_OMAHA_CasualtyEntry entry : m_aPendingCasualties)
		{
			if (!entry || !entry.m_Entity || entry.m_Entity.IsDeleted())
				continue;
			if (entry.m_iPoseStyle == 0)
				continue;

			Physics phys = entry.m_Entity.GetPhysics();
			if (!phys)
				continue;

			phys.SetActive(ActiveState.ACTIVE);
			vector mat[4];
			Math3D.AnglesToMatrix(Vector(entry.m_fYawDeg, 0.0, 0.0), mat);
			vector right = mat[0];
			vector up = Vector(0, 1, 0);
			vector fwd = mat[2];

			vector imp = vector.Zero;
			if (entry.m_iPoseStyle == 1)
				imp = right * 110.0 + up * 40.0;
			else if (entry.m_iPoseStyle == 2)
				imp = fwd * 140.0 + up * 25.0;
			else if (entry.m_iPoseStyle == 3)
				imp = right * -150.0 + up * 35.0;
			else if (entry.m_iPoseStyle == 4)
				imp = fwd * -230.0 + up * 65.0;
			else
				imp = right * 170.0 - fwd * 140.0 + up * 55.0;

			phys.ApplyImpulse(imp);
			nudged++;
		}

		PrintFormat("HUSKA_OMAHA | Applied varied ragdoll poses to %1 fallen US casualties", nudged);
		m_aPendingCasualties.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity EnsureCoxswainSeated(SCR_AIGroup coxGrp, IEntity boat)
	{
		if (!coxGrp || !boat)
			return null;

		IEntity driver = null;
		array<AIAgent> agents = {};
		coxGrp.GetAgents(agents);
		if (!agents.IsEmpty() && agents[0])
			driver = agents[0].GetControlledEntity();

		if (!driver)
			return null;

		SilenceCharacterVoice(driver);

		Vehicle veh = Vehicle.Cast(boat);
		if (veh && veh.GetPilot() == driver)
			return driver;

		CompartmentAccessComponent access = CompartmentAccessComponent.Cast(driver.FindComponent(CompartmentAccessComponent));
		SCR_BaseCompartmentManagerComponent mgr = SCR_BaseCompartmentManagerComponent.Cast(boat.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!access || !mgr)
			return driver;

		array<BaseCompartmentSlot> slots = {};
		mgr.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.IsOccupied())
				continue;
			if (slot.GetType() == ECompartmentType.PILOT)
			{
				access.GetInVehicle(boat, slot, true, -1, ECloseDoorAfterActions.INVALID, true);
				PrintFormat("HUSKA_OMAHA | Seated AI coxswain %1 in pilot slot of %2", driver, boat.GetName());
				break;
			}
		}

		return driver;
	}

	//------------------------------------------------------------------------------------------------
	protected void KillStaticBeachCasualtiesImmediate()
	{
		if (!Replication.IsServer())
			return;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		int killed = 0;
		for (int i = 1; i <= 18; i++)
		{
			IEntity body = world.FindEntityByName(string.Format("BeachCasualty_%1", i));
			if (!body || body.IsDeleted())
				continue;
			AIControlComponent aic = AIControlComponent.Cast(body.FindComponent(AIControlComponent));
			if (aic)
				aic.DeactivateAI();
			SCR_GarbageSystem garbage = SCR_GarbageSystem.GetByEntityWorld(body);
			if (garbage)
				garbage.UpdateBlacklist(body, true);
			SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.GetDamageManager(body);
			if (dmg)
			{
				SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(body);
				if (ch && ch.GetCharacterController() && ch.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
					continue;
				SilenceCharacterVoice(body);
				dmg.EnableDamageHandling(true);
				dmg.Kill(Instigator.CreateInstigator(null));
				killed++;
			}
		}
		if (killed > 0)
			PrintFormat("HUSKA_OMAHA | Immediately killed %1 static BeachCasualty entities (preventing PREGAME aggro)", killed);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetEntityAIActive(IEntity ent, bool active)
	{
		if (!ent || ent.IsDeleted())
			return;
		SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
		if (active && ch && ch.GetCharacterController() && ch.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
			return;
		AIControlComponent aic = AIControlComponent.Cast(ent.FindComponent(AIControlComponent));
		if (!aic)
			return;
		if (active)
			aic.ActivateAI();
		else
			aic.DeactivateAI();
	}

	//------------------------------------------------------------------------------------------------
	protected void SetAllGermanAIActive(bool active, bool includeBluffMGs = true, bool includeHeavyGun = true, bool includeRearBunkers = true)
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		for (int i = 1; i <= SEAWALL_MG_COUNT; i++)
			SetEntityAIActive(world.FindEntityByName(string.Format("MG42_Gunner_%1", i)), active);

		if (includeBluffMGs)
		{
			for (int j = SEAWALL_MG_COUNT + 1; j <= STATIC_MG_COUNT; j++)
				SetEntityAIActive(world.FindEntityByName(string.Format("MG42_Gunner_%1", j)), active);
		}

		if (includeHeavyGun)
			SetEntityAIActive(world.FindEntityByName("HeavyGun_Gunner_1"), active);

		SetEntityAIActive(world.FindEntityByName("Officer_WN62"), active);
		SetEntityAIActive(world.FindEntityByName("Sentry_Mark_West"), active);
		SetEntityAIActive(world.FindEntityByName("Sentry_Mark_East"), active);
		for (int r = 1; r <= 6; r++)
			SetEntityAIActive(world.FindEntityByName(string.Format("Sentry_RIF_%1", r)), active);
		for (int m = 1; m <= 10; m++)
			SetEntityAIActive(world.FindEntityByName(string.Format("Sentry_MG_%1", m)), active);

		string cqbNames[8] = { "BunkerCQB_1a", "BunkerCQB_1b", "BunkerCQB_6a", "BunkerCQB_6b", "BunkerCQB_Guna", "BunkerCQB_Gunb", "BunkerCQB_Longa", "BunkerCQB_Longb" };
		for (int c = 0; c < 8; c++)
			SetEntityAIActive(world.FindEntityByName(cqbNames[c]), active);

		int grpCount = 11;
		if (!includeRearBunkers)
			grpCount = 6;
		string grpNames[11] = {
			"OPFOR_Seawall_1", "OPFOR_Seawall_2", "OPFOR_Seawall_3",
			"OPFOR_Bluff_1", "OPFOR_Bluff_2", "OPFOR_Bluff_3",
			"OPFOR_Bunker_1", "OPFOR_Bunker_6", "OPFOR_Bunker_Gun", "OPFOR_Bunker_Long",
			"OPFOR_Bluff_Reserve"
		};
		for (int gIdx = 0; gIdx < grpCount; gIdx++)
		{
			SCR_AIGroup grp = SCR_AIGroup.Cast(world.FindEntityByName(grpNames[gIdx]));
			if (!grp)
				continue;
			array<AIAgent> agents = {};
			grp.GetAgents(agents);
			foreach (AIAgent ag : agents)
			{
				if (ag)
					SetEntityAIActive(ag.GetControlledEntity(), active);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void WakeRearBunkerDefenders()
	{
		if (!Replication.IsServer() || m_bRearBunkersAwake || m_bBunkersSecured)
			return;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;
		m_bRearBunkersAwake = true;
		string rearGroups[5] = { "OPFOR_Bunker_1", "OPFOR_Bunker_6", "OPFOR_Bunker_Gun", "OPFOR_Bunker_Long", "OPFOR_Bluff_Reserve" };
		int woke = 0;
		for (int i = 0; i < 5; i++)
		{
			SCR_AIGroup grp = SCR_AIGroup.Cast(world.FindEntityByName(rearGroups[i]));
			if (!grp)
				continue;
			array<AIAgent> agents = {};
			grp.GetAgents(agents);
			foreach (AIAgent ag : agents)
			{
				if (!ag)
					continue;
				SetEntityAIActive(ag.GetControlledEntity(), true);
				woke++;
			}
		}
		ApplyGermanAIContainment();
		PrintFormat("HUSKA_OMAHA | Staged wake-up: activated %1 rear bunker/reserve defenders", woke);
	}

	//------------------------------------------------------------------------------------------------
	protected void FreezeGermanAIForPregame()
	{
		if (!Replication.IsServer() || m_bAssaultLaunched)
			return;
		SetAllGermanAIActive(false, true, true, true);
		Print("HUSKA_OMAHA | German AI frozen for PREGAME (zero friendly fire / wandering)");
	}

	//------------------------------------------------------------------------------------------------
	protected void ActivateGermanDefendersAfterCasualties()
	{
		if (!Replication.IsServer() || !m_bActive || m_bBunkersSecured)
			return;
		m_bDefendersActivated = true;
		SeatAllMGGunners();
		SetAllGermanAIActive(true, false, false, false);
		ApplyGermanAIContainment();
		ApplyMGSkillToAllGermanMGs();
		Print("HUSKA_OMAHA | German seawall & bluff defenders activated (casualties settled; rear bunkers sleeping until seawall breach, bluff MGs +18s, PaK 36 +65s)");
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectWireChildren(IEntity root, array<IEntity> toDelete, int depth = 0)
	{
		if (!root || depth > 5)
			return;
		IEntity child = root.GetChildren();
		int guard = 0;
		while (child && guard < 64)
		{
			bool matched = false;
			EntityPrefabData pData = child.GetPrefabData();
			if (pData)
			{
				string pn = pData.GetPrefabName();
				if (pn.Contains("BarbedWire") || pn.Contains("BarbedTape") || pn.Contains("BarbWire"))
				{
					if (!toDelete.Contains(child))
						toDelete.Insert(child);
					matched = true;
				}
			}
			if (!matched)
				CollectWireChildren(child, toDelete, depth + 1);
			child = child.GetSibling();
			guard++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnWireQueryEntity(IEntity ent)
	{
		if (!ent || ent.IsDeleted())
			return true;
		EntityPrefabData pData = ent.GetPrefabData();
		if (pData)
		{
			string pn = pData.GetPrefabName();
			if (pn.Contains("BarbedWire") || pn.Contains("BarbedTape") || pn.Contains("BarbWire"))
			{
				if (!m_aWireQueryHits.Contains(ent))
					m_aWireQueryHits.Insert(ent);
			}
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void StripRearFortificationWire()
	{
		if (!Replication.IsServer() || m_bRearWireStripped)
			return;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		string fortNames[4] = { "AUX_MG_1", "AUX_MG_2", "DrawBlock_Logs_W", "WN62_CamoBunker_W" };
		m_aWireQueryHits.Clear();
		for (int i = 0; i < 4; i++)
		{
			IEntity fort = world.FindEntityByName(fortNames[i]);
			if (!fort || fort.IsDeleted())
				continue;
			CollectWireChildren(fort, m_aWireQueryHits, 0);
			world.QueryEntitiesBySphere(fort.GetOrigin(), 12.0, OnWireQueryEntity);
		}

		int removed = 0;
		foreach (IEntity wireEnt : m_aWireQueryHits)
		{
			if (wireEnt && !wireEnt.IsDeleted())
			{
				SCR_EntityHelper.DeleteEntityAndChildren(wireEnt);
				removed++;
			}
		}
		m_aWireQueryHits.Clear();
		m_bRearWireStripped = true;
		PrintFormat("HUSKA_OMAHA | Stripped %1 embedded rear barbed-wire strand(s) from German fortifications", removed);
	}

	//------------------------------------------------------------------------------------------------
	protected int LockCompartmentsInHierarchy(IEntity root, int depth = 0)
	{
		if (!root || depth > 5)
			return 0;
		int locked = 0;
		BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(root.FindComponent(BaseCompartmentManagerComponent));
		if (mgr)
		{
			array<BaseCompartmentSlot> slots = {};
			mgr.GetCompartments(slots);
			foreach (BaseCompartmentSlot sl : slots)
			{
				if (sl && sl.IsCompartmentAccessible())
				{
					sl.SetCompartmentAccessible(false);
					locked++;
				}
			}
		}
		IEntity child = root.GetChildren();
		int guard = 0;
		while (child && guard < 64)
		{
			locked += LockCompartmentsInHierarchy(child, depth + 1);
			child = child.GetSibling();
			guard++;
		}
		return locked;
	}

	//------------------------------------------------------------------------------------------------
	protected void LockDecorativeEmplacementsFromAI()
	{
		if (!Replication.IsServer())
			return;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		string decNames[5] = { "WN62_MortarPit", "WN62_Flak38", "RIDGE_LeFH18", "AUX_MG_1", "AUX_MG_2" };
		int totalLocked = 0;
		for (int i = 0; i < 5; i++)
		{
			IEntity ent = world.FindEntityByName(decNames[i]);
			if (!ent || ent.IsDeleted())
				continue;
			totalLocked += LockCompartmentsInHierarchy(ent, 0);
		}
		if (totalLocked > 0)
			PrintFormat("HUSKA_OMAHA | Locked %1 unmanned decorative emplacement seat(s) to prevent AI self-kills", totalLocked);
	}

	//------------------------------------------------------------------------------------------------
	protected void AttachGunnerSentryPost(IEntity gunner)
	{
		if (!gunner || gunner.IsDeleted() || m_aGunnerPostOwners.Contains(gunner))
			return;
		GC_StaticSentrySettings settings = new GC_StaticSentrySettings();
		settings.m_bFightFromPost = true;
		settings.m_bDuck = false;
		settings.m_fReturnDistance = 3.0;
		GC_StaticSentryPost post = GC_StaticSentryPost.Hold(gunner, settings);
		if (post)
		{
			m_aGunnerPosts.Insert(post);
			m_aGunnerPostOwners.Insert(gunner);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyGermanAIContainment()
	{
		if (!Replication.IsServer() || !m_bActive)
			return;

		int capped = 0;
		foreach (SCR_AIGroup grp : m_aCachedSeawallGroups)
		{
			if (!grp || grp.IsDeleted())
				continue;
			SCR_AIGroupUtilityComponent util = grp.GetGroupUtilityComponent();
			if (util)
			{
				util.SetMaxAutonomousDistance(3.5);
				capped++;
			}
		}
		foreach (SCR_AIGroup grpB : m_aCachedBluffGroups)
		{
			if (!grpB || grpB.IsDeleted())
				continue;
			SCR_AIGroupUtilityComponent utilB = grpB.GetGroupUtilityComponent();
			if (utilB)
			{
				utilB.SetMaxAutonomousDistance(5.0);
				capped++;
			}
		}
		PrintFormat("HUSKA_OMAHA | Applied autonomous combat distance cap to %1/11 German squads", capped);
	}

	//------------------------------------------------------------------------------------------------
	protected void CancelUnitAutonomousMove(IEntity unit)
	{
		if (!unit || unit.IsDeleted())
			return;
		AIControlComponent aic = AIControlComponent.Cast(unit.FindComponent(AIControlComponent));
		if (!aic)
			return;
		AIAgent agent = aic.GetAIAgent();
		if (!agent)
			return;
		SCR_AIUtilityComponent util = SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
		if (!util)
			return;
		util.SetStateAllActionsOfType(SCR_AIMoveAndInvestigateBehavior, EAIActionState.FAILED);
		util.SetStateAllActionsOfType(SCR_AIMoveIndividuallyBehavior, EAIActionState.FAILED);
		SCR_AIBehaviorBase cur = util.GetCurrentBehavior();
		if (cur)
			cur.m_bUseCombatMove = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void LeashGroupAgents(SCR_AIGroup grp, float softZ, float maxZ, float safeZ, BaseWorld world, inout int leashed)
	{
		if (!grp || grp.IsDeleted())
			return;
		array<AIAgent> agents = {};
		grp.GetAgents(agents);
		vector grpOrigin = grp.GetOrigin();
		foreach (AIAgent ag : agents)
		{
			if (!ag)
				continue;
			IEntity ae = ag.GetControlledEntity();
			if (!ae || ae.IsDeleted())
				continue;
			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ae);
			if (ch && ch.GetCharacterController())
			{
				ECharacterLifeState ls = ch.GetCharacterController().GetLifeState();
				if (ls == ECharacterLifeState.DEAD || ls == ECharacterLifeState.INCAPACITATED)
					continue;
			}
			if (CompartmentAccessComponent.GetVehicleIn(ae))
				continue;

			vector pos = ae.GetOrigin();
			if (pos[2] <= softZ)
				continue;

			// Soft buffer: cancel combat-move/investigate orders before AI ever reaches barbed wire
			CancelUnitAutonomousMove(ae);
			if (pos[2] <= maxZ)
				continue;

			// Emergency failsafe only if an AI still pushes into the wire edge
			float targetZ = safeZ;
			if (grpOrigin[2] < targetZ)
				targetZ = grpOrigin[2];
			float targetX = Math.Clamp(pos[0], 4355.0, 4595.0);
			float surfY = world.GetSurfaceY(targetX, targetZ);
			vector safePos = Vector(targetX, pos[1], targetZ);
			if (surfY > -200.0)
				safePos[1] = surfY + 0.05;
			ae.SetOrigin(safePos);
			leashed++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TickGermanAIContainment()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		if (!m_bRearBunkersAwake)
		{
			PlayerManager pm = GetGame().GetPlayerManager();
			if (pm)
			{
				array<int> pids = {};
				pm.GetPlayers(pids);
				foreach (int pid : pids)
				{
					SCR_ChimeraCharacter pCh = SCR_ChimeraCharacter.Cast(pm.GetPlayerControlledEntity(pid));
					if (!pCh || pCh.GetFactionKey() != "US")
						continue;
					if (pCh.GetCharacterController() && pCh.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
						continue;
					if (pCh.GetOrigin()[2] < 4520.0)
					{
						WakeRearBunkerDefenders();
						break;
					}
				}
			}
		}

		int leashed = 0;
		foreach (SCR_AIGroup sGrp : m_aCachedSeawallGroups)
			LeashGroupAgents(sGrp, SEAWALL_SOFT_Z, SEAWALL_MAX_Z, 4515.0, world, leashed);

		foreach (SCR_AIGroup bGrp : m_aCachedBluffGroups)
			LeashGroupAgents(bGrp, BLUFF_SOFT_Z, BLUFF_MAX_Z, 4458.0, world, leashed);

		// Also pull back any unseated turret gunner who somehow wandered north of the seawall
		for (int i = 0; i < m_aCachedGunners.Count() && i < m_aCachedTurrets.Count(); i++)
		{
			IEntity gunner = m_aCachedGunners[i];
			IEntity turret = m_aCachedTurrets[i];
			if (!gunner || !turret || gunner.IsDeleted() || turret.IsDeleted())
				continue;
			if (CompartmentAccessComponent.GetVehicleIn(gunner))
				continue;
			if (gunner.GetOrigin()[2] <= SEAWALL_SOFT_Z)
				continue;
			SCR_ChimeraCharacter gCh = SCR_ChimeraCharacter.Cast(gunner);
			if (gCh && gCh.GetCharacterController() && gCh.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
				continue;
			CancelUnitAutonomousMove(gunner);
			if (gunner.GetOrigin()[2] <= SEAWALL_MAX_Z)
				continue;
			vector tFwd = turret.GetTransformAxis(2);
			tFwd[1] = 0.0;
			if (tFwd.NormalizeSize() < 0.01)
				tFwd = vector.Forward;
			vector backPos = turret.GetOrigin() - tFwd * 1.1;
			float bSurf = world.GetSurfaceY(backPos[0], backPos[2]);
			if (bSurf > -200.0)
				backPos[1] = bSurf + 0.05;
			gunner.SetOrigin(backPos);
			leashed++;
		}

		// Keep disembarked US assault AI holding lower-beach cover well clear of WIRE_L1 (Z=4600)
		foreach (IEntity aiSol : m_aAssaultAISoldiers)
		{
			if (!aiSol || aiSol.IsDeleted())
				continue;
			if (CompartmentAccessComponent.GetVehicleIn(aiSol) != null)
				continue;
			SCR_ChimeraCharacter aiCh = SCR_ChimeraCharacter.Cast(aiSol);
			if (aiCh && aiCh.GetCharacterController())
			{
				ECharacterLifeState ls = aiCh.GetCharacterController().GetLifeState();
				if (ls == ECharacterLifeState.DEAD || ls == ECharacterLifeState.INCAPACITATED)
					continue;
			}
			vector aiPos = aiSol.GetOrigin();
			if (aiPos[2] >= US_AI_WIRE_SOFT_Z)
				continue;
			CancelUnitAutonomousMove(aiSol);
			if (aiPos[2] >= US_AI_WIRE_MIN_Z)
				continue;
			float safeZ = 4612.0;
			float safeY = world.GetSurfaceY(aiPos[0], safeZ);
			vector holdPos = Vector(aiPos[0], aiPos[1], safeZ);
			if (safeY > -200.0)
				holdPos[1] = safeY + 0.05;
			aiSol.SetOrigin(holdPos);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity GetTurretOccupantInHierarchy(IEntity root, int depth = 0)
	{
		if (!root || depth > 3)
			return null;
		BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(root.FindComponent(BaseCompartmentManagerComponent));
		if (mgr)
		{
			array<BaseCompartmentSlot> slots = {};
			mgr.GetCompartments(slots);
			foreach (BaseCompartmentSlot sl : slots)
			{
				if (sl && sl.IsOccupied() && sl.GetType() == ECompartmentType.TURRET)
					return sl.GetOccupant();
			}
		}
		IEntity child = root.GetChildren();
		int guard = 0;
		while (child && guard < 16)
		{
			IEntity occ = GetTurretOccupantInHierarchy(child, depth + 1);
			if (occ)
				return occ;
			child = child.GetSibling();
			guard++;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatMGRange(int startIdx, int endIdx)
	{
		if (!Replication.IsServer() || !m_bActive)
			return;

		BaseWorld world = GetGame().GetWorld();
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!world)
			return;

		int seated = 0;
		for (int i = startIdx; i <= endIdx; i++)
		{
			IEntity turret = world.FindEntityByName(string.Format("MG42_Turret_%1", i));
			IEntity gunner = world.FindEntityByName(string.Format("MG42_Gunner_%1", i));
			if (!turret || !gunner || gunner.IsDeleted() || turret.IsDeleted())
			{
				PrintFormat("HUSKA_OMAHA | MG %1 missing turret=%2 gunner=%3", i, (turret != null), (gunner != null));
				continue;
			}

			// If already occupied by a living AI (e.g., nearby squad gunner claimed MG_14), treat as manned cleanly
			IEntity existingOcc = GetTurretOccupantInHierarchy(turret);
			if (existingOcc && !existingOcc.IsDeleted())
			{
				if (!pm || pm.GetPlayerIdFromControlledEntity(existingOcc) <= 0)
				{
					ApplyMGRookieSkill(existingOcc, true);
					AttachGunnerSentryPost(existingOcc);
				}
				seated++;
				continue;
			}

			SCR_ChimeraCharacter gCh = SCR_ChimeraCharacter.Cast(gunner);
			if (gCh && gCh.GetCharacterController() && gCh.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
			{
				PrintFormat("HUSKA_OMAHA | MG %1 gunner MG42_Gunner_%1 is DEAD before seating!", i, i);
				continue;
			}

			IEntity curVeh = CompartmentAccessComponent.GetVehicleIn(gunner);
			if (curVeh == turret || (curVeh && curVeh.GetRootParent() == turret))
			{
				ApplyMGRookieSkill(gunner, true);
				AttachGunnerSentryPost(gunner);
				seated++;
				continue;
			}

			AIControlComponent aic = AIControlComponent.Cast(gunner.FindComponent(AIControlComponent));
			if (aic && m_bDefendersActivated && i <= SEAWALL_MG_COUNT)
				aic.ActivateAI();

			// Keep gunners within 1.1m behind their turret so moved/bluff emplacements never fail distance checks
			vector tPos = turret.GetOrigin();
			vector tFwd = turret.GetTransformAxis(2);
			tFwd[1] = 0.0;
			if (tFwd.NormalizeSize() < 0.01)
				tFwd = vector.Forward;
			if (vector.DistanceXZ(gunner.GetOrigin(), tPos) > 1.5)
			{
				vector gPos = tPos - tFwd * 1.1;
				float gSurf = world.GetSurfaceY(gPos[0], gPos[2]);
				if (gSurf > -200.0)
					gPos[1] = gSurf + 0.05;
				else
					gPos[1] = tPos[1];
				gunner.SetOrigin(gPos);
			}

			CompartmentAccessComponent access = CompartmentAccessComponent.Cast(gunner.FindComponent(CompartmentAccessComponent));
			string diag = "";
			bool ok = TrySeatInEntityHierarchy(turret, access, diag);
			if (!ok)
			{
				// Retry closer behind turret (avoids sandbag/lip obstruction blocking initial seat attempt)
				vector retryPos = tPos - tFwd * 0.6;
				float rSurf = world.GetSurfaceY(retryPos[0], retryPos[2]);
				if (rSurf > -200.0)
					retryPos[1] = rSurf + 0.1;
				else
					retryPos[1] = tPos[1];
				gunner.SetOrigin(retryPos);
				ok = TrySeatInEntityHierarchy(turret, access, diag);
			}
			if (!ok)
			{
				gunner.SetOrigin(tPos + Vector(0, 0.25, 0));
				ok = TrySeatInEntityHierarchy(turret, access, diag);
			}

			if (ok)
			{
				seated++;
				ApplyMGRookieSkill(gunner, true);
				AttachGunnerSentryPost(gunner);
				PrintFormat("HUSKA_OMAHA | Seated MG42_Gunner_%1 in MG42_Turret_%1", i, i);
			}
			else
			{
				int ls = -1;
				if (gCh && gCh.GetCharacterController())
					ls = gCh.GetCharacterController().GetLifeState();
				PrintFormat("HUSKA_OMAHA | MG %1 seating FAILED: tPos=%2 gPos=%3 dist=%4 ls=%5 curVeh=%6 %7",
					i, tPos, gunner.GetOrigin(), vector.DistanceXZ(tPos, gunner.GetOrigin()), ls, (curVeh != null), diag);
			}
		}

		PrintFormat("HUSKA_OMAHA | MG turrets [%1..%2] manned: %3/%4", startIdx, endIdx, seated, (endIdx - startIdx + 1));
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatAllMGGunners()
	{
		SeatMGRange(1, STATIC_MG_COUNT);
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatStaticMGGunners()
	{
		SeatMGRange(1, SEAWALL_MG_COUNT);
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatBluffMGGunners()
	{
		SeatMGRange(SEAWALL_MG_COUNT + 1, STATIC_MG_COUNT);
	}

	//------------------------------------------------------------------------------------------------
	protected void DeactivateBluffMGGunners()
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;
		for (int i = SEAWALL_MG_COUNT + 1; i <= STATIC_MG_COUNT; i++)
		{
			IEntity gunner = world.FindEntityByName(string.Format("MG42_Gunner_%1", i));
			if (!gunner || gunner.IsDeleted())
				continue;
			AIControlComponent aic = AIControlComponent.Cast(gunner.FindComponent(AIControlComponent));
			if (aic)
				aic.DeactivateAI();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ActivateBluffMGGunners()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;
		int activated = 0;
		for (int i = SEAWALL_MG_COUNT + 1; i <= STATIC_MG_COUNT; i++)
		{
			IEntity gunner = world.FindEntityByName(string.Format("MG42_Gunner_%1", i));
			if (!gunner || gunner.IsDeleted())
				continue;
			SCR_ChimeraCharacter gCh = SCR_ChimeraCharacter.Cast(gunner);
			if (gCh && gCh.GetCharacterController() && gCh.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
				continue;
			AIControlComponent aic = AIControlComponent.Cast(gunner.FindComponent(AIControlComponent));
			if (aic)
			{
				aic.ActivateAI();
				activated++;
			}
		}
		PrintFormat("HUSKA_OMAHA | Activated %1/%2 bluff MG gunners (T+%3s crescendo)", activated, (STATIC_MG_COUNT - SEAWALL_MG_COUNT), BLUFF_MG_DELAY_MS / 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! Periodic 15s watchdog re-seating any living unseated MG42/MG34 gunner back into his unoccupied turret
	protected void TickMGWatchdog()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		int startIdx = 1;
		if (m_bBeachSeizedFired)
			startIdx = SEAWALL_MG_COUNT + 1;

		int reseated = 0;
		string reseatedIds = "";
		for (int i = startIdx; i <= STATIC_MG_COUNT; i++)
		{
			int cacheIdx = i - 1;
			if (cacheIdx < 0 || cacheIdx >= m_aCachedTurrets.Count() || cacheIdx >= m_aCachedGunners.Count())
				continue;
			IEntity turret = m_aCachedTurrets[cacheIdx];
			IEntity gunner = m_aCachedGunners[cacheIdx];
			if (!turret || !gunner || turret.IsDeleted() || gunner.IsDeleted())
				continue;

			SCR_DamageManagerComponent tDmg = SCR_DamageManagerComponent.GetDamageManager(turret);
			if (tDmg && tDmg.GetState() == EDamageState.DESTROYED)
				continue;

			SCR_ChimeraCharacter gCh = SCR_ChimeraCharacter.Cast(gunner);
			if (gCh && gCh.GetCharacterController())
			{
				ECharacterLifeState ls = gCh.GetCharacterController().GetLifeState();
				if (ls == ECharacterLifeState.DEAD || ls == ECharacterLifeState.INCAPACITATED)
					continue;
			}

			IEntity curVeh = CompartmentAccessComponent.GetVehicleIn(gunner);
			if (curVeh == turret || (curVeh && curVeh.GetRootParent() == turret))
				continue;

			// Never eject a player or another living AI already manning the turret
			if (GetTurretOccupantInHierarchy(turret) != null)
				continue;

			vector tPos = turret.GetOrigin();
			if (vector.DistanceXZ(gunner.GetOrigin(), tPos) > 2.0)
			{
				vector tFwd = turret.GetTransformAxis(2);
				tFwd[1] = 0.0;
				if (tFwd.NormalizeSize() < 0.01)
					tFwd = vector.Forward;
				vector gPos = tPos - tFwd * 1.1;
				float gSurf = world.GetSurfaceY(gPos[0], gPos[2]);
				if (gSurf > -200.0)
					gPos[1] = gSurf + 0.05;
				else
					gPos[1] = tPos[1];
				gunner.SetOrigin(gPos);
			}

			CompartmentAccessComponent access = CompartmentAccessComponent.Cast(gunner.FindComponent(CompartmentAccessComponent));
			string diag = "";
			if (TrySeatInEntityHierarchy(turret, access, diag))
			{
				ApplyMGRookieSkill(gunner, true);
				AttachGunnerSentryPost(gunner);
				reseated++;
				if (reseatedIds.IsEmpty())
					reseatedIds = i.ToString();
				else
					reseatedIds += "," + i.ToString();
			}
		}

		if (reseated > 0)
			PrintFormat("HUSKA_OMAHA | MG watchdog re-seated %1 living gunner(s): [%2]", reseated, reseatedIds);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyMGRookieSkill(IEntity gunner, bool isStaticTurret)
	{
		if (!gunner || gunner.IsDeleted())
			return;

		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(gunner.FindComponent(SCR_AICombatComponent));
		if (combat)
		{
			combat.SetAISkill(EAISkill.ROOKIE);
			if (isStaticTurret)
				combat.GC_KeepSpawnedGunnerSeated();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyMGSkillToAllGermanMGs()
	{
		if (!Replication.IsServer() || !m_bActive)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		for (int i = 1; i <= STATIC_MG_COUNT; i++)
		{
			ApplyMGRookieSkill(world.FindEntityByName(string.Format("MG42_Gunner_%1", i)), true);
		}
		for (int s = 1; s <= 10; s++)
		{
			ApplyMGRookieSkill(world.FindEntityByName(string.Format("Sentry_MG_%1", s)), false);
		}

		string grpNames[11] = {
			"OPFOR_Seawall_1", "OPFOR_Seawall_2", "OPFOR_Seawall_3",
			"OPFOR_Bluff_1", "OPFOR_Bluff_2", "OPFOR_Bluff_3",
			"OPFOR_Bunker_1", "OPFOR_Bunker_6", "OPFOR_Bunker_Gun", "OPFOR_Bunker_Long",
			"OPFOR_Bluff_Reserve"
		};
		for (int g = 0; g < 11; g++)
		{
			SCR_AIGroup grp = SCR_AIGroup.Cast(world.FindEntityByName(grpNames[g]));
			if (!grp)
				continue;
			array<AIAgent> agents = {};
			grp.GetAgents(agents);
			foreach (AIAgent ag : agents)
			{
				if (!ag)
					continue;
				IEntity ae = ag.GetControlledEntity();
				if (!ae || !ae.GetPrefabData())
					continue;
				if (ae.GetPrefabData().GetPrefabName().Contains("GER_709_MG42"))
					ApplyMGRookieSkill(ae, false);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool RefillWeaponMuzzles(BaseWeaponComponent weapon, bool doRefill, out int preAmmo, out int postAmmo, out int maxAmmo)
	{
		preAmmo = 0;
		postAmmo = 0;
		maxAmmo = 0;
		if (!weapon)
			return false;

		array<BaseMuzzleComponent> muzzles = {};
		weapon.GetMuzzlesList(muzzles);
		bool found = false;
		foreach (BaseMuzzleComponent muzzle : muzzles)
		{
			if (!muzzle)
				continue;
			BaseMagazineComponent mag = muzzle.GetMagazine();
			if (!mag)
				continue;
			found = true;
			int cur = mag.GetAmmoCount();
			int mx = mag.GetMaxAmmoCount();
			preAmmo += cur;
			maxAmmo += mx;
			if (doRefill && mx > 0 && cur <= (int)(mx * 0.6))
			{
				mag.SetAmmoCount(mx);
				postAmmo += mx;
			}
			else
			{
				postAmmo += cur;
			}
		}
		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected bool RefillHierarchyWeapons(IEntity root, bool doRefill, out int preAmmo, out int postAmmo, out int maxAmmo, int depth = 0)
	{
		preAmmo = 0;
		postAmmo = 0;
		maxAmmo = 0;
		if (!root || depth > 4)
			return false;

		bool found = false;
		BaseWeaponComponent w = BaseWeaponComponent.Cast(root.FindComponent(BaseWeaponComponent));
		if (w)
		{
			int wPre, wPost, wMax;
			if (RefillWeaponMuzzles(w, doRefill, wPre, wPost, wMax))
			{
				found = true;
				preAmmo += wPre;
				postAmmo += wPost;
				maxAmmo += wMax;
			}
		}

		IEntity child = root.GetChildren();
		int guard = 0;
		while (child && guard < 24)
		{
			int cPre, cPost, cMax;
			if (RefillHierarchyWeapons(child, doRefill, cPre, cPost, cMax, depth + 1))
			{
				found = true;
				preAmmo += cPre;
				postAmmo += cPost;
				maxAmmo += cMax;
			}
			child = child.GetSibling();
			guard++;
		}
		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected TurretControllerComponent FindTurretControllerInHierarchy(IEntity root, int depth = 0)
	{
		if (!root || depth > 3)
			return null;
		TurretControllerComponent tc = TurretControllerComponent.Cast(root.FindComponent(TurretControllerComponent));
		if (tc)
			return tc;
		IEntity child = root.GetChildren();
		int guard = 0;
		while (child && guard < 16)
		{
			TurretControllerComponent found = FindTurretControllerInHierarchy(child, depth + 1);
			if (found)
				return found;
			child = child.GetSibling();
			guard++;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps all AI-manned static MG42/MG34 belts topped up and applies subtle random aim sway while firing
	protected void TickMGTurretSpreadAndAmmo()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return;

		for (int idx = 0; idx < m_aCachedTurrets.Count() && idx < m_aCachedTurretControllers.Count(); idx++)
		{
			int i = idx + 1;
			IEntity turret = m_aCachedTurrets[idx];
			if (!turret || turret.IsDeleted())
				continue;

			SCR_DamageManagerComponent tDmg = SCR_DamageManagerComponent.GetDamageManager(turret);
			if (tDmg && tDmg.GetState() == EDamageState.DESTROYED)
				continue;

			TurretControllerComponent ctrl = m_aCachedTurretControllers[idx];
			if (!ctrl)
				continue;

			BaseCompartmentSlot slot = ctrl.GetCompartmentSlot();
			if (!slot || !slot.IsOccupied())
				continue;

			IEntity occ = slot.GetOccupant();
			if (!occ || occ.IsDeleted())
				continue;
			// Never interfere with or grant infinite ammo to a US player on a captured MG
			if (pm.GetPlayerIdFromControlledEntity(occ) > 0)
				continue;

			SCR_ChimeraCharacter oCh = SCR_ChimeraCharacter.Cast(occ);
			if (oCh && oCh.GetCharacterController() && oCh.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
				continue;

			int preAmmo, postAmmo, maxAmmo;
			if (!RefillHierarchyWeapons(turret, true, preAmmo, postAmmo, maxAmmo))
				continue;

			int prevAmmo = preAmmo;
			bool hasPrev = m_mLastTurretAmmo.Find(i, prevAmmo);
			bool justFired = (hasPrev && preAmmo < prevAmmo);
			m_mLastTurretAmmo.Set(i, postAmmo);

			if (justFired)
			{
				TurretComponent tc = ctrl.GetTurretComponent();
				if (tc)
				{
					vector curDeg = tc.GetAimingRotation();
					float yawRad = (curDeg[0] + Math.RandomFloat(-MG_SWAY_YAW_DEG, MG_SWAY_YAW_DEG)) * Math.DEG2RAD;
					float pitchRad = (curDeg[1] + Math.RandomFloat(-MG_SWAY_PITCH_DEG, MG_SWAY_PITCH_DEG)) * Math.DEG2RAD;
					ctrl.SetAimingAngles(yawRad, pitchRad);
					tc.SetAimingRotation(Vector(yawRad, pitchRad, 0.0));
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RefillCharacterMGs(IEntity unit)
	{
		if (!unit || unit.IsDeleted())
			return;
		SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(unit);
		if (!ch || !ch.GetCharacterController() || ch.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
			return;

		BaseWeaponManagerComponent wMgr = BaseWeaponManagerComponent.Cast(unit.FindComponent(BaseWeaponManagerComponent));
		if (!wMgr)
			return;
		array<IEntity> weapons = {};
		wMgr.GetWeaponsList(weapons);
		foreach (IEntity wepEnt : weapons)
		{
			if (!wepEnt)
				continue;
			BaseWeaponComponent wComp = BaseWeaponComponent.Cast(wepEnt.FindComponent(BaseWeaponComponent));
			if (!wComp)
				continue;
			int wPre, wPost, wMax;
			RefillWeaponMuzzles(wComp, true, wPre, wPost, wMax);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps all living handheld German MG42 sentries and squad gunners topped up (unlimited ammo)
	protected void TickHandheldMGAmmo()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		foreach (IEntity sentry : m_aCachedSentryMGs)
			RefillCharacterMGs(sentry);

		foreach (SCR_AIGroup sGrp : m_aCachedSeawallGroups)
		{
			if (!sGrp || sGrp.IsDeleted())
				continue;
			array<AIAgent> sAgents = {};
			sGrp.GetAgents(sAgents);
			foreach (AIAgent sAg : sAgents)
			{
				if (!sAg)
					continue;
				IEntity sAe = sAg.GetControlledEntity();
				if (sAe && sAe.GetPrefabData() && sAe.GetPrefabData().GetPrefabName().Contains("GER_709_MG42"))
					RefillCharacterMGs(sAe);
			}
		}

		foreach (SCR_AIGroup bGrp : m_aCachedBluffGroups)
		{
			if (!bGrp || bGrp.IsDeleted())
				continue;
			array<AIAgent> bAgents = {};
			bGrp.GetAgents(bAgents);
			foreach (AIAgent bAg : bAgents)
			{
				if (!bAg)
					continue;
				IEntity bAe = bAg.GetControlledEntity();
				if (bAe && bAe.GetPrefabData() && bAe.GetPrefabData().GetPrefabName().Contains("GER_709_MG42"))
					RefillCharacterMGs(bAe);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasLivingPlayersInside(IEntity boat)
	{
		if (!boat || boat.IsDeleted())
			return false;

		SCR_BaseCompartmentManagerComponent mgr = SCR_BaseCompartmentManagerComponent.Cast(boat.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!mgr)
			return false;

		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return false;

		array<BaseCompartmentSlot> slots = {};
		mgr.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || !slot.IsOccupied())
				continue;
			IEntity occ = slot.GetOccupant();
			if (!occ)
				continue;
			int pid = pm.GetPlayerIdFromControlledEntity(occ);
			if (pid <= 0)
				continue;
			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(occ);
			if (!ch || !ch.GetCharacterController() || ch.GetCharacterController().GetLifeState() != ECharacterLifeState.DEAD)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasLivingUSPlayerNear(vector pos, float radius)
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return false;

		array<int> playerIds = {};
		pm.GetPlayers(playerIds);
		foreach (int pid : playerIds)
		{
			IEntity ent = pm.GetPlayerControlledEntity(pid);
			if (!ent || ent.IsDeleted())
				continue;
			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
			if (!ch)
				continue;
			CharacterControllerComponent cc = ch.GetCharacterController();
			if (!cc || cc.GetLifeState() == ECharacterLifeState.DEAD)
				continue;
			FactionAffiliationComponent fac = FactionAffiliationComponent.Cast(ch.FindComponent(FactionAffiliationComponent));
			if (!fac || !fac.GetAffiliatedFaction() || fac.GetAffiliatedFaction().GetFactionKey() != "US")
				continue;
			if (vector.DistanceXZ(ch.GetOrigin(), pos) <= radius)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteTempEntity(IEntity ent)
	{
		if (!ent)
			return;
		m_aSpawnedTemp.RemoveItem(ent);
		if (!ent.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(ent);
	}

	//------------------------------------------------------------------------------------------------
	protected void TrackTempFX(IEntity ent, int lifetimeMs = 45000)
	{
		if (!ent)
			return;
		m_aSpawnedTemp.Insert(ent);
		ScriptCallQueue q = GetGame().GetCallqueue();
		if (q)
			q.CallLater(DeleteTempEntity, lifetimeMs, false, ent);
	}

	//------------------------------------------------------------------------------------------------
	protected void PruneOldReinfBoats()
	{
		for (int i = m_aReinfBoats.Count() - 1; i >= 0; i--)
		{
			HUSKA_OMAHA_TrackedBoat tb = m_aReinfBoats[i];
			if (!tb || !tb.m_Boat || tb.m_Boat.IsDeleted())
				m_aReinfBoats.Remove(i);
		}

		// Once more than 3 reinforcement boats exist, also allow pruning empty beached Wave 1 hulls
		if (m_aReinfBoats.Count() > 3)
		{
			for (int j = m_aTrackedBoats.Count() - 1; j >= 0; j--)
			{
				HUSKA_OMAHA_TrackedBoat wb = m_aTrackedBoats[j];
				if (!wb || m_aReinfBoats.Contains(wb))
					continue;
				if (wb.m_bBeached && wb.m_Boat && !wb.m_Boat.IsDeleted() && !HasLivingPlayersInside(wb.m_Boat) && !HasLivingUSPlayerNear(wb.m_Boat.GetOrigin(), 8.0))
				{
					IEntity oldW = wb.m_Boat;
					IEntity oldWCox = wb.m_Coxswain;
					SCR_AIGroup oldWGrp = wb.m_CoxswainGroup;
					m_aTrackedBoats.RemoveOrdered(j);
					if (oldWCox && !oldWCox.IsDeleted())
						SCR_EntityHelper.DeleteEntityAndChildren(oldWCox);
					if (oldWGrp && !oldWGrp.IsDeleted())
						SCR_EntityHelper.DeleteEntityAndChildren(oldWGrp);
					SCR_EntityHelper.DeleteEntityAndChildren(oldW);
					Print("HUSKA_OMAHA | Pruned empty beached Wave 1 LCVP");
					break;
				}
			}
		}

		int idx = 0;
		while (m_aReinfBoats.Count() > MAX_REINF_BOATS && idx < m_aReinfBoats.Count())
		{
			HUSKA_OMAHA_TrackedBoat oldest = m_aReinfBoats[idx];
			if (oldest && oldest.m_bBeached && (!oldest.m_bIsAIBoat || oldest.m_bDisembarked) && oldest.m_Boat && !oldest.m_Boat.IsDeleted() && !HasLivingPlayersInside(oldest.m_Boat) && !HasLivingUSPlayerNear(oldest.m_Boat.GetOrigin(), 8.0))
			{
				IEntity oldBoat = oldest.m_Boat;
				IEntity oldCox = oldest.m_Coxswain;
				SCR_AIGroup oldGrp = oldest.m_CoxswainGroup;

				m_aReinfBoats.RemoveOrdered(idx);
				m_aTrackedBoats.RemoveItem(oldest);

				if (oldCox && !oldCox.IsDeleted())
					SCR_EntityHelper.DeleteEntityAndChildren(oldCox);
				if (oldGrp && !oldGrp.IsDeleted())
					SCR_EntityHelper.DeleteEntityAndChildren(oldGrp);
				SCR_EntityHelper.DeleteEntityAndChildren(oldBoat);
				Print("HUSKA_OMAHA | Pruned oldest empty beached reinforcement LCVP");
				continue;
			}
			idx++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartSingleBoatAutopilot(HUSKA_OMAHA_TrackedBoat tb)
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || !tb || !tb.m_Boat || tb.m_Boat.IsDeleted() || tb.m_bBeached)
			return;
		if (tb.m_CoxswainGroup)
			EnsureCoxswainSeated(tb.m_CoxswainGroup, tb.m_Boat);
		float nowSec = GetServerTimeSec();
		tb.m_bAutopilotActive = true;
		tb.m_fLaunchTimeSec = nowSec;
		tb.m_vLastProgressPos = tb.m_Boat.GetOrigin();
		tb.m_fLastProgressTimeSec = nowSec;
		PrintFormat("HUSKA_OMAHA | Staggered wedge autopilot engaged for %1 -> %2", tb.m_Boat.GetName(), tb.m_vBeachGoal);

		if (!m_bAutopilotRunning)
		{
			m_bAutopilotRunning = true;
			GetGame().GetCallqueue().CallLater(TickBoatAutopilot, AUTOPILOT_TICK_MS, true);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartBoatOrders()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;

		// #113 Staggered 5-boat departure wedge (0s / 1.2s / 2.4s / 1.6s / 3.0s)
		int delays[5] = { 0, 1200, 2400, 1600, 3000 };
		for (int i = 0; i < m_aTrackedBoats.Count(); i++)
		{
			HUSKA_OMAHA_TrackedBoat tb = m_aTrackedBoats[i];
			if (!tb || !tb.m_Boat || tb.m_bBeached || tb.m_bIsAIBoat)
				continue;
			int dMs = delays[Math.ClampInt(i, 0, 4)];
			if (dMs == 0)
				StartSingleBoatAutopilot(tb);
			else
				GetGame().GetCallqueue().CallLater(StartSingleBoatAutopilot, dMs, false, tb);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Base-game physics surf autopilot: keeps AI coxswain at the helm (FH_BoatThrottleComponent
	//! animates wheel/lever) while steering straight across shallow sandbars that exceed
	//! FH_BoatHelmsman's 100m inland depth cutoff. Zero compile-time optional mod dependencies.
	protected void TickBoatAutopilot()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
		{
			m_bAutopilotRunning = false;
			GetGame().GetCallqueue().Remove(TickBoatAutopilot);
			return;
		}

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		float nowSec = GetServerTimeSec();
		int activeCount = 0;

		foreach (HUSKA_OMAHA_TrackedBoat tb : m_aTrackedBoats)
		{
			if (!tb || !tb.m_Boat || tb.m_Boat.IsDeleted() || tb.m_bBeached || !tb.m_bAutopilotActive)
				continue;

			IEntity boat = tb.m_Boat;
			vector pos = boat.GetOrigin();
			vector toGoal = tb.m_vBeachGoal - pos;
			toGoal[1] = 0;
			float dist = toGoal.NormalizeSize();
			float groundY = world.GetSurfaceY(pos[0], pos[2]);

			vector fwd = boat.GetTransformAxis(2);
			fwd[1] = 0;
			if (fwd.NormalizeSize() < 0.01)
				fwd = vector.Forward;

			vector bowPos = pos + fwd * 5.5;
			float bowGroundY = world.GetSurfaceY(bowPos[0], bowPos[2]);

			if (vector.DistanceXZ(pos, tb.m_vLastProgressPos) >= 1.0)
			{
				tb.m_vLastProgressPos = pos;
				tb.m_fLastProgressTimeSec = nowSec;
			}
			// Randomly stop in walkable waist/chest-deep surf OR drive all the way onto wet sand
			bool stuckOnBar = ((nowSec - tb.m_fLaunchTimeSec) >= 18.0) && (dist <= 75.0) && (groundY > -1.6) && (groundY > -200.0) && ((nowSec - tb.m_fLastProgressTimeSec) >= 3.5);
			bool surfGrounded = tb.m_bStopInSurf && (dist <= tb.m_fSurfStopDist) && (groundY >= -1.30) && (groundY > -200.0);
			bool bowGrounded = (dist <= 75.0) && (bowGroundY > -0.05) && (bowGroundY > -200.0);
			bool hullGrounded = (dist <= 75.0) && (groundY > -0.25) && (groundY > -200.0);
			bool timedOut = (nowSec - tb.m_fLaunchTimeSec) >= CROSSING_PROTECT_MAX_SEC;
			bool grounded = stuckOnBar || surfGrounded || (dist <= BEACH_ARRIVE_DIST) || bowGrounded || hullGrounded;

			CarControllerComponent car = CarControllerComponent.Cast(boat.FindComponent(CarControllerComponent));
			VehicleWheeledSimulation sim = VehicleWheeledSimulation.Cast(boat.FindComponent(VehicleWheeledSimulation));
			Physics phys = boat.GetPhysics();

			if (grounded || timedOut)
			{
				tb.m_bBeached = true;
				tb.m_bAutopilotActive = false;
				tb.m_fBeachedTimeSec = nowSec;

				if (sim)
				{
					sim.SetThrottle(0);
					sim.SetSteering(0);
					sim.SetBreak(1.0, true);
				}
				if (car)
					car.SetPersistentHandBrake(true);

				// #125 3.5s ramp-drop disembarkation grace window before re-enabling hull damage & despawning coxswain
				GetGame().GetCallqueue().CallLater(UnlockBeachedBoatDamage, RAMP_DAMAGE_GRACE_MS, false, tb);
				GetGame().GetCallqueue().CallLater(VerifyBoatRampLowered, RAMP_FAILSAFE_MS, false, tb);

				SignalsManagerComponent sig = SignalsManagerComponent.Cast(boat.FindComponent(SignalsManagerComponent));
				if (sig)
				{
					int rIdx = sig.AddOrFindSignal("Ramp", 0);
					if (rIdx >= 0)
						sig.SetSignalValue(rIdx, 1.0);
				}

				if (tb.m_bIsAIBoat && !tb.m_bDisembarked)
				{
					tb.m_bDisembarked = true;
					GetGame().GetCallqueue().CallLater(DisembarkAIBoatPassengers, AI_BOAT_DISEMBARK_DELAY_MS, false, tb);
				}

				PrintFormat("HUSKA_OMAHA | Boat %1 beached on Normandy (dist=%2m, gy=%3m, bowY=%4m, timedOut=%5, stuck=%6, surf=%7)",
					boat.GetName(), Math.Round(dist), Math.Round(groundY * 100) * 0.01, Math.Round(bowGroundY * 100) * 0.01, timedOut, stuckOnBar, tb.m_bStopInSurf);
				continue;
			}

			if (car)
			{
				if (car.GetPersistentHandBrake())
					car.SetPersistentHandBrake(false);
				if (!car.IsEngineOn())
					car.TryStartEngine();
			}

			float err = Math.Atan2(toGoal[0] * fwd[2] - toGoal[2] * fwd[0], vector.Dot(toGoal, fwd));

			if (sim)
			{
				sim.SetBreak(0, false);
				sim.SetGear(1);
				sim.SetThrottle(0.95);
				sim.SetSteering(Math.Clamp(err * 1.8, -1.0, 1.0));
			}

			if (phys && phys.IsDynamic())
			{
				phys.SetActive(ActiveState.ACTIVE);
				vector angVel = phys.GetAngularVelocity();
				angVel[1] = Math.Clamp(err * 0.9, -0.25, 0.25);
				phys.SetAngularVelocity(angVel);

				vector vel = phys.GetVelocity();
				vel[1] = 0;
				float fwdSpd = vector.Dot(vel, fwd);
				float targetSpd = 6.5;
				if (dist <= 55.0)
					targetSpd = 4.5;
				if (fwdSpd < targetSpd)
					phys.ApplyImpulse(fwd * (phys.GetMass() * Math.Clamp((targetSpd - fwdSpd) * 0.55, 0.0, 2.4)));
			}
			else if (dist > BEACH_ARRIVE_DIST)
			{
				float step = 0.65;
				vector nextPos = pos + fwd * step;
				nextPos[1] = pos[1];
				boat.SetOrigin(nextPos);
			}

			activeCount++;
		}

		if (activeCount == 0)
		{
			m_bAutopilotRunning = false;
			GetGame().GetCallqueue().Remove(TickBoatAutopilot);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RetryBoardWave1()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;

		BoardWave1Players();
		m_iRetryCount++;
		if (m_iRetryCount < 4)
			GetGame().GetCallqueue().CallLater(RetryBoardWave1, 1500, false);
	}

	//------------------------------------------------------------------------------------------------
	protected bool TrySeatInEntityHierarchy(IEntity root, CompartmentAccessComponent access, out string diag)
	{
		diag = "";
		if (!root || !access)
		{
			diag = "null_root_or_access";
			return false;
		}

		// Collect root and all children (handles multi-part towed/static guns where turret slot sits on a child!)
		array<IEntity> nodes = { root };
		IEntity child = root.GetChildren();
		int guard = 0;
		while (child && guard < 32)
		{
			nodes.Insert(child);
			child = child.GetSibling();
			guard++;
		}

		int mgrCount = 0;
		int slotTotal = 0;
		// Pass 1: prefer TURRET slots
		foreach (IEntity ent : nodes)
		{
			BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(ent.FindComponent(BaseCompartmentManagerComponent));
			if (!mgr)
				continue;
			mgrCount++;
			array<BaseCompartmentSlot> slots = {};
			mgr.GetCompartments(slots);
			slotTotal += slots.Count();
			foreach (BaseCompartmentSlot slot : slots)
			{
				if (!slot)
					continue;
				diag += string.Format("[%1:t=%2,occ=%3] ", ent.GetName(), slot.GetType(), slot.IsOccupied());
				if (slot.IsOccupied() || slot.GetType() != ECompartmentType.TURRET)
					continue;
				if (access.GetInVehicle(ent, slot, true, -1, ECloseDoorAfterActions.INVALID, true))
					return true;
			}
		}

		// Pass 2: fallback to any unoccupied slot (PILOT / CARGO)
		foreach (IEntity ent2 : nodes)
		{
			BaseCompartmentManagerComponent mgr2 = BaseCompartmentManagerComponent.Cast(ent2.FindComponent(BaseCompartmentManagerComponent));
			if (!mgr2)
				continue;
			array<BaseCompartmentSlot> slots2 = {};
			mgr2.GetCompartments(slots2);
			foreach (BaseCompartmentSlot slot2 : slots2)
			{
				if (!slot2 || slot2.IsOccupied())
					continue;
				if (access.GetInVehicle(ent2, slot2, true, -1, ECloseDoorAfterActions.INVALID, true))
					return true;
			}
		}

		diag = string.Format("nodes=%1 mgrs=%2 slots=%3 %4", nodes.Count(), mgrCount, slotTotal, diag);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatHeavyGunner()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		IEntity turret = world.FindEntityByName("HeavyGun_Pak36");
		IEntity gunner = world.FindEntityByName("HeavyGun_Gunner_1");
		if (!turret || !gunner || turret.IsDeleted() || gunner.IsDeleted())
		{
			Print("HUSKA_OMAHA | PaK 36 missing turret or gunner entity");
			return;
		}

		if (CompartmentAccessComponent.GetVehicleIn(gunner) != null)
			return;

		vector tPos = turret.GetOrigin();
		if (vector.DistanceXZ(gunner.GetOrigin(), tPos) > 1.5)
		{
			vector tFwd = turret.GetTransformAxis(2);
			tFwd[1] = 0.0;
			if (tFwd.NormalizeSize() < 0.01)
				tFwd = vector.Forward;
			vector gPos = tPos - tFwd * 1.1;
			float gSurf = world.GetSurfaceY(gPos[0], gPos[2]);
			if (gSurf > -200.0)
				gPos[1] = gSurf + 0.05;
			else
				gPos[1] = tPos[1];
			gunner.SetOrigin(gPos);
		}

		AIControlComponent aic = AIControlComponent.Cast(gunner.FindComponent(AIControlComponent));
		if (aic)
			aic.ActivateAI();

		CompartmentAccessComponent access = CompartmentAccessComponent.Cast(gunner.FindComponent(CompartmentAccessComponent));
		string diag = "";
		if (TrySeatInEntityHierarchy(turret, access, diag))
		{
			ApplyMGRookieSkill(gunner, true);
			AttachGunnerSentryPost(gunner);
			Print("HUSKA_OMAHA | Delayed bluff PaK 36 gunner seated in HeavyGun_Pak36");
		}
		else
		{
			PrintFormat("HUSKA_OMAHA | PaK 36 seating FAILED: %1", diag);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TickOffshoreSplashes()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		// Safe flank surf positions (42-48m outside 5 boat lanes X=4390..4556!)
		float xs[4] = { 4346, 4604, 4348, 4602 };
		float zs[4] = { 4860, 4830, 4760, 4745 };

		if (m_iSplashStep >= 0 && m_iSplashStep < SPLASH_SHELL_COUNT)
		{
			float sx = xs[m_iSplashStep];
			float sz = zs[m_iSplashStep];
			IEntity splash = SpawnEntityAt(PREFAB_MORTAR_HEAVY, Vector(sx, 1.2, sz), 0);
			TrackTempFX(splash, 45000);
			PrintFormat("HUSKA_OMAHA | Offshore surf geyser %1/%2 at (%3,%4)",
				m_iSplashStep + 1, SPLASH_SHELL_COUNT, Math.Round(sx), Math.Round(sz));
		}

		m_iSplashStep++;
		if (m_iSplashStep < SPLASH_SHELL_COUNT)
			GetGame().GetCallqueue().CallLater(TickOffshoreSplashes, SPLASH_INTERVAL_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickNavalSmokeScreen()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		// #97 Three naval smoke rounds strictly on mid-beach obstacle band (Z=4595..4615), clear of boat ramps
		float xs[3] = { 4412, 4474, 4532 };
		float zs[3] = { 4606, 4602, 4608 };
		if (m_iNavalSmokeStep >= 0 && m_iNavalSmokeStep < 3)
		{
			float sx = xs[m_iNavalSmokeStep];
			float sz = zs[m_iNavalSmokeStep];
			float sy = world.GetSurfaceY(sx, sz);
			IEntity smoke = SpawnEntityAt(PREFAB_HOWITZER_SMOKE, Vector(sx, sy + 1.0, sz), 0);
			TrackTempFX(smoke, 45000);
			PrintFormat("HUSKA_OMAHA | Naval smoke screen %1/3 at (%2,%3)",
				m_iNavalSmokeStep + 1, Math.Round(sx), Math.Round(sz));
		}

		m_iNavalSmokeStep++;
		if (m_iNavalSmokeStep < 3)
			GetGame().GetCallqueue().CallLater(TickNavalSmokeScreen, 4000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickStagingRescue()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		BaseWorld world = GetGame().GetWorld();
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!world || !pm)
			return;

		IEntity staging = world.FindEntityByName("Respawn_StagingAnchor");
		if (!staging)
			return;

		vector stagingPos = staging.GetOrigin();
		float nowSec = GetServerTimeSec();
		array<int> playerIds = {};
		pm.GetPlayers(playerIds);
		array<int> stillAtStaging = {};

		foreach (int pid : playerIds)
		{
			IEntity ent = pm.GetPlayerControlledEntity(pid);
			if (!ent || ent.IsDeleted())
				continue;
			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
			if (!ch)
				continue;
			CharacterControllerComponent cc = ch.GetCharacterController();
			if (!cc || cc.GetLifeState() == ECharacterLifeState.DEAD)
				continue;
			FactionAffiliationComponent fac = FactionAffiliationComponent.Cast(ch.FindComponent(FactionAffiliationComponent));
			if (!fac || !fac.GetAffiliatedFaction() || fac.GetAffiliatedFaction().GetFactionKey() != "US")
				continue;
			if (CompartmentAccessComponent.GetVehicleIn(ch))
				continue;
			if (vector.DistanceXZ(ch.GetOrigin(), stagingPos) > REINF_SEARCH_RADIUS)
				continue;

			stillAtStaging.Insert(pid);
			float firstSeen = nowSec;
			if (!m_mStagingFirstSeenSec.Find(pid, firstSeen))
			{
				m_mStagingFirstSeenSec.Set(pid, nowSec);
				continue;
			}
			if ((nowSec - firstSeen) < 12.0)
				continue;

			bool rescued = false;
			foreach (HUSKA_OMAHA_TrackedBoat tb : m_aTrackedBoats)
			{
				if (tb && !tb.m_bIsAIBoat && tb.m_Boat && !tb.m_Boat.IsDeleted() && !tb.m_bBeached && SeatInCargoSlot(ch, tb.m_Boat))
				{
					rescued = true;
					PrintFormat("HUSKA_OMAHA | Straggler rescue: boarded player %1 into inbound %2", pid, tb.m_Boat.GetName());
					break;
				}
			}
			if (!rescued)
			{
				foreach (HUSKA_OMAHA_TrackedBoat tb2 : m_aTrackedBoats)
				{
					if (tb2 && !tb2.m_bIsAIBoat && tb2.m_Boat && !tb2.m_Boat.IsDeleted() && SeatInCargoSlot(ch, tb2.m_Boat))
					{
						rescued = true;
						PrintFormat("HUSKA_OMAHA | Straggler rescue: boarded player %1 into beached %2", pid, tb2.m_Boat.GetName());
						break;
					}
				}
			}
			if (!rescued)
			{
				vector safePos;
				IEntity bh = world.FindEntityByName("Beachhead_RespawnAnchor");
				if (m_bBeachSeizedFired && bh)
				{
					safePos = bh.GetOrigin();
					safePos[1] = world.GetSurfaceY(safePos[0], safePos[2]) + 0.5;
				}
				else
				{
					safePos = Vector(4460.0, world.GetSurfaceY(4460.0, 4668.0) + 0.5, 4668.0);
				}
				ch.SetOrigin(safePos);
				PrintFormat("HUSKA_OMAHA | Straggler rescue: moved player %1 inside AO at %2", pid, safePos);
			}
			m_mStagingFirstSeenSec.Remove(pid);
		}

		for (int k = m_mStagingFirstSeenSec.Count() - 1; k >= 0; k--)
		{
			int trackedPid = m_mStagingFirstSeenSec.GetKey(k);
			if (!stillAtStaging.Contains(trackedPid))
				m_mStagingFirstSeenSec.Remove(trackedPid);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TickBeachMortars()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		m_iMortarCount++;
		// #109 Occasional WP spotting round on center draw (every 4th mortar cycle)
		bool isWP = ((m_iMortarCount % 4) == 0);
		float sx;
		float sz;
		if (isWP)
		{
			sx = Math.RandomFloat(4445.0, 4515.0);
			sz = Math.RandomFloat(4575.0, 4620.0);
		}
		else if (Math.RandomFloat01() < 0.65)
		{
			sx = Math.RandomFloat(4435.0, 4525.0);
			sz = Math.RandomFloat(4575.0, 4630.0);
		}
		else
		{
			sx = Math.RandomFloat(4360.0, 4600.0);
			sz = Math.RandomFloat(4575.0, 4635.0);
		}
		float sy = world.GetSurfaceY(sx, sz);
		ResourceName shellPrefab = PREFAB_MORTAR_HEAVY;
		if (isWP)
			shellPrefab = PREFAB_MORTAR_WP;
		IEntity shell = SpawnEntityAt(shellPrefab, Vector(sx, sy + 1.0, sz), 0);
		TrackTempFX(shell, 45000);
		PrintFormat("HUSKA_OMAHA | Mid-beach mortar #%1 (wp=%2) at (%3,%4)", m_iMortarCount, isWP, Math.Round(sx), Math.Round(sz));

		int nextMs = Math.RandomInt(35000, 50001);
		GetGame().GetCallqueue().CallLater(TickBeachMortars, nextMs, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickGermanIllumFlares()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		float fx = Math.RandomFloat(4385.0, 4570.0);
		float fz = Math.RandomFloat(4445.0, 4460.0);
		float gy = world.GetSurfaceY(fx, fz);
		ResourceName fPrefab = PREFAB_FLARE_GER_WHITE;
		if ((m_iGerFlareIndex % 2) == 1)
			fPrefab = PREFAB_FLARE_GER_AMBER;
		m_iGerFlareIndex++;

		IEntity flare = SpawnEntityAt(fPrefab, Vector(fx, gy + 95.0, fz), 0);
		TrackTempFX(flare, 45000);
		PrintFormat("HUSKA_OMAHA | German WN 62 signal flare #%1 at (%2,%3)", m_iGerFlareIndex, Math.Round(fx), Math.Round(fz));

		int nextMs = Math.RandomInt(210000, 270001);
		GetGame().GetCallqueue().CallLater(TickGermanIllumFlares, nextMs, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void UnlockBeachedBoatDamage(HUSKA_OMAHA_TrackedBoat tb)
	{
		if (!tb)
			return;
		if (tb.m_Boat && !tb.m_Boat.IsDeleted())
			SetDamageEnabled(tb.m_Boat, true);
		if (tb.m_Coxswain && !tb.m_Coxswain.IsDeleted())
		{
			SCR_EntityHelper.DeleteEntityAndChildren(tb.m_Coxswain);
			tb.m_Coxswain = null;
		}
		if (tb.m_CoxswainGroup && !tb.m_CoxswainGroup.IsDeleted())
		{
			SCR_EntityHelper.DeleteEntityAndChildren(tb.m_CoxswainGroup);
			tb.m_CoxswainGroup = null;
		}
		if (tb.m_Boat && !tb.m_Boat.IsDeleted())
			PrintFormat("HUSKA_OMAHA | Damage grace ended & AI coxswain cleaned up for %1", tb.m_Boat.GetName());
	}

	//------------------------------------------------------------------------------------------------
	protected void TickFogBurnOff()
	{
		if (!Replication.IsServer() || !m_bActive)
			return;

		BaseWorld world = GetGame().GetWorld();
		ChimeraWorld cw = ChimeraWorld.CastFrom(world);
		if (!cw)
			return;
		TimeAndWeatherManagerEntity tw = cw.GetTimeAndWeatherManager();
		if (!tw)
			return;

		float vals[3] = { 0.125, 0.11, 0.09 };
		if (m_iFogStep >= 0 && m_iFogStep < 3)
		{
			float fVal = vals[m_iFogStep];
			tw.SetFogAmountOverride(true, fVal);
			tw.SetFogHeightDensityOverride(true, 0.25);
			PrintFormat("HUSKA_OMAHA | Fog burn-off step %1/3 -> %2 (heightDensity=0.25)", m_iFogStep + 1, fVal);
		}
		m_iFogStep++;
		if (m_iFogStep < 3)
			GetGame().GetCallqueue().CallLater(TickFogBurnOff, 10000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void RedirectSeawallFallback()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_bBunkersSecured)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		AIWaypoint wp = AIWaypoint.Cast(world.FindEntityByName("WP_Reserve_Counterattack"));
		if (!wp)
			return;

		string seawallGroups[3] = { "OPFOR_Seawall_1", "OPFOR_Seawall_2", "OPFOR_Seawall_3" };
		int redirected = 0;
		for (int g = 0; g < 3; g++)
		{
			SCR_AIGroup grp = SCR_AIGroup.Cast(world.FindEntityByName(seawallGroups[g]));
			if (!grp)
				continue;
			array<AIWaypoint> curWps = {};
			grp.GetWaypoints(curWps);
			foreach (AIWaypoint oldWp : curWps)
			{
				if (oldWp)
					grp.RemoveWaypoint(oldWp);
			}
			grp.AddWaypoint(wp);
			redirected++;
		}
		PrintFormat("HUSKA_OMAHA | Staggered OBJ 1 fallback (+8s): %1 seawall squads redirected to bluff", redirected);
		GetGame().GetCallqueue().CallLater(ApplyGermanAIContainment, 500, false);
	}

	//------------------------------------------------------------------------------------------------
	void OnBeachSeized()
	{
		if (!Replication.IsServer() || !m_bActive || m_bBeachSeizedFired)
			return;
		m_bBeachSeizedFired = true;
		WakeRearBunkerDefenders();

		// #127 Out-of-order objective guard: if OBJ 2 already fell, skip bluff escalation/salvo
		if (m_bBunkersSecured)
		{
			Print("HUSKA_OMAHA | OBJ 1 seized after OBJ 2 — skipping bluff escalation");
			return;
		}

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		// Fire two red signal flares high over the bluff
		float y1 = world.GetSurfaceY(4435, 4445);
		float y2 = world.GetSurfaceY(4530, 4445);
		IEntity f1 = SpawnEntityAt(PREFAB_FLARE_RED, Vector(4435, y1 + 90.0, 4445), 0);
		IEntity f2 = SpawnEntityAt(PREFAB_FLARE_RED, Vector(4530, y2 + 90.0, 4445), 0);
		TrackTempFX(f1, 45000);
		TrackTempFX(f2, 45000);

		// #134 Staggered OBJ 1 fallback: reserve moves immediately, seawall squads follow 8s later
		AIWaypoint wp = AIWaypoint.Cast(world.FindEntityByName("WP_Reserve_Counterattack"));
		int redirected = 0;
		if (wp)
		{
			SCR_AIGroup resGrp = SCR_AIGroup.Cast(world.FindEntityByName("OPFOR_Bluff_Reserve"));
			if (resGrp)
			{
				array<AIWaypoint> curWps = {};
				resGrp.GetWaypoints(curWps);
				foreach (AIWaypoint oldWp : curWps)
				{
					if (oldWp)
						resGrp.RemoveWaypoint(oldWp);
				}
				resGrp.AddWaypoint(wp);
				redirected++;
			}
		}
		GetGame().GetCallqueue().CallLater(RedirectSeawallFallback, 8000, false);

		// #126 Smooth 3-step fog burn-off (0.14 -> 0.125 -> 0.11 -> 0.09 over 20s)
		m_iFogStep = 0;
		TickFogBurnOff();

		PrintFormat("HUSKA_OMAHA | OBJ 1 seized — red flares up, %1 reserve redirected (seawall +8s), smooth fog burn-off started", redirected);
	}

	//------------------------------------------------------------------------------------------------
	void OnVictory()
	{
		if (!Replication.IsServer() || m_bVictoryFired)
			return;
		m_bVictoryFired = true;
		OnBunkersSecured();
		HUSKA_OMAHA_IntroSequenceComponent.ClearRespawnWave();

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		// #75 Celebratory green US signal flares over the bluff bunkers!
		float xs[3] = { 4405, 4480, 4555 };
		float zs[3] = { 4440, 4435, 4440 };
		for (int i = 0; i < 3; i++)
		{
			float gy = world.GetSurfaceY(xs[i], zs[i]);
			IEntity fg = SpawnEntityAt(PREFAB_FLARE_GREEN, Vector(xs[i], gy + 85.0, zs[i]), 0);
			TrackTempFX(fg, 45000);
		}
		Print("HUSKA_OMAHA | VICTORY — 3 green signal flares fired over the bluff, mortars halted");
	}

	//------------------------------------------------------------------------------------------------
	void OnBunkersSecured()
	{
		if (m_bBunkersSecured)
			return;
		m_bBunkersSecured = true;
		ScriptCallQueue q = GetGame().GetCallqueue();
		if (q)
		{
			q.Remove(TickBeachMortars);
			q.Remove(TickGermanIllumFlares);
			q.Remove(TickStagingRescue);
			q.Remove(RedirectSeawallFallback);
			q.Remove(ApplyOnshoreWind);
			q.Remove(ActivateBluffMGGunners);
			q.Remove(TickMGWatchdog);
			q.Remove(ApplyMGSkillToAllGermanMGs);
			q.Remove(TickMGTurretSpreadAndAmmo);
			q.Remove(TickHandheldMGAmmo);
			q.Remove(ApplyGermanAIContainment);
			q.Remove(TickGermanAIContainment);
			q.Remove(KillStaticBeachCasualtiesImmediate);
			q.Remove(FreezeGermanAIForPregame);
			q.Remove(ActivateGermanDefendersAfterCasualties);
			q.Remove(SleepSettledBeachCasualties);
		}
		if (!m_bVictoryFired)
			HUSKA_OMAHA_IntroSequenceComponent.SetNextRespawnWave(179.5, true, m_iWaveTriggerCount + 1);
		Print("HUSKA_OMAHA | Bunkers secured — mid-beach German mortars, flares, MG loops & fallback halted");
	}

	//------------------------------------------------------------------------------------------------
	protected int ResolveLaneIndexForGroup(SCR_AIGroup grp)
	{
		if (!grp)
			return 0;

		string nm = grp.GetName();
		if (nm == "Rifle1")
			return 0;
		if (nm == "PltHQ" || nm == "Weapons")
			return 1;
		if (nm == "Assault1" || nm == "Assault2")
			return 2;
		if (nm == "Rifle2")
			return 3;
		if (nm == "Rifle3")
			return 4;

		return Math.AbsInt(grp.GetGroupID()) % WAVE1_BOAT_COUNT;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeatInCargoSlot(IEntity character, IEntity boat)
	{
		if (!character || !boat)
			return false;

		if (CompartmentAccessComponent.GetVehicleIn(character) == boat)
			return true;

		CompartmentAccessComponent access = CompartmentAccessComponent.Cast(character.FindComponent(CompartmentAccessComponent));
		SCR_BaseCompartmentManagerComponent mgr = SCR_BaseCompartmentManagerComponent.Cast(boat.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!access || !mgr)
			return false;

		array<BaseCompartmentSlot> slots = {};
		mgr.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || slot.IsOccupied() || slot.IsReserved() || !slot.IsCompartmentAccessible())
				continue;
			if (slot.GetType() == ECompartmentType.CARGO)
			{
				slot.SetReserved(character);
				if (access.GetInVehicle(boat, slot, true, -1, ECloseDoorAfterActions.INVALID, false))
					return true;
				slot.SetReserved(null);
			}
		}
		// Fallback to any open turret seat if all cargo benches are full
		foreach (BaseCompartmentSlot tSlot : slots)
		{
			if (!tSlot || tSlot.IsOccupied() || tSlot.IsReserved() || !tSlot.IsCompartmentAccessible())
				continue;
			if (tSlot.GetType() == ECompartmentType.TURRET)
			{
				tSlot.SetReserved(character);
				if (access.GetInVehicle(boat, tSlot, true, -1, ECloseDoorAfterActions.INVALID, false))
					return true;
				tSlot.SetReserved(null);
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void BoardWave1Players()
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm || m_aTrackedBoats.IsEmpty())
			return;

		SCR_GroupsManagerComponent gm = SCR_GroupsManagerComponent.GetInstance();
		array<int> playerIds = {};
		pm.GetPlayers(playerIds);

		foreach (int pid : playerIds)
		{
			if (m_aBoardedWave1.Contains(pid))
				continue;

			IEntity controlled = pm.GetPlayerControlledEntity(pid);
			if (!controlled)
				continue;

			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(controlled);
			if (!ch)
				continue;

			CharacterControllerComponent cc = ch.GetCharacterController();
			if (!cc || cc.GetLifeState() == ECharacterLifeState.DEAD)
				continue;

			FactionAffiliationComponent fac = FactionAffiliationComponent.Cast(ch.FindComponent(FactionAffiliationComponent));
			if (!fac || !fac.GetAffiliatedFaction() || fac.GetAffiliatedFaction().GetFactionKey() != "US")
				continue;

			// Already inside a boat?
			if (CompartmentAccessComponent.GetVehicleIn(ch))
			{
				m_aBoardedWave1.Insert(pid);
				continue;
			}

			int lane = 0;
			if (gm)
			{
				SCR_AIGroup pGrp = gm.GetPlayerGroup(pid);
				if (pGrp)
					lane = ResolveLaneIndexForGroup(pGrp);
			}

			int maxPlayerLane = Math.Min(WAVE1_BOAT_COUNT, m_aTrackedBoats.Count()) - 1;
			lane = Math.ClampInt(lane, 0, Math.Max(0, maxPlayerLane));
			HUSKA_OMAHA_TrackedBoat tb = m_aTrackedBoats[lane];
			bool seated = tb && !tb.m_bIsAIBoat && tb.m_Boat && SeatInCargoSlot(ch, tb.m_Boat);

			// Overflow fallback to any available Wave 1 player boat
			if (!seated)
			{
				foreach (HUSKA_OMAHA_TrackedBoat alt : m_aTrackedBoats)
				{
					if (alt && !alt.m_bIsAIBoat && alt.m_Boat && SeatInCargoSlot(ch, alt.m_Boat))
					{
						seated = true;
						break;
					}
				}
			}

			if (seated)
			{
				m_aBoardedWave1.Insert(pid);
				PrintFormat("HUSKA_OMAHA | Boarded player %1 into Wave 1 LCVP lane %2", pid, lane + 1);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	void LaunchReinforcementWave(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;

		m_iWaveTriggerCount++;
		// Wave 2 -> Wave 3 is 90s (1.5 min), Wave 3+ is 180s (3 min)
		float nextDelay = 179.5;
		if (m_iWaveTriggerCount == 1)
			nextDelay = 89.5;
		HUSKA_OMAHA_IntroSequenceComponent.SetNextRespawnWave(nextDelay, (manager && manager.GetFlag("Obj_Bunkers_Secured")), m_iWaveTriggerCount + 1);

		// Keep all reinforcement waves arriving by landing boat until the bluff bunkers are secured
		if (manager && manager.GetFlag("Obj_Bunkers_Secured"))
		{
			Print("HUSKA_OMAHA | Bunkers secured — reinforcement wave spawns directly ashore");
			return;
		}

		// Launch scripted flanking US AI assault boats on Wave 2 ONLY (never Wave 3+)
		if (!m_bWave2AIBoatsLaunched)
		{
			m_bWave2AIBoatsLaunched = true;
			LaunchUSAssaultAIBoats(2);
		}

		BaseWorld world = GetGame().GetWorld();
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!world || !pm)
			return;

		IEntity staging = world.FindEntityByName("Respawn_StagingAnchor");
		if (!staging)
			return;

		vector stagingPos = staging.GetOrigin();
		array<IEntity> readyPlayers = {};
		array<int> playerIds = {};
		pm.GetPlayers(playerIds);

		foreach (int pid : playerIds)
		{
			IEntity ent = pm.GetPlayerControlledEntity(pid);
			if (!ent)
				continue;
			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
			if (!ch)
				continue;
			CharacterControllerComponent cc = ch.GetCharacterController();
			if (!cc || cc.GetLifeState() == ECharacterLifeState.DEAD)
				continue;
			if (CompartmentAccessComponent.GetVehicleIn(ch))
				continue;
			if (vector.DistanceXZ(ch.GetOrigin(), stagingPos) <= REINF_SEARCH_RADIUS)
				readyPlayers.Insert(ch);
		}

		if (readyPlayers.IsEmpty())
		{
			Print("HUSKA_OMAHA | Reinforcement wave: no waiting casualties at offshore staging");
			return;
		}

		int boatsNeeded = Math.Ceil(readyPlayers.Count() / (float)REINF_BOAT_CAPACITY);
		boatsNeeded = Math.ClampInt(boatsNeeded, 1, WAVE1_BOAT_COUNT);

		m_iWaveNumber++;
		HUSKA_OMAHA_IntroSequenceComponent.NotifyRespawnWaveCard(m_iWaveNumber);

		PruneOldReinfBoats();
		m_aLatestReinfBoats.Clear();

		int idx = 0;
		int wedgeDelays[5] = { 0, 1200, 2400, 1600, 3000 };
		for (int b = 0; b < boatsNeeded; b++)
		{
			int laneNum = ((m_iWaveNumber + b) % WAVE1_BOAT_COUNT) + 1;
			string spawnName = string.Format("Spawn_ReinfBoat_%1", laneNum);
			string wpName = string.Format("WP_Boat%1_Beach", laneNum);

			IEntity spawnAnchor = world.FindEntityByName(spawnName);
			AIWaypoint wp = AIWaypoint.Cast(world.FindEntityByName(wpName));
			if (!spawnAnchor || !wp)
				continue;

			// Slight random X-jitter (±1m) keeping reinforcement boats strictly inside verified clear lanes
			float jitterX = Math.RandomFloat(-1.0, 1.0);
			vector spawnPos = spawnAnchor.GetOrigin();
			spawnPos[0] = Math.Clamp(spawnPos[0] + jitterX, 4373.0, 4557.0);
			vector goalPos = wp.GetOrigin();
			goalPos[0] = Math.Clamp(goalPos[0] + jitterX, 4373.0, 4557.0);

			IEntity boat = SpawnEntityAt(PREFAB_LCVP_TRANSPORT, spawnPos, spawnAnchor.GetYawPitchRoll()[0]);
			if (!boat)
				continue;

			m_iReinfSerial++;
			boat.SetName(string.Format("LCVP_Reinf_W%1_%2", m_iWaveNumber, m_iReinfSerial));
			SetDamageEnabled(boat, false);

			// Spawn 1-man AI coxswain group to drive this reinforcement boat ashore
			SCR_AIGroup coxGrp = SCR_AIGroup.Cast(SpawnEntityAt(PREFAB_AI_GROUP, spawnPos, spawnAnchor.GetYawPitchRoll()[0]));
			IEntity coxswain = null;
			if (coxGrp)
			{
				coxswain = SpawnEntityAt(PREFAB_COXSWAIN_AI, spawnPos + Vector(0, 1.5, 0), spawnAnchor.GetYawPitchRoll()[0]);
				if (coxswain)
				{
					SilenceCharacterVoice(coxswain);
					AIControlComponent aic = AIControlComponent.Cast(coxswain.FindComponent(AIControlComponent));
					if (aic)
					{
						aic.ActivateAI();
						AIAgent agent = aic.GetAIAgent();
						if (agent)
							coxGrp.AddAgent(agent);
					}
					SetDamageEnabled(coxswain, false);
				}

				// No AIWaypoint added so FH_BoatHelmsman stays idle; our surf autopilot steers straight ashore
			}

			int boarded = 0;
			while (idx < readyPlayers.Count() && boarded < REINF_BOAT_CAPACITY)
			{
				if (SeatInCargoSlot(readyPlayers[idx], boat))
				{
					boarded++;
					idx++;
				}
				else
				{
					// Boat full — overflow remaining players into the next LCVP!
					break;
				}
			}

			HUSKA_OMAHA_TrackedBoat tb = new HUSKA_OMAHA_TrackedBoat();
			tb.m_Boat = boat;
			tb.m_CoxswainGroup = coxGrp;
			tb.m_Coxswain = coxswain;
			tb.m_vBeachGoal = goalPos;
			tb.m_bAutopilotActive = false;
			tb.m_bStopInSurf = (Math.RandomFloat01() < 0.50);
			tb.m_fSurfStopDist = Math.RandomFloat(20.0, 32.0);
			tb.m_fLaunchTimeSec = GetServerTimeSec();
			m_aTrackedBoats.Insert(tb);
			m_aReinfBoats.Insert(tb);
			m_aLatestReinfBoats.Insert(tb);

			// #113 Staggered 5-boat reinforcement departure wedge (0s / 1.2s / 2.4s / 1.6s / 3.0s)
			int wedgeDelay = wedgeDelays[Math.ClampInt(b, 0, 4)];
			if (wedgeDelay == 0)
				StartSingleBoatAutopilot(tb);
			else
				GetGame().GetCallqueue().CallLater(StartSingleBoatAutopilot, wedgeDelay, false, tb);

			PrintFormat("HUSKA_OMAHA | Reinforcement Wave #%1 LCVP #%2 launched (delay=%3ms) with %4 players -> %5 (x=%6)",
				m_iWaveNumber, m_iReinfSerial, wedgeDelay, boarded, wpName, Math.Round(goalPos[0]));
		}

		// Sweep late-materializing respawned players at Respawn_StagingAnchor so AO_BloodyOmaha never soft-kills them!
		GetGame().GetCallqueue().CallLater(RetryBoardReinforcementWave, 1500, false);
		GetGame().GetCallqueue().CallLater(RetryBoardReinforcementWave, 3000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void RetryBoardReinforcementWave()
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive() || m_aLatestReinfBoats.IsEmpty())
			return;

		BaseWorld world = GetGame().GetWorld();
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!world || !pm)
			return;

		IEntity staging = world.FindEntityByName("Respawn_StagingAnchor");
		if (!staging)
			return;

		vector stagingPos = staging.GetOrigin();
		array<int> playerIds = {};
		pm.GetPlayers(playerIds);
		foreach (int pid : playerIds)
		{
			IEntity ent = pm.GetPlayerControlledEntity(pid);
			if (!ent)
				continue;
			SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
			if (!ch)
				continue;
			CharacterControllerComponent cc = ch.GetCharacterController();
			if (!cc || cc.GetLifeState() == ECharacterLifeState.DEAD)
				continue;
			if (CompartmentAccessComponent.GetVehicleIn(ch))
				continue;
			if (vector.DistanceXZ(ch.GetOrigin(), stagingPos) > REINF_SEARCH_RADIUS)
				continue;

			foreach (HUSKA_OMAHA_TrackedBoat tb : m_aLatestReinfBoats)
			{
				if (tb && tb.m_Boat && !tb.m_Boat.IsDeleted() && !tb.m_bBeached && SeatInCargoSlot(ch, tb.m_Boat))
				{
					PrintFormat("HUSKA_OMAHA | Late-boarded respawned player %1 into %2", pid, tb.m_Boat.GetName());
					break;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void LaunchUSAssaultAIBoats(int waveNum)
	{
		if (!Replication.IsServer() || !m_bActive || !IsMatchActive())
			return;
		if (waveNum != 1 && waveNum != 2)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		float spawnX[2];
		float spawnZ[2];
		float goalX[2];
		float goalZ[2];
		if (waveNum == 1)
		{
			spawnX[0] = 4438.0;
			spawnX[1] = 4450.0;
			spawnZ[0] = 4950.0;
			spawnZ[1] = 4958.0;
			goalX[0] = 4438.0;
			goalX[1] = 4450.0;
			goalZ[0] = 4660.0;
			goalZ[1] = 4664.0;
		}
		else
		{
			spawnX[0] = 4438.0;
			spawnX[1] = 4451.0;
			spawnZ[0] = 4966.0;
			spawnZ[1] = 4974.0;
			goalX[0] = 4438.0;
			goalX[1] = 4451.0;
			goalZ[0] = 4674.0;
			goalZ[1] = 4678.0;
		}

		int spawnedBoats = 0;
		int totalSoldiers = 0;
		int delays[2] = { 1600, 2200 };

		for (int b = 0; b < 2; b++)
		{
			vector spawnPos = Vector(spawnX[b], 0.5, spawnZ[b]);
			vector goalPos = Vector(goalX[b], 0.2, goalZ[b]);

			IEntity boat = SpawnEntityAt(PREFAB_LCVP_TRANSPORT, spawnPos, 180.0);
			if (!boat)
				continue;

			boat.SetName(string.Format("LCVP_USAI_W%1_%2", waveNum, b + 1));
			SetDamageEnabled(boat, false);

			SCR_AIGroup coxGrp = SCR_AIGroup.Cast(SpawnEntityAt(PREFAB_AI_GROUP, spawnPos, 180.0));
			IEntity coxswain = null;
			if (coxGrp)
			{
				coxswain = SpawnEntityAt(PREFAB_COXSWAIN_AI, spawnPos + Vector(0, 1.5, 0), 180.0);
				if (coxswain)
				{
					SilenceCharacterVoice(coxswain);
					AIControlComponent aic = AIControlComponent.Cast(coxswain.FindComponent(AIControlComponent));
					if (aic)
					{
						aic.ActivateAI();
						AIAgent agent = aic.GetAIAgent();
						if (agent)
							coxGrp.AddAgent(agent);
					}
					SetDamageEnabled(coxswain, false);
					EnsureCoxswainSeated(coxGrp, boat);
				}
			}

			SCR_AIGroup passengerGrp = SCR_AIGroup.Cast(SpawnEntityAt(PREFAB_AI_GROUP, spawnPos, 180.0));
			if (passengerGrp)
				m_aAssaultAIGroups.Insert(passengerGrp);

			HUSKA_OMAHA_TrackedBoat tb = new HUSKA_OMAHA_TrackedBoat();
			tb.m_Boat = boat;
			tb.m_CoxswainGroup = coxGrp;
			tb.m_Coxswain = coxswain;
			tb.m_vBeachGoal = goalPos;
			tb.m_bIsAIBoat = true;
			tb.m_bDisembarked = false;
			tb.m_bStopInSurf = false;
			tb.m_bAutopilotActive = false;
			tb.m_PassengerGroup = passengerGrp;
			tb.m_aPassengers = {};
			tb.m_fLaunchTimeSec = GetServerTimeSec();

			for (int p = 0; p < AI_BOAT_PASSENGER_COUNT; p++)
			{
				int pCol = p % 2;
				int pRow = p / 2;
				vector sOff = Vector(-0.8 + pCol * 1.6, 0.4, -1.5 + pRow * 1.2);
				IEntity soldier = SpawnEntityAt(PREFAB_US_AI_ASSAULT, spawnPos + sOff, 180.0);
				if (!soldier)
					continue;

				SilenceCharacterVoice(soldier);
				SetDamageEnabled(soldier, false);
				SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
				if (combat)
					combat.SetAISkill(EAISkill.NOOB);

				AIControlComponent pAic = AIControlComponent.Cast(soldier.FindComponent(AIControlComponent));
				if (pAic)
				{
					pAic.ActivateAI();
					AIAgent pAgent = pAic.GetAIAgent();
					if (pAgent && passengerGrp)
						passengerGrp.AddAgent(pAgent);
				}

				tb.m_aPassengers.Insert(soldier);
				m_aAssaultAISoldiers.Insert(soldier);
				totalSoldiers++;
			}

			m_aTrackedBoats.Insert(tb);
			m_aReinfBoats.Insert(tb);
			spawnedBoats++;

			GetGame().GetCallqueue().CallLater(SeatAIBoatPassengers, 150, false, tb);
			GetGame().GetCallqueue().CallLater(VerifyAIBoatPassengersSeated, 650, false, tb, 1);
			GetGame().GetCallqueue().CallLater(StartSingleBoatAutopilot, delays[b], false, tb);
		}

		PrintFormat("HUSKA_OMAHA | Wave %1 scripted US AI assault boats launched: %2 boats, %3 US AI soldiers",
			waveNum, spawnedBoats, totalSoldiers);
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatAIBoatPassengers(HUSKA_OMAHA_TrackedBoat tb)
	{
		if (!Replication.IsServer() || !m_bActive || !tb || !tb.m_Boat || tb.m_Boat.IsDeleted() || !tb.m_aPassengers)
			return;

		SCR_BaseCompartmentManagerComponent mgr = SCR_BaseCompartmentManagerComponent.Cast(tb.m_Boat.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!mgr)
			return;

		array<BaseCompartmentSlot> allSlots = {};
		array<BaseCompartmentSlot> cargoSlots = {};
		mgr.GetCompartments(allSlots);
		foreach (BaseCompartmentSlot sl : allSlots)
		{
			if (!sl || sl.IsOccupied() || sl.IsReserved() || !sl.IsCompartmentAccessible())
				continue;
			if (sl.GetType() == ECompartmentType.CARGO)
				cargoSlots.Insert(sl);
		}

		int assigned = 0;
		for (int i = 0; i < tb.m_aPassengers.Count(); i++)
		{
			IEntity soldier = tb.m_aPassengers[i];
			if (!soldier || soldier.IsDeleted())
				continue;
			if (CompartmentAccessComponent.GetVehicleIn(soldier) == tb.m_Boat)
			{
				assigned++;
				continue;
			}
			if (cargoSlots.IsEmpty())
				break;

			CompartmentAccessComponent access = CompartmentAccessComponent.Cast(soldier.FindComponent(CompartmentAccessComponent));
			if (!access)
				continue;

			int pickIdx = i * 2;
			if (pickIdx >= cargoSlots.Count())
				pickIdx = Math.ClampInt(i, 0, cargoSlots.Count() - 1);
			BaseCompartmentSlot chosen = cargoSlots[pickIdx];
			if (!chosen || chosen.IsOccupied() || chosen.IsReserved())
			{
				chosen = null;
				foreach (BaseCompartmentSlot alt : cargoSlots)
				{
					if (alt && !alt.IsOccupied() && !alt.IsReserved())
					{
						chosen = alt;
						break;
					}
				}
			}
			if (!chosen)
				continue;

			chosen.SetReserved(soldier);
			if (access.GetInVehicle(tb.m_Boat, chosen, true, -1, ECloseDoorAfterActions.INVALID, false))
			{
				assigned++;
			}
			else
			{
				chosen.SetReserved(null);
			}
		}

		PrintFormat("HUSKA_OMAHA | Staged brace-seat boarding requested for %1/%2 US AI soldiers aboard %3",
			assigned, tb.m_aPassengers.Count(), tb.m_Boat.GetName());
	}

	//------------------------------------------------------------------------------------------------
	protected void VerifyAIBoatPassengersSeated(HUSKA_OMAHA_TrackedBoat tb, int attempt)
	{
		if (!Replication.IsServer() || !m_bActive || !tb || !tb.m_Boat || tb.m_Boat.IsDeleted() || !tb.m_aPassengers)
			return;

		int seatedCount = 0;
		int unseatedCount = 0;
		for (int i = 0; i < tb.m_aPassengers.Count(); i++)
		{
			IEntity soldier = tb.m_aPassengers[i];
			if (!soldier || soldier.IsDeleted())
				continue;

			if (CompartmentAccessComponent.GetVehicleIn(soldier) == tb.m_Boat)
			{
				// Lock AI off during open-water crossing so soldiers stay crouched in brace positions
				SetEntityAIActive(soldier, false);
				seatedCount++;
			}
			else
			{
				unseatedCount++;
				if (attempt < 3)
					SeatInCargoSlot(soldier, tb.m_Boat);
			}
		}

		if (unseatedCount > 0 && attempt < 3)
		{
			GetGame().GetCallqueue().CallLater(VerifyAIBoatPassengersSeated, 400, false, tb, attempt + 1);
			return;
		}

		if (unseatedCount > 0)
		{
			for (int j = tb.m_aPassengers.Count() - 1; j >= 0; j--)
			{
				IEntity stray = tb.m_aPassengers[j];
				if (!stray || stray.IsDeleted())
				{
					tb.m_aPassengers.RemoveOrdered(j);
					continue;
				}
				if (CompartmentAccessComponent.GetVehicleIn(stray) != tb.m_Boat)
				{
					tb.m_aPassengers.RemoveOrdered(j);
					m_aAssaultAISoldiers.RemoveItem(stray);
					SCR_EntityHelper.DeleteEntityAndChildren(stray);
				}
			}
		}

		PrintFormat("HUSKA_OMAHA | Verified %1/%2 US AI soldiers seated in brace positions aboard %3 (attempt=%4)",
			seatedCount, tb.m_aPassengers.Count(), tb.m_Boat.GetName(), attempt);
	}

	//------------------------------------------------------------------------------------------------
	protected void DisembarkAIBoatPassengers(HUSKA_OMAHA_TrackedBoat tb)
	{
		if (!Replication.IsServer() || !m_bActive || !tb || !tb.m_Boat || tb.m_Boat.IsDeleted())
			return;

		SignalsManagerComponent sig = SignalsManagerComponent.Cast(tb.m_Boat.FindComponent(SignalsManagerComponent));
		if (sig)
		{
			int rIdx = sig.AddOrFindSignal("Ramp", 0);
			if (rIdx >= 0)
				sig.SetSignalValue(rIdx, 1.0);
		}

		if (!tb.m_aPassengers || tb.m_aPassengers.IsEmpty())
			return;

		int count = tb.m_aPassengers.Count();
		for (int i = 0; i < count; i++)
		{
			int delayMs = i * AI_BOAT_DISEMBARK_STEP_MS;
			if (delayMs <= 0)
				DisembarkSingleAISoldier(tb, i);
			else
				GetGame().GetCallqueue().CallLater(DisembarkSingleAISoldier, delayMs, false, tb, i);
		}

		int orderDelay = count * AI_BOAT_DISEMBARK_STEP_MS + 250;
		GetGame().GetCallqueue().CallLater(OrderAIGroupUpBeach, orderDelay, false, tb);
		PrintFormat("HUSKA_OMAHA | Disembarking %1 US AI soldiers from %2", count, tb.m_Boat.GetName());
	}

	//------------------------------------------------------------------------------------------------
	protected void DisembarkSingleAISoldier(HUSKA_OMAHA_TrackedBoat tb, int idx)
	{
		if (!Replication.IsServer() || !m_bActive || !tb || !tb.m_Boat || tb.m_Boat.IsDeleted() || !tb.m_aPassengers)
			return;
		if (idx < 0 || idx >= tb.m_aPassengers.Count())
			return;

		IEntity soldier = tb.m_aPassengers[idx];
		if (!soldier || soldier.IsDeleted())
			return;

		SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(soldier);
		if (ch && ch.GetCharacterController() && ch.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		vector boatPos = tb.m_Boat.GetOrigin();
		vector boatFwd = tb.m_Boat.GetTransformAxis(2);
		boatFwd[1] = 0.0;
		if (boatFwd.NormalizeSize() < 0.01)
			boatFwd = Vector(0.0, 0.0, -1.0);
		vector boatRight = Vector(boatFwd[2], 0.0, -boatFwd[0]);

		int eRow = idx / 2;
		int eCol = idx % 2;
		float fwdDist = 6.8 + eRow * 1.4;
		float sideOff = -1.1 + eCol * 2.2 + Math.RandomFloat(-0.3, 0.3);
		vector exitPos = boatPos + boatFwd * fwdDist + boatRight * sideOff;
		float surfY = world.GetSurfaceY(exitPos[0], exitPos[2]);
		if (surfY > -200.0)
			exitPos[1] = Math.Max(surfY, 0.02) + 0.08;
		else
			exitPos[1] = boatPos[1] + 0.1;

		vector exitMat[4];
		Math3D.MatrixIdentity4(exitMat);
		exitMat[0] = boatRight;
		exitMat[1] = Vector(0.0, 1.0, 0.0);
		exitMat[2] = boatFwd;
		exitMat[3] = exitPos;

		CompartmentAccessComponent access = CompartmentAccessComponent.Cast(soldier.FindComponent(CompartmentAccessComponent));
		if (access && CompartmentAccessComponent.GetVehicleIn(soldier) != null)
		{
			access.GetOutVehicle_NoDoor(exitMat, false, false, true);
			if (CompartmentAccessComponent.GetVehicleIn(soldier) != null)
			{
				access.GetOutVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);
				soldier.SetOrigin(exitPos);
			}
		}

		SilenceCharacterVoice(soldier);
		SetDamageEnabled(soldier, true);
		SetEntityAIActive(soldier, true);

		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
		if (combat)
			combat.SetAISkill(EAISkill.NOOB);
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderAIGroupUpBeach(HUSKA_OMAHA_TrackedBoat tb)
	{
		if (!Replication.IsServer() || !m_bActive || !tb || !tb.m_PassengerGroup || tb.m_PassengerGroup.IsDeleted())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		int ashore = 0;
		int total = 0;
		if (tb.m_aPassengers)
		{
			total = tb.m_aPassengers.Count();
			foreach (IEntity s : tb.m_aPassengers)
			{
				if (s && !s.IsDeleted() && CompartmentAccessComponent.GetVehicleIn(s) == null)
					ashore++;
			}
		}

		// Hold lower-beach obstacle cover well south of WIRE_L1 (Z=4600) so US AI never path into barbed wire
		float tx = Math.Clamp(tb.m_vBeachGoal[0] + Math.RandomFloat(-5.0, 2.0), 4410.0, 4454.0);
		float tz = Math.RandomFloat(4628.0, 4634.0);
		float ty = world.GetSurfaceY(tx, tz);
		vector wpPos = Vector(tx, ty, tz);

		IEntity wpEnt = SpawnEntityAt(PREFAB_WP_DEFEND, wpPos, 0.0);
		if (!wpEnt)
			return;

		m_aAssaultAIWaypoints.Insert(wpEnt);
		AIWaypoint wp = AIWaypoint.Cast(wpEnt);
		if (wp)
		{
			wp.SetCompletionRadius(5.0);
			tb.m_PassengerGroup.AddWaypoint(wp);
		}

		SCR_AIGroupUtilityComponent util = tb.m_PassengerGroup.GetGroupUtilityComponent();
		if (util)
			util.SetMaxAutonomousDistance(4.0);

		PrintFormat("HUSKA_OMAHA | Disembarked AI group holding beach cover -> (%1, %2) (ashore=%3/%4)", Math.Round(tx), Math.Round(tz), ashore, total);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnEntityAt(ResourceName prefab, vector pos, float yawDeg)
	{
		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
			return null;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(yawDeg, 0, 0), sp.Transform);
		sp.Transform[3] = pos;
		return GetGame().SpawnEntityPrefab(res, GetGame().GetWorld(), sp);
	}

	//------------------------------------------------------------------------------------------------
	protected void VerifyBoatRampLowered(HUSKA_OMAHA_TrackedBoat tb)
	{
		if (!Replication.IsServer() || !m_bActive || !tb || !tb.m_Boat || tb.m_Boat.IsDeleted() || tb.m_bRampChecked)
			return;

		tb.m_bRampChecked = true;
		SignalsManagerComponent sig = SignalsManagerComponent.Cast(tb.m_Boat.FindComponent(SignalsManagerComponent));
		if (sig)
		{
			int idx = sig.AddOrFindSignal("Ramp", 0);
			if (idx >= 0 && sig.GetSignalValue(idx) < 0.5)
			{
				sig.SetSignalValue(idx, 1.0);
				PrintFormat("HUSKA_OMAHA | Ramp failsafe opened bow ramp on %1", tb.m_Boat.GetName());
			}
		}
	}

}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class HUSKA_OMAHA_StartAssaultScript : GC_MissionScript
{
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		HUSKA_OMAHA_DirectorComponent dir = HUSKA_OMAHA_DirectorComponent.GetInstance();
		if (!dir)
		{
			Print("HUSKA_OMAHA | Director component missing — cannot launch assault", LogLevel.ERROR);
			return false;
		}

		dir.LaunchInitialAssault();
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class HUSKA_OMAHA_ReinforcementWaveScript : GC_MissionScript
{
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		HUSKA_OMAHA_DirectorComponent dir = HUSKA_OMAHA_DirectorComponent.GetInstance();
		if (!dir)
			return false;

		dir.LaunchReinforcementWave(manager);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class HUSKA_OMAHA_MarkObjectiveSeizedScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Exact world entity name of the objective GC_MapShapeComponent polyline.")]
	protected string m_sShapeEntityName;

	override bool IsValid()
	{
		return !m_sShapeEntityName.IsEmpty();
	}

	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer() || !IsValid())
			return false;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return false;

		IEntity ent = world.FindEntityByName(m_sShapeEntityName);
		if (!ent)
			return false;

		GC_MapShapeComponent shape = GC_MapShapeComponent.Cast(ent.FindComponent(GC_MapShapeComponent));
		if (!shape)
			return false;

		int lineBlue = Color(0.12, 0.55, 0.96, 0.92).PackToInt();
		int fillBlue = Color(0.12, 0.55, 0.96, 0.20).PackToInt();
		shape.SetStyle(lineBlue, 3.0, false, true, fillBlue);
		if (m_sShapeEntityName == "Shape_Obj_Bunkers")
		{
			HUSKA_OMAHA_DirectorComponent dir = HUSKA_OMAHA_DirectorComponent.GetInstance();
			if (dir)
				dir.OnBunkersSecured();
		}
		PrintFormat("HUSKA_OMAHA | Objective '%1' seized — map shape flipped to BLUE", m_sShapeEntityName);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class HUSKA_OMAHA_OnBeachSeizedScript : GC_MissionScript
{
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		HUSKA_OMAHA_DirectorComponent dir = HUSKA_OMAHA_DirectorComponent.GetInstance();
		if (!dir)
			return false;

		dir.OnBeachSeized();
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class HUSKA_OMAHA_OnVictoryScript : GC_MissionScript
{
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		HUSKA_OMAHA_DirectorComponent dir = HUSKA_OMAHA_DirectorComponent.GetInstance();
		if (!dir)
			return false;

		dir.OnVictory();
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Full-screen black intro title card (modeled on Before the Dawn) that hides offshore spawn-in,
//! Wave 1 boat teleport/boarding at Match start, and reinforcement wave teleports, then fades out smoothly.
[ComponentEditorProps(category: "GameScripted/BloodyOmaha", description: "Full-screen black Omaha Beach title card hiding spawn-in, Wave 1 boarding, and respawn wave teleports")]
class HUSKA_OMAHA_IntroSequenceComponentClass : ScriptComponentClass
{
}

class HUSKA_OMAHA_IntroSequenceComponent : ScriptComponent
{
	protected static const ResourceName LAYOUT_INTRO = "{6F44060619449001}UI/layouts/Huska/OMAHA_IntroOverlay.layout";
	protected static const ResourceName LAYOUT_RESPAWN_HUD = "{79C8E2442DF142AB}UI/layouts/Mission/Lobby_StagingCountdown.layout";
	protected static const ResourceName SOUND_INTRO_SPEECH = "{6F44060619449102}worlds/Huska/BloodyOmaha/Sounds/OMAHA_IntroSpeech.acp";
	protected static const string SOUND_EVENT_INTRO_SPEECH = "SOUND_OMAHA_INTRO_SPEECH";
	protected static const float FADE_START_MS = 15000.0;
	protected static const float FADE_DURATION_MS = 1800.0;
	protected static const float FADE_START_REINF_MS = 3200.0;
	protected static const float FADE_DURATION_REINF_MS = 1500.0;
	protected static const float FADE_POLL_MS = 100.0;
	protected static const float SEATED_SETTLE_MS = 500.0;
	protected static const float MAX_WAIT_FOR_BOARD_MS = 20000.0;
	protected static const float MAX_WAIT_NO_BODY_MS = 16000.0;
	protected static const float MAX_WAIT_REINF_BOARD_MS = 9000.0;
	protected static const float MAX_WAIT_REINF_NO_BODY_MS = 5500.0;
	protected static const float RESPAWN_PRETRIGGER_LEAD_SEC = 1.0;
	protected static const float STAGING_GUARD_RADIUS = 80.0;
	protected static const int RESPAWN_HUD_POLL_MS = 1000;

	protected static HUSKA_OMAHA_IntroSequenceComponent s_Instance;

	[RplProp()]
	protected float m_fNextWaveServerSec = -1.0;
	[RplProp()]
	protected bool m_bRespawnWavesActive = false;
	[RplProp()]
	protected bool m_bWaveOnBeach = false;
	[RplProp()]
	protected int m_iReplicatedWaveNum = 1;

	protected GC_LobbyManager m_LobbyManager;
	protected Widget m_wOverlay;
	protected Widget m_wRespawnHud;
	protected int m_iLastRespawnSecond = -1;
	protected bool m_bLastWaveOnBeach = false;
	protected bool m_bRespawnHudPolling;
	protected float m_fFadeElapsedMs;
	protected float m_fIntroElapsedMs;
	protected float m_fSeatedHoldMs;
	protected float m_fLastRespawnCardWaveSec = -1.0;
	protected float m_fActiveFadeDurationMs = FADE_DURATION_MS;
	protected bool m_bIntroStarted;
	protected bool m_bIsRespawnCard;
	protected bool m_bFadeOutStarted;
	protected AudioHandle m_IntroSpeechAudio = AudioHandle.Invalid;
	protected bool m_bIntroSpeechPlayed;
	protected int m_iHiddenBrokenRivers = 0;

	//------------------------------------------------------------------------------------------------
	protected void MarkWaveReplicated()
	{
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	static void SetNextRespawnWave(float delaySec, bool onBeach, int waveNum = 1)
	{
		if (!Replication.IsServer() || !s_Instance || !s_Instance.GetOwner())
			return;
		ChimeraWorld cw = ChimeraWorld.CastFrom(s_Instance.GetOwner().GetWorld());
		if (!cw)
			return;
		float nowSec = cw.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		s_Instance.m_fNextWaveServerSec = nowSec + delaySec;
		s_Instance.m_bRespawnWavesActive = true;
		s_Instance.m_bWaveOnBeach = onBeach;
		s_Instance.m_iReplicatedWaveNum = waveNum;
		s_Instance.MarkWaveReplicated();
	}

	//------------------------------------------------------------------------------------------------
	static void ClearRespawnWave()
	{
		if (!Replication.IsServer() || !s_Instance)
			return;
		s_Instance.m_bRespawnWavesActive = false;
		s_Instance.m_fNextWaveServerSec = -1.0;
		s_Instance.MarkWaveReplicated();
	}

	//------------------------------------------------------------------------------------------------
	static void NotifyRespawnWaveCard(int waveNum)
	{
		if (!Replication.IsServer() || !s_Instance)
			return;
		s_Instance.TriggerRespawnWaveCardServer(waveNum);
	}

	//------------------------------------------------------------------------------------------------
	protected void TriggerRespawnWaveCardServer(int waveNum)
	{
		if (!Replication.IsServer())
			return;
		Rpc(RpcDo_ShowRespawnCard, waveNum);
		if (!System.IsConsoleApp())
			RpcDo_ShowRespawnCard(waveNum);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_ShowRespawnCard(int waveNum)
	{
		if (System.IsConsoleApp() || m_wOverlay != null)
			return;

		if (!m_LobbyManager)
			m_LobbyManager = GC_LobbyManager.GetManager();

		GC_LobbyPlayerController lpc = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		bool show = IsLocalPlayerAtOffshoreStaging()
			|| (lpc && lpc.GetLobbyPlayerState() == GC_ELobbyPlayerState.SPECTATOR && IsLocalPlayerKIAUS());

		if (!show)
			return;

		if (m_wRespawnHud)
			m_wRespawnHud.SetVisible(false);
		m_iLastRespawnSecond = -1;
		StartClientRespawnCard(waveNum);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLocalPlayerKIAUS()
	{
		if (!m_LobbyManager)
			m_LobbyManager = GC_LobbyManager.GetManager();
		PlayerController pc = GetGame().GetPlayerController();
		if (!m_LobbyManager || !pc)
			return false;

		GC_Slot slot = m_LobbyManager.GetSlotByPlayerId(pc.GetPlayerId());
		if (!slot || !slot.IsKIA())
			return false;
		SCR_AIGroup grp = slot.GetGroup();
		if (!grp || !grp.GetFaction())
			return false;
		return grp.GetFaction().GetFactionKey() == "US";
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLocalPlayerAtOffshoreStaging()
	{
		PlayerController pc = GetGame().GetPlayerController();
		BaseWorld world = GetGame().GetWorld();
		if (!pc || !world)
			return false;

		SCR_ChimeraCharacter localChar = SCR_ChimeraCharacter.Cast(pc.GetControlledEntity());
		if (!localChar || localChar.GetFactionKey() != "US")
			return false;

		CharacterControllerComponent cc = localChar.GetCharacterController();
		if (!cc || cc.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		IEntity staging = world.FindEntityByName("Respawn_StagingAnchor");
		if (!staging)
			return false;

		return vector.DistanceXZ(localChar.GetOrigin(), staging.GetOrigin()) <= STAGING_GUARD_RADIUS;
	}


	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_Instance = this;
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		if (!GetGame() || !GetGame().InPlayMode())
			return;

		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(HideBrokenNormandyRivers, 500, false);

		m_LobbyManager = GC_LobbyManager.GetManager();
		if (m_LobbyManager)
		{
			SCR_EGameModeState phase = m_LobbyManager.GetLobbyPhase();
			if (phase == SCR_EGameModeState.GAME)
			{
				// Already in GAME (e.g., JIP client): start countdown HUD only, never replay opening intro.
				StartRespawnHudPolling();
				return;
			}
			m_LobbyManager.m_OnLobbyPhaseChanged.Insert(OnLobbyPhaseChanged);
		}

		if (!System.IsConsoleApp())
			AudioSystem.PlayEventInitialize(SOUND_INTRO_SPEECH);
	}

	//------------------------------------------------------------------------------------------------
	protected void HideBrokenNormandyRivers()
	{
		if (!GetGame() || !GetGame().InPlayMode())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		m_iHiddenBrokenRivers = 0;

		array<RiverEntity> rivers = {};
		RiverEntity.GetExistingInstances(rivers);

		vector brokenA = Vector(3780.357, 46.048, 2969.591);
		vector brokenB = Vector(1510.548, 8.069, 1824.880);

		foreach (RiverEntity river : rivers)
		{
			if (!river || river.GetWorld() != world)
				continue;

			vector pos = river.GetOrigin();
			if (vector.DistanceXZ(pos, brokenA) <= 10.0 || vector.DistanceXZ(pos, brokenB) <= 10.0)
			{
				int flagsBefore = river.GetFlags();
				river.ClearFlags(EntityFlags.VISIBLE | EntityFlags.TRACEABLE, true);
				m_iHiddenBrokenRivers++;
				PrintFormat("HUSKA_OMAHA | Hid broken Normandy RiverEntity at %1 (flagsBefore=%2 flagsAfter=%3)", pos, flagsBefore, river.GetFlags());
			}
		}

		PrintFormat("HUSKA_OMAHA | Broken Normandy river cleanup checked (totalRivers=%1 hidden=%2)", rivers.Count(), m_iHiddenBrokenRivers);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartRespawnHudPolling()
	{
		if (System.IsConsoleApp() || m_bRespawnHudPolling || !GetGame() || !GetGame().GetCallqueue())
			return;
		m_bRespawnHudPolling = true;
		GetGame().GetCallqueue().CallLater(TickRespawnCountdown, RESPAWN_HUD_POLL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopRespawnHudPolling()
	{
		m_bRespawnHudPolling = false;
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(TickRespawnCountdown);
		if (m_wRespawnHud)
			m_wRespawnHud.SetVisible(false);
		m_iLastRespawnSecond = -1;
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_LobbyManager)
			m_LobbyManager.m_OnLobbyPhaseChanged.Remove(OnLobbyPhaseChanged);
		m_LobbyManager = null;

		StopRespawnHudPolling();
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(PlayOpeningSpeech);
			GetGame().GetCallqueue().Remove(HideBrokenNormandyRivers);
		}

		if (m_IntroSpeechAudio != AudioHandle.Invalid)
		{
			AudioSystem.TerminateSound(m_IntroSpeechAudio);
			m_IntroSpeechAudio = AudioHandle.Invalid;
		}

		CleanupRespawnHud();
		CleanupIntro();
		if (s_Instance == this)
			s_Instance = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickRespawnCountdown()
	{
		if (!GetGame() || !GetGame().InPlayMode() || !GetGame().GetWorkspace())
			return;

		if (!m_LobbyManager)
			m_LobbyManager = GC_LobbyManager.GetManager();

		bool inMatch = (m_LobbyManager && m_LobbyManager.GetLobbyPhase() == SCR_EGameModeState.GAME);
		GC_LobbyPlayerController lpc = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		bool isSpectator = (lpc && lpc.GetLobbyPlayerState() == GC_ELobbyPlayerState.SPECTATOR);

		if (!inMatch || m_wOverlay != null || !m_bRespawnWavesActive || m_fNextWaveServerSec <= 0.0 || !isSpectator)
		{
			if (m_wRespawnHud)
				m_wRespawnHud.SetVisible(false);
			m_iLastRespawnSecond = -1;
			return;
		}

		ChimeraWorld cw = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!cw)
			return;

		float nowSec = cw.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		float rawDiff = m_fNextWaveServerSec - nowSec;

		// Proactive client pre-trigger hides the 0.5s staging island spawn flash for KIA US spectators
		if (!m_bWaveOnBeach && rawDiff <= RESPAWN_PRETRIGGER_LEAD_SEC && rawDiff > -2.5
			&& m_fLastRespawnCardWaveSec != m_fNextWaveServerSec && IsLocalPlayerKIAUS())
		{
			m_fLastRespawnCardWaveSec = m_fNextWaveServerSec;
			if (m_wRespawnHud)
				m_wRespawnHud.SetVisible(false);
			m_iLastRespawnSecond = -1;
			StartClientRespawnCard(m_iReplicatedWaveNum + 1);
			return;
		}

		// Wait cleanly without modulo wrapping if server wave timestamp hasn't updated yet
		if (rawDiff <= 0.0)
		{
			if (m_wRespawnHud)
				m_wRespawnHud.SetVisible(false);
			m_iLastRespawnSecond = -1;
			return;
		}
		int remaining = Math.Ceil(rawDiff);

		if (!m_wRespawnHud)
			m_wRespawnHud = GetGame().GetWorkspace().CreateWidgets(LAYOUT_RESPAWN_HUD);
		if (!m_wRespawnHud)
			return;

		Widget card = m_wRespawnHud.FindAnyWidget("StagingCountdownCard");
		if (card)
		{
			float top = 28.0;
			if (lpc.GC_AnnouncementActive())
				top += 38.0;
			if (lpc.GC_SetupActive())
				top += 38.0;
			FrameSlot.SetPos(card, 0, top);
		}

		if (remaining != m_iLastRespawnSecond || m_bWaveOnBeach != m_bLastWaveOnBeach)
		{
			m_iLastRespawnSecond = remaining;
			m_bLastWaveOnBeach = m_bWaveOnBeach;

			TextWidget title = TextWidget.Cast(m_wRespawnHud.FindAnyWidget("StagingCountdownTitle"));
			TextWidget timer = TextWidget.Cast(m_wRespawnHud.FindAnyWidget("StagingCountdownTime"));
			if (title)
			{
				if (m_bWaveOnBeach)
					title.SetText("NEXT RESPAWN WAVE");
				else
					title.SetText("NEXT BOAT WAVE");
			}
			if (timer)
			{
				timer.SetText(string.Format("%1:%2", remaining / 60, (remaining % 60).ToString(2)));
				if (remaining <= 10)
					timer.SetColor(Color.FromInt(0xFFFFD34E));
				else
					timer.SetColor(Color.White);
				GC_CountdownHud.Fit(m_wRespawnHud, timer);
			}
		}

		m_wRespawnHud.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanupRespawnHud()
	{
		if (m_wRespawnHud)
		{
			m_wRespawnHud.RemoveFromHierarchy();
			m_wRespawnHud = null;
		}
		m_iLastRespawnSecond = -1;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLobbyPhaseChanged(SCR_EGameModeState phase)
	{
		if (phase != SCR_EGameModeState.GAME)
		{
			StopRespawnHudPolling();
			return;
		}

		StartRespawnHudPolling();
		if (m_bIntroStarted)
			return;

		m_bIntroStarted = true;
		if (!System.IsConsoleApp())
			StartClientIntro();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartClientIntro()
	{
		if (!GetGame() || !GetGame().GetWorkspace())
			return;

		CleanupIntro();
		m_wOverlay = GetGame().GetWorkspace().CreateWidgets(LAYOUT_INTRO);
		if (m_wOverlay)
		{
			m_wOverlay.SetZOrder(100000);
			FrameSlot.SetAnchorMin(m_wOverlay, 0, 0);
			FrameSlot.SetAnchorMax(m_wOverlay, 1, 1);
			FrameSlot.SetOffsets(m_wOverlay, 0, 0, 0, 0);
			m_wOverlay.SetOpacity(1.0);
		}
		PrintFormat("HUSKA_OMAHA | Intro title card started (overlay=%1)", (m_wOverlay != null));

		UpdateIntroBoatText();
		m_bIsRespawnCard = false;
		m_fActiveFadeDurationMs = FADE_DURATION_MS;
		m_fIntroElapsedMs = FADE_START_MS;
		m_fSeatedHoldMs = 0.0;
		m_bFadeOutStarted = false;

		ScriptCallQueue cq = GetGame().GetCallqueue();
		if (cq)
		{
			cq.CallLater(PlayOpeningSpeech, 250, false);
			cq.CallLater(UpdateIntroBoatText, 300, false);
			cq.CallLater(UpdateIntroBoatText, 900, false);
			cq.CallLater(SetAssaultStatusText, 13600, false);
			cq.CallLater(BeginFadeOutCheck, (int)FADE_START_MS, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void PlayOpeningSpeech()
	{
		if (System.IsConsoleApp() || m_bIntroSpeechPlayed)
			return;
		m_bIntroSpeechPlayed = true;

		vector cam[4];
		Math3D.MatrixIdentity4(cam);
		BaseWorld world = GetGame().GetWorld();
		if (world)
			world.GetCurrentCamera(cam);
		m_IntroSpeechAudio = AudioSystem.PlayEvent(SOUND_INTRO_SPEECH, SOUND_EVENT_INTRO_SPEECH, cam);
		PrintFormat("HUSKA_OMAHA | Opening speech triggered (handleValid=%1)", (m_IntroSpeechAudio != AudioHandle.Invalid));
	}

	//------------------------------------------------------------------------------------------------
	protected void StartClientRespawnCard(int waveNum)
	{
		if (!GetGame() || !GetGame().GetWorkspace())
			return;

		CleanupIntro();
		m_wOverlay = GetGame().GetWorkspace().CreateWidgets(LAYOUT_INTRO);
		if (m_wOverlay)
		{
			m_wOverlay.SetZOrder(100000);
			FrameSlot.SetAnchorMin(m_wOverlay, 0, 0);
			FrameSlot.SetAnchorMax(m_wOverlay, 1, 1);
			FrameSlot.SetOffsets(m_wOverlay, 0, 0, 0, 0);
			m_wOverlay.SetOpacity(1.0);
			TextWidget titleWidget = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroTitle"));
			if (titleWidget)
				titleWidget.SetText("BLOODY OMAHA");
			TextWidget dtWidget = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroDateTime"));
			if (dtWidget)
				dtWidget.SetText("June 6, 1944  —  Reinforcement Wave");
			TextWidget boatWidget = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroBoat"));
			if (boatWidget)
				boatWidget.SetText(string.Format("REINFORCEMENT WAVE %1  —  LCVP HIGGINS BOAT", Math.Max(waveNum, 2)));
			TextWidget statusWidget = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroStatus"));
			if (statusWidget)
			{
				statusWidget.SetText("STAND BY  —  BOARDING LANDING CRAFT");
				statusWidget.SetColor(Color.FromRGBA(230, 199, 89, 255));
			}
		}

		PrintFormat("HUSKA_OMAHA | Reinforcement wave %1 title card started (overlay=%2)", Math.Max(waveNum, 2), (m_wOverlay != null));

		m_bIsRespawnCard = true;
		m_fActiveFadeDurationMs = FADE_DURATION_REINF_MS;
		m_fIntroElapsedMs = FADE_START_REINF_MS;
		m_fSeatedHoldMs = 0.0;
		m_bFadeOutStarted = false;

		ScriptCallQueue cq = GetGame().GetCallqueue();
		if (cq)
		{
			cq.CallLater(SetRespawnStatusText, 2400, false);
			cq.CallLater(BeginFadeOutCheck, (int)FADE_START_REINF_MS, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetRespawnStatusText()
	{
		if (!m_wOverlay)
			return;

		TextWidget status = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroStatus"));
		if (status)
		{
			status.SetText("HEADING FOR THE BEACH!");
			status.SetColor(Color.FromRGBA(80, 255, 110, 255));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateIntroBoatText()
	{
		if (!m_wOverlay)
			return;

		TextWidget boatWidget = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroBoat"));
		if (!boatWidget)
			return;

		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return;

		SCR_GroupsManagerComponent gm = SCR_GroupsManagerComponent.GetInstance();
		if (!gm)
			return;

		SCR_AIGroup grp = gm.GetPlayerGroup(pc.GetPlayerId());
		if (!grp)
			return;

		string nm = grp.GetName();
		if (nm == "Rifle1")
			boatWidget.SetText("FIRST WAVE  —  BOAT 1 (EASY RED — FAR WEST)");
		else if (nm == "PltHQ" || nm == "Weapons")
			boatWidget.SetText("FIRST WAVE  —  BOAT 2 (EASY RED — WEST)");
		else if (nm == "Assault1" || nm == "Assault2")
			boatWidget.SetText("FIRST WAVE  —  BOAT 3 (EASY RED — EAST-CENTER)");
		else if (nm == "Rifle2")
			boatWidget.SetText("FIRST WAVE  —  BOAT 4 (FOX GREEN — EAST)");
		else if (nm == "Rifle3")
			boatWidget.SetText("FIRST WAVE  —  BOAT 5 (FOX GREEN — FAR EAST)");
		else
			boatWidget.SetText("FIRST WAVE  —  LCVP HIGGINS BOAT");
	}

	//------------------------------------------------------------------------------------------------
	protected void SetAssaultStatusText()
	{
		if (!m_wOverlay)
			return;

		TextWidget status = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroStatus"));
		if (status)
		{
			status.SetText("CLEAR THE WATERLINE  —  TAKE THE SEAWALL!");
			status.SetColor(Color.FromRGBA(80, 255, 110, 255));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginFadeOutCheck()
	{
		CheckReadyToFadeOut();
		if (m_wOverlay && !m_bFadeOutStarted && GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(CheckReadyToFadeOut, (int)FADE_POLL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckReadyToFadeOut()
	{
		if (!m_wOverlay || m_bFadeOutStarted)
		{
			if (GetGame() && GetGame().GetCallqueue())
				GetGame().GetCallqueue().Remove(CheckReadyToFadeOut);
			return;
		}

		float maxWaitBoard = MAX_WAIT_FOR_BOARD_MS;
		float maxWaitNoBody = MAX_WAIT_NO_BODY_MS;
		if (m_bIsRespawnCard)
		{
			maxWaitBoard = MAX_WAIT_REINF_BOARD_MS;
			maxWaitNoBody = MAX_WAIT_REINF_NO_BODY_MS;
		}

		IEntity localEnt = null;
		PlayerController pc = GetGame().GetPlayerController();
		if (pc)
			localEnt = pc.GetControlledEntity();
		SCR_ChimeraCharacter localChar = SCR_ChimeraCharacter.Cast(localEnt);

		if (localChar && localChar.GetFactionKey() == "US")
		{
			if (CompartmentAccessComponent.GetVehicleIn(localChar) != null)
			{
				m_fSeatedHoldMs += FADE_POLL_MS;
				if (m_fSeatedHoldMs >= SEATED_SETTLE_MS)
				{
					if (GetGame() && GetGame().GetCallqueue())
						GetGame().GetCallqueue().Remove(CheckReadyToFadeOut);
					m_bFadeOutStarted = true;
					StartFadeOut();
					return;
				}
			}
			else
			{
				m_fSeatedHoldMs = 0.0;
				if (m_fIntroElapsedMs >= maxWaitBoard)
				{
					if (GetGame() && GetGame().GetCallqueue())
						GetGame().GetCallqueue().Remove(CheckReadyToFadeOut);
					m_bFadeOutStarted = true;
					StartFadeOut();
					return;
				}
			}
		}
		else
		{
			if (localEnt != null || m_fIntroElapsedMs >= maxWaitNoBody)
			{
				if (GetGame() && GetGame().GetCallqueue())
					GetGame().GetCallqueue().Remove(CheckReadyToFadeOut);
				m_bFadeOutStarted = true;
				StartFadeOut();
				return;
			}
		}

		m_fIntroElapsedMs += FADE_POLL_MS;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartFadeOut()
	{
		m_fFadeElapsedMs = 0.0;
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(TickFadeOut, 30, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickFadeOut()
	{
		m_fFadeElapsedMs += 30.0;
		float dur = Math.Max(m_fActiveFadeDurationMs, 100.0);
		float alpha = Math.Clamp(1.0 - (m_fFadeElapsedMs / dur), 0.0, 1.0);
		if (m_wOverlay)
			m_wOverlay.SetOpacity(alpha);

		if (m_fFadeElapsedMs >= dur)
		{
			if (GetGame() && GetGame().GetCallqueue())
				GetGame().GetCallqueue().Remove(TickFadeOut);
			bool wasReinf = m_bIsRespawnCard;
			CleanupIntro();
			if (wasReinf)
				Print("HUSKA_OMAHA | Reinforcement wave title card fade-out complete");
			else
				Print("HUSKA_OMAHA | Intro title card fade-out complete");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanupIntro()
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			ScriptCallQueue cq = GetGame().GetCallqueue();
			cq.Remove(UpdateIntroBoatText);
			cq.Remove(SetAssaultStatusText);
			cq.Remove(SetRespawnStatusText);
			cq.Remove(BeginFadeOutCheck);
			cq.Remove(CheckReadyToFadeOut);
			cq.Remove(StartFadeOut);
			cq.Remove(TickFadeOut);
		}
		if (m_wOverlay)
		{
			m_wOverlay.RemoveFromHierarchy();
			m_wOverlay = null;
		}
		m_bIsRespawnCard = false;
		m_bFadeOutStarted = false;
	}
}
