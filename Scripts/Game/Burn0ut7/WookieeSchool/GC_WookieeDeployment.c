//! A complete proposal. Publishing never changes the membership of a playable group.
class GC_WookieeDeployment
{
	vector m_vTarget;
	vector m_vTerminal;
	ref array<vector> m_aFootprint = {};
	ref array<vector> m_aBoundary = {};
	ref array<vector> m_aPositions = {};
	int m_iCell;

	//------------------------------------------------------------------------------------------------
	bool SetBuilding(IEntity building, int cell)
	{
		vector low, high;
		building.GetBounds(low, high);
		m_iCell = cell;
		vector centre = (low + high) * 0.5;
		centre[1] = 0;
		m_vTarget = building.CoordToParent(centre);
		m_aFootprint.Insert(building.CoordToParent(Vector(low[0], 0, low[2])));
		m_aFootprint.Insert(building.CoordToParent(Vector(low[0], 0, high[2])));
		m_aFootprint.Insert(building.CoordToParent(Vector(high[0], 0, high[2])));
		m_aFootprint.Insert(building.CoordToParent(Vector(high[0], 0, low[2])));
		for (int i; i < 32; i++)
			m_aBoundary.Insert(m_vTarget + vector.FromYaw(i * 11.25) * 2100);
		return GC_MapPolygon.IsValid(m_aFootprint) && GC_MapPolygon.IsValid(m_aBoundary)
			&& FindTerminal(building, centre, high - low);
	}

	//------------------------------------------------------------------------------------------------
	//! Reject roofs, open courtyards and tight corners before publishing a deployment.
	protected bool FindTerminal(IEntity building, vector centre, vector size)
	{
		BaseWorld world = building.GetWorld();
		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		ray.LayerMask = EPhysicsLayerDefs.Projectile;
		TraceBox space = new TraceBox();
		space.Flags = ray.Flags;
		space.LayerMask = ray.LayerMask;
		space.Mins = "-0.65 0 -0.65";
		space.Maxs = "0.65 1.7 0.65";
		for (int i; i < 25; i++)
		{
			vector offset = vector.FromYaw(i * 137.5) * (Math.Sqrt(i) * 0.07);
			vector point = building.CoordToParent(centre + Vector(offset[0] * size[0], 0, offset[2] * size[2]));
			point[1] = world.GetSurfaceY(point[0], point[2]);
			ray.Start = point + vector.Up * 2.1;
			ray.End = point - vector.Up * 0.2;
			float hit = world.TraceMove(ray, null);
			if (hit >= 1 || ray.TraceEnt != building || ray.TraceNorm[1] < 0.98)
				continue;
			vector floorPoint = vector.Lerp(ray.Start, ray.End, hit);
			space.Start = floorPoint + vector.Up * 0.1;
			space.End = space.Start + vector.Up * 0.1;
			if (world.TraceMove(space, null) < 1)
				continue;
			ray.Start = floorPoint + vector.Up * 1.9;
			ray.End = ray.Start + vector.Up * 5;
			if (world.TraceMove(ray, null) >= 1 || ray.TraceEnt != building)
				continue;
			m_vTerminal = floorPoint + vector.Up * 0.003;
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Average the five squads' final terrain-adjusted starts in the accepted deployment.
	vector CampCentre(int side)
	{
		vector centre;
		for (int member; member < 15; member++)
			centre += m_aPositions[side * 15 + member];
		return centre / 15.0;
	}

	//------------------------------------------------------------------------------------------------
	//! Fit the final terrain-adjusted starts, leaving eight metres to move past each outer player.
	array<vector> CampBounds(int side)
	{
		int first = side * 15;
		vector low = m_aPositions[first];
		vector high = low;
		for (int member = 1; member < 15; member++)
		{
			vector start = m_aPositions[first + member];
			low[0] = Math.Min(low[0], start[0]);
			low[2] = Math.Min(low[2], start[2]);
			high[0] = Math.Max(high[0], start[0]);
			high[2] = Math.Max(high[2], start[2]);
		}
		low -= "8 0 8";
		high += "8 0 8";
		array<vector> points = {low, Vector(high[0], low[1], low[2]), high, Vector(low[0], low[1], high[2])};
		return points;
	}

	//------------------------------------------------------------------------------------------------
	//! Use native faction and authored squad indices on every lookup, including JIP.
	EntitySpawnParams SpawnFor(SCR_AIGroup group, int member)
	{
		if (!group || !group.GetFaction() || member < 0 || member > 2)
			return null;
		int side = GC_WookieeSchoolComponent.SideIndex(group.GetFaction().GetFactionKey());
		int company, platoon, squad;
		if (side < 0 || !group.GC_ReadCallsignIndices(company, platoon, squad) || squad < 0 || squad >= 5)
			return null;
		if (group.GetName() != string.Format("WS_%1_%2", group.GetFaction().GetFactionKey(), squad))
			return null;

		int index = side * 15 + squad * 3 + member;
		if (!m_aPositions.IsIndexValid(index))
			return null;
		vector position = m_aPositions[index];
		EntitySpawnParams spawn = new EntitySpawnParams();
		spawn.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(vector.Direction(position, m_vTarget).ToYaw(), 0, 0), spawn.Transform);
		spawn.Transform[3] = position;
		return spawn;
	}
}

//! Visit equal-area tiles in a random permutation. A tile gets one candidate even if it
//! contains a thousand houses. Only query visited tiles during setup. A second
//! pass can try a different house, radius and bearing if the first pass fails.
class GC_WookieeSearch
{
	protected static const int TILE = 1000;
	protected BaseWorld m_World;
	protected vector m_vLow;
	protected vector m_vHigh;
	protected int m_iColumns;
	protected ref array<int> m_aRemaining = {};
	protected ref array<int> m_aRetry = {};
	protected bool m_bRetried;
	protected ref array<IEntity> m_aHomes = {};
	protected vector m_vCorner;
	protected GC_WookieeDeployment m_Previous;
	protected ref GC_WookieeDeployment m_Candidate;
	protected int m_iBearings;
	protected float m_fRadius;
	protected float m_fBearing;

