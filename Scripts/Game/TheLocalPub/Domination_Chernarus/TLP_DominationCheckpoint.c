// Server-only planner. BaseRoad exposes width and polyline, without a road class.
class TLP_DominationCheckpoint
{
	protected static const ResourceName BAG = "{6EDAC82F356D1100}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomCheckBag.et";
	protected static const ResourceName WIRE = "{6EDAC82F356D1150}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomCheckLongWire.et";
	protected static const ResourceName BUNKER = "{6EDAC82F356D1140}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomCheckBunker.et";
	protected static const ResourceName TALL = "{6EDAC82F356D1160}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomCheckTallBag.et";
	protected static const ResourceName TRAP = "{6EDAC82F356D1120}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomCheckTrap.et";
	protected static const ResourceName TENT = "{6EDAC82F356D1130}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Props/Defences/TLP_Chernodomi_DomCheckTent.et";

	protected TLP_DominationWave m_Wave;
	protected ref TLP_DominationPlacement m_Placement;
	protected ref array<BaseRoad> m_aRoads = {};
	protected ref array<vector> m_aPoints = {};
	protected ref array<vector> m_aSites = {};
	protected ref array<float> m_aAngles = {};
	protected ref array<ResourceName> m_aTypes = {};
	protected int m_iSegment;
	protected float m_fDistance;
	protected float m_fWidth;
	protected int m_iTried;
	vector m_vSite;
	float m_fYaw;
	ref array<vector> m_aGuards = {};
	vector m_vAT;

