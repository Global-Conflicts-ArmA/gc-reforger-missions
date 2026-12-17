[ComponentEditorProps(category: "GC Missions/Wookiee School", description: "Three-way building download on Everon")]
class GC_WookieeSchoolComponentClass : GC_LobbySetupGateComponentClass
{
}

class GC_WookieeSchoolComponent : GC_LobbySetupGateComponent
{
	protected static const string SPAWN_MARKER = "WS_Spawn";
	protected static const int FRIENDLY_FORCES = 2;
	protected static const int SETUP_SECONDS = 300;
	protected static const ResourceName SETUP_PREFAB = "{6A4D831C2E5079B3}Prefabs/Logic/Mission/SetupZone.et";

	protected GC_LobbyManager m_Lobby;
	protected ref GC_WookieeDeployment m_Current;
	protected ref GC_WookieeSearch m_Search;
	protected ref GC_WookieeMatch m_Match;
	protected int m_iRequester;
	protected string m_sIdentity;
	protected int m_iRoll;

	//------------------------------------------------------------------------------------------------
	static GC_WookieeSchoolComponent Active()
	{
		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		if (!mode || !GC_LobbyManager.GetManager())
			return null;
		return GC_WookieeSchoolComponent.Cast(mode.FindComponent(GC_WookieeSchoolComponent));
	}

