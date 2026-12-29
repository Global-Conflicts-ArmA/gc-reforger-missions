//! A squad is cut off on all sides. The crews open one side, and the squad runs through the gap.
class WADE_OS_SurroundedTask : WADE_OS_Task
{
	protected int m_iGap = -1;
	protected vector m_vOut;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_SurroundedTask()
	{
		SetName("surrounded", "Surrounded", WADE_OS_EKind.CONTACT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		WADE_OS_ESite kind = WADE_OS_ESite.CAMP;
		if (WADE_OS_Tools.Chance(0.5))
			kind = WADE_OS_ESite.COMPOUND;

		return PlanPlace(kind);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		AddProp(WADE_OS_Prefabs.WRECK_HUMVEE, WADE_OS_Tools.Offset(m_vFriends, 40, 9), Math.RandomFloat(0, 360));
		WADE_OS_Squad squad = AddFriends(m_sCaller, m_US.Squad(8), m_vFriends, 0, WADE_OS_ELayout.RING, 9);
		squad.m_fProtected = 420;
		squad.Guard(m_vFriends, 14);
		for (int i = 0; i < 4; i++)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFriends, i * 90 + Math.RandomFloat(-20, 20), Math.RandomFloat(150, 210)), 15);
			AddEnemies("side " + i, m_Enemy.Squad(Scale(5)), place, i * 90 + 180, WADE_OS_ELayout.LINE, 7).Guard(place, 16);
			Note("side" + i, place, "Enemy, " + WADE_OS_Tools.CompassOf(i * 90) + " side");
		}

		Note("friends", m_vFriends, m_sCaller);
		Call("Saber, Saber, this is " + m_sCaller + ". We're cut off at " + Describe(m_vFriends) + ". They're on all four sides, about 200 meters out, and we're down to our last magazines. Punch a hole somewhere and we'll run for it, over!");
		Brief(m_sCaller + " is surrounded at " + Link("friends", "this place") + ". Enemy teams sit north, east, south and west of the squad.",
			"Break one side of the ring. " + m_sCaller + " runs through the gap as soon as it is open. Then keep the other teams off until the squad is clear.",
			"You choose the side. Look for the one with the best cover behind it, and stay on it. Four half-beaten teams help nobody.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2200))
			return;

		Smoke(WADE_OS_Prefabs.SMOKE_PURPLE, m_vFriends, 300);
		Say("We're in the purple smoke, Saber! Pick a side and hammer it. We're ready to run!");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber, Main. " + m_sCaller + " has stopped transmitting. I'm sorry. Break off and come back up north.");
			return;
		}

		foreach (int index, WADE_OS_Squad team : m_aEnemies)
		{
			if (!team.IsReady() || !team.IsBroken(0.25))
				continue;

			m_iGap = index;
			vector gap = team.m_vPlace;
			m_vOut = WADE_OS_Tools.Offset(m_vFriends, WADE_OS_Tools.HeadingTo(m_vFriends, gap), 480);
			if (WADE_OS_Tools.IsWater(m_vOut))
				m_vOut = gap;

			Forget("side" + index);
			Note("out", m_vOut, "Way out");
			Say("The " + WADE_OS_Tools.CompassOf(index * 90) + " side is open! Go, go, go! Saber, keep the others busy!");
			m_aFriends[0].SetPace(EMovementType.RUN);
			m_aFriends[0].MoveTo(m_vOut, 12);
			Next(PUSH);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		m_vFocus = m_aFriends[0].Where();
		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "They caught us in the open... we're done, Saber. Get out of here.");
			return;
		}

		PressAttack(m_vFocus, 30);
		if (Every("move", 45))
			m_aFriends[0].MoveTo(m_vOut, 12);

		if (m_aFriends[0].IsNear(m_vOut, 40) || StageTime() > 330)
			Win(m_sCaller, Any({"We're through! Everybody who can walk is out. Saber, you have no idea how good you look from down here.", "Clear of the ring, Saber! We can take it from here. Thank you, thank you, thank you."}));
	}
}