	void TLP_DominationCheckpoint(TLP_DominationWave wave)
	{
		m_Wave = wave;
		m_Placement = new TLP_DominationPlacement(wave);
		ChimeraAIWorld world = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!world || !world.GetRoadNetworkManager())
			return;
		vector extent = "800 1000 800";
		world.GetRoadNetworkManager().GetRoadsInAABB(wave.m_vCentre - extent, wave.m_vCentre + extent, m_aRoads);
	}

	protected bool NextRoad()
	{
		int best = -1;
		m_fWidth = -1;
		foreach (int i, BaseRoad road : m_aRoads)
		{
			if (road && road.GetWidth() > m_fWidth)
			{
				m_fWidth = road.GetWidth();
				best = i;
			}
		}
		if (best < 0)
			return false;
		m_aPoints.Clear();
		m_aRoads[best].GetPoints(m_aPoints);
		m_aRoads.Remove(best);
		m_iSegment = 1;
		m_fDistance = Math.RandomFloat(0, 12);
		return true;
	}

	// Carry sample spacing across short segments. Limit both traces and polyline work per frame.
	bool Advance()
	{
		int tested;
		for (int i; i < 200 && tested < 8; i++)
		{
			if (m_iSegment >= m_aPoints.Count())
			{
				if (!NextRoad())
				{
					PrintFormat("Domination | No clear checkpoint shoulder after %1 samples", m_iTried);
					return true;
				}
				continue;
			}
			vector start = m_aPoints[m_iSegment - 1];
			vector delta = m_aPoints[m_iSegment] - start;
			delta[1] = 0;
			float length = delta.Length();
			if (length <= m_fDistance)
			{
				m_fDistance -= length;
				m_iSegment++;
				continue;
			}
			vector site = start + delta * (m_fDistance / length);
			m_fDistance += 12;
			if (vector.DistanceXZ(site, m_Wave.m_vCentre) > 755 || vector.DistanceXZ(site, m_Wave.m_vCore) < 1195)
				continue;
			site[1] = GetGame().GetWorld().GetSurfaceY(site[0], site[2]);
			if (m_Wave.m_vFirstCheckpoint != vector.Zero)
			{
				vector first = m_Wave.m_vFirstCheckpoint - m_Wave.m_vCentre;
				vector candidate = site - m_Wave.m_vCentre;
				first[1] = 0;
				candidate[1] = 0;
				if (vector.DistanceXZ(site, m_Wave.m_vFirstCheckpoint) < 500 || vector.Dot(first, candidate) > 0)
					continue;
			}
			if (!m_Wave.ClearOfPlayers(site, 225))
				continue;
			tested++;
			m_iTried++;
			m_vSite = site;
			m_fYaw = Math.Atan2(delta[0], delta[2]) * Math.RAD2DEG;
			if (Plan())
				return true;
		}
		return false;
	}

	protected vector Ground(vector point)
	{
		point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
		return point;
	}

	protected bool Reserve(ResourceName prefab, vector point, float yaw, int radius, float height)
	{
		point = Ground(point);
		// ClearSite checks the square's diagonal against every nearby segment plus a 2 m verge.
		if (!m_Placement.ClearSite(point, radius, height))
			return false;
		m_aSites.Insert(point);
		m_aAngles.Insert(yaw);
		m_aTypes.Insert(prefab);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Shoulder(vector along, vector across, float edge, float facing)
	{
		vector verge = m_vSite + across * edge;
		vector window = verge + across * 6.7 + along * 4;
		vector guard = Ground(window - along * 1.65);
		if (!m_Placement.ClearSite(guard, 2, 2))
			return false;
		if (m_aTypes.IsEmpty())
			m_vAT = guard + vector.Up * 0.05;

		// One low firing position, tall front and returns, then a roofed green bunker.
		if (!Reserve(BAG, window, facing, 2, 2))
			return false;
		if (!Reserve(TALL, window + across * 3.35, facing, 2, 2))
			return false;
		if (!Reserve(TALL, window - across * 1.45 - along * 2.24, facing + 90, 2, 2))
			return false;
		if (!Reserve(BUNKER, verge + across * 14.2 + along * 2.5, facing, 4, 4))
			return false;
		if (!Reserve(TALL, verge + across * 15.9 - along * 1.65, facing + 90, 2, 2))
			return false;

		// Rear U, open at both flanks. Keep a passage to the tent.
		vector rear = verge + across * 7.2 - along * 8;
		for (int panel; panel < 3; panel++)
		{
			if (!Reserve(TALL, rear + across * (panel * 3.35), facing + 180, 2, 2))
				return false;
		}
		if (!Reserve(TALL, rear - across * 1.45 + along * 1.85, facing + 90, 2, 2))
			return false;
		if (!Reserve(TALL, rear + across * 8.15 + along * 1.85, facing + 90, 2, 2))
			return false;

		// Each long coil spans 3.45 m on local Z. Overlap the ends on sloping ground.
		vector wire = verge + across * 5.6 + along * 8;
		for (int i; i < 6; i++)
		{
			if (!Reserve(WIRE, wire, facing + 90, 2, 2))
				return false;
			wire += across * 3.12;
		}
		for (int trap; trap < 3; trap++)
		{
			float offset = 6 + trap * 6 + Math.RandomFloat(-0.9, 0.9);
			vector obstacle = verge + across * offset + along * Math.RandomFloat(10.7, 13.3);
			if (!Reserve(TRAP, obstacle, Math.RandomFloat(0, 360), 2, 2))
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Plan()
	{
		m_aSites.Clear();
		m_aAngles.Clear();
		m_aTypes.Clear();
		m_aGuards.Clear();
		vector along = vector.FromYaw(m_fYaw);
		vector across = vector.FromYaw(m_fYaw + 90);
		float edge = Math.Max(2, m_fWidth * 0.5);
		if (!Shoulder(along, across, edge, m_fYaw))
			return false;
		if (!Shoulder(along * -1.0, across * -1.0, edge, m_fYaw + 180))
			return false;
		// Include the full camouflaged HQ foundation, with space behind the wire for access.
		for (float flank = 1.0; flank >= -1.0; flank -= 2.0)
		{
			vector tent = m_vSite + across * (flank * (edge + 20)) - along * (flank * 19);
			if (Reserve(TENT, tent, m_fYaw - 90 * flank, 9, 6))
				return true;
		}
		return false;
	}

	// Probe the actual roof and standing clearance, including terrain tilt.
	protected bool BunkerGuard(IEntity bunker, float yaw)
	{
		BaseWorld world = GetGame().GetWorld();
		TraceParam roof = new TraceParam();
		roof.Flags = TraceFlags.ENTS;
		roof.LayerMask = EPhysicsLayerDefs.Projectile;
		TraceBox body = new TraceBox();
		body.Flags = TraceFlags.ENTS;
		body.LayerMask = roof.LayerMask;
		body.Mins = "-0.33 0 -0.33";
		body.Maxs = "0.33 1.72 0.33";
		for (int i; i < 25; i++)
		{
			vector point = Ground(bunker.GetOrigin() + vector.FromYaw(yaw + i * 137.508) * (i * 0.05));
			roof.Start = point + vector.Up * 1.78;
			roof.End = point + vector.Up * 4;
			if (world.TraceMove(roof, null) >= 1 || roof.TraceEnt != bunker)
				continue;
			body.Start = point + vector.Up * 0.09;
			body.End = body.Start + vector.Up * 0.03;
			if (world.TraceMove(body, null) < 1)
				continue;
			m_aGuards.Insert(point + vector.Up * 0.04);
			return true;
		}
		PrintFormat("Domination | Checkpoint bunker has no standing room at %1", bunker.GetOrigin());
		return false;
	}

	bool Build(TLP_DominationField field, array<IEntity> props)
	{
		if (m_aTypes.IsEmpty() || m_aTypes[m_aTypes.Count() - 1] != TENT || !m_Wave.ClearOfPlayers(m_vSite, 225))
			return false;
		foreach (int i, ResourceName prefab : m_aTypes)
		{
			IEntity prop = field.Earthwork(prefab, m_aSites[i], m_aAngles[i], prefab == TRAP);
			if (!prop)
				return false;
			props.Insert(prop);
			if (prefab == BUNKER && !BunkerGuard(prop, m_aAngles[i]))
				return false;
		}
		if (m_aGuards.Count() != 2)
			return false;
		PrintFormat("Domination | Checkpoint at %1 width=%2 yaw=%3 tent=%4 samples=%5 props=%6", m_vSite, m_fWidth, m_fYaw, m_aSites[m_aSites.Count() - 1], m_iTried, m_aTypes.Count());
		return true;
	}
}
