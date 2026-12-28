//! Hidden guns only show themselves when something flies past. Somebody has to be that something.
class WADE_OS_DrawFireTask : WADE_OS_Task
{
	protected ref array<WADE_OS_Ride> m_aGuns = {};
	protected ref array<vector> m_aGates = {};
	protected int m_iGate;
	protected int m_iTarget = -1;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DrawFireTask()
	{
		SetName("drawfire", "Draw Their Fire", WADE_OS_EKind.FIRES);
		m_bSecret = true;
		m_eWant = WADE_OS_EWant.PASS;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Thunder";
		if (!PlanPlace(WADE_OS_ESite.OUTPOST))
			return false;

		// Four points around the hill, at a distance that is uncomfortable but survivable.
		float first = Math.RandomFloat(0, 360);
		for (int i = 0; i < 4; i++)
		{
			m_aGates.Insert(WADE_OS_Tools.Offset(m_vFocus, first + i * 80, 650));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		for (int i = 0; i < 3; i++)
		{
			float heading = WADE_OS_Tools.HeadingTo(m_vFocus, m_aGates[i]);
			vector spot = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, Math.RandomFloat(25, 60)), 12, 1.5);
			ResourceName gun = WADE_OS_Prefabs.GUN_PKM;
			if (m_Director.GetAirDefense() > 0)
				gun = WADE_OS_Prefabs.GUN_NSV;

			WADE_OS_Ride nest = AddGun(m_Enemy, "hidden gun " + (i + 1), gun, spot, heading);
			nest.HoldFire(true);
			m_aGuns.Insert(nest);
			AddProp(WADE_OS_Prefabs.NET_SMALL, spot, heading);
		}

		foreach (int index, vector gate : m_aGates)
		{
			Note("gate" + index, gate, "Pass " + (index + 1));
		}

		m_vFocus = m_aGates[0];
		Call("Saber flight, Thunder. Somewhere on that hill at " + Describe(m_aGuns[0].m_vPlace) + " there are three machine guns, and they won't shoot at anything we send on the ground. We'd like to hit them, but we need a muzzle flash to aim at. Could you... fly past and look tasty? First pass at " + FineGrid(m_aGates[0]) + ", over.");
		Brief("Three hidden machine guns stop every movement around a hill. Thunder has shells for them but does not know where exactly they are.",
			"Fly past the hill in a wide circle, from " + Link("gate0", "pass 1") + " to " + Link("gate3", "pass 4") + ", below 100 meters. When a gun opens fire, keep moving and let Thunder do its work.",
			"Speed is life. Do not hover inside their view. If you see a gun and feel like shooting it yourself, nobody will complain.");
	}

	//------------------------------------------------------------------------------------------------
	//! These gunners have orders to wait for a good target.
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		int silent;
		foreach (WADE_OS_Ride gun : m_aGuns)
		{
			if (gun.IsReady() && gun.IsStopped())
				silent++;
		}

		if (silent == m_aGuns.Count())
		{
			Win("Thunder", "Three guns, three holes in the hill. You make excellent bait, Saber. We mean that in the nicest way.");
			return;
		}

		m_vFocus = m_aGates[m_iGate];
		if (!IsAtGate(m_vFocus))
			return;

		Forget("gate" + m_iGate);
		int number = m_iGate;
		m_iGate = (m_iGate + 1) % m_aGates.Count();
		Note("gate" + m_iGate, m_aGates[m_iGate], "Pass here");
		if (number >= m_aGuns.Count() || m_aGuns[number].IsStopped())
			return;

		m_iTarget = number;
		m_aGuns[number].HoldFire(false);
		m_bFight = true;
		Note("gun" + number, m_aGuns[number].Where(), "Machine gun");
		Say(Any({"Muzzle flash! We see it! Keep moving, Saber, rounds are on the way!", "There it is! It's shooting at you! Good job... I mean, watch out! Shot, over!"}));
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAtGate(vector gate)
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(gate) < 200 && aircraft.GetHeight() < 100)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (StageTime() < 14)
			return;

		vector place = m_aGuns[m_iTarget].Where();
		if (StageTime() < 22)
		{
			Shell(place, 14 - StageTime() * 0.5, true);
			return;
		}

		if (!m_aGuns[m_iTarget].IsStopped())
		{
			Blast(WADE_OS_Prefabs.BLAST_LARGE, place);
			if (StageTime() < 28)
				return;
		}

		Forget("gun" + m_iTarget);
		Say(Any({"That gun is history.", "Direct hit. Keep going around the hill."}) + " Next pass: " + FineGrid(m_aGates[m_iGate]) + ".");
		Next(APPROACH);
	}
}
