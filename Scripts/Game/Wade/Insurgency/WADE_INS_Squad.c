//! What a squad does once it stands.
enum WADE_INS_EOrder
{
	WALK, // Relaxed rounds between a few points
	HOLD, // Stays around one place
	HUNT // Goes for a place and searches it
}

//! Insurgency: a handful of insurgents. They appear one after another where no player sees it.
class WADE_INS_Squad
{
	protected static const float PATIENCE = 25; // Seconds of looking for a hidden spot before a merely distant one will do
	protected static const float DISTANT = 220;
	protected static const float DETOUR = 260; // How much farther out they appear when players already stand where they live
	protected static const float NEAR = 45; // How close a player must be before the last men think about giving up

	protected static const ref array<ResourceName> MEN = {
		"{68ECC6B7E9C0D56C}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Leader.et",
		"{F90DF5334C6AC12D}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Rifleman.et",
		"{09A80B5532EC9CE9}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Machinegunner.et",
		"{F90DF5334C6AC12D}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Rifleman.et",
		"{04C94AD18BA112E2}worlds/Wade/Insurgency/Prefabs/INS_Fighter_AT.et",
		"{F90DF5334C6AC12D}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Rifleman.et",
		"{9DEFCA8EB884C8A6}worlds/Wade/Insurgency/Prefabs/INS_Fighter_RPO.et",
		"{7990E3B3938DCC72}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Sapper.et",
		"{F5A0D3127B49D325}worlds/Wade/Insurgency/Prefabs/INS_Fighter_RPD.et",
		"{26C37E8966190185}worlds/Wade/Insurgency/Prefabs/INS_Fighter_Marksman.et"
	};

	protected WADE_INS_DirectorComponent m_Director;
	protected SCR_AIGroup m_Group;
	protected SCR_AIGroup m_Crew;
	protected ref array<IEntity> m_aMen = {};
	protected ref array<AIWaypoint> m_aWaypoints = {};
	protected vector m_vPlace;
	protected float m_fRadius;
	protected WADE_INS_EOrder m_eOrder;
	protected vector m_vTarget;
	protected int m_iWaiting;
	protected int m_iStart;
	protected int m_iKind;
	protected float m_fWaited;
	protected bool m_bGaveUp;
	protected bool m_bGone;

