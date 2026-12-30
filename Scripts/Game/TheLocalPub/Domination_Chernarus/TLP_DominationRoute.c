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
	protected int m_iCircuit = -1;
	protected int m_iDirection = 1;
	protected int m_iStart;
	protected vector m_vDestination;
	protected float m_fClosest;
	protected int m_iLastAdvance;

	//------------------------------------------------------------------------------------------------
	void TLP_DominationRoute(AIGroup group, TLP_DominationCrew crew, bool loiter, int circuit = -1)
	{
		m_Group = group;
		m_Crew = crew;
		if (crew)
			m_Vehicle = crew.m_Vehicle;
		m_bFoot = !crew;
		m_bLoiter = loiter;
		m_iCircuit = circuit;
		m_iStart = circuit;
		m_fAngle = Math.RandomFloat(0, Math.PI2);
	}

	//------------------------------------------------------------------------------------------------
	protected void Circuit(TLP_DominationWave wave, int age)
	{
		AIAgent leader = m_Group.GetLeaderAgent();
		if (!leader || !leader.GetControlledEntity())
			return;
		IEntity unit = leader.GetControlledEntity();
		vector position = unit.GetOrigin();
		if (m_Order && m_Group.GetCurrentWaypoint() == m_Order)
		{
			float distance = vector.DistanceXZ(position, m_vDestination);
			if (distance < m_fClosest - 3)
			{
				m_fClosest = distance;
				m_iLastAdvance = age;
			}
			// Leave combat behaviour to the group AI. Do not skip a leg while engaged.
			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(unit.FindComponent(SCR_AICombatComponent));
			if (combat && combat.GetCurrentTarget())
			{
				m_iLastAdvance = age;
				return;
			}
			if (distance > 16 && age - m_iLastAdvance < 60)
				return;
		}
		else if (m_Group.GetCurrentWaypoint())
			return;

		// Keep each pair's cursor independent. Commit it only once the replacement order exists.
		int index = wave.m_Perimeter.Next(m_iCircuit, m_iDirection);
		vector site = wave.m_Perimeter.Site(index);
		AIWaypoint next = AIWaypoint.Cast(wave.Spawn("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et", site));
		if (!next)
		{
			m_iNext = age + 5;
			return;
		}
		next.SetCompletionRadius(6);
		Clear();
		m_Order = next;
		m_Group.AddWaypoint(next);
		if (index == m_iCircuit - m_iDirection)
			m_iDirection = -m_iDirection;
		m_iCircuit = index;
		m_vDestination = site;
		m_fClosest = vector.DistanceXZ(position, site);
		m_iLastAdvance = age;
		PrintFormat("Domination | Perimeter age=%1 start=%2 node=%3 from=%4 target=%5", age, m_iStart, index, position, site);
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

		if (m_iCircuit >= 0)
		{
			Circuit(wave, age);
			return;
		}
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
