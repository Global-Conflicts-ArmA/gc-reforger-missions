//! Last night's strike should have destroyed three vehicles. One of them is a surprise.
class WADE_OS_DamageCheckTask : WADE_OS_Task
{
	protected ref array<vector> m_aPlaces = {};
	protected ref WADE_OS_Ride m_Survivor;
	protected int m_iSeen;
	protected int m_iAlive;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DamageCheckTask()
	{
		SetName("damagecheck", "Damage Check", WADE_OS_EKind.RECON);
		m_bSecret = true;
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.DEPOT))
			return false;

		for (int i = 0; i < 3; i++)
		{
			m_aPlaces.Insert(WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + i * 120, Math.RandomFloat(70, 130)), 25, 3));
		}

		m_iAlive = Math.RandomInt(0, 3);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> wrecks = {WADE_OS_Prefabs.WRECK_BMP, WADE_OS_Prefabs.WRECK_BRDM, WADE_OS_Prefabs.WRECK_BTR};
		foreach (int index, vector place : m_aPlaces)
		{
			float heading = Math.RandomFloat(0, 360);
			Smoke(WADE_OS_Prefabs.FIRE_SMALL, WADE_OS_Tools.Offset(place, heading, 6), 1500);
			Note("place" + index, place, "Vehicle " + (index + 1));
			if (index == m_iAlive)
			{
				m_Survivor = AddRide(m_Enemy, "survivor", m_Enemy.m_aArmor.GetRandomElement(), place, heading, true, true);
				AddPatrol("repair crew", 4, place, 14);
			}
			else
			{
				AddProp(wrecks[index], place, heading);
			}
		}

		Call("Saber flight, Main. The Air Force hit three armored vehicles near " + Describe(m_vFocus) + " last night and says all of them are destroyed. The Air Force always says that. Go and count the wrecks for us, over.");
		Brief("Three armored vehicles were bombed last night around " + Link("place0", "this place") + ". The strike was reported as a complete success.",
			"Look at all three vehicles from less than 800 meters and confirm that they are destroyed.",
			"Smoke can hide a lot. If one of them still works, finish the job.");
	}

	//------------------------------------------------------------------------------------------------
	//! A crew that plays dead holds its fire until somebody has seen through it.
	override protected void StartFight()
	{
		if (m_iStage == ACTION)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (int index, vector place : m_aPlaces)
		{
			if (m_Said.Contains("done" + index))
				continue;

			m_vFocus = place;
			if (!IsSeen("place" + index, place, 800, 5))
				return;

			Once("done" + index);
			m_iSeen++;
			Forget("place" + index);
			if (index != m_iAlive)
			{
				Main("Copy vehicle " + (index + 1) + " is burned out. That's one for the Air Force.");
				return;
			}

			Main("Wait. Look at vehicle " + (index + 1) + " again. There are people working on it, and the engine is warm. That one is very much alive, " + Grid(place) + ". Finish it, Saber!");
			Note("alive", place, "Still working");
			m_eWant = WADE_OS_EWant.KILL;
			m_bSecret = false;
			Next(ACTION);
			return;
		}

		Win(WADE_OS_RadioComponent.BASE, "All three are confirmed now, thanks to you. I'll pass that on to the Air Force with a smile. Good work, Saber.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Survivor.Where();
		if (!m_bFight)
			StartFight();

		if (!m_Survivor.IsReady() || !m_Survivor.IsStopped())
			return;

		Forget("alive");
		m_bSecret = true;
		Main("Now it's destroyed. Check whatever is left on the list.");
		m_eWant = WADE_OS_EWant.LOOK;
		Next(APPROACH);
	}
}
