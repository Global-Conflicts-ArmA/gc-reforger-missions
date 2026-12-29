//! Hostages sit in the middle truck of an enemy column. Everything around that truck may burn, but not the truck.
class WADE_OS_PrisonerTruckTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected ref WADE_OS_Ride m_Truck;
	protected ref WADE_OS_Squad m_Prisoners;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_PrisonerTruckTask()
	{
		SetName("prisoners", "The Truck in the Middle", WADE_OS_EKind.ESCORT);
		SetSearch(400, 120);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Road = PlanRoad(3800, 1400);
		if (!m_Road)
			m_Road = PlanRoad(3000, 1000);

		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = new WADE_OS_Column();
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 112, heading);
		m_Column.m_aRides.Insert(AddRide(m_Enemy, "front escort", m_Enemy.m_aGunCars.GetRandomElement(), place, heading, true, true));
		place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 62, heading);
		m_Truck = AddRide(m_Enemy, "prison truck", WADE_OS_Prefabs.RU_TRUCK, place, heading);
		m_Truck.m_bVital = true;
		m_Truck.m_bHostile = false; // Nobody should aim at it
		m_Prisoners = AddCrew(m_Civilians, "prisoners", m_Truck);
		m_Prisoners.m_fProtected = 900; // Survives splinters of a burning escort, but no direct hit
		m_Truck.m_Riders = m_Prisoners;
		GetQueue().AddCrew(m_Truck, m_Prisoners, WADE_OS_Side.Many(WADE_OS_Prefabs.CIV_ANY, 4), ECompartmentType.CARGO);
		m_Column.m_aRides.Insert(m_Truck);
		place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 14, heading);
		m_Column.m_aRides.Insert(AddRide(m_Enemy, "rear escort", m_Enemy.m_aGunCars.GetRandomElement(), place, heading, true, true));
		m_aColumns.Insert(m_Column);

		Note("start", m_Road.GetStart(), "Column, last seen here");
		Note("end", m_Road.GetEnd(), "Prison camp");
		Call("Saber flight, Main. Listen carefully. Four aid workers were taken hostage this morning. They're in a covered truck, and that truck is on the road from " + Describe(m_Road.GetStart()) + " to " + Describe(m_Road.GetEnd()) + ". One gun truck in front, one behind. Stop the gun trucks and do NOT hit the one in the middle, over.");
		Brief("Four aid workers were taken hostage. They sit in the covered truck in the middle of a small column that left " + Link("start", "this place") + " and drives to " + Link("end", "a prison camp") + ".",
			"Destroy the gun truck in front and the one behind. The truck in the middle must not be damaged.",
			"Use the gun, and shoot along the road only when nothing stands behind your target. When both escorts are gone, the driver in the middle will give up.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Column.IsReady())
			return;

		m_Column.Drive(m_Road.m_aPoints, 36);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Truck.Where();
		if (m_Truck.IsWrecked() || m_Prisoners.Share() < 0.7)
		{
			Lose(WADE_OS_RadioComponent.BASE, "Oh no. No, no. The hostages were in that truck, Saber. Cease fire. Come home.");
			return;
		}

		if (Every("track", 80))
		{
			Note("start", m_vFocus, "Column, last report");
			Main("The column was just seen near " + Describe(m_vFocus) + ". The truck in the middle has a gray cover. Leave that one alone.");
		}

		if (m_Truck.HasArrived())
		{
			Lose(WADE_OS_RadioComponent.BASE, "They've driven through the gate of the camp. We'll need a very different plan to get them out of there. Return to your patrol, Saber.");
			return;
		}

		bool front = m_Column.m_aRides[0].IsStopped();
		bool rear = m_Column.m_aRides[2].IsStopped();
		if (front != rear && Once("one"))
			Main("One escort is gone. Careful with the other one, it's close to the truck.");

		if (!front || !rear)
			return;

		m_Truck.Halt();
		m_Truck.m_Driver.HoldFire(true);
		Smoke(WADE_OS_Prefabs.SMOKE_WHITE, WADE_OS_Tools.Offset(m_vFocus, 0, 7), 240);
		Main("Both escorts are gone, and the truck is stopping. The driver has his hands up. Hold your fire, Saber, and keep everyone else away from it for a minute.");
		m_eWant = WADE_OS_EWant.STAY;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (m_Truck.IsWrecked() || m_Prisoners.Share() < 0.7)
		{
			Lose(WADE_OS_RadioComponent.BASE, "Saber, who fired? They had surrendered! The hostages... I can't believe this.");
			return;
		}

		if (StageTime() > 25 && Once("out"))
			m_Prisoners.GetOut();

		if (StageTime() > 60 && IsCrewNear(m_vFocus, 1500))
			Win(WADE_OS_RadioComponent.BASE, "Four people are standing on the road and waving at you. A patrol is on its way to pick them up. You've just made four families very happy, Saber.");
		else if (StageTime() > 200)
			Win(WADE_OS_RadioComponent.BASE, "Our patrol has reached the hostages. All four are free. Thank you, Saber.");
	}
}
