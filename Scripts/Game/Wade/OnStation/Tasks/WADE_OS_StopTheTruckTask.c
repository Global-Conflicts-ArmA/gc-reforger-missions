//! A truck full of farm workers drives toward a minefield, and nobody can reach the driver.
class WADE_OS_StopTheTruckTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected WADE_OS_Ride m_Truck;
	protected float m_fMines;
	protected float m_fBlocked;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_StopTheTruckTask()
	{
		SetName("stoptruck", "Stop That Truck", WADE_OS_EKind.SPECIAL);
		m_eWant = WADE_OS_EWant.HOVER;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Sapper 2";
		m_Road = PlanRoad(4200, 800);
		if (!m_Road)
			m_Road = PlanRoad(3200, 800);

		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading;
		m_fMines = m_Road.m_fLength - 260;
		vector mines = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_fMines, heading);
		vector end = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_Road.m_fLength, heading);
		AddRide(m_US, "engineers", WADE_OS_Prefabs.US_HUMVEE_COVERED, WADE_OS_Tools.Offset(end, heading + 90, 5), heading + 180, false);
		AddFriends("Sapper 2", m_US.Guards(4), WADE_OS_Tools.Offset(end, heading - 90, 5), heading + 180, WADE_OS_ELayout.LINE, 4);
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 40, heading);
		m_Truck = AddRide(m_Civilians, "farm truck", WADE_OS_Prefabs.CIV_TRUCK, place, heading, true, false, WADE_OS_Side.Many(WADE_OS_Prefabs.CIV_WORKER, 6));
		m_Truck.m_bVital = true;

		Note("truck", place, "Farm truck");
		Note("mines", mines, "Mines on the road");
		Call("Saber, Sapper 2. We've just found a whole nest of mines on the road at " + Describe(mines) + ". And now somebody tells me there's an orange truck full of farm workers coming down that road from " + Describe(place) + ". The driver has no radio, and we're on the wrong side of the mines. Can you get in his way, over?");
		Brief("An orange farm truck with seven people on board is driving from " + At("truck") + " toward " + Link("mines", "a stretch of road full of mines") + ". Nobody can warn the driver.",
			"Stop the truck before it gets to the mines. Do not hurt anybody.",
			"Get in front of it and hover low over the road, or land on it. Within 80 meters and below 12 meters he will understand after a few seconds. Warning shots will only make him drive faster.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Truck.IsReady() || (!IsCrewNear(m_vFocus, 2600) && m_fClock < 150))
			return;

		m_Truck.Drive(m_Road.m_aPoints, 40);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	//! A Kiowa low over the road in front of the truck.
	protected bool IsBlocked()
	{
		if (!m_Truck.m_Body)
			return false;

		vector place = m_Truck.Where();
		float heading = WADE_OS_Tools.HeadingOf(m_Truck.m_Body.GetWorldTransformAxis(2));
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(place) > 80 || aircraft.GetHeight() > 12 || aircraft.GetSpeed() > 45)
				continue;

			if (aircraft.IsGhost() || WADE_OS_Tools.TurnBetween(heading, WADE_OS_Tools.HeadingTo(place, aircraft.Where())) < 40)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Truck.Where();
		if (Every("mark", 12))
			Note("truck", m_vFocus, "Farm truck");

		if (m_Truck.IsWrecked() || m_Truck.CountCrew() < 6)
		{
			Lose("Sapper 2", "What have you done? You were supposed to stop them, not to kill them! Get out of my sight, Saber.");
			return;
		}

		float left = m_fMines - m_Truck.GetWayDone();
		if (left < 25)
		{
			Blast(WADE_OS_Prefabs.BLAST_LARGE, m_vFocus);
			Lose("Sapper 2", "No, no, no... They drove right into it. We're going in on foot to see if anyone is left. Sapper 2 out.");
			return;
		}

		if (left < 1300 && Once("halfway"))
			Say("I can hear the truck already. He's singing. Hurry up, Saber.");

		if (left < 500 && Once("close"))
			Say("We're waving, but he's waving back! Get in front of him, now!");

		if (IsBlocked())
			m_fBlocked += 1;

		if (m_fBlocked < 4)
			return;

		m_Truck.Halt();
		Say("He's braking! He's braking!");
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (StageTime() < 9)
			return;

		Win("Sapper 2", "The truck stands, and the driver is shouting at you with both hands. One of my people is explaining it to him right now... He's stopped shouting. Thank you, Saber.");
	}
}
