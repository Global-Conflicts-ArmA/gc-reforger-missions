//! What the men of a squad do.
enum WADE_IZ_EJob
{
	HOUSE, // Stand in the houses and stay there
	PATROL, // Walk around inside the square
	CAR, // Drive around inside the square
	ARMOR
}

//! Insurgency on Zargabad: insurgents of one square. The square remembers how many are left while nobody is near.
class WADE_IZ_Squad
{
	protected static const float HOUSE_RADIUS = 50;
	protected static const int FEWEST_STOPS = 5;
	protected static const int MOST_STOPS = 7;

	protected WADE_IZ_DirectorComponent m_Director;
	protected WADE_IZ_Square m_Square;
	protected WADE_IZ_EJob m_eJob;
	protected int m_iWaiting;
	protected SCR_AIGroup m_Group;
	protected IEntity m_Vehicle;
	protected ref array<IEntity> m_aMen = {};
	protected ref array<AIWaypoint> m_aWaypoints = {};
	protected vector m_vStart;

	//------------------------------------------------------------------------------------------------
	void WADE_IZ_Squad(WADE_IZ_DirectorComponent director, WADE_IZ_Square square, WADE_IZ_EJob job, int men)
	{
		m_Director = director;
		m_Square = square;
		m_eJob = job;
		m_iWaiting = men;
		m_vStart = square.GetRandomPlace();
	}

