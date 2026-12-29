//! The enemy has closed a road, and a column of ours waits in front of it.
class WADE_OS_RoadblockTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected ref WADE_OS_Ride m_Armor;
	protected float m_fBlock = 900; // Meters down the road

	//------------------------------------------------------------------------------------------------
	void WADE_OS_RoadblockTask()
	{
		SetName("roadblock", "Blocked Road", WADE_OS_EKind.CONTACT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_Road = PlanRoad(1900, 1200);
		if (!m_Road)
			return false;

		m_vFriends = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 120, m_fHeading);
		m_vFocus = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_fBlock, m_fHeading);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = AddColumn(m_US, m_sCaller, {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_HUMVEE_COVERED}, m_Road, 120, 4);
		m_Column.Drive(m_Road.m_aPoints, 38);
		m_Column.Halt();

		// Everything stands beside the road, so the column can drive through later.
		float back = m_fHeading + 180;
		vector shoulder = WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 7.5);
		m_Armor = AddRide(m_Enemy, "armored car", m_Enemy.m_aArmor.GetRandomElement(), shoulder, back, true, true);
		vector left = WADE_OS_Tools.Offset(m_vFocus, m_fHeading - 90, 9);
		AddProp(WADE_OS_Prefabs.CAMP_RU_SANDBAGS_2, left, back);
		AddGun(m_Enemy, "machine gun", WADE_OS_Prefabs.GUN_PKM, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(left, back, 5), 4, 1), back);
		AddEnemies("roadblock", m_Enemy.Squad(Scale(7)), WADE_OS_Tools.Offset(left, m_fHeading, 5), back, WADE_OS_ELayout.LOOSE, 7).Guard(left, 14);
		vector wood = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 45), 15);
		AddEnemies("side guard", m_Enemy.Squad(Scale(4)), wood, back, WADE_OS_ELayout.LINE, 6).Guard(wood, 12);
		if (WADE_OS_Tools.Chance(0.5))
			AddAirDefense(WADE_OS_Tools.Offset(m_vFocus, m_fHeading - 90, 60), back);

		Note("friends", m_vFriends, m_sCaller);
		Note("block", m_vFocus, "Roadblock");
		Call("Saber, " + m_sCaller + ". We're trying to get three vehicles through at " + Describe(m_vFriends) + " and there's a roadblock up ahead. Armor on the shoulder, a machine gun, people in the trees. We're not driving into that. Can you open the road, over?");
		Brief(m_sCaller + " has stopped at " + Link("friends", "this point") + ". The enemy closed the road at " + Link("block", "the roadblock") + " with an armored vehicle and infantry.",
			"Destroy the armored vehicle and clear the infantry on both sides of the road. Then watch over " + m_sCaller + " while it drives through.",
			"The armored vehicle has a heavy gun. Shoot from as far as your weapons reach, and do not hover in front of it.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2300))
			return;

		Say("We see you coming in, Saber. Our vehicles have an orange panel on the hood. Everything past the next bend is not us.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (m_Armor.IsReady() && m_Armor.IsStopped() && Once("armor"))
			Say(Any({"That's the armor burning! Now the ones on foot.", "Big fire at the roadblock, that has to be the armor. Get the rest of them."}));

		if (!m_Armor.IsReady() || !m_Armor.IsStopped() || !AreEnemiesBeaten(0.3))
			return;

		Say("Looks open to us. " + m_sCaller + " is rolling. Keep an eye on both sides, Saber.");
		m_Column.Go();
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (m_Column.CountDriving() == 0)
		{
			Lose(m_sCaller, "Saber, all our vehicles are out. We're walking back. This road is closed for today.");
			return;
		}

		if (m_Column.GetWayDone() > m_fBlock + 180 || StageTime() > 260)
			Win(m_sCaller, Any({"We're past it. Road is open again. Thanks for the door, Saber.", m_sCaller + " is through the roadblock. That would have been ugly without you."}));
	}
}