	//------------------------------------------------------------------------------------------------
	void GC_WookieeSearch(BaseWorld world, GC_WookieeDeployment previous)
	{
		m_World = world;
		m_Previous = previous;
		GetGame().GetWorldEntity().GetTerrain(0, 0).GetTerrainBoundBox(m_vLow, m_vHigh);
		m_iColumns = Math.Ceil((m_vHigh[0] - m_vLow[0]) / TILE);
		int rows = Math.Ceil((m_vHigh[2] - m_vLow[2]) / TILE);
		for (int cell; cell < rows * m_iColumns; cell++)
		{
			if (!previous || cell != previous.m_iCell)
				m_aRemaining.Insert(cell);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! At most one tile or one camp attempt per step. Null result at completion means exhausted.
	bool Step(out GC_WookieeDeployment result)
	{
		result = null;
		if (!m_Candidate)
		{
			if (m_aRemaining.IsEmpty())
			{
				if (m_bRetried || m_aRetry.IsEmpty())
					return true;
				m_bRetried = true;
				m_aRemaining.Copy(m_aRetry);
			}
			int draw = Math.RandomInt(0, m_aRemaining.Count());
			int cell = m_aRemaining[draw];
			m_aRemaining.Remove(draw);
			int column = cell % m_iColumns;
			int row = cell / m_iColumns;
			m_vCorner = Vector(m_vLow[0] + column * TILE, -100, m_vLow[2] + row * TILE);
			m_aHomes.Clear();
			m_World.QueryEntitiesByAABB(m_vCorner, m_vCorner + Vector(TILE, 1500, TILE), CollectHome, null, EQueryEntitiesFlags.STATIC);
			if (m_aHomes.IsEmpty())
				return false;
			if (!m_bRetried)
				m_aRetry.Insert(cell);

			IEntity home = m_aHomes[Math.RandomInt(0, m_aHomes.Count())];
			GC_WookieeDeployment proposal = new GC_WookieeDeployment();
			if (!home || !proposal.SetBuilding(home, cell))
				return false;
			if (m_Previous && vector.DistanceXZ(proposal.m_vTarget, m_Previous.m_vTarget) < TILE)
				return false;
			m_Candidate = proposal;
			m_fRadius = Math.RandomFloat(1680, 1940);
			m_fBearing = Math.RandomFloat(0, 360);
			m_iBearings = 0;
			return false;
		}

		int side = m_Candidate.m_aPositions.Count() / 15;
		float heading = Math.RandomFloat(0, 360);
		if (m_iBearings < 6)
			heading = m_fBearing + side * 120 + Math.RandomFloat(-18, 18);
		if (TryCamp(heading))
		{
			if (side == 2)
			{
				result = m_Candidate;
				return true;
			}
			m_iBearings = 0;
		}
		else if (++m_iBearings >= 24)
			m_Candidate = null;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CollectHome(IEntity entity)
	{
		if (!Building.Cast(entity) || entity.GetParent() || !entity.GetPrefabData())
			return true;
		vector relative = entity.GetOrigin() - m_vCorner;
		if (relative[0] < 0 || relative[0] >= TILE || relative[2] < 0 || relative[2] >= TILE)
			return true;
		string path = entity.GetPrefabData().GetPrefabName();
		if (!path.Contains("/Structures/Houses/") || path.Contains("/Dst/") || path.Contains("_dst") || path.Contains("Ruin"))
			return true;
		if (path.Contains("/House_Village_E_") || path.Contains("/House_Wooden_E_") || path.Contains("/House_Mountain_E_")
			|| path.Contains("/FarmHouse_E_") || path.Contains("/Villa_E_") || path.Contains("/House_Town_E_"))
		{
			vector low, high;
			entity.GetBounds(low, high);
			vector size = high - low;
			if (size[0] >= 5 && size[2] >= 5 && size[0] <= 32 && size[2] <= 32 && size[1] >= 3)
				m_aHomes.Insert(entity);
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool TryCamp(float heading)
	{
		vector outward = vector.FromYaw(heading);
		vector centre = m_Candidate.m_vTarget + outward * m_fRadius;
		if (!IsLand(centre))
			return false;
		foreach (vector start : m_Candidate.m_aPositions)
		{
			if (vector.DistanceXZ(centre, start) < 1040)
				return false;
		}
		// Avoid starts that require a sea crossing. Narrow streams can be bypassed.
		int wetSamples;
		for (int n = 1; n < 40; n++)
		{
			if (IsLand(vector.Lerp(centre, m_Candidate.m_vTarget, n / 40.0)))
				wetSamples = 0;
			else if (++wetSamples == 2)
				return false;
		}

		array<vector> camp = {};
		vector across = vector.FromYaw(heading + 90);
		for (int team; team < 5; team++)
		{
			vector anchor = centre + across * ((team - 2) * 9);
			for (int member; member < 3; member++)
			{
				vector desired = anchor + outward * (member * 4);
				vector position;
				if (!FindClearStart(desired, camp, position))
					return false;
				camp.Insert(position);
			}
		}
		m_Candidate.m_aPositions.InsertAll(camp);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Search outward from the formation slot before abandoning the entire bearing.
	protected bool FindClearStart(vector desired, array<vector> camp, out vector position)
	{
		TraceBox clearance = new TraceBox();
		clearance.Flags = TraceFlags.ENTS;
		clearance.LayerMask = EPhysicsLayerDefs.Projectile;
		clearance.Mins = "-1 -0.05 -1";
		clearance.Maxs = "1 2.2 1";

		for (int ring; ring <= 3; ring++)
		{
			int samples = Math.Max(1, ring * 6);
			for (int i; i < samples; i++)
			{
				vector candidate = desired + vector.FromYaw(i * 360.0 / samples) * (ring * 2);
				if (!IsLand(candidate) || !HasRoom(candidate, camp))
					continue;

				float y = m_World.GetSurfaceY(candidate[0], candidate[2]);
				candidate[1] = y + 0.1;
				// Sweep down from above the rocks. A static overlap alone can miss
				// the interior of a hollow mesh. Never lower a hit back to terrain.
				clearance.Start = candidate + vector.Up * 20;
				clearance.End = candidate;
				if (m_World.TraceMove(clearance, null) < 1)
					continue;

				position = candidate;
				return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasRoom(vector candidate, array<vector> camp)
	{
		foreach (vector other : camp)
		{
			if (vector.DistanceXZ(candidate, other) < 2)
				return false;
		}

		float y = m_World.GetSurfaceY(candidate[0], candidate[2]);
		for (int i; i < 8; i++)
		{
			vector edge = candidate + vector.FromYaw(i * 45);
			if (Math.AbsFloat(m_World.GetSurfaceY(edge[0], edge[2]) - y) > 0.4)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLand(vector position)
	{
		// These are horizontal samples. The building's elevation says nothing
		// about the ground height on a ridge along the route.
		if (position[0] < m_vLow[0] || position[0] > m_vHigh[0] || position[2] < m_vLow[2] || position[2] > m_vHigh[2])
			return false;
		position[1] = m_World.GetSurfaceY(position[0], position[2]);
		return position[1] > m_World.GetOceanHeight(position[0], position[2])
			&& !ChimeraWorldUtils.TryGetWaterSurfaceSimple(m_World, position);
	}
}
