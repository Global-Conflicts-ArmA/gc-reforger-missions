//! Engineers clear a mined road and stop working whenever somebody shoots at them.
class WADE_OS_EngineersTask : WADE_OS_Task
{
	protected static const float WORK = 260; // Seconds of quiet the engineers need
	protected float m_fDone;
	protected int m_iTeams;
	protected float m_fNext = 25;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_EngineersTask()
	{
		SetName("engineers", "Working Under Fire", WADE_OS_EKind.DEFEND);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Sapper 2";
		return PlanPlace(WADE_OS_ESite.CROSSING);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		AddRide(m_US, "engineer truck", WADE_OS_Prefabs.US_TRUCK_REPAIR, WADE_OS_Tools.Offset(m_vFocus, m_fHeading, -24), m_fHeading, false);
		AddRide(m_US, "engineer gun truck", WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Tools.Offset(m_vFocus, m_fHeading, -38), m_fHeading, false, true);
		AddProp(WADE_OS_Prefabs.WRECK_TRUCK, WADE_OS_Tools.Offset(WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 16), m_fHeading + 90, 6), m_fHeading + 60);
		AddFriends("Sapper 2", m_US.Guards(5), m_vFocus, m_fHeading, WADE_OS_ELayout.LOOSE, 4).Guard(m_vFocus, 9);
		AddFriends("Sapper security", m_US.Squad(5), WADE_OS_Tools.Offset(m_vFocus, m_fHeading, -14), m_fHeading, WADE_OS_ELayout.RING, 9).Guard(WADE_OS_Tools.Offset(m_vFocus, m_fHeading, -14), 14);
		Note("friends", m_vFocus, "Sapper 2");
		Call("Saber, this is Sapper 2. We're digging mines out of the road at " + Describe(m_vFocus) + " and somebody keeps taking shots at us. Every time they shoot, my people have to stop. Can you keep them away until we're finished, over?");
		Brief("Engineers of Sapper 2 are clearing mines from " + Link("friends", "the road") + ". Small groups keep harassing them.",
			"Protect the engineers until the road is clear. They need about four minutes of quiet.",
			"The work stops while anyone is within 300 meters shooting at them. Look for the groups before they get into position.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1800))
			return;

		Say("Saber, we have you. My people go back to work now. If we stop talking, we're holding very still over something ugly.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken(0.45))
		{
			Lose("Sapper 2", "Saber, we've lost too many. The road stays closed. We're driving the wounded out.");
			return;
		}

		bool quiet = CountEnemiesNear(m_vFocus, 300) <= 1;
		if (quiet)
			m_fDone += 1;
		else if (Once("stop" + m_iTeams))
			Say(Any({"We're taking fire again! Work has stopped!", "Rounds coming in! Everybody down! Saber, find them!"}));

		vector enemy;
		if (!quiet && Every("where", 40) && FindNearestEnemy(m_vFocus, enemy))
			Say("They're to the " + WADE_OS_Tools.Compass(m_vFocus, enemy) + ", about " + WADE_OS_Tools.Range(vector.DistanceXZ(m_vFocus, enemy)) + ".");

		if (m_fDone > WORK * 0.5 && Once("half"))
			Say("Half of them are out. These are the old kind, they take time.");

		if (m_fDone > WORK * 0.85 && Once("last"))
			Say("One left. Give us one more minute, Saber.");

		if (m_fDone >= WORK)
		{
			Win("Sapper 2", "That's the last one. The road is clear and everyone still has ten fingers. Sapper 2 is packing up. Thank you, Saber.");
			return;
		}

		m_fNext -= 1;
		if (m_fNext > 0 || m_iTeams >= 5 || CountAlive(m_aEnemies) > 5)
			return;

		m_iTeams++;
		m_fNext = Math.RandomFloat(50, 80);
		vector from = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(420, 520));
		vector position;
		if (!WADE_OS_Tools.FindOverlook(m_vFocus, 170, 260, WADE_OS_Tools.HeadingTo(m_vFocus, from), 40, position))
			position = WADE_OS_Tools.Toward(m_vFocus, from, 200);

		SendEnemyTeam("harassers " + m_iTeams, Scale(4), from, position);
	}
}
