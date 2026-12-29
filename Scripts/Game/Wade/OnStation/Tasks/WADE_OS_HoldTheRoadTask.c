//! Armored vehicles come down a road toward a thin blocking position. They have to be stopped on the way.
class WADE_OS_HoldTheRoadTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected int m_iStopped;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_HoldTheRoadTask()
	{
		SetName("holdroad", "Hold the Road", WADE_OS_EKind.DEFEND);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_Enemy = WADE_OS_Side.Russians();
		m_Road = PlanRoad(3800, 1000);
		if (!m_Road)
			return false;

		m_vFriends = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_Road.m_fLength - 60, m_fHeading);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> armor = {WADE_OS_Prefabs.RU_BRDM, WADE_OS_Prefabs.RU_BTR70, WADE_OS_Prefabs.RU_BMP1P, WADE_OS_Prefabs.RU_BTR80};
		array<ResourceName> vehicles = {};
		int count = 3;
		if (GetFlight().CountCrewed() < 2)
			count = 2;

		for (int i = 0; i < count; i++)
		{
			vehicles.Insert(armor.GetRandomElement());
		}

		if (m_Director.GetAirDefense() == 2)
			vehicles[count - 1] = WADE_OS_Prefabs.RU_T72;

		m_Enemy.m_aArmor.InsertAll(armor);
		m_Enemy.m_aArmor.Insert(WADE_OS_Prefabs.RU_T72);
		m_Column = AddColumn(m_Enemy, "armor", vehicles, m_Road, 70);

		float toEnemy = m_fHeading + 180;
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS, WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 90, 10), toEnemy);
		AddRide(m_US, "blocking truck", WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Tools.Offset(m_vFriends, m_fHeading - 90, 7), toEnemy, false, true);
		AddFriends(m_sCaller, m_US.Squad(7), WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 90, 14), toEnemy, WADE_OS_ELayout.LINE, 5).Guard(m_vFriends, 16);

		Note("friends", m_vFriends, m_sCaller);
		Note("armor", m_Road.GetStart(), "Armor, last seen here");
		Call("Saber, " + m_sCaller + ". We hold the road at " + Describe(m_vFriends) + " with seven people and a gun truck. Our observers just counted " + count + " armored vehicles coming our way, last seen at " + Grid(m_Road.GetStart()) + ". We have nothing that stops those. You do, over.");
		Brief("Enemy armor is moving along the road toward " + m_sCaller + "'s blocking position at " + Link("friends", "this point") + ". It was last seen at " + At("armor") + ".",
			"Find the column and stop every armored vehicle before it reaches " + m_sCaller + ".",
			"Hellfires for the armor, rockets for the thin-skinned ones. Hitting the first vehicle makes the others bunch up. They can shoot back, so use the terrain.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Column.IsReady())
			return;

		m_Column.Drive(m_Road.m_aPoints, 24);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Column.Where();
		if (IsSeen("seen", m_vFocus, 2500, 2) && Once("sighted"))
			SayAs(WADE_OS_RadioComponent.BASE, "Main copies armor in sight. You're cleared to engage. Don't let them get to " + m_sCaller + ".");

		if (Every("track", 75))
		{
			Note("armor", m_vFocus, "Armor, last report");
			Say("Observers have them near " + Grid(m_vFocus) + " now, still coming. " + WADE_OS_Tools.Range(m_Column.GetWayLeft()) + " to go.");
		}

		int stopped = m_Column.CountStopped();
		if (stopped > m_iStopped)
		{
			m_iStopped = stopped;
			if (stopped < m_Column.m_aRides.Count())
				Say(Any({"We can see the smoke from here. That's " + stopped + " down!", "Good kill! Smoke on the road. Keep going, Saber."}));
		}

		if (stopped == m_Column.m_aRides.Count())
		{
			Win(m_sCaller, Any({"No engine noise anymore, just smoke. The road holds. Thank you, Saber.", "That was all of them! My people are cheering down here, Saber."}));
			return;
		}

		if (Lasts("overrun", vector.DistanceXZ(m_vFocus, m_vFriends) < 170, 25) || AreFriendsBroken())
			Lose(m_sCaller, "They're through us! We're running for the woods! Saber, it's too late here, get clear!");
	}
}
