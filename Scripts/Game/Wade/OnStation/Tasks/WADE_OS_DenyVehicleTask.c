//! One of our vehicles broke down behind the wrong hill. Its crew walks away, then it must be destroyed.
class WADE_OS_DenyVehicleTask : WADE_OS_Task
{
	protected static const float SAFE = 260;
	protected vector m_vSafe;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DenyVehicleTask()
	{
		SetName("deny", "Leave Nothing Behind", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		if (!PlanPlace(WADE_OS_ESite.CROSSING))
			return false;

		for (int i = 0; i < 12; i++)
		{
			m_vSafe = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 340);
			if (!WADE_OS_Tools.IsWater(m_vSafe) && !WADE_OS_Tools.IsWater(WADE_OS_Tools.Toward(m_vFocus, m_vSafe, 170)) && WADE_OS_Tools.SlopeAt(m_vSafe, 8) < 0.45)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		WADE_OS_Target stryker = AddTarget("Stryker", WADE_OS_Prefabs.US_STRYKER, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 5), m_fHeading + 20, WADE_OS_Prefabs.BLAST_AMMO);
		stryker.m_bOurs = true;
		WADE_OS_Squad crew = AddFriends(m_sCaller, {m_US.m_sLeader, m_US.m_sDriver, m_US.m_sGunner, m_US.m_sRifleman}, WADE_OS_Tools.Offset(m_vFocus, m_fHeading - 90, 4), m_fHeading, WADE_OS_ELayout.RING, 4);
		crew.m_fProtected = 420;
		float outward = WADE_OS_Tools.HeadingTo(m_vSafe, m_vFocus);
		vector from = WADE_OS_Tools.Offset(m_vFocus, outward, 330);
		SendEnemyTeam("looters", Scale(6), from, m_vFocus);

		Note("friends", m_vFocus, m_sCaller + "'s Stryker");
		Note("safe", m_vSafe, "Safe distance");
		Call("Saber, " + m_sCaller + ". Our Stryker threw an axle at " + Describe(m_vFocus) + " and there's no recovering it. It's full of ammo and radios, and we have company coming. We're going to walk out. When we're clear, I need you to blow it to pieces, over.");
		Brief(m_sCaller + "'s Stryker broke down at " + Link("friends", "this spot") + ". It cannot be recovered and must not fall into enemy hands. An enemy group is walking toward it.",
			"Cover the crew while it walks to " + Link("safe", "a safe distance") + ". When " + m_sCaller + " calls clear, destroy the vehicle.",
			"Do not shoot at the Stryker before the crew is clear. It is loaded, and the blast throws parts a long way.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		if (m_iStage == HOLD)
		{
			Win(m_sCaller, Any({"Wow. Okay. Nobody is going to use that one again. Thanks, Saber, we're walking home.", "That's a good clean kill on our own ride. Paperwork is going to be fun. Thank you, Saber."}));
			return;
		}

		if (m_aFriends[0].CountNear(target.m_vPlace, 60) > 0)
			Lose(m_sCaller, "Saber, what the hell! We were still standing next to it! Cease fire, cease fire!");
		else
			Win(m_sCaller, "A little early, Saber, but it's gone and we're not. We'll take it.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1800))
			return;

		Say("We hear you, Saber. Thermite is set on the radios, we're leaving on foot now. Keep those people off our backs.");
		m_aFriends[0].SetPace(EMovementType.RUN);
		m_aFriends[0].MoveTo(m_vSafe, 12);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		vector crew = m_aFriends[0].Where();
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber, Main. We've lost " + m_sCaller + "'s crew. Break off. Another flight will deal with the vehicle.");
			return;
		}

		if (Every("move", 45))
			m_aFriends[0].MoveTo(m_vSafe, 12);

		if (vector.DistanceXZ(crew, m_vFocus) < SAFE && StageTime() < 260)
			return;

		m_Demolish = m_aTargets[0];
		Say("That's far enough. Everybody is behind a rock. Saber, you are cleared hot on the Stryker. Make it hurt.");
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (Lasts("taken", CountEnemiesNear(m_vFocus, 12) > 1, 150))
			Lose(m_sCaller, "Saber, they're climbing out of it with their arms full. Too late. Radios, codes, all of it. Damn.");
		else if (CountEnemiesNear(m_vFocus, 40) > 1 && Once("looting"))
			Say("They're at the vehicle, Saber. Shoot it now, before they carry off the radios!");
	}
}
