//! An assault team wants the rockets at an exact minute, right before it kicks in the door.
class WADE_OS_TimeOnTargetTask : WADE_OS_Task
{
	protected float m_fStrike;
	protected bool m_bEarly;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_TimeOnTargetTask()
	{
		SetName("timeontarget", "Time on Target", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		return PlanFight(WADE_OS_ESite.COMPOUND, 200, 330);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float toFriends = WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends);
		vector parking = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 15), 6, 2.5);
		AddTarget("truck", m_Enemy.m_aTrucks[0], parking, m_fHeading, WADE_OS_Prefabs.BLAST_AMMO_SMALL);
		AddEnemyTeams("garrison", Scale(13), m_vFocus, 32, toFriends);
		AddGun(m_Enemy, "machine gun", WADE_OS_Prefabs.GUN_PKM, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, toFriends, 22), 6, 1.2), toFriends);
		AddFriends(m_sCaller, m_US.Squad(9), m_vFriends, toFriends + 180, WADE_OS_ELayout.LINE, 4).Guard(m_vFriends, 10);

		m_fStrike = Math.Round((GetFlightTime(m_vFocus) + 200) / 60) * 60;
		Note("friends", m_vFriends, m_sCaller);
		Note("target", m_vFocus, "Target");
		int minutes = m_fStrike / 60;
		Call("Saber, " + m_sCaller + ", whispering. We're lying in the bushes next to a compound at " + Describe(m_vFocus) + ". I want your rockets on it in exactly " + minutes + " minutes, not sooner. The moment you're done, we go in. Stay out of earshot until then. How copy?");
		Brief(m_sCaller + " lies hidden at " + Link("friends", "this point") + ", ready to storm " + Link("target", "a compound") + ". The garrison has no idea.",
			"Hit the compound with everything you have at the agreed time, " + minutes + " minutes after the call. " + m_sCaller + " counts down on the radio.",
			"Stay more than two kilometers away until the last minute. If you strike early, the garrison is awake before the assault. If you are late, " + m_sCaller + " goes in alone.");
	}

	//------------------------------------------------------------------------------------------------
	//! The compound only wakes up when somebody makes noise.
	override protected void StartFight()
	{
		if (m_iStage != APPROACH)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		float left = m_fStrike - m_fClock;
		if (left < 120 && Once("two"))
			Say("Two minutes, Saber. Quiet down here. One guard is smoking.");

		if (left < 60 && Once("one"))
			Say("One minute. Start your run whenever you need to.");

		if (left < 20 && Once("ten"))
			Say("Twenty seconds. Heads down, people.");

		bool shooting = CountTargetsLeft() == 0 || ShareAlive(m_aEnemies) < 0.95;
		bool noticed = left > 40 && IsCrewNear(m_vFocus, 700);
		if (left > 25 && (shooting || noticed))
		{
			m_bEarly = true;
			Say("Too early, Saber, they're awake! Lights are on, everybody is running around! We have to go now!");
			Assault();
			return;
		}

		if (shooting && Once("hit"))
			Say("Impact! Beautiful! Keep it coming, we're getting up!");

		if (left < -25 || (shooting && left < -12))
			Assault();
	}

	//------------------------------------------------------------------------------------------------
	protected void Assault()
	{
		Next(ACTION);
		StartFight();
		SendFriends(m_vFocus);
		if (!m_bEarly)
			Say("Going in, going in! Shift your fire to the far side of the compound!");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "Saber, we're shot to pieces in here. Pulling back over the wall. The assault failed.");
			return;
		}

		if (Every("press", 50))
			SendFriends(m_vFocus);

		if (!AreEnemiesBeaten(0.2))
			return;

		if (m_bEarly)
			Win(m_sCaller, "Compound is ours. That got loud faster than I wanted, but we're all standing. Thanks, Saber.");
		else
			Win(m_sCaller, "Compound is ours, start to finish in no time at all. You could set a watch by you, Saber.");
	}
}
