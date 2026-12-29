//! Small teams climb toward a radio relay to blow it up. The few guards cannot watch every side.
class WADE_OS_RelayTask : WADE_OS_Task
{
	protected static const float SET_CHARGE = 45; // Seconds a team needs at the mast

	//------------------------------------------------------------------------------------------------
	void WADE_OS_RelayTask()
	{
		SetName("relay", "Relay on the Mountain", WADE_OS_EKind.DEFEND);
		m_eWant = WADE_OS_EWant.KILL;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		return PlanPlace(WADE_OS_ESite.RELAY, 1200, 6000);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		AddProp(WADE_OS_Prefabs.ANTENNA_US, m_vFocus, m_fHeading);
		WADE_OS_Target generator = AddTarget("generator", WADE_OS_Prefabs.GENERATOR, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 6), m_fHeading, WADE_OS_Prefabs.BLAST_FUEL_SMALL);
		generator.m_bOurs = true;
		AddProp(WADE_OS_Prefabs.TENT_COMMAND_US, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 9), m_fHeading);
		AddFriends(m_sCaller, m_US.Guards(3), WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 5), m_fHeading, WADE_OS_ELayout.RING, 5).Guard(m_vFocus, 10);

		float first = Math.RandomFloat(0, 360);
		int teams = 3;
		if (GetFlight().CountCrewed() < 2)
			teams = 2;

		for (int i = 0; i < teams; i++)
		{
			vector from = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, first + i * 120 + Math.RandomFloat(-25, 25), Math.RandomFloat(380, 520)), 20);
			WADE_OS_Squad team = AddEnemies("climbers " + (i + 1), m_Enemy.Guards(4), from, WADE_OS_Tools.HeadingTo(from, m_vFocus), WADE_OS_ELayout.FILE, 5);
			team.SetPace(EMovementType.WALK);
			team.SetReach(15);
		}

		Note("friends", m_vFocus, "Radio relay");
		Call("Saber Main and any aircraft, this is " + m_sCaller + " at the radio relay, " + Describe(m_vFocus) + ". There are three of us up here and somebody just set off a trip flare below us. We hear people climbing. If this mast goes, the whole island goes quiet, over.");
		Brief("Three soldiers guard " + Link("friends", "a radio relay") + " on a mountaintop. Small enemy teams are climbing toward it to blow it up.",
			"Search the slopes within 500 meters of the mast and stop every team before it gets there.",
			"They climb slowly and use the rocks. If a team gets to the mast, it needs less than a minute to set its charges.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1700))
			return;

		foreach (WADE_OS_Squad team : m_aEnemies)
		{
			team.MoveTo(m_vFocus, 8);
		}

		Say("Saber, we have you in sight. We heard stones falling, but we can't see over the edge. Check the slopes all around us.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (Every("climb", 60))
		{
			foreach (WADE_OS_Squad team : m_aEnemies)
			{
				if (team.Alive() > 0 && !team.IsNear(m_vFocus, 20))
					team.MoveTo(m_vFocus, 8);
			}
		}

		if (Lasts("charge", CountEnemiesNear(m_vFocus, 22) > 0, SET_CHARGE))
		{
			Blast(WADE_OS_Prefabs.BLAST_LARGE, m_vFocus);
			AddProp(WADE_OS_Prefabs.FIRE_LARGE, m_vFocus, 0);
			Lose(WADE_OS_RadioComponent.BASE, "Main to all... the relay just dropped off the net. We saw the flash from here. Saber, break off. We'll be on short-range radio for a while.");
			return;
		}

		if (CountEnemiesNear(m_vFocus, 60) > 0 && Once("close"))
			Say("They're right below the edge, I can hear them talking! Get them off us, Saber!");

		vector climber;
		if (Every("noise", 50) && FindNearestEnemy(m_vFocus, climber))
			Say(Any({"Noise on the " + WADE_OS_Tools.Compass(m_vFocus, climber) + " side again.", "Something moved, " + WADE_OS_Tools.Compass(m_vFocus, climber) + " slope. Can't see what.", "We heard a voice from the " + WADE_OS_Tools.Compass(m_vFocus, climber) + ", Saber."}));

		if (CountAlive(m_aEnemies) <= 1)
			Win(m_sCaller, Any({"No more noise from the slopes. The relay is up and the coffee is on. Thanks, Saber.", "We went to look over the edge. Nobody left down there. The mast stands, Saber."}));
	}

	//------------------------------------------------------------------------------------------------
	//! The only target here is ours.
	override bool FindAim(out vector aim)
	{
		return FindNearestEnemy(m_vFocus, aim);
	}

	//------------------------------------------------------------------------------------------------
	//! The mast itself cannot break, but it is dead without its generator. A rocket too close does the enemy's work.
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		Lose(WADE_OS_RadioComponent.BASE, "Main to all... the relay just dropped off the net, and it wasn't them. Saber, that was your fire. Break off.");
	}
}
