//! A machine gun on high ground pins a squad. Silence it, and the squad takes the hill.
class WADE_OS_RidgeGunTask : WADE_OS_Task
{
	protected ref WADE_OS_Ride m_Gun;
	protected bool m_bSecond;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_RidgeGunTask()
	{
		SetName("ridgegun", "Gun on the Ridge", WADE_OS_EKind.CONTACT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_bSecond = WADE_OS_Tools.Chance(0.5);
		return PlanFight(WADE_OS_ESite.OUTPOST, 220, 400);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float toFriends = WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends);
		ResourceName gun = WADE_OS_Prefabs.GUN_PKM;
		if (m_Director.GetAirDefense() > 0)
			gun = WADE_OS_Prefabs.GUN_NSV;

		m_Gun = AddGun(m_Enemy, "machine gun", gun, WADE_OS_Tools.FindSpot(m_vFocus, 6, 1.2), toFriends);
		AddEnemies("gun team", m_Enemy.Squad(Scale(6)), WADE_OS_Tools.Offset(m_vFocus, toFriends, 7), toFriends, WADE_OS_ELayout.LINE, 6).Guard(m_vFocus, 18);
		AddFriends(m_sCaller, m_US.Squad(8), m_vFriends, toFriends + 180, WADE_OS_ELayout.LINE, 5).Guard(m_vFriends, 14);

		string where = WADE_OS_Tools.Compass(m_vFriends, m_vFocus) + " of us, about " + WADE_OS_Tools.Range(vector.DistanceXZ(m_vFriends, m_vFocus));
		Note("friends", m_vFriends, m_sCaller);
		Note("gun", m_vFocus, "Machine gun");
		Call("Saber, this is " + m_sCaller + ", troops in contact! A machine gun has us pinned at " + Describe(m_vFriends) + ". It sits on the high ground " + where + ". We can't lift our heads. Need guns or rockets on that hill, over!");
		Brief(m_sCaller + " is pinned down at " + Link("friends", "this position") + " by a machine gun and a few riflemen on the high ground to the " + WADE_OS_Tools.Compass(m_vFriends, m_vFocus) + ".",
			"Silence the gun around " + Link("gun", "the hill") + " so " + m_sCaller + " can take it.",
			"Purple smoke marks the friendly line. Run in along it, not across it.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2200))
			return;

		Smoke(WADE_OS_Prefabs.SMOKE_PURPLE, m_vFriends, 420);
		Say(Any({"We hear you, Saber! Purple smoke is on our position. Everything uphill from the smoke is theirs.", "Saber, I have eyes on you. Popping purple. Hit the hilltop, not us!"}));
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber, Main. We've lost " + m_sCaller + "'s radio. The company is pulling everyone off that ridge. Break off.");
			return;
		}

		if (m_Gun.IsReady() && m_Gun.IsStopped() && Once("gun"))
			Say(Any({"The gun stopped! Keep it up, there are riflemen around it.", "Good hits, that gun is quiet! Work over the rest of the hilltop."}));

		if (!m_Gun.IsReady() || !m_Gun.IsStopped() || !AreEnemiesBeaten(0.35))
			return;

		Say(Any({"That's it, they're done up there. " + m_sCaller + " is moving. Watch over us, Saber.", "Hill is quiet. We're going up. Stay with us, Saber."}));
		SendFriends(m_vFocus);
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (m_bSecond && StageTime() > 45)
		{
			m_bSecond = false;
			vector from = WADE_OS_Tools.Offset(m_vFocus, WADE_OS_Tools.HeadingTo(m_vFriends, m_vFocus) + Math.RandomFloat(-50, 50), 300);
			SendEnemyTeam("second team", Scale(6), from, m_vFocus);
			Note("second", from, "More enemies");
			Say("Saber, more of them are coming up the far side of the hill! Hit them before they reach the top!");
		}

		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "Saber, we can't hold this. Too many wounded. We're falling back down the hill.");
			return;
		}

		if (AreEnemiesBeaten(0.3) && (AreFriendsAt(m_vFocus, 45) || StageTime() > 240))
			Win(m_sCaller, Any({"Saber, " + m_sCaller + " is on top of the hill. The gun is ours. We owe you a beer.", m_sCaller + " has the hill. Nice shooting, Saber. We'll take it from here."}));
	}
}
