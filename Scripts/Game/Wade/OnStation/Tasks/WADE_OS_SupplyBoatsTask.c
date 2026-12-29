//! Boats unload weapons on a lonely stretch of coast.
class WADE_OS_SupplyBoatsTask : WADE_OS_Task
{
	//------------------------------------------------------------------------------------------------
	void WADE_OS_SupplyBoatsTask()
	{
		SetName("boats", "Supply Boats", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		return PlanPlace(WADE_OS_ESite.COAST);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		int boats = 3;
		if (GetFlight().CountCrewed() < 2)
			boats = 2;

		// The heading of a coast site points out to sea.
		vector beach = m_vFocus;
		for (int i = 0; i < boats; i++)
		{
			vector place = WADE_OS_Tools.Offset(beach, m_fHeading + 90, (i - 1) * 14);
			AddTarget("boat", WADE_OS_Prefabs.RU_BOAT, place, m_fHeading + Math.RandomFloat(-25, 25), WADE_OS_Prefabs.BLAST_FUEL_SMALL);
			AddProp(WADE_OS_Prefabs.CRATES_RU, WADE_OS_Tools.Offset(place, m_fHeading + 180, 9), Math.RandomFloat(0, 360));
		}

		vector inland = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(beach, m_fHeading + 180, 40), 15, 2.5);
		AddTarget("truck", m_Enemy.m_aTrucks[0], inland, m_fHeading + 90, WADE_OS_Prefabs.BLAST_AMMO_SMALL);
		AddEnemies("carriers", m_Enemy.Guards(Scale(6)), WADE_OS_Tools.Offset(beach, m_fHeading + 180, 14), m_fHeading, WADE_OS_ELayout.LOOSE, 8).Roam(WADE_OS_Tools.Offset(beach, m_fHeading + 180, 18), 22);
		AddEnemyTeams("guards", Scale(5), inland, 25, m_fHeading + 180);
		AddAirDefense(WADE_OS_Tools.Offset(inland, m_fHeading + 90, 30), m_fHeading);

		Note("beach", m_vFocus, "Boats");
		Call("Saber flight, Main. The coast watch saw boats without lights go ashore at " + Describe(m_vFocus) + ". They're unloading crates into a truck right now. Sink the boats and burn the truck before that cargo disappears into the hills, over.");
		Brief("Boats are unloading weapons at " + Link("beach", "the shore") + ". A truck waits a few meters inland.",
			"Destroy the boats and the truck.",
			"Coming in from the sea keeps your misses in the water. Watch the slope behind the beach for guards.");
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
			Win(WADE_OS_RadioComponent.BASE, Any({"Coast watch confirms, nothing left on that beach but driftwood. Good job, Saber.", "Boats and truck are gone. Somebody is going to be very angry about that invoice. Well done."}));
	}
}
