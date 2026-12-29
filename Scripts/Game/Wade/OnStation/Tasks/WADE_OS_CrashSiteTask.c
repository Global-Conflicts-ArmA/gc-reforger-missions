//! A Black Hawk is down. Hold off everyone who walks toward it until trucks pick up the crew.
class WADE_OS_CrashSiteTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected int m_iTeams;
	protected float m_fNext;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CrashSiteTask()
	{
		SetName("crashsite", "Crash Site", WADE_OS_EKind.DEFEND);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Lift 3";
		for (int i = 0; i < 5; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.FIELD))
				return false;

			m_Road = GetSites().FindApproach(m_vFocus, 2600, 320);
			if (m_Road && m_Road.m_fLength > 1500)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 13), 6);
		AddProp(WADE_OS_Prefabs.US_BLACKHAWK_WRECK, m_vFocus, Math.RandomFloat(0, 360));
		Smoke(WADE_OS_Prefabs.FIRE_MEDIUM, WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 5), 1800);
		WADE_OS_Squad crew = AddFriends("Lift 3", {WADE_OS_Prefabs.US_PILOT, WADE_OS_Prefabs.US_PILOT, m_US.m_sAutorifleman, m_US.m_sRifleman, m_US.m_sMedic}, m_vFriends, m_fHeading, WADE_OS_ELayout.RING, 4);
		crew.m_fProtected = 600;
		crew.Guard(m_vFriends, 8);
		Note("friends", m_vFocus, "Crash site");
		Call("Mayday, mayday, this is Lift 3! We are down at " + Describe(m_vFocus) + ". Bird is burning, five of us are out and alive. There are people walking toward us and they don't look like farmers. Saber, please tell me you're close!");
		Brief("A Black Hawk, callsign Lift 3, went down at " + Link("friends", "this field") + ". Its five people are alive. The enemy has seen the smoke.",
			"Keep everyone away from the crash site until a recovery team arrives by road and picks up the crew.",
			"Trucks are on their way from " + Grid(m_Road.GetStart()) + ". They cannot fight their way in, so the last stretch of the road has to be clear as well.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2000))
			return;

		SayAs(WADE_OS_RadioComponent.BASE, "Saber, Main. Recovery team is rolling, callsign Wrecker. Expect them in a few minutes. Until then you're all they have.");
		m_Column = AddColumn(m_US, "Wrecker", {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_TRUCK}, m_Road, 30);
		m_fNext = 8;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Main to Saber. Lift 3 is silent. They... they got to them first. Break off, Saber.");
			return;
		}

		PressAttack(m_vFriends, 40);
		m_fNext -= 1;
		if (m_fNext <= 0 && m_iTeams < 5 && CountAlive(m_aEnemies) < 9)
		{
			m_iTeams++;
			m_fNext = Math.RandomFloat(35, 60);
			vector from = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(300, 420));
			SendEnemyTeam("searchers " + m_iTeams, Scale(5), from, m_vFriends);
			Say(Any({"More people, " + WADE_OS_Tools.Compass(m_vFriends, from) + " of us!", "Movement in the trees, " + WADE_OS_Tools.Compass(m_vFriends, from) + "! They're coming for us!"}));
		}

		// The trucks leave late enough that the crews have something to do.
		if (StageTime() > 110 && m_Column.IsReady() && Once("trucks"))
		{
			m_Column.Drive(m_Road.m_aPoints, 42);
			SayAs("Wrecker", "Saber, Wrecker is on the road with two vehicles, coming from the " + WADE_OS_Tools.Compass(m_vFocus, m_Road.GetStart()) + ". Please don't shoot the big green truck.");
		}

		if (m_Column.CountDriving() == 0)
		{
			Lose("Wrecker", "Saber, both our vehicles are out. We can't reach them. We failed them.");
			return;
		}

		WADE_OS_Ride head = m_Column.GetHead();
		if (!head.HasArrived() && head.GetWayLeft() > 40)
			return;

		if (CountEnemiesNear(m_vFocus, 160) > 1)
		{
			if (Once("wait"))
				SayAs("Wrecker", "We're at the end of the road and there's shooting at the field. Clear it for us, Saber, then we load them.");

			return;
		}

		SayAs("Wrecker", "We see them! Come on, people, run!");
		vector truck = head.Where();
		m_aFriends[0].SetPace(EMovementType.RUN);
		m_aFriends[0].MoveTo(truck, 6);
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (AreFriendsBroken())
		{
			Lose("Wrecker", "They were almost here... Saber, we lost them. We're leaving.");
			return;
		}

		WADE_OS_Ride head = m_Column.GetHead();
		if (head && StageTime() < 200)
		{
			vector truck = head.Where();
			if (!m_aFriends[0].IsNear(truck, 18))
				return;
		}

		if (head && head.m_Body)
			m_aFriends[0].Board(head.m_Body, 40);

		Win("Wrecker", "All five are aboard. A few burns, one broken arm, nobody missing. Wrecker is heading home. You did that, Saber.");
	}
}
