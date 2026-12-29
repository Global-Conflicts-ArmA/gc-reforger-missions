//! Short-lived search state. No entities or timers are created by the planner.
class TLP_DominationPlacement
{
	protected TLP_DominationWave m_Wave;
	protected ref array<BaseRoad> m_aRoads = {};
	protected ref array<vector> m_aPoints = {};
	protected float m_fBearing;
	protected bool m_bTowerFound;
	protected int m_iAttempt;
	protected int m_iLayout;
	protected int m_iCandidates;
	protected int m_iWet;
	protected int m_iSlope;
	protected int m_iRoad;
	protected int m_iMaterial;
	protected int m_iObstacle;
	protected int m_iTerrain;
	protected int m_iExcluded;
	string m_sFailure;

	//------------------------------------------------------------------------------------------------
	void TLP_DominationPlacement(TLP_DominationWave wave)
	{
		m_Wave = wave;
		m_fBearing = Math.RandomFloat(0, Math.PI2);
	}

	//------------------------------------------------------------------------------------------------
	//! Check full road segments, including narrow tracks whose vertices lie outside the footprint.
	protected bool ClearOfRoads(vector site, float radius)
	{
		ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld || !aiWorld.GetRoadNetworkManager())
			return false;

		m_aRoads.Clear();
		vector extent = Vector(radius + 24, 1000, radius + 24);
		aiWorld.GetRoadNetworkManager().GetRoadsInAABB(site - extent, site + extent, m_aRoads);
		foreach (BaseRoad road : m_aRoads)
		{
			if (!road)
				continue;
			float margin = radius + Math.Max(2, road.GetWidth() * 0.5) + 2;
			m_aPoints.Clear();
			road.GetPoints(m_aPoints);
			foreach (int i, vector point : m_aPoints)
			{
				if (vector.DistanceXZ(site, point) <= margin)
					return false;
				if (i == 0)
					continue;
				vector segment = point - m_aPoints[i - 1];
				segment[1] = 0;
				float lengthSq = vector.Dot(segment, segment);
				if (lengthSq < 0.001)
					continue;
				float t = Math.Clamp(vector.Dot(site - m_aPoints[i - 1], segment) / lengthSq, 0, 1);
				if (vector.DistanceXZ(site, m_aPoints[i - 1] + segment * t) <= margin)
					return false;
			}
		}
		return true;
	}


	//------------------------------------------------------------------------------------------------
	bool ClearSite(vector site, int radius, float height)
	{
		BaseWorld world = GetGame().GetWorld();
		if (site[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, site))
		{
			m_iWet++;
			return false;
		}
		if (!m_Wave.Level(site))
		{
			m_iSlope++;
			return false;
		}
		if (!ClearOfRoads(site, radius * Math.Sqrt(2)))
		{
			m_iRoad++;
			return false;
		}

		// Include low walls on the downhill edge. Terrain itself is checked separately.
		TraceBox box = new TraceBox();
		box.Start = site;
		box.Mins = Vector(-radius, -1, -radius);
		box.Maxs = Vector(radius, height, radius);
		box.Flags = TraceFlags.ENTS;
		box.LayerMask = EPhysicsLayerDefs.Projectile;
		if (world.TracePosition(box, null) < 0 || box.TraceEnt)
		{
			m_iObstacle++;
			return false;
		}

		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.OCEAN;
		for (int x = -radius; x <= radius; x += 2)
		{
			for (int z = -radius; z <= radius; z += 2)
			{
				vector ground = site + Vector(x, 0, z);
				ground[1] = world.GetSurfaceY(ground[0], ground[2]);
				if (ground[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, ground))
				{
					m_iWet++;
					return false;
				}
				if (Math.AbsFloat(ground[1] - site[1]) > 0.9)
				{
					m_iSlope++;
					return false;
				}

				ray.Start = ground + vector.Up * 1.5;
				ray.End = ground - vector.Up;
				if (world.TraceMove(ray, null) >= 1)
				{
					m_iTerrain++;
					return false;
				}
				string material = ray.TraceMaterial;
				material.ToLower();
				if (material.Contains("road") || material.Contains("path") || material.Contains("trail") || material.Contains("asphalt"))
				{
					m_iMaterial++;
					return false;
				}
			}
		}

		// Keep the stock rock and cylinder tests at this exact site, without a second local search.
		vector checked;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(checked, site, radius, radius - 1, height))
		{
			m_iObstacle++;
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected vector Candidate(float angle, float distance)
	{
		vector site = m_Wave.m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * distance;
		site[1] = GetGame().GetWorld().GetSurfaceY(site[0], site[2]);
		m_iCandidates++;
		return site;
	}

	//------------------------------------------------------------------------------------------------
	protected void SearchTower()
	{
		// A golden-angle spiral keeps the tower as close to the town centre as possible.
		vector site = Candidate(m_fBearing + m_iAttempt * 2.399963, 12 * Math.Sqrt(m_iAttempt));
		m_iAttempt++;
		if (vector.DistanceXZ(site, m_Wave.m_vCore) <= 1150)
			m_iExcluded++;
		else if (ClearSite(site, 6, 40))
		{
			m_Wave.m_vTower = site;
			m_bTowerFound = true;
			m_iAttempt = 0;
		}
		if (!m_bTowerFound && m_iAttempt >= 225)
			m_sFailure = "tower";
	}

	//------------------------------------------------------------------------------------------------
	//! Keep a replacement in the original corner, with the same full footprint checks.
	bool Replacement(int corner, out vector site)
	{
		float angle = m_fBearing + corner * Math.PI2 / 3 + Math.RandomFloat(-0.32, 0.32);
		site = Candidate(angle, Math.RandomFloat(180, 460));
		if (vector.DistanceXZ(site, m_Wave.m_vTower) < 50 || !m_Wave.ClearOfPlayers(site, 187))
			return false;
		return ClearSite(site, 8, 5);
	}

	//------------------------------------------------------------------------------------------------
	protected void SearchBunker()
	{
		int corner = m_Wave.m_aBunkers.Count();
		float angle = m_fBearing + corner * Math.PI2 / 3 + Math.RandomFloat(-0.32, 0.32);
		float distance = Math.RandomFloat(200, 350);
		if (m_iAttempt >= 32)
			distance = Math.RandomFloat(180, 460);
		vector site = Candidate(angle, distance);
		m_iAttempt++;
		if (vector.DistanceXZ(site, m_Wave.m_vCentre) > 800 || vector.DistanceXZ(site, m_Wave.m_vTower) < 50)
			m_iExcluded++;
		else if (ClearSite(site, 8, 5))
		{
			m_Wave.m_aBunkers.Insert(site);
			m_iAttempt = 0;
			return;
		}

		if (m_iAttempt < 112)
			return;
		m_iLayout++;
		if (m_iLayout >= 4)
		{
			m_sFailure = string.Format("bunker %1", corner + 1);
			return;
		}
		m_Wave.m_aBunkers.Clear();
		m_fBearing += Math.PI2 / 12;
		m_iAttempt = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! False means resume on the next frame. A single native query can exceed the time budget.
	bool Advance()
	{
		int started = System.GetTickCount();
		for (int i; i < 96; i++)
		{
			if (!m_bTowerFound)
				SearchTower();
			else
				SearchBunker();
			if (!m_sFailure.IsEmpty() || m_Wave.m_aBunkers.Count() == 3)
				return true;
			if (System.GetTickCount() - started >= 5)
				break;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	string Summary()
	{
		return string.Format("samples=%1 water=%2 slope=%3 road=%4 path=%5 obstacle=%6 noGround=%7 exclusion=%8",
			m_iCandidates, m_iWet, m_iSlope, m_iRoad, m_iMaterial, m_iObstacle, m_iTerrain, m_iExcluded);
	}
}
