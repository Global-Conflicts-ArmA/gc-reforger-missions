//! The relay on the mountain is broken, and only one woman on the island can repair it.
class WADE_OS_TechnicianTask : WADE_OS_Task
{
	protected static const float WORK = 100;
	protected vector m_vRelay;
	protected ref WADE_OS_Passenger m_Technician;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_TechnicianTask()
	{
		SetName("technician", "House Call", WADE_OS_EKind.LANDING);
		m_fLimit = 2100;
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Signal 5";
		if (!PlanPlace(WADE_OS_ESite.RELAY, 1200, 6500))
			return false;

		m_vRelay = m_vFocus;
		vector start;
		if (!PlanSecond(WADE_OS_ESite.FIELD, 900, 4500, start))
			return false;

		m_vFocus = start;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading = Math.RandomFloat(0, 360);
		vector van = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 28), 8, 2.5);
		AddRide(m_US, "signal truck", WADE_OS_Prefabs.US_HUMVEE_COVERED, van, heading + 90, false);
		m_Technician = AddPassenger("Signal 5", m_US.m_sRadioman, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 22), 4), heading + 180);
		AddProp(WADE_OS_Prefabs.ANTENNA_US, m_vRelay, heading);
		AddProp(WADE_OS_Prefabs.GENERATOR, WADE_OS_Tools.Offset(m_vRelay, heading + 90, 6), heading);

		Note("technician", m_vFocus, "Signal 5");
		Note("relay", m_vRelay, "Broken relay");
		Call("Saber, Signal 5. I'm at " + Describe(m_vFocus) + " with a toolbox and a problem. The relay up at " + Describe(m_vRelay) + " is dead and there's no road to it. I hate flying, and I hate heights. Can you give me a lift, over?");
		Brief("The radio relay on " + Link("relay", "a mountaintop") + " has failed. The only technician who knows it waits at " + Link("technician", "this field") + ".",
			"Pick up the technician, take them up to the relay and wait until the repair is finished.",
			"The top is narrow. Look for the flattest spot within 50 meters of the mast. The repair takes under two minutes, and the area is not as empty as it looks.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsTechnicianLost()
	{
		if (!m_Technician.IsLost())
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "Signal 5 doesn't answer. That was the only one who understood that machine. Come home, Saber.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsTechnicianLost() || !IsPickedUp(m_Technician))
			return;

		Say("I'm on. My eyes are closed. Tell me when it's over.");
		Forget("technician");
		m_vFocus = m_vRelay;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsTechnicianLost() || !IsSetDown(m_Technician, m_vRelay, 65))
			return;

		m_Technician.m_Squad.MoveTo(m_vRelay, 4);
		Say("Oh, it's the power supply. It's always the power supply. Give me a minute or two, and please don't leave me here.");
		m_eWant = WADE_OS_EWant.STAY;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (IsTechnicianLost())
			return;

		if (StageTime() > 20 && Once("visitors"))
		{
			vector from = WADE_OS_Tools.Offset(m_vRelay, Math.RandomFloat(0, 360), 330);
			SendEnemyTeam("visitors", Scale(5), from, m_vRelay);
			m_bFight = true;
			SayAs(WADE_OS_RadioComponent.BASE, "Saber, somebody else has noticed your landing. People are climbing toward the relay from the " + WADE_OS_Tools.Compass(m_vRelay, from) + ".");
		}

		if (StageTime() > WORK * 0.6 && Once("half"))
			Say("Almost there. Is that shooting? That's shooting, isn't it?");

		if (StageTime() < WORK)
			return;

		if (Once("done"))
		{
			Main("Radio check... five by five! The whole north is back on the net!");
			Say("It works! A patrol picks me up on foot, thank you very much. I'm never flying again. Just make sure nobody follows me.");
			m_eWant = WADE_OS_EWant.KILL;
		}

		if (AreEnemiesBeaten(0.3))
			Win("Signal 5", "I'm on my way down with the patrol. The relay is humming like a cat. Thank you, Saber.");
		else if (StageTime() > WORK + 240)
			Win("Signal 5", "I made it down, no thanks to those people behind me. The relay works, Saber.");
	}
}
