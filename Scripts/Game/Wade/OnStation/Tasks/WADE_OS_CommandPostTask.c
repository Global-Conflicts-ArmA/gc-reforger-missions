//! A field headquarters. Its commander tries to get away as soon as the first rounds land.
class WADE_OS_CommandPostTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Car;
	protected bool m_bGone;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CommandPostTask()
	{
		SetName("commandpost", "Command Post", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		for (int i = 0; i < 6; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.CAMP))
				return false;

			m_Road = GetSites().FindApproach(m_vFocus, 2600, 260);
			if (m_Road)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		AddProp(WADE_OS_Prefabs.TENT_COMMAND_RU, m_vFocus, m_fHeading);
		AddProp(WADE_OS_Prefabs.ANTENNA_RU, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 11), m_fHeading);
		AddProp(WADE_OS_Prefabs.NET_MEDIUM, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 14), m_fHeading);
		AddTarget("command truck", WADE_OS_Prefabs.RU_TRUCK_COMMAND, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading - 90, 14), 5, 2.5), m_fHeading, WADE_OS_Prefabs.BLAST_AMMO_SMALL);
		AddTarget("radio truck", WADE_OS_Prefabs.RU_TRUCK_COMMAND, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 18), 5, 2.5), m_fHeading + 90, WADE_OS_Prefabs.BLAST_AMMO_SMALL);
		AddEnemyTeams("guards", Scale(9), m_vFocus, 45, m_fHeading);
		AddPatrol("patrol", 3, m_vFocus, 80);
		AddAirDefense(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 140, 55), m_fHeading + 140);

		// The commander's car waits on the road. It leaves in the direction the road was found from.
		m_Road = WADE_OS_Road.Create(WADE_OS_Tools.Reversed(m_Road.m_aPoints));
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 8, heading);
		m_Car = AddRide(m_Enemy, "commander's car", m_Enemy.m_aCars[0], place, heading, true, false, {m_Enemy.m_sOfficer, m_Enemy.m_sRadioman});

		Note("post", m_vFocus, "Command post");
		Call("Saber flight, Main. Signals has a fix on a command post at " + Describe(m_vFocus) + ". Two trucks full of radios and somebody important sitting next to them. Take out both trucks, and don't let the boss drive away, over.");
		Brief("The enemy runs this part of the island from " + Link("post", "a command post") + ". Two radio trucks stand near a command tent. A senior officer is there right now.",
			"Destroy both radio trucks. Stop the officer if he tries to leave.",
			"His car is a small one on the road next to the camp. If he gets away with the post in ruins, the job is still done, but Main will be happier without him.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		ReportTargets(WADE_OS_RadioComponent.BASE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Car.IsReady())
			return;

		bool alarm = CountTargetsLeft() < 2 || m_Car.m_Riders.Share() < 1 || (IsCrewNear(m_vFocus, 700) && Every("alarm", 12));
		if (alarm && Once("flee"))
		{
			m_Car.Drive(m_Road.m_aPoints, 60);
			Main("Saber, somebody just started a car down there. That's him. He's heading " + WADE_OS_Tools.Compass(m_vFocus, m_Road.GetEnd()) + " on the road.");
			Note("car", m_Road.GetEnd(), "He is heading this way");
		}

		bool caught = m_Car.IsWrecked() || m_Car.m_Riders.Alive() == 0;
		if (caught && Once("caught"))
			Main("Copy, the car is finished. That was a very important man, Saber.");

		if (!caught && !m_bGone && m_Car.HasArrived())
		{
			m_bGone = true;
			Main("We've lost track of the car. He got away. Finish the trucks, Saber.");
		}

		if (CountTargetsLeft() > 0 || (!caught && !m_bGone))
			return;

		if (caught)
			Win(WADE_OS_RadioComponent.BASE, "Saber, signals says every radio in that sector just went silent. Trucks and commander, both. That is a very good day's work.");
		else
			Win(WADE_OS_RadioComponent.BASE, "Main copies the command post destroyed. Their boss has a car and nobody to talk to. Good enough, Saber.");
	}
}
