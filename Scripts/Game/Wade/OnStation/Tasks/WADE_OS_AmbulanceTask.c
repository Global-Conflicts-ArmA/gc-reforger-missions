//! An ambulance drives to a farm full of wounded and has to come back in time.
class WADE_OS_AmbulanceTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected float m_fDeadline;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_AmbulanceTask()
	{
		SetName("ambulance", "Ambulance Run", WADE_OS_EKind.ESCORT);
		m_fSpotRange = 500;
		m_fLimit = 2700;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Dustoff 7";
		for (int i = 0; i < 8; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.COMPOUND))
				return false;

			m_Road = GetSites().FindApproach(m_vFocus, 1500, 160);
			if (m_Road)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		m_Column = AddColumn(m_US, "Dustoff 7", {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_AMBULANCE}, m_Road, 40);
		m_Column.m_aRides[1].m_bVital = true;
		AddProp(WADE_OS_Prefabs.TENT_MEDICAL_US, m_vFocus, m_fHeading);
		AddFriends("wounded", {m_US.m_sMedic, m_US.m_sRifleman, m_US.m_sRifleman, m_US.m_sAutorifleman, m_US.m_sRifleman}, WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 9), m_fHeading, WADE_OS_ELayout.LOOSE, 4).Guard(m_vFocus, 10);
		for (int i = 0; i < 2; i++)
		{
			float heading;
			vector point = m_Road.At(0.35 + i * 0.4, heading);
			vector hide;
			if (WADE_OS_Tools.FindOverlook(point, 70, 160, heading + 90 + i * 180, 45, hide))
				AddEnemies("snipers " + (i + 1), m_Enemy.Squad(Scale(5)), hide, WADE_OS_Tools.HeadingTo(hide, point), WADE_OS_ELayout.LINE, 5).Guard(hide, 12);
		}

		m_fDeadline = GetFlightTime(m_vFocus) + 420 + m_Road.m_fLength / 2;
		m_vFocus = m_Column.Where();
		Note("car", m_Column.Where(), "Dustoff 7");
		Note("wounded", m_vFriends, "Wounded");
		Call("Saber, Dustoff 7. We have an ambulance and one gun truck, and five wounded people waiting for us at " + Describe(m_vFriends) + ". Air evacuation can't get in there. The road is bad and somebody has been shooting at red crosses lately. Can you take us in and out again, over?");
		Brief("Dustoff 7, an ambulance with one Humvee, has to pick up wounded soldiers at " + Link("wounded", "a farm") + ". It starts at " + At("car") + ".",
			"Escort the ambulance to the farm and back to where it started. Time matters: the wounded cannot wait forever.",
			"Loading takes about a minute. The way back uses the same road, so whoever you leave alive on the way in will still be there on the way out.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1300) || !m_Column.IsReady())
			return;

		Say("There's our guardian angel. Dustoff is moving.");
		m_Column.Drive(m_Road.m_aPoints, 38);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CheckRoad()
	{
		m_vFocus = m_Column.Where();
		if (Every("mark", 12))
			Note("car", m_vFocus, "Dustoff 7");

		if (!m_Column.m_aRides[1].CanDrive())
		{
			Lose("Dustoff 7", "The ambulance is out. We'll carry on with what's in our bags, but some of them won't make it. Damn it, Saber.");
			return false;
		}

		CountDown(m_fDeadline, "Dustoff 7", "Saber, the medic says two of them don't have long. We need to be back in %1.");
		if (m_fClock > m_fDeadline)
		{
			Lose("Dustoff 7", "We were too slow. We've lost two of them. Nothing more you can do, Saber.");
			return false;
		}

		DriveCarefully(m_Column, 280);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (!CheckRoad() || (m_Column.GetWayLeft() > 50 && m_Column.CountArrived() == 0))
			return;

		Say("We're at the farm. Load them up, quick, quick! Saber, watch the woods for us.");
		m_Column.Halt();
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (StageTime() < 60)
			return;

		vector from = WADE_OS_Tools.Offset(m_vFriends, Math.RandomFloat(0, 360), 330);
		SendEnemyTeam("late team", Scale(5), from, m_vFriends);
		m_Column.m_aRides.SwapItems(0, 1);
		m_Column.Drive(WADE_OS_Tools.Reversed(m_Road.m_aPoints), 40);
		Say("All five are in, one of them is already complaining about the driving. We're heading back, same road.");
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		m_vFocus = m_Column.Where();
		if (Every("mark", 12))
			Note("car", m_vFocus, "Dustoff 7");

		if (!m_Column.m_aRides[0].CanDrive())
		{
			Lose("Dustoff 7", "The ambulance is hit and won't move. With five wounded in the back... Saber, we needed ten more minutes.");
			return;
		}

		CountDown(m_fDeadline, "Dustoff 7", "Saber, the medic says two of them don't have long. We need to be back in %1.");
		if (m_fClock > m_fDeadline)
		{
			Lose("Dustoff 7", "We were too slow. We've lost two of them. Nothing more you can do, Saber.");
			return;
		}

		DriveCarefully(m_Column, 260);
		if (m_Column.GetWayLeft() < 60 || m_Column.CountArrived() > 0)
			Win("Dustoff 7", "We're through, and all five are still breathing. The surgeons take over from here. Thank you, Saber.");
	}
}
