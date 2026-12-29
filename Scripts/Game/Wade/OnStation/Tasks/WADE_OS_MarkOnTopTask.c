//! Our mortars need to know where to shoot. A crew shows them by flying straight over the target.
class WADE_OS_MarkOnTopTask : WADE_OS_Task
{
	protected ref array<vector> m_aNests = {};
	protected int m_iNest;
	protected int m_iShells;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_MarkOnTopTask()
	{
		SetName("markontop", "Mark on Top", WADE_OS_EKind.FIRES);
		SetSearch(250, 80);
		m_eWant = WADE_OS_EWant.PASS;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		if (!PlanPlace(WADE_OS_ESite.CROSSING))
			return false;

		m_vFriends = m_vFocus;
		float first = Math.RandomFloat(0, 360);
		for (int i = 0; i < 12 && m_aNests.Count() < 3; i++)
		{
			vector place = WADE_OS_Tools.Offset(m_vFriends, first + i * 100 + Math.RandomFloat(-20, 20), Math.RandomFloat(550, 900));
			if (!WADE_OS_Tools.IsWater(place) && WADE_OS_Tools.SlopeAt(place, 8) < 0.4)
				m_aNests.Insert(WADE_OS_Tools.FindSpot(place, 15, 1.5));
		}

		return m_aNests.Count() == 3;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		for (int i = 0; i < 2; i++)
		{
			vector pit = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFriends, i * 180 + 45, 14), 6, 1.5);
			AddRide(m_US, "mortar", WADE_OS_Prefabs.MORTAR_81, pit, WADE_OS_Tools.HeadingTo(pit, m_aNests[0]), false);
		}

		AddFriends(m_sCaller, m_US.Guards(6), m_vFriends, 0, WADE_OS_ELayout.RING, 9).Guard(m_vFriends, 14);
		foreach (int index, vector nest : m_aNests)
		{
			float toFriends = WADE_OS_Tools.HeadingTo(nest, m_vFriends);
			AddProp(WADE_OS_Prefabs.CAMP_RU_SANDBAGS, nest, toFriends);
			AddEnemies("nest " + (index + 1), m_Enemy.Squad(Scale(5)), WADE_OS_Tools.Offset(nest, toFriends + 180, 4), toFriends, WADE_OS_ELayout.LINE, 4).Guard(nest, 8);
			Note("label" + index, WADE_OS_Tools.Scatter(nest, 70), "Dug-in enemies");
		}

		Note("friends", m_vFriends, m_sCaller + "'s mortars");
		Call("Saber, " + m_sCaller + ". I have two mortars, a big pile of rounds, and nothing to look through. Three groups have dug in around us. We're at " + Describe(m_vFriends) + ". They should be near " + At("label0") + ", " + At("label1") + " and " + At("label2") + ". Fly right over the top of each one, and we'll take it from there. Old trick, works every time, over.");
		Brief(m_sCaller + " has two mortars at " + Link("friends", "this position") + ". Three enemy groups have dug in within a kilometer, and nobody on the ground can see exactly where.",
			"Find each group and fly straight over it, lower than 90 meters. The mortars fire where they see you pass overhead.",
			"After you have marked a position, get at least 200 meters away from it. The rounds need about fifteen seconds. Your own weapons work as well, but the mortar crew would be disappointed.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		bool open;
		foreach (int index, vector nest : m_aNests)
		{
			if (m_Said.Contains("done" + index))
				continue;

			if (m_aEnemies[index].IsReady() && m_aEnemies[index].IsBroken(0.25))
			{
				Once("done" + index);
				Forget("label" + index);
				continue;
			}

			open = true;
			m_vFocus = nest;
			if (!IsOverhead(nest))
				continue;

			m_iNest = index;
			m_iShells = 0;
			Say(Any({"Mark, mark, mark! We saw you. Rounds are on the way, get out of there!", "Right over the top, got it! Fifteen seconds, Saber. Move!"}));
			Note("label" + index, nest, "Marked");
			Next(ACTION);
			return;
		}

		if (!open)
			Win(m_sCaller, "All three are quiet. My mortar crew wants to paint a helicopter on the tube. Thank you, Saber.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOverhead(vector place)
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(place) < 45 && aircraft.GetHeight() < 90)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (StageTime() < 15)
			return;

		m_iShells++;
		if (m_iShells <= 14)
		{
			// The first rounds bracket the place, the others land on it.
			Shell(m_aNests[m_iNest], Math.Max(26 - m_iShells * 2, 7));
			return;
		}

		if (m_aEnemies[m_iNest].IsBroken(0.4))
		{
			m_aEnemies[m_iNest].Attack(m_vFriends, 20);
			Once("done" + m_iNest);
			Forget("label" + m_iNest);
			Say(Any({"That should do. Next one, Saber.", "Good effect, whoever is left is running. Where's the next one?"}));
		}
		else
		{
			Say("Some of them are still in there. Give us another mark, Saber.");
		}

		Next(APPROACH);
	}
}
