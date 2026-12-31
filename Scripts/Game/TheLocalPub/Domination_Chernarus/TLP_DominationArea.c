[BaseContainerProps(), BaseContainerCustomStringTitleField("Domination - Select objective area")]
class TLP_DominationArea : GC_MissionScript
{
	protected GC_LobbyManager m_Manager;
	protected IEntity m_Core;
	protected ref array<IEntity> m_aAreas = {};
	protected ref array<GC_RadiusAreaEntity> m_aTriggers = {};
	protected ref array<IEntity> m_aCandidates = {};
	protected ref TLP_DominationPlacement m_Placement;
	protected IEntity m_Area;
	protected int m_iGarrison;
	protected int m_iRetries;
	protected int m_iReplacements;
	protected int m_iSearchAttempts;
	protected bool m_bRadioOffline;
	protected ref TLP_DominationWave m_Wave;
	protected ref TLP_DominationCleanup m_Cleanup = new TLP_DominationCleanup();
	protected static const int REQUIRED_PRESENCE = 55;
	protected static const float FIRST_AO_RADIUS = 5000;
	protected static const float AO_RADIUS = 800;
	protected static const float NEXT_AO_MIN_DISTANCE = AO_RADIUS + 2000;
	protected ref TLP_BunkerHud m_BunkerHud;
	protected vector m_vCentre;
	protected int m_iSecured;
	protected ref TLP_Chernodomi_SideObjectives m_Side;
	protected int m_iObjectiveCount = 3;
	protected int m_iDefenderCount = 110;
	protected int m_iCaptured;
	protected int m_iAge;
	protected static const ResourceName NEST = "{6EDAC82F356D1003}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomBunkerNest.et";

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !manager || m_Manager)
			return false;

		m_Core = GetGame().GetWorld().FindEntityByName("Blufor_Airfield_core");
		if (!m_Core)
			return false;

		for (int i = 1; i <= 58; i++)
		{
			IEntity area = GetGame().GetWorld().FindEntityByName("Area" + i.ToString());
			if (area)
				m_aAreas.Insert(area);
		}

		GC_LobbyParameterValue areas = manager.GC_ReadAdminParameter("dom_areas");
		if (areas)
			m_iObjectiveCount = Math.Clamp(areas.GetIntValue(), 1, 10);
		if (m_aAreas.Count() < m_iObjectiveCount)
			return false;

		m_Manager = manager;
		LockSettings();
		m_BunkerHud = new TLP_BunkerHud();
		NextArea();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Run once on the server at Briefing, before any placement attempts.
	protected void LockSettings()
	{
		GC_LobbyParameterValue population = m_Manager.GC_ReadAdminParameter("dom_ai");
		array<int> budgets = {75, 90, 110, 125, 150, 200};
		if (population && budgets.Contains(population.GetSelectionKey().ToInt()))
			m_iDefenderCount = population.GetSelectionKey().ToInt();

		array<int> hours = {4, 7, 12, 16, 20, 0};
		int hour = 12;
		GC_LobbyParameterValue timeChoice = m_Manager.GC_ReadAdminParameter("dom_time");
		if (timeChoice)
		{
			string key = timeChoice.GetSelectionKey();
			if (key == "random")
				hour = hours[Math.RandomInt(0, hours.Count())];
			else if (hours.Contains(key.ToInt()))
				hour = key.ToInt();
		}

		string preset = "Clear";
		GC_LobbyParameterValue weatherChoice = m_Manager.GC_ReadAdminParameter("dom_weather");
		if (weatherChoice)
			preset = weatherChoice.GetSelectionKey();
		if (preset == "random")
		{
			array<string> choices = {"Clear", "Cloudy", "Overcast", "Rainy"};
			preset = choices[Math.RandomInt(0, choices.Count())];
		}
		if (!population || !timeChoice || !weatherChoice)
			Print("Domination | Missing lobby parameters. Check the loaded world layer.", LogLevel.WARNING);

		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		TimeAndWeatherManagerEntity weather = world.GetTimeAndWeatherManager();
		if (!weather)
		{
			Print("Domination | Time and weather manager unavailable", LogLevel.ERROR);
			return;
		}
		if (!weather.SetHoursMinutesSeconds(hour, 0, 0))
			Print("Domination | Could not set start time", LogLevel.ERROR);
		if (weather.GetTransitionManager() && GC_WeatherAction.GetPresetNames(world).Contains(preset))
			weather.ForceWeatherTo(true, preset, 0);
		else
			PrintFormat("Domination | Weather preset unavailable: %1", preset, level: LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	// Use the same GC notification path as the framework's player message action.
	void NotifyAll(string message)
	{
		GC_AdminSession admin = GC_AdminSession.GetManager();
		if (!admin)
		{
			Print("Domination | GC notification service unavailable", LogLevel.ERROR);
			return;
		}
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		int messageId = admin.NextMessageId();
		foreach (int id : ids)
		{
			GC_LobbyPlayerController owner = GC_LobbyPlayerController.Cast(players.GetPlayerController(id));
			if (owner)
				owner.DeliverAdminMessage(messageId, 0, "Mission", GC_EAdminMessageAudience.ALL_PLAYERS, message, true, false, true, "Domination");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlaceNest(int index, vector site)
	{
		IEntity nest = m_Placement.SpawnBunker(NEST, index, site);
		if (!nest)
			return false;
		if (index < m_Wave.m_aNests.Count())
		{
			IEntity old = m_Wave.m_aNests[index];
			m_Wave.m_aNests[index] = nest;
			m_Wave.m_aProps.RemoveItem(old);
			if (old)
				SCR_EntityHelper.DeleteEntityAndChildren(old);
		}
		else
			m_Wave.m_aNests.Insert(nest);
		m_Wave.m_aProps.Insert(nest);
		m_Wave.m_aBunkers[index] = nest.GetOrigin();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Build()
	{
		if (!m_Wave.BuildTower())
			return false;
		for (int i; i < 3; i++)
		{
			if (!PlaceNest(i, m_Wave.m_aBunkers[i]))
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool BuildCapturePoints()
	{
		array<ResourceName> triggers = {
			"{6B372E9FA3905A01}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/TLP_Chernodomi_Bunker1.et",
			"{6B372E9FA3905A02}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/TLP_Chernodomi_Bunker2.et",
			"{6B372E9FA3905A03}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/TLP_Chernodomi_Bunker3.et"
		};
		for (int i; i < 3; i++)
		{
			IEntity nest = m_Wave.m_aNests[i];
			if (!nest)
				return false;
			if (!m_Wave.SetFlag(i, false))
				return false;
			IEntity spawned = m_Wave.Spawn(triggers[i], nest.GetOrigin());
			GC_RadiusAreaEntity trigger = GC_RadiusAreaEntity.Cast(spawned);
			if (!trigger || trigger.GetRadius() != 15)
			{
				if (spawned)
					SCR_EntityHelper.DeleteEntityAndChildren(spawned);
				return false;
			}
			m_aTriggers.Insert(trigger);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected GC_MapShapeComponent CurrentShape()
	{
		IEntity owner = GetGame().GetWorld().FindEntityByName("DomZone" + m_iSecured.ToString());
		if (!owner)
			return null;
		return GC_MapShapeComponent.Cast(owner.FindComponent(GC_MapShapeComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected bool Draw(bool secured)
	{
		int fill = 0x66FF0000;
		int edge = 0xCCFF0000;
		if (secured)
		{
			fill = 0x660060FF;
			edge = 0xCC0060FF;
		}
		GC_MapShapeComponent shape = CurrentShape();
		array<vector> points = {};
		for (int i; i < 96; i++)
		{
			float angle = Math.PI2 * i / 96;
			points.Insert(m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * AO_RADIUS);
		}
		return shape && shape.SetPolygon(points) && shape.SetStyle(edge, 1, false, true, fill) && shape.SetEnabled(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void NextArea()
	{
		if (!m_Manager || !m_Core || m_aAreas.IsEmpty())
			return;

		m_aCandidates.Copy(m_aAreas);
		if (m_Side)
		{
			for (int candidate = m_aCandidates.Count() - 1; candidate >= 0; candidate--)
			{
				if (!m_Side.AllowsMain(m_aCandidates[candidate].GetOrigin()))
					m_aCandidates.Remove(candidate);
			}
		}
		// Filter only this pass. Retries stay local until the first AO is secured.
		if (m_iSecured == 0)
		{
			vector airfield = m_Core.GetOrigin();
			for (int i = m_aCandidates.Count() - 1; i >= 0; i--)
			{
				if (vector.DistanceXZ(airfield, m_aCandidates[i].GetOrigin()) > FIRST_AO_RADIUS)
					m_aCandidates.Remove(i);
			}
		}
		ChooseCandidate();
	}

	//------------------------------------------------------------------------------------------------
	protected void ChooseCandidate()
	{
		if (!m_Manager || !m_Core || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
			return;

		// Only filter this pass. A later pass can reconsider sites once players move.
		if (m_iSecured > 0)
		{
			PlayerManager players = GetGame().GetPlayerManager();
			array<int> ids = {};
			players.GetPlayers(ids);
			foreach (int id : ids)
			{
				IEntity body = players.GetPlayerControlledEntity(id);
				if (!body)
					continue;
				vector position = body.GetOrigin();
				for (int i = m_aCandidates.Count() - 1; i >= 0; i--)
				{
					if (vector.DistanceXZ(position, m_aCandidates[i].GetOrigin()) < NEXT_AO_MIN_DISTANCE)
						m_aCandidates.Remove(i);
				}
			}
		}

		if (m_aCandidates.IsEmpty())
		{
			Print("Domination | No deployable settlement this pass. Retrying after cooldown.", LogLevel.WARNING);
			GetGame().GetCallqueue().CallLater(NextArea, 5000);
			return;
		}

		int pick = Math.RandomInt(0, m_aCandidates.Count());
		if (m_aCandidates.Count() > 1 && m_aCandidates[pick] == m_Area)
			pick = (pick + 1) % m_aCandidates.Count();
		m_Area = m_aCandidates[pick];
		m_aCandidates.Remove(pick);
		m_vCentre = m_Area.GetOrigin();
		m_Wave = new TLP_DominationWave();
		m_Wave.Configure(m_iDefenderCount);
		m_Wave.m_Cleanup = m_Cleanup;
		m_Wave.m_vCore = m_Core.GetOrigin();
		m_Wave.m_vCentre = m_vCentre;
		m_Placement = new TLP_DominationPlacement(m_Wave);
		PlanArea();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanArea()
	{
		if (!m_Manager || !m_Placement || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
			return;
		if (!m_Placement.Advance())
		{
			GetGame().GetCallqueue().CallLater(PlanArea, 1);
			return;
		}

		string failure = m_Placement.m_sFailure;
		if (!failure.IsEmpty())
		{
			// No entities exist yet. Try another settlement without a cleanup or a retry timer.
			GetGame().GetCallqueue().CallLater(ChooseCandidate, 1);
			return;
		}

		m_iRetries = 0;
		PlanPosts();
	}

	//------------------------------------------------------------------------------------------------
	// Reject unsuitable woodland before spawning vehicles, guards or checkpoint props.
	protected void PlanPosts()
	{
		if (!m_Manager || !m_Wave || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
			return;
		if (!m_Wave.PreparePosts())
		{
			GetGame().GetCallqueue().CallLater(PlanPosts, 1);
			return;
		}
		// Players may have moved during the asynchronous terrain and sentry searches.
		if (m_iSecured > 0 && !m_Wave.ClearOfPlayers(m_vCentre, NEXT_AO_MIN_DISTANCE))
		{
			GetGame().GetCallqueue().CallLater(ChooseCandidate, 1);
			return;
		}
		m_iCaptured = 0;
		m_iAge = 0;
		m_iGarrison = 0;
		m_iRetries = 0;
		m_iReplacements = 0;
		m_bRadioOffline = false;
		if (!Build())
		{
			Retry("objective prefab");
			return;
		}
		DeployGarrison();
	}

	//------------------------------------------------------------------------------------------------
	protected void ReplaceBunker()
	{
		if (!m_Manager || !m_Placement || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
			return;
		int corner = m_iGarrison - m_Wave.FleetSize();
		int started = System.GetTickCount();
		while (m_iSearchAttempts < 112)
		{
			m_iSearchAttempts++;
			vector site;
			if (m_Placement.Replacement(corner, site) && PlaceNest(corner, site))
			{
				m_iReplacements++;
				m_iRetries = 0;
				GetGame().GetCallqueue().CallLater(DeployGarrison, 1);
				return;
			}
			if (System.GetTickCount() - started >= 5)
			{
				GetGame().GetCallqueue().CallLater(ReplaceBunker, 1);
				return;
			}
		}
		Retry("no valid replacement for bunker " + (corner + 1).ToString());
	}

	//------------------------------------------------------------------------------------------------
	protected void DeployGarrison()
	{
		if (!m_Manager || !m_Wave || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
			return;
		if (!m_Wave.PrepareGarrison(m_iGarrison))
		{
			GetGame().GetCallqueue().CallLater(DeployGarrison, 1);
			return;
		}
		if (!m_Wave.Garrison(m_iGarrison))
		{
			m_iRetries++;
			if (m_iRetries < 4)
			{
				GetGame().GetCallqueue().CallLater(DeployGarrison, 1);
				return;
			}
			int firstGuard = m_Wave.FleetSize();
			if (m_iGarrison >= firstGuard && m_iGarrison < firstGuard + 3 && m_iReplacements < 3)
			{
				m_iSearchAttempts = 0;
				GetGame().GetCallqueue().CallLater(ReplaceBunker, 1);
				return;
			}
			if (!m_Wave.SkipOptional(m_iGarrison))
			{
				Retry("could not complete garrison stage " + m_iGarrison.ToString());
				return;
			}
		}
		if (m_iGarrison == m_Wave.FleetSize() + 2)
		{
			m_Placement = null;
			if (!BuildCapturePoints())
			{
				Retry("flag or capture trigger");
				return;
			}
		}
		m_iReplacements = 0;
		m_iRetries = 0;
		m_iGarrison++;
		if (m_Wave.m_iSpawned < m_iDefenderCount)
		{
			GetGame().GetCallqueue().CallLater(DeployGarrison, 1);
			return;
		}
		if (!m_Wave.m_iSquads || m_Wave.m_iSpawned != m_iDefenderCount || !m_Wave.Online())
		{
			Retry("incomplete garrison or tower");
			return;
		}

		// No marker or capture timer is visible while a garrison can still fail placement.
		for (int i; i < 4; i++)
		{
			if (!UpdateMarker(i, false))
			{
				Retry("objective icon registration");
				return;
			}
		}
		if (!Draw(false))
		{
			Retry("objective circle registration");
			return;
		}
		if (m_iSecured == 0)
		{
			m_Side = new TLP_Chernodomi_SideObjectives(this, m_Manager, m_Core, m_iDefenderCount);
			m_Side.MainReady(m_vCentre);
			PrintFormat("HVT TEST | First main AO at %1 difficulty=%2", m_vCentre, m_iDefenderCount);
		}
		if (m_iSecured > 0)
		{
			NotifyAll(string.Format("Objective %1 of %2 is marked on your map. Capture all three bunkers.", m_iSecured + 1, m_iObjectiveCount));
			if (!m_Side)
				m_Side = new TLP_Chernodomi_SideObjectives(this, m_Manager, m_Core, m_iDefenderCount);
			m_Side.MainReady(m_vCentre);
		}
		GetGame().GetCallqueue().CallLater(Tick, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	protected string MarkerName(int index)
	{
		if (index == 3)
			return string.Format("TLP_DomTower_%1", m_iSecured);
		return string.Format("TLP_DomBunker_%1_%2", m_iSecured, index + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected bool UpdateMarker(int index, bool held)
	{
		int color = 0xFFFF0000;
		if (held)
			color = 0xFF0060FF;

		string name = MarkerName(index);
		GC_BriefingMarker current = m_Manager.GetBriefingMarker(name);
		if (current && current.GetColor() == color)
			return true;
		vector location = m_Wave.m_vTower;
		string icon = "objective-marker";
		if (index < 3)
		{
			location = m_Wave.m_aBunkers[index];
			icon = "objective-marker-2";
		}

		GC_BriefingMarker marker = new GC_BriefingMarker();
		marker.Set(name, "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset",
			"{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset", icon,
			location, 0, false, 36, 0, "", null, SCR_EGameModeState.BRIEFING, false, true, color);
		if (!m_Manager.UpsertBriefingMarker(marker))
			return false;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveTriggers()
	{
		for (int i; i < m_aTriggers.Count(); i++)
			m_Manager.RemoveBriefingMarker(MarkerName(i));
		m_Manager.RemoveBriefingMarker(MarkerName(3));

		foreach (IEntity trigger : m_aTriggers)
		{
			if (!trigger)
				continue;
			SCR_EntityHelper.DeleteEntityAndChildren(trigger);
		}
		m_aTriggers.Clear();
		m_BunkerHud.Reset();
	}

	//------------------------------------------------------------------------------------------------
	protected void Retry(string reason)
	{
		PrintFormat("Domination | %1 failed: %2", m_Area.GetName(), reason, level: LogLevel.ERROR);
		GC_MapShapeComponent shape = CurrentShape();
		if (shape)
			shape.SetEnabled(false);
		RemoveTriggers();
		m_Wave.StandDown();
		m_Wave.Cleanup();
		GetGame().GetCallqueue().CallLater(ChooseCandidate, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanupWave(TLP_DominationWave wave)
	{
		wave.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		if (!m_Manager || !Replication.IsServer())
		{
			GetGame().GetCallqueue().Remove(Tick);
			return;
		}

		if (m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			if (m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
				GetGame().GetCallqueue().Remove(Tick);
			return;
		}

		m_iAge++;
		m_BunkerHud.Update(m_aTriggers, m_iAge);
		int defenders = m_Wave.SampleDefenders(m_iAge);

		int captured;
		for (int i = 1; i <= 3; i++)
		{
			bool held = m_BunkerHud.IsCaptured(i - 1);
			m_Wave.SetFlag(i - 1, held);
			UpdateMarker(i - 1, held);
			if (held)
				captured++;
		}
		// Both paths latch before processing any pending dispatch or mortar round.
		if (!m_bRadioOffline && (!m_Wave.Online() || captured == 3))
		{
			m_bRadioOffline = true;
			if (m_Wave.Online())
				NotifyAll("Tower captured. Enemy support cut off. Reach " + REQUIRED_PRESENCE.ToString() + "% coalition presence inside the zone.");
			else
				NotifyAll("Radio tower destroyed. Enemy reinforcements and mortar support cut off.");
		}
		else if (captured != m_iCaptured)
		{
			if (captured == 3)
				NotifyAll("All bunkers captured. Reach " + REQUIRED_PRESENCE.ToString() + "% coalition presence inside the zone.");
			else
				NotifyAll(string.Format("Bunkers captured: %1 of 3", captured));
		}
		m_iCaptured = captured;
		UpdateMarker(3, m_bRadioOffline);
		if (!m_bRadioOffline)
			m_Wave.Support(m_iAge);

		if (captured < 3)
			return;

		// Compare exact headcounts without rounding. An empty zone cannot be captured.
		int coalition = m_Wave.CountCoalition();
		if (coalition == 0 || coalition * 100 < REQUIRED_PRESENCE * (coalition + defenders))
			return;

		GetGame().GetCallqueue().Remove(Tick);
		if (!Draw(true))
			Print("Domination | Could not colour secured area", LogLevel.ERROR);
		RemoveTriggers();
		m_Wave.StandDown();
		GetGame().GetCallqueue().CallLater(CleanupWave, 300000, false, m_Wave);
		m_aAreas.RemoveItem(m_Area);
		m_iSecured++;
		if (m_Side)
			m_Side.MainSecured(m_iSecured == m_iObjectiveCount);
		if (m_iSecured == m_iObjectiveCount)
		{
			if (!m_Manager.CallFlag("DomVictory"))
				Print("Domination | GC rejected DomVictory", LogLevel.ERROR);
		}
		else
		{
			NotifyAll(string.Format("Area secured. %1 of %2 zones captured. Intelligence is identifying the next Russian stronghold.", m_iSecured, m_iObjectiveCount));
			GetGame().GetCallqueue().CallLater(NextArea, 1000);
		}
	}
}
