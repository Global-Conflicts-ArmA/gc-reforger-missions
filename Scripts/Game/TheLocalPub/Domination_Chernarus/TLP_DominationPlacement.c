//! Short-lived search state. No entities or timers are created by the planner.
class TLP_DominationPlacement
{
	protected TLP_DominationWave m_Wave;
	protected ref array<BaseRoad> m_aRoads = {};
	protected ref array<vector> m_aPoints = {};
	protected float m_fBearing;
	protected bool m_bTowerFound;
	protected int m_iAttempt;
	protected int m_iCheckedSites;
	protected ref array<vector> m_aSites = {};
	protected ref array<vector> m_aFits = {};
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
	float BunkerYaw(vector site)
	{
		vector direction = site - m_Wave.m_vCentre;
		return Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	// Local right/forward grades and fitted height at the model pivot, per bunker.
	protected vector m_aPlanes[3];
	protected float m_aGround[49];
	protected static const float CENTRE_X = 0.464325;
	protected static const float CENTRE_Z = 2.151355;

	//------------------------------------------------------------------------------------------------
	protected bool FitBunker(int corner, vector centre, vector axisX, vector axisZ)
	{
		float limit = 28;

		BaseWorld world = GetGame().GetWorld();
		float sum;
		float gradeX;
		float gradeZ;
		int sampleIndex;
		for (int x = -6; x <= 6; x += 2)
		{
			float dx = x;
			for (int z = -6; z <= 6; z += 2)
			{
				float dz = z;
				vector p = centre + axisX * dx + axisZ * dz;
				float delta = world.GetSurfaceY(p[0], p[2]) - centre[1];
				m_aGround[sampleIndex] = delta;
				sampleIndex++;
				sum += delta;
				gradeX += dx * delta;
				gradeZ += dz * delta;
			}
		}

		// Least squares on the symmetric 7 x 7 grid. Each axis has sum of squares 784.
		gradeX /= 784.0;
		gradeZ /= 784.0;
		float maxGrade = Math.Tan(limit * Math.DEG2RAD);
		if (gradeX * gradeX + gradeZ * gradeZ > maxGrade * maxGrade)
			return false;

		float mean = sum / 49.0;
		for (int i; i < 49; i++)
		{
			int row = i / 7;
			int column = i % 7;
			float error = m_aGround[i] - mean - gradeX * (2 * row - 6) - gradeZ * (2 * column - 6);
			if (error > 0.50 || error < -0.45)
				return false;
		}
		m_aPlanes[corner] = Vector(gradeX, centre[1] + mean - CENTRE_X * gradeX - CENTRE_Z * gradeZ, gradeZ);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	IEntity SpawnBunker(ResourceName prefab, int corner, vector site)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		vector fit = m_aPlanes[corner];
		vector basis[4];
		Math3D.AnglesToMatrix(Vector(BunkerYaw(site), 0, 0), basis);
		vector normal = vector.Up - basis[0] * fit[0] - basis[2] * fit[2];
		vector forward = basis[2] + vector.Up * fit[2];
		forward.Normalize();
		vector right = basis[0] + vector.Up * fit[0];
		right = right - forward * vector.Dot(right, forward);

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[0] = right.Normalized();
		params.Transform[1] = normal.Normalized();
		params.Transform[2] = forward;
		params.Transform[3] = Vector(site[0], fit[1], site[2]);
		IEntity nest = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		return nest;
	}

	//------------------------------------------------------------------------------------------------
	bool ClearSite(vector site, int radius, float height, int corner = -1)
	{
		BaseWorld world = GetGame().GetWorld();
		if (site[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, site))
			return false;
		// Keep clearance checks at the spawn pivot. Only the terrain grid follows the model.
		vector centre = site;
		vector axisX = "1 0 0";
		vector axisZ = "0 0 1";
		int terrainRadius = radius;
		if (corner >= 0)
		{
			vector basis[4];
			Math3D.AnglesToMatrix(Vector(BunkerYaw(site), 0, 0), basis);
			axisX = basis[0];
			axisZ = basis[2];
			// Midpoint of fortified_nest_big_ep1.xob local X/Z bounds.
			centre = site + axisX * CENTRE_X + axisZ * CENTRE_Z;
			centre[1] = world.GetSurfaceY(centre[0], centre[2]);
			terrainRadius = 6;
			if (!FitBunker(corner, centre, axisX, axisZ))
				return false;
		}
		else if (!m_Wave.Level(centre))
			return false;
		if (!ClearOfRoads(site, radius * Math.Sqrt(2)))
			return false;

		// Include low walls on the downhill edge. Terrain itself is checked separately.
		TraceBox box = new TraceBox();
		box.Start = site;
		box.Mins = Vector(-radius, -1, -radius);
		box.Maxs = Vector(radius, height, radius);
		box.Flags = TraceFlags.ENTS;
		box.LayerMask = EPhysicsLayerDefs.Projectile;
		if (world.TracePosition(box, null) < 0 || box.TraceEnt)
			return false;

		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.OCEAN;
		int groundIndex;
		for (int x = -terrainRadius; x <= terrainRadius; x += 2)
		{
			for (int z = -terrainRadius; z <= terrainRadius; z += 2)
			{
				float offsetX = x;
				float offsetZ = z;
				vector ground = centre + axisX * offsetX + axisZ * offsetZ;
				if (corner >= 0)
				{
					ground[1] = centre[1] + m_aGround[groundIndex];
					groundIndex++;
				}
				else
					ground[1] = world.GetSurfaceY(ground[0], ground[2]);
				if (ground[1] <= 0 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, ground))
					return false;
				if (corner < 0 && Math.AbsFloat(ground[1] - centre[1]) > 0.9)
					return false;

				ray.Start = ground + vector.Up * 1.5;
				ray.End = ground - vector.Up;
				if (world.TraceMove(ray, null) >= 1)
					return false;
				string material = ray.TraceMaterial;
				material.ToLower();
				if (material.Contains("road") || material.Contains("path") || material.Contains("trail") || material.Contains("asphalt"))
					return false;
			}
		}

		// Keep the stock rock and cylinder tests at this exact site, without a second local search.
		vector checked;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(checked, site, radius, radius - 1, height))
			return false;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected vector Candidate(float angle, float distance)
	{
		vector site = m_Wave.m_vCentre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * distance;
		site[1] = GetGame().GetWorld().GetSurfaceY(site[0], site[2]);
		return site;
	}

