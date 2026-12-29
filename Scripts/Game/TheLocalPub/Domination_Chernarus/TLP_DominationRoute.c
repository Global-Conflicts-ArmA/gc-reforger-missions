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
	protected float m_fCircuit = -1;
	protected vector m_vDestination;
	protected float m_fClosest;
	protected int m_iLastAdvance;

	//------------------------------------------------------------------------------------------------
	void TLP_DominationRoute(AIGroup group, TLP_DominationCrew crew, bool loiter, float circuit = -1)
	{
		m_Group = group;
		m_Crew = crew;
		if (crew)
			m_Vehicle = crew.m_Vehicle;
		m_bFoot = !crew;
		m_bLoiter = loiter;
		m_fCircuit = circuit;
		m_fAngle = Math.RandomFloat(0, Math.PI2);
	}

	// Yaw zero points north. Search inward around blocked stretches of shoreline.
	protected static bool FootPoint(TLP_DominationWave wave, vector seed, float search, out vector site)
	{
		BaseWorld world = GetGame().GetWorld();
		seed[1] = world.GetSurfaceY(seed[0], seed[2]);
		if (!SCR_WorldTools.FindEmptyTerrainPosition(site, seed, search, 1, 4))
			return false;
		return site[1] > 0 && vector.DistanceXZ(site, wave.m_vCentre) <= 798
			&& vector.DistanceXZ(site, wave.m_vCore) > 1190 && !ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, site);
	}

	static bool CircuitStart(TLP_DominationWave wave, float heading, array<vector> pair, out float bearing)
	{
		float sign = 1;
		if (Math.RandomInt(0, 2) == 0)
			sign = -1;
		for (int i; i < 40; i++)
		{
			float offset = Math.Floor((i + 1) / 2.0) * 3;
			if (i % 2 == 1)
				offset = -offset;
			bearing = heading + sign * offset;
			if (bearing < 0)
				bearing += 360;
			float radius = Math.RandomFloat(750, 784);
			if (i > 24)
				radius = Math.RandomFloat(655, 745);
			vector first, second;
			if (!FootPoint(wave, wave.m_vCentre + vector.FromYaw(bearing) * radius, 10, first))
				continue;
			if (!FootPoint(wave, first + vector.FromYaw(bearing - 90) * 5, 2, second))
				continue;
			if (vector.DistanceXZ(first, second) < 2 || !wave.ClearOfPlayers(first, 190) || !wave.ClearOfPlayers(second, 190))
				continue;
			pair.Insert(first);
			pair.Insert(second);
			PrintFormat("Domination | Clockwise patrol start=%1 bearing=%2 pair=%3 and %4", heading, bearing, first, second);
			return true;
		}
		return false;
	}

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

		// Replace just before arrival so the group never waits at a patrol waypoint.
		for (int i; i < 24; i++)
		{
			float heading = m_fCircuit + 12 * (1 + Math.Floor(i / 4.0));
			int band = i % 4;
			float radius = 782 - band * 55;
			vector site;
			if (!FootPoint(wave, wave.m_vCentre + vector.FromYaw(heading) * radius, 12, site))
				continue;
			AIWaypoint next = AIWaypoint.Cast(wave.Spawn("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et", site));
			if (!next)
				return;
			next.SetCompletionRadius(6);
			Clear();
			m_Order = next;
			m_Group.AddWaypoint(next);
			m_fCircuit = heading;
			if (m_fCircuit >= 360)
				m_fCircuit -= 360;
			m_vDestination = site;
			m_fClosest = vector.DistanceXZ(position, site);
			m_iLastAdvance = age;
			PrintFormat("Domination | Clockwise patrol age=%1 from=%2 heading=%3 target=%4", age, position, m_fCircuit, site);
			return;
		}
		m_iNext = age + 5;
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

		if (m_fCircuit >= 0)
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
