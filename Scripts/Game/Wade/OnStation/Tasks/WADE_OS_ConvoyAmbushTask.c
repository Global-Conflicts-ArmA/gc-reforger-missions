//! A supply convoy has driven into an ambush. The enemy is close, so every shot has to be placed well.
class WADE_OS_ConvoyAmbushTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected vector m_vEnemy;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ConvoyAmbushTask()
	{
		SetName("ambush", "Convoy Ambush", WADE_OS_EKind.CONTACT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Packmule";
		for (int i = 0; i < 6; i++)
		{
			m_Road = PlanRoad(2400, 1200);
			if (!m_Road)
				return false;

			m_vFocus = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 400, m_fHeading);
			float side = 90;
			if (WADE_OS_Tools.Chance(0.5))
				side = -90;

			if (WADE_OS_Tools.FindOverlook(m_vFocus, 110, 200, m_fHeading + side, 40, m_vEnemy))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> vehicles = {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_TRUCK_OPEN};
		m_Column = AddColumn(m_US, "Packmule", vehicles, m_Road, 385);
		m_Column.Drive(m_Road.m_aPoints, 40);
		m_Column.Halt();

		float heading;
		vector wreck = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 412, heading);
		float away = WADE_OS_Tools.HeadingTo(m_vEnemy, m_vFocus);
		wreck = WADE_OS_Tools.Offset(wreck, away, 5.5);
		AddProp(WADE_OS_Prefabs.WRECK_HUMVEE, wreck, heading + 35);
		Smoke(WADE_OS_Prefabs.FIRE_MEDIUM, wreck, 1500);

		// Behind the vehicles, on the side away from the enemy.
		m_vFriends = WADE_OS_Tools.Offset(WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 372, heading), away, 5);
		AddFriends("Packmule", m_US.Squad(7), m_vFriends, away + 180, WADE_OS_ELayout.LINE, 6).Guard(m_vFriends, 10);
		int soldiers = Scale(12);
		AddEnemies("ambush left", m_Enemy.Squad(soldiers / 2), WADE_OS_Tools.Offset(m_vEnemy, away - 90, 22), away, WADE_OS_ELayout.LINE, 6).Guard(WADE_OS_Tools.Offset(m_vEnemy, away - 90, 22), 14);
		AddEnemies("ambush right", m_Enemy.Squad(soldiers - soldiers / 2), WADE_OS_Tools.Offset(m_vEnemy, away + 90, 22), away, WADE_OS_ELayout.LINE, 6).Guard(WADE_OS_Tools.Offset(m_vEnemy, away + 90, 22), 14);

		Note("friends", m_vFocus, "Packmule");
		Call("Any aircraft on this net, this is Packmule! We're hit, we're hit! Lead vehicle is burning, we're stopped on the road at " + Describe(m_vFocus) + ". They're right on top of us in the trees. We need help now!");
		Brief("A supply convoy, callsign Packmule, was ambushed at " + Link("friends", "this place") + ". The first vehicle is burning and blocks the way. The drivers fight from behind their trucks.",
			"Clear the slope " + WADE_OS_Tools.Compass(m_vFocus, m_vEnemy) + " of the road so the convoy can get moving.",
			"<b>Danger close.</b> The enemy is less than " + WADE_OS_Tools.Range(vector.DistanceXZ(m_vEnemy, m_vFocus) + 40) + " from the trucks. Fly along the road, use the gun first, and keep rockets on the far side of the slope.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2200))
			return;

		Smoke(WADE_OS_Prefabs.SMOKE_RED, WADE_OS_Tools.Toward(m_vFocus, m_vEnemy, 60), 300);
		Say("I see you, I see you! Red smoke is between us and them. Everything " + WADE_OS_Tools.Compass(m_vFocus, m_vEnemy) + " of the smoke is hostile. You're cleared danger close, my initials are Mike Delta!");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken() || m_Column.CountDriving() == 0)
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber, Main. Packmule doesn't answer anymore. Ground forces will recover what's left. Break off and stay clear of that slope.");
			return;
		}

		if (!AreEnemiesBeaten(0.25))
			return;

		Say("They stopped shooting! Everybody back in the trucks! Saber, watch that slope while we get out of here.");
		vector trucks = m_Column.Where();
		m_aFriends[0].MoveTo(trucks, 10);
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (StageTime() >= 20 && Once("mount"))
		{
			WADE_OS_Ride truck = m_Column.GetHead();
			if (truck && truck.m_Body)
				m_aFriends[0].Board(truck.m_Body, 60);

			m_Column.Go();
		}

		if (m_Column.CountDriving() == 0)
		{
			Lose("Packmule", "Saber, the trucks are finished. We're walking out of here. Damn it.");
			return;
		}

		if (m_Column.GetWayDone() > 800 || StageTime() > 200)
			Win("Packmule", Any({"Saber, Packmule is clear of the kill zone and rolling. You saved a lot of people today.", "Packmule is out of there. Wounded are stable. Drinks are on us, Saber."}));
	}
}
