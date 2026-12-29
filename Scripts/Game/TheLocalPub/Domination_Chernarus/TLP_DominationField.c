//! Server-side placement only. Retained until the initial garrison has been deployed.
class TLP_DominationPostPlan
{
	vector Site;
	float Yaw;
	float Rotation;
	int Count;
	int Trees;
	int NearTrees;
	int FrontTrees;
}

class TLP_DominationField
{
	protected TLP_DominationWave m_Wave;
	protected BaseWorld m_World;
	protected ref TLP_DominationPlacement m_Placement;
	protected ref array<vector> m_aCover = {};
	protected ref array<ref TLP_DominationPostPlan> m_aPlans = {};
	protected int m_iPlaced;
	protected int m_iRotations;
	protected int m_iSectorPass;
	protected ref array<vector> m_aPostTrees = {};
	protected ref TraceBox m_Body = new TraceBox();
	protected int m_iTrees;
	protected int m_iNearTrees;
	protected vector m_vScan;
	protected static const int POST_COUNT = 3;
	protected float m_fStart;
	protected static const ResourceName PIT = "{6EDAC82F356D10B0}worlds/TheLocalPub/Domination_Chernarus/Prefabs/DomPersonalTrench.et";
	protected static const ResourceName BANK = "{6EDAC82F356D10C0}worlds/TheLocalPub/Domination_Chernarus/Prefabs/DomTrenchSegment.et";

