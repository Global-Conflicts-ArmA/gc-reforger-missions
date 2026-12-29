//! Photos show vehicles under nets in several places. Some are real, the others are old wrecks set out as bait.
class WADE_OS_HiddenArmorTask : WADE_OS_Task
{
	protected ref array<WADE_OS_Ride> m_aArmor = {};
	protected ref array<vector> m_aSpots = {};
	protected int m_iStopped;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_HiddenArmorTask()
	{
		SetName("hiddenarmor", "Real or Fake", WADE_OS_EKind.HUNT);
		SetSearch(700, 250);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.CAMP))
			return false;

		array<WADE_OS_Site> sites = {};
		GetSites().PickMany(WADE_OS_ESite.CAMP, m_vFocus, 2600, 300, 3, sites);
		GetSites().PickMany(WADE_OS_ESite.FIELD, m_vFocus, 2600, 300, 5, sites);
		foreach (WADE_OS_Site site : sites)
		{
			m_aSpots.Insert(WADE_OS_Tools.FindSpot(site.m_vPlace, 15, 3));
		}

		return m_aSpots.Count() >= 4;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> wrecks = {WADE_OS_Prefabs.WRECK_BMP, WADE_OS_Prefabs.WRECK_BRDM, WADE_OS_Prefabs.WRECK_BTR};
		int real = 2;
		// The order is random, and so is which of them are real.
		for (int i = m_aSpots.Count() - 1; i > 0; i--)
		{
			m_aSpots.SwapItems(i, Math.RandomInt(0, i + 1));
		}

		foreach (int index, vector spot : m_aSpots)
		{
			float heading = Math.RandomFloat(0, 360);
			if (index < real)
			{
				m_aArmor.Insert(AddRide(m_Enemy, "armor " + (index + 1), m_Enemy.m_aArmor.GetRandomElement(), spot, heading, true, true));
				AddPatrol("crew guard " + index, 3, spot, 30);
			}
			else
			{
				AddProp(wrecks.GetRandomElement(), spot, heading);
			}

			AddProp(WADE_OS_Prefabs.NET_LARGE, spot, heading);
		}

		// Marks in another random order, so their numbers say nothing.
		array<vector> places = {};
		places.Copy(m_aSpots);
		int number;
		while (!places.IsEmpty())
		{
			int pick = places.GetRandomIndex();
			number++;
			Note("spot" + number, places[pick], "Something under a net, " + number);
			places.Remove(pick);
		}

		m_vFocus = m_aSpots[0];
		Call("Saber flight, Main. The latest photos show " + m_aSpots.Count() + " vehicles under camouflage nets around " + GetSites().Around(m_vFocus) + ". The analysts swear that only " + real + " of them are real. The rest are old wrecks they drag around to fool us. Go look, and destroy the real ones. All grids are on your tasking page, over.");
		Brief("Aerial photos show " + m_aSpots.Count() + " armored vehicles under nets. Two are real. The others are wrecks, set out as bait.",
			"Check the places listed below. Destroy the two real vehicles.",
			"Real vehicles have crews and guards around them, and an engine that was running shows up warm in the mast sight. Do not waste a Hellfire on scrap metal.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		int stopped;
		foreach (WADE_OS_Ride armor : m_aArmor)
		{
			if (!armor.IsReady())
				return;

			if (armor.IsStopped())
				stopped++;
			else
				m_vFocus = armor.Where();
		}

		if (stopped > m_iStopped && stopped < m_aArmor.Count())
		{
			SetSearch(700, 250);
			Main("Main copies. That one was real, no doubt about it. One more out there.");
		}

		m_iStopped = stopped;
		if (stopped == m_aArmor.Count())
			Win(WADE_OS_RadioComponent.BASE, Any({"Both of them. The analysts are already asking for a raise. Good eyes, Saber.", "That's the pair. They can keep the scrap metal. Well done, Saber."}));
	}
}
