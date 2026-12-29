[BaseContainerProps(), BaseContainerCustomStringTitleField("Domination - Select objective area")]
class TLP_DominationArea : GC_MissionScript
{
	protected GC_LobbyManager m_Manager;
	protected IEntity m_Framework;
	protected IEntity m_Core;
	protected ref array<IEntity> m_aAreas = {};
	protected ref array<IEntity> m_aTriggers = {};
	protected ref array<IEntity> m_aCandidates = {};
	protected ref TLP_DominationPlacement m_Placement;
	protected IEntity m_Area;
	protected int m_iStarted;
	protected int m_iAttempts;
	protected int m_iGarrison;
	protected int m_iRetries;
	protected int m_iReplacements;
	protected int m_iSearchAttempts;
	protected bool m_bRadioOffline;
	protected ref TLP_DominationWave m_Wave;
	protected ref TLP_BunkerHud m_BunkerHud;
	protected vector m_vCentre;
	protected int m_iSecured;
	protected int m_iCaptured;
	protected int m_iAge;
	protected bool m_bWaitingForMatch;
	protected static const ResourceName NEST = "{6EDAC82F356D1003}worlds/TheLocalPub/Domination_Chernarus/Prefabs/DomBunkerNest.et";

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !manager || m_Manager)
			return false;

		m_Framework = GetGame().GetWorld().FindEntityByName("DomFramework");
		m_Core = GetGame().GetWorld().FindEntityByName("Blufor_Airfield_core");
		if (!m_Framework || !m_Core)
			return false;

		for (int i = 1; i <= 58; i++)
		{
			IEntity area = GetGame().GetWorld().FindEntityByName("Area" + i.ToString());
			if (area)
				m_aAreas.Insert(area);
		}

		if (m_aAreas.Count() < 4)
			return false;

		m_Manager = manager;
		m_BunkerHud = new TLP_BunkerHud();
		NextArea();
		return true;
	}

	// Call the optional framework only in this mission, without linking other GC worlds to TILW.
	//------------------------------------------------------------------------------------------------
	protected void Flag(string key, bool value)
	{
		GetGame().GetScriptModule().Call(m_Framework, "AdjustMissionFlag", false, null, key, value, true, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void NotifyAll(string message)
	{
		array<string> recipients = {};
		GetGame().GetScriptModule().Call(m_Framework, "ShowGlobalHint", false, null, "Domination", message, 8, recipients, false);
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlaceNest(int index, vector site)
	{
		vector direction = site - m_vCentre;
		IEntity nest = m_Wave.Spawn(NEST, site, Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG);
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
			"{6B372E9FA3905A01}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Bunker1.et",
			"{6B372E9FA3905A02}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Bunker2.et",
			"{6B372E9FA3905A03}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Bunker3.et"
		};
		for (int i; i < 3; i++)
		{
			IEntity nest = m_Wave.m_aNests[i];
			if (!nest)
				return false;
			if (!m_Wave.SetFlag(i, false))
				return false;
			Flag("DomBunker" + (i + 1).ToString(), false);
			IEntity trigger = m_Wave.Spawn(triggers[i], nest.GetOrigin());
			if (!trigger)
				return false;
			// Consume TILW's pending activation before disabling the briefing trigger.
			GetGame().GetScriptModule().Call(trigger, "Eval", false, null);
			m_aTriggers.Insert(trigger);
			if (!GetGame().GetScriptModule().Call(trigger, "SetActive", false, null, false))
				return false;
			PrintFormat("Domination | Bunker %1 at %2", i + 1, trigger.GetOrigin());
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
			points.Insert(m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * 800);
		}
		return shape && shape.SetPolygon(points) && shape.SetStyle(edge, 1, false, true, fill) && shape.SetEnabled(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void NextArea()
	{
		if (!m_Manager || !m_Framework || !m_Core || m_aAreas.IsEmpty())
			return;

		m_iStarted = System.GetTickCount();
		m_iAttempts = 0;
		m_aCandidates.Copy(m_aAreas);
		ChooseCandidate();
	}

	//------------------------------------------------------------------------------------------------
	protected void ChooseCandidate()
	{
		if (!m_Manager || !m_Core || m_Manager.GetLobbyPhase() == SCR_EGameModeState.POSTGAME)
			return;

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
		m_iAttempts++;
		m_vCentre = m_Area.GetOrigin();
		m_Wave = new TLP_DominationWave();
		m_Wave.m_vCore = m_Core.GetOrigin();
		m_Wave.m_vCentre = m_vCentre;
		m_Placement = new TLP_DominationPlacement(m_Wave);
		PrintFormat("Domination | Selected %1 at %2 attempt=%3", m_Area.GetName(), m_vCentre, m_iAttempts);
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
		PrintFormat("Domination | %1 placement %2 %3", m_Area.GetName(), failure, m_Placement.Summary());
		if (!failure.IsEmpty())
		{
			// No entities exist yet. Try another settlement without a cleanup or a retry timer.
			GetGame().GetCallqueue().CallLater(ChooseCandidate, 1);
			return;
		}

		m_iCaptured = 0;
		m_iAge = 0;
		m_iGarrison = 0;
		m_iRetries = 0;
		m_iReplacements = 0;
		m_bWaitingForMatch = true;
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
		int corner = m_iGarrison - 5;
		int started = System.GetTickCount();
		while (m_iSearchAttempts < 112)
		{
			m_iSearchAttempts++;
			vector site;
			if (m_Placement.Replacement(corner, site) && PlaceNest(corner, site))
			{
				m_iReplacements++;
				m_iRetries = 0;
				PrintFormat("Domination | Bunker %1 replacement %2 at %3", corner + 1, m_iReplacements, site);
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
			if (m_iGarrison >= 5 && m_iGarrison < 8 && m_iReplacements < 3)
			{
				m_iSearchAttempts = 0;
				GetGame().GetCallqueue().CallLater(ReplaceBunker, 1);
				return;
			}
			if (m_iGarrison >= 5)
			{
				Retry("could not complete garrison stage " + m_iGarrison.ToString());
				return;
			}
			// Retain the existing infantry fallback if a vehicle mod cannot supply a working crew.
			PrintFormat("Domination | Replacing unavailable vehicle stage %1 with infantry", m_iGarrison, level: LogLevel.WARNING);
		}
		if (m_iGarrison == 7)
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
		if (m_Wave.m_iSpawned < TLP_DominationWave.DEFENDERS)
		{
			GetGame().GetCallqueue().CallLater(DeployGarrison, 1);
			return;
		}
		if (!m_Wave.m_iSquads || m_Wave.m_iSpawned != TLP_DominationWave.DEFENDERS || !m_Wave.Online())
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
		PrintFormat("Domination | %1 deployed and marked after %2 ms: %3 squads, %4 vehicles, %5 defenders", m_Area.GetName(), System.GetTickCount() - m_iStarted, m_Wave.m_iSquads, m_Wave.m_iVehicles, m_Wave.m_iSpawned);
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
		PrintFormat("Domination | Marker %1 blue=%2 at %3", name, held, location);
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
			GameSystem registry = GameSystem.Cast(GetGame().GetWorld().FindSystem("TILW_TriggerSystem".ToType()));
			if (registry)
				GetGame().GetScriptModule().Call(registry, "RemoveTrigger", false, null, trigger);
			SCR_EntityHelper.DeleteEntityAndChildren(trigger);
		}
		m_aTriggers.Clear();
		m_BunkerHud.Update(m_aTriggers);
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
		if (!m_Manager || !m_Framework || !Replication.IsServer())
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

		if (m_bWaitingForMatch)
		{
			m_bWaitingForMatch = false;
			foreach (IEntity trigger : m_aTriggers)
			{
				// Activate, then sample an empty trigger to start its clock at Match.
				GetGame().GetScriptModule().Call(trigger, "SetActive", false, null, true);
				GetGame().GetScriptModule().Call(trigger, "Eval", false, null);
				GetGame().GetScriptModule().Call(trigger, "Eval", false, null);
			}
		}

		m_iAge++;
		m_BunkerHud.Update(m_aTriggers);
		int defenders = m_Wave.SampleDefenders(m_iAge);

		int captured;
		for (int i = 1; i <= 3; i++)
		{
			bool held = false;
			GetGame().GetScriptModule().Call(m_Framework, "IsMissionFlag", false, held, "DomBunker" + i.ToString());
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
				NotifyAll("Tower captured. Enemy support cut off. Reach 80% coalition presence inside the zone.");
			else
				NotifyAll("Radio tower destroyed. Enemy reinforcements and mortar support cut off.");
		}
		else if (captured != m_iCaptured)
		{
			if (captured == 3)
				NotifyAll("All bunkers captured. Reach 80% coalition presence inside the zone.");
			else
				NotifyAll(string.Format("Bunkers captured: %1 of 3", captured));
		}
		m_iCaptured = captured;
		UpdateMarker(3, m_bRadioOffline);
		if (!m_bRadioOffline)
			m_Wave.Support(m_iAge);

		if (captured < 3)
			return;

		// COAL / (COAL + defenders) >= 80%. An empty zone cannot be captured.
		int coalition = m_Wave.CountCoalition();
		if (m_iAge % 15 == 0)
			PrintFormat("Domination | Zone presence COAL=%1 enemy=%2", coalition, defenders);
		if (coalition == 0 || coalition < 4 * defenders)
			return;

		GetGame().GetCallqueue().Remove(Tick);
		if (!Draw(true))
			Print("Domination | Could not colour secured area", LogLevel.ERROR);
		RemoveTriggers();
		m_Wave.StandDown();
		GetGame().GetCallqueue().CallLater(CleanupWave, 300000, false, m_Wave);
		m_aAreas.RemoveItem(m_Area);
		m_iSecured++;
		PrintFormat("Domination | Secured %1 of 4 with %2 COAL and %3 defenders inside the zone", m_iSecured, coalition, defenders);
		if (m_iSecured == 4)
			Flag("DomVictory", true);
		else
		{
			NotifyAll(string.Format("Area secured. %1 of 4 zones captured.", m_iSecured));
			GetGame().GetCallqueue().CallLater(NextArea, 1000);
		}
	}
}
