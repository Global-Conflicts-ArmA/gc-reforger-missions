//! A scout team is on the run. Keep the pursuers off until the scouts reach their vehicles.
class WADE_OS_BreakContactTask : WADE_OS_Task
{
	protected vector m_vPickup;
	protected int m_iWave;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_BreakContactTask()
	{
		SetName("breakcontact", "Breaking Contact", WADE_OS_EKind.CONTACT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		WADE_OS_Site site = PickSite(WADE_OS_ESite.CROSSING);
		if (!site)
			return false;

		m_vPickup = site.m_vPlace;
		m_fHeading = site.m_fHeading;
		for (int i = 0; i < 25; i++)
		{
			vector start = WADE_OS_Tools.Offset(m_vPickup, Math.RandomFloat(0, 360), Math.RandomFloat(620, 850));
			if (WADE_OS_Tools.IsWater(start) || WADE_OS_Tools.SlopeAt(start, 8) > 0.4 || WADE_OS_Tools.IsWater(WADE_OS_Tools.Toward(start, m_vPickup, 300)))
				continue;

			m_vFocus = WADE_OS_Tools.FindSpot(start, 10);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float outward = WADE_OS_Tools.HeadingTo(m_vPickup, m_vFocus);
		WADE_OS_Squad scouts = AddFriends(m_sCaller, {m_US.m_sLeader, m_US.m_sSharpshooter, m_US.m_sRadioman, m_US.m_sMedic, m_US.m_sAutorifleman}, m_vFocus, outward, WADE_OS_ELayout.LOOSE, 5);
		scouts.m_fProtected = 420;
		AddRide(m_US, "pickup 1", WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Tools.Offset(m_vPickup, m_fHeading, 7), m_fHeading, true, true);
		AddRide(m_US, "pickup 2", WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Tools.Offset(m_vPickup, m_fHeading, -7), m_fHeading, true);
		SendEnemyTeam("pursuers 1", Scale(6), WADE_OS_Tools.Offset(m_vFocus, outward, 230), m_vFocus);

		Note("scouts", m_vFocus, m_sCaller);
		Note("pickup", m_vPickup, "Vehicles");
		Call("Saber, " + m_sCaller + ". Scout team compromised, we have people right behind us. We're at " + Describe(m_vFocus) + " and we need to get to our trucks, " + WADE_OS_Tools.Range(vector.DistanceXZ(m_vFocus, m_vPickup)) + " " + WADE_OS_Tools.Compass(m_vFocus, m_vPickup) + " of here. Cover us, over!");
		Brief(m_sCaller + ", a five-man scout team, was spotted near " + Link("scouts", "this place") + " and is being chased.",
			"Keep the pursuers away from the scouts until they reach " + Link("pickup", "their vehicles") + ".",
			"The scouts start running when they hear you. They call out where the enemy is. Their grid on this page moves with them.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1800))
			return;

		Smoke(WADE_OS_Prefabs.SMOKE_YELLOW, m_vFocus, 60);
		Say("We hear rotors! Yellow smoke is where we are. We're moving now. Anybody behind the smoke is a target!");
		m_aFriends[0].SetPace(EMovementType.RUN);
		m_aFriends[0].MoveTo(m_vPickup, 12);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		vector scouts = m_aFriends[0].Where();
		m_vFocus = scouts;
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Main to Saber. We've lost contact with the scouts. Nothing more you can do there. Break off.");
			return;
		}

		if (Every("mark", 15))
			Note("scouts", scouts, m_sCaller);

		if (Every("move", 40))
			m_aFriends[0].MoveTo(m_vPickup, 12);

		PressAttack(scouts, 30);
		float left = vector.DistanceXZ(scouts, m_vPickup);
		if (m_iWave < 2 && (StageTime() > 50 + m_iWave * 90))
		{
			m_iWave++;
			float side = WADE_OS_Tools.HeadingTo(m_vPickup, scouts) + Math.RandomFloat(-70, 70);
			vector from = WADE_OS_Tools.Offset(scouts, side, 240);
			SendEnemyTeam("pursuers " + (m_iWave + 1), Scale(6), from, scouts);
			Say("More of them, " + WADE_OS_Tools.Compass(scouts, from) + " of us! They're trying to cut us off!");
		}

		if (left < 25 || (left < 60 && StageTime() > 420))
			Win(m_sCaller, Any({"We're at the trucks, everybody's in! Thank you, Saber. That was too close.", "Last man is aboard. We're driving. Outstanding work, Saber."}));
	}
}
