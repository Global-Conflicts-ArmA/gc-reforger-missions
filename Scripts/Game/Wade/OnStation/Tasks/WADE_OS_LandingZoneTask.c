//! Transport helicopters need a place to land tonight. Three fields are on the list, and two of them are bad.
class WADE_OS_LandingZoneTask : WADE_OS_Task
{
	protected ref array<vector> m_aFields = {};
	protected ref array<string> m_aNames = {"Robin", "Sparrow", "Heron"};
	protected int m_iGood;
	protected int m_iMined;
	protected int m_iLow;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_LandingZoneTask()
	{
		SetName("landingzone", "Three Fields", WADE_OS_EKind.RECON);
		m_bSecret = true;
		m_eWant = WADE_OS_EWant.HOVER;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Lift 1";
		if (!PlanPlace(WADE_OS_ESite.FIELD))
			return false;

		array<WADE_OS_Site> sites = {};
		GetSites().PickMany(WADE_OS_ESite.FIELD, m_vFocus, 3600, 500, 3, sites);
		if (sites.Count() < 3)
			return false;

		foreach (WADE_OS_Site site : sites)
		{
			m_aFields.Insert(site.m_vPlace);
		}

		m_iGood = Math.RandomInt(0, 3);
		m_iMined = (m_iGood + Math.RandomIntInclusive(1, 2)) % 3;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		foreach (int index, vector field : m_aFields)
		{
			Note("field" + index, field, "Field " + m_aNames[index]);
			float heading = Math.RandomFloat(0, 360);
			if (index == m_iGood)
				continue;

			if (index == m_iMined)
			{
				for (int i = 0; i < 6; i++)
				{
					AddProp(WADE_OS_Prefabs.HEDGEHOG, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(field, 22), 5, 1), heading + i * 37);
				}

				continue;
			}

			vector edge;
			if (!WADE_OS_Tools.FindOverlook(field, 60, 130, heading, 180, edge))
				edge = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(field, heading, 80), 15);

			WADE_OS_Squad team = AddEnemies("edge team", m_Enemy.Squad(Scale(6)), edge, WADE_OS_Tools.HeadingTo(edge, field), WADE_OS_ELayout.LINE, 5);
			team.Guard(edge, 10);
		}

		m_vFocus = m_aFields[0];
		Call("Saber, Lift 1. We're bringing forty people in tonight and we have three fields to choose from. " + m_aNames[0] + " is at " + Grid(m_aFields[0]) + ", " + m_aNames[1] + " at " + Grid(m_aFields[1]) + ", " + m_aNames[2] + " at " + Grid(m_aFields[2]) + ". From the photos they all look the same. Can you go low over each of them and tell us which one won't kill us, over?");
		Brief("Lift 1 will land troops tonight and needs a safe field. The choices are " + Link("field0", m_aNames[0]) + ", " + Link("field1", m_aNames[1]) + " and " + Link("field2", m_aNames[2]) + ".",
			"Check every field by hovering low over it for a few seconds, below 25 meters. Then land on the one that is safe.",
			"Look for obstacles in the grass and for people at the edge of the woods. An ambush team will wait for the big helicopters, unless you make it nervous.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (int index, vector field : m_aFields)
		{
			if (m_Said.Contains("done" + index))
				continue;

			m_vFocus = field;
			if (!Lasts("low" + index, GetFlight().GetHovering(field, 60, 25) != null, 5))
				continue;

			Once("done" + index);
			m_iLow++;
			if (index == m_iGood)
			{
				Say("Copy, " + m_aNames[index] + " is flat and empty. That sounds like a winner.");
			}
			else if (index == m_iMined)
			{
				Forget("field" + index);
				Note("bad" + index, field, m_aNames[index] + ", blocked");
				Say("Steel obstacles all over " + m_aNames[index] + "? Then somebody expects us there. Cross it off.");
			}
			else
			{
				Note("bad" + index, field, m_aNames[index] + ", ambush");
				Forget("field" + index);
				m_bSecret = false;
				StartFight();
				Say("People in the trees at " + m_aNames[index] + "? Get out of there, Saber! Cross it off. And if you feel like it, pay them back.");
			}

			return;
		}

		if (m_iLow < 3)
			return;

		m_vFocus = m_aFields[m_iGood];
		m_eWant = WADE_OS_EWant.LAND;
		Say("So it's " + m_aNames[m_iGood] + ". Do me a favor and put your own skids on it, " + Describe(m_vFocus) + ". If the ground carries you, it carries us.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (Lasts("ground", GetFlight().GetLanded(m_vFocus, 60) != null, 8))
			Win("Lift 1", "That settles it. " + m_aNames[m_iGood] + " it is. If you hear us tonight, we'll be the loud ones. Thanks, Saber.");
	}
}
