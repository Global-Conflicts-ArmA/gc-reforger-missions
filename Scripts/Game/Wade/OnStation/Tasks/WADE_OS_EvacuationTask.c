//! Shells creep toward a village while its people walk to the trucks.
class WADE_OS_EvacuationTask : WADE_OS_Task
{
	protected vector m_vTrucks;
	protected float m_fShell = 5;
	protected int m_iTeams;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_EvacuationTask()
	{
		SetName("evacuation", "Leave Everything", WADE_OS_EKind.ESCORT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		for (int i = 0; i < 8; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.VILLAGE))
				return false;

			WADE_OS_Road way = GetSites().FindApproach(m_vFocus, 480, 160);
			if (!way)
				continue;

			m_vTrucks = way.GetStart();
			m_fHeading = WADE_OS_Tools.HeadingTo(m_vFocus, m_vTrucks);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		AddRide(m_US, "truck 1", WADE_OS_Prefabs.US_TRUCK, m_vTrucks, m_fHeading, true);
		AddRide(m_US, "truck 2", WADE_OS_Prefabs.US_TRUCK_OPEN, WADE_OS_Tools.Offset(m_vTrucks, m_fHeading, 16), m_fHeading, true);
		AddCivilians("villagers", 9, m_vFocus, 5);
		AddFriends(m_sCaller, m_US.Squad(6), WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 25), m_fHeading + 180, WADE_OS_ELayout.LINE, 8).Guard(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 25), 14);
		Note("people", m_vFocus, "Villagers");
		Note("trucks", m_vTrucks, "Trucks");
		Call("Saber, " + m_sCaller + ". We're trying to get people out of a village at " + Describe(m_vFocus) + ". Shells are landing closer every minute, and there are fighters coming in behind them. The trucks are waiting " + WADE_OS_Tools.Range(vector.DistanceXZ(m_vFocus, m_vTrucks)) + " down the road. Keep those people alive until they get there, over!");
		Brief("The last inhabitants of " + Link("people", "a village") + " are leaving on foot. " + m_sCaller + " takes them to " + Link("trucks", "two trucks") + " down the road. Enemy fighters are pushing in from the other side.",
			"Stop the fighters before they reach the villagers.",
			"Nobody in the village carries a gun, apart from " + m_sCaller + ". Stay away from the road the people walk on. A low helicopter scares them as much as a shell does.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1900))
			return;

		Say("Saber is here! Come on, everybody up, leave everything, just walk!");
		m_aBystanders[0].MoveTo(m_vTrucks, 10);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		WADE_OS_Squad people = m_aBystanders[0];
		m_vFocus = people.Where();
		m_fShell -= 1;
		if (m_fShell <= 0)
		{
			m_fShell = Math.RandomFloat(12, 24);
			Shell(WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 180, 110 - Math.Min(StageTime() * 0.25, 70)), 30);
		}

		if (m_iTeams < 3 && StageTime() > 15 + m_iTeams * 60)
		{
			m_iTeams++;
			vector from = WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 180 + Math.RandomFloat(-65, 65), 330);
			SendEnemyTeam("fighters " + m_iTeams, Scale(6), from, m_vFriends);
			Say("Fighters, " + WADE_OS_Tools.Compass(m_vFriends, from) + " of the village! Stop them, Saber!");
		}

		PressAttack(m_vFocus, 35);
		if (Every("walk", 30))
			people.MoveTo(m_vTrucks, 10);

		if (Every("mark", 15))
			Note("people", m_vFocus, "Villagers");

		if (people.IsReady() && people.Share() < 0.55)
		{
			Lose(m_sCaller, "Too many of them are lying on the road, Saber. We're carrying the rest. God help us.");
			return;
		}

		if (people.IsNear(m_vTrucks, 25) || StageTime() > 420)
			Win(m_sCaller, "The last grandmother is on the truck, and she brought her chicken. We're driving. Thank you, Saber. All of them say thank you.");
	}
}
