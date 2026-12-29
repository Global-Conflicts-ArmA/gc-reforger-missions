//! A supply column is somewhere on the roads. Find it and stop it before it gets where it is going.
class WADE_OS_SupplyConvoyTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected int m_iStopped;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_SupplyConvoyTask()
	{
		SetName("convoy", "Supply Convoy", WADE_OS_EKind.HUNT);
		SetSearch(400, 120);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Road = PlanRoad(5200, 1500);
		if (!m_Road)
			m_Road = PlanRoad(4000, 1200);

		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> vehicles = {WADE_OS_Prefabs.RU_TRUCK_FUEL, WADE_OS_Prefabs.RU_TRUCK_AMMO};
		vehicles.InsertAt(m_Enemy.m_aTrucks.GetRandomElement(), 1);
		vehicles.InsertAt(m_Enemy.m_aGunCars.GetRandomElement(), 0);
		if (GetFlight().CountCrewed() > 1)
			vehicles.Insert(m_Enemy.m_aTrucks.GetRandomElement());

		m_Column = AddColumn(m_Enemy, "convoy", vehicles, m_Road, 110, Scale(5));
		vector start = m_Road.GetStart();
		vector end = m_Road.GetEnd();
		Note("start", start, "Convoy, last seen here");
		Note("end", end, "Where it wants to go");
		Call("Saber flight, Main. A supply convoy left " + Describe(start) + " a few minutes ago, " + vehicles.Count() + " vehicles, fuel and ammunition. It's going to " + Describe(end) + ". Find it on the road and don't let it arrive, over.");
		Brief("An enemy supply convoy of " + vehicles.Count() + " vehicles is on the road from " + At("start") + " to " + At("end") + ".",
			"Find the convoy and stop every vehicle before it arrives.",
			"A truck with a machine gun leads. Fuel and ammunition trucks burn well. Stopping the first vehicle holds up the rest.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Column.IsReady())
			return;

		m_Column.Drive(m_Road.m_aPoints, 36);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Column.Where();
		if (IsSeen("seen", m_vFocus, 2200, 2) && Once("sighted"))
			Main("Main copies convoy in sight. All of those vehicles are hostile. Cleared to engage.");

		if (Every("track", 100))
		{
			Note("start", m_vFocus, "Convoy, last report");
			Main("Saber, a road watcher just counted trucks near " + Describe(m_vFocus) + ". Still moving.");
		}

		int stopped = m_Column.CountStopped();
		int all = m_Column.m_aRides.Count();
		if (stopped > m_iStopped && stopped < all)
			Main(Any({"Copy, " + stopped + " stopped. " + (all - stopped) + " still going.", "Good hit. That leaves " + (all - stopped) + "."}));

		m_iStopped = stopped;
		if (stopped == all)
		{
			Win(WADE_OS_RadioComponent.BASE, Any({"Main copies the whole convoy stopped. Somebody out there goes hungry tonight. Good hunting, Saber.", "All vehicles burning or empty. That's a week of supplies, gone. Well done, Saber."}));
			return;
		}

		if (m_Column.CountArrived() > 0)
			Lose(WADE_OS_RadioComponent.BASE, "Saber, the convoy has reached its destination and they're unloading. " + stopped + " of " + all + " stopped is not enough. Return to your patrol.");
	}
}