	//------------------------------------------------------------------------------------------------
	WADE_IZ_EJob GetJob()
	{
		return m_eJob;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWaiting()
	{
		return m_iWaiting > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody alive, also those still to appear.
	int CountLeft()
	{
		return m_iWaiting + m_aMen.Count();
	}

	//------------------------------------------------------------------------------------------------
	array<IEntity> GetMen()
	{
		return m_aMen;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds one man, or a vehicle with its whole crew.
	void SpawnNext()
	{
		if (m_iWaiting <= 0)
			return;

		if (!m_Group)
			MakeGroup();

		if (!m_Group)
		{
			m_iWaiting = 0;
			return;
		}

		if (m_eJob == WADE_IZ_EJob.CAR || m_eJob == WADE_IZ_EJob.ARMOR)
		{
			SpawnCrew();
			m_iWaiting = 0;
		}
		else
		{
			SpawnMan();
			m_iWaiting--;
		}

		if (m_iWaiting == 0 && m_eJob != WADE_IZ_EJob.HOUSE)
			GiveRounds();
	}

	//------------------------------------------------------------------------------------------------
	protected void MakeGroup()
	{
		SCR_AIGroup.IgnoreSpawning(true);
		m_Group = SCR_AIGroup.Cast(WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.FIGHTER_GROUP, m_vStart, 0));
		SCR_AIGroup.IgnoreSpawning(false);
		if (m_Group)
			m_Group.SetDeleteWhenEmpty(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnMan()
	{
		vector spot;
		float heading = Math.RandomFloat(0, 360);
		ResourceName prefab;
		if (m_eJob == WADE_IZ_EJob.HOUSE)
		{
			FindRoom(spot);
			heading = WADE_INS_Tools.HeadingTo(m_Square.GetCenter(), spot);
			prefab = WADE_IZ_Prefabs.GetGuard();
		}
		else
		{
			FindGround(m_vStart, 10, spot);
			prefab = WADE_IZ_Prefabs.GetMan();
		}

		IEntity man = WADE_INS_Tools.SpawnAt(prefab, spot, heading);
		if (!man)
			return;

		m_Group.AddAIEntityToGroup(man);
		Add(man);
	}

	//------------------------------------------------------------------------------------------------
	//! A random house of the square. Squares without houses put their men in the open.
	protected void FindRoom(out vector spot)
	{
		float heading;
		if (!m_Director.GetHouses().FindRoom(m_Square.GetCenter(), HOUSE_RADIUS, spot, heading))
			FindGround(m_Square.GetRandomPlace(), 25, spot);
	}

	//------------------------------------------------------------------------------------------------
	protected void FindGround(vector place, float radius, out vector spot)
	{
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, place, radius, 0.6, 2))
			spot = WADE_INS_Tools.Ground(place);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnCrew()
	{
		ResourceName prefab = WADE_IZ_Prefabs.GetCar();
		if (m_eJob == WADE_IZ_EJob.ARMOR)
			prefab = WADE_IZ_Prefabs.ARMOR;

		vector spot;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, m_Square.GetCenter(), 50, 3.5, 3))
			spot = WADE_INS_Tools.Ground(m_Square.GetCenter());

		m_Vehicle = WADE_INS_Tools.SpawnOnGround(prefab, spot, Math.RandomFloat(0, 360));
		if (!m_Vehicle)
			return;

		array<BaseCompartmentSlot> seats = {};
		WADE_IZ_Vehicles.CollectSeats(m_Vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() == ECompartmentType.CARGO)
				continue;

			AIGroup group = m_Group;
			IEntity man = seat.SpawnCharacterInCompartment(WADE_IZ_Prefabs.GetMan(), group);
			if (man)
				Add(man);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Add(IEntity man)
	{
		m_aMen.Insert(man);
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(man.FindComponent(SCR_AICombatComponent));
		if (combat)
			combat.SetAISkill(EAISkill.ROOKIE);
	}

	//------------------------------------------------------------------------------------------------
	//! Random points inside the square, over and over.
	protected void GiveRounds()
	{
		array<AIWaypoint> stops = {};
		int count = Math.RandomIntInclusive(FEWEST_STOPS, MOST_STOPS);
		for (int i = 0; i < count; i++)
		{
			AIWaypoint stop = MakeWaypoint(WADE_IZ_Prefabs.WALK, m_Square.GetRandomPlace());
			if (stop)
				stops.Insert(stop);
		}

		AIWaypointCycle cycle = AIWaypointCycle.Cast(MakeWaypoint(WADE_IZ_Prefabs.CYCLE, m_Square.GetCenter()));
		if (!cycle || stops.IsEmpty())
			return;

		cycle.SetWaypoints(stops);
		cycle.SetRerunCounter(-1);
		m_Group.AddWaypoint(cycle);
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint MakeWaypoint(ResourceName prefab, vector place)
	{
		AIWaypoint waypoint = AIWaypoint.Cast(WADE_INS_Tools.SpawnAt(prefab, WADE_INS_Tools.Ground(place), 0));
		if (!waypoint)
			return null;

		waypoint.SetCompletionRadius(10);
		m_aWaypoints.Insert(waypoint);
		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second. Hands the dead over to the director.
	void Update()
	{
		for (int i = m_aMen.Count() - 1; i >= 0; i--)
		{
			IEntity man = m_aMen[i];
			if (WADE_INS_Tools.IsAlive(man))
				continue;

			m_aMen.RemoveOrdered(i);
			if (man)
				m_Director.OnFighterKilled(man);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the living out of the world.
	//! \return how many of them come back when players do
	int Remove()
	{
		int left = CountLeft();
		bool mounted = m_eJob == WADE_IZ_EJob.CAR || m_eJob == WADE_IZ_EJob.ARMOR;
		if (mounted && m_iWaiting == 0 && WADE_INS_Tools.IsWrecked(m_Vehicle))
			left = 0;

		// The round trip comes after its stops, and has to go before them.
		for (int i = m_aWaypoints.Count() - 1; i >= 0; i--)
		{
			AIWaypoint waypoint = m_aWaypoints[i];
			if (waypoint && m_Group)
				m_Group.RemoveWaypoint(waypoint);

			SCR_EntityHelper.DeleteEntityAndChildren(waypoint);
		}

		foreach (IEntity man : m_aMen)
		{
			WADE_INS_Tools.Remove(man);
		}

		// A vehicle the platoon took or wrecked stays.
		if (m_Vehicle && WADE_INS_Tools.IsWrecked(m_Vehicle))
			m_Director.AddWreck(m_Vehicle);
		else if (m_Vehicle && !WADE_IZ_Vehicles.HasPlayer(m_Vehicle) && left > 0)
			WADE_INS_Tools.Remove(m_Vehicle);

		WADE_INS_Tools.Remove(m_Group);
		m_aWaypoints.Clear();
		m_aMen.Clear();
		m_iWaiting = 0;
		m_Group = null;
		m_Vehicle = null;
		return left;
	}
}
