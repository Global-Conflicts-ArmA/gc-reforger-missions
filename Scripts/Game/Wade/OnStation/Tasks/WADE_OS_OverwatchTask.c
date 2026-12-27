//! Our people raid a compound. Whoever slips out the back is the crews' business.
class WADE_OS_OverwatchTask : WADE_OS_Task
{
	protected ref array<WADE_OS_Squad> m_aRunners = {};
	protected ref array<vector> m_aExits = {};
	protected int m_iRuns;
	protected int m_iEscaped;
	protected int m_iCaught;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_OverwatchTask()
	{
		SetName("overwatch", "Raid Overwatch", WADE_OS_EKind.RECON);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		return PlanFight(WADE_OS_ESite.COMPOUND, 90, 200);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float toFriends = WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends);
		AddFriends(m_sCaller, m_US.Squad(9), m_vFriends, toFriends + 180, WADE_OS_ELayout.FILE, 4);
		AddEnemies("guards", m_Enemy.Guards(Scale(5)), m_vFocus, toFriends, WADE_OS_ELayout.LOOSE, 10).Guard(m_vFocus, 14);
		Note("friends", m_vFriends, m_sCaller);
		Note("target", m_vFocus, "Target building");
		Call("Saber, " + m_sCaller + ". We're about to raid a compound at " + Describe(m_vFocus) + ". The people we want never fight, they run out the back. We'll handle the front door. You watch the back and stop everyone who runs with a weapon, over.");
		Brief(m_sCaller + " is raiding " + Link("target", "a compound") + " and starts from " + At("friends") + ". The wanted men inside usually run as soon as a raid begins.",
			"Circle the compound. Find everyone who runs out and stop them before they disappear in the woods.",
			"Runners leave one or two at a time, in any direction. " + m_sCaller + " goes in from the " + WADE_OS_Tools.Compass(m_vFocus, m_vFriends) + ", so nobody friendly is on the other three sides.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1500))
			return;

		Say("There you are. We're going in now. Watch the back, Saber!");
		SendFriends(m_vFocus);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (Every("press", 45))
			m_aFriends[0].Attack(m_vFocus, 12);

		if (m_iRuns < 4 && StageTime() > 25 + m_iRuns * 55)
			SendRunner();

		int open;
		foreach (int index, WADE_OS_Squad runner : m_aRunners)
		{
			if (!runner.IsReady())
			{
				open++;
				continue;
			}

			if (m_Said.Contains("runner" + index))
				continue;

			if (runner.Alive() == 0)
			{
				Once("runner" + index);
				m_iCaught++;
				Forget("run" + index);
				Say(Any({"Got him! Keep looking, there may be more.", "He's down. Nice shot, Saber."}));
				continue;
			}

			if (vector.DistanceXZ(runner.Where(), m_vFocus) > 620)
			{
				Once("runner" + index);
				m_iEscaped++;
				Forget("run" + index);
				Say("We've lost that one, he's in the deep woods. Watch the others!");
				continue;
			}

			open++;
			if (Every("move" + index, 40))
				runner.MoveTo(m_aExits[index], 10);
		}

		if (m_iRuns < 4 || open > 0)
			return;

		if (m_iCaught >= 3)
			Win(m_sCaller, "Compound is secure, and " + m_iCaught + " of the 4 who ran are accounted for. We've been trying to do that for weeks. Thank you, Saber.");
		else if (m_iCaught == 2)
			Win(m_sCaller, "Compound is secure. We got half of the ones who ran. I'll take half. Thanks, Saber.");
		else
			Lose(m_sCaller, "We have an empty compound and a lot of footprints, Saber. Most of them got away.");
	}

	//------------------------------------------------------------------------------------------------
	protected void SendRunner()
	{
		float front = WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends);
		float heading = front + 180 + Math.RandomFloat(-95, 95);
		int men = 1;
		if (GetFlight().CountCrewed() > 1)
			men = 2;

		vector start = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 22), 6);
		WADE_OS_Squad runner = AddEnemies("runner " + (m_iRuns + 1), WADE_OS_Side.Many(m_Enemy.m_sRifleman, men), start, heading, WADE_OS_ELayout.FILE, 3);
		runner.SetReach(5);
		runner.SetPace(EMovementType.RUN);
		vector exit = WADE_OS_Tools.Offset(m_vFocus, heading, 720);
		if (WADE_OS_Tools.IsWater(exit))
			exit = WADE_OS_Tools.Offset(m_vFocus, front + 180, 720);

		runner.MoveTo(exit, 10);
		m_aRunners.Insert(runner);
		m_aExits.Insert(exit);
		Note("run" + m_iRuns, WADE_OS_Tools.Offset(m_vFocus, heading, 90), "Ran this way");
		m_iRuns++;
		Say(Any({"Runner! Out the back, going " + WADE_OS_Tools.CompassOf(heading) + "!", "Somebody just jumped out of a window! He's running " + WADE_OS_Tools.CompassOf(heading) + "!", "We have a runner, " + WADE_OS_Tools.CompassOf(heading) + " side! Stop him!"}));
	}
}
