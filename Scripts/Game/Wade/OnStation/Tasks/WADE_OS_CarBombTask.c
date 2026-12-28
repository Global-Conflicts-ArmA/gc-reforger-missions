//! Three civilian vehicles come down the road, and one of them is full of explosives.
class WADE_OS_CarBombTask : WADE_OS_Task
{
	protected static const float GATE = 90; // Meters before the roadblock at which it goes off

	protected ref WADE_OS_Road m_Road;
	protected ref array<WADE_OS_Ride> m_aCars = {};
	protected WADE_OS_Ride m_Bomb;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_CarBombTask()
	{
		SetName("carbomb", "One of Them Is a Bomb", WADE_OS_EKind.SPECIAL);
		m_bSecret = true;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_Road = PlanRoad(3400, 800);
		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<ResourceName> cars = {WADE_OS_Prefabs.CIV_CAR, WADE_OS_Prefabs.CIV_VAN, WADE_OS_Prefabs.CIV_TRUCK};
		array<ResourceName> bombs = {WADE_OS_Prefabs.CAR_BOMB, WADE_OS_Prefabs.VAN_BOMB, WADE_OS_Prefabs.TRUCK_BOMB};
		array<string> names = {"an old sedan", "a small van", "a heavy truck"};
		int kind = Math.RandomInt(0, 3);
		int first = Math.RandomInt(0, 3);
		float heading;
		for (int i = 0; i < 3; i++)
		{
			int number = (first + i) % 3;
			ResourceName prefab = cars[number];
			if (number == kind)
				prefab = bombs[number];

			vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 30 + i * 170, heading);
			WADE_OS_Ride car = AddRide(m_Civilians, "car " + (i + 1), prefab, place, heading);
			m_aCars.Insert(car);
			if (number == kind)
			{
				m_Bomb = car;
				m_Bomb.m_bVital = true;
				m_Bomb.m_bHostile = true;
			}
		}

		vector end = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_Road.m_fLength, heading);
		AddRide(m_US, "roadblock", WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Tools.Offset(end, heading + 90, 6), heading + 180, false, true);
		AddFriends(m_sCaller, m_US.Guards(5), WADE_OS_Tools.Offset(end, heading - 90, 6), heading + 180, WADE_OS_ELayout.LINE, 3);

		Note("friends", end, m_sCaller + "'s roadblock");
		Note("start", m_vFocus, "Coming from here");
		Call("Saber, " + m_sCaller + " at the roadblock near " + Describe(end) + ". An informant has just called. A vehicle full of explosives is on its way to us, coming from " + Describe(m_vFocus) + ". He says it's " + names[kind] + ". There's normal traffic on that road too, so look twice before you shoot, over.");
		Brief("Somebody drives a load of explosives toward " + Link("friends", "our roadblock") + ", starting at " + At("start") + ". According to an informant the vehicle is <b>" + names[kind] + "</b>.",
			"Find it on the road and stop it before it gets to the roadblock.",
			"Other civilian vehicles use the same road. The other two types you will see have families in them. Stay a hundred meters away from the bomb when it goes off.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		foreach (WADE_OS_Ride car : m_aCars)
		{
			if (!car.IsReady())
				return;
		}

		if (!IsCrewNear(m_vFocus, 2600) && m_fClock < 150)
			return;

		foreach (WADE_OS_Ride car : m_aCars)
		{
			car.Drive(m_Road.m_aPoints, 38);
		}

		Main("Saber, a drone has counted three vehicles on that road, all heading for the roadblock. One of them is yours.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Bomb.Where();
		foreach (WADE_OS_Ride car : m_aCars)
		{
			if (car != m_Bomb && (car.IsWrecked() || car.CountCrew() == 0))
			{
				Lose(m_sCaller, "Cease fire! That was the wrong car, Saber! That was a family... We'll take care of the other one ourselves. Just go.");
				return;
			}
		}

		if (m_Bomb.IsWrecked())
		{
			Blast(WADE_OS_Prefabs.BLAST_AMMO, m_vFocus);
			Win(m_sCaller, "Holy... we felt that down here, and we're nowhere near it! That was the right one, no doubt about it. We owe you our lives, Saber.");
			return;
		}

		if (Lasts("stopped", !m_Bomb.CanDrive(), 5))
		{
			Win(m_sCaller, "It has stopped, and nobody is getting out. Sapper 2 will send a robot over to take a look. Good eyes and a steady hand, Saber.");
			return;
		}

		float left = m_Bomb.GetWayLeft();
		if (left < 1600 && Once("halfway"))
			Say("We can see dust on the road. Saber, tell me that's not the one.");

		if (left < 650 && Once("close"))
			Say("It's coming around the last bend and it isn't slowing down! Stop it, Saber!");

		if (left > GATE)
			return;

		Blast(WADE_OS_Prefabs.BLAST_AMMO, m_vFocus);
		Blast(WADE_OS_Prefabs.BLAST_LARGE, m_vFocus);
		Lose(WADE_OS_RadioComponent.BASE, "The roadblock is gone. " + m_sCaller + " doesn't answer. We saw the cloud from here, Saber. Come home.");
	}
}
