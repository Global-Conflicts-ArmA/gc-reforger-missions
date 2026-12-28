class TLP_DominationWave
{
	ref array<IEntity> m_aUnits = {};
	ref array<IEntity> m_aObjects = {};
	ref set<int> m_Dead = new set<int>();
	ref set<int> m_Withdrawn = new set<int>();
	protected ref map<int, int> m_OutsideSince = new map<int, int>();
	protected static const int WITHDRAWAL_SECONDS = 300;

	//------------------------------------------------------------------------------------------------
	//! Indices stay stable after the engine removes a corpse. Leaving the zone is not a kill.
	void RecordDeath(notnull SCR_InstigatorContextData context)
	{
		IEntity victim = context.GetVictimEntity();
		if (!victim)
			return;
		int index = m_aUnits.Find(victim);
		if (index >= 0 && !m_Withdrawn.Contains(index))
			m_Dead.Insert(index);
	}

	//------------------------------------------------------------------------------------------------
	void SampleDefenders(vector centre, int age)
	{
		foreach (int index, IEntity unit : m_aUnits)
		{
			if (!unit || m_Dead.Contains(index) || m_Withdrawn.Contains(index))
				continue;
			SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(unit);
			if (damage && damage.GetState() == EDamageState.DESTROYED)
			{
				m_Dead.Insert(index);
				continue;
			}

			if (vector.DistanceXZ(unit.GetOrigin(), centre) <= 800)
			{
				m_OutsideSince.Remove(index);
				continue;
			}

			int since;
			if (!m_OutsideSince.Find(index, since))
				m_OutsideSince.Set(index, age);
			else if (age - since >= WITHDRAWAL_SECONDS)
			{
				m_Withdrawn.Insert(index);
				if (RemoveDefender(unit))
					m_OutsideSince.Remove(index);
				else
					m_Withdrawn.RemoveItem(index);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool RemoveDefender(IEntity unit)
	{
		if (!unit || EntityUtils.IsPlayer(unit))
			return false;

		// Direct deletion bypasses TILW's OnDeath character deregistration.
		GameSystem system = GameSystem.Cast(GetGame().GetWorld().FindSystem("TILW_TriggerSystem".ToType()));
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(unit);
		if (system && character)
		{
			if (!GetGame().GetScriptModule().Call(system, "RemoveCharacter", false, null, character))
				return false;
		}
		SCR_EntityHelper.DeleteEntityAndChildren(unit);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Cleanup()
	{
		foreach (IEntity unit : m_aUnits)
		{
			RemoveDefender(unit);
		}

		foreach (IEntity obj : m_aObjects)
		{
			if (obj)
				SCR_EntityHelper.DeleteEntityAndChildren(obj);
		}
	}
}

[BaseContainerProps(), BaseContainerCustomStringTitleField("Domination - Select objective area")]
class TLP_DominationArea : GC_MissionScript
{
	protected GC_LobbyManager m_Manager;
	protected IEntity m_Framework;
	protected IEntity m_Core;
	protected ref array<IEntity> m_aAreas = {};
	protected ref array<IEntity> m_aTriggers = {};
	protected ref array<SCR_AIGroup> m_aGroups = {};
	protected ref TLP_DominationWave m_Wave;
	protected ref TLP_BunkerHud m_BunkerHud;
	protected vector m_vCentre;
	protected int m_iSecured;
	protected int m_iCaptured;
	protected int m_iAge;
	protected static const ResourceName NEST = "{19CECA49FB1BA25C}Prefabs/Structures/Bulding/Military/fortified_nest_big_ep1.et";
	protected static const ResourceName SQUAD = "{35AE837C9A63A3C7}Prefabs/Groups/OPFOR/Russia/2000s/Motor Rifles 2008/Group_AFRF_MSV_2008_RifleSquad.et";
	protected static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !manager || m_Manager)
			return false;

		m_Framework = GetGame().GetWorld().FindEntityByName("DomFramework");
		m_Core = GetGame().GetWorld().FindEntityByName("Airfield_core");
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
	protected IEntity Spawn(ResourceName prefab, vector point, float yaw = 0)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(yaw, 0, 0), params.Transform);
		params.Transform[3] = point;
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindSite(float bearing, bool bunker, out vector site)
	{
		for (int attempt; attempt < 60; attempt++)
		{
			float angle = bearing + Math.RandomFloat(-0.32, 0.32);
			float radius = Math.RandomFloat(200, 350);
			float clearance = 7;
			if (!bunker)
			{
				angle = Math.RandomFloat(0, Math.PI2);
				radius = Math.RandomFloat(90, 680);
				clearance = 3;
			}

			vector point = m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * radius;
			point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			if (!SCR_WorldTools.FindEmptyTerrainPosition(site, point, 24, clearance, 4))
				continue;

			if (site[1] <= 0 || vector.DistanceXZ(site, m_vCentre) > 720)
				continue;

			if (!bunker)
			{
				// Keep a formation margin on both sides of the permitted spawn footprint.
				if (vector.DistanceXZ(site, m_Core.GetOrigin()) > 1230)
					return true;
				continue;
			}

			bool level = true;
			for (int j; j < 8; j++)
			{
				float a = j * Math.PI2 / 8;
				float y = GetGame().GetWorld().GetSurfaceY(site[0] + Math.Cos(a) * 6, site[2] + Math.Sin(a) * 6);
				if (Math.AbsFloat(y - site[1]) > 0.85)
					level = false;
			}
			if (level)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Build()
	{
		array<ResourceName> triggers = {
			"{6B372E9FA3905A01}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Bunker1.et",
			"{6B372E9FA3905A02}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Bunker2.et",
			"{6B372E9FA3905A03}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Bunker3.et"
		};
		array<vector> sites = {};
		for (int layout; layout < 5; layout++)
		{
			sites.Clear();
			float bearing = Math.RandomFloat(0, Math.PI2);
			for (int corner; corner < 3; corner++)
			{
				vector site;
				if (!FindSite(bearing + corner * Math.PI2 / 3, true, site))
					break;
				sites.Insert(site);
			}
			if (sites.Count() == 3)
				break;
		}
		if (sites.Count() != 3)
			return false;

		for (int i; i < 3; i++)
		{
			vector direction = sites[i] - m_vCentre;
			IEntity nest = Spawn(NEST, sites[i], Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG);
			if (!nest)
				return false;
			m_Wave.m_aObjects.Insert(nest);
			sites[i] = nest.GetOrigin();
			Flag("DomBunker" + (i + 1).ToString(), false);
			IEntity trigger = Spawn(triggers[i], nest.GetOrigin());
			if (!trigger)
				return false;
			// Prime activation and the timer with an empty sample. TILW otherwise counts
			// server uptime as the first delta if a player is already inside.
			GetGame().GetScriptModule().Call(trigger, "Eval", false, null);
			GetGame().GetScriptModule().Call(trigger, "Eval", false, null);
			m_aTriggers.Insert(trigger);
			PrintFormat("Domination | Bunker %1 at %2", i + 1, trigger.GetOrigin());
		}

		for (int squadIndex; squadIndex < 6; squadIndex++)
		{
			vector start;
			if (!FindSite(0, false, start))
				continue;
			SCR_AIGroup group = SCR_AIGroup.Cast(Spawn(SQUAD, start));
			if (!group)
				continue;
			m_aGroups.Insert(group);
			m_Wave.m_aObjects.Insert(group);
			AIWaypoint order = AIWaypoint.Cast(Spawn(DEFEND, sites[squadIndex % 3]));
			if (order)
			{
				m_Wave.m_aObjects.Insert(order);
				group.AddWaypoint(order);
			}
		}
		return !m_aGroups.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected void Draw(bool secured)
	{
		int fill = 0x66FF0000;
		int edge = 0xCCFF0000;
		if (secured)
		{
			fill = 0x660060FF;
			edge = 0xCC0060FF;
		}
		IEntity owner = GetGame().GetWorld().FindEntityByName("DomZone" + m_iSecured.ToString());
		if (!owner)
			return;
		GC_MapShapeComponent shape = GC_MapShapeComponent.Cast(owner.FindComponent(GC_MapShapeComponent));
		array<vector> points = {};
		for (int i; i < 96; i++)
		{
			float angle = Math.PI2 * i / 96;
			points.Insert(m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * 800);
		}
		if (!shape || !shape.SetPolygon(points) || !shape.SetStyle(edge, 1, false, true, fill) || !shape.SetEnabled(true))
			Print("Domination | Map shape registration failed", LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected void NextArea()
	{
		if (!m_Manager || !m_Framework || !m_Core || m_aAreas.IsEmpty())
			return;

		int pick = Math.RandomInt(0, m_aAreas.Count());
		IEntity area = m_aAreas[pick];
		m_vCentre = area.GetOrigin();
		m_Wave = new TLP_DominationWave();
		m_iCaptured = 0;
		m_iAge = 0;
		m_aGroups.Clear();
		PrintFormat("Domination | Selected %1 at %2", area.GetName(), m_vCentre);
		if (!Build())
		{
			Retry();
			return;
		}

		m_aAreas.Remove(pick);
		Draw(false);
		for (int i; i < m_aTriggers.Count(); i++)
			UpdateMarker(i, false);
		GC_LobbyGameMode.GetGameMode().GetOnControllableDestroyed().Insert(m_Wave.RecordDeath);
		GetGame().GetCallqueue().CallLater(Tick, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	protected string MarkerName(int index)
	{
		return string.Format("TLP_DomBunker_%1_%2", m_iSecured, index + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateMarker(int index, bool held)
	{
		int color = 0xFFFF0000;
		if (held)
			color = 0xFF0060FF;

		string name = MarkerName(index);
		GC_BriefingMarker current = m_Manager.GetBriefingMarker(name);
		if (current && current.GetColor() == color)
			return;
		if (!m_aTriggers[index])
			return;

		GC_BriefingMarker marker = new GC_BriefingMarker();
		marker.Set(name, "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset",
			"{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset", "objective-marker-2",
			m_aTriggers[index].GetOrigin(), 0, false, 36, 0, "", null, SCR_EGameModeState.GAME, false, true, color);
		if (!m_Manager.UpsertBriefingMarker(marker))
			PrintFormat("Domination | Failed to register %1", name, level: LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveTriggers()
	{
		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		if (mode)
			mode.GetOnControllableDestroyed().Remove(m_Wave.RecordDeath);
		for (int i; i < m_aTriggers.Count(); i++)
			m_Manager.RemoveBriefingMarker(MarkerName(i));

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
	protected void Retry()
	{
		Print("Domination | Deployment failed, retrying", LogLevel.ERROR);
		RemoveTriggers();
		m_Wave.Cleanup();
		GetGame().GetCallqueue().CallLater(NextArea, 3000);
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

		m_iAge++;
		m_BunkerHud.Update(m_aTriggers);
		if (m_iAge <= 20)
		{
			foreach (SCR_AIGroup group : m_aGroups)
			{
				if (!group)
					continue;
				array<AIAgent> agents = {};
				group.GetAgents(agents);
				foreach (AIAgent agent : agents)
				{
					if (!agent)
						continue;
					IEntity unit = agent.GetControlledEntity();
					if (unit && !m_Wave.m_aUnits.Contains(unit))
						m_Wave.m_aUnits.Insert(unit);
				}
			}
			m_Wave.SampleDefenders(m_vCentre, m_iAge);
			if (m_iAge == 20)
			{
				PrintFormat("Domination | %1 squads, %2 defenders", m_aGroups.Count(), m_Wave.m_aUnits.Count());
				if (m_Wave.m_aUnits.IsEmpty())
				{
					GetGame().GetCallqueue().Remove(Tick);
					Retry();
				}
			}
			return;
		}

		int captured;
		for (int i = 1; i <= 3; i++)
		{
			bool held = false;
			GetGame().GetScriptModule().Call(m_Framework, "IsMissionFlag", false, held, "DomBunker" + i.ToString());
			UpdateMarker(i - 1, held);
			if (held)
				captured++;
		}
		m_Wave.SampleDefenders(m_vCentre, m_iAge);
		if (captured != m_iCaptured)
		{
			m_iCaptured = captured;
			if (captured == 3)
				NotifyAll("Area occupied. Clear the remaining Russian defenders.");
			else
				NotifyAll(string.Format("Bunkers captured: %1 of 3", captured));
			return;
		}
		if (captured < 3)
			return;

		int remaining = m_Wave.m_aUnits.Count() - m_Wave.m_Dead.Count() - m_Wave.m_Withdrawn.Count();
		if (m_Wave.m_aUnits.IsEmpty() || remaining * 5 > m_Wave.m_aUnits.Count())
			return;

		GetGame().GetCallqueue().Remove(Tick);
		Draw(true);
		RemoveTriggers();
		GetGame().GetCallqueue().CallLater(CleanupWave, 300000, false, m_Wave);
		m_iSecured++;
		PrintFormat("Domination | Secured %1 of 4 with %2 remaining, %3 killed, %4 withdrawn", m_iSecured, remaining, m_Wave.m_Dead.Count(), m_Wave.m_Withdrawn.Count());
		if (m_iSecured == 4)
			Flag("DomVictory", true);
		else
		{
			NotifyAll(string.Format("Area secured. %1 of 4 zones captured.", m_iSecured));
			GetGame().GetCallqueue().CallLater(NextArea, 1000);
		}
	}
}