	//------------------------------------------------------------------------------------------------
	static int SideIndex(string key)
	{
		switch (key)
		{
			case "US": return 0;
			case "USSR": return 1;
			case "FIA": return 2;
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	bool IsStaging()
	{
		GC_LobbyManager lobby = GC_LobbyManager.GetManager();
		if (!lobby || lobby.GetOwner() != GetOwner())
			return false;
		SCR_EGameModeState phase = lobby.GetLobbyPhase();
		return phase == SCR_EGameModeState.PREGAME || phase == SCR_EGameModeState.SLOTTING || phase == SCR_EGameModeState.BRIEFING;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsLobbySetupReady()
	{
		return m_Current && !m_Search;
	}

	//------------------------------------------------------------------------------------------------
	EntitySpawnParams SpawnFor(SCR_AIGroup group, int member)
	{
		if (!m_Current)
			return null;
		return m_Current.SpawnFor(group, member);
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode() || !Replication.IsServer() || Active() != this)
			return;
		m_Lobby = GC_LobbyManager.GetManager();
		m_Lobby.m_OnScenarioParametersChanged.Insert(OnParameters);
		m_Lobby.m_OnPlayerAffiliationChanged.Insert(SendSpawnMarker);
		BeginSearch();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAuthority()
	{
		return Replication.IsServer() && Active() == this && m_Lobby && m_Lobby == GC_LobbyManager.GetManager();
	}

	//------------------------------------------------------------------------------------------------
	string RequestReroll(int id, bool hasArguments)
	{
		if (!IsAuthority() || !m_Lobby.AuthorizeAdminAction(id, "school-reroll", "Everon"))
			return "Log in as an administrator to reroll.";
		if (hasArguments || !IsStaging() || m_Search)
		{
			GC_AdminActionLogger.Log(id, "school-reroll", "Everon", "rejected-arguments-phase-or-busy");
			return "Use /reroll without arguments before Match, after setup finishes.";
		}
		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(id);
		if (id <= 0 || !GetGame().GetPlayerManager().IsPlayerConnected(id) || identity.IsEmpty())
		{
			GC_AdminActionLogger.Log(id, "school-reroll", "Everon", "rejected-unresolved-requester");
			return "Cannot resolve administrator identity.";
		}
		m_iRequester = id;
		m_sIdentity = identity;
		GC_AdminActionLogger.Log(id, "school-reroll", "Everon", "queued");
		BeginSearch();
		return "Finding a new building and three starting areas. Your roles will stay assigned.";
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginSearch()
	{
		m_Search = new GC_WookieeSearch(GetOwner().GetWorld(), m_Current);
		GetGame().GetCallqueue().CallLater(Advance, 100, false);
	}

	//------------------------------------------------------------------------------------------------
	protected bool SameRequester()
	{
		return m_iRequester > 0 && GetGame().GetPlayerManager().IsPlayerConnected(m_iRequester)
			&& !m_sIdentity.IsEmpty() && SCR_PlayerIdentityUtils.GetPlayerIdentityId(m_iRequester) == m_sIdentity;
	}

	//------------------------------------------------------------------------------------------------
	protected void Advance()
	{
		if (!m_Search)
			return;
		if (!IsAuthority() || !IsStaging())
		{
			Finish("cancelled-phase", "The match has already started.");
			return;
		}

		GC_WookieeDeployment proposal;
		if (!m_Search.Step(proposal))
		{
			GetGame().GetCallqueue().CallLater(Advance, 1, false);
			return;
		}
		if (m_iRequester > 0 && (!SameRequester() || !m_Lobby.AuthorizeAdminAction(m_iRequester, "school-reroll", "publish")))
		{
			Finish("cancelled-authorization", "Reroll cancelled. Administrator login changed.");
			return;
		}
		if (!proposal)
		{
			Finish("no-safe-starts", "No safe combination found. The previous deployment is unchanged. Try /reroll again.");
			return;
		}
		if (!Publish(proposal))
		{
			Finish("failed-publish", "The roster or map could not be updated. Try /reroll again.");
			return;
		}
		Finish("succeeded", "The new objective and all three starts are ready.");
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish(string outcome, string message)
	{
		m_Search = null;
		if (m_iRequester > 0)
		{
			string context = string.Format("Everon roll %1", m_iRoll);
			if (m_Current && outcome == "succeeded")
			{
				int nearest = int.MAX;
				int farthest;
				foreach (vector start : m_Current.m_aPositions)
				{
					int range = Math.Round(vector.DistanceXZ(m_Current.m_vTarget, start));
					nearest = Math.Min(nearest, range);
					farthest = Math.Max(farthest, range);
				}
				context += string.Format(" tile=%1 starts=%2 distance=%3-%4m", m_Current.m_iCell, m_Current.m_aPositions.Count(), nearest, farthest);
			}
			GC_AdminActionLogger.Log(m_iRequester, "school-reroll", context, outcome);
			if (IsAuthority() && SameRequester())
			{
				GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(m_iRequester));
				if (controller)
					controller.GC_SchoolReply(message);
			}
		}
		else if (!m_Current)
			Print("Wookiee School | Initial deployment failed. Use /reroll to retry.", LogLevel.ERROR);
		m_iRequester = 0;
		m_sIdentity = "";
	}

	//------------------------------------------------------------------------------------------------
	protected GC_MapShapeComponent FindMapShape(string name)
	{
		IEntity shape = GetOwner().GetWorld().FindEntityByName(name);
		if (!shape)
			return null;
		return GC_MapShapeComponent.Cast(shape.FindComponent(GC_MapShapeComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected bool Draw(GC_WookieeDeployment plan)
	{
		GC_MapShapeComponent boundary = FindMapShape("WS_SearchArea");
		GC_MapShapeComponent building = FindMapShape("WS_Building");
		if (!boundary || !building)
			return false;
		if (!plan)
		{
			boundary.SetEnabled(false);
			building.SetEnabled(false);
			return true;
		}

		GC_BriefingMarker marker = new GC_BriefingMarker();
		marker.Set("WS_Intercept", "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset",
			"{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset", "circle-2", plan.m_vTarget,
			0, true, 36, 20, "Transmitter", null, SCR_EGameModeState.PREGAME, false, true, Color.RED);
		return boundary.SetPolygon(plan.m_aBoundary) && building.SetPolygon(plan.m_aFootprint)
			&& boundary.SetEnabled(true) && building.SetEnabled(true) && m_Lobby.UpsertBriefingMarker(marker);
	}

	//------------------------------------------------------------------------------------------------
	//! The shared prefab stays at the world origin. Lobby sends the camp bounds only to enrolled players.
	protected bool ConfigureSetup(GC_WookieeDeployment plan)
	{
		BaseWorld world = GetOwner().GetWorld();
		array<string> factions = {"US", "USSR", "FIA"};
		foreach (string key : factions)
		{
			string name = "WS_Setup_" + key;
			GC_SetupZoneEntity zone = GC_SetupZoneEntity.Cast(world.FindEntityByName(name));
			if (!zone)
			{
				Resource prefab = Resource.Load(SETUP_PREFAB);
				if (!prefab || !prefab.IsValid())
					return false;
				zone = GC_SetupZoneEntity.Cast(GetGame().SpawnEntityPrefab(prefab, world));
				if (!zone)
					return false;
				zone.SetName(name);
			}

			array<string> audience = {key};
			if (!zone.Configure(plan.CampBounds(SideIndex(key)), audience, SETUP_SECONDS, GC_ESetupBehavior.HARD, 20, true))
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Publish(GC_WookieeDeployment plan)
	{
		// Briefing characters are staged by Lobby before possession. Validate the entire
		// roster and every existing body before touching markers or moving anyone.
		array<BaseGameEntity> bodies = {};
		array<ref EntitySpawnParams> moves = {};
		set<string> teams = new set<string>();
		foreach (SCR_AIGroup group : m_Lobby.GetRegisteredGroups())
		{
			if (!group || !group.GetName().StartsWith("WS_"))
				continue;
			array<ref GC_Slot> slots = m_Lobby.GetSlotsForGroup(group);
			if (!slots || slots.Count() != 3)
				return false;
			teams.Insert(group.GetName());
			foreach (GC_Slot slot : slots)
			{
				EntitySpawnParams destination = plan.SpawnFor(group, slot.GetGroupSlotIndex());
				if (!destination)
					return false;
				if (!slot.GetEntity() || slot.GetAdminSpawnPoint())
					continue;
				BaseGameEntity body = BaseGameEntity.Cast(slot.GetEntity());
				if (!body || GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(body) > 0)
					return false;
				bodies.Insert(body);
				moves.Insert(destination);
			}
		}
		if (teams.Count() != 15)
			return false;
		if (!ConfigureSetup(plan) || !Draw(plan))
		{
			if (m_Current)
				ConfigureSetup(m_Current);
			Draw(m_Current);
			return false;
		}

		m_Current = plan;
		m_iRoll++;
		foreach (int index, BaseGameEntity staged : bodies)
		{
			vector previous = staged.GetOrigin();
			staged.Teleport(moves[index].Transform);
			RplComponent replication = staged.GetRplComponent();
			if (replication)
				replication.ForceNodeMovement(previous);
		}
		OnParameters(0);
		RefreshSpawnMarkers();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshSpawnMarkers()
	{
		if (!m_Lobby.IsPrivateBriefingPhase())
			return;
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
			SendSpawnMarker(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Use Lobby's owner-only snapshot. Never publish the three camps to the shared map.
	protected void SendSpawnMarker(int playerId)
	{
		if (!IsAuthority() || !m_Current || !m_Lobby.IsPrivateBriefingPhase())
			return;
		array<ref GC_Briefing> pages = {};
		array<ref GC_BriefingMarker> markers = {};
		Faction faction = m_Lobby.GetPlayerFaction(playerId);
		if (faction)
		{
			string key = faction.GetFactionKey();
			int side = SideIndex(key);
			if (side >= 0)
			{
				array<string> audience = {key};
				GC_BriefingMarker marker = new GC_BriefingMarker();
				marker.Set(SPAWN_MARKER, "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset",
					"{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset", "flag", m_Current.CampCentre(side),
					0, false, 56, 0, key + " spawn", audience, SCR_EGameModeState.BRIEFING, false, true, faction.GetFactionColor().PackToInt());
				marker.SetListedFactionAudience(false);
				markers.Insert(marker);
			}
		}
		// An empty update clears the previous location when a player loses their faction.
		m_Lobby.SetPrivateBriefingForPlayer(playerId, pages, markers);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnParameters(int revision)
	{
		if (!IsAuthority() || !IsStaging() || !m_Current)
			return;
		int minutes = GC_WookieeMatch.RoundMinutes(m_Lobby);
		int download = GC_WookieeMatch.DownloadMinutes(m_Lobby);
		string text = string.Format("Deployment %1. The round lasts %2 minutes. Capturing the transmitter from neutral takes %3 minutes. An admin sets both times for all three factions. They lock when Match starts.", m_iRoll, minutes, download);
		text += string.Format("\n\nThe first %1 minutes of the round are setup. Move freely inside your spawn area. Crossing the boundary returns you inside. Combat unlocks when the countdown ends.", SETUP_SECONDS / 60);
		array<string> roles = {"Spotter", "Sniper", "Security"};
		array<string> enabled = {};
		foreach (string role : roles)
		{
			string key = role;
			key.ToLower();
			GC_LobbyParameterValue gear = m_Lobby.GC_ReadAdminParameter("gear_" + key);
			if (gear && gear.GetBoolValue())
				enabled.Insert(role);
		}
		if (!enabled.IsEmpty())
			text += "\n\nDuring setup, open Inventory to pick gear. Click an item to take it or return it to your personal list. Ground drops and trading are locked during selection. Available to " + string.Join(", ", enabled, true) + ".";
		else
			text += "\n\nRole loadouts are disabled.";
		text += "\n\n";
		text += "Admins can use /reroll before Match to replace the target and all three starts without clearing roles.";
		m_Lobby.SetBriefing(4, "Round settings", text, null, SCR_EGameModeState.PREGAME);
	}

	//------------------------------------------------------------------------------------------------
	//! The same link resolves against each viewer's private marker, including after a reroll.
	protected void UpdateSpawnLink()
	{
		GC_Briefing page = m_Lobby.GetBriefing(FRIENDLY_FORCES);
		if (!page)
			return;

		string link = string.Format("<p><marker name=\"%1\"><color rgba=\"100,190,255,255\"><b>Deployment</b></color></marker></p>", SPAWN_MARKER);
		link += string.Format("<p>Open your <b>Inventory</b> during the %1-minute setup countdown to change your loadout. Check Round settings to see which roles can make changes.</p>", SETUP_SECONDS / 60);
		string content = page.GetContent();
		content.Replace(link, "");
		if (m_Lobby.IsPrivateBriefingPhase())
			content = link + content;

		if (content != page.GetContent())
			m_Lobby.SetBriefing(page.GetOrder(), page.GetTitle(), content, page.GetFactionKeys(), page.GetShowAtGameModeState(),
				page.IsGameModeStateInverted(), page.IsVisible(), page.GetAudience(), page.GetIcon(), page.GetIconName());
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStateChanged(SCR_EGameModeState state)
	{
		super.OnGameStateChanged(state);
		if (!IsAuthority())
			return;
		if (state == SCR_EGameModeState.BRIEFING || state == SCR_EGameModeState.GAME)
			RefreshSpawnMarkers();
		UpdateSpawnLink();

		if (state == SCR_EGameModeState.GAME && !m_Match && m_Current)
		{
			if (m_Search)
				Finish("cancelled-phase", "Match started with the previous deployment.");
			m_Match = new GC_WookieeMatch(GetOwner().GetWorld(), m_Lobby);
			if (!m_Match.Start(m_Current))
			{
				Print("Wookiee School | Cannot register transmitter area control.", LogLevel.ERROR);
				return;
			}
			GetGame().GetCallqueue().CallLater(Tick, 250, true);
		}
		else if (state == SCR_EGameModeState.POSTGAME)
			GetGame().GetCallqueue().Remove(Tick);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		if (!IsAuthority() || !m_Match || m_Lobby.GetLobbyPhase() != SCR_EGameModeState.GAME || m_Match.Update())
			GetGame().GetCallqueue().Remove(Tick);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameEnd()
	{
		GetGame().GetCallqueue().Remove(Advance);
		GetGame().GetCallqueue().Remove(Tick);
		if (m_Lobby)
		{
			m_Lobby.m_OnScenarioParametersChanged.Remove(OnParameters);
			m_Lobby.m_OnPlayerAffiliationChanged.Remove(SendSpawnMarker);
		}
		if (m_Search)
			Finish("cancelled-exit", "Mission ended.");
		super.OnGameEnd();
	}
}
