//! Temporary server-side search for the initial T-72. Discarded before the garrison is published.
class TLP_DominationTank
{
	protected TLP_DominationWave m_Wave;
	protected BaseWorld m_World;
	protected ref TraceParam m_Obstacles = new TraceParam();
	protected ref TraceParam m_Ray = new TraceParam();
	protected ref array<vector> m_aTrees = {};
	protected ref array<vector> m_aBuildings = {};
	protected ref array<BaseRoad> m_aRoads = {};
	protected ref array<vector> m_aPoints = {};
	protected ref array<float> m_aOffsets = {0, -30, 30, -60, 60};
	protected ref array<float> m_aRanges = {600, 450, 300, 220, 125, 65};
	protected float m_fBearing;
	protected int m_iAttempts;
	protected int m_iSites;
	protected float m_fScore = -1;
	protected float m_fRange;
	protected int m_iScreen;
	protected int m_iFlanks;
	protected int m_iTrees;
	protected int m_iBuildings;
	protected int m_iWalls;
	protected bool m_bRoad;
	vector m_vSite;
	vector m_vTarget;

	//------------------------------------------------------------------------------------------------
	void TLP_DominationTank(TLP_DominationWave wave)
	{
		m_Wave = wave;
		m_World = GetGame().GetWorld();
		m_Obstacles.Flags = TraceFlags.ENTS;
		m_Obstacles.LayerMask = EPhysicsLayerDefs.Projectile;
		m_Ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		m_Ray.LayerMask = EPhysicsLayerDefs.Projectile;
		m_fBearing = Math.RandomFloat(0, 360);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!entity || entity.GetParent())
			return true;
		bool tree = Tree.Cast(entity) != null;
		if (!tree && (!Building.Cast(entity) || m_Wave.m_aNests.Contains(entity)))
			return true;

		vector low;
		vector high;
		entity.GetBounds(low, high);
		vector size = high - low;
		if (tree)
		{
			if (size[1] >= 7)
				m_aTrees.Insert(entity.GetOrigin());
		}
		else if (size[1] >= 3 && Math.Max(size[0], size[2]) >= 8)
			m_aBuildings.Insert(entity.CoordToParent((low + high) * 0.5));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Scan(vector centre, float radius)
	{
		m_aTrees.Clear();
		m_aBuildings.Clear();
		m_World.QueryEntitiesBySphere(centre, radius, Collect, null, EQueryEntitiesFlags.STATIC);
	}

