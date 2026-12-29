//! Engineers kneel over a roadside bomb. Somebody nearby holds the trigger.
class WADE_OS_BombDisposalTask : WADE_OS_Task
{
	protected static const float WORK = 330; // Seconds until the bomb is safe or gone
	protected bool m_bSafe;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_BombDisposalTask()
	{
		SetName("triggerman", "The Triggerman", WADE_OS_EKind.ESCORT);
		SetSearch(250, 100);
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Sapper 2";
		for (int i = 0; i < 6; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.CROSSING))
				return false;

			m_vFriends = m_vFocus;
			vector hide;
			if (!WADE_OS_Tools.FindOverlook(m_vFriends, 260, 450, Math.RandomFloat(0, 360), 180, hide))
				continue;

			m_vFocus = hide;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		AddRide(m_US, "engineer truck", WADE_OS_Prefabs.US_HUMVEE_COVERED, WADE_OS_Tools.Offset(m_vFriends, m_fHeading, -30), m_fHeading, false);
		AddProp(WADE_OS_Prefabs.WRECK_CAR, WADE_OS_Tools.Offset(WADE_OS_Tools.Offset(m_vFriends, m_fHeading, 4), m_fHeading + 90, 5), m_fHeading + 20);
		AddFriends("Sapper 2", m_US.Guards(4), m_vFriends, m_fHeading, WADE_OS_ELayout.LOOSE, 3).Guard(m_vFriends, 6);

		// One man alone with a rifle on his back, and other people who only look suspicious.
		WADE_OS_Squad trigger = AddEnemies("triggerman", {m_Enemy.m_sRadioman}, m_vFocus, WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends));
		trigger.SetReach(2);
		trigger.HoldFire(true);
		float away = WADE_OS_Tools.HeadingTo(m_vFriends, m_vFocus);
		AddCivilians("farmers", 2, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFriends, away + 100, 280), 20), 6).Roam(WADE_OS_Tools.Offset(m_vFriends, away + 100, 280), 15);
		AddCivilians("walkers", 2, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFriends, away + 220, 330), 20), 5).Roam(WADE_OS_Tools.Offset(m_vFriends, away + 220, 330), 25);

		Note("friends", m_vFriends, "Sapper 2");
		Call("Saber, Sapper 2. We found a big one under the road at " + Describe(m_vFriends) + ". It has an antenna on it. That means somebody is watching us right now with his thumb on a button, waiting until enough of us stand next to it. Find him. Please, over.");
		Brief("Sapper 2 is taking a bomb apart at " + Link("friends", "this spot") + ". It can be set off by radio, so whoever is supposed to do that must see the engineers.",
			"Find the man with the trigger within 450 meters of the engineers and stop him. You have about five minutes.",
			"He is alone, he does not move, and he has a clear view of the road from 250 to 450 meters away. Farmers in the area work or walk around. Do not hurt them.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFriends, 1300))
			return;

		Say("I hear you, Saber. We have to start now, the wiring won't get any younger. Tell me when you've found him.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_aEnemies[0].Where();
		if (m_aEnemies[0].IsReady() && m_aEnemies[0].Alive() == 0)
		{
			Win("Sapper 2", "The little red light on the antenna just went out. You got him. I'm going to sit down for a minute and then finish this. Thank you, Saber.");
			return;
		}

		foreach (WADE_OS_Squad farmers : m_aBystanders)
		{
			if (farmers.IsReady() && farmers.Share() < 1)
			{
				Lose("Sapper 2", "Saber, that was a farmer! He had a rake in his hands! Stop shooting, for God's sake!");
				return;
			}
		}

		if (IsSeen("man", m_vFocus, 600, 7) && Once("found"))
		{
			Main("There. That man isn't working and he isn't walking. He's lying behind a rock and looking at the road. That's your man, Saber.");
			Note("man", m_vFocus, "Triggerman");
			m_eWant = WADE_OS_EWant.KILL;
			EndSearch();
		}

		if (StageTime() > WORK * 0.35 && Once("one"))
			Say("First cover is off. Four wires. There are never supposed to be four wires.");

		if (StageTime() > WORK * 0.65 && Once("two"))
			Say("Halfway. My hands are sweating. Tell me you see him, Saber. He has a view of us, so we should have a view of him.");

		if (StageTime() > WORK * 0.88 && Once("three"))
			Say("Saber, a car just stopped down the road. He's waiting for more of us to come closer. Hurry!");

		if (StageTime() < WORK)
			return;

		Blast(WADE_OS_Prefabs.BLAST_LARGE, m_vFriends);
		AddProp(WADE_OS_Prefabs.FIRE_MEDIUM, m_vFriends, 0);
		Lose(WADE_OS_RadioComponent.BASE, "We heard that from here. Sapper 2? Sapper 2, come in... Saber, break off. There's nothing you can do.");
	}
}
