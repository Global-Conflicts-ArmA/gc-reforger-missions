//! A platoon has just taken a compound. Trucks bring soldiers who want it back.
class WADE_OS_CounterattackTask : WADE_OS_Task
{
	protected ref array<ref WADE_OS_Road> m_aRoads = {};
	protected ref array<WADE_OS_Ride> m_aTrucks = {};
	protected ref set<string> m_Unloaded = new set<string>();
	protected int m_iWave;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CounterattackTask()
	{
		SetName("counterattack", "Counterattack", WADE_OS_EKind.DEFEND);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		for (int i = 0; i < 4; i++)
		{
			WADE_OS_ESite kind = WADE_OS_ESite.COMPOUND;
			if (WADE_OS_Tools.Chance(0.5))
				kind = WADE_OS_ESite.DEPOT;

			if (!PlanPlace(kind))
				return false;

			m_aRoads.Clear();
			for (int k = 0; k < 2; k++)
			{
				WADE_OS_Road road = GetSites().FindApproach(m_vFocus, 1900, 260);
				if (road && road.m_fLength > 900)
					m_aRoads.Insert(road);
			}

			if (!m_aRoads.IsEmpty())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vFriends = m_vFocus;
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS, WADE_OS_Tools.Offset(m_vFocus, m_fHeading, 16), m_fHeading);
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS_2, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 180, 16), m_fHeading + 180);
		AddFriends(m_sCaller, m_US.Squad(8), m_vFocus, m_fHeading, WADE_OS_ELayout.RING, 12).Guard(m_vFocus, 20);
		Note("friends", m_vFocus, m_sCaller);
		Call("Saber, " + m_sCaller + ". We took this place an hour ago, " + Describe(m_vFocus) + ", and now they want it back. We hear trucks in the distance. We're low on everything. Can you meet them on the road before they get here, over?");
		Brief(m_sCaller + " has just taken " + Link("friends", "this place") + ". The enemy is sending soldiers on trucks to take it back.",
			"Stop the trucks on the road. Whoever gets out has to be stopped before reaching " + m_sCaller + ".",
			"A loaded truck is one target. The same squad on foot in the woods is eight.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFocus, 2300) && m_fClock < 200)
			return;

		SendTrucks();
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	protected void SendTrucks()
	{
		WADE_OS_Road road = m_aRoads[m_iWave % m_aRoads.Count()];
		m_iWave++;
		int riders = Scale(7);
		array<ResourceName> trucks = {};
		trucks.Insert(m_Enemy.m_aTrucks.GetRandomElement());
		trucks.Insert(m_Enemy.m_aTrucks.GetRandomElement());
		WADE_OS_Column column = AddColumn(m_Enemy, "wave " + m_iWave, trucks, road, 30, riders);
		foreach (WADE_OS_Ride truck : column.m_aRides)
		{
			m_aTrucks.Insert(truck);
		}

		column.Drive(road.m_aPoints, 42);
		vector start = road.GetStart();
		Note("trucks" + m_iWave, start, "Trucks");
		Say(Any({"Headlights! Two trucks from the " + WADE_OS_Tools.Compass(m_vFocus, start) + ", they're coming fast!", "Trucks on the road, " + WADE_OS_Tools.Compass(m_vFocus, start) + " of us. Hit them while everybody is still inside!"}));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "Saber, they're inside the walls. We're giving it up and going out the back. Break off.");
			return;
		}

		int left;
		foreach (WADE_OS_Ride truck : m_aTrucks)
		{
			if (!truck.IsReady())
			{
				left += 5;
				continue;
			}

			UpdateTruck(truck);
			left += truck.CountCrew();
			if (truck.m_Riders && Every("press " + truck.m_sName, 40) && m_Unloaded.Contains(truck.m_sName))
				truck.m_Riders.Attack(m_vFocus, 12);
		}

		if (left > 2)
			return;

		if (m_iWave < 3)
		{
			Say(Any({"That bunch is finished. Listen... there are more engines out there.", "Good work, Saber. Don't leave yet, I don't trust the silence."}));
			Next(HOLD);
			return;
		}

		Win(m_sCaller, Any({"No more trucks, no more shooting. This place is ours for good. Thanks, Saber.", "That was the last of them. " + m_sCaller + " stays put. Outstanding work up there."}));
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers get out once the truck is close to its goal or cannot go on.
	protected void UpdateTruck(notnull WADE_OS_Ride truck)
	{
		if (m_Unloaded.Contains(truck.m_sName) || !truck.m_Riders)
			return;

		bool close = truck.IsNear(m_vFocus, 260) || truck.HasArrived();
		if (!close && truck.CanDrive())
			return;

		m_Unloaded.Insert(truck.m_sName);
		truck.Halt();
		truck.m_Riders.GetOut();
		truck.m_Riders.Attack(m_vFocus, 12);
		if (close)
			Say("They're getting out of the truck, " + WADE_OS_Tools.Compass(m_vFocus, truck.Where()) + " of us!");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (StageTime() < 45)
			return;

		SendTrucks();
		Next(ACTION);
	}
}
