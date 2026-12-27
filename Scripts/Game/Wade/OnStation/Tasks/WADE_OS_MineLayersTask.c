//! A team mines the road ahead of a convoy that cannot stop in time.
class WADE_OS_MineLayersTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected float m_fWork = 1500; // Meters down the road where they dig
	protected int m_iHoles;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_MineLayersTask()
	{
		SetName("minelayers", "Mine Layers", WADE_OS_EKind.HUNT);
		SetSearch(600, 150);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Packmule";
		m_Road = PlanRoad(3600, 900);
		if (!m_Road)
			return false;

		m_fWork = Math.RandomFloat(1700, 2500);
		m_vFocus = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_fWork, m_fHeading);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = AddColumn(m_US, "Packmule", {WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_TRUCK_OPEN}, m_Road, 60, 3);
		vector side = WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 8);
		AddRide(m_Enemy, "mine truck", m_Enemy.m_aCars.GetRandomElement(), side, m_fHeading, false);
		AddProp(WADE_OS_Prefabs.CRATES_RU, WADE_OS_Tools.Offset(side, m_fHeading, 5), m_fHeading);
		WADE_OS_Squad diggers = AddEnemies("mine layers", m_Enemy.Guards(Scale(5)), WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 6), m_fHeading, WADE_OS_ELayout.LOOSE, 5);
		diggers.SetPace(EMovementType.WALK);
		diggers.SetReach(20);
		vector lookout = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading - 90, 45), 15);
		AddEnemies("lookouts", m_Enemy.Squad(Scale(4)), lookout, m_fHeading + 180, WADE_OS_ELayout.LINE, 5).Guard(lookout, 10);

		Note("digging", WADE_OS_Tools.Scatter(m_vFocus, 300), "Digging, somewhere around");
		Note("convoy", m_Column.Where(), "Packmule");
		Call("Saber, Packmule. We're on the road with three trucks, just left " + Describe(m_Road.GetStart()) + ". A shepherd says there are men digging holes in the road ahead of us, somewhere around " + At("digging") + ". We can't turn around here, it's too narrow. Can you fly ahead and check, over?");
		Brief("Packmule is driving down a narrow road and started at " + At("convoy") + ". Someone is laying mines in the road ahead, somewhere around " + At("digging") + ".",
			"Find the mine layers and stop them before the convoy gets there.",
			"The convoy drives slowly to give you time. Look for a vehicle parked beside the road and people who work with shovels.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Column.IsReady())
			return;

		if (m_fClock < GetFlightTime(m_vFocus) * 0.6)
			return;

		m_Column.Drive(m_Road.m_aPoints, 20);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (Every("mark", 20))
			Note("convoy", m_Column.Where(), "Packmule");

		if (Every("dig", 55) && !IsCrewNear(m_vFocus, 500))
		{
			m_iHoles++;
			int spot = m_iHoles % 3;
			vector hole = WADE_OS_Tools.Offset(m_vFocus, m_fHeading, spot * 14);
			m_aEnemies[0].MoveTo(hole, 3);
		}

		if (AreEnemiesBeaten(0.25))
		{
			Win("Packmule", Any({"We see your smoke up ahead. Engineers will dig out whatever they left. You just saved my whole convoy, Saber.", "Copy, road crew has been fired. Good one, Saber. We're stopping short and calling the engineers."}));
			return;
		}

		float gap = m_fWork - m_Column.GetWayDone();
		if (gap < 600 && Once("near"))
			Say("Saber, we're less than a kilometer from the spot. Tell me something good!");

		if (gap > 40 && m_Column.CountDriving() > 0)
			return;

		WADE_OS_Ride head = m_Column.GetHead();
		if (head)
		{
			Blast(WADE_OS_Prefabs.BLAST_LARGE, head.Where());
			AddProp(WADE_OS_Prefabs.FIRE_MEDIUM, head.Where(), 0);
		}

		m_Column.Halt();
		Lose("Packmule", "Mine! We hit a mine! First truck is gone! ... Saber, we needed you five minutes ago.");
	}
}
