//! Before the Dawn (June 6, 1944 — Belleau Wood NE Sector: Fort Douay & Buire Village, 101st Airborne):
//! - Suppresses Squad Leader BFT map markers via custom SCR_MapMarkerEntrySquadLeader subclass
//! - Live random 4-sided high-altitude static-line parachute drop surrounding Fort Douay & Buire Village
//! - Full parachute landing damage immunity + auto-removal of chute pack + full heal (incl. ACE Medical) on touchdown
//! - Strict radio enforcement (only the 5 RTOs carry radios; RTOs unpack SCR-300 manpack on landing)
//! - 5 soft conical volumetric-particle sweeping AA sky searchlights + dynamic spotlight & lens flare
//! - Close-in Douglas C-47 Skytrain armada directly over all 4 drop zones + player drops, with up to 5 C-47s
//!   struck by AA flak mid-air and spiraling down in flames to fiery ground crashes!
//! - Wide spread-out D-Day AA flak barrage across the entire pre-dawn sky + German illum flares
//! - Live RED -> BLUE map circle flip as Fort Douay and Buire Village are seized to secure the advance into Epaux-Bezu

//------------------------------------------------------------------------------------------------
//! Black-screen C-47 interior intro overlay (2D cabin engine rumble + date/time/location card).
//! Also replicates actual GAME-start server timestamp so JIP searchlight shutoff never triggers off lobby uptime!
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Black-screen C-47 interior intro overlay and GAME-start timestamp")]
class HUSKA_BTD_IntroSequenceComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_IntroSequenceComponent : ScriptComponent
{
	protected static const ResourceName LAYOUT_INTRO = "{6E824B7D19444001}UI/layouts/Huska/BTD_IntroOverlay.layout";
	protected static const ResourceName SOUND_INTRO_CABIN = "{6E824B7D19444002}worlds/Huska/BeforeTheDawn/Sounds/BTD_IntroCabin.acp";
	protected static const string SOUND_EVENT_CABIN = "SOUND_BTD_CABIN_INTRO";
	protected static const float FADE_START_MS = 8500.0;
	protected static const float FADE_DURATION_MS = 1800.0;
	protected static const float FADE_POLL_MS = 100.0;
	protected static const float AIRBORNE_MIN_AGL = 80.0;
	protected static const float AIRBORNE_SETTLE_MS = 500.0;
	protected static const float MAX_WAIT_FOR_DROP_MS = 16000.0;
	protected static const float MAX_WAIT_NO_BODY_MS = 11000.0;

	protected static HUSKA_BTD_IntroSequenceComponent s_Instance;

	[RplProp()]
	protected float m_fGameStartServerTime = -1.0;

	[RplProp()]
	protected float m_fLastPlaneClearedServerTime = -1.0;

	[RplProp()]
	protected float m_fSpotlightShutoffServerTime = -1.0;

	[RplProp()]
	protected bool m_bTracersActive = true;

	[RplProp(onRplName: "OnChalkAssignmentsChanged")]
	protected int m_iChalkDZPacked = -1;

	protected GC_LobbyManager m_LobbyManager;
	protected Widget m_wOverlay;
	protected AudioHandle m_CabinAudio = AudioHandle.Invalid;
	protected float m_fFadeElapsedMs;
	protected float m_fIntroElapsedMs;
	protected float m_fAirborneHoldMs;
	protected bool m_bIntroStarted;
	protected bool m_bFadeOutStarted;

	//------------------------------------------------------------------------------------------------
	static float GetGameStartServerTime()
	{
		if (s_Instance)
			return s_Instance.m_fGameStartServerTime;
		return -1.0;
	}

