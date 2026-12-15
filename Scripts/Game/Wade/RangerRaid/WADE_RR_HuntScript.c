//! Ranger Raid: turns named AI groups into hunters. Every refresh each group gets a fresh
//! Search and Destroy waypoint on the nearest living enemy player within reach, with some
//! scatter so the AI searches the area rather than homing onto a single soldier.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid hunt (search and destroy)")]
class WADE_RR_HuntScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Names of the AI groups that hunt. Groups that do not exist yet are picked up on later refreshes.")]
	ref array<string> m_aGroups;

	[Attribute("RHS_USAF", UIWidgets.EditBox, "Faction whose players are hunted.")]
	string m_sTargetFaction;

	[Attribute("{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et", UIWidgets.ResourceNamePicker, "Search and Destroy waypoint prefab created for each group.", "et")]
	ResourceName m_sWaypointPrefab;

	[Attribute("", UIWidgets.EditBox, "Named fallback waypoint used while no enemy player is within reach. Empty keeps current orders.")]
	string m_sFallbackWaypoint;

	[Attribute("1200", UIWidgets.EditBox, "Only players this close to a group are hunted, in metres.", params: "100 5000")]
	float m_fReach;

	[Attribute("60", UIWidgets.EditBox, "Random scatter applied to the search point, in metres.", params: "0 500")]
	float m_fScatter;

	[Attribute("45", UIWidgets.EditBox, "Seconds between order refreshes.", params: "10 600")]
	float m_fRefreshSeconds;

	[Attribute("40", UIWidgets.EditBox, "Skip a refresh when the new search point is within this distance of the current one, in metres.", params: "0 500")]
	float m_fMinShift;

	[Attribute("0", UIWidgets.EditBox, "Stop this far short of the target, on the line from the group, in metres. Use for vehicles that should fight from range.", params: "0 1000")]
	float m_fStandoff;

	[Attribute("0", UIWidgets.CheckBox, "Leave each group alone until it has finished its current waypoints, then start hunting. Use for vehicles that first drive to a position.")]
	bool m_bStartWhenIdle;

	protected ref map<string, IEntity> m_mWaypoints = new map<string, IEntity>();
	protected ref set<string> m_sStarted = new set<string>();
	protected GC_LobbyManager m_Manager;

	// Several hunt scripts can run at once (one per QRF direction), so each instance keeps its own loop.
	protected static ref array<ref WADE_RR_HuntScript> s_aRunning;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aGroups && !m_aGroups.IsEmpty() && !m_sWaypointPrefab.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;

		if (!s_aRunning)
			s_aRunning = {};
		if (m_Manager == manager && s_aRunning.Contains(this))
			return true;

		m_Manager = manager;
		s_aRunning.Insert(this);
		Refresh();
		GetGame().GetCallqueue().CallLater(Refresh, m_fRefreshSeconds * 1000, true);
		PrintFormat("WADE_RR | Hunt active for %1 groups", m_aGroups.Count());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Refresh);
		foreach (string name, IEntity waypoint : m_mWaypoints)
		{
			if (waypoint)
				SCR_EntityHelper.DeleteEntityAndChildren(waypoint);
		}
		m_mWaypoints.Clear();
		m_Manager = null;
		if (s_aRunning)
			s_aRunning.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	protected void Refresh()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		array<vector> targets = {};
		CollectTargets(targets);

		BaseWorld world = GetGame().GetWorld();
		foreach (string groupName : m_aGroups)
		{
			SCR_AIGroup group = SCR_AIGroup.Cast(world.FindEntityByName(groupName));
			if (!group || group.GetAgentsCount() == 0)
				continue;

			if (m_bStartWhenIdle && !m_sStarted.Contains(groupName))
			{
				if (group.GetCurrentWaypoint() && !InCombat(group))
					continue;
				m_sStarted.Insert(groupName);
			}

			vector leaderPos = GroupPosition(group);
			vector best;
			float bestDistance = m_fReach;
			bool found;
			foreach (vector target : targets)
			{
				float distance = vector.DistanceXZ(leaderPos, target);
				if (distance < bestDistance)
				{
					bestDistance = distance;
					best = target;
					found = true;
				}
			}

			if (found)
				OrderSearch(groupName, group, Scatter(Standoff(leaderPos, best)));
			else
				OrderFallback(groupName, group);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectTargets(notnull array<vector> targets)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (!character || !character.GetFaction() || character.GetFaction().GetFactionKey() != m_sTargetFaction)
				continue;

			SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(character);
			if (damage && damage.GetState() == EDamageState.DESTROYED)
				continue;

			targets.Insert(character.GetOrigin());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector GroupPosition(SCR_AIGroup group)
	{
		AIAgent leader = group.GetLeaderAgent();
		if (leader && leader.GetControlledEntity())
			return leader.GetControlledEntity().GetOrigin();
		return group.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	protected vector Scatter(vector target)
	{
		if (m_fScatter <= 0)
			return target;
		float angle = Math.RandomFloat(0, Math.PI2);
		float radius = Math.RandomFloat(0, m_fScatter);
		vector point = target + Vector(Math.Cos(angle) * radius, 0, Math.Sin(angle) * radius);
		point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
		return point;
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderSearch(string groupName, SCR_AIGroup group, vector point, bool force = false)
	{
		IEntity current = m_mWaypoints.Get(groupName);
		if (!force && current && group.GetCurrentWaypoint() && vector.DistanceXZ(current.GetOrigin(), point) < m_fMinShift)
			return;

		Resource resource = Resource.Load(m_sWaypointPrefab);
		if (!resource || !resource.IsValid())
			return;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		parameters.Transform[3] = point;
		AIWaypoint waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters));
		if (!waypoint)
			return;

		ReplaceOrders(group, waypoint);
		if (current)
			SCR_EntityHelper.DeleteEntityAndChildren(current);
		m_mWaypoints.Set(groupName, waypoint);
	}

	//------------------------------------------------------------------------------------------------
	//! No enemy in reach: keep searching around the fallback point with a fresh order each refresh,
	//! so the group never runs out of orders and stands idle.
	protected void OrderFallback(string groupName, SCR_AIGroup group)
	{
		if (m_sFallbackWaypoint.IsEmpty())
			return;
		IEntity fallback = GetGame().GetWorld().FindEntityByName(m_sFallbackWaypoint);
		if (!fallback)
			return;
		if (group.GetCurrentWaypoint() && m_mWaypoints.Contains(groupName))
			return;
		OrderSearch(groupName, group, Scatter(fallback.GetOrigin()), true);
	}

	//------------------------------------------------------------------------------------------------
	protected vector Standoff(vector from, vector target)
	{
		if (m_fStandoff <= 0)
			return target;
		vector offset = from - target;
		offset[1] = 0;
		float distance = offset.Length();
		if (distance <= m_fStandoff)
			return from;
		return target + offset * (m_fStandoff / distance);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReplaceOrders(SCR_AIGroup group, AIWaypoint waypoint)
	{
		array<AIWaypoint> previous = {};
		group.GetWaypoints(previous);
		foreach (AIWaypoint old : previous)
		{
			// Keep boarding orders so a squad still in its vehicle dismounts before it hunts.
			if (SCR_BoardingWaypoint.Cast(old))
				continue;
			group.RemoveWaypoint(old);
		}
		group.AddWaypoint(waypoint);
	}

	//------------------------------------------------------------------------------------------------
	//! True when the group has switched to autonomous combat movement.
	protected bool InCombat(AIGroup group)
	{
		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
		return info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS;
	}
}
