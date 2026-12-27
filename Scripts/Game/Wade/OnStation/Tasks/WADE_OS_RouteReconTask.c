//! A convoy waits for a crew to look at its road first. Something along the way does not belong there.
class WADE_OS_RouteReconTask : WADE_OS_Task
{
	protected static const int STOPS = 5;
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected ref array<vector> m_aStops = {};
	protected int m_iTrouble; // Number of the stretch where somebody waits
	protected int m_iSeen;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_RouteReconTask()
	{
		SetName("routerecon", "Route Check", WADE_OS_EKind.RECON);
		m_bSecret = true;
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Packmule";
		m_Road = PlanRoad(3200, 700);
		if (!m_Road)
			return false;

		m_iTrouble = Math.RandomIntInclusive(2, STOPS);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = AddColumn(m_US, "Packmule", {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_TRUCK_FUEL}, m_Road, 60, 3);
		for (int i = 1; i <= STOPS; i++)
		{
			float heading;
			vector stop = m_Road.At(i * 0.17 + 0.08, heading);
			m_aStops.Insert(stop);
			Note("stop" + i, stop, "Check " + i);
			if (i == m_iTrouble)
				SetTrouble(stop, heading);
			else if (WADE_OS_Tools.Chance(0.4))
				SetHarmless(stop, heading);
		}

		m_vFocus = m_aStops[0];
		Note("friends", m_Column.Where(), "Packmule");
		Call("Saber, Packmule. We have three vehicles waiting at " + Describe(m_Column.Where()) + " and a bad feeling about the road ahead. Could you fly it for us first and look at five places along it? If something waits for us out there, I'd like you to find it before we do. The first one is at " + Describe(m_aStops[0]) + ", over.");
		Brief("Packmule waits at " + Link("friends", "the start") + " of its route. It does not want to drive before somebody has looked at the road.",
			"Fly along the road and take a good look at all five places, beginning with " + Link("stop1", "check 1") + ". If there is an ambush, break it up.",
			"You have seen a place once you had it in view from less than 700 meters for a few seconds. Not everything beside a road is a threat.");
	}

	//------------------------------------------------------------------------------------------------
	protected void SetTrouble(vector stop, float heading)
	{
		vector hide;
		if (!WADE_OS_Tools.FindOverlook(stop, 60, 130, heading + 90, 60, hide))
			hide = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(stop, heading + 90, 70), 20);

		float toRoad = WADE_OS_Tools.HeadingTo(hide, stop);
		AddEnemies("ambush", m_Enemy.Squad(Scale(8)), hide, toRoad, WADE_OS_ELayout.LINE, 6).Guard(hide, 16);
		AddProp(WADE_OS_Prefabs.WRECK_CAR, WADE_OS_Tools.Offset(stop, heading + 90, 3.5), heading + 70);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetHarmless(vector stop, float heading)
	{
		vector side = WADE_OS_Tools.Offset(stop, heading - 90, 6);
		if (WADE_OS_Tools.Chance(0.5))
		{
			AddRide(m_Civilians, "farmer", m_Civilians.m_aCars.GetRandomElement(), side, heading, false);
			AddCivilians("farmers", 2, side, 3);
		}
		else
		{
			AddProp(WADE_OS_Prefabs.WRECK_VAN, side, heading + 15);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (int index, vector stop : m_aStops)
		{
			int number = index + 1;
			if (m_Said.Contains("done" + number))
				continue;

			m_vFocus = stop;
			if (!IsSeen("stop" + number, stop, 700, 4))
				return;

			Once("done" + number);
			Forget("stop" + number);
			m_iSeen++;
			if (number == m_iTrouble)
			{
				Note("ambush", m_aEnemies[0].Where(), "Ambush");
				Main("Saber, we're looking at your picture of check " + number + ". There are people lying in the bushes above the road, with weapons. That's an ambush, " + Describe(m_aEnemies[0].Where()) + ". Take them out.");
				m_eWant = WADE_OS_EWant.KILL;
				m_bSecret = false;
				Next(ACTION);
				return;
			}

			if (m_iSeen < STOPS)
			{
				string next = " Check " + (number + 1) + " is at " + Describe(m_aStops[number]) + ".";
				Say(Any({"Copy, check " + number + " looks good.", "Check " + number + " clear. Thank you, Saber.", "Nothing at check " + number + "? Music to my ears."}) + next);
			}

			return;
		}

		// Everything has been looked at, and the ambush has been dealt with.
		Say("That's the whole road. We're starting up. Stay with us until we're past the bad spot.");
		m_Column.Drive(m_Road.m_aPoints, 48);
		m_eWant = WADE_OS_EWant.STAY;
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_aEnemies[0].Where();
		if (!AreEnemiesBeaten(0.25))
			return;

		Forget("ambush");
		m_bSecret = true;
		Main("Main copies the ambush broken up. Finish the rest of the road.");
		m_eWant = WADE_OS_EWant.LOOK;
		Next(APPROACH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		m_vFocus = m_Column.Where();
		if (m_Column.CountDriving() == 0)
			Lose("Packmule", "Saber, we're all stopped and there's nobody left to drive. This went wrong.");
		else if (m_Column.GetWayDone() > m_Road.m_fLength * 0.4 || StageTime() > 200)
			Win("Packmule", Any({"We're rolling and nobody is shooting at us. Best drive all week. Thanks, Saber.", "Packmule is moving at full speed. We'd have driven right into them. Thank you, Saber."}));
	}
}
