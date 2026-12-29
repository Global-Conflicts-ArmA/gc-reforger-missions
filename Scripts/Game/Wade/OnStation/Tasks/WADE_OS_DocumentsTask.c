//! A wrecked staff car with papers in it. Somebody has to get out and fetch them.
class WADE_OS_DocumentsTask : WADE_OS_Task
{
	protected vector m_vCar;
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Truck;
	protected float m_fSearch;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DocumentsTask()
	{
		SetName("documents", "Papers in the Wreck", WADE_OS_EKind.LANDING);
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		for (int i = 0; i < 8; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.FIELD))
				return false;

			m_Road = GetSites().FindApproach(m_vFocus, 3000, 260);
			if (m_Road)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vCar = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 38), 12, 2);
		AddProp(WADE_OS_Prefabs.WRECK_CAR, m_vCar, Math.RandomFloat(0, 360));
		AddProp(WADE_OS_Prefabs.FIRE_SMALL, WADE_OS_Tools.Offset(m_vCar, 60, 4), 0);
		float heading;
		vector start = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 10, heading);
		array<ResourceName> soldiers = m_Enemy.Squad(Scale(7));
		m_Truck = AddRide(m_Enemy, "search truck", m_Enemy.m_aTrucks.GetRandomElement(), start, heading, true, false, soldiers);
		Note("car", m_vCar, "Wrecked staff car");
		Call("Saber flight, Main. An enemy staff car ran off the road and burned at " + Describe(m_vCar) + ". The bag inside may have survived, and we'd love to read it. Land next to it and send somebody over on foot. Don't take all day, their own people are looking for that car too, over.");
		Brief("An enemy staff car lies wrecked near " + Link("car", "this field") + ". It carried a bag with orders and maps.",
			"Land close to the wreck. One of you has to get out, walk up to it and search it. Then fly away with the bag.",
			"Searching takes about ten seconds within three steps of the wreck. An enemy truck is on the way to the same place. The pilot stays in the seat with the rotor turning.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vCar, 1200) || !m_Truck.IsReady())
			return;

		m_Truck.Drive(m_Road.m_aPoints, 36);
		Main("Saber, a truck full of soldiers has just turned onto the road toward that wreck. You have maybe four minutes.");
		Note("truck", m_Road.GetStart(), "Enemy truck");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateTruck()
	{
		if (m_Said.Contains("unloaded"))
			return;

		bool close = m_Truck.HasArrived() || m_Truck.GetWayLeft() < 40;
		if (!close && m_Truck.CanDrive())
			return;

		Once("unloaded");
		m_Truck.Halt();
		m_Truck.m_Riders.GetOut();
		m_Truck.m_Riders.Attack(m_vCar, 8);
		if (close)
			Main("They're getting out of the truck, Saber. Company is coming.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		UpdateTruck();
		bool there = IsPlayerAt(m_vCar, 5.5) || IsGhostThere();
		if (there)
		{
			m_fSearch += 1;
			if (Once("searching"))
				Main("You're at the car? Good. Look under the seats, he was the careful type.");
		}

		if (Lasts("taken", m_Truck.m_Riders.CountNear(m_vCar, 9) > 0, 40))
		{
			Lose(WADE_OS_RadioComponent.BASE, "They've reached the car first, and they're carrying a bag. That was it, Saber. Return to your patrol.");
			return;
		}

		if (m_fSearch < 10)
			return;

		Main("A leather bag with a map case? That's the one! Get back in and leave, Saber.");
		Forget("car");
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	//! The automatic test has nobody to send over on foot.
	protected bool IsGhostThere()
	{
		WADE_OS_Aircraft aircraft = GetFlight().GetLanded(m_vCar, 60);
		return aircraft && aircraft.IsGhost();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		UpdateTruck();
		m_eWant = WADE_OS_EWant.WAIT;
		if (GetFlight().CountAirborne() == 0 && !IsGhostThere())
			return;

		// Nobody stays behind.
		if (IsPlayerAt(m_vCar, 250))
			return;

		Win(WADE_OS_RadioComponent.BASE, "Main has your photos of the first page. This is good. This is really good. Hold on to that bag until you land. Well done, Saber.");
	}
}
