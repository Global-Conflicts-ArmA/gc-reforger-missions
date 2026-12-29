//! A truck drowns the radio net in noise. The noise gets louder the closer a crew flies to it.
class WADE_OS_JammerTask : WADE_OS_Task
{
	protected static const float HEARD = 3200;
	protected vector m_vCenter;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_JammerTask()
	{
		SetName("jammer", "Jammer", WADE_OS_EKind.STRIKE);
		SetSearch(900, 250);
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.CAMP, 1800, 5000))
			return false;

		m_vCenter = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(200, 850));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector place = WADE_OS_Tools.FindSpot(m_vFocus, 12, 2.5);
		AddTarget("jammer", WADE_OS_Prefabs.RU_TRUCK_COMMAND, place, m_fHeading, WADE_OS_Prefabs.BLAST_FUEL_SMALL);
		AddProp(WADE_OS_Prefabs.ANTENNA_RU, WADE_OS_Tools.Offset(place, m_fHeading + 90, 7), m_fHeading);
		AddProp(WADE_OS_Prefabs.GENERATOR, WADE_OS_Tools.Offset(place, m_fHeading - 90, 6), m_fHeading);
		AddEnemyTeams("guards", Scale(5), place, 25, m_fHeading);
		AddPatrol("patrol", 3, place, 50);
		Note("center", m_vCenter, "Jammer, somewhere here");
		Call("Saber flight, Main... -ear me? Somebody is... noise on every channel. It comes from a truck with a tall antenna, somewhere around " + Describe(m_vCenter) + ". Your radios will tell you... louder the closer you get. Find it and shut it up, over.");
		Brief("A jammer drowns our radio net in noise. Direction finding puts it somewhere within a kilometer of " + At("center") + ".",
			"Find the truck that carries the jammer and destroy it.",
			"Use your own radio as a compass. The crew chief reads out how strong the noise is. When the number goes up, you are flying in the right direction.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		Win(WADE_OS_RadioComponent.BASE, Any({"Saber flight, Main. Oh, that's much better. I can hear every one of you. Jammer is off the air. Good job.", "Radio check... loud and clear! Whatever you hit, that was it. Thank you, Saber."}));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		float distance = GetFlight().DistanceTo(m_vFocus);
		if (distance > HEARD || !Every("signal", 20))
			return;

		int strength = Math.Clamp(100 - distance / HEARD * 100, 1, 99);
		string text = "Noise level " + strength + " percent.";
		if (strength > 88)
			text = text + " You're right on top of it. Look for the antenna.";
		else if (strength > 70)
			text = text + " Very strong. It's close.";

		if (strength > 70)
			m_eWant = WADE_OS_EWant.KILL;

		SayAs("Radio", text);
	}
}
