//! Couriers leave a village in several directions, on roads they share with ordinary people.
class WADE_OS_CouriersTask : WADE_OS_Task
{
	protected ref array<WADE_OS_Ride> m_aCouriers = {};
	protected ref array<WADE_OS_Ride> m_aFarmers = {};
	protected ref array<ref WADE_OS_Road> m_aWays = {};

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CouriersTask()
	{
		SetName("couriers", "Couriers", WADE_OS_EKind.HUNT);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		for (int i = 0; i < 6; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.VILLAGE))
				return false;

			m_aWays.Clear();
			for (int k = 0; k < 4; k++)
			{
				WADE_OS_Road way = GetSites().FindApproach(m_vFocus, 3200, 220);
				if (way)
					m_aWays.Insert(WADE_OS_Road.Create(WADE_OS_Tools.Reversed(way.m_aPoints)));
			}

			if (m_aWays.Count() >= 3)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		foreach (int index, WADE_OS_Road way : m_aWays)
		{
			float heading;
			vector place = WADE_OS_Tools.PointAlong(way.m_aPoints, 10 + index * 24, heading);
			if (index < 2)
				m_aCouriers.Insert(AddRide(m_Enemy, "courier " + (index + 1), WADE_OS_Prefabs.RU_JEEP_OPEN, place, heading, true, false, {m_Enemy.m_sRadioman, m_Enemy.m_sRifleman}));
			else
				m_aFarmers.Insert(AddRide(m_Civilians, "farmer " + index, m_Civilians.m_aCars.GetRandomElement(), place, heading));
		}

		AddCivilians("villagers", 6, m_vFocus, 30).Roam(m_vFocus, 45);
		Note("village", m_vFocus, "Village");
		Call("Saber flight, Main. Two couriers are about to leave the village at " + Describe(m_vFocus) + " with orders for tonight. Open military jeeps, no roof, armed men in green. Everybody else on that road is a farmer. Stop both jeeps and leave the farmers alone, over.");
		Brief("Two couriers are leaving " + Link("village", "a village") + " with written orders. They drive open military jeeps without a roof. Civilians are leaving the village at the same time.",
			"Stop both couriers before they get away. Do not hurt civilians.",
			"Look before you shoot: a closed car, a van or a bright color means civilian. The jeeps may take the same road or different ones.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2200) && m_fClock < GetFlightTime(m_vFocus) * 1.2 + 60)
			return;

		foreach (int index, WADE_OS_Road way : m_aWays)
		{
			if (index < 2)
				m_aCouriers[index].Drive(way.m_aPoints, 50);
			else
				m_aFarmers[index - 2].Drive(way.m_aPoints, 38);
		}

		Main("Engines are running in the village. They're leaving now.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		foreach (WADE_OS_Ride farmer : m_aFarmers)
		{
			if (farmer.IsReady() && farmer.CountCrew() == 0)
			{
				Lose(WADE_OS_RadioComponent.BASE, "Cease fire, cease fire! Saber, that was a civilian car. Break off and come home, you'll have some explaining to do.");
				return;
			}
		}

		int stopped;
		int away;
		foreach (WADE_OS_Ride courier : m_aCouriers)
		{
			if (courier.IsReady() && courier.CountCrew() == 0)
				stopped++;
			else if (courier.IsReady() && courier.HasArrived())
				away++;
			else
				m_vFocus = courier.Where();
		}

		if (stopped == 1 && Once("first"))
			Main("Main copies one courier stopped. The other one is still driving.");

		if (stopped == 2)
			Win(WADE_OS_RadioComponent.BASE, Any({"Both couriers, and not a scratch on anybody else. That is how it's done, Saber.", "Two out of two. Whatever they planned for tonight, half of them won't hear about it."}));
		else if (stopped + away == 2 && stopped == 1)
			Win(WADE_OS_RadioComponent.BASE, "One got away, one didn't. Half an order is worse than none. We'll take it, Saber.");
		else if (away == 2)
			Lose(WADE_OS_RadioComponent.BASE, "Both couriers are gone, Saber. We'll find out tonight what was in those letters. Return to your patrol.");
	}
}
