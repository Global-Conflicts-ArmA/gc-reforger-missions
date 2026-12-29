//! A convoy is stuck in a bad place, and the mechanic sits somewhere else.
class WADE_OS_MechanicTask : WADE_OS_Task
{
	protected static const float WORK = 110;
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected ref WADE_OS_Passenger m_Mechanic;
	protected vector m_vTruck;
	protected int m_iTeams;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_MechanicTask()
	{
		SetName("mechanic", "Roadside Assistance", WADE_OS_EKind.LANDING);
		m_fLimit = 2100;
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Packmule";
		for (int i = 0; i < 8; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.CROSSING, 1800, 5000))
				return false;

			m_vTruck = m_vFocus;
			m_Road = GetSites().FindApproach(m_vTruck, 1200, 60);
			vector start;
			if (!m_Road || !PlanSecond(WADE_OS_ESite.FIELD, 1300, 4500, start))
				continue;

			m_vFocus = start;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		// The column stands at the crossroads and later drives away from it.
		m_Road = WADE_OS_Road.Create(WADE_OS_Tools.Reversed(m_Road.m_aPoints));
		m_Column = AddColumn(m_US, "Packmule", {WADE_OS_Prefabs.US_TRUCK_FUEL, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_HUMVEE_ARMED}, m_Road, 60, 4);
		m_vTruck = m_Column.Where();
		float heading = Math.RandomFloat(0, 360);
		AddRide(m_US, "repair truck", WADE_OS_Prefabs.US_TRUCK_REPAIR, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 29), 8, 3), heading + 90, false);
		m_Mechanic = AddPassenger("mechanic", m_US.m_sDriver, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 21), 4), heading + 180);

		Note("mechanic", m_vFocus, "Mechanic");
		Note("trucks", m_vTruck, "Packmule");
		Call("Saber, Packmule. Our fuel truck died at " + Describe(m_vTruck) + ", in the worst possible place, and it blocks everyone behind it. The only mechanic who can fix it sits at " + Describe(m_vFocus) + ". Could you bring him here before the wrong people notice us, over?");
		Brief("Packmule is stuck at " + Link("trucks", "this crossroads") + " behind its own broken-down fuel truck. A mechanic waits at " + Link("mechanic", "this field") + ".",
			"Fly the mechanic to the convoy and protect everyone until the truck runs again.",
			"Land within 60 meters of the trucks. The repair takes about two minutes. A fuel truck does not like stray bullets.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFailed()
	{
		if (m_Mechanic.IsLost())
		{
			Lose("Packmule", "The mechanic is dead. We're leaving the trucks and walking. This is a bad day, Saber.");
			return true;
		}

		if (!m_Column.IsReady() || m_Column.CountDriving() > 0)
			return false;

		Lose("Packmule", "There's nothing left here to repair, Saber. All trucks are gone. We're walking home.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsFailed() || !IsPickedUp(m_Mechanic))
			return;

		SayAs("Mechanic", "Toolbox is on, I'm on, my coffee isn't. Let's go look at that truck.");
		Forget("mechanic");
		m_vFocus = m_vTruck;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsFailed() || !IsSetDown(m_Mechanic, m_vTruck, 75))
			return;

		m_Mechanic.m_Squad.MoveTo(WADE_OS_Tools.Offset(m_vTruck, m_fHeading + 90, 3), 3);
		SayAs("Mechanic", "Who drove this thing? Never mind. Fuel pump. Two minutes. Somebody hold this.");
		m_eWant = WADE_OS_EWant.KILL;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (IsFailed())
			return;

		if (m_iTeams < 2 && StageTime() > 10 + m_iTeams * 45)
		{
			m_iTeams++;
			vector from = WADE_OS_Tools.Offset(m_vTruck, Math.RandomFloat(0, 360), 320);
			SendEnemyTeam("raiders " + m_iTeams, Scale(5), from, m_vTruck);
			Say("People in the woods, " + WADE_OS_Tools.Compass(m_vTruck, from) + "! They've found us, Saber!");
		}

		if (StageTime() < WORK)
			return;

		if (Once("fixed"))
			SayAs("Mechanic", "Try it now... Ha! Listen to that. I'm a genius.");

		if (CountEnemiesNear(m_vTruck, 260) > 1)
			return;

		m_Column.Drive(m_Road.m_aPoints, 38);
		Win("Packmule", "We're rolling, and the mechanic rides in the front seat like a king. Thank you, Saber.");
	}
}
