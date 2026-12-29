//! A line of porters carries ammunition over the hills on a footpath, under the trees.
class WADE_OS_FootColumnTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Trail;
	protected int m_iNext;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_FootColumnTask()
	{
		SetName("porters", "Porters in the Hills", WADE_OS_EKind.HUNT);
		SetSearch(500, 120);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		for (int i = 0; i < 6; i++)
		{
			m_Trail = GetSites().PickTrail(GetFlight().Where(), 600, 4500);
			if (!m_Trail)
				return false;

			m_vFocus = m_Trail.GetStart();
			if (vector.DistanceXZ(m_vFocus, GetFlight().Where()) > 1200)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Trail.m_aPoints, 30, heading);
		WADE_OS_Squad porters = AddEnemies("porters", m_Enemy.Squad(Scale(12)), place, heading, WADE_OS_ELayout.FILE, 5);
		porters.SetPace(EMovementType.WALK);
		porters.SetReach(25);
		vector middle = m_Trail.At(0.5, heading);
		Note("trail", middle, "Footpath");
		Call("Saber flight, Main. A dozen men with heavy packs are walking a footpath through the hills near " + Describe(middle) + ". That's ammunition for tonight. They stay under the trees and they don't use radios. Find them before they reach the far end, over.");
		Brief("About a dozen porters carry ammunition along " + Link("trail", "a footpath") + " in the hills. They walk in a line under the trees.",
			"Search the hills within 700 meters of that point, find the porters and stop them.",
			"Follow the path with the mast sight from the side. Trees hide people best from straight above. They scatter as soon as you shoot.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2300) && m_fClock < 150)
			return;

		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		WADE_OS_Squad porters = m_aEnemies[0];
		m_vFocus = porters.Where();
		if (porters.IsReady() && AreEnemiesBeaten(0.25))
		{
			Win(WADE_OS_RadioComponent.BASE, Any({"Main copies. That ammunition stays on the mountain. Good eyes, Saber.", "That's the end of that line. Hard to find, and you found them. Well done, Saber."}));
			return;
		}

		if (!porters.IsFighting())
		{
			float done = WADE_OS_Tools.DistanceAlong(m_Trail.m_aPoints, m_vFocus);
			if (Every("walk", 25) || Once("walk"))
			{
				float heading;
				porters.MoveTo(WADE_OS_Tools.PointAlong(m_Trail.m_aPoints, done + 90, heading), 10);
			}
		}

		if (IsSeen("seen", m_vFocus, 700, 3) && Once("sighted"))
		{
			EndSearch();
			Main("Main copies people on the path. Packs and rifles, that's them, " + Describe(m_vFocus) + ". Cleared to engage.");
		}

		if (vector.DistanceXZ(m_vFocus, m_Trail.GetEnd()) < 35)
			Lose(WADE_OS_RadioComponent.BASE, "They've reached the caves at the end of the path, Saber. We've lost them. Return to your patrol.");
	}
}
