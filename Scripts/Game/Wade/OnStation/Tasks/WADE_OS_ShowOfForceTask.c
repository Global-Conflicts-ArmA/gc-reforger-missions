//! An angry crowd has closed in on a few soldiers. Noise solves more here than bullets.
class WADE_OS_ShowOfForceTask : WADE_OS_Task
{
	protected static const int NEEDED = 4;
	protected int m_iCounted;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ShowOfForceTask()
	{
		SetName("showofforce", "Show of Force", WADE_OS_EKind.FIRES);
		m_eWant = WADE_OS_EWant.PASS;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		return PlanPlace(WADE_OS_ESite.VILLAGE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector road;
		float heading;
		if (GetSites().FindRoad(m_vFocus, 120, road, heading))
			m_vFocus = road;

		m_vFriends = m_vFocus;
		AddRide(m_US, "patrol car", WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Tools.Offset(m_vFocus, heading + 90, 4), heading, false);
		AddFriends(m_sCaller, m_US.Guards(5), m_vFocus, heading, WADE_OS_ELayout.RING, 4).HoldFire(true);
		for (int i = 0; i < 3; i++)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading + i * 120, 14), 5);
			AddCivilians("crowd " + (i + 1), 5, place, 3);
		}

		AddProp(WADE_OS_Prefabs.FIRE_SMALL, WADE_OS_Tools.Offset(m_vFocus, heading, 18), 0);
		Note("friends", m_vFocus, m_sCaller);
		Call("Saber, " + m_sCaller + ". We're surrounded in a village at " + Describe(m_vFocus) + ", but not by soldiers. An angry crowd, rocks, bottles, a lot of shouting. I will not shoot at these people. Can you come down low and make some noise, over?");
		Brief("Five soldiers of " + m_sCaller + " stand in the middle of an angry crowd in " + Link("friends", "a village") + ".",
			"Scare the crowd away without firing a shot. Fly over it low and fast, " + NEEDED + " times.",
			"A pass counts below 30 meters and above 90 kilometers per hour. Watch out for wires, chimneys and your wingman. <b>Do not open fire.</b>");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (WADE_OS_Squad crowd : m_aBystanders)
		{
			if (crowd.IsReady() && crowd.Share() < 1)
			{
				Lose(m_sCaller, "Cease fire! There are people on the ground! Oh God... Saber, get out of here. Just go.");
				return;
			}
		}

		int passes = CountPasses(m_vFocus, 85, 30, 90);
		if (passes == m_iCounted)
			return;

		m_iCounted = passes;
		if (passes == 1)
			Say("Ha! That got their attention! Hats are flying. Again, Saber!");
		else if (passes == NEEDED - 1)
			Say("Most of them are leaving. One more like that!");
		else if (passes < NEEDED)
			Say("They're ducking! Some of them are backing off. Again!");

		// Every pass sends one group home.
		if (m_aBystanders.IsIndexValid(passes - 2))
		{
			WADE_OS_Squad crowd = m_aBystanders[passes - 2];
			crowd.SetPace(EMovementType.RUN);
			crowd.MoveTo(WADE_OS_Tools.Offset(m_vFocus, WADE_OS_Tools.HeadingTo(m_vFocus, crowd.Where()), 160), 15);
		}

		if (passes >= NEEDED)
			Win(m_sCaller, "And there goes the last one. We're getting in the truck and leaving before they remember why they were angry. No shots fired. I like your style, Saber.");
	}
}