	//------------------------------------------------------------------------------------------------
	//! \param[in] place middle of the circle the men appear in
	//! \param[in] target where they hold, walk or attack
	void WADE_INS_Squad(WADE_INS_DirectorComponent director, int men, vector place, float radius, WADE_INS_EOrder order, vector target)
	{
		m_Director = director;
		m_iWaiting = men;
		m_iStart = men;
		m_vPlace = place;
		m_fRadius = radius;
		m_eOrder = order;
		m_vTarget = target;
		m_iKind = Math.RandomInt(1, MEN.Count());
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GetRifleman()
	{
		return MEN[1];
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName GetMan(int kind)
	{
		return MEN[kind];
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName GetGroupPrefab()
	{
		return WADE_INS_Prefabs.FIGHTER_GROUP;
	}

	//------------------------------------------------------------------------------------------------
	//! Taken out of the world because nobody was near, not beaten.
	bool IsGone()
	{
		return m_bGone;
	}

	//------------------------------------------------------------------------------------------------
	int CountWaiting()
	{
		return m_iWaiting;
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody who is left, also those still to appear and those lying unconscious.
	int CountLeft()
	{
		return m_iWaiting + m_aMen.Count();
	}

	//------------------------------------------------------------------------------------------------
	int CountFit()
	{
		int count;
		foreach (IEntity man : m_aMen)
		{
			if (WADE_INS_Tools.IsFit(man))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	int CountFitNear(vector place, float radius)
	{
		int count;
		foreach (IEntity man : m_aMen)
		{
			if (WADE_INS_Tools.IsFit(man) && vector.DistanceXZ(man.GetOrigin(), place) < radius)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPosition()
	{
		foreach (IEntity man : m_aMen)
		{
			if (WADE_INS_Tools.IsAlive(man))
				return man.GetOrigin();
		}

		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	//! Tries to add one man. The director calls this for one squad at a time.
	bool SpawnNext(float seconds)
	{
		if (m_iWaiting <= 0 || m_bGone)
			return false;

		if (!m_Group && !MakeGroup())
			return false;

		vector spot;
		if (!FindSpot(spot))
		{
			m_fWaited += seconds;
			return false;
		}

		int kind;
		if (!m_aMen.IsEmpty())
			kind = 1 + (m_iKind + m_iWaiting) % (MEN.Count() - 1);

		IEntity man = WADE_INS_Tools.SpawnAt(GetMan(kind), spot, Math.RandomFloat(0, 360));
		m_iWaiting--;
		if (!man)
			return false;

		m_Group.AddAIEntityToGroup(man);
		m_aMen.Insert(man);
		if (m_iWaiting == 0)
			GiveOrders();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The gunner of a vehicle counts as one of the squad, but doesn't get its orders: they would make him leave the gun.
	void Adopt(IEntity man)
	{
		if (!man)
			return;

		if (!m_Crew)
			m_Crew = SpawnGroup();

		if (m_Crew)
			m_Crew.AddAIEntityToGroup(man);

		m_aMen.Insert(man);
		m_iStart++;
	}

	//------------------------------------------------------------------------------------------------
	//! Counts somebody who came some other way and has his own orders.
	void Track(IEntity man)
	{
		if (!man)
			return;

		m_aMen.Insert(man);
		m_iStart++;
	}

	//------------------------------------------------------------------------------------------------
	protected bool MakeGroup()
	{
		m_Group = SpawnGroup();
		if (m_Group)
			return true;

		m_iWaiting = 0;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup SpawnGroup()
	{
		SCR_AIGroup.IgnoreSpawning(true);
		SCR_AIGroup group = SCR_AIGroup.Cast(WADE_INS_Tools.SpawnAt(GetGroupPrefab(), WADE_INS_Tools.Ground(m_vPlace), 0));
		SCR_AIGroup.IgnoreSpawning(false);
		if (group)
			group.SetDeleteWhenEmpty(false);

		return group;
	}

	//------------------------------------------------------------------------------------------------
	//! Later men appear near the first one, so an attack arrives together.
	protected bool FindSpot(out vector spot)
	{
		vector center = m_vPlace;
		float radius = m_fRadius;
		if (m_eOrder == WADE_INS_EOrder.HUNT && !m_aMen.IsEmpty())
		{
			center = m_aMen[0].GetOrigin();
			radius = 25;
		}
		else if (m_fWaited > PATIENCE)
		{
			radius += DETOUR;
		}

		for (int i = 0; i < 3; i++)
		{
			if (!Settle(WADE_INS_Tools.Scatter(center, radius), spot))
				continue;

			if (m_Director.GetPlayers().IsHidden(spot))
				return true;

			if (m_fWaited > PATIENCE && m_Director.GetPlayers().GetDistance(spot) > DISTANT)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Finds the nearest ground a man can stand on: not in water, not in a wall and not on a roof.
	protected bool Settle(vector place, out vector spot)
	{
		spot = place;
		AIPathfindingComponent paths = AIPathfindingComponent.Cast(m_Group.FindComponent(AIPathfindingComponent));
		if (!paths)
			return true;

		NavmeshWorldComponent navmesh = paths.GetNavmeshComponent();
		if (navmesh && !navmesh.IsTileLoaded(place))
		{
			if (!navmesh.IsTileRequested(place))
				navmesh.LoadTileIn(place);

			// The ground around here loads while the others look elsewhere.
			if (m_fWaited < PATIENCE)
				return false;

			return SCR_WorldTools.FindEmptyTerrainPosition(spot, place, 10, 0.6, 2);
		}

		if (!paths.GetClosestPositionOnNavmesh(place, "6 5 6", spot))
			return false;

		float ground = GetGame().GetWorld().GetSurfaceY(spot[0], spot[2]);
		return Math.AbsFloat(spot[1] - ground) < 1.5;
	}

	//------------------------------------------------------------------------------------------------
	//! Orders
	//------------------------------------------------------------------------------------------------
	protected AIWaypoint MakeWaypoint(ResourceName prefab, vector place, float radius)
	{
		AIWaypoint waypoint = AIWaypoint.Cast(WADE_INS_Tools.SpawnAt(prefab, WADE_INS_Tools.Ground(place), 0));
		if (!waypoint)
			return null;

		waypoint.SetCompletionRadius(radius);
		m_aWaypoints.Insert(waypoint);
		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveOrders()
	{
		if (!m_Group)
			return;

		if (m_eOrder == WADE_INS_EOrder.WALK)
		{
			GiveRounds();
			return;
		}

		ResourceName prefab = WADE_INS_Prefabs.DEFEND;
		float radius = Math.Clamp(m_fRadius * 0.6, 12, 45);
		if (m_eOrder == WADE_INS_EOrder.HUNT)
		{
			prefab = WADE_INS_Prefabs.SEARCH;
			radius = 60;
		}

		AIWaypoint waypoint = MakeWaypoint(prefab, m_vTarget, radius);
		if (waypoint)
			m_Group.AddWaypoint(waypoint);
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveRounds()
	{
		array<AIWaypoint> points = {};
		int count = Math.RandomIntInclusive(3, 5);
		float heading = Math.RandomFloat(0, 360);
		for (int i = 0; i < count; i++)
		{
			heading += 360 / count;
			vector spot;
			vector place = WADE_INS_Tools.Offset(m_vTarget, heading, m_fRadius * Math.RandomFloat(0.35, 1));
			if (!Settle(place, spot))
				spot = place;

			AIWaypoint point = MakeWaypoint(WADE_INS_Prefabs.PATROL, spot, 8);
			if (point)
				points.Insert(point);
		}

		AIWaypointCycle cycle = AIWaypointCycle.Cast(MakeWaypoint(WADE_INS_Prefabs.CYCLE, m_vTarget, 8));
		if (!cycle || points.IsEmpty())
			return;

		cycle.SetWaypoints(points);
		cycle.SetRerunCounter(-1);
		m_Group.AddWaypoint(cycle);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends an attack after the players when they have moved on.
	void Redirect(vector target)
	{
		if (m_eOrder != WADE_INS_EOrder.HUNT || m_iWaiting > 0 || vector.DistanceXZ(target, m_vTarget) < 120)
			return;

		m_vTarget = target;
		ClearOrders();
		GiveOrders();
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearOrders()
	{
		// The round trip comes after its stops, and has to go before them.
		for (int i = m_aWaypoints.Count() - 1; i >= 0; i--)
		{
			AIWaypoint waypoint = m_aWaypoints[i];
			if (!waypoint)
				continue;

			if (m_Group)
				m_Group.RemoveWaypoint(waypoint);

			SCR_EntityHelper.DeleteEntityAndChildren(waypoint);
		}

		m_aWaypoints.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		for (int i = m_aMen.Count() - 1; i >= 0; i--)
		{
			IEntity man = m_aMen[i];
			if (!WADE_INS_Tools.IsAlive(man))
			{
				m_aMen.RemoveOrdered(i);
				continue;
			}

			if (!WADE_INS_Cuffs.IsTied(man))
				continue;

			m_aMen.RemoveOrdered(i);
			m_Director.GetCustody().Add(man);
		}

		ThinkAboutGivingUp();
	}

	//------------------------------------------------------------------------------------------------
	//! The last man of a beaten squad sometimes puts his hands up. Decided once.
	protected void ThinkAboutGivingUp()
	{
		if (m_bGaveUp || m_iWaiting > 0 || m_iStart < 3 || CountFit() != 1)
			return;

		foreach (IEntity man : m_aMen)
		{
			if (!WADE_INS_Tools.IsFit(man) || m_Director.GetPlayers().GetDistance(man.GetOrigin()) > NEAR)
				continue;

			m_bGaveUp = true;
			if (!WADE_INS_Tools.Chance(m_Director.GetSettings().m_fSurrender))
				return;

			WADE_INS_Cuffs.Surrender(man);
			m_aMen.RemoveItem(man);
			m_Director.GetCustody().Add(man);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the living out of the world. The dead stay where they fell.
	void Remove()
	{
		m_bGone = true;
		m_iWaiting = 0;
		ClearOrders();
		foreach (IEntity man : m_aMen)
		{
			WADE_INS_Tools.Remove(man);
		}

		m_aMen.Clear();
		WADE_INS_Tools.Remove(m_Group);
		WADE_INS_Tools.Remove(m_Crew);
		m_Group = null;
		m_Crew = null;
	}
}
