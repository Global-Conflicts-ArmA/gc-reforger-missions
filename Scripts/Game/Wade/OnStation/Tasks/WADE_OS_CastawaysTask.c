//! A boat has sunk. Its people sit somewhere on the shore and wait for somebody to look down.
class WADE_OS_CastawaysTask : WADE_OS_Task
{
	protected ref array<vector> m_aGroups = {};
	protected int m_iFound;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CastawaysTask()
	{
		SetName("castaways", "Castaways", WADE_OS_EKind.SPECIAL);
		SetSearch(400, 120);
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.HOVER;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Harbor";
		if (!PlanPlace(WADE_OS_ESite.COAST))
			return false;

		array<WADE_OS_Site> picked = {};
		GetSites().PickMany(WADE_OS_ESite.COAST, m_vFocus, 2000, 350, 3, picked);
		foreach (WADE_OS_Site site : picked)
		{
			m_aGroups.Insert(WADE_OS_Tools.FindSpot(site.m_vPlace, 15));
		}

		return m_aGroups.Count() == 3;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector middle = (m_aGroups[0] + m_aGroups[1] + m_aGroups[2]) * 0.3333;
		float radius;
		foreach (int index, vector place : m_aGroups)
		{
			AddCivilians("castaways " + (index + 1), Math.RandomIntInclusive(2, 3), place, 4);
			AddProp(WADE_OS_Prefabs.FIRE_SMALL, WADE_OS_Tools.Offset(place, 90, 5), 0);
			radius = Math.Max(radius, vector.DistanceXZ(middle, place));
		}

		m_vFocus = m_aGroups[0];
		Note("shore", middle, "Search along the shore");
		Call("Saber, this is the harbor. A fishing boat went down in the night. We've pulled the boat out, but nobody was in it. The current pushes everything toward the shore around " + Describe(middle) + ". Our rescue boat is on the way, but it needs somebody to show it the right rocks, over.");
		Brief("The crew of a sunken fishing boat made it to the shore somewhere in " + Link("shore", "this area") + ". They are probably not all in the same place.",
			"Search the shore. Hover low over everybody you find until the rescue boat has your position.",
			"There should be three groups. Stay below 25 meters, right above them, for about eight seconds. Look for smoke and for people who wave.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (WADE_OS_Squad people : m_aBystanders)
		{
			if (people.IsReady() && people.Share() < 1)
			{
				Lose("Harbor", "Did you just shoot at them? They were waving at you! Harbor to everybody, clear this channel. We're done here.");
				return;
			}
		}

		foreach (int index, vector place : m_aGroups)
		{
			if (m_Said.Contains("found" + index))
				continue;

			m_vFocus = place;
			CheckGroup(index, place);
		}

		if (m_iFound >= m_aGroups.Count())
			Win("Harbor", "That's everybody! All of them alive, cold and very hungry. Tonight there's free fish for every helicopter pilot in town. Thank you, Saber.");
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckGroup(int index, vector place)
	{
		if (IsCrewNear(place, 520) && Once("flare" + index))
		{
			WADE_OS_Tools.SpawnAt(WADE_OS_Prefabs.FLARE_RED, place + "0 70 0", 0);
			Main(Any({"Red flare over the shore, Saber! Did you see that?", "Somebody down there has just fired a flare. Have a look."}));
		}

		if (!Lasts("hover" + index, GetFlight().GetHovering(place, 45, 25) != null, 8))
			return;

		Once("found" + index);
		m_iFound++;
		SetSearch(400, 120);
		Note("group" + index, place, "Found");
		if (m_iFound < m_aGroups.Count())
			Say(Any({"We have your position. The boat is turning. Keep looking, there must be more of them.", "Got it. They'll be on board in ten minutes. Who else is out there?"}));
	}
}
