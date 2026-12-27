//! Three pickup-style gun trucks shoot up one post after another. They never stay in one place.
class WADE_OS_TechnicalsTask : WADE_OS_Task
{
	protected ref array<WADE_OS_Ride> m_aCars = {};
	protected ref array<ref WADE_OS_Road> m_aLoops = {};
	protected ref map<string, bool> m_mBack = new map<string, bool>();
	protected int m_iStopped;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_TechnicalsTask()
	{
		SetName("technicals", "Gun Trucks", WADE_OS_EKind.HUNT);
		SetSearch(400, 120);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		int count = 3;
		if (GetFlight().CountCrewed() < 2)
			count = 2;

		vector near = GetFlight().Where();
		for (int i = 0; i < 10 && m_aLoops.Count() < count; i++)
		{
			WADE_OS_Road road = GetSites().PickRoad(near, 2200, 3500);
			if (!road || vector.DistanceXZ(road.GetStart(), GetFlight().Where()) < 900)
				continue;

			bool apart = true;
			foreach (WADE_OS_Road other : m_aLoops)
			{
				if (vector.DistanceXZ(other.GetStart(), road.GetStart()) < 500)
					apart = false;
			}

			if (apart)
				m_aLoops.Insert(road);
		}

		if (m_aLoops.Count() < 2)
			return false;

		m_vFocus = m_aLoops[0].GetStart();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		foreach (int index, WADE_OS_Road loop : m_aLoops)
		{
			float heading;
			vector place = WADE_OS_Tools.PointAlong(loop.m_aPoints, 15, heading);
			WADE_OS_Ride car = AddRide(m_Enemy, "gun truck " + (index + 1), m_Enemy.m_aGunCars.GetRandomElement(), place, heading, true, true);
			car.Drive(loop.m_aPoints, 48);
			m_aCars.Insert(car);
			Note("car" + index, loop.At(0.5, heading), "Gun truck, seen here");
		}

		float direction;
		Call("Saber flight, Main. " + m_aCars.Count() + " gun trucks are racing around out there, shooting up everything on wheels. They hit a post and they're gone before anyone gets there. The latest sighting is at " + Describe(m_aLoops[0].At(0.5, direction)) + ". Run them down, over.");
		Brief("" + m_aCars.Count() + " small trucks with machine guns drive around on the roads and shoot at our posts. The grids below are where they were last seen.",
			"Find them and destroy them or kill their crews.",
			"They keep to the roads and drive fast. Main calls a new grid whenever somebody sees one. A gun truck turns its gun on a helicopter without thinking twice.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		int stopped;
		WADE_OS_Ride next;
		foreach (int index, WADE_OS_Ride car : m_aCars)
		{
			if (car.IsReady() && car.IsStopped())
			{
				stopped++;
				Forget("car" + index);
				continue;
			}

			if (!next || GetFlight().DistanceTo(car.Where()) < GetFlight().DistanceTo(next.Where()))
				next = car;

			// Up and down the same road.
			if (car.HasArrived())
			{
				bool back;
				m_mBack.Find(car.m_sName, back);
				m_mBack.Set(car.m_sName, !back);
				if (back)
					car.Drive(m_aLoops[index].m_aPoints, 48);
				else
					car.Drive(WADE_OS_Tools.Reversed(m_aLoops[index].m_aPoints), 48);
			}

			if (Every("sighting" + index, 80 + index * 25))
			{
				Note("car" + index, car.Where(), "Gun truck, last report");
				Main(Any({"New sighting: gun truck near " + Describe(car.Where()) + ".", "Somebody just saw one of them at " + Describe(car.Where()) + ", driving fast."}));
			}
		}

		if (next)
			m_vFocus = next.Where();

		if (stopped > m_iStopped && stopped < m_aCars.Count())
		{
			SetSearch(400, 120);
			Main("Scratch one gun truck. " + (m_aCars.Count() - stopped) + " to go.");
		}

		m_iStopped = stopped;
		if (stopped == m_aCars.Count())
			Win(WADE_OS_RadioComponent.BASE, Any({"That was the last gun truck. The roads are safe again, or as safe as they get. Good hunting, Saber.", "Main copies all of them stopped. Every driver on this island thanks you."}));
	}
}
