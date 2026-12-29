//! Three hidden stores of weapons. Nobody knows more than roughly where they are.
class WADE_OS_CachesTask : WADE_OS_Task
{
	protected ref array<vector> m_aCenters = {};

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CachesTask()
	{
		SetName("caches", "Weapons Caches", WADE_OS_EKind.STRIKE);
		SetSearch(200, 80);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.CAMP))
			return false;

		array<WADE_OS_Site> sites = {};
		GetSites().PickMany(WADE_OS_ESite.CAMP, m_vFocus, 2300, 450, 3, sites);
		if (sites.Count() < 3)
			return false;

		foreach (WADE_OS_Site site : sites)
		{
			m_aCenters.Insert(site.m_vPlace);
		}

		m_vFocus = m_aCenters[0];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		foreach (int index, vector center : m_aCenters)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(center, 35), 12, 2.5);
			float heading = Math.RandomFloat(0, 360);
			AddTarget("cache", WADE_OS_Prefabs.RU_TRUCK_AMMO, place, heading, WADE_OS_Prefabs.BLAST_AMMO);
			AddProp(WADE_OS_Prefabs.CRATES_RU, WADE_OS_Tools.Offset(place, heading + 90, 4), heading);
			AddProp(WADE_OS_Prefabs.NET_AMMO, WADE_OS_Tools.Offset(place, heading - 90, 6), heading);
			Note("label" + index, center, "Possible cache");

			// One is well guarded, one has a small team, one is only hidden.
			if (index == 0)
				AddEnemyTeams("guards", Scale(8), place, 30, heading);
			else if (index == 1)
				AddPatrol("watchmen", 3, place, 35);
		}

		Call("Saber flight, Main. We picked up a driver who was in a talking mood. He says there are three weapons caches around " + GetSites().Around(m_vFocus) + ", each one a loaded truck under the trees. The grids are " + WADE_OS_Tools.Grid(m_aCenters[0]) + ", " + WADE_OS_Tools.Grid(m_aCenters[1]) + " and " + WADE_OS_Tools.Grid(m_aCenters[2]) + ", give or take a hundred meters. Find them and blow them up, over.");
		Brief("A captured driver has told us about three weapons caches. Each is a truck loaded with ammunition, hidden in the woods near " + Link("label0", "one") + ", " + Link("label1", "two") + " and " + Link("label2", "three") + ".",
			"Find and destroy all three.",
			"The grids are only as good as the driver's memory. Look for straight lines and tire tracks under the trees. Loaded ammunition trucks go up hard, so keep your distance.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		foreach (int index, vector center : m_aCenters)
		{
			if (vector.DistanceXZ(center, target.m_vPlace) > 100)
				continue;

			Forget("label" + index);
		}

		m_vFocus = GetNextTarget();
		SetSearch(200, 80);
		ReportTargets(WADE_OS_RadioComponent.BASE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (CountTargetsLeft() == 0)
			Win(WADE_OS_RadioComponent.BASE, Any({"All three caches gone. That driver just earned himself a warm meal. Nicely done, Saber.", "Three for three, Saber. That's a lot of rockets nobody will ever shoot at us."}));
	}
}
