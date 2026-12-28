//! The map shape's authored vertices are placeholders. Use the same final
//! world-space building outline that the approved deployment draws on the map.
class GC_WookieeBuildingArea : GC_MissionAreaGeometry
{
	void GC_WookieeBuildingArea(GC_AreaEntityReference building, array<vector> footprint)
	{
		m_Reference = building;
		m_aWorldPoints.Copy(footprint);
		BuildPolygon();
	}

	//------------------------------------------------------------------------------------------------
	override void Sample()
	{
		// The footprint is fixed after briefing, membership changes each sample.
		m_mMembership.Clear();
	}
}

enum GC_EWookieeMode
{
	CAPTURE,
	EXFIL
}

//! Lobby owns the three-way objective, population, timer state and capture HUD.
//! The mission supplies the deployment, admin duration and round victory rules.
class GC_WookieeMatch : GC_MissionAreaTracker
{
	protected static const string OBJECTIVE = "Transmitter";
	protected static const ResourceName TERMINAL = "{6B2D25901AF11012}worlds/Burn0ut7/WookieeSchool/WookieeSchool/WS_Terminal.et";
	protected static const ResourceName INTEL = "{6B2D25901AF11013}worlds/Burn0ut7/WookieeSchool/WookieeSchool/WS_Intel.et";
	protected GC_EWookieeMode m_eMode;
	protected int m_iExfilMetres;
	protected vector m_vCentre;
	protected vector m_vTerminal;
	protected IEntity m_Terminal;
	protected IEntity m_Intel;
	protected GC_WSIntelComponent m_Grip;
	protected bool m_bStarted;
	protected bool m_bDownloaded;
	protected ref array<string> m_aKeys = {"US", "USSR", "FIA"};
	protected ref array<ref GC_RuleCondition> m_aSides = {};
	protected int m_iLastSample = -1;
	protected int m_iAllDeadSince = -1;
	protected static const int DRAW_GRACE_SECONDS = 15;