	//------------------------------------------------------------------------------------------------
	//! Sample open ground, including clear approaches to settlements.
	protected bool Candidate(out vector site)
	{
		float yaw = m_fBearing + m_iAttempts * 137.508;
		vector outward = vector.FromYaw(yaw);
		vector seed = m_Wave.m_vCentre + outward * Math.RandomFloat(120, 645);
		seed[1] = m_World.GetSurfaceY(seed[0], seed[2]);
		if (m_iAttempts % 3 == 0)
		{
			Scan(seed, 85);
			if (!m_aBuildings.IsEmpty())
				seed = m_aBuildings.GetRandomElement() + vector.FromYaw(yaw + Math.RandomFloat(-75, 75)) * 18;
		}

		seed[1] = m_World.GetSurfaceY(seed[0], seed[2]);
		if (!SCR_WorldTools.FindEmptyTerrainPosition(site, seed, 14, 6, 5))
			return false;
		return m_Wave.ValidDeployment(site, false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Measure distance to road segments, including long segments with no vertex near the aim point.
	protected bool NearRoad(vector point, float radius)
	{
		ChimeraAIWorld ai = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!ai || !ai.GetRoadNetworkManager())
			return false;

		vector extent = Vector(radius + 10, 1000, radius + 10);
		m_aRoads.Clear();
		ai.GetRoadNetworkManager().GetRoadsInAABB(point - extent, point + extent, m_aRoads);
		foreach (BaseRoad road : m_aRoads)
		{
			if (!road)
				continue;
			m_aPoints.Clear();
			road.GetPoints(m_aPoints);
			for (int i = 1; i < m_aPoints.Count(); i++)
			{
				vector a = m_aPoints[i - 1];
				vector delta = m_aPoints[i] - a;
				delta[1] = 0;
				float lengthSq = vector.Dot(delta, delta);
				if (lengthSq < 0.01)
					continue;
				float t = Math.Clamp(vector.Dot(point - a, delta) / lengthSq, 0, 1);
				if (vector.DistanceXZ(point, a + delta * t) <= radius + road.GetWidth() * 0.5)
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Estimate the gun axis and hull before spawning the vehicle. Only the initial T-72 uses these probes.
	protected static const float TANK_GUN_HEIGHT = 1.9;

	//------------------------------------------------------------------------------------------------
	protected bool ClearTankLane(BaseWorld world, TraceParam ray, vector site, vector forward, float pitch, float distance)
	{
		vector point = site + forward * distance;
		point[1] = world.GetSurfaceY(point[0], point[2]);
		if (point[1] <= 0 || vector.DistanceXZ(point, m_Wave.m_vCore) <= 1150 || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, point))
			return false;

		ray.Start = site + vector.Up * TANK_GUN_HEIGHT;
		ray.End = point + vector.Up * 1.2;
		// The installed T-72A turret has -5/+13 degrees of travel relative to the hull.
		float elevation = Math.Atan2(ray.End[1] - ray.Start[1], distance) * Math.RAD2DEG - pitch;
		if (elevation < -5 || elevation > 13)
			return false;

		return world.TraceMove(ray, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Require walls to cover at least four of 32 directions within 14 metres of the hull.
	protected int NearbyCover(BaseWorld world, TraceParam ray, vector site, float yaw)
	{
		int hits = 0;
		ray.Start = site + vector.Up * 1.35;
		for (int i; i < 32; i++)
		{
			ray.End = ray.Start + vector.FromYaw(yaw + i * 11.25) * 14;
			if (world.TraceMove(ray, null) >= 1 || !ray.TraceEnt)
				continue;
			IEntity obstacle = ray.TraceEnt.GetRootParent();
			if (!obstacle || !Building.Cast(obstacle) || m_Wave.m_aNests.Contains(obstacle))
				continue;
			hits++;
		}
		return hits;
	}

	//------------------------------------------------------------------------------------------------
	//! Check the front plate against three approaches. A crest needs to mask it within 24 m.
	protected int HullScreen(BaseWorld world, vector front, float yaw, float range)
	{
		vector across = vector.FromYaw(yaw + 90);
		int covered;
		for (int i = -1; i <= 1; i++)
		{
			vector start = front + across * (i * 1.35);
			start[1] = world.GetSurfaceY(start[0], start[2]) + 1.25;
			vector direction = vector.FromYaw(yaw + i * 18);
			vector end = start + direction * range;
			float height = world.GetSurfaceY(end[0], end[2]) + 1.65;
			for (float d = 3; d <= 24; d += 3)
			{
				vector point = start + direction * d;
				float line = start[1] + (height - start[1]) * d / range;
				if (world.GetSurfaceY(point[0], point[2]) > line + 0.1)
				{
					covered++;
					break;
				}
			}
		}
		return covered;
	}

	//------------------------------------------------------------------------------------------------
	//! Prefer shelter behind or beside the hull and relatively open terrain in front.
	protected int Shelter(array<vector> objects, vector site, vector forward, float radius)
	{
		int count;
		foreach (vector point : objects)
		{
			vector offset = point - site;
			offset[1] = 0;
			float distance = offset.Length();
			if (distance <= radius && vector.Dot(offset, forward) < distance * 0.45)
				count++;
		}
		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! The ACE model's raised end faces +Z. Keep the T-72 nose behind its inner lip.
	protected static const ResourceName TRENCH = "{6EDAC82F356D10A0}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomVehicleTrench.et";

	//------------------------------------------------------------------------------------------------
	protected bool TrenchTransform(vector site, float yaw, out vector transform[4])
	{
		Math3D.AnglesToMatrix(Vector(yaw, 0, 0), transform);
		// Offset the berm in hull-local space, independent of the firing direction.
		transform[3] = site + transform[2] * 1.05;
		if (!SCR_TerrainHelper.SnapAndOrientToTerrain(transform, m_World, true))
			return false;

		// Enclose the rotated 12.2 by 13.6 m mesh, including the downhill edge.
		vector right = transform[0];
		vector forward = transform[2];
		float dx = Math.AbsFloat(right[0]) * 6.15 + Math.AbsFloat(forward[0]) * 6.8;
		float dz = Math.AbsFloat(right[2]) * 6.15 + Math.AbsFloat(forward[2]) * 6.8;
		TraceBox box = new TraceBox();
		box.Flags = TraceFlags.ENTS;
		box.LayerMask = EPhysicsLayerDefs.Projectile;
		box.Start = transform[3];
		box.Mins = Vector(-dx, -1, -dz);
		box.Maxs = Vector(dx, 3, dz);
		if (m_World.TracePosition(box, null) < 0 || box.TraceEnt)
			return false;

		for (float x = -6; x <= 6; x += 3)
		{
			for (float z = -6.4; z <= 6.5; z += 3.2)
			{
				vector point = transform[3] + right * x + forward * z;
				float height = m_World.GetSurfaceY(point[0], point[2]);
				if (height <= 0 || Math.AbsFloat(height - point[1]) > 0.4)
					return false;
				point[1] = height;
				if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(m_World, point))
					return false;
			}
		}
		return !NearRoad(transform[3], 9.2);
	}

	//------------------------------------------------------------------------------------------------
	//! Balance the narrowest track clearance across the actual, terrain-aligned berm.
	protected bool CentreHull(IEntity trench, vector right, vector forward)
	{
		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.ENTS;
		ray.LayerMask = EPhysicsLayerDefs.Projectile;
		float leftGap = 7;
		float rightGap = 7;
		int pairs;
		for (float offset = -2.0; offset <= 2.0; offset += 1.0)
		{
			ray.Start = m_vSite + forward * offset + vector.Up * 0.95;
			ray.End = ray.Start - right * 7;
			float left = m_World.TraceMove(ray, null) * 7;
			if (ray.TraceEnt != trench || left < 1 || left >= 7)
				continue;
			ray.End = ray.Start + right * 7;
			float other = m_World.TraceMove(ray, null) * 7;
			if (ray.TraceEnt != trench || other < 1 || other >= 7)
				continue;
			leftGap = Math.Min(leftGap, left);
			rightGap = Math.Min(rightGap, other);
			pairs++;
		}
		if (pairs < 2)
			return false;

		// The T-72A hull extends 3.03 m forward and 3.77 m behind its pivot.
		// Probe both front corners against the low inner slope, not just the crest.
		float shift = Math.Clamp((rightGap - leftGap) * 0.5, -0.85, 0.85);
		vector adjusted = m_vSite + right * shift;
		float nose = 8;
		for (float track = -1.6; track <= 1.61; track += 1.6)
		{
			ray.Start = adjusted + right * track + vector.Up * 0.38;
			ray.End = ray.Start + forward * 8;
			float gap = m_World.TraceMove(ray, null) * 8;
			if (ray.TraceEnt == trench)
				nose = Math.Min(nose, gap);
		}
		float retreat = Math.Clamp(3.95 - nose, 0, 1.6);
		adjusted = adjusted - forward * retreat;
		adjusted[1] = m_World.GetSurfaceY(adjusted[0], adjusted[2]);
		if (nose + retreat < 3.4 || !m_Wave.ValidDeployment(adjusted, false, true))
			return false;
		m_vSite = adjusted;
		PrintFormat("Domination | T-72 clearance pairs=%1 left=%2 right=%3 shift=%4 nose=%5 retreat=%6", pairs, leftGap, rightGap, shift, nose, retreat);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	IEntity SpawnTrench()
	{
		vector direction = m_vTarget - m_vSite;
		float yaw = Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG;
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		if (!TrenchTransform(m_vSite, yaw, params.Transform))
			return null;

		Resource resource = Resource.Load(TRENCH);
		if (!resource || !resource.IsValid())
		{
			Print("Domination | Missing vehicle trench prefab", LogLevel.ERROR);
			return null;
		}

		IEntity trench = GetGame().SpawnEntityPrefab(resource, m_World, params);
		if (trench)
		{
			if (!CentreHull(trench, params.Transform[0], params.Transform[2]))
			{
				SCR_EntityHelper.DeleteEntityAndChildren(trench);
				Print("Domination | T-72 rejected trench clearance");
				return null;
			}
			PrintFormat("Domination | T-72 trench at %1 yaw=%2", trench.GetOrigin(), yaw);
		}
		return trench;
	}

	//------------------------------------------------------------------------------------------------
	protected void Evaluate(vector site)
	{
		Scan(site, 36);
		vector radial = site - m_Wave.m_vCentre;
		float bearing = Math.Atan2(radial[0], radial[2]) * Math.RAD2DEG;
		int walls = 0;
		if (!m_aBuildings.IsEmpty())
			walls = NearbyCover(m_World, m_Obstacles, site, bearing);
		foreach (float offset : m_aOffsets)
		{
			float yaw = bearing + offset;
			vector forward = vector.FromYaw(yaw);
			vector front = site + forward * 3;
			vector rear = site - forward * 3;
			float rise = m_World.GetSurfaceY(front[0], front[2]) - m_World.GetSurfaceY(rear[0], rear[2]);
			float pitch = Math.Atan2(rise, 6) * Math.RAD2DEG;
			int trees = Shelter(m_aTrees, site, forward, 18);
			int buildings = Shelter(m_aBuildings, site, forward, 20);
			bool settlement = buildings > 0 && walls >= 4;

			foreach (float distance : m_aRanges)
			{
				if (!ClearTankLane(m_World, m_Ray, site, forward, pitch, distance))
					continue;

				vector target = m_Ray.End;
				int screen = HullScreen(m_World, front, yaw, distance);
				int flanks = 0;
				float span = Math.Min(180, distance);
				if (ClearTankLane(m_World, m_Ray, site, vector.FromYaw(yaw - 12), pitch, span))
					flanks++;
				if (ClearTankLane(m_World, m_Ray, site, vector.FromYaw(yaw + 12), pitch, span))
					flanks++;

				float score = distance / 100.0 + flanks * 1.5 + screen * 2 - Math.AbsFloat(offset) * 0.01;
				if (distance >= 300)
					score += 4;
				if (settlement)
					score += 5;
				if (screen == 3)
					score += 3;
				// The earthworks provide cover even where natural shelter is scarce.
				if (settlement || screen == 3)
					score += 8;
				if (score + 2 > m_fScore)
				{
					bool road = NearRoad(target, 20);
					if (road)
						score += 2;
					vector footprint[4];
					if (score > m_fScore && TrenchTransform(site, yaw, footprint))
					{
						m_fScore = score;
						m_vSite = site;
						m_vTarget = target;
						m_fRange = distance;
						m_iScreen = screen;
						m_iFlanks = flanks;
						m_iTrees = trees;
						m_iBuildings = buildings;
						m_iWalls = walls;
						m_bRoad = road;
					}
				}
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Yield between sites. No ticking or queries after this stage finishes.
	bool Advance()
	{
		int start = System.GetTickCount();
		while (m_iAttempts < 144 && m_iSites < 54 && m_fScore < 31)
		{
			m_iAttempts++;
			vector site;
			if (Candidate(site) && !NearRoad(site, 3))
			{
				m_iSites++;
				Evaluate(site);
			}
			if (System.GetTickCount() - start >= 5)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool Ready()
	{
		if (m_fScore < 0 || !m_Wave.ValidDeployment(m_vSite, false, true))
			return false;

		PrintFormat("Domination | Tank site=%1 facing=%2 lane=%3m hull=%4/3 flanks=%5/2 trees=%6 buildings=%7 road=%8 walls=%9/32",
			m_vSite, m_vTarget, m_fRange, m_iScreen, m_iFlanks, m_iTrees, m_iBuildings, m_bRoad, m_iWalls);
		return true;
	}
}