	//------------------------------------------------------------------------------------------------
	static bool AreAATracersActive()
	{
		if (s_Instance)
			return s_Instance.m_bTracersActive;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static float GetLastPlaneClearedServerTime()
	{
		if (s_Instance)
			return s_Instance.m_fLastPlaneClearedServerTime;
		return -1.0;
	}

	//------------------------------------------------------------------------------------------------
	static float GetSpotlightShutoffServerTime()
	{
		if (s_Instance)
			return s_Instance.m_fSpotlightShutoffServerTime;
		return -1.0;
	}

	//------------------------------------------------------------------------------------------------
	static void DispatchParatrooperTeleport(int targetPlayerId, IEntity character, vector dropPos, float randomYawDeg)
	{
		if (!Replication.IsServer() || !s_Instance || !character)
			return;
		s_Instance.SendParatrooperTeleportServer(targetPlayerId, character, dropPos, randomYawDeg);
	}

	//------------------------------------------------------------------------------------------------
	protected void SendParatrooperTeleportServer(int targetPlayerId, IEntity character, vector dropPos, float randomYawDeg)
	{
		if (!Replication.IsServer() || !character)
			return;

		RplId charId = Replication.FindItemId(character);
		// Execute locally if this machine owns the target player (singleplayer / listen-host / offline editor Play).
		PlayerController localPc = GetGame().GetPlayerController();
		if (localPc && localPc.GetPlayerId() == targetPlayerId)
			ApplyLocalParatrooperTeleport(targetPlayerId, charId, dropPos, randomYawDeg);

		// Always broadcast to clients so the owning remote client teleports its authoritative character.
		Rpc(RpcDo_TeleportParatrooper, targetPlayerId, charId, dropPos, randomYawDeg);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_TeleportParatrooper(int targetPlayerId, RplId expectedCharId, vector dropPos, float randomYawDeg)
	{
		ApplyLocalParatrooperTeleport(targetPlayerId, expectedCharId, dropPos, randomYawDeg);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyLocalParatrooperTeleport(int targetPlayerId, RplId expectedCharId, vector dropPos, float randomYawDeg)
	{
		if (!GetGame() || !GetGame().InPlayMode())
			return;

		PlayerController pc = GetGame().GetPlayerController();
		if (!pc || pc.GetPlayerId() != targetPlayerId)
			return;

		BaseGameEntity controlled = BaseGameEntity.Cast(pc.GetControlledEntity());
		if (!controlled || controlled.IsDeleted())
			return;

		if (expectedCharId != RplId.Invalid() && Replication.FindItemId(controlled) != expectedCharId)
			return;

		SCR_PlayerTeleportedFeedbackComponent fb = SCR_PlayerTeleportedFeedbackComponent.Cast(pc.FindComponent(SCR_PlayerTeleportedFeedbackComponent));
		if (fb)
			fb.PlayerTeleported(controlled, false, SCR_EPlayerTeleportedReason.DEFAULT);

		vector tm[4];
		Math3D.AnglesToMatrix(Vector(randomYawDeg, 0.0, 0.0), tm);
		tm[3] = dropPos;

		Physics phys = controlled.GetPhysics();
		if (phys)
		{
			phys.SetVelocity(vector.Zero);
			phys.SetAngularVelocity(vector.Zero);
		}

		controlled.Teleport(tm);
		controlled.SetYawPitchRoll(Vector(randomYawDeg, 0.0, 0.0));

		if (phys)
		{
			phys.SetVelocity("0 -12 0");
			phys.SetAngularVelocity(vector.Zero);
		}

		PrintFormat("HUSKA_BTD | Client teleported paratrooper %1 to %2 (yaw %3 deg)", targetPlayerId, dropPos, Math.Round(randomYawDeg));
	}

	//------------------------------------------------------------------------------------------------
	static void NotifyLastPlaneCleared()
	{
		if (!Replication.IsServer() || !s_Instance)
			return;
		s_Instance.MarkLastPlaneClearedServer();
	}

	//------------------------------------------------------------------------------------------------
	protected void MarkLastPlaneClearedServer()
	{
		if (!Replication.IsServer() || !GetOwner() || m_fLastPlaneClearedServerTime > 0.0)
			return;

		ChimeraWorld chWorld = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (!chWorld)
			return;

		float nowSec = chWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		float delaySec = Math.RandomFloat(120.0, 240.0);
		m_fLastPlaneClearedServerTime = nowSec;
		m_fSpotlightShutoffServerTime = nowSec + delaySec;
		m_bTracersActive = false;
		Replication.BumpMe();
		PrintFormat("HUSKA_BTD | Last C-47 cleared — AA flak/tracers ending, searchlights shut off in %1s", Math.Round(delaySec));
	}

	//------------------------------------------------------------------------------------------------
	static string GetDZDisplayName(int dzIdx)
	{
		switch (dzIdx)
		{
			case 0: return "DZ ABLE";
			case 1: return "DZ BAKER";
			case 2: return "DZ CHARLIE";
			case 3: return "DZ DOG";
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	static int GetChalkNumberForGroup(SCR_AIGroup grp)
	{
		if (!grp)
			return 1;

		int co = -1;
		int plt = -1;
		int sq = -1;
		if (grp.GC_ReadCallsignIndices(co, plt, sq))
		{
			if (sq == 0)
				return 1;
			if (sq >= 1 && sq <= 4)
				return sq;
		}

		string manual = grp.GC_GetManualCallsign();
		if (manual == "1-HQ" || manual == "1-1")
			return 1;
		if (manual == "1-2")
			return 2;
		if (manual == "1-3")
			return 3;
		if (manual == "1-4")
			return 4;

		return (Math.AbsInt(grp.GetGroupID()) % 4) + 1;
	}

	//------------------------------------------------------------------------------------------------
	static int GetAssignedDZForChalk(int chalkNum)
	{
		if (!s_Instance || s_Instance.m_iChalkDZPacked < 0 || chalkNum < 1 || chalkNum > 4)
			return -1;
		return (s_Instance.m_iChalkDZPacked >> ((chalkNum - 1) * 2)) & 3;
	}

	//------------------------------------------------------------------------------------------------
	protected void GenerateChalkDZAssignmentsServer()
	{
		if (!Replication.IsServer() || m_iChalkDZPacked >= 0)
			return;

		array<int> order = { 0, 1, 2, 3 };
		for (int i = order.Count() - 1; i > 0; i--)
		{
			int j = Math.RandomInt(0, i + 1);
			int tmp = order[i];
			order[i] = order[j];
			order[j] = tmp;
		}

		m_iChalkDZPacked = (order[0] & 3) | ((order[1] & 3) << 2) | ((order[2] & 3) << 4) | ((order[3] & 3) << 6);
		Replication.BumpMe();
		PrintFormat("HUSKA_BTD | Assigned chalk DZs — Chalk 1: %1, Chalk 2: %2, Chalk 3: %3, Chalk 4: %4",
			GetDZDisplayName(order[0]), GetDZDisplayName(order[1]), GetDZDisplayName(order[2]), GetDZDisplayName(order[3]));
	}

	//------------------------------------------------------------------------------------------------
	protected void OnChalkAssignmentsChanged()
	{
		if (m_wOverlay)
			UpdateIntroChalkText();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateIntroChalkText()
	{
		if (!m_wOverlay)
			return;

		TextWidget chalkWidget = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroChalk"));
		if (!chalkWidget)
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

		int chalk = GetChalkNumberForGroup(grp);
		int dz = GetAssignedDZForChalk(chalk);
		if (dz >= 0)
			chalkWidget.SetText(string.Format("CHALK %1  —  INTENDED DROP ZONE: %2", chalk, GetDZDisplayName(dz)));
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

		if (Replication.IsServer())
			GenerateChalkDZAssignmentsServer();

		m_LobbyManager = GC_LobbyManager.GetManager();
		if (m_LobbyManager)
		{
			SCR_EGameModeState phase = m_LobbyManager.GetLobbyPhase();
			if (phase == SCR_EGameModeState.GAME)
			{
				// Already in GAME (e.g., JIP client): never replay the opening black-screen intro.
				if (Replication.IsServer() && m_fGameStartServerTime <= 0.0)
					RecordGameStartTime();
				return;
			}
			m_LobbyManager.m_OnLobbyPhaseChanged.Insert(OnLobbyPhaseChanged);
		}

		if (!System.IsConsoleApp())
			AudioSystem.PlayEventInitialize(SOUND_INTRO_CABIN);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_LobbyManager)
			m_LobbyManager.m_OnLobbyPhaseChanged.Remove(OnLobbyPhaseChanged);
		m_LobbyManager = null;

		if (GetGame() && GetGame().GetCallqueue())
		{
			ScriptCallQueue cq = GetGame().GetCallqueue();
			cq.Remove(SetGreenLightText);
			cq.Remove(UpdateIntroChalkText);
			cq.Remove(BeginFadeOutCheck);
			cq.Remove(CheckReadyToFadeOut);
			cq.Remove(StartFadeOut);
			cq.Remove(TickFadeOut);
			cq.Remove(CleanupIntro);
		}

		CleanupIntro();
		if (s_Instance == this)
			s_Instance = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void RecordGameStartTime()
	{
		if (!Replication.IsServer() || !GetOwner())
			return;
		ChimeraWorld chWorld = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (chWorld)
			m_fGameStartServerTime = chWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		GenerateChalkDZAssignmentsServer();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLobbyPhaseChanged(SCR_EGameModeState phase)
	{
		if (phase != SCR_EGameModeState.GAME || m_bIntroStarted)
			return;

		m_bIntroStarted = true;
		if (Replication.IsServer())
			RecordGameStartTime();

		if (!System.IsConsoleApp())
			StartClientIntro();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartClientIntro()
	{
		if (!GetGame() || !GetGame().GetWorkspace())
			return;

		m_wOverlay = GetGame().GetWorkspace().CreateWidgets(LAYOUT_INTRO);
		if (m_wOverlay)
			m_wOverlay.SetOpacity(1.0);
		UpdateIntroChalkText();

		vector cam[4];
		Math3D.MatrixIdentity4(cam);
		BaseWorld world = GetGame().GetWorld();
		if (world)
			world.GetCurrentCamera(cam);
		m_CabinAudio = AudioSystem.PlayEvent(SOUND_INTRO_CABIN, SOUND_EVENT_CABIN, cam);

		m_fIntroElapsedMs = FADE_START_MS;
		m_fAirborneHoldMs = 0.0;
		m_bFadeOutStarted = false;

		ScriptCallQueue cq = GetGame().GetCallqueue();
		if (cq)
		{
			cq.CallLater(UpdateIntroChalkText, 300, false);
			cq.CallLater(UpdateIntroChalkText, 900, false);
			cq.CallLater(SetGreenLightText, 7200, false);
			cq.CallLater(BeginFadeOutCheck, (int)FADE_START_MS, false);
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

		IEntity localEnt = null;
		PlayerController pc = GetGame().GetPlayerController();
		if (pc)
			localEnt = pc.GetControlledEntity();
		SCR_ChimeraCharacter localChar = SCR_ChimeraCharacter.Cast(localEnt);

		if (localChar && localChar.GetFactionKey() == "US")
		{
			BaseWorld world = localChar.GetWorld();
			float agl = 0.0;
			if (world)
			{
				vector pos = localChar.GetOrigin();
				agl = pos[1] - world.GetSurfaceY(pos[0], pos[2]);
			}

			if (agl >= AIRBORNE_MIN_AGL)
			{
				m_fAirborneHoldMs += FADE_POLL_MS;
				if (m_fAirborneHoldMs >= AIRBORNE_SETTLE_MS)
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
				m_fAirborneHoldMs = 0.0;
				if (m_fIntroElapsedMs >= MAX_WAIT_FOR_DROP_MS)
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
			if (localEnt != null || m_fIntroElapsedMs >= MAX_WAIT_NO_BODY_MS)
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
	protected void SetGreenLightText()
	{
		if (!m_wOverlay)
			return;
		TextWidget status = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroStatus"));
		if (status)
		{
			status.SetText("GREEN LIGHT!  GO!  GO!  GO!");
			status.SetColor(Color.FromRGBA(80, 255, 110, 255));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartFadeOut()
	{
		if (m_CabinAudio != AudioHandle.Invalid)
		{
			AudioSystem.TerminateSound(m_CabinAudio);
			m_CabinAudio = AudioHandle.Invalid;
		}
		m_fFadeElapsedMs = 0.0;
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(TickFadeOut, 30, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickFadeOut()
	{
		m_fFadeElapsedMs += 30.0;
		float alpha = Math.Clamp(1.0 - (m_fFadeElapsedMs / FADE_DURATION_MS), 0.0, 1.0);
		if (m_wOverlay)
			m_wOverlay.SetOpacity(alpha);

		if (m_fFadeElapsedMs >= FADE_DURATION_MS)
		{
			if (GetGame() && GetGame().GetCallqueue())
				GetGame().GetCallqueue().Remove(TickFadeOut);
			CleanupIntro();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanupIntro()
	{
		if (m_CabinAudio != AudioHandle.Invalid)
		{
			AudioSystem.TerminateSound(m_CabinAudio);
			m_CabinAudio = AudioHandle.Invalid;
		}
		if (m_wOverlay)
		{
			m_wOverlay.RemoveFromHierarchy();
			m_wOverlay = null;
		}
	}
}

//------------------------------------------------------------------------------------------------
//! Disables Squad Leader BFT markers on the map for Before the Dawn only (attached via mission marker config).
[BaseContainerProps()]
class HUSKA_BTD_NoBFTMarker : SCR_MapMarkerEntrySquadLeader
{
	//------------------------------------------------------------------------------------------------
	override protected void OnPlayerLeaderChanged(int groupID, int playerId)
	{
		// Intentionally empty: no blue-force tracker markers on 1944 paper maps.
	}

	//------------------------------------------------------------------------------------------------
	override void RegisterMarker(SCR_MapMarkerSquadLeader marker, SCR_AIGroup group)
	{
		// Intentionally empty: no blue-force tracker markers on 1944 paper maps.
	}
}

//------------------------------------------------------------------------------------------------
//! Extinguishes the 70 baked-in Belleau Wood terrain Campfire_burning.et entities on Fort Douay's
//! ramparts & roof on both server and clients without touching C-47 crash fires or terrain files.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Extinguishes baked-in Belleau Wood terrain fires at Fort Douay")]
class HUSKA_BTD_FortFireCleanupComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_FortFireCleanupComponent : ScriptComponent
{
	protected static const vector FORT_DOUAY_CENTER = "8546 230 7701";
	protected static const float  FORT_DOUAY_RADIUS = 260.0;
	protected static const vector AIRFIELD_CENTER   = "10150 175 4640";
	protected static const float  AIRFIELD_RADIUS   = 950.0;

	protected ref array<IEntity> m_aFiresToDelete = {};
	protected ref array<IEntity> m_aAirfieldLightsToRemove = {};
	protected bool m_bExtinguishedAny;
	protected bool m_bAirfieldBlackedOut;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode())
			return;

		m_bExtinguishedAny = false;
		m_bAirfieldBlackedOut = false;
		GetGame().GetCallqueue().CallLater(ExtinguishFortDouayFires, 250, false);
		GetGame().GetCallqueue().CallLater(ExtinguishFortDouayFires, 2000, false);
		GetGame().GetCallqueue().CallLater(ExtinguishAirfieldLights, 250, false);
		GetGame().GetCallqueue().CallLater(ExtinguishAirfieldLights, 2000, false);
		GetGame().GetCallqueue().CallLater(PollFortDouayFires, 10000, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame())
		{
			ScriptCallQueue cq = GetGame().GetCallqueue();
			if (cq)
			{
				cq.Remove(ExtinguishFortDouayFires);
				cq.Remove(ExtinguishAirfieldLights);
				cq.Remove(PollFortDouayFires);
			}
		}
		if (Replication.IsServer())
			HUSKA_BTD_MissionController.Stop();
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void PollFortDouayFires()
	{
		if (m_bExtinguishedAny && m_bAirfieldBlackedOut)
		{
			GetGame().GetCallqueue().Remove(PollFortDouayFires);
			return;
		}
		if (!m_bExtinguishedAny)
			ExtinguishFortDouayFires();
		if (!m_bAirfieldBlackedOut)
			ExtinguishAirfieldLights();
	}

	//------------------------------------------------------------------------------------------------
	protected bool CollectFortFireCallback(IEntity ent)
	{
		ParticleEffectEntity ptc = ParticleEffectEntity.Cast(ent);
		if (!ptc)
			return true;

		EntityPrefabData pdata = ptc.GetPrefabData();
		if (pdata && pdata.GetPrefabName().Contains("Campfire_burning"))
			m_aFiresToDelete.Insert(ptc);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ExtinguishFortDouayFires()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		m_aFiresToDelete.Clear();
		world.QueryEntitiesBySphere(FORT_DOUAY_CENTER, FORT_DOUAY_RADIUS, CollectFortFireCallback, null, EQueryEntitiesFlags.ALL);

		int removed = 0;
		foreach (IEntity ent : m_aFiresToDelete)
		{
			if (!ent || ent.IsDeleted())
				continue;

			ParticleEffectEntity ptc = ParticleEffectEntity.Cast(ent);
			if (ptc)
				ptc.Stop();

			SCR_EntityHelper.DeleteEntityAndChildren(ent);
			removed++;
		}
		m_aFiresToDelete.Clear();

		if (removed > 0)
		{
			m_bExtinguishedAny = true;
			if (m_bAirfieldBlackedOut)
				GetGame().GetCallqueue().Remove(PollFortDouayFires);
			PrintFormat("HUSKA_BTD | Extinguished %1 baked-in Belleau Wood terrain fires at Fort Douay", removed);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool CollectAirfieldLightCallback(IEntity ent)
	{
		if (LightEntity.Cast(ent))
		{
			m_aAirfieldLightsToRemove.Insert(ent);
			return true;
		}

		EntityPrefabData pdata = ent.GetPrefabData();
		if (pdata)
		{
			string pname = pdata.GetPrefabName();
			if (pname.Contains("LightRunway_01") || pname.Contains("LampTower_01") || pname.Contains("LightTower_01_light"))
				m_aAirfieldLightsToRemove.Insert(ent);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ExtinguishAirfieldLights()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		m_aAirfieldLightsToRemove.Clear();
		world.QueryEntitiesBySphere(AIRFIELD_CENTER, AIRFIELD_RADIUS, CollectAirfieldLightCallback, null, EQueryEntitiesFlags.ALL);

		int removed = 0;
		foreach (IEntity ent : m_aAirfieldLightsToRemove)
		{
			if (!ent || ent.IsDeleted())
				continue;

			LightEntity light = LightEntity.Cast(ent);
			if (light)
				light.SetEnabled(false);

			SCR_EntityHelper.DeleteEntityAndChildren(ent);
			removed++;
		}
		m_aAirfieldLightsToRemove.Clear();

		if (removed > 0)
		{
			m_bAirfieldBlackedOut = true;
			if (m_bExtinguishedAny)
				GetGame().GetCallqueue().Remove(PollFortDouayFires);
			PrintFormat("HUSKA_BTD | Turned off %1 baked-in Belleau Wood airfield lights", removed);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! Pure visual client-side WW2 German AA flak tracer streak (zero damage, zero suppression, zero network cost).
//! Uses Tracer_red.xob / Tracer_yellow.xob (+Z forward, trailing tail along -Z) climbing in a subtle ballistic arc.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Visual WW2 AA flak tracer streak")]
class HUSKA_BTD_AATracerComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_AATracerComponent : ScriptComponent
{
	protected vector m_vPos;
	protected vector m_vVel;
	protected float m_fElapsed;
	protected float m_fLifetime;
	protected bool m_bActive;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;
		SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	void Launch(vector startPos, vector velocity, float lifetimeSec)
	{
		m_vPos = startPos;
		m_vVel = velocity;
		m_fElapsed = 0.0;
		m_fLifetime = lifetimeSec;
		m_bActive = true;
		ApplyTransform(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_bActive || !owner || !GetGame().InPlayMode())
			return;

		m_fElapsed += timeSlice;
		if (m_fElapsed >= m_fLifetime)
		{
			m_bActive = false;
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
			return;
		}

		// Mild ballistic gravity curve so tracer streams arch authentically across the night sky.
		m_vVel[1] = m_vVel[1] - 9.81 * timeSlice;
		m_vPos = m_vPos + m_vVel * timeSlice;
		ApplyTransform(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyTransform(IEntity owner)
	{
		if (!owner)
			return;

		vector fwd = m_vVel.Normalized();
		vector upRef = "0 1 0";
		if (Math.AbsFloat(vector.Dot(fwd, upRef)) > 0.98)
			upRef = "1 0 0";
		vector right = (upRef * fwd).Normalized();
		vector up = (fwd * right).Normalized();

		vector tm[4];
		tm[0] = right * 4.0;
		tm[1] = up * 4.0;
		tm[2] = fwd * 4.0;
		tm[3] = m_vPos;
		owner.SetWorldTransform(tm);
	}
}

//------------------------------------------------------------------------------------------------
//! Sweeping German anti-aircraft sky searchlight component.
//! Combines a dynamic spotlight with a smooth conical additive ParticleEffectEntity light beam
//! (local +Y aligned to aim, LocalTransform=1) visible across the entire 04:30 pre-dawn sky with zero banding.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Visible long-range WW2 AA sky searchlight")]
class HUSKA_BTD_SkySearchlightComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_SkySearchlightComponent : ScriptComponent
{
	protected static const ResourceName PREFAB_BEAM_PTC     = "{6E824B7D19443002}worlds/Huska/BeforeTheDawn/Prefabs/BTD_SearchlightBeam.et";
	protected static const ResourceName PREFAB_TRACER_RED   = "{6E824B7D1944300B}worlds/Huska/BeforeTheDawn/Prefabs/BTD_AATracer_Red.et";
	protected static const ResourceName PREFAB_TRACER_YEL   = "{6E824B7D1944300C}worlds/Huska/BeforeTheDawn/Prefabs/BTD_AATracer_Yellow.et";
	protected static const ResourceName SOUND_AA_GUN        = "{6E824B7D19444004}worlds/Huska/BeforeTheDawn/Sounds/BTD_AAGunShot.acp";
	protected static const string SOUND_EVENT_AA_SHOT       = "SOUND_BTD_AA_SHOT";

	[Attribute("0", UIWidgets.Slider, "Center yaw bearing in degrees", "-180 180 1")]
	protected float m_fSweepCenterYaw;

	[Attribute("135", UIWidgets.Slider, "Half-arc yaw sweep in degrees", "15 180 1")]
	protected float m_fSweepArcYaw;

	[Attribute("0.22", UIWidgets.Slider, "Yaw oscillation speed (rad/s)", "0.05 1.5 0.01")]
	protected float m_fSweepSpeedYaw;

	[Attribute("44", UIWidgets.Slider, "Minimum elevation angle above horizon (deg)", "25 80 1")]
	protected float m_fMinPitchDeg;

	[Attribute("82", UIWidgets.Slider, "Maximum elevation angle above horizon (deg)", "35 88 1")]
	protected float m_fMaxPitchDeg;

	[Attribute("0.14", UIWidgets.Slider, "Elevation oscillation speed (rad/s)", "0.05 1.0 0.01")]
	protected float m_fSweepSpeedPitch;

	[Attribute("0", UIWidgets.Slider, "Phase offset in radians", "0 6.28 0.1")]
	protected float m_fPhaseOffset;

	[Attribute("960", UIWidgets.Slider, "Visible searchlight beam length (meters)", "200 2500 50")]
	protected float m_fBeamLength;

	protected LightEntity m_Light;
	protected ParticleEffectEntity m_BeamEffect;
	protected vector m_vOrigin;
	protected float m_fGameElapsed;
	protected float m_fLocalShutoffJitter;
	protected bool m_bShutoffDone;

	// Local visual AA flak tracer bursts (Flakvierling 20mm/37mm cadence climbing into the night sky).
	protected float m_fNextTracerBurstTime;
	protected float m_fNextTracerShotTime;
	protected int m_iBurstRoundsLeft;
	protected float m_fBurstYawDeg;
	protected float m_fBurstElevDeg;
	protected float m_fBurstYawDrift;
	protected bool m_bBurstYellow;
	protected vector m_vBatteryOffset;
	protected ref Resource m_ResTracerRed;
	protected ref Resource m_ResTracerYel;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;

		SetEventMask(owner, EntityEvent.INIT | EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_Light = LightEntity.Cast(owner);
		m_vOrigin = owner.GetOrigin();
		m_fGameElapsed = 0.0;
		m_fLocalShutoffJitter = Math.RandomFloat(-8.0, 8.0);
		m_bShutoffDone = false;
		m_fNextTracerBurstTime = Math.RandomFloat(0.6, 3.2);
		m_fNextTracerShotTime = 0.0;
		m_iBurstRoundsLeft = 0;
		m_ResTracerRed = Resource.Load(PREFAB_TRACER_RED);
		m_ResTracerYel = Resource.Load(PREFAB_TRACER_YEL);
		if (!System.IsConsoleApp())
			AudioSystem.PlayEventInitialize(SOUND_AA_GUN);
		// Offset the paired AA gun pit ~14m beside the searchlight so tracer streams rise near (not inside) the beam lens.
		float offAng = m_fPhaseOffset * 1.9;
		m_vBatteryOffset = Vector(Math.Cos(offAng) * 14.0, 2.0, Math.Sin(offAng) * 14.0);

		// JIP guard: if a client joins after searchlights shut off or well after GAME started (>7 min elapsed GAME time),
		// shut off searchlights immediately instead of replaying AA tracers and beams locally.
		ChimeraWorld chInitWorld = ChimeraWorld.CastFrom(owner.GetWorld());
		GC_LobbyManager mgr = GC_LobbyManager.GetManager();
		float gameStart = HUSKA_BTD_IntroSequenceComponent.GetGameStartServerTime();
		float shutoffTime = HUSKA_BTD_IntroSequenceComponent.GetSpotlightShutoffServerTime();
		float nowSec = -1.0;
		if (chInitWorld)
			nowSec = chInitWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		bool pastShutoff = (shutoffTime > 0.0 && nowSec > 0.0 && nowSec >= shutoffTime);
		bool pastMaxElapsed = (gameStart > 0.0 && nowSec > 0.0 && (nowSec - gameStart) > 420.0);
		if (chInitWorld && mgr && mgr.GetLobbyPhase() == SCR_EGameModeState.GAME && (pastShutoff || pastMaxElapsed))
		{
			m_bShutoffDone = true;
			if (m_Light)
				m_Light.SetEnabled(false);
			return;
		}

		SpawnLocalBeams(owner);
		ApplySkyAim(owner, 0.0);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_BeamEffect && !m_BeamEffect.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_BeamEffect);
		m_BeamEffect = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnLocalBeams(IEntity owner)
	{
		if (System.IsConsoleApp() || !owner)
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = m_vOrigin;

		if (!m_BeamEffect)
		{
			Resource resBeam = Resource.Load(PREFAB_BEAM_PTC);
			if (resBeam && resBeam.IsValid())
			{
				IEntity ent = GetGame().SpawnEntityPrefabLocal(resBeam, world, sp);
				m_BeamEffect = ParticleEffectEntity.Cast(ent);
				if (m_BeamEffect)
					m_BeamEffect.Play();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (m_bShutoffDone || !GetGame().InPlayMode())
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		// Synchronize AA tracer stop & 2-4 minute spotlight shutoff with the last C-47 clearing overhead.
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager && manager.GetLobbyPhase() == SCR_EGameModeState.GAME)
		{
			m_fGameElapsed += timeSlice;

			// Fire sweeping German AA flak tracer bursts throughout the drop & trailing C-47 wave; stop once last plane clears.
			if (m_fGameElapsed >= 6.8 && m_fGameElapsed <= 240.0 && HUSKA_BTD_IntroSequenceComponent.AreAATracersActive())
				TickLocalAATracerBursts(world);

			float nowSec = -1.0;
			ChimeraWorld chWorld = ChimeraWorld.CastFrom(world);
			if (chWorld)
				nowSec = chWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;

			float shutoffTime = HUSKA_BTD_IntroSequenceComponent.GetSpotlightShutoffServerTime();
			float lastCleared = HUSKA_BTD_IntroSequenceComponent.GetLastPlaneClearedServerTime();
			float targetShutoff = shutoffTime;
			if (shutoffTime > 0.0 && lastCleared > 0.0)
				targetShutoff = Math.Clamp(shutoffTime + m_fLocalShutoffJitter, lastCleared + 120.0, lastCleared + 240.0);

			if ((shutoffTime > 0.0 && nowSec > 0.0 && nowSec >= targetShutoff) || m_fGameElapsed >= 480.0)
			{
				m_bShutoffDone = true;
				if (m_BeamEffect && !m_BeamEffect.IsDeleted())
					SCR_EntityHelper.DeleteEntityAndChildren(m_BeamEffect);
				m_BeamEffect = null;
				if (m_Light)
					m_Light.SetEnabled(false);
				SCR_EntityHelper.DeleteEntityAndChildren(owner);
				return;
			}
		}

		float t = world.GetWorldTime() * 0.001;
		ApplySkyAim(owner, t);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplySkyAim(IEntity owner, float t)
	{
		// Organic Lissajous sky-hunting search pattern.
		float yawDeg = m_fSweepCenterYaw + Math.Sin(t * m_fSweepSpeedYaw + m_fPhaseOffset) * m_fSweepArcYaw
			+ Math.Sin(t * (m_fSweepSpeedYaw * 0.43) + m_fPhaseOffset * 1.7) * 24.0;

		float midElev = (m_fMinPitchDeg + m_fMaxPitchDeg) * 0.5;
		float ampElev = (m_fMaxPitchDeg - m_fMinPitchDeg) * 0.5;
		float elevDeg = midElev + Math.Sin(t * m_fSweepSpeedPitch + m_fPhaseOffset * 1.37) * ampElev;
		elevDeg = Math.Clamp(elevDeg, m_fMinPitchDeg, m_fMaxPitchDeg);

		float yawRad = yawDeg * Math.DEG2RAD;
		float elevRad = elevDeg * Math.DEG2RAD;

		float cosE = Math.Cos(elevRad);
		float sinE = Math.Sin(elevRad);
		float sinY = Math.Sin(yawRad);
		float cosY = Math.Cos(yawRad);

		vector fwd = Vector(cosE * sinY, sinE, cosE * cosY);
		vector right = Vector(cosY, 0.0, -sinY);
		vector up = Vector(-sinE * sinY, cosE, -sinE * cosY);

		vector tm[4];
		tm[0] = right;
		tm[1] = up;
		tm[2] = fwd;
		tm[3] = m_vOrigin;
		owner.SetWorldTransform(tm);

		if (m_Light)
			m_Light.SetLightDirection(fwd);

		// Enfusion PTC ConeAngle emits along local +Y -> pure right-handed rotation (right, fwd, -up) with scale 1.0!
		if (m_BeamEffect && !m_BeamEffect.IsDeleted())
		{
			vector beamMat[4];
			beamMat[0] = right;
			beamMat[1] = fwd;
			beamMat[2] = -up;
			beamMat[3] = m_vOrigin;
			m_BeamEffect.SetWorldTransform(beamMat);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Fires rapid 5-8 round Flakvierling 20mm/37mm visual tracer streams upward into the pre-dawn sky.
	protected void TickLocalAATracerBursts(BaseWorld world)
	{
		if (System.IsConsoleApp() || !world)
			return;

		if (m_iBurstRoundsLeft <= 0)
		{
			if (m_fGameElapsed < m_fNextTracerBurstTime)
				return;

			m_iBurstRoundsLeft = Math.RandomInt(5, 9);
			m_fBurstYawDeg = Math.RandomFloat(0.0, 360.0);
			m_fBurstElevDeg = Math.RandomFloat(40.0, 78.0);
			m_fBurstYawDrift = Math.RandomFloat(-3.2, 3.2);
			m_bBurstYellow = (Math.RandomFloat01() < 0.35);
			m_fNextTracerShotTime = m_fGameElapsed;
		}

		if (m_fGameElapsed < m_fNextTracerShotTime)
			return;

		m_iBurstRoundsLeft--;
		m_fNextTracerShotTime = m_fGameElapsed + Math.RandomFloat(0.095, 0.14);
		if (m_iBurstRoundsLeft <= 0)
			m_fNextTracerBurstTime = m_fGameElapsed + Math.RandomFloat(1.8, 4.4);

		// Walk gun aim slightly across the sky during the burst with natural AA dispersion.
		m_fBurstYawDeg += m_fBurstYawDrift;
		float yawRad = (m_fBurstYawDeg + Math.RandomFloat(-1.4, 1.4)) * Math.DEG2RAD;
		float elevRad = Math.Clamp(m_fBurstElevDeg + Math.RandomFloat(-1.4, 1.4), 36.0, 84.0) * Math.DEG2RAD;

		float cosE = Math.Cos(elevRad);
		vector dir = Vector(cosE * Math.Sin(yawRad), Math.Sin(elevRad), cosE * Math.Cos(yawRad));
		float speed = Math.RandomFloat(270.0, 345.0);
		float life = Math.RandomFloat(2.8, 4.0);

		Resource res = m_ResTracerRed;
		if (m_bBurstYellow)
			res = m_ResTracerYel;
		if (!res || !res.IsValid())
			return;

		vector startPos = m_vOrigin + m_vBatteryOffset;
		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = startPos;

		IEntity ent = GetGame().SpawnEntityPrefabLocal(res, world, sp);
		if (!ent)
			return;

		if (!System.IsConsoleApp())
			AudioSystem.PlayEvent(SOUND_AA_GUN, SOUND_EVENT_AA_SHOT, sp.Transform);

		HUSKA_BTD_AATracerComponent tr = HUSKA_BTD_AATracerComponent.Cast(ent.FindComponent(HUSKA_BTD_AATracerComponent));
		if (tr)
			tr.Launch(startPos, dir * speed, life);
	}
}

//------------------------------------------------------------------------------------------------
//! Smooth departing WW2 Douglas C-47 Skytrain transport plane component.
//! Uses Finest Hour - US Aircraft C-47 Skytrain (C47.xob: nose = +Z, tail = -Z, dorsal fin = +Y, wings = +/-X, 1:1 scale).
//! Supports mid-air AA flak hits, burning fire trail, spiraling dive, and fiery terrain impact!
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Departing WW2 C-47 Skytrain with flak crash sequence")]
class HUSKA_BTD_TransportFlyoverComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_TransportFlyoverComponent : ScriptComponent
{
	protected static const ResourceName PREFAB_CRASH_FIRE       = "{6E824B7D19443004}worlds/Huska/BeforeTheDawn/Prefabs/BTD_CrashFire.et";
	protected static const ResourceName PREFAB_CRASH_FIRE_LOCAL = "{6E824B7D1944300D}worlds/Huska/BeforeTheDawn/Prefabs/BTD_CrashFire_Local.et";
	protected static const ResourceName PREFAB_C47_WRECK        = "{6E824B7D19443008}worlds/Huska/BeforeTheDawn/Prefabs/BTD_C47Wreck.et";
	protected static const ResourceName PREFAB_FLAK_LARGE       = "{6E824B7D19443009}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Large.et";
	protected static const ResourceName PREFAB_FLAK_SMALL       = "{6E824B7D1944300A}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Small.et";

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected bool m_bFlightActive;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected vector m_vStartPos;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected vector m_vVelocity;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fYawDeg;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fBankBiasDeg;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fDuration;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected bool m_bCrashing;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected vector m_vCrashStartPos;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fCrashRollDir;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fLaunchWorldTime;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fCrashWorldTime;

	protected float m_fElapsed = 0.0;
	protected float m_fCrashElapsed = 0.0;
	protected float m_fScheduledHitTime = -1.0;
	protected float m_fNextTrailBlast = 1.8;
	protected IEntity m_AttachedFire;

	// Client-side propeller spin, landing gear retraction & twin radial engine audio signals (pure vanilla APIs).
	protected bool m_bAudioBonesInit;
	protected TNodeId m_iPropLBone = -1;
	protected TNodeId m_iPropRBone = -1;
	protected vector m_vPropLAxis;
	protected vector m_vPropRAxis;
	protected float m_fPropLAngle;
	protected float m_fPropRAngle;
	protected float m_fPropSpeedL = 1.0;
	protected float m_fPropSpeedR = 1.0;
	protected SignalsManagerComponent m_Signals;
	protected int m_iSigEng1On = -1;
	protected int m_iSigEng1Rpm = -1;
	protected int m_iSigEng2On = -1;
	protected int m_iSigEng2Rpm = -1;
	protected int m_iSigDoppler = -1;
	protected float m_fLastCamDist = -1.0;
	protected float m_fDoppler = 1.0;

	//------------------------------------------------------------------------------------------------
	//! Rotates a direction vector around a unit axis using Rodrigues' formula.
	static vector TurnVec(vector v, vector axis, float degrees)
	{
		float angle = degrees * Math.DEG2RAD;
		float c = Math.Cos(angle);
		float along = vector.Dot(axis, v) * (1.0 - c);
		vector side = axis * v;
		return v * c + side * Math.Sin(angle) + axis * along;
	}

	//------------------------------------------------------------------------------------------------
	//! Projects a model-space axis into the given bone's local rest space.
	static vector ComputeBoneAxis(notnull Animation anim, TNodeId bone, vector modelAxis)
	{
		vector rest[4];
		anim.GetBoneMatrix(bone, rest);
		vector boneAxis = Vector(
			vector.Dot(modelAxis, rest[0]),
			vector.Dot(modelAxis, rest[1]),
			vector.Dot(modelAxis, rest[2])
		);
		boneAxis.Normalize();
		return boneAxis;
	}

	//------------------------------------------------------------------------------------------------
	//! Applies a local-axis rotation offset (degrees) to a skeleton bone.
	static void SetBoneAngle(IEntity owner, notnull Animation anim, TNodeId bone, vector boneAxis, float degrees)
	{
		vector mat[4];
		mat[0] = TurnVec(vector.Right, boneAxis, degrees);
		mat[1] = TurnVec(vector.Up, boneAxis, degrees);
		mat[2] = TurnVec(vector.Forward, boneAxis, degrees);
		mat[3] = vector.Zero;
		anim.SetBoneMatrix(owner, bone, mat);
	}

	//------------------------------------------------------------------------------------------------
	//! Retracts all 10 Finest Hour C-47 main landing gear bones (pure vanilla Animation, client-side only).
	static void RetractC47LandingGear(IEntity owner)
	{
		if (System.IsConsoleApp() || !owner)
			return;

		Animation anim = owner.GetAnimation();
		if (!anim)
			return;

		array<string> gearBones = {
			"v_gear_truss_l01", "v_gear_truss_r01",
			"v_gear_strut_l01", "v_gear_strut_r01",
			"v_gear_brace_l01", "v_gear_brace_r01",
			"v_gear_cyl_body_l01", "v_gear_cyl_body_r01",
			"v_gear_cyl_rod_l01", "v_gear_cyl_rod_r01"
		};
		array<float> gearAngles = {
			-81.0, -81.0,
			125.5, 125.5,
			-53.1, -53.1,
			7.9, 7.9,
			88.9, 88.9
		};
		vector hingeAxis = Vector(1.0, 0.0, 0.0);

		for (int i = 0; i < gearBones.Count(); i++)
		{
			TNodeId bone = anim.GetBoneIndex(gearBones[i]);
			if (bone == -1)
				continue;

			vector boneAxis = ComputeBoneAxis(anim, bone, hingeAxis);
			SetBoneAngle(owner, anim, bone, boneAxis, gearAngles[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void InitAudioAndBones(IEntity owner)
	{
		if (System.IsConsoleApp() || !owner || m_bAudioBonesInit)
			return;

		m_bAudioBonesInit = true;
		RetractC47LandingGear(owner);

		Animation anim = owner.GetAnimation();
		if (anim)
		{
			vector shaftAxis = Vector(0.0, 0.0, 1.0);
			m_iPropLBone = anim.GetBoneIndex("v_propeller_l");
			if (m_iPropLBone != -1)
				m_vPropLAxis = ComputeBoneAxis(anim, m_iPropLBone, shaftAxis);

			m_iPropRBone = anim.GetBoneIndex("v_propeller_r");
			if (m_iPropRBone != -1)
				m_vPropRAxis = ComputeBoneAxis(anim, m_iPropRBone, shaftAxis);
		}

		m_Signals = SignalsManagerComponent.Cast(owner.FindComponent(SignalsManagerComponent));
		if (m_Signals)
		{
			m_iSigEng1On = m_Signals.AddOrFindSignal("FH_Engine1On", 1.0);
			m_iSigEng1Rpm = m_Signals.AddOrFindSignal("FH_Engine1RPM", 2600.0);
			m_iSigEng2On = m_Signals.AddOrFindSignal("FH_Engine2On", 1.0);
			m_iSigEng2Rpm = m_Signals.AddOrFindSignal("FH_Engine2RPM", 2560.0);
			m_iSigDoppler = m_Signals.AddOrFindSignal("FH_Doppler", 1.0);

			if (m_iSigEng1On >= 0) m_Signals.SetSignalValue(m_iSigEng1On, 1.0);
			if (m_iSigEng1Rpm >= 0) m_Signals.SetSignalValue(m_iSigEng1Rpm, 2600.0);
			if (m_iSigEng2On >= 0) m_Signals.SetSignalValue(m_iSigEng2On, 1.0);
			if (m_iSigEng2Rpm >= 0) m_Signals.SetSignalValue(m_iSigEng2Rpm, 2560.0);
			if (m_iSigDoppler >= 0) m_Signals.SetSignalValue(m_iSigDoppler, 1.0);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateEnginesAndProps(IEntity owner, float timeSlice)
	{
		if (System.IsConsoleApp() || !owner || timeSlice <= 0.0)
			return;

		if (!m_bAudioBonesInit)
			InitAudioAndBones(owner);

		float targetL = 1.0;
		float targetR = 1.0;
		if (m_bCrashing)
		{
			targetL = 0.0;
			targetR = 0.35;
		}
		m_fPropSpeedL = Math.Clamp(m_fPropSpeedL + (targetL - m_fPropSpeedL) * Math.Min(timeSlice * 1.5, 1.0), 0.0, 1.0);
		m_fPropSpeedR = Math.Clamp(m_fPropSpeedR + (targetR - m_fPropSpeedR) * Math.Min(timeSlice * 0.8, 1.0), 0.0, 1.0);

		Animation anim = owner.GetAnimation();
		if (anim)
		{
			float baseStep = Math.Min(540.0 * 6.0 * timeSlice, 50.0);
			if (m_iPropLBone != -1)
			{
				m_fPropLAngle -= baseStep * m_fPropSpeedL;
				if (m_fPropLAngle < 0.0)
					m_fPropLAngle += 360.0;
				SetBoneAngle(owner, anim, m_iPropLBone, m_vPropLAxis, m_fPropLAngle);
			}
			if (m_iPropRBone != -1)
			{
				m_fPropRAngle -= baseStep * m_fPropSpeedR;
				if (m_fPropRAngle < 0.0)
					m_fPropRAngle += 360.0;
				SetBoneAngle(owner, anim, m_iPropRBone, m_vPropRAxis, m_fPropRAngle);
			}
		}

		if (m_Signals)
		{
			if (m_bCrashing)
			{
				if (m_iSigEng1On >= 0) m_Signals.SetSignalValue(m_iSigEng1On, 0.0);
				if (m_iSigEng1Rpm >= 0) m_Signals.SetSignalValue(m_iSigEng1Rpm, 0.0);
				if (m_iSigEng2On >= 0) m_Signals.SetSignalValue(m_iSigEng2On, 1.0);
				if (m_iSigEng2Rpm >= 0) m_Signals.SetSignalValue(m_iSigEng2Rpm, 1450.0);
			}
			else
			{
				if (m_iSigEng1On >= 0) m_Signals.SetSignalValue(m_iSigEng1On, 1.0);
				if (m_iSigEng1Rpm >= 0) m_Signals.SetSignalValue(m_iSigEng1Rpm, 2600.0);
				if (m_iSigEng2On >= 0) m_Signals.SetSignalValue(m_iSigEng2On, 1.0);
				if (m_iSigEng2Rpm >= 0) m_Signals.SetSignalValue(m_iSigEng2Rpm, 2560.0);
			}

			BaseWorld world = owner.GetWorld();
			if (world)
			{
				vector cam[4];
				world.GetCurrentCamera(cam);
				float dist = vector.Distance(cam[3], owner.GetOrigin());
				if (m_fLastCamDist >= 0.0)
				{
					float closing = (m_fLastCamDist - dist) / timeSlice;
					if (Math.AbsFloat(closing) < 250.0)
					{
						float targetDop = Math.Clamp(343.0 / (343.0 - closing), 0.78, 1.32);
						m_fDoppler += (targetDop - m_fDoppler) * Math.Min(timeSlice * 4.0, 1.0);
						if (m_iSigDoppler >= 0) m_Signals.SetSignalValue(m_iSigDoppler, m_fDoppler);
					}
				}
				m_fLastCamDist = dist;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT | EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		// Do NOT reset m_fScheduledHitTime / m_fElapsed here — Launch() is called immediately after
		// SpawnEntityPrefab() and BEFORE the deferred EOnInit() tick fires!
		if (!m_bFlightActive)
		{
			m_fElapsed = 0.0;
			m_fCrashElapsed = 0.0;
			m_fScheduledHitTime = -1.0;
			m_fNextTrailBlast = 1.8;
		}
		if (!System.IsConsoleApp())
			InitAudioAndBones(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_Signals)
		{
			if (m_iSigEng1On >= 0)
				m_Signals.SetSignalValue(m_iSigEng1On, 0.0);
			if (m_iSigEng2On >= 0)
				m_Signals.SetSignalValue(m_iSigEng2On, 0.0);
		}
		if (m_AttachedFire && !m_AttachedFire.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_AttachedFire);
		m_AttachedFire = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Called on the server right after spawning the C-47 Skytrain prefab.
	//! hitTimeSec > 0 schedules a direct AA flak strike that sends this C-47 spiraling down in flames!
	void Launch(vector startPos, vector velocity, float yawDeg, float bankBiasDeg, float duration, float scale = 1.0, float hitTimeSec = -1.0)
	{
		m_vStartPos = startPos;
		m_vVelocity = velocity;
		m_fYawDeg = yawDeg;
		m_fBankBiasDeg = bankBiasDeg;
		m_fDuration = duration;
		m_bCrashing = false;
		m_fCrashRollDir = 1.0;
		if (Math.RandomFloat01() < 0.5)
			m_fCrashRollDir = -1.0;
		m_fScheduledHitTime = hitTimeSec;
		m_fElapsed = 0.0;
		m_fCrashElapsed = 0.0;
		ChimeraWorld chWorld = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (chWorld)
			m_fLaunchWorldTime = chWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		else
			m_fLaunchWorldTime = 0.0;
		m_fCrashWorldTime = 0.0;
		m_bFlightActive = true;

		Replication.BumpMe();
		ApplyFlightTransform(GetOwner(), 0.0);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFlightStateChanged()
	{
		IEntity owner = GetOwner();
		if (!owner || !m_bFlightActive)
			return;

		ChimeraWorld chWorld = ChimeraWorld.CastFrom(owner.GetWorld());
		if (chWorld)
		{
			float nowSec = chWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
			if (m_fLaunchWorldTime > 0.0)
				m_fElapsed = Math.Max(0.0, nowSec - m_fLaunchWorldTime);
			if (m_bCrashing && m_fCrashWorldTime > 0.0)
				m_fCrashElapsed = Math.Max(0.0, nowSec - m_fCrashWorldTime);
		}

		if (m_bCrashing && m_vCrashStartPos != vector.Zero)
		{
			if (!m_AttachedFire && !System.IsConsoleApp())
				SpawnLocalWingFire(owner);
			ApplyCrashTransform(owner, m_fCrashElapsed);
		}
		else
		{
			ApplyFlightTransform(owner, m_fElapsed);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnLocalWingFire(IEntity owner)
	{
		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		Resource res = Resource.Load(PREFAB_CRASH_FIRE_LOCAL);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = owner.GetOrigin();
		m_AttachedFire = GetGame().SpawnEntityPrefabLocal(res, world, sp);
	}

	//------------------------------------------------------------------------------------------------
	protected void TriggerFlakHitAndCrash(IEntity owner)
	{
		if (!Replication.IsServer() || m_bCrashing || !owner)
			return;

		BaseWorld world = owner.GetWorld();
		vector hitPos = owner.GetOrigin();

		m_bCrashing = true;
		m_vCrashStartPos = hitPos;
		m_fCrashElapsed = 0.0;
		ChimeraWorld chWorld = ChimeraWorld.CastFrom(world);
		if (chWorld)
			m_fCrashWorldTime = chWorld.GetServerTimestamp().DiffMilliseconds(null) * 0.001;
		m_fNextTrailBlast = 2.4;
		Replication.BumpMe();

		if (world)
		{
			// Direct double flak strike tearing into the C-47's engine & wing!
			HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, hitPos, PREFAB_FLAK_LARGE);
			HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, hitPos + Vector(6, 2, -5), PREFAB_FLAK_SMALL);
		}

		if (!System.IsConsoleApp() && !m_AttachedFire)
			SpawnLocalWingFire(owner);

		PrintFormat("HUSKA_BTD | C-47 Skytrain struck by AA flak at %1 — going down in flames!", hitPos);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_bFlightActive || !owner || !GetGame().InPlayMode())
			return;

		m_fElapsed += timeSlice;

		if (!System.IsConsoleApp())
			UpdateEnginesAndProps(owner, timeSlice);

		if (Replication.IsServer() && !m_bCrashing && m_fScheduledHitTime > 0.0 && m_fElapsed >= m_fScheduledHitTime)
			TriggerFlakHitAndCrash(owner);

		if (m_bCrashing)
		{
			m_fCrashElapsed += timeSlice;
			vector crashPos = ApplyCrashTransform(owner, m_fCrashElapsed);

			// Keep burning engine fire glued to the plunging wing!
			if (m_AttachedFire && !m_AttachedFire.IsDeleted())
			{
				vector fMat[4];
				Math3D.MatrixIdentity4(fMat);
				fMat[3] = crashPos;
				m_AttachedFire.SetWorldTransform(fMat);
			}

			if (Replication.IsServer())
			{
				BaseWorld world = owner.GetWorld();
				if (world)
				{
					// Periodic mid-air fuel/engine blasts as it goes down so players clearly track the burning plunge.
					if (m_fCrashElapsed >= m_fNextTrailBlast)
					{
						m_fNextTrailBlast = m_fCrashElapsed + Math.RandomFloat(1.5, 2.5);
						HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, crashPos, PREFAB_FLAK_SMALL);
					}

					float groundY = world.GetSurfaceY(crashPos[0], crashPos[2]);
					if (crashPos[1] <= groundY + 3.5 || m_fCrashElapsed >= 28.0)
					{
						vector impactPos = Vector(crashPos[0], groundY + 0.5, crashPos[2]);
						HandleGroundCrashImpact(world, impactPos);
						m_bFlightActive = false;
						SCR_EntityHelper.DeleteEntityAndChildren(owner);
						return;
					}
				}
			}
			return;
		}

		ApplyFlightTransform(owner, m_fElapsed);

		if (Replication.IsServer() && m_fElapsed >= m_fDuration)
		{
			m_bFlightActive = false;
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HandleGroundCrashImpact(BaseWorld world, vector impactPos)
	{
		// Huge audible fiery ground impact explosion!
		HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, impactPos + "0 2 0", PREFAB_FLAK_LARGE);
		HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, impactPos + "5 3 -4", PREFAB_FLAK_LARGE);

		// Spawn a persistent grounded C-47 Skytrain wreck at a randomized crash orientation & sink depth!
		Resource wreckRes = Resource.Load(PREFAB_C47_WRECK);
		if (wreckRes && wreckRes.IsValid())
		{
			float crashYawDeg = m_fYawDeg + m_fCrashRollDir * (m_fCrashElapsed * 6.5) + Math.RandomFloat(-55.0, 55.0);
			float yawRad = crashYawDeg * Math.DEG2RAD;
			float pitchRad = Math.RandomFloat(-26.0, 14.0) * Math.DEG2RAD;
			float rollRad = (m_fCrashRollDir * Math.RandomFloat(14.0, 48.0)) * Math.DEG2RAD;

			float cosP = Math.Cos(pitchRad);
			float sinP = Math.Sin(pitchRad);
			float sinY = Math.Sin(yawRad);
			float cosY = Math.Cos(yawRad);

			vector flightFwd = Vector(cosP * sinY, sinP, cosP * cosY);
			vector baseRight = Vector(cosY, 0.0, -sinY);
			vector baseUp = Vector(-sinP * sinY, cosP, -sinP * cosY);

			float cosR = Math.Cos(rollRad);
			float sinR = Math.Sin(rollRad);
			vector bankedRight = baseRight * cosR - baseUp * sinR;
			vector bankedUp = baseRight * sinR + baseUp * cosR;

			float groundY = world.GetSurfaceY(impactPos[0], impactPos[2]);
			float sinkY = Math.RandomFloat(0.85, 1.15);
			EntitySpawnParams wsp = new EntitySpawnParams();
			wsp.TransformMode = ETransformMode.WORLD;
			wsp.Transform[0] = bankedRight;
			wsp.Transform[1] = bankedUp;
			wsp.Transform[2] = flightFwd;
			wsp.Transform[3] = Vector(impactPos[0], groundY - sinkY, impactPos[2]);

			IEntity wreck = GetGame().SpawnEntityPrefab(wreckRes, world, wsp);
			if (wreck)
				wreck.SetScale(1.0);
		}

		// Spawn persistent burning engine fire right on the wreck!
		Resource fireRes = Resource.Load(PREFAB_CRASH_FIRE);
		if (fireRes && fireRes.IsValid())
		{
			EntitySpawnParams sp = new EntitySpawnParams();
			sp.TransformMode = ETransformMode.WORLD;
			Math3D.MatrixIdentity4(sp.Transform);
			sp.Transform[3] = impactPos;
			GetGame().SpawnEntityPrefab(fireRes, world, sp);
		}

		PrintFormat("HUSKA_BTD | Downed C-47 Skytrain crashed & left burning wreck at %1!", impactPos);
	}

	//------------------------------------------------------------------------------------------------
	protected vector ApplyCrashTransform(IEntity owner, float ct)
	{
		// Spiraling flaming dive: rolls sharply toward broken wing, noses down -20 -> -44 deg, accelerates downward!
		float yawDeg = m_fYawDeg + m_fCrashRollDir * (ct * 6.5);
		float pitchDeg = -Math.Clamp(16.0 + ct * 2.4, 16.0, 44.0);
		float rollDeg = m_fCrashRollDir * Math.Clamp(32.0 + ct * 7.5, 32.0, 78.0);

		float yawRad = yawDeg * Math.DEG2RAD;
		float pitchRad = pitchDeg * Math.DEG2RAD;
		float rollRad = rollDeg * Math.DEG2RAD;

		// Forward speed slows slightly as it plunges downward with gravity acceleration.
		float horizSpeed = m_vVelocity.Length() * 0.78;
		float horizDist = horizSpeed * ct;
		float avgYawRad = (m_fYawDeg + m_fCrashRollDir * (ct * 3.25)) * Math.DEG2RAD;
		float dropY = 18.0 * ct + 1.9 * ct * ct;

		vector pos = Vector(
			m_vCrashStartPos[0] + Math.Sin(avgYawRad) * horizDist,
			m_vCrashStartPos[1] - dropY,
			m_vCrashStartPos[2] + Math.Cos(avgYawRad) * horizDist
		);

		SetPlaneMatrix(owner, pos, yawRad, pitchRad, rollRad);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyFlightTransform(IEntity owner, float t)
	{
		if (!owner)
			return;

		float yawDeg = m_fYawDeg + m_fBankBiasDeg * 0.22 * Math.Clamp(t / 45.0, 0.0, 1.0);
		float pitchDeg = 1.4 + Math.Sin(t * 0.7 + m_fYawDeg) * 1.0;
		float rollDeg = m_fBankBiasDeg + Math.Sin(t * 1.2 + m_fBankBiasDeg) * 3.4;

		vector pos = m_vStartPos + m_vVelocity * t;
		pos[1] = pos[1] + t * 0.9;

		SetPlaneMatrix(owner, pos, yawDeg * Math.DEG2RAD, pitchDeg * Math.DEG2RAD, rollDeg * Math.DEG2RAD);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetPlaneMatrix(IEntity owner, vector pos, float yawRad, float pitchRad, float rollRad)
	{
		float cosP = Math.Cos(pitchRad);
		float sinP = Math.Sin(pitchRad);
		float sinY = Math.Sin(yawRad);
		float cosY = Math.Cos(yawRad);

		vector flightFwd = Vector(cosP * sinY, sinP, cosP * cosY);
		vector baseRight = Vector(cosY, 0.0, -sinY);
		vector baseUp = Vector(-sinP * sinY, cosP, -sinP * cosY);

		float cosR = Math.Cos(rollRad);
		float sinR = Math.Sin(rollRad);
		vector bankedRight = baseRight * cosR - baseUp * sinR;
		vector bankedUp = baseRight * sinR + baseUp * cosR;

		// Finest Hour - US Aircraft C-47 Skytrain (C47.xob): nose = +Z, tail = -Z, dorsal fin = +Y, wings = +/-X (28.8m span, 1:1 scale)
		vector tm[4];
		tm[0] = bankedRight;
		tm[1] = bankedUp;
		tm[2] = flightFwd;
		tm[3] = pos;
		owner.SetWorldTransform(tm);
	}
}

//------------------------------------------------------------------------------------------------
//! Hides landing gear/wheels/struts on belly-crashed C-47 wrecks (client-side only, pure vanilla Animation).
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Poses static C-47 wreck with collapsed/hidden landing gear")]
class HUSKA_BTD_C47WreckPoseComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_C47WreckPoseComponent : ScriptComponent
{
	protected static const float GEAR_REFRESH_INTERVAL = 0.25;
	protected static const float GEAR_REFRESH_DIST_SQ  = 422500.0; // 650m
	protected static const float HIDDEN_SCALE          = 0.0001;

	protected ref array<TNodeId> m_aGearBones = {};
	protected bool m_bBonesCached;
	protected float m_fRefreshAccum;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;
		SetEventMask(owner, EntityEvent.INIT | EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_bBonesCached = false;
		m_fRefreshAccum = 0.0;
		ApplyHiddenGearPose(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		m_fRefreshAccum += timeSlice;
		if (m_fRefreshAccum < GEAR_REFRESH_INTERVAL)
			return;
		m_fRefreshAccum = 0.0;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		vector cam[4];
		world.GetCurrentCamera(cam);
		if (vector.DistanceSq(cam[3], owner.GetOrigin()) > GEAR_REFRESH_DIST_SQ)
			return;

		ApplyHiddenGearPose(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void CacheGearBones(notnull Animation anim)
	{
		m_aGearBones.Clear();
		array<string> boneNames = {
			"v_gear_truss_l01", "v_gear_truss_r01",
			"v_gear_strut_l01", "v_gear_strut_r01",
			"v_suspension_l01", "v_suspension_r01",
			"v_suspension_piston_l01", "v_suspension_piston_r01",
			"v_wheel_l01", "v_wheel_r01",
			"v_gear_brace_l01", "v_gear_brace_r01",
			"v_gear_link_l01", "v_gear_link_r01",
			"v_gear_cyl_body_l01", "v_gear_cyl_body_r01",
			"v_gear_cyl_rod_l01", "v_gear_cyl_rod_r01",
			"v_gear_cyl_rodend_l01", "v_gear_cyl_rodend_r01",
			"v_suspension_tail", "v_suspension_tail_piston",
			"v_wheel_tail"
		};
		foreach (string name : boneNames)
		{
			TNodeId bone = anim.GetBoneIndex(name);
			if (bone != -1)
				m_aGearBones.Insert(bone);
		}
		m_bBonesCached = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyHiddenGearPose(IEntity owner)
	{
		if (System.IsConsoleApp() || !owner)
			return;

		Animation anim = owner.GetAnimation();
		if (!anim)
			return;

		if (!m_bBonesCached)
			CacheGearBones(anim);

		vector mat[4];
		Math3D.MatrixIdentity4(mat);
		mat[0] = mat[0] * HIDDEN_SCALE;
		mat[1] = mat[1] * HIDDEN_SCALE;
		mat[2] = mat[2] * HIDDEN_SCALE;
		mat[3] = vector.Zero;

		foreach (TNodeId bone : m_aGearBones)
			anim.SetBoneMatrix(owner, bone, mat);
	}
}

//------------------------------------------------------------------------------------------------
//! Client-side visible roaring flame and black smoke plume for C-47 crash fires in MP.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Client-side visible roaring flame and black smoke plume for C-47 crash fires in MP")]
class HUSKA_BTD_CrashFireEffectComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_CrashFireEffectComponent : ScriptComponent
{
	protected static const ResourceName PTC_FLAME = "{93CAB5E5559B5C32}Particles/Vehicle/Vehicle_fire_engine_big.ptc";
	protected static const ResourceName PTC_SMOKE = "{30B678ED32C177C2}Particles/Vehicle/Helicopter/Helicopter_Smoke_Damaged.ptc";

	protected ParticleEffectEntity m_Flame;
	protected ParticleEffectEntity m_Smoke;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		if (System.IsConsoleApp() || !owner || !GetGame() || !GetGame().InPlayMode())
			return;

		ParticleEffectEntity ownerPtc = ParticleEffectEntity.Cast(owner);
		if (ownerPtc)
			ownerPtc.Play();

		m_Flame = SpawnChildEffect(owner, PTC_FLAME, "0 0.2 0");
		m_Smoke = SpawnChildEffect(owner, PTC_SMOKE, "0 0.9 0");
	}

	//------------------------------------------------------------------------------------------------
	protected ParticleEffectEntity SpawnChildEffect(IEntity owner, ResourceName effectPath, vector localOffset)
	{
		ParticleEffectEntitySpawnParams sp = new ParticleEffectEntitySpawnParams();
		sp.FollowParent = owner;
		sp.TransformMode = ETransformMode.LOCAL;
		sp.UseFrameEvent = true;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = localOffset;
		ParticleEffectEntity fx = ParticleEffectEntity.SpawnParticleEffect(effectPath, sp);
		if (fx)
			fx.Play();
		return fx;
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_Flame && !m_Flame.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_Flame);
		m_Flame = null;

		if (m_Smoke && !m_Smoke.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_Smoke);
		m_Smoke = null;

		super.OnDelete(owner);
	}
}

//------------------------------------------------------------------------------------------------
//! Central server coordinator for Before the Dawn (101st Airborne — Fort Douay & Buire Village, securing the advance into Epaux-Bezu).
class HUSKA_BTD_MissionController
{
	// Four codenamed open-field Drop Zones (DZ ABLE, DZ BAKER, DZ CHARLIE, DZ DOG) surrounding Fort Douay & Buire.
	// Marked ovals sit in verified open fields; actual stick scatter lands both inside/near them AND blown further out!
	protected static const vector DZ_ABLE_CENTER    = "7220 0 9880";
	protected static const vector DZ_ABLE_RADII     = "560 0 360";
	protected static const float  DZ_ABLE_ROT_DEG   = -24.0;

	protected static const vector DZ_BAKER_CENTER   = "7490 0 6870";
	protected static const vector DZ_BAKER_RADII    = "540 0 340";
	protected static const float  DZ_BAKER_ROT_DEG  = 24.0;

	protected static const vector DZ_CHARLIE_CENTER  = "7500 0 8300";
	protected static const vector DZ_CHARLIE_RADII   = "560 0 350";
	protected static const float  DZ_CHARLIE_ROT_DEG = 32.0;

	protected static const vector DZ_DOG_CENTER     = "9580 0 7740";
	protected static const vector DZ_DOG_RADII      = "520 0 350";
	protected static const float  DZ_DOG_ROT_DEG    = -28.0;

	// Three tight German garrison exclusion boxes (Fort Douay, Buire Village, Epaux-Bezu) so widely scattered
	// jumpers can land across the entire surrounding countryside & dark woods without dropping onto garrisons.
	protected static const float FD_MIN_X    = 8180.0;
	protected static const float FD_MAX_X    = 8880.0;
	protected static const float FD_MIN_Z    = 7420.0;
	protected static const float FD_MAX_Z    = 8000.0;

	protected static const float BUIRE_MIN_X = 8200.0;
	protected static const float BUIRE_MAX_X = 8900.0;
	protected static const float BUIRE_MIN_Z = 8820.0;
	protected static const float BUIRE_MAX_Z = 9460.0;

	protected static const float EPAUX_MIN_X = 9420.0;
	protected static const float EPAUX_MAX_X = 10220.0;
	protected static const float EPAUX_MIN_Z = 8950.0;
	protected static const float EPAUX_MAX_Z = 9680.0;

	// High-altitude static-line drop (460-540m AGL -> ~95-115s under round canopy).
	protected static const float DROP_ALT_MIN = 460.0;
	protected static const float DROP_ALT_MAX = 540.0;
	protected static const float MIN_JUMPER_SEPARATION = 95.0;

	protected static const ResourceName PREFAB_CHUTE = "{F0A675A839C1ACAD}Prefabs/Items/Equipment/Backpacks/GMS_StaticLine_Parachute.et";
	protected static const ResourceName PREFAB_RTO_RADIO = "{D4FB527D24801975}Prefabs/Items/Equipment/Radios/Radio_SCR300/Radio_SCR300.et";
	protected static const ResourceName PREFAB_FLAK_SMALL = "{6E824B7D1944300A}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Small.et";
	protected static const ResourceName PREFAB_FLAK_LARGE = "{6E824B7D19443009}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Large.et";
	protected static const ResourceName PREFAB_ILLUM_WHITE = "{47665331979536BC}Prefabs/Weapons/Ammo/Ammo_Flare_40mm_StarParachute_White.et";
	protected static const ResourceName PREFAB_TRANSPORT_PLANE = "{6E824B7D19442001}worlds/Huska/BeforeTheDawn/Prefabs/BTD_TransportPlane.et";
	protected static const ResourceName PREFAB_C47_WRECK       = "{6E824B7D19443008}worlds/Huska/BeforeTheDawn/Prefabs/BTD_C47Wreck.et";
	protected static const ResourceName PREFAB_CRASH_FIRE      = "{6E824B7D19443004}worlds/Huska/BeforeTheDawn/Prefabs/BTD_CrashFire.et";
	protected static const ResourceName PREFAB_CRATE_AMMO      = "{2C303FA30DF3D73F}Prefabs/Props/Military/AmmoBoxes/US/EquipmentBoxWooden_Ammunition_01_US.et";
	protected static const ResourceName PREFAB_CRATE_EQUIP     = "{59E846445A56B65C}Prefabs/Props/Military/AmmoBoxes/US/EquipmentBoxWooden_Equipment_01_US.et";
	protected static bool s_bSpotBlocked;

	protected static GC_LobbyManager s_Manager;
	protected static ref set<IEntity> s_DroppedEntities = new set<IEntity>();
	protected static ref array<IEntity> s_PendingLandings = {};
	protected static ref set<IEntity> s_HasBeenAirborne = new set<IEntity>();
	protected static ref set<IEntity> s_LandingProtected = new set<IEntity>();
	protected static ref array<IEntity> s_ActivePlanes = {};
	protected static ref array<vector> s_RecentDropSpots = {};
	protected static ref map<int, int> s_GroupToDZ = new map<int, int>();
	protected static ref array<int> s_aShuffledDZOrder = {};
	protected static int s_iNextGroupDZSlot;
	protected static bool s_bSecondStickActive;

	protected static int s_iDropQueueIndex;
	protected static int s_iCloseEscortPlanesSpawned;
	protected static float s_fMatchElapsed;
	protected static float s_fFlakUntil;
	protected static bool s_bHadActivePlanes;
	protected static bool s_bTrailingWavePending;
	protected static bool s_bFlakTailScheduled;
	protected static float s_fBaseWindDirDeg;
	protected static float s_fWindGustUntil;
	protected static float s_fNextWindUpdate;
	protected static bool s_bWindSettled;
	protected static float s_fNextGermanFlareTime;
	protected static int s_iGermanFlaresFired;

	//------------------------------------------------------------------------------------------------
	protected static bool IsMissionActive()
	{
		if (!s_Manager || !Replication.IsServer())
			return false;
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		return (manager && manager == s_Manager && manager.GetLobbyPhase() == SCR_EGameModeState.GAME);
	}

	//------------------------------------------------------------------------------------------------
	static void Start(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return;

		Stop();
		s_Manager = manager;
		s_DroppedEntities = new set<IEntity>();
		s_PendingLandings = {};
		s_HasBeenAirborne = new set<IEntity>();
		s_LandingProtected = new set<IEntity>();
		s_ActivePlanes = {};
		s_RecentDropSpots = {};
		s_bSecondStickActive = false;
		ResetSquadDZAssignments();
		s_iDropQueueIndex = 0;
		s_iCloseEscortPlanesSpawned = 0;
		s_fMatchElapsed = 0;
		s_fFlakUntil = 300.0;
		s_bHadActivePlanes = false;
		s_bTrailingWavePending = true;
		s_bFlakTailScheduled = false;
		s_fBaseWindDirDeg = Math.RandomFloat(0.0, 360.0);
		s_fWindGustUntil = 150.0;
		s_fNextWindUpdate = 0.0;
		s_bWindSettled = false;
		s_fNextGermanFlareTime = 140.0;
		s_iGermanFlaresFired = 0;

		// Announce the single 22-minute 2nd Stick reinforcement wave so dead US spectators see a countdown HUD.
		manager.GC_AnnounceRespawnWave("US", 1320, 0, false);

		// Set shifting pre-dawn drop wind immediately; hold jump + armada launch for 8.5s black-screen C-47 cabin intro!
		BaseWorld world = GetGame().GetWorld();
		if (world)
		{
			ApplyDropWindGusts(world);
			SpawnRandomPreCrashedWrecks(world);
		}

		GetGame().GetCallqueue().CallLater(BeginOpeningDropSequence, 6800, false);
		GetGame().GetCallqueue().CallLater(TickMissionWatch, 1000, true);
		Print("HUSKA_BTD | 101st Airborne controller started — 6.8s drop launch behind black-screen C-47 cabin intro");
	}

	//------------------------------------------------------------------------------------------------
	protected static void ResetSquadDZAssignments()
	{
		if (!s_GroupToDZ)
			s_GroupToDZ = new map<int, int>();
		s_GroupToDZ.Clear();
		s_iNextGroupDZSlot = 0;

		if (!s_aShuffledDZOrder)
			s_aShuffledDZOrder = {};
		s_aShuffledDZOrder.Clear();
		s_aShuffledDZOrder.Insert(0);
		s_aShuffledDZOrder.Insert(1);
		s_aShuffledDZOrder.Insert(2);
		s_aShuffledDZOrder.Insert(3);

		for (int i = s_aShuffledDZOrder.Count() - 1; i > 0; i--)
		{
			int j = Math.RandomInt(0, i + 1);
			int tmp = s_aShuffledDZOrder[i];
			s_aShuffledDZOrder[i] = s_aShuffledDZOrder[j];
			s_aShuffledDZOrder[j] = tmp;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static int ResolveSquadDropZone(int playerId)
	{
		if (!s_aShuffledDZOrder || s_aShuffledDZOrder.Count() < 4)
			ResetSquadDZAssignments();

		SCR_GroupsManagerComponent gm = SCR_GroupsManagerComponent.GetInstance();
		if (gm)
		{
			SCR_AIGroup grp = gm.GetPlayerGroup(playerId);
			if (grp)
			{
				// On Stick 1, mirror the exact shuffled Chalk->DZ mapping shown on the black intro screen!
				if (!s_bSecondStickActive)
				{
					int chalk = HUSKA_BTD_IntroSequenceComponent.GetChalkNumberForGroup(grp);
					int assignedDZ = HUSKA_BTD_IntroSequenceComponent.GetAssignedDZForChalk(chalk);
					if (assignedDZ >= 0)
						return assignedDZ;
				}

				int gid = grp.GetGroupID();
				if (s_GroupToDZ.Contains(gid))
					return s_GroupToDZ.Get(gid);

				int dz = s_aShuffledDZOrder[s_iNextGroupDZSlot % 4];
				s_iNextGroupDZSlot++;
				s_GroupToDZ.Set(gid, dz);
				return dz;
			}
		}

		return Math.RandomInt(0, 4);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CheckWreckBuildingCallback(IEntity ent)
	{
		if (SCR_DestructibleBuildingEntity.Cast(ent))
		{
			s_bSpotBlocked = true;
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns 5 pre-crashed belly-landed C-47 wrecks in randomized open spots & orientations across the AO.
	protected static void SpawnRandomPreCrashedWrecks(BaseWorld world)
	{
		if (!Replication.IsServer() || !world)
			return;

		Resource wreckRes = Resource.Load(PREFAB_C47_WRECK);
		if (!wreckRes || !wreckRes.IsValid())
			return;

		Resource fireRes = Resource.Load(PREFAB_CRASH_FIRE);
		Resource ammoRes = Resource.Load(PREFAB_CRATE_AMMO);
		Resource equipRes = Resource.Load(PREFAB_CRATE_EQUIP);

		array<vector> placed = {};
		int targetCount = 5;

		for (int i = 0; i < targetCount; i++)
		{
			bool found = false;
			vector chosen = vector.Zero;
			float groundY = 0.0;

			for (int attempt = 0; attempt < 60; attempt++)
			{
				float x = Math.RandomFloat(6750.0, 9750.0);
				float z = Math.RandomFloat(6780.0, 10100.0);

				if (IsInsideObjectiveExclusion(x, z))
					continue;
				if (x > 9250.0 && z > 8800.0)
					continue;

				vector cand = Vector(x, 0.0, z);
				bool tooClose = false;
				foreach (vector prev : placed)
				{
					if (vector.DistanceXZ(cand, prev) < 450.0)
					{
						tooClose = true;
						break;
					}
				}
				if (tooClose)
					continue;

				float cy = world.GetSurfaceY(x, z);
				float maxDelta = Math.AbsFloat(world.GetSurfaceY(x + 12.0, z) - cy);
				maxDelta = Math.Max(maxDelta, Math.AbsFloat(world.GetSurfaceY(x - 12.0, z) - cy));
				maxDelta = Math.Max(maxDelta, Math.AbsFloat(world.GetSurfaceY(x, z + 12.0) - cy));
				maxDelta = Math.Max(maxDelta, Math.AbsFloat(world.GetSurfaceY(x, z - 12.0) - cy));
				if (maxDelta > 3.5)
					continue;

				s_bSpotBlocked = false;
				world.QueryEntitiesBySphere(Vector(x, cy, z), 22.0, CheckWreckBuildingCallback, null, EQueryEntitiesFlags.STATIC);
				if (s_bSpotBlocked)
					continue;

				found = true;
				chosen = Vector(x, cy, z);
				groundY = cy;
				break;
			}

			if (!found)
				continue;

			placed.Insert(chosen);

			float yawRad = Math.RandomFloat(0.0, 360.0) * Math.DEG2RAD;
			float pitchRad = Math.RandomFloat(-26.0, 16.0) * Math.DEG2RAD;
			float rollSide = 1.0;
			if (Math.RandomFloat01() < 0.5)
				rollSide = -1.0;
			float rollRad = (rollSide * Math.RandomFloat(14.0, 48.0)) * Math.DEG2RAD;

			float cosP = Math.Cos(pitchRad);
			float sinP = Math.Sin(pitchRad);
			float sinY = Math.Sin(yawRad);
			float cosY = Math.Cos(yawRad);
			vector flightFwd = Vector(cosP * sinY, sinP, cosP * cosY);
			vector baseRight = Vector(cosY, 0.0, -sinY);
			vector baseUp = Vector(-sinP * sinY, cosP, -sinP * cosY);
			float cosR = Math.Cos(rollRad);
			float sinR = Math.Sin(rollRad);

			float sinkY = Math.RandomFloat(0.85, 1.15);
			EntitySpawnParams wsp = new EntitySpawnParams();
			wsp.TransformMode = ETransformMode.WORLD;
			wsp.Transform[0] = baseRight * cosR - baseUp * sinR;
			wsp.Transform[1] = baseRight * sinR + baseUp * cosR;
			wsp.Transform[2] = flightFwd;
			wsp.Transform[3] = Vector(chosen[0], groundY - sinkY, chosen[2]);

			IEntity wreck = GetGame().SpawnEntityPrefab(wreckRes, world, wsp);
			if (wreck)
				wreck.SetScale(1.0);

			if (fireRes && fireRes.IsValid())
			{
				float fang = Math.RandomFloat(0.0, Math.PI2);
				float fdist = Math.RandomFloat(2.5, 4.5);
				float fx = chosen[0] + Math.Cos(fang) * fdist;
				float fz = chosen[2] + Math.Sin(fang) * fdist;
				EntitySpawnParams fsp = new EntitySpawnParams();
				fsp.TransformMode = ETransformMode.WORLD;
				Math3D.MatrixIdentity4(fsp.Transform);
				fsp.Transform[3] = Vector(fx, world.GetSurfaceY(fx, fz) + 0.25, fz);
				GetGame().SpawnEntityPrefab(fireRes, world, fsp);
			}

			for (int c = 0; c < 2; c++)
			{
				Resource crateRes = ammoRes;
				if (c == 1)
					crateRes = equipRes;
				if (!crateRes || !crateRes.IsValid())
					continue;
				float cang = Math.RandomFloat(0.0, Math.PI2);
				float cdist = Math.RandomFloat(5.0, 9.0);
				float cx = chosen[0] + Math.Cos(cang) * cdist;
				float cz = chosen[2] + Math.Sin(cang) * cdist;
				EntitySpawnParams csp = new EntitySpawnParams();
				csp.TransformMode = ETransformMode.WORLD;
				Math3D.AnglesToMatrix(Vector(Math.RandomFloat(0.0, 360.0), 0.0, 0.0), csp.Transform);
				csp.Transform[3] = Vector(cx, world.GetSurfaceY(cx, cz) + 0.05, cz);
				GetGame().SpawnEntityPrefab(crateRes, world, csp);
			}
		}

		PrintFormat("HUSKA_BTD | Spawned %1 randomized pre-crashed C-47 wrecks across AO", placed.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected static void BeginOpeningDropSequence()
	{
		if (!IsMissionActive())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (world)
			LaunchTransportFormation(world, false);

		DropNewUSPlayers();
		GetGame().GetCallqueue().CallLater(LaunchTrailingC47Wave, 45000, false);
		GetGame().GetCallqueue().CallLater(TickDropPoller, 250, true);
		GetGame().GetCallqueue().CallLater(TickFlakBarrage, 450, true);
		Print("HUSKA_BTD | Green light! Opening C-47 armada, flak barrage, and static-line drop started");
	}

	//------------------------------------------------------------------------------------------------
	//! Follow-on wave of 5 C-47 Skytrains sweeping across the corridor while tracers and spotlights are still active.
	protected static void LaunchTrailingC47Wave()
	{
		if (!IsMissionActive())
			return;

		s_bTrailingWavePending = false;
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		Resource res = Resource.Load(PREFAB_TRANSPORT_PLANE);
		if (!res || !res.IsValid())
			return;

		array<vector> startOffsets = {
			"7450 510 7250",
			"8050 535 7050",
			"8550 500 6880",
			"9150 550 7150",
			"8850 565 6720"
		};
		array<float> headingsDeg = { 10.0, 355.0, 348.0, 342.0, 8.0 };
		array<float> speeds      = { 61.0, 63.0,  60.0,  64.0,  62.0 };
		array<float> banks       = { 3.5,  -4.0,  2.5,   -5.5,  4.5 };
		array<float> durations   = { 76.0, 82.0,  85.0,  79.0,  75.0 };

		int doomedIdx = Math.RandomInt(0, startOffsets.Count());
		for (int i = 0; i < startOffsets.Count(); i++)
		{
			vector spCoord = startOffsets[i];
			float groundY = world.GetSurfaceY(spCoord[0], spCoord[2]);
			vector spawnPos = Vector(spCoord[0], groundY + spCoord[1], spCoord[2]);

			float hitTime = -1.0;
			if (i == doomedIdx)
				hitTime = 24.0 + Math.RandomFloat(-3.0, 3.0);

			SpawnSingleC47(world, res, spawnPos, headingsDeg[i], speeds[i], banks[i], durations[i], hitTime);
		}

		Print("HUSKA_BTD | Launched trailing wave of 5 C-47 Skytrains while AA tracers & spotlights remain active");
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a 12-plane C-47 Skytrain armada directly over ALL 4 drop zones (6 on Stick 2),
	//! with up to 3 C-47s scheduled to take direct AA flak hits and crash in flames!
	protected static void LaunchTransportFormation(BaseWorld world, bool isSecondStick)
	{
		Resource res = Resource.Load(PREFAB_TRANSPORT_PLANE);
		if (!res || !res.IsValid())
		{
			Print("HUSKA_BTD | WARNING: Failed to load BTD_TransportPlane.et", LogLevel.WARNING);
			return;
		}

		// 12 C-47s positioned directly across DZ ABLE, DZ BAKER, DZ CHARLIE, and DZ DOG (~530-585m AGL).
		array<vector> startOffsets = {
			// DZ CHARLIE (WSW open field — 3 C-47s sweeping N/NE)
			"7220 540 8120",
			"7500 570 8300",
			"7760 535 8460",
			// DZ DOG (ESE open field — 3 C-47s sweeping N/NW)
			"9320 555 7860",
			"9580 530 7740",
			"9820 585 7580",
			// DZ ABLE (NW open field — 3 C-47s sweeping NW/N)
			"6960 550 9980",
			"7220 535 9880",
			"7520 580 9760",
			// DZ BAKER (SW of Fort Douay open field — 3 C-47s sweeping N/NE)
			"7220 560 6780",
			"7490 535 6870",
			"7760 575 6960"
		};
		array<float> headingsDeg = { 350.0, 358.0, 12.0,  15.0, 8.0, 355.0,  345.0, 352.0, 10.0,  332.0, 356.0, 22.0 };
		array<float> speeds      = { 60.0,  64.0,  62.0,  61.0, 65.0, 63.0,  62.0,  64.0,  60.0,  63.0,  61.0,  65.0 };
		array<float> banks       = { -4.0,   3.0,   6.0,   5.0, -3.5, -5.0,  -6.0,   4.0,   5.5,  -7.0,   3.0,   6.5 };

		int planeCount = 12;
		if (isSecondStick)
			planeCount = 6;

		// Pick up to 4 doomed planes across all 4 drop zones (Stick 1: 1 per DZ at ~8s, 14s, 21s, 28s; Stick 2: 1 plane).
		array<int> doomedIndices = {};
		if (!isSecondStick)
		{
			doomedIndices.Insert(Math.RandomInt(0, 3));   // 1 DZ CHARLIE C-47
			doomedIndices.Insert(Math.RandomInt(3, 6));   // 1 DZ DOG C-47
			doomedIndices.Insert(Math.RandomInt(6, 9));   // 1 DZ ABLE C-47
			doomedIndices.Insert(Math.RandomInt(9, 12));  // 1 DZ BAKER C-47
		}
		else
		{
			doomedIndices.Insert(Math.RandomInt(0, planeCount));
		}

		array<float> crashTimes = { 8.0, 14.0, 21.0, 28.0 };
		int crashSlot = 0;

		for (int i = 0; i < planeCount; i++)
		{
			int idx = i;
			if (isSecondStick)
				idx = i * 2; // Spread the 6 Stick-2 planes across all 4 drop zones!

			vector spCoord = startOffsets[idx];
			float groundY = world.GetSurfaceY(spCoord[0], spCoord[2]);
			vector spawnPos = Vector(spCoord[0], groundY + spCoord[1], spCoord[2]);

			float hitTime = -1.0;
			if (doomedIndices.Contains(i) && crashSlot < crashTimes.Count())
			{
				hitTime = crashTimes[crashSlot] + Math.RandomFloat(-2.0, 2.5);
				crashSlot++;
			}

			SpawnSingleC47(world, res, spawnPos, headingsDeg[idx], speeds[idx], banks[idx], 85.0, hitTime);
		}

		PrintFormat("HUSKA_BTD | Launched %1 C-47 Skytrains directly across all 4 drop zones (%2 marked for AA flak crash)", planeCount, crashSlot);
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a single C-47 Skytrain right near a newly dropped player cluster so every jumper sees planes close overhead!
	//! The 1st close-escort C-47 crosses directly in front of the jumper's forward sightline and takes a flak hit ~5.0-6.8s in!
	protected static void SpawnCloseEscortC47NearDrop(BaseWorld world, vector dropPos, float viewerYawDeg)
	{
		if (s_iCloseEscortPlanesSpawned >= 4)
			return;

		Resource res = Resource.Load(PREFAB_TRANSPORT_PLANE);
		if (!res || !res.IsValid())
			return;

		s_iCloseEscortPlanesSpawned++;

		if (s_iCloseEscortPlanesSpawned == 1)
		{
			float viewerRad = viewerYawDeg * Math.DEG2RAD;
			vector fwd = Vector(Math.Sin(viewerRad), 0.0, Math.Cos(viewerRad));
			vector right = Vector(Math.Cos(viewerRad), 0.0, -Math.Sin(viewerRad));

			vector spawnPos = dropPos + fwd * 190.0 - right * 280.0 + Vector(0.0, Math.RandomFloat(45.0, 65.0), 0.0);
			float yawDeg = viewerYawDeg + 90.0;
			if (yawDeg >= 360.0)
				yawDeg -= 360.0;
			if (yawDeg < 0.0)
				yawDeg += 360.0;

			float hitTime = Math.RandomFloat(5.0, 6.8);
			SpawnSingleC47(world, res, spawnPos, yawDeg, 58.0, Math.RandomFloat(-4.0, 4.0), 80.0, hitTime);
			return;
		}

		// Place subsequent close-escort C-47s ~55-90m above and ~85m behind/beside the jumper so they roar overhead!
		float yawDeg = Math.RandomFloat(-25.0, 25.0);
		if (yawDeg < 0)
			yawDeg += 360.0;
		float yawRad = yawDeg * Math.DEG2RAD;

		float lateral = Math.RandomFloat(-65.0, 65.0);
		vector spawnPos = Vector(
			dropPos[0] - Math.Sin(yawRad) * 85.0 + Math.Cos(yawRad) * lateral,
			dropPos[1] + Math.RandomFloat(55.0, 90.0),
			dropPos[2] - Math.Cos(yawRad) * 85.0 - Math.Sin(yawRad) * lateral
		);

		SpawnSingleC47(world, res, spawnPos, yawDeg, Math.RandomFloat(56.0, 64.0), Math.RandomFloat(-6.0, 6.0), 80.0, -1.0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SpawnSingleC47(BaseWorld world, Resource res, vector spawnPos, float yawDeg, float spd, float bankDeg, float duration, float hitTime)
	{
		float yawRad = yawDeg * Math.DEG2RAD;
		vector vel = Vector(Math.Sin(yawRad) * spd, 0.0, Math.Cos(yawRad) * spd);

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = spawnPos;

		IEntity plane = GetGame().SpawnEntityPrefab(res, world, sp);
		if (!plane)
			return;

		HUSKA_BTD_TransportFlyoverComponent fly = HUSKA_BTD_TransportFlyoverComponent.Cast(plane.FindComponent(HUSKA_BTD_TransportFlyoverComponent));
		if (fly)
			fly.Launch(spawnPos, vel, yawDeg, bankDeg, duration, 1.0, hitTime);

		s_ActivePlanes.Insert(plane);
		s_bHadActivePlanes = true;
	}

	//------------------------------------------------------------------------------------------------
	static void Stop()
	{
		ScriptCallQueue cq = null;
		if (GetGame())
			cq = GetGame().GetCallqueue();
		if (cq)
		{
			cq.Remove(BeginOpeningDropSequence);
			cq.Remove(LaunchTrailingC47Wave);
			cq.Remove(TickDropPoller);
			cq.Remove(TickFlakBarrage);
			cq.Remove(TickMissionWatch);
			cq.Remove(ExecuteParachuteDrop);
			cq.Remove(ReleaseLandingProtectionFailsafe);
			cq.Remove(PollEngageFreeFallOnServer);
			cq.Remove(CleanupParachuteAfterLanding);
			cq.Remove(EquipRTORadioWithRetry);
			cq.Remove(FinalizeLandingProtection);
			cq.Remove(TriggerWarheadNow);
		}

		// Restore normal damage handling on any paratroopers still protected if mission ends mid-drop.
		if (s_LandingProtected)
		{
			foreach (IEntity trooper : s_LandingProtected)
			{
				if (!trooper || trooper.IsDeleted())
					continue;
				SCR_CharacterDamageManagerComponent dmg = SCR_CharacterDamageManagerComponent.Cast(trooper.FindComponent(SCR_CharacterDamageManagerComponent));
				if (dmg)
					dmg.EnableDamageHandling(true);
			}
			s_LandingProtected.Clear();
		}

		if (s_DroppedEntities) s_DroppedEntities.Clear();
		if (s_PendingLandings) s_PendingLandings.Clear();
		if (s_HasBeenAirborne) s_HasBeenAirborne.Clear();
		if (s_ActivePlanes)    s_ActivePlanes.Clear();
		if (s_RecentDropSpots) s_RecentDropSpots.Clear();
		if (s_GroupToDZ)       s_GroupToDZ.Clear();
		if (s_aShuffledDZOrder) s_aShuffledDZOrder.Clear();
		s_iNextGroupDZSlot = 0;
		s_bSecondStickActive = false;
		s_bHadActivePlanes = false;
		s_bTrailingWavePending = false;
		s_bFlakTailScheduled = false;
		s_Manager = null;
	}

	//------------------------------------------------------------------------------------------------
	static void TriggerSecondStick(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer() || !IsMissionActive())
			return;

		s_Manager = manager;
		s_RecentDropSpots.Clear();
		s_bSecondStickActive = true;
		ResetSquadDZAssignments();
		s_iDropQueueIndex = 0;
		s_iCloseEscortPlanesSpawned = 2; // Allow up to 2 close escort C-47s for Stick 2 too
		s_fFlakUntil = s_fMatchElapsed + 200.0;
		s_bHadActivePlanes = false;
		s_bTrailingWavePending = false;
		s_bFlakTailScheduled = false;
		s_fWindGustUntil = s_fMatchElapsed + 125.0;
		s_fNextWindUpdate = s_fMatchElapsed;
		s_bWindSettled = false;

		// Explicitly clear the respawn wave HUD countdown now that Stick 2 has dropped.
		manager.GC_AnnounceRespawnWave("US", 0, 0, false);

		BaseWorld world = GetGame().GetWorld();
		if (world)
		{
			ApplyDropWindGusts(world);
			LaunchTransportFormation(world, true);
		}

		GetGame().GetCallqueue().Remove(TickFlakBarrage);
		GetGame().GetCallqueue().CallLater(TickFlakBarrage, 450, true);

		int droppedNow = DropNewUSPlayers();
		PrintFormat("HUSKA_BTD | 101st 2nd Stick reinforcement drop executed (%1 paratroopers launched)", droppedNow);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TickDropPoller()
	{
		if (!IsMissionActive())
		{
			Stop();
			return;
		}

		DropNewUSPlayers();
		ProcessLandedParatroopers();
	}

	//------------------------------------------------------------------------------------------------
	//! Spread-out D-Day AA flak barrage running every 450ms (~3 bursts/sec) across the NE sky,
	//! automatically unscheduling itself once the flak window expires!
	protected static void TickFlakBarrage()
	{
		if (!IsMissionActive())
		{
			GetGame().GetCallqueue().Remove(TickFlakBarrage);
			return;
		}

		if (s_fMatchElapsed > s_fFlakUntil)
		{
			GetGame().GetCallqueue().Remove(TickFlakBarrage);
			return;
		}

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		int bursts = 1;
		if (!s_ActivePlanes.IsEmpty() && Math.RandomFloat01() < 0.45)
			bursts = 2;

		for (int i = 0; i < bursts; i++)
			SpawnAmbientFlakBurst(world);
	}

	//------------------------------------------------------------------------------------------------
	protected static int DropNewUSPlayers()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		BaseWorld world = GetGame().GetWorld();
		if (!players || !world)
			return 0;

		array<int> ids = {};
		players.GetPlayers(ids);
		int count = 0;
		int batchIndex = 0;

		foreach (int playerId : ids)
		{
			SCR_ChimeraCharacter character = GC_LobbyPlayerController.ResolvePlayingCharacter(players, playerId);
			if (!character || character.GetFactionKey() != "US")
				continue;

			if (s_DroppedEntities.Contains(character))
				continue;

			s_DroppedEntities.Insert(character);
			s_PendingLandings.Insert(character);
			count++;

			int squadDZ = ResolveSquadDropZone(playerId);
			vector dropPos = PickRandomFourSidedDropPoint(world, squadDZ);
			float randomYawDeg = Math.RandomFloat(-180.0, 180.0);

			// Spawn a close-in C-47 right overhead for the first few drop clusters so nobody drops far from a plane!
			if (s_iDropQueueIndex == 0 || (s_iDropQueueIndex % 4 == 0 && s_iCloseEscortPlanesSpawned < 4))
				SpawnCloseEscortC47NearDrop(world, dropPos, randomYawDeg);

			int staggerMs = batchIndex * 40 + 40;
			batchIndex++;
			s_iDropQueueIndex++;

			GetGame().GetCallqueue().CallLater(ExecuteParachuteDrop, staggerMs, false, playerId, character, dropPos, randomYawDeg);
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ExecuteParachuteDrop(int playerId, SCR_ChimeraCharacter character, vector dropPos, float randomYawDeg)
	{
		if (!IsMissionActive() || !character || character.IsDeleted())
			return;

		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (ctrl && ctrl.IsDead())
			return;

		EnsureStaticLineChute(character);

		// Grant full drop & touchdown damage immunity so parachute landings can never kill or knock players unconscious.
		SetParachuteLandingProtection(character, true);
		GetGame().GetCallqueue().CallLater(ReleaseLandingProtectionFailsafe, 165000, false, character);

		// Dispatch owner-authoritative teleport via Reliable RPC so remote clients move their own character!
		HUSKA_BTD_IntroSequenceComponent.DispatchParatrooperTeleport(playerId, character, dropPos, randomYawDeg);

		// Also apply directly on server if this machine owns the entity (offline / listen-host / AI).
		RplComponent rpl = RplComponent.Cast(character.FindComponent(RplComponent));
		if (!rpl || rpl.IsOwner())
		{
			vector tm[4];
			Math3D.AnglesToMatrix(Vector(randomYawDeg, 0.0, 0.0), tm);
			tm[3] = dropPos;

			if (playerId > 0)
			{
				PlayerController pc = GetGame().GetPlayerManager().GetPlayerController(playerId);
				if (pc)
				{
					SCR_PlayerTeleportedFeedbackComponent fb = SCR_PlayerTeleportedFeedbackComponent.Cast(pc.FindComponent(SCR_PlayerTeleportedFeedbackComponent));
					if (fb)
						fb.PlayerTeleported(character, false, SCR_EPlayerTeleportedReason.DEFAULT);
				}
			}

			character.Teleport(tm);
			character.SetYawPitchRoll(Vector(randomYawDeg, 0.0, 0.0));

			Physics phys = character.GetPhysics();
			if (phys)
			{
				phys.SetVelocity("0 -12 0");
				phys.SetAngularVelocity(vector.Zero);
			}
		}

		// Engage GMS static-line freefall once the server observes the character at airborne AGL (>= 160m).
		PollEngageFreeFallOnServer(playerId, character, dropPos, randomYawDeg, 50);

		PrintFormat("HUSKA_BTD | Dropped 101st paratrooper %1 at %2 (heading %3 deg)", playerId, dropPos, Math.Round(randomYawDeg));
	}

	//------------------------------------------------------------------------------------------------
	protected static void PollEngageFreeFallOnServer(int playerId, SCR_ChimeraCharacter character, vector dropPos, float yawDeg, int attemptsLeft)
	{
		if (!IsMissionActive() || !character || character.IsDeleted())
			return;

		if (IsEntityFreeFalling(character))
			return;

		BaseWorld world = character.GetWorld();
		float agl = 0.0;
		if (world)
		{
			vector pos = character.GetOrigin();
			agl = pos[1] - world.GetSurfaceY(pos[0], pos[2]);
		}

		if (agl >= 160.0)
		{
			if (TryStartEntityFreeFall(character, "0 -12 0"))
			{
				PrintFormat("HUSKA_BTD | Server engaged GMS static-line freefall for player %1 at %2 m AGL", playerId, Math.Round(agl));
				return;
			}
		}

		if (attemptsLeft > 0)
		{
			if (attemptsLeft == 40 || attemptsLeft == 30 || attemptsLeft == 20 || attemptsLeft == 10)
				HUSKA_BTD_IntroSequenceComponent.DispatchParatrooperTeleport(playerId, character, dropPos, yawDeg);

			GetGame().GetCallqueue().CallLater(PollEngageFreeFallOnServer, 100, false, playerId, character, dropPos, yawDeg, attemptsLeft - 1);
		}
		else
		{
			PrintFormat("HUSKA_BTD | WARNING: Player %1 never reached airborne AGL for freefall (last AGL=%2m)", playerId, Math.Round(agl), LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsParachutePackEntity(IEntity item)
	{
		if (!item || item.IsDeleted())
			return false;

		typename staticLineType = "GMS_StaticLineComponent".ToType();
		if (staticLineType && item.FindComponent(staticLineType))
			return true;

		typename bagType = "GMS_ParachuteBagComponent".ToType();
		if (bagType && item.FindComponent(bagType))
			return true;

		EntityPrefabData prefabData = item.GetPrefabData();
		if (prefabData)
		{
			string prefabName = prefabData.GetPrefabName();
			if (prefabName == PREFAB_CHUTE || prefabName.Contains("GMS_StaticLine") || prefabName.Contains("Parachute"))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static Managed FindFreeFallComponent(IEntity entity)
	{
		if (!entity || entity.IsDeleted())
			return null;

		typename ffType = "GMS_FreeFallComponent".ToType();
		if (!ffType)
			return null;

		return entity.FindComponent(ffType);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsEntityFreeFalling(IEntity entity)
	{
		Managed ff = FindFreeFallComponent(entity);
		if (!ff)
			return false;

		ScriptModule sm = GetGame().GetScriptModule();
		if (!sm)
			return false;

		bool isFreeFalling = false;
		if (!sm.Call(ff, "IsFreeFalling", false, isFreeFalling))
			return false;

		return isFreeFalling;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool TryStartEntityFreeFall(IEntity entity, vector initVel)
	{
		Managed ff = FindFreeFallComponent(entity);
		if (!ff)
			return false;

		if (IsEntityFreeFalling(entity))
			return true;

		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(entity.FindComponent(EquipedLoadoutStorageComponent));
		if (!loadout)
			return false;

		IEntity backItem = loadout.GetClothFromArea(LoadoutBackpackArea);
		if (!IsParachutePackEntity(backItem))
			return false;

		ScriptModule sm = GetGame().GetScriptModule();
		if (!sm)
			return false;

		if (!sm.Call(ff, "StartFreeFall", false, null, initVel))
			return false;

		return IsEntityFreeFalling(entity);
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetDropZoneSpec(int side, out vector center, out vector radii, out float rotDeg)
	{
		switch (side)
		{
			case 0: center = DZ_ABLE_CENTER;    radii = DZ_ABLE_RADII;    rotDeg = DZ_ABLE_ROT_DEG;    return;
			case 1: center = DZ_BAKER_CENTER;   radii = DZ_BAKER_RADII;   rotDeg = DZ_BAKER_ROT_DEG;   return;
			case 2: center = DZ_CHARLIE_CENTER; radii = DZ_CHARLIE_RADII; rotDeg = DZ_CHARLIE_ROT_DEG; return;
			default: center = DZ_DOG_CENTER;    radii = DZ_DOG_RADII;     rotDeg = DZ_DOG_ROT_DEG;     return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsInsideObjectiveExclusion(float x, float z)
	{
		if (x >= FD_MIN_X && x <= FD_MAX_X && z >= FD_MIN_Z && z <= FD_MAX_Z)
			return true;
		if (x >= BUIRE_MIN_X && x <= BUIRE_MAX_X && z >= BUIRE_MIN_Z && z <= BUIRE_MAX_Z)
			return true;
		if (x >= EPAUX_MIN_X && x <= EPAUX_MAX_X && z >= EPAUX_MIN_Z && z <= EPAUX_MAX_Z)
			return true;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Squads share a single assigned DZ (same C-47 plane): ~17% inside/near the DZ oval,
	//! ~66% wide scatter around that same DZ sector, and ~17% blown far off course across the AO.
	protected static vector PickRandomFourSidedDropPoint(BaseWorld world, int assignedDZ = -1)
	{
		if (assignedDZ < 0 || assignedDZ > 3)
			assignedDZ = Math.RandomInt(0, 4);

		vector chosen = DZ_CHARLIE_CENTER;
		vector dzCenter, dzRadii;
		float dzRotDeg;
		GetDropZoneSpec(assignedDZ, dzCenter, dzRadii, dzRotDeg);

		for (int attempt = 0; attempt < 48; attempt++)
		{
			float x, z;
			float roll = Math.RandomFloat01();

			if (roll < 0.17)
			{
				// ~17%: land somewhat near or inside the squad's assigned open-field DZ oval.
				float angle = Math.RandomFloat(0.0, Math.PI2);
				float r = Math.RandomFloat(0.25, 1.15);
				float lx = Math.Cos(angle) * dzRadii[0] * r;
				float lz = Math.Sin(angle) * dzRadii[2] * r;

				float rotRad = dzRotDeg * Math.DEG2RAD;
				float cosR = Math.Cos(rotRad);
				float sinR = Math.Sin(rotRad);
				x = dzCenter[0] + lx * cosR - lz * sinR;
				z = dzCenter[2] + lx * sinR + lz * cosR;
			}
			else if (roll < 0.83)
			{
				// ~66%: wide scatter around that same assigned DZ sector.
				float angle = Math.RandomFloat(0.0, Math.PI2);
				float dist = Math.RandomFloat(500.0, 1150.0);
				x = dzCenter[0] + Math.Cos(angle) * dist;
				z = dzCenter[2] + Math.Sin(angle) * dist;
			}
			else
			{
				// ~17%: blown far off course across the wider AO.
				x = Math.RandomFloat(6350.0, 9950.0);
				z = Math.RandomFloat(6650.0, 10250.0);
			}

			// Keep everyone inside the expanded playable AO bounds and outside the Epaux-Bezu notch.
			if (x < 6300.0 || x > 10150.0 || z < 6620.0 || z > 10450.0)
				continue;
			if (x > 9250.0 && z > 8800.0)
				continue;

			if (IsInsideObjectiveExclusion(x, z))
				continue;

			vector candidate = Vector(x, 0, z);
			bool tooClose = false;
			foreach (vector existing : s_RecentDropSpots)
			{
				if (vector.DistanceXZ(candidate, existing) < MIN_JUMPER_SEPARATION)
				{
					tooClose = true;
					break;
				}
			}

			if (!tooClose || attempt >= 31)
			{
				chosen = candidate;
				break;
			}
		}

		s_RecentDropSpots.Insert(chosen);
		float groundY = world.GetSurfaceY(chosen[0], chosen[2]);
		float alt = Math.RandomFloat(DROP_ALT_MIN, DROP_ALT_MAX);
		return Vector(chosen[0], groundY + alt, chosen[2]);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsRTOCharacter(IEntity character)
	{
		if (!character)
			return false;
		EntityPrefabData prefabData = character.GetPrefabData();
		if (!prefabData)
			return false;
		string prefabName = prefabData.GetPrefabName();
		return prefabName.Contains("US_101AB_RTO");
	}

	//------------------------------------------------------------------------------------------------
	protected static void EnsureStaticLineChute(IEntity character)
	{
		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(character.FindComponent(EquipedLoadoutStorageComponent));
		if (!loadout)
			return;

		IEntity backItem = loadout.GetClothFromArea(LoadoutBackpackArea);
		if (IsParachutePackEntity(backItem))
			return;

		SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inv)
			return;

		if (backItem)
			SCR_EntityHelper.DeleteEntityAndChildren(backItem);

		inv.TrySpawnPrefabToStorage(PREFAB_CHUTE, null, -1, EStoragePurpose.PURPOSE_LOADOUT_PROXY);
	}

	//------------------------------------------------------------------------------------------------
	//! Enables/disables damage handling during parachute descent and touchdown.
	protected static void SetParachuteLandingProtection(IEntity trooper, bool protectedState)
	{
		if (!trooper || trooper.IsDeleted())
			return;

		SCR_CharacterDamageManagerComponent dmg = SCR_CharacterDamageManagerComponent.Cast(trooper.FindComponent(SCR_CharacterDamageManagerComponent));
		if (!dmg)
			return;

		if (protectedState)
		{
			s_LandingProtected.Insert(trooper);
			dmg.EnableDamageHandling(false);
		}
		else
		{
			s_LandingProtected.RemoveItem(trooper);
			dmg.EnableDamageHandling(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Fully heals the paratrooper (health, all hitzones, bleeding, pain, consciousness & ACE Medical vitals).
	protected static void HealParatrooperFully(IEntity trooper)
	{
		if (!trooper || trooper.IsDeleted())
			return;

		SCR_CharacterDamageManagerComponent dmg = SCR_CharacterDamageManagerComponent.Cast(trooper.FindComponent(SCR_CharacterDamageManagerComponent));
		if (dmg)
			dmg.FullHeal(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Hard safety failsafe so no player can ever remain damage-immune indefinitely after a drop.
	protected static void ReleaseLandingProtectionFailsafe(IEntity trooper)
	{
		if (!IsMissionActive() || !trooper || trooper.IsDeleted())
			return;

		if (!s_LandingProtected.Contains(trooper))
			return;

		HealParatrooperFully(trooper);
		SetParachuteLandingProtection(trooper, false);
		Print("HUSKA_BTD | Landing protection failsafe released after drop window");
	}

	//------------------------------------------------------------------------------------------------
	//! Tracks ALL dropped US paratroopers: once airborne and safely touched down, removes the spent
	//! parachute backpack automatically for everyone, heals them fully, and restores normal damage.
	protected static void ProcessLandedParatroopers()
	{
		if (s_PendingLandings.IsEmpty())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		for (int i = s_PendingLandings.Count() - 1; i >= 0; i--)
		{
			IEntity trooper = s_PendingLandings[i];
			if (!trooper || trooper.IsDeleted())
			{
				s_PendingLandings.Remove(i);
				continue;
			}

			vector pos = trooper.GetOrigin();
			float agl = pos[1] - world.GetSurfaceY(pos[0], pos[2]);

			// Confirm the paratrooper actually left the aircraft before watching for touchdown.
			if (agl > 20.0)
			{
				s_HasBeenAirborne.Insert(trooper);
				continue;
			}

			if (!s_HasBeenAirborne.Contains(trooper))
				continue;

			CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(trooper.FindComponent(CharacterControllerComponent));
			if (!ctrl || ctrl.IsFalling())
				continue;

			if (IsEntityFreeFalling(trooper))
				continue;

			// Also allow safe completion if landed on a roof/rock/branch slightly above terrain (stopped vertically).
			bool nearGround = (agl <= 3.0);
			if (!nearGround)
			{
				Physics phys = trooper.GetPhysics();
				if (phys && Math.AbsFloat(phys.GetVelocity()[1]) < 0.25 && agl < 18.0)
					nearGround = true;
			}

			if (!nearGround)
				continue;

			// Touchdown complete! Remove parachute pack + heal after brief 600ms grace for GMS recovery.
			s_PendingLandings.Remove(i);
			GetGame().GetCallqueue().CallLater(CleanupParachuteAfterLanding, 600, false, trooper);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CleanupParachuteAfterLanding(IEntity trooper)
	{
		if (!IsMissionActive() || !trooper || trooper.IsDeleted())
			return;

		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(trooper.FindComponent(EquipedLoadoutStorageComponent));
		SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(trooper.FindComponent(SCR_InventoryStorageManagerComponent));

		// 1. Delete worn parachute backpack from back slot (prefer TryDeleteItem so loadout slot frees synchronously).
		if (loadout)
		{
			IEntity backItem = loadout.GetClothFromArea(LoadoutBackpackArea);
			if (IsParachutePackEntity(backItem))
			{
				if (!inv || !inv.TryDeleteItem(backItem))
					SCR_EntityHelper.DeleteEntityAndChildren(backItem);
			}
		}

		// 2. Also remove any stray parachute rig item anywhere in inventory.
		if (inv)
		{
			array<IEntity> items = {};
			inv.GetItems(items);
			foreach (IEntity item : items)
			{
				if (IsParachutePackEntity(item))
				{
					if (!inv.TryDeleteItem(item))
						SCR_EntityHelper.DeleteEntityAndChildren(item);
				}
			}
		}

		// 3. Heal the player completely (health, hitzones, bleeding, unconsciousness, ACE Medical vitals).
		HealParatrooperFully(trooper);

		// 4. RTOs automatically unpack their long-range SCR-300 manpack radio (deferred 100ms with retry after chute slot frees).
		if (inv && IsRTOCharacter(trooper))
		{
			GetGame().GetCallqueue().CallLater(EquipRTORadioWithRetry, 100, false, trooper, 3);
		}
		else
		{
			Print("HUSKA_BTD | 101st paratrooper landed — parachute backpack removed and player healed");
		}

		// 5. Keep brief 1.5s post-landing stability buffer, run one final heal check, then restore normal damage.
		GetGame().GetCallqueue().CallLater(FinalizeLandingProtection, 1500, false, trooper);
	}

	//------------------------------------------------------------------------------------------------
	protected static void EquipRTORadioWithRetry(IEntity trooper, int retriesLeft)
	{
		if (!IsMissionActive() || !trooper || trooper.IsDeleted())
			return;

		SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(trooper.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inv)
			return;

		if (inv.TrySpawnPrefabToStorage(PREFAB_RTO_RADIO, null, -1, EStoragePurpose.PURPOSE_LOADOUT_PROXY))
		{
			Print("HUSKA_BTD | 101st RTO landed — parachute removed, healed, and SCR-300 radio equipped");
			return;
		}

		if (retriesLeft > 0)
			GetGame().GetCallqueue().CallLater(EquipRTORadioWithRetry, 150, false, trooper, retriesLeft - 1);
		else
			Print("HUSKA_BTD | WARNING: Failed to equip SCR-300 manpack on landed RTO after retries");
	}

	//------------------------------------------------------------------------------------------------
	protected static void FinalizeLandingProtection(IEntity trooper)
	{
		if (!IsMissionActive() || !trooper || trooper.IsDeleted())
			return;

		HealParatrooperFully(trooper);
		SetParachuteLandingProtection(trooper, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TickMissionWatch()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != s_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		s_fMatchElapsed += 1.0;
		ApplyDropWindGusts(world);

		// Prune any departed/crashed C-47 Skytrains.
		for (int i = s_ActivePlanes.Count() - 1; i >= 0; i--)
		{
			if (!s_ActivePlanes[i] || s_ActivePlanes[i].IsDeleted())
				s_ActivePlanes.Remove(i);
		}

		// Once all C-47s (including trailing wave) have departed or crashed, end AA flak & tracers and start 2-4 min spotlight shutoff.
		if (s_bHadActivePlanes && !s_bTrailingWavePending && s_ActivePlanes.IsEmpty() && !s_bFlakTailScheduled)
		{
			s_bFlakTailScheduled = true;
			s_fFlakUntil = s_fMatchElapsed + 6.0;
			HUSKA_BTD_IntroSequenceComponent.NotifyLastPlaneCleared();
			Print("HUSKA_BTD | All C-47s cleared — AA flak/tracers ending and spotlight shutoff timer started");
		}

		// German illumination flares when US paratroopers close in on Fort Douay / Buire / Epaux-Bezu.
		if (s_fMatchElapsed >= s_fNextGermanFlareTime && s_iGermanFlaresFired < 14)
			CheckGermanIlluminationFlares(world);
	}

	//------------------------------------------------------------------------------------------------
	//! Smoothly shifts pre-dawn wind speed and direction during active parachute drops so GMS static-line
	//! canopies visibly drift and weave with Normandy gusts (~2.4-5.3 m/s canopy drift, safely under landing tumble threshold).
	protected static void ApplyDropWindGusts(BaseWorld world)
	{
		if (!Replication.IsServer() || !world)
			return;

		ChimeraWorld chWorld = ChimeraWorld.CastFrom(world);
		if (!chWorld)
			return;

		TimeAndWeatherManagerEntity weather = chWorld.GetTimeAndWeatherManager();
		if (!weather)
			return;

		if (s_fMatchElapsed <= s_fWindGustUntil)
		{
			if (s_fMatchElapsed < s_fNextWindUpdate)
				return;
			s_fNextWindUpdate = s_fMatchElapsed + 6.0;
			s_bWindSettled = false;
			float t = s_fMatchElapsed;

			// Multi-wave pre-dawn gusts: 4.8 to 10.6 m/s weather wind (GMS static-line applies m_fWindScale=0.5 -> 2.4-5.3 m/s drift).
			float gustSpeed = 7.8
				+ Math.Sin(t * 0.22) * 2.0
				+ Math.Sin(t * 0.49 + 1.3) * 0.9;
			gustSpeed = Math.Clamp(gustSpeed, 4.8, 10.6);

			// Slowly shifting crosswind (+/- 72 deg arc) so floating paratroopers get blown around in sweeping curves.
			float gustDir = s_fBaseWindDirDeg
				+ Math.Sin(t * 0.14 + 0.4) * 52.0
				+ Math.Sin(t * 0.31 + 1.9) * 20.0;
			while (gustDir < 0.0)
				gustDir += 360.0;
			while (gustDir >= 360.0)
				gustDir -= 360.0;

			weather.SetWindSpeedOverride(true, gustSpeed);
			weather.SetWindDirectionOverride(true, gustDir);
		}
		else if (!s_bWindSettled)
		{
			s_bWindSettled = true;
			weather.SetWindSpeedOverride(true, 5.0);
			weather.SetWindDirectionOverride(true, s_fBaseWindDirDeg);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Wide, spread-out AA flak across the entire NE sky (all 4 drop areas, objective corridor & around C-47s).
	protected static void SpawnAmbientFlakBurst(BaseWorld world)
	{
		vector burstPos;
		float roll = Math.RandomFloat01();

		// 1. ~35% bracketing the C-47 Skytrain armada at and above flight altitude (never down among chutes).
		if (!s_ActivePlanes.IsEmpty() && roll < 0.35)
		{
			int idx = Math.RandomInt(0, s_ActivePlanes.Count());
			IEntity plane = s_ActivePlanes[idx];
			if (plane && !plane.IsDeleted())
			{
				vector pPos = plane.GetOrigin();
				float ang = Math.RandomFloat(0, Math.PI2);
				float dist = Math.RandomFloat(85.0, 340.0);
				burstPos = Vector(
					pPos[0] + Math.Cos(ang) * dist,
					pPos[1] + Math.RandomFloat(15.0, 150.0),
					pPos[2] + Math.Sin(ang) * dist
				);
			}
		}
		// 2. ~30% wide across the upper Fort Douay / Buire sky (high altitude 560-860m AGL).
		else if (roll < 0.65)
		{
			float fx = Math.RandomFloat(6550.0, 10250.0);
			float fz = Math.RandomFloat(6400.0, 10500.0);
			float fy = world.GetSurfaceY(fx, fz) + Math.RandomFloat(560.0, 860.0);
			burstPos = Vector(fx, fy, fz);
		}

		// 3. ~35% spread high above all 4 open-field drop zones (620-880m AGL, well above descending chutes).
		if (burstPos == vector.Zero)
		{
			int side = Math.RandomInt(0, 4);
			vector center, radii;
			float rotDeg;
			GetDropZoneSpec(side, center, radii, rotDeg);

			float angle = Math.RandomFloat(0, Math.PI2);
			float r = Math.RandomFloat(0.10, 1.05);
			float lx = Math.Cos(angle) * radii[0] * r;
			float lz = Math.Sin(angle) * radii[2] * r;
			float rotRad = rotDeg * Math.DEG2RAD;
			float x = center[0] + lx * Math.Cos(rotRad) - lz * Math.Sin(rotRad);
			float z = center[2] + lx * Math.Sin(rotRad) + lz * Math.Cos(rotRad);
			float y = world.GetSurfaceY(x, z) + Math.RandomFloat(620.0, 880.0);
			burstPos = Vector(x, y, z);
		}

		// Safety bubble: keep flak bursts well above any descending paratrooper.
		foreach (IEntity trooper : s_PendingLandings)
		{
			if (!trooper || trooper.IsDeleted())
				continue;
			if (vector.Distance(burstPos, trooper.GetOrigin()) < 120.0)
			{
				burstPos[1] = burstPos[1] + 140.0;
				break;
			}
		}

		ResourceName prefab = PREFAB_FLAK_SMALL;
		if (Math.RandomFloat01() < 0.45)
			prefab = PREFAB_FLAK_LARGE;

		SpawnAndTriggerWarhead(world, burstPos, prefab);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CheckGermanIlluminationFlares(BaseWorld world)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		if (!players)
			return;

		array<int> ids = {};
		players.GetPlayers(ids);
		array<vector> usPositions = {};
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter ch = GC_LobbyPlayerController.ResolvePlayingCharacter(players, id);
			if (ch && ch.GetFactionKey() == "US")
				usPositions.Insert(ch.GetOrigin());
		}

		if (usPositions.IsEmpty())
			return;

		foreach (vector p : usPositions)
		{
			if (p[0] < 7950.0 || p[0] > 9250.0 || p[2] < 7350.0 || p[2] > 9600.0)
				continue;

			float fx = p[0] + Math.RandomFloat(-55.0, 55.0);
			float fz = p[2] + Math.RandomFloat(-55.0, 55.0);
			float fy = world.GetSurfaceY(fx, fz) + 135.0;
			SpawnIllumFlare(world, Vector(fx, fy, fz), PREFAB_ILLUM_WHITE);

			s_iGermanFlaresFired++;
			s_fNextGermanFlareTime = s_fMatchElapsed + Math.RandomFloat(45.0, 75.0);
			PrintFormat("HUSKA_BTD | German illumination flare fired above %1 (%2/14)", Vector(fx, fy, fz), s_iGermanFlaresFired);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	static void SpawnAndTriggerWarhead(BaseWorld world, vector worldPos, ResourceName prefab)
	{
		if (!world || prefab.IsEmpty())
			return;

		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = worldPos;

		IEntity blast = GetGame().SpawnEntityPrefab(res, world, sp);
		if (!blast)
			return;

		GetGame().GetCallqueue().CallLater(TriggerWarheadNow, 50, false, blast);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TriggerWarheadNow(IEntity blast)
	{
		if (!blast || blast.IsDeleted())
			return;

		BaseTriggerComponent trigger = BaseTriggerComponent.Cast(blast.FindComponent(BaseTriggerComponent));
		if (trigger)
			trigger.OnUserTrigger(blast);
	}

	//------------------------------------------------------------------------------------------------
	static void SpawnIllumFlare(BaseWorld world, vector worldPos, ResourceName flarePrefab)
	{
		if (!world || flarePrefab.IsEmpty())
			return;

		Resource res = Resource.Load(flarePrefab);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = worldPos;

		IEntity flare = GetGame().SpawnEntityPrefab(res, world, sp);
		if (!flare)
			return;

		GetGame().GetCallqueue().CallLater(TriggerWarheadNow, 60, false, flare);
	}
}

//------------------------------------------------------------------------------------------------
//! Mission script action: starts the 4-sided random Stick 1 airdrop, C-47 armada, flak, and flares at GAME start.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Before the Dawn: Start 101st Airborne Drop")]
class HUSKA_BTD_StartMissionScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		HUSKA_BTD_MissionController.Start(manager);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Mission script action: drops all newly respawned 2nd Stick reinforcement paratroopers randomly across all 4 sides.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Before the Dawn: Drop 2nd Stick")]
class HUSKA_BTD_SecondStickDropScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		HUSKA_BTD_MissionController.TriggerSecondStick(manager);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Mission script action: flips a seized objective's map circle from RED to BLUE.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Before the Dawn: Mark Objective Seized")]
class HUSKA_BTD_MarkObjectiveSeizedScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Exact world entity name of the objective GC_MapShapeComponent polyline.")]
	protected string m_sShapeEntityName;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sShapeEntityName.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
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
		PrintFormat("HUSKA_BTD | Objective '%1' seized — map shape flipped to BLUE", m_sShapeEntityName);
		return true;
	}
}
