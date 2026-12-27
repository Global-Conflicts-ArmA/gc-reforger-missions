//! Fuel for a whole battalion under camouflage nets. Burn all of it.
class WADE_OS_FuelDepotTask : WADE_OS_Task
{
	//------------------------------------------------------------------------------------------------
	void WADE_OS_FuelDepotTask()
	{
		SetName("fueldepot", "Fuel Depot", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		return PlanPlace(WADE_OS_ESite.DEPOT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		int tankers = 3;
		if (GetFlight().CountCrewed() < 2)
			tankers = 2;

		for (int i = 0; i < tankers; i++)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + i * 120, 17), 7, 2.5);
			AddTarget("tanker", WADE_OS_Prefabs.RU_TRUCK_FUEL, place, m_fHeading + i * 120 + 90, WADE_OS_Prefabs.BLAST_FUEL);
			AddProp(WADE_OS_Prefabs.NET_FUEL, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + i * 120 + 55, 21), 6, 2), m_fHeading + i * 40);
		}

		AddTarget("fuel trailer", WADE_OS_Prefabs.FUEL_TRAILER, WADE_OS_Tools.FindSpot(m_vFocus, 5, 2), m_fHeading, WADE_OS_Prefabs.BLAST_FUEL_SMALL);
		AddProp(WADE_OS_Prefabs.TENT_SUPPLY_RU, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 32), m_fHeading);
		AddEnemyTeams("guards", Scale(8), m_vFocus, 40, Math.RandomFloat(0, 360));
		AddPatrol("patrol", 3, m_vFocus, 70);
		AddAirDefense(WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 60), Math.RandomFloat(0, 360));

		Note("depot", m_vFocus, "Fuel depot");
		Call("Saber flight, Main. Scouts found a fuel depot at " + Describe(m_vFocus) + ". Tanker trucks and a trailer under nets, a dozen people around it. Everything they drive runs on what's parked there. Burn it down, over.");
		Brief("Scouts have found an enemy fuel depot at " + Link("depot", "this place") + ". " + tankers + " tanker trucks and a fuel trailer stand under camouflage nets.",
			"Destroy every tanker and the trailer.",
			"Stay out of the fireball: shoot from more than 200 meters. Guards carry machine guns and rifles, and there may be a heavier gun.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		ReportTargets(WADE_OS_RadioComponent.BASE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (CountTargetsLeft() == 0)
			Win(WADE_OS_RadioComponent.BASE, Any({"Saber, we can see that column of smoke from the tower. Depot is gone. Good work.", "Main copies the depot burning end to end. Their trucks will be walking next week. Well done, Saber."}));
	}
}
