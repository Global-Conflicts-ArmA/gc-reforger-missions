//! A visitor wants to see what a Kiowa can do. The targets are old trucks, and the clock is running.
class WADE_OS_GeneralTask : WADE_OS_Task
{
	protected static const float SHOW = 130; // Seconds from the first target to the last

	protected float m_fDeadline;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_GeneralTask()
	{
		SetName("general", "The General Is Watching", WADE_OS_EKind.SPECIAL);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Range Control";
		return PlanFight(WADE_OS_ESite.FIELD, 620, 950);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> trucks = {WADE_OS_Prefabs.RU_TRUCK, WADE_OS_Prefabs.RU_JEEP, WADE_OS_Prefabs.RU_TRUCK_OPEN, WADE_OS_Prefabs.RU_VAN};
		foreach (int index, ResourceName truck : trucks)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + index * 90, Math.RandomFloat(20, 45)), 10, 2.5);
			AddTarget("target", truck, place, Math.RandomFloat(0, 360), WADE_OS_Prefabs.BLAST_AMMO_SMALL);
		}

		float view = WADE_OS_Tools.HeadingTo(m_vFriends, m_vFocus);
		AddFriends("visitors", {WADE_OS_Prefabs.US_OFFICER, WADE_OS_Prefabs.US_OFFICER, WADE_OS_Prefabs.US_SERGEANT, WADE_OS_Prefabs.US_RADIOMAN, WADE_OS_Prefabs.US_RIFLEMAN}, m_vFriends, view, WADE_OS_ELayout.LINE, 2);
		AddRide(m_US, "general's car", WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFriends, view + 180, 14), 8, 2.5), view + 90, false);
		Smoke(WADE_OS_Prefabs.SMOKE_RED, m_vFocus, 600);

		Note("range", m_vFocus, "Four old trucks");
		Note("visitors", m_vFriends, "The general");
		Call("Saber, this is Range Control. We have a general here with a folding chair and binoculars. He wants to know why he should pay for helicopters. There are four old trucks in the field at " + Describe(m_vFocus) + ", marked with red smoke. Show him, over.");
		Brief("A visiting general sits on " + Link("visitors", "this hill") + " and wants to see a live-fire demonstration.",
			"Destroy the four old trucks in " + Link("range", "this field") + ". From the first explosion to the last one you have about two minutes.",
			"The clock starts with the first truck. Take your time to look for all four before you begin. <b>Never point your weapons at the hill with the general.</b>");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGeneralHurt()
	{
		if (!m_aFriends[0].IsReady() || m_aFriends[0].Share() == 1)
			return false;

		Lose("Range Control", "CEASE FIRE! CEASE FIRE! You've hit the visitors! Saber, you're grounded. You're so grounded.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsGeneralHurt() || CountTargetsLeft() == m_aTargets.Count())
			return;

		m_fDeadline = m_fClock + SHOW;
		Say("Boom! The general has put down his coffee. Clock is running, Saber. Two minutes.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		if (m_iStage == ACTION && CountTargetsLeft() > 0)
			Say(Any({"That's another one! " + CountTargetsLeft() + " left.", "He's nodding. " + CountTargetsLeft() + " to go.", "Right in the middle! " + CountTargetsLeft() + " more."}));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsGeneralHurt())
			return;

		if (CountTargetsLeft() == 0)
		{
			Win("Range Control", "He's standing on his chair and clapping! A general! Next year's fuel is safe, Saber. Beautiful work.");
			return;
		}

		float left = m_fDeadline - m_fClock;
		if (left < 45 && Once("hurry"))
			Say("Forty seconds, Saber. He's looking at his watch.");

		if (left < 0)
			Lose("Range Control", "Time. He's folding his chair and says that next year we might get bicycles. Well, thanks for the noise, Saber.");
	}
}
