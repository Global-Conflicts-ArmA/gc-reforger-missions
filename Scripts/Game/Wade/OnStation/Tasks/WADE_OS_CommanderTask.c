//! A wanted officer drives across the island. His car has to be found and stopped, and he must not walk away.
class WADE_OS_CommanderTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected ref WADE_OS_Ride m_Car;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CommanderTask()
	{
		SetName("commander", "The Colonel's Car", WADE_OS_EKind.HUNT);
		SetSearch(400, 120);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Road = PlanRoad(5000, 1500);
		if (!m_Road)
			m_Road = PlanRoad(3800, 1200);

		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = new WADE_OS_Column();
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 60, heading);
		m_Column.m_aRides.Insert(AddRide(m_Enemy, "escort", m_Enemy.m_aGunCars.GetRandomElement(), place, heading, true, true));
		place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 38, heading);
		m_Car = AddRide(m_Enemy, "colonel", WADE_OS_Prefabs.RU_TIGR, place, heading, true, false, {m_Enemy.m_sOfficer, m_Enemy.m_sRifleman, m_Enemy.m_sRadioman});
		m_Car.m_bVital = true;
		m_Column.m_aRides.Insert(m_Car);
		m_aColumns.Insert(m_Column);

		// Civilians use the same roads.
		WADE_OS_Road other = GetSites().PickRoad(m_Road.At(0.5, heading), 2500, 1500);
		if (other)
		{
			place = WADE_OS_Tools.PointAlong(other.m_aPoints, 20, heading);
			AddRide(m_Civilians, "farmer", m_Civilians.m_aCars.GetRandomElement(), place, heading).Drive(other.m_aPoints, 35);
		}

		Note("start", m_Road.GetStart(), "Left from here");
		Note("end", m_Road.GetEnd(), "Headed there");
		Call("Saber flight, Main. We've waited months for this. The colonel who runs their operations just left " + Describe(m_Road.GetStart()) + " by car. Armored car, dark green, with one gun truck in front. He's going toward " + Describe(m_Road.GetEnd()) + ". Find him and stop him, over.");
		Brief("A wanted colonel is driving from " + At("start") + " toward " + Link("end", "this place") + ". He sits in a dark green armored car. A gun truck drives ahead of him.",
			"Stop the car, and make sure the colonel does not walk away from it.",
			"There may be civilian cars on the road. Check what you are looking at before you shoot. If his car stops, he will run for the trees.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Column.IsReady())
			return;

		m_Column.Drive(m_Road.m_aPoints, 46);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Car.Where();
		if (Every("track", 90))
		{
			Note("start", m_vFocus, "Last report");
			Main("New report on the colonel's car: near " + Describe(m_vFocus) + ", still driving.");
		}

		if (m_Car.m_Riders.Alive() == 0)
		{
			Win(WADE_OS_RadioComponent.BASE, "Main copies, the colonel is not going anywhere. The boss wants to shake your hands when you land. Outstanding, Saber.");
			return;
		}

		if (m_Car.HasArrived())
		{
			Lose(WADE_OS_RadioComponent.BASE, "He's inside the wire at the other end, Saber. We'll have to wait for the next chance. Return to your patrol.");
			return;
		}

		if (m_Car.CanDrive())
			return;

		m_Car.m_Riders.GetOut();
		m_Car.m_Riders.SetPace(EMovementType.RUN);
		m_Car.m_Riders.SetReach(20);
		vector cover = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 600);
		m_Car.m_Riders.MoveTo(cover, 15);
		Main("Car has stopped. If he's still alive, he'll run. Find him on foot, Saber.");
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		m_vFocus = m_Car.m_Riders.Where();
		if (m_Car.m_Riders.Alive() == 0)
			Win(WADE_OS_RadioComponent.BASE, "That's him, and he's down. Months of work, Saber, and you closed it in one flight.");
		else if (StageTime() > 300)
			Lose(WADE_OS_RadioComponent.BASE, "Too much time has passed, he's in the woods with a head start. We had him, Saber. Return to your patrol.");
	}
}
