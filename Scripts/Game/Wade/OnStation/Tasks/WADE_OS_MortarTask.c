//! A mortar shells an outpost from somewhere behind the hills. The search area shrinks with every round.
class WADE_OS_MortarTask : WADE_OS_Task
{
	protected ref WADE_OS_Ride m_Tube;
	protected ref array<vector> m_aPits = {};
	protected float m_fShell = 10;
	protected int m_iRounds;
	protected int m_iMoves;
	protected float m_fRadius = 600;
	protected vector m_vGuess;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_MortarTask()
	{
		SetName("mortar", "Find the Mortar", WADE_OS_EKind.HUNT);
		SetSearch(600, 120);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		WADE_OS_Site post = PickSite(WADE_OS_ESite.OUTPOST);
		if (!post)
			return false;

		m_vFriends = post.m_vPlace;
		array<WADE_OS_Site> sites = {};
		GetSites().PickMany(WADE_OS_ESite.CAMP, m_vFriends, 2300, 500, 4, sites);
		GetSites().PickMany(WADE_OS_ESite.FIELD, m_vFriends, 2300, 500, 6, sites);
		foreach (WADE_OS_Site site : sites)
		{
			if (vector.DistanceXZ(site.m_vPlace, m_vFriends) > 700)
				m_aPits.Insert(site.m_vPlace);
		}

		if (m_aPits.Count() < 2)
			return false;

		m_vFocus = m_aPits[0];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS, m_vFriends, Math.RandomFloat(0, 360));
		AddFriends(m_sCaller, m_US.Squad(6), m_vFriends, 0, WADE_OS_ELayout.RING, 7).Guard(m_vFriends, 12);
		SetUpTube();
		Note("friends", m_vFriends, m_sCaller);
		Call("Saber, " + m_sCaller + " at " + Describe(m_vFriends) + ". We're under mortar fire. We can hear the tube, but we can't see it, it's behind the hills to our " + WADE_OS_Tools.Compass(m_vFriends, m_vFocus) + ". We guess somewhere around " + Grid(m_vGuess) + ". Find it before he gets the range right, over!");
		Brief("A mortar is shelling " + m_sCaller + " at " + Link("friends", "this outpost") + ". It fires from behind a hill, one or two kilometers away.",
			"Search the hills in that direction, find the mortar and take out the tube or its crew.",
			"With every round, " + m_sCaller + " can narrow down where it is, and gives you a better grid. Thin white smoke hangs over the pit after a shot. The crew may pack up and move.");
	}

	//------------------------------------------------------------------------------------------------
	protected void SetUpTube()
	{
		float heading = WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends);
		vector pit = WADE_OS_Tools.FindSpot(m_vFocus, 15, 1.5);
		m_Tube = AddGun(m_Enemy, "mortar", WADE_OS_Prefabs.MORTAR_82, pit, heading);
		AddProp(WADE_OS_Prefabs.CRATES_RU, WADE_OS_Tools.Offset(pit, heading + 180, 4), heading);
		AddEnemies("mortar crew " + m_iMoves, m_Enemy.Guards(3), WADE_OS_Tools.Offset(pit, heading + 90, 3), heading, WADE_OS_ELayout.RING, 3).Guard(pit, 6);
		AddPatrol("mortar guards " + m_iMoves, Scale(4), pit, 35);
		m_fRadius = 600;
		m_fDoubt = m_fRadius;
		m_vGuess = WADE_OS_Tools.Offset(pit, Math.RandomFloat(0, 360), Math.RandomFloat(100, 420));
		Note("search", m_vGuess, "Mortar, somewhere around");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (m_Tube.IsReady() && m_Tube.IsStopped())
		{
			Win(m_sCaller, Any({"No more whistling. You got him, Saber. We're coming out of our holes. Thank you.", "Tube is silent. " + m_sCaller + " can finally eat something. Thanks, Saber."}));
			return;
		}

		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "He's found the range... Saber, we have to leave this hill. Too many hurt.");
			return;
		}

		m_fShell -= 1;
		if (m_fShell > 0)
			return;

		m_fShell = Math.RandomFloat(20, 32);
		m_iRounds++;
		Shell(m_vFriends, 38);
		Smoke(WADE_OS_Prefabs.SMOKE_WHITE, m_Tube.Where(), 20);
		if (m_iRounds % 4 != 0)
			return;

		// Each correction halves the distance between the guess and the truth.
		m_fRadius = Math.Max(m_fRadius * 0.6, 140);
		m_vGuess = WADE_OS_Tools.Toward(m_vGuess, m_Tube.Where(), vector.DistanceXZ(m_vGuess, m_Tube.Where()) * 0.55);
		Note("search", m_vGuess, "Mortar, somewhere around");
		m_fDoubt = Math.Min(m_fDoubt, m_fRadius);
		string around = WADE_OS_Tools.ExactRange(m_fRadius);
		Say(Any({"We've timed the sound. He has to be within " + around + " of " + Grid(m_vGuess) + " now.", "Got a better direction on him. Try " + Grid(m_vGuess) + ", give or take " + around + ", Saber.", "That one was close! Look within " + around + " of " + Grid(m_vGuess) + ", Saber."}));
		if (m_iRounds < 16 || m_iMoves > 0 || IsCrewNear(m_Tube.Where(), 1200))
			return;

		// The old pit stays behind, empty.
		m_iMoves++;
		m_vFocus = m_aPits[1];
		m_Tube.Delete();
		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			squad.Delete();
		}

		SetUpTube();
		Say("Now it's coming from somewhere else! They've moved, " + WADE_OS_Tools.Compass(m_vFriends, m_vFocus) + " of us this time.");
	}
}