	//------------------------------------------------------------------------------------------------
	void TLP_DominationField(TLP_DominationWave wave)
	{
		m_Wave = wave;
		m_World = GetGame().GetWorld();
		m_Placement = new TLP_DominationPlacement(wave);
		m_fStart = Math.RandomFloat(0, 360);
		m_Body.Flags = TraceFlags.ENTS;
		m_Body.LayerMask = EPhysicsLayerDefs.Projectile;
		m_Body.Mins = "-0.4 0 -0.4";
		m_Body.Maxs = "0.4 1.85 0.4";
	}

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!entity || entity.GetParent())
			return true;
		bool tree = Tree.Cast(entity) != null;
		if (!tree && !Building.Cast(entity))
		{
			if (!entity.GetPrefabData())
				return true;
			string path = entity.GetPrefabData().GetPrefabName();
			path.ToLower();
			if (!path.Contains("rock") && !path.Contains("boulder") && !path.Contains("wall"))
				return true;
		}
		vector low;
		vector high;
		entity.GetBounds(low, high);
		if (high[1] - low[1] < 1.2)
			return true;
		if (tree)
		{
			if (high[1] - low[1] < 5)
				return true;
			if (vector.DistanceXZ(entity.GetOrigin(), m_vScan) <= 29)
			{
				m_aPostTrees.Insert(entity.GetOrigin());
				m_iTrees++;
			}
			if (vector.DistanceXZ(entity.GetOrigin(), m_vScan) <= 15)
				m_iNearTrees++;
			m_aCover.Insert(entity.GetOrigin());
		}
		else
			m_aCover.Insert(entity.CoordToParent((low + high) * 0.5));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Scan(vector site, float radius)
	{
		m_aCover.Clear();
		m_aPostTrees.Clear();
		m_iTrees = 0;
		m_iNearTrees = 0;
		m_vScan = site;
		m_World.QueryEntitiesBySphere(site, radius, Collect, null, EQueryEntitiesFlags.STATIC);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Clear(vector point)
	{
		m_Body.Start = point + vector.Up * 0.12;
		m_Body.End = m_Body.Start + vector.Up * 0.05;
		return m_World.TraceMove(m_Body, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Spaced(vector point, array<vector> positions, float spacing)
	{
		foreach (vector other : positions)
		{
			if (vector.DistanceXZ(point, other) < spacing)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool Spread(int count, vector site, array<vector> positions, bool allowOpen)
	{
		Scan(site, 32);
		if (!allowOpen && m_aCover.Count() < 3)
			return false;
		positions.Clear();
		float start = Math.RandomFloat(0, 360);
		int probes = Math.Min(64, m_aCover.Count() * 5);
		for (int i; i < probes + 48 && positions.Count() < count; i++)
		{
			vector direction = vector.FromYaw(start + i * 137.508);
			vector seed;
			float spacing = 8;
			if (i < probes)
			{
				int index = i % m_aCover.Count();
				seed = m_aCover[index] + direction * Math.RandomFloat(1.8, 4);
			}
			else
			{
				if (!allowOpen && positions.Count() < count / 2)
					return false;
				seed = site + direction * Math.RandomFloat(12, 32);
				spacing = 13;
			}
			seed[1] = m_World.GetSurfaceY(seed[0], seed[2]);
			vector point;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(point, seed, 2, 0.6, 2))
				continue;
			if (!Spaced(point, positions, spacing) || !Clear(point) || !m_Wave.ValidDeployment(point, false, false))
				continue;
			positions.Insert(point);
		}
		if (positions.Count() != count)
			return false;
		PrintFormat("Domination | Field section at %1, nearby cover=%2 first=%3 last=%4", site, m_aCover.Count(), positions[0], positions[count - 1]);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool NeedsPost()
	{
		return m_iPlaced < POST_COUNT;
	}

	//------------------------------------------------------------------------------------------------
	IEntity Earthwork(ResourceName prefab, vector point, float yaw)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(yaw, 0, 0), params.Transform);
		params.Transform[3] = point;
		if (!SCR_TerrainHelper.SnapAndOrientToTerrain(params.Transform, m_World, true))
			return null;
		return GetGame().SpawnEntityPrefab(resource, m_World, params);
	}

	//------------------------------------------------------------------------------------------------
	// Check one sector per frame. A blocked sector rotates the whole unbuilt triangle.
	bool PreparePosts()
	{
		if (m_aPlans.Count() == POST_COUNT)
			return true;
		TLP_DominationPostPlan plan = new TLP_DominationPostPlan();
		if (SearchSector(plan))
		{
			m_iSectorPass = 0;
			m_aPlans.Insert(plan);
			return m_aPlans.Count() == POST_COUNT;
		}
		// Try a wider arc and a different trench layout before abandoning the other posts.
		m_iSectorPass++;
		if (m_iSectorPass < 3)
			return false;
		m_iSectorPass = 0;
		m_aPlans.Clear();
		m_fStart += 47;
		m_iRotations++;
		if (m_iRotations < 8)
			return false;
		m_iRotations = 0;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Each pair must stay separated, including the gap across north.
	protected bool TriangleFits(float angle)
	{
		vector direction = vector.FromYaw(angle);
		foreach (TLP_DominationPostPlan other : m_aPlans)
		{
			float dot = vector.Dot(direction, vector.FromYaw(other.Yaw));
			if (dot > 0.08716 || dot < -0.90631) // 85 to 155 degrees
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Require a stand of mature trees and a screen on the outward approach.
	protected int FrontCover(vector point, float angle)
	{
		if (m_iNearTrees < 3 || m_iTrees < 6)
			return 0;
		vector forward = vector.FromYaw(angle);
		int front;
		bool close;
		foreach (vector tree : m_aPostTrees)
		{
			vector delta = tree - point;
			delta[1] = 0;
			float distance = delta.Length();
			if (distance > 22 || vector.Dot(delta, forward) < distance * 0.6)
				continue;
			front++;
			if (distance <= 15)
				close = true;
		}
		if (!close)
			return 0;
		return front;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SearchSector(TLP_DominationPostPlan plan)
	{
		int count = Math.RandomInt(3, 6);
		float rotation = 0;
		if (count > 3)
			rotation = Math.RandomFloat(-180.0 / count, 180.0 / count);
		float bearing = m_fStart + 120.0 * m_aPlans.Count();
		int best = -1;
		float arc = 10;
		float inner = 720;
		if (m_iSectorPass >= 1 || m_iRotations >= 3)
		{
			arc = 22;
			inner = 660;
		}
		if (m_iSectorPass == 2 || m_iRotations >= 5)
		{
			arc = 30;
			inner = 620;
		}

		// Alternate direct samples with sites just inside a stand of trees.
		// Every adjusted point is checked again against the triangle and exclusion zones.
		for (int i; i < 64; i++)
		{
			float angle = bearing + Math.RandomFloat(-arc, arc);
			if (!TriangleFits(angle))
				continue;
			vector point = m_Wave.m_vCentre + vector.FromYaw(angle) * Math.RandomFloat(inner, 780);
			point[1] = m_World.GetSurfaceY(point[0], point[2]);
			if (i % 2 == 1)
			{
				Scan(point, 29);
				if (m_aPostTrees.IsEmpty())
					continue;
				point = m_aPostTrees.GetRandomElement() - vector.FromYaw(angle + Math.RandomFloat(-24, 24)) * Math.RandomFloat(11, 14.5);
				vector radial = point - m_Wave.m_vCentre;
				radial[1] = 0;
				float radius = radial.Length();
				if (radius < inner || radius > 780 || vector.Dot(radial, vector.FromYaw(bearing)) < radius * Math.Cos(arc * Math.DEG2RAD))
					continue;
				angle = Math.Atan2(radial[0], radial[2]) * Math.RAD2DEG;
				if (!TriangleFits(angle))
					continue;
				point[1] = m_World.GetSurfaceY(point[0], point[2]);
			}
			if (vector.DistanceXZ(point, m_Wave.m_vCore) < 1240 || !m_Wave.Level(point))
				continue;
			Scan(point, 29);
			int front = FrontCover(point, angle);
			if (front < 2)
				continue;
			int score = m_iNearTrees * 12 + Math.Min(m_iTrees, 24) + front * 6;
			if (score <= best || !m_Wave.ClearOfPlayers(point, 190) || !m_Placement.ClearSite(point, 3, 3))
				continue;
			int pieces = count;
			float turn = rotation;
			if (!Layout(point, angle + turn, pieces, false, null))
			{
				if (count == 3 || (m_iSectorPass == 0 && m_iRotations < 3) || !Layout(point, angle, 3, false, null))
					continue;
				pieces = 3;
				turn = 0;
			}
			plan.Count = pieces;
			plan.Rotation = turn;
			best = score;
			plan.Trees = m_iTrees;
			plan.NearTrees = m_iNearTrees;
			plan.FrontTrees = front;
			plan.Site = point;
			plan.Yaw = angle;
			if (m_iNearTrees >= 4 && m_iTrees >= 12)
				break;
		}
		return best >= 0;
	}

	//------------------------------------------------------------------------------------------------
	bool Post(out vector site, array<vector> positions, array<IEntity> props)
	{
		if (m_aPlans.Count() != POST_COUNT || !NeedsPost())
			return false;
		TLP_DominationPostPlan plan = m_aPlans[m_iPlaced];
		site = plan.Site;
		float yaw = plan.Yaw;
		if (!m_Wave.ClearOfPlayers(site, 190) || !Layout(site, yaw + plan.Rotation, plan.Count, true, props))
			return false;
		vector forward = vector.FromYaw(yaw);
		vector right = vector.FromYaw(yaw + 90);
		vector first = site - right * 1.9 + forward * 2;
		vector second = site + right * 1.9 + forward * 2;
		first[1] = m_World.GetSurfaceY(first[0], first[2]);
		second[1] = m_World.GetSurfaceY(second[0], second[2]);
		if (!Clear(first) || !Clear(second))
			return false;
		positions.Insert(first + vector.Up * 0.05);
		positions.Insert(second + vector.Up * 0.05);
		PrintFormat("Domination | Perimeter post %1/%2 at %3 yaw=%4 trees=%5 within15=%6 trenches=%7 radius=%8 front=%9", m_iPlaced + 1, POST_COUNT, site, yaw, plan.Trees, plan.NearTrees, plan.Count, vector.DistanceXZ(site, m_Wave.m_vCentre), plan.FrontTrees);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// The personal trench extends farther forward than the straight bank.
	// Keep the rear open on the three-piece layout and leave walking gaps at the corners.
	protected bool Layout(vector site, float yaw, int count, bool build, array<IEntity> props)
	{
		float step = 90;
		if (count == 5)
			step = 72;
		for (int i; i < count; i++)
		{
			float angle = yaw + step * i;
			if (count == 3 && i == 2)
				angle = yaw - 90;
			float radius = 7.4;
			ResourceName prefab = BANK;
			if (i == 0)
			{
				radius = 5.65;
				prefab = PIT;
			}
			vector point = site + vector.FromYaw(angle) * radius;
			point[1] = m_World.GetSurfaceY(point[0], point[2]);
			if (!build)
			{
				if (!m_Placement.ClearSite(point, 4, 3))
					return false;
				continue;
			}
			IEntity prop = Earthwork(prefab, point, angle + Math.RandomFloat(-4, 4));
			if (!prop)
				return false;
			props.Insert(prop);
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Commit()
	{
		m_iPlaced++;
	}
}
