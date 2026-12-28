//! One active waypoint per patrol. Only the server's existing objective tick advances it.
class TLP_DominationRoute
{
	AIGroup m_Group;
	IEntity m_Vehicle;
	TLP_DominationCrew m_Crew;
	bool m_bFoot;
	bool m_bLoiter;
	protected AIWaypoint m_Order;
	protected int m_iNext;
	protected int m_iDeadline;
	protected bool m_bOutside;
	protected float m_fAngle;

	//------------------------------------------------------------------------------------------------
	void TLP_DominationRoute(AIGroup group, TLP_DominationCrew crew, bool loiter)
	{
		m_Group = group;
		m_Crew = crew;
		if (crew)
			m_Vehicle = crew.m_Vehicle;
		m_bFoot = !crew;
		m_bLoiter = loiter;
		m_fAngle = Math.RandomFloat(0, Math.PI2);
	}

	//------------------------------------------------------------------------------------------------
	void Clear()
	{
		if (!m_Order)
			return;
		if (m_Group && m_Group.GetCurrentWaypoint() == m_Order)
			m_Group.RemoveWaypoint(m_Order);
		if (m_Order)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Order);
	}

	//------------------------------------------------------------------------------------------------
	void Update(TLP_DominationWave wave, int age)
	{
		if (age < m_iNext || !m_Group || m_Group.GetAgentsCount() == 0 || (!m_bFoot && !m_Vehicle))
			return;

		m_iNext = age + 5;
		if (m_Crew && m_Crew.m_bImmobile)
		{
			Clear();
			return;
		}
		if (age < 6 || (age >= 61 && age < 66))
		{
			if (m_Vehicle)
				PrintFormat("Domination | Patrol age=%1 loiter=%2 vehicle=%3 position=%4", age, m_bLoiter, m_Vehicle.GetPrefabData().GetPrefabName(), m_Vehicle.GetOrigin());
			else if (m_Group.GetLeaderAgent() && m_Group.GetLeaderAgent().GetControlledEntity())
				PrintFormat("Domination | Patrol age=%1 infantry=%2", age, m_Group.GetLeaderAgent().GetControlledEntity().GetOrigin());
		}
		if (m_Order)
		{
			if (age < m_iDeadline && m_Group.GetCurrentWaypoint() == m_Order)
				return;
			Clear();
			if (m_bLoiter && age < m_iDeadline)
			{
				m_iDeadline = 0;
				m_iNext = age + Math.RandomInt(45, 91);
				return;
			}
		}
		else if (m_Group.GetCurrentWaypoint())
			return;
		else if (m_bLoiter && m_iDeadline > 0)
		{
			m_iDeadline = 0;
			m_iNext = age + Math.RandomInt(45, 91);
			return;
		}

		for (int i; i < 18; i++)
		{
			float bearing = m_fAngle + Math.RandomFloat(0.4, 1.5) + i * 0.34;
			float distance = Math.RandomFloat(230, 685);
			float radius = 6;
			if (m_bFoot)
			{
				radius = 2;
				if (m_bOutside)
					distance = Math.RandomFloat(845, 1020);
			}

			vector point = wave.m_vCentre + Vector(Math.Cos(bearing), 0, Math.Sin(bearing)) * distance;
			point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			vector site;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(site, point, 22, radius, 5))
				continue;
			if (vector.DistanceXZ(site, wave.m_vCore) <= 1230 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), site))
				continue;
			if (!m_bFoot && (!wave.Level(site) || vector.DistanceXZ(site, m_Vehicle.GetOrigin()) < 125))
				continue;

			ResourceName prefab = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
			if (m_bFoot)
				prefab = "{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et";
			m_Order = AIWaypoint.Cast(wave.Spawn(prefab, site));
			if (!m_Order)
				return;

			m_Order.SetCompletionRadius(25);
			m_Group.AddWaypoint(m_Order);
			m_iDeadline = age + 210;
			m_fAngle = bearing;
			m_bOutside = !m_bOutside;
			return;
		}
	}
}
