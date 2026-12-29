//! A squad under fire is running dry. Two boxes of ammunition fit between the skids.
class WADE_OS_AmmoDropTask : WADE_OS_Task
{
	protected vector m_vSupply;
	protected int m_iTeams;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_AmmoDropTask()
	{
		SetName("ammodrop", "Running Dry", WADE_OS_EKind.LANDING);
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		if (!PlanPlace(WADE_OS_ESite.OUTPOST))
			return false;

		m_vFriends = m_vFocus;
		return PlanSecond(WADE_OS_ESite.FIELD, 900, 3500, m_vSupply);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading = Math.RandomFloat(0, 360);
		vector side = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vSupply, heading, 28), 8, 3);
		AddRide(m_US, "supply truck", WADE_OS_Prefabs.US_TRUCK_OPEN, side, heading + 90, false);
		AddProp(WADE_OS_Prefabs.CRATES_US, WADE_OS_Tools.Offset(m_vSupply, heading, 21), heading);
		AddFriends("loaders", m_US.Guards(3), WADE_OS_Tools.Offset(m_vSupply, heading, 23), heading + 180);
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS_2, m_vFriends, heading);
		WADE_OS_Squad squad = AddFriends(m_sCaller, m_US.Squad(7), m_vFriends, heading, WADE_OS_ELayout.RING, 9);
		squad.m_fProtected = 700;
		squad.Guard(m_vFriends, 14);
		m_vFocus = m_vSupply;

		Note("supply", m_vSupply, "Ammunition");
		Note("friends", m_vFriends, m_sCaller);
		Call("Saber, " + m_sCaller + " on the hill at " + Describe(m_vFriends) + ". We're counting single rounds up here. There's a supply truck at " + Describe(m_vSupply) + ", but no road to us. Can you land there, let them strap a few boxes to your skids, and bring them up, over?");
		Brief(m_sCaller + " holds " + Link("friends", "a hill") + " and is almost out of ammunition. No truck gets up there. A supply truck waits at " + Link("supply", "this field") + ".",
			"Land next to " + Link("supply", "the supply truck") + " and wait until the boxes are strapped on. Then take them up the hill and set them down close to the squad.",
			"Loading takes about ten seconds on the ground. Up on the hill a low hover is enough, they pull the boxes off themselves. The enemy is close to the hill.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (GetFlight().GetLanded(m_vSupply, 60) && Once("loading"))
			SayAs("Supply", "Good landing. Stay just like that, two boxes on each side... don't touch anything.");

		if (!IsLoaded(m_vSupply, 60, 11))
			return;

		SayAs("Supply", "Boxes are on. You'll feel the weight, so easy on the takeoff. Go, they need it badly.");
		Forget("supply");
		m_vFocus = m_vFriends;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsLost())
			return;

		if (!m_Carrier.IsFlyable())
		{
			m_vFocus = m_vSupply;
			Note("supply", m_vSupply, "Ammunition");
			SayAs("Supply", "We saw you go down. We're strapping boxes for the next one. Hurry, if there is anybody left up there.");
			Next(APPROACH);
			return;
		}

		if (IsCrewNear(m_vFriends, 1300) && Once("smoke"))
		{
			Smoke(WADE_OS_Prefabs.SMOKE_GREEN, m_vFriends, 300);
			Say("We see you coming! Green smoke is on the spot. They're shooting from below, so don't stay long.");
		}

		if (IsCrewNear(m_vFriends, 1800) && m_iTeams < 3 && (m_iTeams == 0 || Every("team", 50)))
		{
			vector from = WADE_OS_Tools.Offset(m_vFriends, Math.RandomFloat(0, 360), 300);
			SendEnemyTeam("attackers " + m_iTeams, Scale(5), from, WADE_OS_Tools.Toward(m_vFriends, from, 90));
			m_iTeams++;
		}

		if (!IsUnloaded(m_vFriends, 32, 6))
			return;

		Say("Boxes are off! Oh, that's beautiful. Get out of here, Saber, we have some shooting to catch up on!");
		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			squad.SetSkill(EAISkill.EXPERT);
		}

		m_eWant = WADE_OS_EWant.KILL;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	protected bool AreFriendsLost()
	{
		if (!m_aFriends[1].IsReady() || !m_aFriends[1].IsBroken())
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "Too late, Saber. The hill has gone quiet. They ran out before you got there.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (AreFriendsLost())
			return;

		if (StageTime() > 30 && (AreEnemiesBeaten(0.4) || StageTime() > 120))
			Win(m_sCaller, "They didn't expect us to shoot back. The hill is ours, and we have boxes to spare. Thank you, Saber.");
	}
}
