//! A platoon attacks a village and gets stuck in front of one strongpoint after another.
class WADE_OS_StalledAttackTask : WADE_OS_Task
{
	protected ref array<vector> m_aPoints = {};
	protected int m_iPoint;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_StalledAttackTask()
	{
		SetName("stalled", "Stalled Attack", WADE_OS_EKind.CONTACT);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		if (!PlanFight(WADE_OS_ESite.VILLAGE, 220, 380))
			return false;

		// From the near edge of the village to its far end.
		float across = WADE_OS_Tools.HeadingTo(m_vFriends, m_vFocus);
		m_aPoints.Insert(WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, across + 180 + Math.RandomFloat(-35, 35), 60), 14, 1.2));
		m_aPoints.Insert(WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, across + 90 + Math.RandomFloat(-30, 30), 45), 14, 1.2));
		m_aPoints.Insert(WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, across + Math.RandomFloat(-35, 35), 85), 14, 1.2));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float toFriends = WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends);
		foreach (int index, vector point : m_aPoints)
		{
			AddProp(WADE_OS_Prefabs.CAMP_RU_SANDBAGS, point, toFriends);
			AddEnemies("strongpoint " + (index + 1), m_Enemy.Squad(Scale(5)), WADE_OS_Tools.Offset(point, toFriends + 180, 4), toFriends, WADE_OS_ELayout.LINE, 3).Guard(point, 10);
		}

		AddFriends(m_sCaller, m_US.Squad(8), m_vFriends, toFriends + 180, WADE_OS_ELayout.LINE, 6).Guard(m_vFriends, 14);
		AddFriends(m_sCaller + " bravo", m_US.Squad(6), WADE_OS_Tools.Offset(m_vFriends, toFriends + 90, 35), toFriends + 180, WADE_OS_ELayout.LINE, 6).Guard(WADE_OS_Tools.Offset(m_vFriends, toFriends + 90, 35), 14);
		Note("friends", m_vFriends, m_sCaller);
		NotePoint();
		Call("Saber, " + m_sCaller + ". We're attacking a village at " + Describe(m_vFocus) + " and we're stuck in the open. They dug in behind sandbags on this side. Clear the way and we'll walk in, over.");
		Brief("Two squads of " + m_sCaller + " are attacking the village from the " + WADE_OS_Tools.Compass(m_vFocus, m_vFriends) + ". " + m_Enemy.m_sName + " hold several strongpoints inside.",
			"Knock out one strongpoint after another, starting with " + Link("point", "the nearest one") + ". " + m_sCaller + " follows up on foot from " + At("friends") + " and calls the next one.",
			"Friendly troops will be closer to your targets every time. Check their smoke before you shoot.");
	}

	//------------------------------------------------------------------------------------------------
	protected void NotePoint()
	{
		Note("point", m_aPoints[m_iPoint], "Strongpoint");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2200))
			return;

		Smoke(WADE_OS_Prefabs.SMOKE_GREEN, m_vFriends, 180);
		Say("Saber, green smoke is our front line. Nothing friendly between the smoke and the houses. Hit the sandbags, over.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "Saber, we're taking too many hits. The attack is off. We're pulling back to the tree line.");
			return;
		}

		if (!m_aEnemies[m_iPoint].IsReady() || !m_aEnemies[m_iPoint].IsBroken(0.3))
			return;

		SendFriends(m_aPoints[m_iPoint]);
		Next(PUSH);
		if (m_iPoint == m_aPoints.Count() - 1)
			Say("That was the last one! We're clearing the houses now. Stay overhead, Saber.");
		else
			Say(Any({"Good effect! They're down. We're moving up to that position.", "That one is finished. " + m_sCaller + " is moving. Hold your fire on it."}));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "Saber, we lost too many people on the way in. We're falling back.");
			return;
		}

		if (!AreFriendsAt(m_aPoints[m_iPoint], 28) && StageTime() < 150)
			return;

		if (m_iPoint == m_aPoints.Count() - 1)
		{
			Win(m_sCaller, "Saber, " + m_sCaller + " has the village. People are coming out of their cellars. Couldn't have done it without you.");
			return;
		}

		m_iPoint++;
		NotePoint();
		vector place = m_aFriends[0].Where();
		Smoke(WADE_OS_Prefabs.SMOKE_GREEN, place, 90);
		Say("Next one, Saber. Sandbags to our " + WADE_OS_Tools.Compass(place, m_aPoints[m_iPoint]) + ", " + WADE_OS_Tools.Range(vector.DistanceXZ(place, m_aPoints[m_iPoint])) + " from the green smoke, " + Grid(m_aPoints[m_iPoint]) + ". Go get them.");
		if (m_iPoint == 1)
			SendGunCar();

		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody inside the village has a surprise ready.
	protected void SendGunCar()
	{
		WADE_OS_Road road = GetSites().FindApproach(m_vFocus, 900, 200);
		if (!road)
			return;

		float heading;
		vector place = WADE_OS_Tools.PointAlong(road.m_aPoints, 10, heading);
		WADE_OS_Ride car = AddRide(m_Enemy, "gun truck", m_Enemy.m_aGunCars.GetRandomElement(), place, heading, true, true);
		car.Drive(road.m_aPoints, 40);
		car.HoldFire(false);
		Say("Heads up, we hear an engine. Something is driving in from the " + WADE_OS_Tools.Compass(m_vFocus, place) + ".");
	}
}
