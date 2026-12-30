//! Temporary candidate in one 10-degree sector. The planner releases the graph after deployment planning.
class TLP_DominationPatrolPoint
{
	vector m_vSite;
	ref array<TLP_DominationPatrolPoint> m_aIncoming = {};
	TLP_DominationPatrolPoint m_Previous;
	float m_fInset;
	float m_fCost;
}

class TLP_DominationPerimeter
{
	protected static const int SECTORS = 36;
	protected static const int BANDS = 6;
	protected ref array<ref TLP_DominationPatrolPoint> m_aGraph = {};
	protected ref array<vector> m_aSites = {};
	protected ref array<float> m_aAlong = {};
	protected ref array<vector> m_aStarts = {};
	protected AIPathfindingComponent m_Paths;
	protected int m_iSector;
	protected bool m_bLoop;
	protected float m_fLength;
	protected float m_fBestCost;
	protected int m_iNavChecks;

	//------------------------------------------------------------------------------------------------
	//! Use an existing infantry group's mesh. Remote tiles may still be streaming during Briefing.
	protected bool Walkable(vector site, vector extent)
	{
		if (!m_Paths)
			return true;
		NavmeshWorldComponent mesh = m_Paths.GetNavmeshComponent();
		if (!mesh || !mesh.IsTileLoaded(site) || !mesh.IsTileValid(site))
			return true;
		vector nearest;
		m_iNavChecks++;
		return m_Paths.GetClosestPositionOnNavmesh(site, extent, nearest);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FootPoint(TLP_DominationWave wave, vector seed, float search, out vector site)
	{
		BaseWorld world = GetGame().GetWorld();
		seed[1] = world.GetSurfaceY(seed[0], seed[2]);
		if (seed[1] <= 0 || vector.DistanceXZ(seed, wave.m_vCore) <= 1190)
			return false;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(site, seed, search, 1, 4))
			return false;
		return site[1] > 0 && vector.DistanceXZ(site, wave.m_vCentre) <= 798
			&& vector.DistanceXZ(site, wave.m_vCore) > 1190 && !ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, site)
			&& Math.AbsFloat(site[1] - world.GetSurfaceY(site[0], site[2])) < 0.5 && Walkable(site, "2 2 2");
	}

	//------------------------------------------------------------------------------------------------
	//! Screen the whole chord. Allow a local detour around small obstacles on loaded tiles.
	protected bool Connects(TLP_DominationWave wave, vector a, vector b)
	{
		float distance = vector.DistanceXZ(a, b);
		if (distance > 215)
			return false;
		BaseWorld world = GetGame().GetWorld();
		int steps = Math.Ceil(distance / 12);
		float last = a[1];
		float climb = 0.65 * distance / steps;
		for (int i = 1; i < steps; i++)
		{
			vector sample = a + (b - a) * (i * 1.0 / steps);
			sample[1] = world.GetSurfaceY(sample[0], sample[2]);
			if (sample[1] <= 0 || Math.AbsFloat(sample[1] - last) > climb || vector.DistanceXZ(sample, wave.m_vCore) <= 1190)
				return false;
			if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, sample) || !Walkable(sample, "6 3 6"))
				return false;
			last = sample[1];
		}
		return Math.AbsFloat(b[1] - last) <= climb;
	}

	//------------------------------------------------------------------------------------------------
	protected void LinkSector(TLP_DominationWave wave, int sector)
	{
		int previous = (sector + SECTORS - 1) % SECTORS;
		for (int i; i < BANDS; i++)
		{
			TLP_DominationPatrolPoint point = m_aGraph[sector * BANDS + i];
			if (!point)
				continue;
			for (int j; j < BANDS; j++)
			{
				TLP_DominationPatrolPoint from = m_aGraph[previous * BANDS + j];
				if (from && Connects(wave, from.m_vSite, point.m_vSite))
					point.m_aIncoming.Insert(from);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Search clockwise, retaining the least inward excursion for each reachable endpoint.
	//! A loop must close on the exact starting node, including the final terrain check.
	protected void Search(int sector, TLP_DominationPatrolPoint start)
	{
		for (int step; step < SECTORS; step++)
		{
			int baseIndex = ((sector + step) % SECTORS) * BANDS;
			TLP_DominationPatrolPoint best = null;
			for (int i; i < BANDS; i++)
			{
				TLP_DominationPatrolPoint point = m_aGraph[baseIndex + i];
				if (!point)
					continue;
				point.m_Previous = null;
				point.m_fCost = -1;
				if (step == 0)
				{
					if (!start || point == start)
						point.m_fCost = point.m_fInset;
					continue;
				}

				foreach (TLP_DominationPatrolPoint prior : point.m_aIncoming)
				{
					if (prior.m_fCost < 0)
						continue;
					float cost = prior.m_fCost + point.m_fInset + Math.AbsFloat(prior.m_fInset - point.m_fInset);
					if (point.m_fCost >= 0 && cost >= point.m_fCost)
						continue;
					point.m_fCost = cost;
					point.m_Previous = prior;
				}
				if (!point.m_Previous)
					continue;
				if (start && (step != SECTORS - 1 || !start.m_aIncoming.Contains(point)))
					continue;
				if (!best || point.m_fCost < best.m_fCost)
					best = point;
			}

			if (!best || step + 1 < m_aSites.Count())
				continue;
			if (step + 1 == m_aSites.Count() && best.m_fCost >= m_fBestCost)
				continue;
			m_fBestCost = best.m_fCost;
			m_aSites.Resize(step + 1);
			for (int k = step; k >= 0; k--)
			{
				m_aSites[k] = best.m_vSite;
				best = best.m_Previous;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Called only by the server's staged garrison builder, before the first pair spawns.
	bool Advance(TLP_DominationWave wave, array<ref TLP_DominationGroup> teams)
	{
		if (m_iSector > SECTORS)
			return true;
		if (m_iSector == 0)
		{
			foreach (TLP_DominationGroup team : teams)
			{
				if (!team.m_Group || team.m_Crew)
					continue;
				m_Paths = AIPathfindingComponent.Cast(team.m_Group.FindComponent(AIPathfindingComponent));
				if (m_Paths)
					break;
			}
		}

		array<float> radii = {778, 710, 630, 540, 450, 365};
		for (int batch; batch < 3 && m_iSector < SECTORS; batch++)
		{
			vector outward = vector.FromYaw(m_iSector * 360.0 / SECTORS);
			foreach (float radius : radii)
			{
				vector site;
				TLP_DominationPatrolPoint node = null;
				vector seed = wave.m_vCentre + outward * (radius + Math.RandomFloat(-5, 5));
				if (FootPoint(wave, seed, 8, site))
				{
					node = new TLP_DominationPatrolPoint();
					node.m_vSite = site;
					node.m_fInset = 800 - radius;
				}
				m_aGraph.Insert(node);
			}
			if (m_iSector > 0)
				LinkSector(wave, m_iSector);
			m_iSector++;
		}
		if (m_iSector < SECTORS)
			return false;

		LinkSector(wave, 0);
		for (int i; i < BANDS; i++)
		{
			if (m_aGraph[i])
				Search(0, m_aGraph[i]);
		}
		m_bLoop = !m_aSites.IsEmpty();
		if (!m_bLoop)
		{
			// Include arcs crossing north. Never join unconnected ends across water or the airfield.
			for (int sector; sector < SECTORS; sector++)
				Search(sector, null);
		}
		m_aGraph.Clear();
		m_iSector++;
		foreach (int index, vector position : m_aSites)
		{
			if (index > 0)
				m_fLength += vector.DistanceXZ(m_aSites[index - 1], position);
			m_aAlong.Insert(m_fLength);
		}
		if (m_bLoop)
			m_fLength += vector.DistanceXZ(m_aSites[m_aSites.Count() - 1], m_aSites[0]);
		PrintFormat("Domination | Perimeter route loop=%1 points=%2 length=%3 navChecks=%4", m_bLoop, m_aSites.Count(), m_fLength, m_iNavChecks);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	int Next(int index, int direction)
	{
		int next = index + direction;
		if (next >= 0 && next < m_aSites.Count())
			return next;
		if (m_bLoop)
			return 0;
		return index - direction;
	}

	//------------------------------------------------------------------------------------------------
	vector Site(int index)
	{
		return m_aSites[index];
	}

	//------------------------------------------------------------------------------------------------
	protected bool Separated(vector site)
	{
		foreach (vector other : m_aStarts)
		{
			if (vector.DistanceXZ(other, site) < 150)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Spread starts by distance travelled. Open arcs reserve half an interval at each end.
	int Start(TLP_DominationWave wave, int teamIndex, int count, array<vector> pair, out float yaw)
	{
		if (m_aSites.Count() < 3)
			return -1;
		float target = teamIndex * m_fLength / count;
		if (!m_bLoop)
			target += 0.5 * m_fLength / count;
		float best = m_fLength + 1;
		int chosen = -1;
		foreach (int i, vector point : m_aSites)
		{
			if (!m_bLoop && i == m_aSites.Count() - 1)
				continue;
			float delta = Math.AbsFloat(m_aAlong[i] - target);
			if (m_bLoop)
				delta = Math.Min(delta, m_fLength - delta);
			if (delta >= best || !Separated(point) || !wave.ClearOfPlayers(point, 190))
				continue;
			vector first, second;
			if (!FootPoint(wave, point, 3, first) || !wave.ClearOfPlayers(first, 190))
				continue;
			vector forward = Site(Next(i, 1)) - first;
			float heading = forward.ToYaw();
			if (!FootPoint(wave, first + vector.FromYaw(heading + 180) * 5, 2, second))
				continue;
			if (vector.DistanceXZ(first, second) < 2 || !wave.ClearOfPlayers(second, 190))
				continue;
			best = delta;
			chosen = i;
			yaw = heading;
			pair.Clear();
			pair.Insert(first);
			pair.Insert(second);
			if (best < 1)
				break;
		}
		return chosen;
	}

	//------------------------------------------------------------------------------------------------
	void Commit(int index)
	{
		m_aStarts.Insert(Site(index));
		PrintFormat("Domination | Perimeter start=%1 node=%2 position=%3", m_aStarts.Count(), index, Site(index));
	}
}
