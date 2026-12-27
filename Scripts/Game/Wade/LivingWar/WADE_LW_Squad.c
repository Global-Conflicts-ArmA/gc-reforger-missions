//! Living war: the real soldiers of one group. The war keeps deciding where the group goes, the soldiers walk and fight,
//! and what happens to them goes back to the war.
class WADE_LW_Squad
{
	protected static const float LANE = 4; // Meters between two men on the march
	protected static const float HOP = 300; // Meters between two points of a route
	protected static const float CALM = 30; // Seconds without a threat until a fight is over
	protected static const float STUCK = 150; // Seconds without getting anywhere before the route is given again
	protected static const float COUNT_AMMO = 30;
	protected static const int WAIT_GROUND = 12; // Tries to wait for the ground to be loaded
	protected static const float REFILL = 5; // Seconds between two tries to add a man

	protected WADE_LW_War m_War;
	protected WADE_LW_Group m_Group;
	protected WADE_LW_Observers m_Observers;
	protected SCR_AIGroup m_Entity;
	protected ref array<ref WADE_LW_Soldier> m_aSoldiers = {};
	protected ref array<AIWaypoint> m_aWaypoints = {};

	//! Where the men appear, leader first, and which way they look.
	protected ref array<vector> m_aSpots = {};
	protected float m_fYaw;
	protected int m_iWaits;
	protected int m_iPick;
	protected bool m_bReady;
	protected int m_iSpawned;
	protected float m_fRefill;

	protected float m_fFar;
	protected float m_fBusy;
	protected float m_fStuck;
	protected float m_fLastAlong;
	protected float m_fSinceAmmo;
	protected float m_fSinceOrders;
	protected float m_fAmmo;
	//! What the last orders were for, so new ones are only given when something changed.
	protected string m_sOrders;

	//------------------------------------------------------------------------------------------------
	void WADE_LW_Squad(WADE_LW_War war, WADE_LW_Group group, WADE_LW_Observers observers)
	{
		m_War = war;
		m_Group = group;
		m_Observers = observers;
	}

	//------------------------------------------------------------------------------------------------
	WADE_LW_Group GetGroup()
	{
		return m_Group;
	}

	//------------------------------------------------------------------------------------------------
	//! False while it still looks for a place where nobody sees it appear.
	bool IsReady()
	{
		return m_bReady;
	}

	//------------------------------------------------------------------------------------------------
	bool IsFighting()
	{
		return m_fBusy > 0;
	}

