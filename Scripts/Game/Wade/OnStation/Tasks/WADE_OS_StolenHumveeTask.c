//! Somebody drives around in one of our own trucks. So do our own people.
class WADE_OS_StolenHumveeTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Stolen;
	protected ref WADE_OS_Column m_Patrol;
	protected ref WADE_OS_Road m_PatrolRoad;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_StolenHumveeTask()
	{
		SetName("stolen", "Stolen Humvee", WADE_OS_EKind.HUNT);
		SetSearch(400, 120);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = GetCallsign();
		m_Road = PlanRoad(4500, 1500);
		if (!m_Road)
			return false;

		float heading;
		for (int i = 0; i < 8; i++)
		{
			m_PatrolRoad = GetSites().PickRoad(m_Road.At(0.5, heading), 2500, 1800);
			if (m_PatrolRoad && vector.DistanceXZ(m_PatrolRoad.GetStart(), m_Road.GetStart()) > 500)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 20, heading);
		m_Stolen = AddRide(m_Enemy, "stolen Humvee", WADE_OS_Prefabs.US_HUMVEE_ARMED, place, heading, true, true, {m_Enemy.m_sRifleman, m_Enemy.m_sRifleman});
		m_Patrol = AddColumn(m_US, m_sCaller, {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_HUMVEE}, m_PatrolRoad, 50);
		Smoke(WADE_OS_Prefabs.FIRE_SMALL, WADE_OS_Tools.Offset(place, heading + 90, 12), 600);

		Note("start", place, "Stolen here");
		Note("patrol", m_Patrol.Where(), m_sCaller);
		Call("Saber, " + m_sCaller + ". This is embarrassing. Somebody drove off with one of our Humvees, the one with the big gun on top, at " + Describe(place) + ". They've already shot at a truck of ours with it. We're out looking for it too, two Humvees, so please don't mix us up, over.");
		Brief("An armed Humvee was stolen near " + Link("start", "this place") + " and is now used against us. " + m_sCaller + " is searching the roads with two Humvees of its own, last position " + At("patrol") + ".",
			"Find the stolen Humvee and destroy it.",
			"The stolen one drives alone. " + m_sCaller + " always drives two together, and its grid on this page is updated all the time. When in doubt, look at the uniforms.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Stolen.IsReady() || !m_Patrol.IsReady())
			return;

		m_Stolen.Drive(m_Road.m_aPoints, 44);
		m_Patrol.Drive(m_PatrolRoad.m_aPoints, 35);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Stolen.Where();
		if (Every("mark", 12))
			Note("patrol", m_Patrol.Where(), m_sCaller);

		if (m_Stolen.IsStopped())
		{
			Win(m_sCaller, Any({"That's our Humvee burning, isn't it? The captain is going to love this. Thanks, Saber.", "Good kill. We'll tell supply it was struck by lightning. Thank you, Saber."}));
			return;
		}

		foreach (WADE_OS_Ride ride : m_Patrol.m_aRides)
		{
			if (ride.IsReady() && ride.CountCrew() == 0)
			{
				Lose(m_sCaller, "Cease fire! Cease fire! That was us, Saber! Those were my people!");
				return;
			}
		}

		if (Every("track", 80))
		{
			Note("start", m_vFocus, "Seen here");
			Say(Any({"A farmer just saw a single Humvee near " + Describe(m_vFocus) + ", driving like a madman.", "New sighting, " + Describe(m_vFocus) + ". That's not us, Saber."}));
		}

		if (m_Stolen.HasArrived())
			Lose(m_sCaller, "It's gone, Saber. They've driven it into some barn by now. I'm not looking forward to the paperwork.");
	}
}
