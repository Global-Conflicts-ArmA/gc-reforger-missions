//! A mayor who dares to talk peace drives across the island. Others do not want him to arrive.
class WADE_OS_VipTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected ref WADE_OS_Ride m_Mayor;
	protected ref WADE_OS_Column m_Chase;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_VipTask()
	{
		SetName("mayor", "The Mayor's Trip", WADE_OS_EKind.ESCORT);
		m_fSpotRange = 500;
		m_fLimit = 2100;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_Enemy = WADE_OS_Side.Separatists();
		m_Road = PlanRoad(2600, 700);
		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = AddColumn(m_US, m_sCaller, {WADE_OS_Prefabs.US_HUMVEE_ARMED}, m_Road, 230);
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 206, heading);
		m_Mayor = AddRide(m_Civilians, "mayor", WADE_OS_Prefabs.CIV_CAR, place, heading, true, false, {WADE_OS_Prefabs.CIV_BUSINESSMAN});
		m_Mayor.m_bVital = true;
		m_Column.m_aRides.Insert(m_Mayor);
		place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 182, heading);
		m_Column.m_aRides.Insert(AddRide(m_US, m_sCaller + " rear", WADE_OS_Prefabs.US_HUMVEE, place, heading, true, false, m_US.Guards(3)));

		vector point = m_Road.At(0.72, heading);
		vector hide;
		if (WADE_OS_Tools.FindOverlook(point, 70, 150, heading + 90, 60, hide))
			AddEnemies("ambush", m_Enemy.Squad(Scale(7)), hide, WADE_OS_Tools.HeadingTo(hide, point), WADE_OS_ELayout.LINE, 6).Guard(hide, 14);

		Note("car", m_Mayor.Where(), "The mayor's car");
		Note("end", m_Road.GetEnd(), "Destination");
		Call("Saber, " + m_sCaller + ". We have the mayor with us, the one who wants to talk about a ceasefire. He insists on using his own car. It sits between our two Humvees at " + Describe(m_Mayor.Where()) + ". We're taking him to " + Describe(m_Road.GetEnd()) + ". Some people would pay a lot to stop this, over.");
		Brief("A local mayor is on his way to ceasefire talks. His private car drives between two Humvees of " + m_sCaller + ", starting at " + At("car") + ".",
			"Protect the mayor's car until it reaches " + Link("end", "the meeting place") + ".",
			"The Humvees can take a hit. The mayor's car cannot. Expect trouble from the front and from behind.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1200) || !m_Column.IsReady())
			return;

		Say("Good, you're here. The mayor waves at you. We're moving.");
		m_Column.Drive(m_Road.m_aPoints, 38);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Mayor.Where();
		if (Every("mark", 12))
			Note("car", m_vFocus, "The mayor's car");

		if (m_Mayor.IsWrecked() || m_Mayor.CountCrew() == 0)
		{
			Lose(m_sCaller, "They got the mayor. He's dead, Saber. There won't be any talks.");
			return;
		}

		if (!m_Mayor.CanDrive() || m_Column.CountDriving() == 0)
		{
			Lose(m_sCaller, "The mayor's car is finished, and so is his courage. We're turning around on foot. The talks are off, Saber.");
			return;
		}

		DriveCarefully(m_Column, 290);
		if (!m_Chase && m_Mayor.GetWayDone() > m_Road.m_fLength * 0.3)
			StartChase();

		if (m_Chase && !m_Said.Contains("chase over"))
		{
			if (m_Chase.CountStopped() == m_Chase.m_aRides.Count() && m_Chase.IsReady())
			{
				Once("chase over");
				Forget("chase");
				Say("Nobody behind us anymore. Thank you, Saber. The mayor wants to know your names.");
			}
			else if (Every("chase", 15))
			{
				Note("chase", m_Chase.Where(), "Gun trucks");
			}
		}

		if (m_Mayor.GetWayLeft() < 60 || m_Mayor.HasArrived())
			Win(m_sCaller, "The mayor is out of the car and shaking hands. If there's peace here one day, a piece of it is yours, Saber.");
	}

	//------------------------------------------------------------------------------------------------
	protected void StartChase()
	{
		array<ResourceName> cars = {m_Enemy.m_aGunCars.GetRandomElement()};
		if (GetFlight().CountCrewed() > 1)
			cars.Insert(m_Enemy.m_aGunCars.GetRandomElement());

		m_Chase = AddColumn(m_Enemy, "chasers", cars, m_Road, 40);
		m_Chase.Drive(m_Road.m_aPoints, 58);
		Note("chase", m_Chase.Where(), "Gun trucks");
		Say("Saber, there's dust behind us! Gun trucks on the road, closing fast! Get rid of them before they reach the mayor!");
	}
}
