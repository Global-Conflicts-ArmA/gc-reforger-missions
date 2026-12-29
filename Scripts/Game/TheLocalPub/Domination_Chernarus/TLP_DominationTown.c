//! One server-side building survey per AO. Only regular defence squads use the results.
class TLP_DominationTown
{
	protected TLP_DominationWave m_Wave;
	protected BaseWorld m_World;
	protected ref array<vector> m_aHouses = {};
	protected ref array<int> m_aDensity = {};
	protected ref array<vector> m_aPosts = {};
	protected ref array<vector> m_aOccupied = {};
	protected ref array<vector> m_aPlayers = {};
	protected ref TraceBox m_Body = new TraceBox();

	//------------------------------------------------------------------------------------------------
	void TLP_DominationTown(TLP_DominationWave wave)
	{
		m_Wave = wave;
		m_World = GetGame().GetWorld();
		m_Body.Flags = TraceFlags.ENTS;
		m_Body.LayerMask = EPhysicsLayerDefs.Projectile;
		m_Body.Mins = "-0.4 0 -0.4";
		m_Body.Maxs = "0.4 1.85 0.4";

		// 60 m cells with one empty border cell for the neighbourhood count.
		m_aDensity.Resize(21 * 21);
		vector extent = "540 1000 540";
		m_World.QueryEntitiesByAABB(wave.m_vCentre - extent, wave.m_vCentre + extent, Collect, null, EQueryEntitiesFlags.STATIC);
		PrintFormat("Domination | Town survey: %1 buildings", m_aHouses.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected int Cell(vector point)
	{
		vector delta = point - m_Wave.m_vCentre;
		int x = Math.Floor(delta[0] / 60) + 10;
		int z = Math.Floor(delta[2] / 60) + 10;
		return z * 21 + x;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!Building.Cast(entity) || entity.GetParent() || m_Wave.m_aNests.Contains(entity))
			return true;

		vector low;
		vector high;
		entity.GetBounds(low, high);
		vector size = high - low;
		if (size[1] < 3 || size[0] < 4 || size[2] < 4)
			return true;

		vector centre = entity.CoordToParent((low + high) * 0.5);
		if (vector.DistanceXZ(centre, m_Wave.m_vCentre) > 540)
			return true;

		m_aHouses.Insert(centre);
		int cell = Cell(centre);
		for (int z = -1; z <= 1; z++)
		{
			for (int x = -1; x <= 1; x++)
			{
				int index = cell + z * 21 + x;
				m_aDensity[index] = m_aDensity[index] + 1;
			}
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Safe(vector point)
	{
		if (vector.DistanceXZ(point, m_Wave.m_vCore) <= 1230)
			return false;
		foreach (vector player : m_aPlayers)
		{
			if (vector.DistanceXZ(point, player) < 180)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool Spaced(vector point, float minimum)
	{
		foreach (vector post : m_aPosts)
		{
			if (vector.DistanceXZ(post, point) < minimum)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Reserve at most two separate blocks for the town garrison.
	protected int Pick(array<int> tried)
	{
		int best = -1;
		float bestScore = -10000;
		foreach (int i, vector house : m_aHouses)
		{
			if (tried.Contains(i) || !Safe(house))
				continue;
			if (!Spaced(house, 120))
				continue;

			float score = Math.Min(m_aDensity[Cell(house)], 25) * 2.0;
			score -= vector.DistanceXZ(house, m_Wave.m_vCentre) * 0.04;
			score += Math.RandomFloat(0, 2);
			if (score > bestScore)
			{
				best = i;
				bestScore = score;
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Clear(vector point, array<vector> positions)
	{
		if (point[1] <= 0 || !Safe(point) || ChimeraWorldUtils.TryGetWaterSurfaceSimple(m_World, point))
			return false;
		foreach (vector other : positions)
		{
			if (vector.DistanceXZ(point, other) < 2.5)
				return false;
		}
		foreach (vector occupied : m_aOccupied)
		{
			if (vector.DistanceXZ(point, occupied) < 3)
				return false;
		}

		m_Body.Start = point + vector.Up * 0.12;
		m_Body.End = m_Body.Start + vector.Up * 0.05;
		return m_World.TraceMove(m_Body, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	bool Plan(int count, array<vector> positions, out vector site)
	{
		if (m_aPosts.Count() >= m_Wave.m_iTownGroups)
			return false;

		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		m_aPlayers.Clear();
		foreach (int id : ids)
		{
			IEntity player = players.GetPlayerControlledEntity(id);
			if (player)
				m_aPlayers.Insert(player.GetOrigin());
		}

		array<int> tried = {};
		for (int attempt; attempt < 8; attempt++)
		{
			int pick = Pick(tried);
			if (pick < 0)
				break;
			tried.Insert(pick);
			vector house = m_aHouses[pick];
			float yaw = Math.RandomFloat(0, 360);
			positions.Clear();
			for (int j; j < 48; j++)
			{
				float radius = 7 + j * 0.35;
				vector seed = house + vector.FromYaw(yaw + j * 137.508) * radius;
				seed[1] = m_World.GetSurfaceY(seed[0], seed[2]);
				vector point;
				if (!SCR_WorldTools.FindEmptyTerrainPosition(point, seed, 2, 0.6, 2))
					continue;
				if (Math.AbsFloat(point[1] - m_World.GetSurfaceY(point[0], point[2])) > 0.4 || !Clear(point, positions))
					continue;
				if (positions.IsEmpty() && !Spaced(point, 110))
					continue;
				positions.Insert(point);
				if (positions.Count() == count)
				{
					site = positions[0];
					return true;
				}
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void Commit(vector site, array<vector> positions, bool town)
	{
		m_aPosts.Insert(site);
		if (!town)
		{
			PrintFormat("Domination | Area defence: %1 soldiers at %2, %3m from centre", positions.Count(), site, vector.DistanceXZ(site, m_Wave.m_vCentre));
			return;
		}
		foreach (vector point : positions)
			m_aOccupied.Insert(point);
		PrintFormat("Domination | Town defence: %1 soldiers at %2, %3m from centre", positions.Count(), site, vector.DistanceXZ(site, m_Wave.m_vCentre));
	}
}
