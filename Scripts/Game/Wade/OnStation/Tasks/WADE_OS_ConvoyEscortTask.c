//! A convoy drives through hostile country. The crews fly ahead and clear its way.
class WADE_OS_ConvoyEscortTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ConvoyEscortTask()
	{
		SetName("escort", "Convoy Escort", WADE_OS_EKind.ESCORT);
		m_fSpotRange = 500;
		m_fLimit = 2400;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Packmule";
		m_Road = PlanRoad(2700, 700);
		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = AddColumn(m_US, "Packmule", {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_TRUCK_FUEL, WADE_OS_Prefabs.US_TRUCK_OPEN}, m_Road, 80, 3);
		int ambushes = Math.RandomIntInclusive(2, 3);
		for (int i = 0; i < ambushes; i++)
		{
			float heading;
			vector point = m_Road.At(0.28 + i * 0.24 + Math.RandomFloat(-0.05, 0.05), heading);
			float side = 90;
			if (WADE_OS_Tools.Chance(0.5))
				side = -90;

			vector hide;
			if (!WADE_OS_Tools.FindOverlook(point, 70, 160, heading + side, 45, hide))
				continue;

			AddEnemies("ambush " + (i + 1), m_Enemy.Squad(Scale(6)), hide, WADE_OS_Tools.HeadingTo(hide, point), WADE_OS_ELayout.LINE, 6).Guard(hide, 14);
		}

		Note("convoy", m_Column.Where(), "Packmule");
		Note("end", m_Road.GetEnd(), "Destination");
		Call("Saber, Packmule. Four trucks at " + Describe(m_Column.Where()) + ", going to " + Describe(m_Road.GetEnd()) + ". The last convoy on this road got shot up twice. We'd feel a lot better with you in front of us, over.");
		Brief("Packmule, a convoy of four vehicles, drives from " + At("convoy") + " to " + Link("end", "its destination") + ". The road has seen several ambushes.",
			"Escort the convoy. At least half of the vehicles have to arrive.",
			"The convoy starts when you are overhead. Fly ahead and search both sides of the road, 100 to 200 meters out. The convoy stops when it is shot at and drives on once the shooting ends.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 1200) || !m_Column.IsReady())
			return;

		Say("We have you overhead, Saber. Packmule is rolling. Go find us some empty road.");
		m_Column.Drive(m_Road.m_aPoints, 34);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Column.Where();
		if (Every("mark", 12))
			Note("convoy", m_vFocus, "Packmule");

		if (m_Column.CountDriving() * 2 < m_Column.m_aRides.Count())
		{
			Lose("Packmule", "Saber, we can't go on. Too many trucks are gone. We're circling up here and waiting for recovery.");
			return;
		}

		DriveCarefully(m_Column, 300);
		foreach (int index, WADE_OS_Squad team : m_aEnemies)
		{
			if (team.Alive() > 0 && !m_Said.Contains("found" + index) && IsSeen("team" + index, team.Where(), 550, 3))
			{
				Once("found" + index);
				Main("Saber, there are armed men by the road at " + Grid(team.Where()) + ", ahead of the convoy. Clear them out.");
				Note("team" + index, team.Where(), "Ambush");
			}
		}

		if (m_Column.GetWayLeft() > 60 && m_Column.CountArrived() == 0)
			return;

		int arrived = m_Column.CountDriving();
		if (arrived == m_Column.m_aRides.Count())
			Win("Packmule", "Packmule has arrived, four out of four. First time this month. You can fly in front of us any day, Saber.");
		else
			Win("Packmule", "Packmule has arrived with " + arrived + " trucks. It could have been a lot worse. Thank you, Saber.");
	}
}