	//------------------------------------------------------------------------------------------------
	int CountSoldiers()
	{
		return m_aSoldiers.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds for which nobody has been near.
	float CountFar(float seconds, bool far)
	{
		if (far)
			m_fFar += seconds;
		else
			m_fFar = 0;

		return m_fFar;
	}

	//------------------------------------------------------------------------------------------------
	//! Appearing
	//------------------------------------------------------------------------------------------------
	//! Call every second until it returns true. The group stays on the map and keeps moving until then.
	bool Prepare()
	{
		if (!m_Entity && !MakeEntity())
			return false;

		if (m_aSpots.IsEmpty())
		{
			PickSpots();
			m_iWaits = 0;
		}

		if (!IsGroundLoaded() && m_iWaits < WAIT_GROUND)
		{
			m_iWaits += 1;
			return false;
		}

		if (!SettleSpots())
		{
			m_aSpots.Clear();
			return false;
		}

		m_War.Wake(m_Group);
		m_Entity.SetOrigin(m_aSpots[0]);
		m_fAmmo = m_Group.m_fAmmo;
		m_bReady = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool MakeEntity()
	{
		Resource resource = Resource.Load(WADE_LW_Soldiers.GetGroup(m_Group.m_iSide));
		if (!resource || !resource.IsValid())
			return false;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = GetGround(m_Group.m_fX, m_Group.m_fZ);
		SCR_AIGroup.IgnoreSpawning(true);
		m_Entity = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params));
		SCR_AIGroup.IgnoreSpawning(false);
		if (!m_Entity)
			return false;

		m_Entity.SetDeleteWhenEmpty(false);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static vector GetGround(float x, float z)
	{
		return Vector(x, GetGame().GetWorld().GetSurfaceY(x, z), z);
	}

	//------------------------------------------------------------------------------------------------
	//! Each call tries somewhere else.
	protected void PickSpots()
	{
		int men = m_Group.m_iMen;
		if (m_Group.IsMoving() && m_Group.m_iLeg >= 0)
			PickMarch(men);
		else
			PickCamp(men);

		m_iPick += 1;
	}

	//------------------------------------------------------------------------------------------------
	//! On the road in two loose files. If the road is in view, a bit further back or ahead, or beside it.
	protected void PickMarch(int men)
	{
		WADE_LW_Leg leg = m_War.m_aLegs[m_Group.m_iLeg];
		float way = 1;
		if (m_War.GetLegTarget(m_Group) < m_Group.m_fAlong)
			way = -1;

		float shift = 0;
		float side = 0;
		if (m_iPick > 0)
		{
			shift = Math.RandomFloat(-150, 60);
			if (m_iPick % 2 == 0)
				side = Math.RandomFloat(-120, 120);
		}

		float along = Math.Clamp(m_Group.m_fAlong + shift * way, 0, leg.m_fLength);
		float x = leg.GetX(along);
		float z = leg.GetZ(along);
		float next = Math.Clamp(along + 10 * way, 0, leg.m_fLength);
		float dx = leg.GetX(next) - x;
		float dz = leg.GetZ(next) - z;
		float length = Math.Sqrt(dx * dx + dz * dz);
		if (length < 0.1)
		{
			dx = 0;
			dz = 1;
		}
		else
		{
			dx = dx / length;
			dz = dz / length;
		}

		m_fYaw = Math.Atan2(dx, dz) * Math.RAD2DEG;
		x += dz * side;
		z -= dx * side;
		for (int i = 0; i < men; i++)
		{
			float back = i * LANE;
			float file = 1.5;
			if (i % 2 == 0)
				file = -1.5;

			m_aSpots.Insert(GetGround(x - dx * back + dz * file, z - dz * back - dx * file));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Somewhere around the place, or beside the road for an ambush.
	protected void PickCamp(int men)
	{
		vector center;
		if (m_Group.m_iJob == WADE_LW_EJob.AMBUSH && m_Group.m_iLeg >= 0)
			center = FindAmbush();
		else
			center = GetNearby(m_Group.m_fX, m_Group.m_fZ, 15, 60 + Math.Min(m_iPick, 10) * 6);

		m_fYaw = Math.RandomFloat(0, 360);
		for (int i = 0; i < men; i++)
		{
			// a loose spiral, so nobody stands inside somebody else
			float angle = i * 2.4;
			float range = 2 * Math.Sqrt(i);
			m_aSpots.Insert(GetGround(center[0] + Math.Sin(angle) * range, center[2] + Math.Cos(angle) * range));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static vector GetNearby(float x, float z, float least, float most)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float range = Math.RandomFloat(least, most);
		return GetGround(x + Math.Sin(angle) * range, z + Math.Cos(angle) * range);
	}

	//------------------------------------------------------------------------------------------------
	//! A spot beside the road that looks down on it.
	protected vector FindAmbush()
	{
		vector road = GetGround(m_Group.m_fX, m_Group.m_fZ);
		vector best = road;
		float bestScore = -999;
		for (int i = 0; i < 10; i++)
		{
			vector spot = GetNearby(road[0], road[2], 45, 120);
			float score = Math.Min(spot[1] - road[1], 25) + Math.RandomFloat(0, 8);
			if (WADE_LW_Observers.CanSee(spot + "0 0.6 0", road + "0 1.2 0", null))
				score += 15;

			if (score > bestScore)
			{
				best = spot;
				bestScore = score;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected NavmeshWorldComponent GetNavmesh()
	{
		AIPathfindingComponent paths = AIPathfindingComponent.Cast(m_Entity.FindComponent(AIPathfindingComponent));
		if (!paths)
			return null;

		return paths.GetNavmeshComponent();
	}

	//------------------------------------------------------------------------------------------------
	//! The game loads the walkable ground in tiles, only where somebody asks for it.
	protected bool IsGroundLoaded()
	{
		NavmeshWorldComponent navmesh = GetNavmesh();
		if (!navmesh)
			return true;

		bool loaded = true;
		foreach (vector spot : m_aSpots)
		{
			if (navmesh.IsTileLoaded(spot))
				continue;

			loaded = false;
			if (!navmesh.IsTileRequested(spot))
				navmesh.LoadTileIn(spot);
		}

		return loaded;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts every spot on walkable ground. Returns false if this isn't a good place to appear.
	protected bool SettleSpots()
	{
		vector lead;
		if (!Settle(m_aSpots[0], lead))
			return false;

		int count = m_aSpots.Count();
		for (int i = 0; i < count; i++)
		{
			vector spot = m_aSpots[i];
			vector settled;
			if (!Settle(spot, settled))
				settled = lead + Vector(Math.RandomFloat(-1.5, 1.5), 0, Math.RandomFloat(-1.5, 1.5));

			m_aSpots[i] = settled;
		}

		foreach (vector place : m_aSpots)
		{
			if (!m_Observers.IsHidden(place))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Finds the nearest ground a man can stand on: not in water, not in a rock and not on a roof.
	protected bool Settle(vector spot, out vector settled)
	{
		BaseWorld world = GetGame().GetWorld();
		settled = spot;
		AIPathfindingComponent paths = AIPathfindingComponent.Cast(m_Entity.FindComponent(AIPathfindingComponent));
		if (paths && !paths.GetClosestPositionOnNavmesh(spot, "5 8 5", settled))
			return false;

		float ground = world.GetSurfaceY(settled[0], settled[2]);
		if (ground <= world.GetOceanBaseHeight() || Math.AbsFloat(settled[1] - ground) > 1.5)
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Men still missing in the world.
	int CountMissing()
	{
		if (!m_bReady)
			return 0;

		return Math.Max(m_Group.m_iMen - m_aSoldiers.Count(), 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Adds one man. Returns false if there is nobody to add right now.
	bool SpawnNext()
	{
		if (CountMissing() == 0 || !m_Entity)
			return false;

		vector spot;
		if (m_iSpawned < m_aSpots.Count())
			spot = m_aSpots[m_iSpawned];
		else if (!FindRefill(spot))
			return false;

		ResourceName man = WADE_LW_Soldiers.GetMan(m_Group.m_iSide, m_Group.m_iId, m_iSpawned);
		m_iSpawned += 1;
		Resource resource = Resource.Load(man);
		if (!resource || !resource.IsValid())
			return false;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(m_fYaw, 0, 0), params.Transform);
		params.Transform[3] = spot;
		ChimeraCharacter character = ChimeraCharacter.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params));
		if (!character)
			return false;

		m_Entity.AddAIEntityToGroup(character);
		m_aSoldiers.Insert(new WADE_LW_Soldier(character));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A replacement joins an awake group only where nobody looks, a short walk away.
	protected bool FindRefill(out vector spot)
	{
		float now = GetGame().GetWorld().GetWorldTime() / 1000;
		if (now < m_fRefill)
			return false;

		m_fRefill = now + REFILL;
		vector near = GetNearby(m_Group.m_fX, m_Group.m_fZ, 10, 60);
		return Settle(near, spot) && m_Observers.IsHidden(spot);
	}

	//------------------------------------------------------------------------------------------------
	//! Living
	//------------------------------------------------------------------------------------------------
	//! Call every second. Returns false once nobody is left.
	bool Update(float seconds)
	{
		CountLosses(false);
		if (!m_Group.IsAlive())
			return false;

		if (!m_aSoldiers.IsEmpty())
		{
			bool fighting = false;
			float share = m_fAmmo / 100;
			foreach (WADE_LW_Soldier soldier : m_aSoldiers)
			{
				soldier.HandOutAmmo(seconds, share);
				if (!fighting && soldier.IsFighting())
					fighting = true;
			}

			if (fighting)
				m_fBusy = CALM;
			else
				m_fBusy = Math.Max(m_fBusy - seconds, 0);

			vector position = GetPosition();
			m_War.Track(m_Group, position[0], position[2], m_fBusy > 0);
		}

		m_fSinceAmmo += seconds;
		if (m_fSinceAmmo >= COUNT_AMMO)
			CountAmmo();

		RunOrders(seconds);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the leader is, or the first man who can still stand.
	vector GetPosition()
	{
		foreach (WADE_LW_Soldier soldier : m_aSoldiers)
		{
			if (soldier.IsFit())
				return soldier.GetCharacter().GetOrigin();
		}

		foreach (WADE_LW_Soldier wounded : m_aSoldiers)
		{
			if (wounded.IsAlive())
				return wounded.GetCharacter().GetOrigin();
		}

		return GetGround(m_Group.m_fX, m_Group.m_fZ);
	}

	//------------------------------------------------------------------------------------------------
	//! Tells the war who fell. A group left behind also loses its men who lie unconscious.
	protected void CountLosses(bool leaving)
	{
		int lost = 0;
		for (int i = m_aSoldiers.Count() - 1; i >= 0; i--)
		{
			WADE_LW_Soldier soldier = m_aSoldiers[i];
			if (soldier.IsFit() || (!leaving && soldier.IsAlive()))
				continue;

			if (soldier.IsAlive())
				soldier.Delete();

			// the order matters: the first one leads
			m_aSoldiers.RemoveOrdered(i);
			lost += 1;
		}

		if (lost > 0)
			m_War.LoseReal(m_Group, lost);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the rounds the soldiers fired from the group's supply on the map.
	void CountAmmo()
	{
		m_fSinceAmmo = 0;
		if (m_aSoldiers.IsEmpty())
			return;

		float fired = 0;
		foreach (WADE_LW_Soldier soldier : m_aSoldiers)
		{
			float share = soldier.CountFired();
			fired += share;
		}

		if (fired > 0)
			m_War.UseAmmo(m_Group, fired / m_aSoldiers.Count() * m_fAmmo);
	}

	//------------------------------------------------------------------------------------------------
	//! Hands the group back to the map and takes the soldiers out of the world. The dead stay where they fell.
	void Remove()
	{
		if (m_bReady)
		{
			CountAmmo();
			CountLosses(true);
			m_War.PutToSleep(m_Group);
		}

		Vanish();
	}

	//------------------------------------------------------------------------------------------------
	//! Takes everything out of the world and tells the war nothing.
	void Vanish()
	{
		ClearOrders();
		foreach (WADE_LW_Soldier soldier : m_aSoldiers)
		{
			if (soldier.IsAlive())
				soldier.Delete();
		}

		m_aSoldiers.Clear();
		if (m_Entity)
			RplComponent.DeleteRplEntity(m_Entity, false);

		m_Entity = null;
		m_bReady = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Orders
	//------------------------------------------------------------------------------------------------
	protected void RunOrders(float seconds)
	{
		m_fSinceOrders += seconds;
		if (!m_Entity || m_aSoldiers.IsEmpty())
			return;

		bool march = m_Group.IsMoving() && m_Group.m_iLeg >= 0;
		if (!march || IsFighting() || Math.AbsFloat(m_Group.m_fAlong - m_fLastAlong) > 8)
		{
			m_fStuck = 0;
			m_fLastAlong = m_Group.m_fAlong;
		}
		else
		{
			m_fStuck += seconds;
		}

		string orders = DescribeOrders();
		bool idle = !m_Entity.GetCurrentWaypoint() && m_fSinceOrders > 20;
		if (orders == m_sOrders && m_fStuck < STUCK && !idle)
			return;

		// the soldiers finish a fight first, unless they are beaten
		if (IsFighting() && m_Group.m_iJob != WADE_LW_EJob.RETREAT && !m_sOrders.IsEmpty())
			return;

		m_sOrders = orders;
		m_fStuck = 0;
		m_fSinceOrders = 0;
		ClearOrders();
		if (march)
			OrderMarch();
		else if (!m_Group.IsMoving())
			OrderStay();
	}

	//------------------------------------------------------------------------------------------------
	protected string DescribeOrders()
	{
		if (!m_Group.IsMoving())
			return string.Format("stay %1 %2 %3", m_Group.m_iJob, m_Group.m_iPlace, m_Group.m_iLeg);

		return string.Format("march %1 %2 %3 %4", m_Group.m_iJob, m_Group.m_iLeg, m_Group.m_bBackward, m_Group.m_iStopLeg);
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearOrders()
	{
		foreach (AIWaypoint waypoint : m_aWaypoints)
		{
			if (waypoint && m_Entity)
				m_Entity.RemoveWaypoint(waypoint);
		}

		foreach (AIWaypoint old : m_aWaypoints)
		{
			if (old)
				SCR_EntityHelper.DeleteEntityAndChildren(old);
		}

		m_aWaypoints.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint MakeWaypoint(ResourceName name, vector position, float radius)
	{
		Resource resource = Resource.Load(name);
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = position;
		AIWaypoint waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params));
		if (!waypoint)
			return null;

		waypoint.SetCompletionRadius(radius);
		m_aWaypoints.Insert(waypoint);
		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	protected void Order(ResourceName name, vector position, float radius)
	{
		AIWaypoint waypoint = MakeWaypoint(name, position, radius);
		if (waypoint)
			m_Entity.AddWaypoint(waypoint);
	}

	//------------------------------------------------------------------------------------------------
	//! Along the road to the end of this leg. The war picks the next leg once they are there.
	protected void OrderMarch()
	{
		ResourceName name = WADE_LW_Soldiers.PATROL;
		if (m_Group.m_iJob == WADE_LW_EJob.RETREAT)
			name = WADE_LW_Soldiers.FORCED_MOVE;
		else if (m_Group.m_iJob == WADE_LW_EJob.ATTACK)
			name = WADE_LW_Soldiers.MOVE;

		WADE_LW_Leg leg = m_War.m_aLegs[m_Group.m_iLeg];
		float target = m_War.GetLegTarget(m_Group);
		float gap = target - m_Group.m_fAlong;
		int hops = Math.Ceil(Math.AbsFloat(gap) / HOP);
		for (int i = 1; i < hops; i++)
		{
			float along = m_Group.m_fAlong + gap * i / hops;
			Order(name, GetGround(leg.GetX(along), leg.GetZ(along)), 15);
		}

		Order(name, GetGround(leg.GetX(target), leg.GetZ(target)), 15);
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderStay()
	{
		vector center = GetGround(m_Group.m_fX, m_Group.m_fZ);
		if (m_Group.m_iLeg >= 0)
		{
			if (m_Group.m_iJob == WADE_LW_EJob.AMBUSH)
				center = GetAmbushPosition();

			Order(WADE_LW_Soldiers.DEFEND, center, 20);
			return;
		}

		WADE_LW_Place place = m_War.m_aPlaces[m_Group.m_iPlace];
		center = GetGround(place.m_fX, place.m_fZ);
		if (m_Group.m_iJob == WADE_LW_EJob.ATTACK && place.CanBeHeld() && place.m_iHolder != m_Group.m_iSide)
		{
			Order(WADE_LW_Soldiers.SEARCH, center, 80);
			return;
		}

		float rounds = 0.15;
		if (m_Group.m_iJob == WADE_LW_EJob.DEFEND)
			rounds = 0.45;
		else if (m_Group.m_iJob == WADE_LW_EJob.PATROL)
			rounds = 0.75;

		if (Math.RandomFloat(0, 1) < rounds)
			OrderRounds(place);
		else
			Order(WADE_LW_Soldiers.DEFEND, GetNearby(place.m_fX, place.m_fZ, 0, 40), 45);
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers who just appeared already lie where they should. Others walk up from the road first.
	protected vector GetAmbushPosition()
	{
		vector position = GetPosition();
		WADE_LW_Leg leg = m_War.m_aLegs[m_Group.m_iLeg];
		float roadX = leg.GetX(m_Group.m_fAlong);
		float roadZ = leg.GetZ(m_Group.m_fAlong);
		float distance = WADE_LW_War.Distance(position[0], position[2], roadX, roadZ);
		if (distance > 40 && distance < 160)
			return position;

		return FindAmbush();
	}

	//------------------------------------------------------------------------------------------------
	//! A relaxed walk around the place, over and over.
	protected void OrderRounds(WADE_LW_Place place)
	{
		array<AIWaypoint> points = {};
		int count = Math.RandomInt(3, 6);
		float angle = Math.RandomFloat(0, Math.PI2);
		for (int i = 0; i < count; i++)
		{
			angle += Math.PI2 / count;
			float range = Math.RandomFloat(30, 130);
			vector spot = GetGround(place.m_fX + Math.Sin(angle) * range, place.m_fZ + Math.Cos(angle) * range);
			vector settled;
			if (Settle(spot, settled))
				spot = settled;

			AIWaypoint point = MakeWaypoint(WADE_LW_Soldiers.PATROL, spot, 10);
			if (point)
				points.Insert(point);
		}

		AIWaypointCycle cycle = AIWaypointCycle.Cast(MakeWaypoint(WADE_LW_Soldiers.CYCLE, GetGround(place.m_fX, place.m_fZ), 10));
		if (!cycle || points.IsEmpty())
			return;

		cycle.SetWaypoints(points);
		cycle.SetRerunCounter(-1);
		m_Entity.AddWaypoint(cycle);
	}
}