	//------------------------------------------------------------------------------------------------
	protected void SearchTower()
	{
		// A golden-angle spiral keeps the tower as close to the town centre as possible.
		vector site = Candidate(m_fBearing + m_iAttempt * 2.399963, 12 * Math.Sqrt(m_iAttempt));
		m_iAttempt++;
		if (vector.DistanceXZ(site, m_Wave.m_vCore) > 1150 && ClearSite(site, 6, 40))
		{
			m_Wave.m_vTower = site;
			m_bTowerFound = true;
			m_iAttempt = 0;
		}
		if (!m_bTowerFound && m_iAttempt >= 225)
			m_sFailure = "tower";
	}

	//------------------------------------------------------------------------------------------------
	protected vector BunkerCandidate()
	{
		// Uniform area density throughout the 100–600 m annulus.
		return Candidate(Math.RandomFloat(0, Math.PI2), Math.Sqrt(Math.RandomFloat(10000, 360000)));
	}

	//------------------------------------------------------------------------------------------------
	protected bool Spaced(vector a, vector b)
	{
		float gap = vector.DistanceXZ(a, b);
		return gap >= 300 && gap <= 900;
	}

	//------------------------------------------------------------------------------------------------
	bool Replacement(int corner, out vector site)
	{
		for (int i; i < 8; i++)
		{
			site = BunkerCandidate();
			if (vector.DistanceXZ(site, m_Wave.m_vTower) < 75)
				continue;
			if (!Spaced(site, m_Wave.m_aBunkers[(corner + 1) % 3]) || !Spaced(site, m_Wave.m_aBunkers[(corner + 2) % 3]))
				continue;
			return m_Wave.ClearOfPlayers(site, 187) && ClearSite(site, 8, 5, corner);
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void SearchBunker()
	{
		vector site = BunkerCandidate();
		m_iAttempt++;
		if (vector.DistanceXZ(site, m_Wave.m_vTower) >= 75 && ClearSite(site, 8, 5, 0))
		{
			m_aSites.Insert(site);
			m_aFits.Insert(m_aPlanes[0]);
		}

		if (m_iAttempt < 672 && (m_aSites.Count() < 12 || m_aSites.Count() == m_iCheckedSites))
			return;

		m_iCheckedSites = m_aSites.Count();
		// Pick the flattest compatible set. Keep earlier sites if no triple exists yet.
		float best = 1.0;
		int chosen[3];
		for (int i; i < m_aSites.Count(); i++)
		{
			for (int j = i + 1; j < m_aSites.Count(); j++)
			{
				if (!Spaced(m_aSites[i], m_aSites[j]))
					continue;
				for (int k = j + 1; k < m_aSites.Count(); k++)
				{
					if (!Spaced(m_aSites[i], m_aSites[k]) || !Spaced(m_aSites[j], m_aSites[k]))
						continue;
					float score = GradeSquared(i) + GradeSquared(j) + GradeSquared(k);
					if (score >= best)
						continue;
					best = score;
					chosen[0] = i;
					chosen[1] = j;
					chosen[2] = k;
				}
			}
		}
		if (best < 1.0)
		{
			for (int n; n < 3; n++)
			{
				m_Wave.m_aBunkers.Insert(m_aSites[chosen[n]]);
				m_aPlanes[n] = m_aFits[chosen[n]];
			}
		}
		else if (m_iAttempt >= 672 || m_aSites.Count() >= 32)
			m_sFailure = string.Format("no spaced triple (%1 valid sites)", m_aSites.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected float GradeSquared(int index)
	{
		vector fit = m_aFits[index];
		return fit[0] * fit[0] + fit[2] * fit[2];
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
}
