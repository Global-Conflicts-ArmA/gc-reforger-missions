//! Prisoners change sides in an open field. Both sides want to see a helicopter, but not too close.
class WADE_OS_ExchangeTask : WADE_OS_Task
{
	protected static const float NEAREST = 450;
	protected static const float FARTHEST = 1700;

	protected vector m_vTheirs;
	protected WADE_OS_Squad m_Pilot;
	protected WADE_OS_Squad m_Officer;
	protected WADE_OS_Squad m_Guests;
	protected bool m_bTrap;
	protected float m_fNerves;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ExchangeTask()
	{
		SetName("exchange", "Weapons Cold", WADE_OS_EKind.SPECIAL);
		m_bSecret = true;
		m_eWant = WADE_OS_EWant.WAIT;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Enemy = WADE_OS_Side.Russians();
		m_bTrap = WADE_OS_Tools.Chance(0.5);
		if (!PlanPlace(WADE_OS_ESite.FIELD))
			return false;

		m_vFriends = WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 36);
		m_vTheirs = WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 36);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		AddRide(m_US, "our car", WADE_OS_Prefabs.US_HUMVEE_COVERED, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFriends, m_fHeading, 9), 6, 2.5), m_fHeading + 90, false);
		AddRide(m_Civilians, "their car", WADE_OS_Prefabs.RU_VAN_TRANSPORT, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vTheirs, m_fHeading + 180, 9), 6, 2.5), m_fHeading + 90, false);
		AddFriends("our side", m_US.Squad(6), m_vFriends, m_fHeading + 180, WADE_OS_ELayout.LINE, 4).HoldFire(true);
		m_Guests = AddNeutrals("their side", m_Enemy.Guards(5), m_vTheirs, m_fHeading, WADE_OS_ELayout.LINE, 4);
		m_Pilot = AddNeutrals("our pilot", {WADE_OS_Prefabs.US_PILOT}, WADE_OS_Tools.Offset(m_vTheirs, m_fHeading, 4), m_fHeading);
		m_Officer = AddNeutrals("their officer", {m_Enemy.m_sOfficer}, WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 180, 4), m_fHeading + 180);

		Note("field", m_vFocus, "Exchange");
		Call("Saber flight, Main. Today we trade. One of their officers for one of our pilots, in the open field at " + Describe(m_vFocus) + ". Both sides agreed to one flight of helicopters that watches from a distance. Close enough to be seen, far enough to be polite. Weapons cold, Saber, and nobody gets nervous, over.");
		Brief("An enemy officer in our hands is exchanged for one of our pilots in " + Link("field", "this field") + ". Both sides are armed, and nobody trusts anybody.",
			"Watch the exchange until our pilot is on our side. Stay at least " + NEAREST + " meters away from the field, but within 1.7 kilometers.",
			"<b>Do not fire</b> unless Main says so. If something goes wrong, you will hear it on the radio.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
		if (m_iStage == PUSH)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody down there watches the helicopters. True once somebody has lost his nerve.
	protected bool IsSpoiled()
	{
		foreach (WADE_OS_Squad squad : m_aBystanders)
		{
			if (squad.IsReady() && squad.Share() < 1)
			{
				Lose(WADE_OS_RadioComponent.BASE, "Who fired? Who fired?! Our pilot is on the ground! It's over, Saber. Get out of there.");
				return true;
			}
		}

		float distance = GetFlight().DistanceTo(m_vFocus);
		if (distance < NEAREST)
			m_fNerves += 1.5;
		else if (distance < FARTHEST || m_iStage == APPROACH)
			m_fNerves = Math.Max(m_fNerves - 0.5, 0);
		else
			m_fNerves += 0.5;

		if (m_fNerves > 9 && Every("nerves", 14))
		{
			if (distance < NEAREST)
				Main("Too close, Saber! They have their hands on their rifles. Back off!");
			else
				Main("They can't see you anymore and want to know where you are. Get closer, Saber.");
		}

		if (m_fNerves < 34)
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "They've called it off. Our pilot is back in their van, and the van is leaving. Damn it, Saber.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsSpoiled() || !m_Pilot.IsReady() || !m_Officer.IsReady())
			return;

		if (!Lasts("watching", IsCrewNear(m_vFocus, FARTHEST), 14))
			return;

		Main("They've seen you, and so have we. The officer and the pilot start walking now. Hold your distance.");
		m_Pilot.SetPace(EMovementType.WALK);
		m_Pilot.MoveTo(m_vFriends, 4);
		m_Officer.SetPace(EMovementType.WALK);
		m_Officer.MoveTo(m_vTheirs, 4);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsSpoiled())
			return;

		if (StageTime() > 18 && Once("middle"))
			Main("They're passing each other. Our pilot doesn't even look at the other one. Steady...");

		if (StageTime() < 100 && !m_Pilot.IsNear(m_vFriends, 11))
			return;

		if (!m_bTrap)
		{
			Main("We have the pilot! Thin, tired, and asking for a cheeseburger. Stay until both cars are gone.");
			m_Guests.MoveTo(WADE_OS_Tools.Offset(m_vTheirs, m_fHeading + 180, 90), 10);
			m_Officer.MoveTo(WADE_OS_Tools.Offset(m_vTheirs, m_fHeading + 180, 90), 10);
			Next(CLOSING);
			return;
		}

		Main("We have the pilot! Wait... movement in the trees. It's a trap! Weapons free, Saber, weapons free!", true);
		for (int i = 0; i < 2; i++)
		{
			vector from = WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90 + i * 180, 260);
			SendEnemyTeam("ambush " + (i + 1), Scale(5), from, m_vFriends);
			Note("ambush" + i, from, "Ambush");
		}

		m_Guests.SetPace(EMovementType.RUN);
		m_Guests.MoveTo(WADE_OS_Tools.Offset(m_vTheirs, m_fHeading + 180, 200), 10);
		m_Officer.SetPace(EMovementType.RUN);
		m_Officer.MoveTo(WADE_OS_Tools.Offset(m_vTheirs, m_fHeading + 180, 200), 10);
		m_bSecret = false;
		m_eWant = WADE_OS_EWant.KILL;
		Next(PUSH);
		StartFight();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		PressAttack(m_vFriends, 40);
		if (AreFriendsBroken(0.2) || m_Pilot.Alive() == 0)
		{
			Lose(WADE_OS_RadioComponent.BASE, "They've overrun our people. The pilot is dead. One minute, Saber, one minute after getting back. Come home.");
			return;
		}

		if (StageTime() > 10 && AreEnemiesBeaten(0.3))
			Win(WADE_OS_RadioComponent.BASE, "It's quiet again, and our pilot is still alive. That was their last trade with us, I promise you. Thank you, Saber.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnClosing()
	{
		if (IsSpoiled() || StageTime() < 22)
			return;

		Win(WADE_OS_RadioComponent.BASE, "Both sides are leaving, and nobody fired a shot. Sometimes this is how it should be. Thank you, Saber.");
	}
}
