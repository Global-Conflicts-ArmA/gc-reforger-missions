//! Photographs for a new map: straight lines at a set height. Boring, until somebody on the ground minds.
class WADE_OS_PhotoRunTask : WADE_OS_Task
{
	protected static const float LOWEST = 40;
	protected static const float HIGHEST = 160;
	protected static const float REACH = 160;

	protected ref array<vector> m_aGates = {};
	protected int m_iGate;
	protected int m_iPerLine = 3;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_PhotoRunTask()
	{
		SetName("photorun", "Photo Run", WADE_OS_EKind.RECON);
		m_eWant = WADE_OS_EWant.PASS;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.VILLAGE))
			return false;

		float along = Math.RandomFloat(0, 360);
		for (int line = 0; line < 3; line++)
		{
			vector middle = WADE_OS_Tools.Offset(m_vFocus, along + 90, (line - 1) * 420);
			for (int i = 0; i < m_iPerLine; i++)
			{
				float distance = -600 + i * 600;
				// The next line runs the other way.
				if (line % 2 == 1)
					distance = -distance;

				m_aGates.Insert(WADE_OS_Tools.Offset(middle, along, distance));
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		foreach (int index, vector gate : m_aGates)
		{
			Note("gate" + index, gate, "" + (index + 1));
		}

		vector spot;
		if (WADE_OS_Tools.FindOverlook(m_aGates[6], 120, 260, 0, 180, spot))
		{
			AddEnemies("angry men", m_Enemy.Squad(Scale(6)), spot, 0, WADE_OS_ELayout.RING, 5).Guard(spot, 12);
			AddAirDefense(spot, 0);
		}

		m_vFocus = m_aGates[0];
		Call("Saber flight, Main. The map people want fresh pictures around " + Describe(m_aGates[5]) + ". Three straight lines, nine points, not too high and not too low. The camera does the rest. I know, it's thrilling. Point 1 is at " + FineGrid(m_aGates[0]) + ". I'll read you the next one every time, over.");
		Brief("The planners need new aerial photographs. The camera is mounted and works by itself.",
			"Fly over the nine points in order, starting with " + Link("gate0", "point 1") + ". Pass every point within " + REACH + " meters, between " + LOWEST + " and " + HIGHEST + " meters above the ground.",
			"One crew flies the lines. The other one can look out for people who do not like having their picture taken.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		vector gate = m_aGates[m_iGate];
		m_vFocus = gate;
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(gate) > REACH)
				continue;

			if (aircraft.GetHeight() > HIGHEST)
			{
				if (Every("high", 12) || Once("high"))
					SayAs("Camera", "Too high, the picture is useless. Pass point " + (m_iGate + 1) + " again, lower.");

				continue;
			}

			if (aircraft.GetHeight() < LOWEST)
			{
				if (Every("low", 12) || Once("low"))
					SayAs("Camera", "Too low, the picture is blurred. Pass point " + (m_iGate + 1) + " again, higher.");

				continue;
			}

			PassGate();
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void PassGate()
	{
		Forget("gate" + m_iGate);
		m_iGate++;
		if (m_iGate == m_aGates.Count())
		{
			Win(WADE_OS_RadioComponent.BASE, "The map people have their pictures, and one of them even shows a man shaking his fist. Lovely. Thank you, Saber.");
			return;
		}

		if (m_iGate % m_iPerLine == 0)
			Main("Line " + m_iGate / m_iPerLine + " is complete. Turn around for the next one.");

		vector next = m_aGates[m_iGate];
		vector last = m_aGates[m_iGate - 1];
		SayAs("Camera", "Got it. Point " + (m_iGate + 1) + ": " + WADE_OS_Tools.Bearing(last, next) + ", " + FineGrid(next) + ".");
	}
}
