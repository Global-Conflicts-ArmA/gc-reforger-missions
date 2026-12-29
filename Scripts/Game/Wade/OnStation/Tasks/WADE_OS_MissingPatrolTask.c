//! A patrol has not answered for hours. Find it, and land next to it.
class WADE_OS_MissingPatrolTask : WADE_OS_Task
{
	protected vector m_vGuess;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_MissingPatrolTask()
	{
		SetName("missing", "Missing Patrol", WADE_OS_EKind.RECON);
		SetSearch(700, 150);
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		if (!PlanPlace(WADE_OS_ESite.FIELD, 1800, 5000))
			return false;

		m_vGuess = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(250, 750));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 38), 12);
		WADE_OS_Squad patrol = AddFriends(m_sCaller, m_US.Guards(5), m_vFriends, 0, WADE_OS_ELayout.RING, 3);
		patrol.Guard(m_vFriends, 6);
		Note("last", m_vGuess, m_sCaller + ", last position");
		Main("Saber flight, Main. " + m_sCaller + " went out last night with five people and hasn't checked in for six hours. Their last position was " + Describe(m_vGuess) + ". It may be a dead radio, it may be something worse. Go and find them, over.", true);
		Brief(m_sCaller + ", a patrol of five, has not answered since last night. The last known position is " + At("last") + ".",
			"Search the ground within 850 meters of it. When you have found the patrol, land next to it and find out what is wrong.",
			"If they are alive, they hear you long before you see them. Watch for smoke, and for people waving at the edge of a clearing.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFriends, 420))
			return;

		Smoke(WADE_OS_Prefabs.SMOKE_GREEN, WADE_OS_Tools.Toward(m_vFriends, m_vFocus, 10), 600);
		Main("Saber, is that green smoke down there? That has to be them. Land next to it and see how they are.");
		EndSearch();
		Note("friends", m_vFriends, "Green smoke");
		Forget("last");
		m_vFocus = m_vFriends;
		m_eWant = WADE_OS_EWant.LAND;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber... that was our patrol. Break off and come home. All of you.");
			return;
		}

		if (!GetFlight().GetLanded(m_vFriends, 90))
			return;

		if (Once("greet"))
			Say(Any({"Saber! Are we glad to see you! Radio got wet in the river crossing, and Miller twisted his ankle. We thought you'd never come.", "Am I happy to see that ugly little helicopter! Radio is dead, batteries are dead, but everybody is alive."}));
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (StageTime() < 20)
		{
			if (!GetFlight().GetLanded(m_vFriends, 90))
				Next(ACTION);

			return;
		}

		Win(m_sCaller, "Fresh batteries work, we're back on the net. Tell Main we're walking home on our own, just slower than planned. Thank you, Saber.");
	}
}
