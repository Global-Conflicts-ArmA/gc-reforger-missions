//! An outpost on a hill is attacked from several directions, one wave after another.
class WADE_OS_OutpostTask : WADE_OS_Task
{
	protected int m_iWave;
	protected float m_fFirst;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_OutpostTask()
	{
		SetName("outpost", "Outpost Under Attack", WADE_OS_EKind.DEFEND);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_fFirst = Math.RandomFloat(0, 360);
		return PlanPlace(WADE_OS_ESite.OUTPOST);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS, WADE_OS_Tools.Offset(m_vFocus, m_fFirst, 14), m_fFirst);
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS_2, WADE_OS_Tools.Offset(m_vFocus, m_fFirst + 130, 14), m_fFirst + 130);
		AddProp(WADE_OS_Prefabs.TENT_COMMAND_US, WADE_OS_Tools.Offset(m_vFocus, m_fFirst + 250, 9), m_fFirst);
		AddGun(m_US, "outpost gun", WADE_OS_Prefabs.GUN_M2, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fFirst, 10), 5, 1.2), m_fFirst);
		WADE_OS_Squad squad = AddFriends(m_sCaller, m_US.Squad(9), m_vFocus, m_fFirst, WADE_OS_ELayout.RING, 11);
		squad.m_fProtected = 420;
		squad.Guard(m_vFocus, 18);
		Note("friends", m_vFocus, m_sCaller + "'s outpost");
		Call("Saber, this is " + m_sCaller + " at the outpost, " + Describe(m_vFocus) + ". We have movement all around the hill and they're not hiding it. I've got nine people up here. How fast can you be overhead?");
		Brief("Nine soldiers of " + m_sCaller + " hold " + Link("friends", "an outpost") + ". The enemy is gathering around the hill.",
			"Keep the outpost from being overrun until the attack is broken.",
			"Expect them from more than one direction. " + m_sCaller + " calls out where they come from. Stop them on the slope, before they mix with the defenders.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsCrewNear(m_vFocus, 2000) || m_fClock > 240)
		{
			SendWave();
			Next(ACTION);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SendWave()
	{
		m_iWave++;
		int teams = 1 + m_iWave / 2;
		float heading = m_fFirst + (m_iWave - 1) * 130;
		for (int i = 0; i < teams; i++)
		{
			vector from = WADE_OS_Tools.Offset(m_vFocus, heading + i * 55, Math.RandomFloat(300, 380));
			SendEnemyTeam("wave " + m_iWave + " team " + i, Scale(5 + m_iWave), from, m_vFocus);
		}

		vector side = WADE_OS_Tools.Offset(m_vFocus, heading + (teams - 1) * 27, 330);
		Note("wave", side, "Attack");
		string where = WADE_OS_Tools.Compass(m_vFocus, side);
		if (m_iWave == 1)
			Say("Here they come! Slope to the " + where + ", moving from tree to tree. Light them up, Saber!");
		else if (m_iWave == 2)
			Say("They're not done! New group from the " + where + ", more of them this time!");
		else
			Say("This looks like everything they have! From the " + where + ", both flanks! Give it all you've got!");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber, Main. The outpost is gone. A few of them made it down the hill on their own. Break off, there is nothing left to defend.");
			return;
		}

		PressAttack(m_vFocus, 40);
		if (!AreEnemiesBeaten(0.2) || StageTime() < 20)
			return;

		if (m_iWave >= 3)
		{
			Win(m_sCaller, Any({"They're running! Saber, the hill is still ours. I don't know how to thank you.", "That broke them. All quiet on the slope. " + m_sCaller + " still holds the outpost, thanks to you."}));
			return;
		}

		Say(Any({"They pulled back. Reload if you need to, I don't think it's over.", "Slope is quiet for now. We're redistributing ammo. Stay close, Saber."}));
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (StageTime() < 55)
			return;

		SendWave();
		Next(ACTION);
	}
}
