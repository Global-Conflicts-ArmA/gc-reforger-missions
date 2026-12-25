class TLP_GunGameArena
{
	static const int BASE_RADIUS = 100;
	int m_iRadius = BASE_RADIUS;

	static int RadiusForPlayers(int players)
	{
		if (players > 24)
			return 130;
		if (players > 16)
			return 120;
		if (players > 8)
			return 110;

		return BASE_RADIUS;
	}
	vector m_vCenter;
	bool m_bEmergency;
	protected ref array<vector> m_aBuildings = {};
	protected ref array<vector> m_aSpawns = {};

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		EntityPrefabData prefab = entity.GetPrefabData();
		if (!prefab)
			return true;

		string path = prefab.GetPrefabName();
		path.ToLower();
		if (!path.Contains("prefabs/structures/") || (!path.Contains("house") && !path.Contains("industrial") && !path.Contains("agricultural")))
			return true;

		vector low, high;
		entity.GetBounds(low, high);
		vector size = high - low;
		if (size[0] < 5 || size[2] < 5 || size[1] < 3)
			return true;

		vector center = entity.CoordToParent((low + high) * 0.5);
		foreach (vector other : m_aBuildings)
		{
			if (vector.DistanceXZ(center, other) < 8)
				return true;
		}

		m_aBuildings.Insert(center);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool TrySite(BaseWorld world, vector seed, bool urban, bool flexible = false)
	{
		seed[1] = world.GetSurfaceY(seed[0], seed[2]);
		if (seed[1] <= world.GetOceanBaseHeight())
			return false;

		m_aBuildings.Clear();
		vector extent = "280 160 280";
		world.QueryEntitiesByAABB(seed - extent, seed + extent, Collect, null, EQueryEntitiesFlags.ALL);
		// Classify the best centre only. Otherwise a rural roll can select the edge of a town.
		float bestScore = -1;
		vector best;
		int bestCount;
		foreach (vector center : m_aBuildings)
		{
			if (vector.DistanceXZ(center, seed) > 150 || vector.DistanceXZ(center, m_vCenter) < 300)
				continue;

			int count = 0;
			int inner = 0;
			vector offset = vector.Zero;
			float spread = 0;
			int sides = 0;
			foreach (vector building : m_aBuildings)
			{
				float distance = vector.DistanceXZ(center, building);
				if (distance > m_iRadius)
					continue;

				count++;
				vector delta = building - center;
				offset = offset + delta;
				if (distance <= m_iRadius * 0.65)
					inner++;

				// Reward buildings wholly inside the circle, and cover in several directions.
				spread += 1 - distance / m_iRadius;
				if (delta[0] > 20)
					sides = sides | 1;
				if (delta[0] < -20)
					sides = sides | 2;
				if (delta[2] > 20)
					sides = sides | 4;
				if (delta[2] < -20)
					sides = sides | 8;
			}

			if (count < 7 || inner < 4)
				continue;

			float bias = vector.DistanceXZ(vector.Zero, offset) / count;
			if (bias > m_iRadius * 0.29)
				continue;

			int covered = 0;
			for (int bit = 1; bit <= 8; bit *= 2)
			{
				if ((sides & bit) != 0)
					covered++;
			}

			if (covered < 3)
				continue;

			float score = count * 3 + inner + spread + covered * 2 - bias * 0.18;
			if (score <= bestScore || !Dry(world, center))
				continue;

			bestScore = score;
			best = center;
			bestCount = count;
		}

		if (bestScore < 0 || (!flexible && urban != (bestCount >= Math.Round(m_iRadius * 0.115))))
			return false;

		m_bEmergency = false;
		m_vCenter = best;
		m_aSpawns.Clear();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Use the authored location exactly. Player spawn clearance still runs in PickSpawn.
	bool TryEmergency(BaseWorld world)
	{
		IEntity marker = world.FindEntityByName("EmergencyFallbackLocation");
		if (!marker)
		{
			Print("Gun Game missing EmergencyFallbackLocation", LogLevel.ERROR);
			return false;
		}

		m_vCenter = marker.GetOrigin();
		m_aSpawns.Clear();
		m_bEmergency = true;
		PrintFormat("Gun Game emergency arena at EmergencyFallbackLocation %1 radius %2", m_vCenter, m_iRadius, level: LogLevel.WARNING);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Recheck known settlements against the current radius and terrain.
	bool TryFallback(BaseWorld world)
	{
		array<vector> seeds = {"4840 0 6975", "4475 0 9546", "4379 0 10595", "2867 0 6379", "5254 0 5369", "1330 0 5947"};
		foreach (vector seed : seeds)
		{
			if (TrySite(world, seed, true, true))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Dry(BaseWorld world, vector center)
	{
		for (int x = -m_iRadius; x <= m_iRadius; x += 10)
		{
			for (int z = -m_iRadius; z <= m_iRadius; z += 10)
			{
				if (x * x + z * z <= m_iRadius * m_iRadius && world.GetSurfaceY(center[0] + x, center[2] + z) <= world.GetOceanBaseHeight() + 0.3)
					return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A clear centre alone can leave the character inside a hollow prop or fenced in.
	protected bool HasClearance(BaseWorld world, vector pos)
	{
		TraceBox body = new TraceBox();
		body.Flags = TraceFlags.ENTS;
		body.Mins = "-0.65 0.08 -0.65";
		body.Maxs = "0.65 2.15 0.65";
		body.Start = pos;
		if (world.TracePosition(body) < 0)
			return false;

		// Sweep down from outside the object to catch enclosed and one-sided meshes.
		body.Start = pos + "0 6 0";
		body.End = pos;
		if (world.TraceMove(body, null) < 1)
			return false;

		// Require two ways out at standing height, accounting for changes in ground level.
		body.Mins = "-0.37 0.18 -0.37";
		body.Maxs = "0.37 1.95 0.37";
		body.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		body.Start = pos;
		int exits;
		for (int i; i < 8; i++)
		{
			float angle = i * Math.PI * 0.25;
			vector end = pos + Vector(2.5 * Math.Cos(angle), 0, 2.5 * Math.Sin(angle));
			end[1] = world.GetSurfaceY(end[0], end[2]);
			if (Math.AbsFloat(end[1] - pos[1]) > 0.85 || end[1] <= world.GetOceanBaseHeight())
				continue;

			body.End = end;
			if (world.TraceMove(body, null) < 1)
				continue;

			exits++;
			if (exits >= 2)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool PickSpawn(BaseWorld world, array<IEntity> opponents, out vector best, bool fallback = false)
	{
		float highest = -100000;
		TraceParam trace = new TraceParam();
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = TRACE_LAYER_CAMERA;
		int samples = 32;
		if (fallback)
			samples = 96;
		for (int i = 0; i < samples; i++)
		{
			vector sample = m_vCenter + Vector(Math.RandomFloat(-m_iRadius, m_iRadius), 0, Math.RandomFloat(-m_iRadius, m_iRadius));
			if (vector.DistanceXZ(sample, m_vCenter) > m_iRadius - 4)
				continue;

			sample[1] = world.GetSurfaceY(sample[0], sample[2]);
			vector pos;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(pos, sample, 2, 0.65, 2.15) || pos[1] <= world.GetOceanBaseHeight() || vector.DistanceXZ(pos, m_vCenter) > m_iRadius - 4)
				continue;

			if (!HasClearance(world, pos))
				continue;

			float nearest = 150;
			foreach (vector reserved : m_aSpawns)
			{
				if (!fallback)
					nearest = Math.Min(nearest, vector.DistanceXZ(pos, reserved));
			}

			int visible = 0;
			trace.End = pos + "0 1.45 0";
			foreach (IEntity enemy : opponents)
			{
				if (!enemy)
					continue;

				nearest = Math.Min(nearest, vector.DistanceXZ(pos, enemy.GetOrigin()));
				trace.Exclude = enemy;
				trace.Start = enemy.GetOrigin() + "0 1.6 0";
				if (world.TraceMove(trace, null) >= 0.999)
					visible++;
			}

			float score = nearest - visible * 160;
			if (nearest >= 4 && score > highest)
			{
				highest = score;
				best = pos;
			}
		}

		if (highest == -100000)
			return false;

		m_aSpawns.Insert(best);
		if (m_aSpawns.Count() > 32)
			m_aSpawns.RemoveOrdered(0);

		return true;
	}
}
