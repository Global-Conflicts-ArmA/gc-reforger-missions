//! Paper instead of rockets: three villages have to read what the other side does not want them to read.
class WADE_OS_LeafletsTask : WADE_OS_Task
{
	protected static const float NEEDED = 13; // Seconds over each village

	protected ref array<vector> m_aVillages = {};
	protected int m_iVillage;
	protected int m_iAngry;
	protected float m_fDropped;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_LeafletsTask()
	{
		SetName("leaflets", "Paper Rain", WADE_OS_EKind.SPECIAL);
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.HOVER;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Bullhorn";
		m_Enemy = WADE_OS_Side.Separatists();
		array<WADE_OS_Site> picked = {};
		GetSites().PickMany(WADE_OS_ESite.VILLAGE, GetFlight().Where(), 5000, 900, 3, picked);
		foreach (WADE_OS_Site site : picked)
		{
			m_aVillages.Insert(site.m_vPlace);
		}

		if (m_aVillages.Count() < 3)
			return false;

		m_iAngry = Math.RandomIntInclusive(1, 2);
		m_vFocus = m_aVillages[0];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		foreach (int index, vector village : m_aVillages)
		{
			AddCivilians("village " + (index + 1), 4, village, 25).Roam(village, 40);
			Note("village" + index, village, "Village " + (index + 1));
		}

		vector camp = WADE_OS_Tools.Offset(m_aVillages[m_iAngry], Math.RandomFloat(0, 360), 170);
		AddEnemyTeams("fighters", Scale(6), camp, 25, WADE_OS_Tools.HeadingTo(camp, m_aVillages[m_iAngry]));

		Call("Saber, this is Bullhorn, your friendly neighborhood propaganda office. Your crew chief has put a few boxes of leaflets on your back seat this morning. Three villages need them today. The first one is at " + Describe(m_aVillages[0]) + ". Fly over it low and slowly, and throw paper out of the door until the box is empty, over.");
		Brief("Bullhorn wants the people of three villages to know when the ceasefire talks begin. The separatists tell them there are none.",
			"Drop leaflets over " + Link("village0", "village 1") + ", " + Link("village1", "village 2") + " and " + Link("village2", "village 3") + ", in this order.",
			"Stay below 90 meters and slower than 90 kilometers per hour, right over the houses, for about thirteen seconds. If somebody shoots at you, remember that there are families in these houses.");
	}

	//------------------------------------------------------------------------------------------------
	//! The fighters keep quiet until the first papers come down on their village.
	override protected void StartFight()
	{
		if (m_iVillage == m_iAngry && m_fDropped > 2)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (WADE_OS_Squad people : m_aBystanders)
		{
			if (people.IsReady() && people.Share() < 0.7)
			{
				Lose("Bullhorn", "There are dead villagers on the street. No leaflet in the world explains that. We're done here, Saber.");
				return;
			}
		}

		m_vFocus = m_aVillages[m_iVillage];
		if (IsPaperFalling())
		{
			m_fDropped += 1;
			if (Once("falling" + m_iVillage))
				Say(Any({"I can see it from here, it's snowing paper! Keep going.", "Beautiful. Kids are running after it. A little more.", "There it goes. Try to hit the main street, not the pigs."}));
		}

		if (m_bFight && Once("shots"))
			Main("Saber, somebody down there is shooting at you, from the edge of the village. You may fire back if you're sure of your target.");

		if (m_fDropped < NEEDED)
			return;

		m_fDropped = 0;
		Forget("village" + m_iVillage);
		m_iVillage++;
		if (m_iVillage >= m_aVillages.Count())
		{
			Win("Bullhorn", "Last box is empty. By tonight everybody on this side of the island will have read it, or lit a stove with it. Thank you, Saber.");
			return;
		}

		Say("Box is empty. Next one is at " + Describe(m_aVillages[m_iVillage]) + ".");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPaperFalling()
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(m_vFocus) < 150 && aircraft.GetHeight() < 90 && aircraft.GetSpeed() < 90)
				return true;
		}

		return false;
	}
}
