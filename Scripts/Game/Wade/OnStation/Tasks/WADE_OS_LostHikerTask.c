//! A villager went into the mountains and did not come back.
class WADE_OS_LostHikerTask : WADE_OS_Task
{
	protected vector m_vGuess;
	protected vector m_vHome;
	protected ref WADE_OS_Passenger m_Hiker;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_LostHikerTask()
	{
		SetName("losthiker", "Lost in the Mountains", WADE_OS_EKind.RECON);
		SetSearch(700, 150);
		m_fLimit = 2100;
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.FIELD, 1800, 5000))
			return false;

		WADE_OS_Site home = GetSites().Pick(WADE_OS_ESite.VILLAGE, m_vFocus, 1000, 4000);
		if (!home)
			return false;

		m_vHome = home.m_vPlace;
		m_vGuess = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(300, 800));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 30), 12);
		m_Hiker = AddPassenger("old man", WADE_OS_Prefabs.CIV_ANY, place, 0);
		Note("last", m_vGuess, "Last seen around here");
		Call("Saber flight, Main. The mayor of the village " + GetSites().Near(m_vHome) + " is standing in my office. An old man went up into the hills yesterday to look for his goats and never came home. He was last seen around " + Describe(m_vGuess) + ". I promised him you'd have a look, over.");
		Brief("An old man from a village has been missing in the hills since yesterday. He was last seen around " + At("last") + ".",
			"Search the area, find him, land next to him and take him home.",
			"He knows that helicopters mean help and will wave. At his age he does not walk fast, so land close to him and wait until he has climbed on.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsHurt())
			return;

		vector man = m_Hiker.m_Squad.Where();
		if (!IsCrewNear(man, 250) && !IsSeen("man", man, 420, 5))
			return;

		Main("There, somebody is waving! That's him, he has a goat with him. Of course he does. Land close to him, Saber.");
		EndSearch();
		Note("man", man, "The old man");
		Forget("last");
		m_vFocus = man;
		m_eWant = WADE_OS_EWant.LAND;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsHurt()
	{
		if (!m_Hiker.IsLost())
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "The old man is dead? How... no, don't tell me on the radio. I'll have to talk to his family. Come home, Saber.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsHurt() || !IsPickedUp(m_Hiker))
			return;

		Forget("man");
		Note("home", m_vHome, "His village");
		Main("He's holding on with both hands and praying. The goat stays behind, she knows the way. Bring him to his village, Saber.");
		m_vFocus = m_vHome;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (IsHurt() || !IsSetDown(m_Hiker, m_vHome, 160))
			return;

		Win(WADE_OS_RadioComponent.BASE, "The whole village is out on the street. The mayor says you never have to pay for goat cheese again. Well done, Saber.");
	}
}
