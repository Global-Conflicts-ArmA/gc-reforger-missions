//! Follow a car to a secret meeting without being noticed.
class WADE_OS_TailTask : WADE_OS_Task
{
	protected static const float TOO_CLOSE = 380;
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Car;
	protected float m_fNervous;
	protected float m_fUnseen;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_TailTask()
	{
		SetName("tail", "Follow That Car", WADE_OS_EKind.RECON);
		m_bSecret = true;
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.WAIT;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Road = PlanRoad(3000, 900);
		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 15, heading);
		AddTruck(place, heading);

		vector end = m_Road.GetEnd();
		vector meeting = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(end, m_fHeading + 90, 22), 15, 2.5);
		AddRide(m_Enemy, "meeting car", WADE_OS_Prefabs.RU_JEEP, meeting, Math.RandomFloat(0, 360), false);
		AddPatrol("meeting", 5, meeting, 18);
		Note("car", place, "Orange truck");
		Call("Saber flight, Main. This one is different. An orange civilian truck is about to leave " + Describe(place) + ". The driver sells our movements to somebody, and we want to know to whom. Follow him to the meeting. Stay far enough away that he doesn't look up, over.");
		Brief("A driver sells information to the enemy. He is about to leave " + Link("car", "this place") + " in an orange truck and will drive to a meeting.",
			"Follow the truck to its destination without being noticed, and get a good look at whoever is waiting there.",
			"Stay at least 500 meters away and keep the truck in sight. If you get too close, he gets nervous. If nobody sees him for more than a minute, he is gone. No shooting.");
	}

	//------------------------------------------------------------------------------------------------
	protected void AddTruck(vector place, float heading)
	{
		m_Car = AddRide(m_Civilians, "contact", WADE_OS_Prefabs.CIV_TRUCK, place, heading);
		m_Car.m_bVital = true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Car.IsReady())
			return;

		if (!IsCrewNear(m_vFocus, 1900) && m_fClock < 260)
			return;

		m_Car.Drive(m_Road.m_aPoints, 38);
		Main("He's in the truck and rolling. Keep your distance, Saber.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Car.Where();
		if (m_Car.CountCrew() == 0 || m_Car.IsWrecked())
		{
			// A truck that is lost before it got anywhere gets one replacement a little farther down the road.
			if (m_Car.GetWayDone() < 150 && Once("replacement"))
			{
				float heading;
				vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 90, heading);
				AddTruck(place, heading);
				m_vFocus = place;
				Main("His truck didn't make it out of the yard. He's getting into another one just down the road, same color. Stand by.");
				Next(APPROACH);
				return;
			}

			Lose(WADE_OS_RadioComponent.BASE, "Saber, he was supposed to lead us somewhere, not to stop here for good. We'll never know who he was meeting.");
			return;
		}

		if (IsCrewNear(m_vFocus, TOO_CLOSE))
			m_fNervous += 1;

		if (m_fNervous > 5 && Once("nervous1"))
			Main("Careful, Saber. He's leaning out of the window and looking up. Back off a little.");

		if (m_fNervous > 14 && Once("nervous2"))
			Main("He keeps looking at you. Much more of this and he turns around.");

		if (m_fNervous > 24)
		{
			m_Car.Halt();
			Lose(WADE_OS_RadioComponent.BASE, "He's stopped and thrown his phone out of the window. He knows. The meeting is off, Saber. Return to your patrol.");
			return;
		}

		if (GetFlight().GetWatcher(m_vFocus, 2200))
			m_fUnseen = 0;
		else
			m_fUnseen += 1;

		if (m_fUnseen > 30 && Every("where", 45))
		{
			Note("car", m_vFocus, "Orange truck, last seen");
			Main("Do you still have him, Saber? A shopkeeper saw the truck pass " + Describe(m_vFocus) + ".");
		}

		if (m_fUnseen > 110)
		{
			Lose(WADE_OS_RadioComponent.BASE, "We've lost him, Saber. He could be anywhere by now. Return to your patrol.");
			return;
		}

		if (m_Car.HasArrived() || m_Car.GetWayLeft() < 25)
		{
			Main("He's stopping. This must be it. Get a picture of the people he's meeting, but stay away from them.");
			Note("meeting", m_vFocus, "Meeting");
			Forget("car");
			Next(HOLD);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		m_vFocus = m_aEnemies[0].Where();
		if (IsSeen("meeting", m_vFocus, 1300, 10))
			Win(WADE_OS_RadioComponent.BASE, "That's perfect. Faces, the car, everything. We've been looking for that jeep since summer. Come away quietly, Saber. Excellent work.");
		else if (StageTime() > 240)
			Lose(WADE_OS_RadioComponent.BASE, "The meeting is over and we don't have a single picture of it. So close, Saber. Return to your patrol.");
	}
}
