//! Five places somebody may be using. The crews look at each of them and shoot at none.
class WADE_OS_ZoneReconTask : WADE_OS_Task
{
	protected ref array<vector> m_aPlaces = {};
	protected ref array<int> m_aScenes = {};
	protected int m_iSeen;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ZoneReconTask()
	{
		SetName("zonerecon", "Five Places", WADE_OS_EKind.RECON);
		m_bSecret = true;
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.CAMP))
			return false;

		array<WADE_OS_Site> sites = {};
		GetSites().PickMany(WADE_OS_ESite.CAMP, m_vFocus, 3200, 600, 2, sites);
		GetSites().PickMany(WADE_OS_ESite.COMPOUND, m_vFocus, 3200, 600, 3, sites);
		GetSites().PickMany(WADE_OS_ESite.DEPOT, m_vFocus, 3200, 600, 5, sites);
		foreach (int index, WADE_OS_Site site : sites)
		{
			m_aPlaces.Insert(site.m_vPlace);
			m_aScenes.Insert(index);
		}

		return m_aPlaces.Count() == 5;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		for (int i = m_aScenes.Count() - 1; i > 0; i--)
		{
			m_aScenes.SwapItems(i, Math.RandomInt(0, i + 1));
		}

		foreach (int index, vector place : m_aPlaces)
		{
			SetScene(m_aScenes[index], place);
			Note("place" + index, place, "Place " + (index + 1));
		}

		m_vFocus = m_aPlaces[0];
		Call("Saber flight, Main. We have five places on the list where the enemy could be moving in. I need eyes on each of them today. Look, don't touch: if they know we've seen them, they'll be gone tomorrow. The first one is at " + Describe(m_aPlaces[0]) + ". The other grids are on your tasking page, over.");
		Brief("The planners want to know where the enemy is settling in. Five places are on the list, from " + Link("place0", "place 1") + " to " + Link("place4", "place 5") + ".",
			"Take a good look at all five places, in any order. A few seconds within 900 meters are enough for the camera.",
			"<b>Do not open fire</b> unless somebody shoots at you. Staying farther away than 400 meters keeps most people calm.");
	}

	//------------------------------------------------------------------------------------------------
	protected void SetScene(int scene, vector place)
	{
		float heading = Math.RandomFloat(0, 360);
		if (scene == 0)
		{
			AddProp(WADE_OS_Prefabs.TENT_BARRACKS_RU, place, heading);
			vector parking = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(place, heading + 90, 13), 5, 2.5);
			AddRide(m_Enemy, "parked truck", m_Enemy.m_aTrucks[0], parking, heading, false);
			AddPatrol("camp", 6, place, 30);
		}
		else if (scene == 1)
		{
			vector hide = WADE_OS_Tools.FindSpot(place, 8, 3);
			AddRide(m_Enemy, "parked armor", m_Enemy.m_aArmor.GetRandomElement(), hide, heading, false);
			AddProp(WADE_OS_Prefabs.NET_LARGE, place, heading);
			AddPatrol("crew", 4, place, 20);
		}
		else if (scene == 2)
		{
			AddRide(m_Civilians, "work truck", WADE_OS_Prefabs.CIV_TRUCK, WADE_OS_Tools.FindSpot(place, 8, 2.5), heading, false);
			AddCivilians("workers", 4, place, 10).Roam(place, 15);
		}
		else if (scene == 3)
		{
			AddProp(WADE_OS_Prefabs.WRECK_TRUCK, place, heading);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected string DescribeScene(int scene)
	{
		if (scene == 0)
			return "Tents, a truck, men in uniform. That one is on tonight's target list";

		if (scene == 1)
			return "Armor under a net. Now that is worth knowing";

		if (scene == 2)
			return "Workers and an orange truck. Harmless, cross it off";

		if (scene == 3)
			return "Only an old wreck. Cross it off";

		return "Nobody home. Cross it off";
	}

	//------------------------------------------------------------------------------------------------
	//! Where the nearest place is that nobody has looked at yet.
	protected string TellNext()
	{
		string text;
		float best = float.MAX;
		foreach (int index, vector place : m_aPlaces)
		{
			float distance = GetFlight().DistanceTo(place);
			if (m_Said.Contains("done" + index) || distance > best)
				continue;

			best = distance;
			text = " Nearest one from you is place " + (index + 1) + ", " + Describe(place) + ".";
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers who are looked at from far away hold their fire.
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		vector nearest;
		float best = float.MAX;
		foreach (int index, vector place : m_aPlaces)
		{
			if (m_Said.Contains("done" + index))
				continue;

			if (IsSeen("place" + index, place, 900, 5))
			{
				Once("done" + index);
				m_iSeen++;
				Forget("place" + index);
				string next = TellNext();
				Main("Copy place " + (index + 1) + ". " + DescribeScene(m_aScenes[index]) + ". " + (m_aPlaces.Count() - m_iSeen) + " to go." + next);
				continue;
			}

			float distance = GetFlight().DistanceTo(place);
			if (distance > best)
				continue;

			best = distance;
			nearest = place;
		}

		if (m_iSeen < m_aPlaces.Count())
			m_vFocus = nearest;

		if (ShareAlive(m_aEnemies) < 0.85 && Once("touched"))
			Main("Saber, was that you? I said look, don't touch! They'll scatter now. Finish the list at least.");

		if (m_iSeen < m_aPlaces.Count())
			return;

		if (m_Said.Contains("touched"))
			Lose(WADE_OS_RadioComponent.BASE, "That's the list, but the shooting has ruined it. Half of them are packing already. We'll have to start over next week.");
		else
			Win(WADE_OS_RadioComponent.BASE, "That's all five, and nobody down there knows a thing. The planners have what they need. Nice quiet work, Saber.");
	}
}