	//------------------------------------------------------------------------------------------------
	bool Start(GC_WookieeDeployment plan)
	{
		m_eMode = SelectedMode(m_Manager);
		m_vCentre = plan.m_vTarget;
		m_vTerminal = plan.m_vTerminal;
		m_mAreas.Set(OBJECTIVE, new GC_WookieeBuildingArea(GetReference("WS_Building"), plan.m_aFootprint));
		GC_AreaControlCondition control = new GC_AreaControlCondition();
		control.m_sArea = OBJECTIVE;
		control.m_fCaptureSeconds = CaptureMinutes(m_Manager) * 60;
		control.m_bShowProgress = GC_ECaptureAudience.EVERYONE;
		control.m_aCaptureFactions = {};
		foreach (string key : m_aKeys)
			control.m_aCaptureFactions.Insert(key);

		GC_RuleCondition group = control.BuildCheck();
		if (!group || !group.m_aChecks || group.m_aChecks.Count() != m_aKeys.Count())
			return false;
		foreach (GC_RuleCondition check : group.m_aChecks)
		{
			if (!Register(check))
				return false;
			m_aSides.Insert(check);
		}
		if (m_eMode == GC_EWookieeMode.EXFIL)
		{
			m_iExfilMetres = ExfilMetres(m_Manager);
			PlaceTerminal();
		}
		else
			m_bStarted = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity Place(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams spawn = new EntitySpawnParams();
		spawn.TransformMode = ETransformMode.WORLD;
		spawn.Transform[3] = m_vTerminal;
		if (prefab == INTEL)
		{
			// The closed mesh hangs vertically from the medkit grip. Lay it lid-up at unlock.
			spawn.Transform[0] = "1 0 0";
			spawn.Transform[1] = "0 0 -1";
			spawn.Transform[2] = "0 1 0";
			spawn.Transform[3] = m_vTerminal + "0 0.015 0.08";
		}
		return GetGame().SpawnEntityPrefab(resource, m_World, spawn);
	}

	//------------------------------------------------------------------------------------------------
	protected void PlaceTerminal()
	{
		m_Terminal = Place(TERMINAL);
		if (!m_Terminal)
			return;
		GC_MissionInteractionComponent action = GC_MissionInteractionComponent.Cast(m_Terminal.FindComponent(GC_MissionInteractionComponent));
		if (!action)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(m_Terminal);
			return;
		}
		action.GetOnUsed().Insert(BeginDownload);
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginDownload()
	{
		if (m_bStarted || !m_Terminal || !Replication.IsServer() || m_Manager != GC_LobbyManager.GetManager()
			|| m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;
		m_bStarted = true;
		Notify("Download started. Hold the red building with a majority to advance.");
	}

	//------------------------------------------------------------------------------------------------
	protected void Notify(string message)
	{
		GC_AdminSession admin = GC_AdminSession.GetManager();
		if (!admin)
			return;
		int id = admin.NextMessageId();
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> recipients = {};
		players.GetPlayers(recipients);
		foreach (int recipient : recipients)
		{
			GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(players.GetPlayerController(recipient));
			if (controller)
				controller.DeliverAdminMessage(id, 0, "Mission", GC_EAdminMessageAudience.ALL_PLAYERS, message, true, false, true, OBJECTIVE);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The hand slot is authoritative. Neither a stowed item nor a loose laptop has a carrier.
	protected IEntity IntelHolder()
	{
		InventoryItemComponent item = InventoryItemComponent.Cast(m_Intel.FindComponent(InventoryItemComponent));
		if (!item || !item.GetParentSlot())
			return null;
		SCR_HandSlotStorageComponent hand = SCR_HandSlotStorageComponent.Cast(item.GetParentSlot().GetStorage());
		if (!hand)
			return null;
		return hand.GetOwner();
	}

	//------------------------------------------------------------------------------------------------
	void RemoveTerminal()
	{
		if (m_Terminal)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Terminal);
	}

	//------------------------------------------------------------------------------------------------
	static GC_EWookieeMode SelectedMode(GC_LobbyManager lobby)
	{
		GC_LobbyParameterValue value = lobby.GC_ReadAdminParameter("mode");
		if (value && value.GetSelectionKey() == "exfil")
			return GC_EWookieeMode.EXFIL;
		return GC_EWookieeMode.CAPTURE;
	}

	//------------------------------------------------------------------------------------------------
	static int CaptureMinutes(GC_LobbyManager lobby)
	{
		GC_LobbyParameterValue value = lobby.GC_ReadAdminParameter("download");
		if (!value)
			return 15;
		return value.GetIntValue();
	}

	//------------------------------------------------------------------------------------------------
	static int ExfilMetres(GC_LobbyManager lobby)
	{
		GC_LobbyParameterValue value = lobby.GC_ReadAdminParameter("exfil");
		if (!value)
			return 500;
		return value.GetIntValue();
	}

	//------------------------------------------------------------------------------------------------
	//! An empty lobby or a missing controller is never proof of elimination.
	//! Use the same KIA state Lobby updates on death and clears on respawn.
	protected bool AllParticipantsDead()
	{
		bool casualty;
		foreach (GC_Slot slot : m_Manager.GetSlots())
		{
			if (!slot || !slot.HasClaim())
				continue;
			if (!slot.IsKIA())
				return false;
			casualty = true;
		}
		if (!casualty)
			return false;
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			if (GC_LobbyPlayerController.ResolvePlayingCharacter(players, id))
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool Update()
	{
		int now = m_Manager.GetPhaseElapsedSeconds();
		if (!m_Intel && now <= m_iLastSample)
			return false;
		if (now > m_iLastSample)
		{
			if (!AllParticipantsDead())
				m_iAllDeadSince = -1;
			else if (m_iAllDeadSince < 0)
				m_iAllDeadSince = now;
			else if (now - m_iAllDeadSince >= DRAW_GRACE_SECONDS)
				return EndMatch(GC_MissionResult.Build(3, m_aKeys), "All remaining combatants were killed. The mission is a draw.");
		}
		m_iLastSample = now;
		if (!m_bStarted)
		{
			if (!m_Terminal)
				PlaceTerminal();
			return false;
		}
		if (!m_bDownloaded)
		{
			array<GC_RuleCondition> changed = {};
			Sample(changed, false, now);
			foreach (int index, GC_RuleCondition check : m_aSides)
			{
				if (PassesCondition(check))
				{
					if (m_eMode == GC_EWookieeMode.CAPTURE)
						return Finish(m_aKeys[index], "The transmitter was captured.");
					m_bDownloaded = true;
					break;
				}
			}
		}

		// Replace the non-inventory prop only after capture. Recover a deleted
		// objective at the source, never duplicate a dropped or looted laptop.
		if (m_bDownloaded && !m_Intel)
		{
			m_Intel = Place(INTEL);
			if (m_Intel)
			{
				m_Grip = GC_WSIntelComponent.Cast(m_Intel.FindComponent(GC_WSIntelComponent));
				RemoveTerminal();
				Notify(string.Format("Intel ready. Carry the laptop in hand %1 m from the red building to win.", m_iExfilMetres));
			}
		}
		if (!m_Intel)
			return false;

		SCR_ChimeraCharacter carrier = SCR_ChimeraCharacter.Cast(IntelHolder());
		if (!carrier)
			return false;
		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(carrier.GetCharacterController());
		if (!controller || controller.IsDead() || controller.IsUnconscious()
			|| !m_Grip || !m_Grip.CheckGrip(controller) || vector.DistanceXZ(carrier.GetOrigin(), m_vCentre) < m_iExfilMetres)
			return false;
		PlayerManager players = GetGame().GetPlayerManager();
		int playerId = players.GetPlayerIdFromControlledEntity(carrier);
		if (playerId <= 0 || GC_LobbyPlayerController.ResolvePlayingCharacter(players, playerId) != carrier
			|| !m_aKeys.Contains(carrier.GetFactionKey()))
			return false;

		return Finish(carrier.GetFactionKey(), "The intel laptop was extracted.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Finish(string faction, string message)
	{
		array<string> factions = {faction};
		return EndMatch(GC_MissionResult.Build(1, factions), message);
	}

	//------------------------------------------------------------------------------------------------
	protected bool EndMatch(SCR_GameModeEndData data, string message)
	{
		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		if (!data || !mode || !mode.GetBoundaryAdmin())
			return false;
		return mode.GetBoundaryAdmin().StartMissionEnding(data, message, seconds: 0);
	}
}
