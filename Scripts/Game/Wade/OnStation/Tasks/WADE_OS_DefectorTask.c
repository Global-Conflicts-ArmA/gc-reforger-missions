//! An officer has had enough and drives toward our lines. His old friends are right behind him.
class WADE_OS_DefectorTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Car;
	protected ref WADE_OS_Column m_Chase;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DefectorTask()
	{
		SetName("defector", "The Defector", WADE_OS_EKind.ESCORT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Enemy = WADE_OS_Side.Russians();
		m_Road = PlanRoad(3600, 1000);
		if (!m_Road)
			m_Road = PlanRoad(3000, 1000);

		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 330, heading);
		// Faction of the driver: nobody of his own side shoots at him before the chase begins.
		m_Car = AddRide(m_Civilians, "defector", WADE_OS_Prefabs.CIV_VAN, place, heading);
		m_Car.m_bVital = true;
		array<ResourceName> cars = {WADE_OS_Prefabs.RU_JEEP_PKM, WADE_OS_Prefabs.RU_TIGR_PKM};
		if (GetFlight().CountCrewed() < 2)
			cars = {WADE_OS_Prefabs.RU_JEEP_PKM};

		m_Chase = AddColumn(m_Enemy, "chasers", cars, m_Road, 60);

		vector end = m_Road.GetEnd();
		AddRide(m_US, "checkpoint", WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Tools.Offset(end, heading + 90, 7), heading + 180, false, true);
		AddFriends(GetCallsign(), m_US.Guards(4), WADE_OS_Tools.Offset(end, heading - 90, 7), heading + 180, WADE_OS_ELayout.LINE, 4);

		Note("car", place, "White van");
		Note("end", end, "Our checkpoint");
		Call("Saber flight, Main. One of their staff officers wants to change sides, and he picked today. He's in a civilian van near " + Describe(place) + ", driving toward our checkpoint at " + Describe(end) + ". They know. Two gun trucks are after him. Protect the van, stop the others, over.");
		Brief("An enemy staff officer is driving to our lines in " + Link("car", "a civilian van") + ". Gun trucks are chasing him.",
			"Stop the gun trucks before they catch the van. It has to reach " + Link("end", "our checkpoint") + ".",
			"The van is the one in front. The gun trucks behind it are military vehicles. If you hit the van, everything he knows is lost.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Car.IsReady() || !m_Chase.IsReady())
			return;

		// He waits in a side street as long as he can.
		if (!IsCrewNear(m_vFocus, 2600) && m_fClock < 200)
			return;

		Main("He's on the move. He says he can see them in his mirror.");
		m_Car.Drive(m_Road.m_aPoints, 44);
		m_Chase.Drive(m_Road.m_aPoints, 54);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Car.Where();
		if (Every("mark", 12))
			Note("car", m_vFocus, "The van");

		if (m_Car.IsWrecked() || m_Car.CountCrew() == 0)
		{
			Lose(WADE_OS_RadioComponent.BASE, "The van has stopped, and he doesn't answer his phone. That was the best source we ever had. Damn, Saber.");
			return;
		}

		bool free = m_Chase.CountStopped() == m_Chase.m_aRides.Count();
		if (free && Once("free"))
			Main("Nobody behind him anymore. He's crying on the phone. Stay with him until he's at the checkpoint.");

		// Two bursts from close range are enough for a van.
		if (!free && Lasts("caught", vector.DistanceXZ(m_Chase.Where(), m_vFocus) < 45, 25))
		{
			Lose(WADE_OS_RadioComponent.BASE, "They've pushed him off the road. He's in their hands now. We should have been faster.");
			return;
		}

		if (!free && vector.DistanceXZ(m_Chase.Where(), m_vFocus) < 130 && Once("close"))
			Main("They're right behind him, Saber! Hit them now!");

		if (m_Car.GetWayLeft() < 60 || m_Car.HasArrived())
			Win(WADE_OS_RadioComponent.BASE, "He's at the checkpoint, and he brought a suitcase full of paper. That man just became our most important guest. Outstanding, Saber.");
	}
}
