//! Our own air defense wants to know whether its new radar finds a Kiowa. The crews want to prove that it does not.
class WADE_OS_HideAndSeekTask : WADE_OS_Task
{
	protected static const float DECK = 18; // Meters below which the radar sees nothing but trees
	protected static const float CAUGHT = 24; // Seconds on the screen that settle it

	protected vector m_vRadar;
	protected ref array<vector> m_aGates = {};
	protected int m_iGate;
	protected float m_fShown;
	protected float m_fDeadline;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_HideAndSeekTask()
	{
		SetName("hideandseek", "Hide and Seek", WADE_OS_EKind.SPECIAL);
		m_eWant = WADE_OS_EWant.PASS;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Watchtower";
		if (!PlanPlace(WADE_OS_ESite.OUTPOST))
			return false;

		m_vRadar = m_vFocus;
		float first = Math.RandomFloat(0, 360);
		for (int i = 0; i < 5; i++)
		{
			m_aGates.Insert(WADE_OS_Tools.Offset(m_vRadar, first + i * 38, Math.RandomFloat(850, 1300)));
		}

		m_vFocus = m_aGates[0];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		AddProp(WADE_OS_Prefabs.CAMP_US_ANTENNA, m_vRadar, 0);
		AddFriends("Watchtower", m_US.Guards(4), WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vRadar, 45, 14), 8), 45, WADE_OS_ELayout.RING, 5);
		Note("radar", m_vRadar, "Watchtower's radar");
		foreach (int index, vector gate : m_aGates)
		{
			Note("gate" + index, gate, "Gate " + (index + 1));
		}

		Call("Saber, this is Watchtower. We're the new air defense team up at " + Describe(m_vRadar) + ". Our lieutenant says that nothing gets past this radar. My sergeant has bet a crate of beer on you. Fly around our hill through five gates, and don't let us catch you. Gate 1 is at " + FineGrid(m_aGates[0]) + ", over.");
		Brief("Watchtower, our own air defense, tests a new radar on " + Link("radar", "this hill") + ". You are the test. Nobody shoots at anybody.",
			"Fly through all five gates, from " + Link("gate0", "gate 1") + " to " + Link("gate4", "gate 5") + ", without being seen for more than " + CAUGHT + " seconds in total.",
			"The radar sees you when it has a clear line to you and you are higher than " + DECK + " meters above the ground. Hills and valleys are your friends. The clock starts at the first gate: six minutes.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAtGate(vector gate)
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(gate) < 200)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! One of the crews is a clear dot on the screen.
	protected bool IsOnScreen()
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(m_vRadar) > 1900 || aircraft.GetHeight() < DECK)
				continue;

			if (WADE_OS_Tools.IsClearLine(m_vRadar + "3 12 3", aircraft.Where() + "0 2 0", aircraft.m_Body))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsAtGate(m_aGates[0]))
			return;

		m_fDeadline = m_fClock + 360;
		Say("The clock is running. The lieutenant is looking at his screen, and he looks very sure of himself." + TellGate(1));
		PassGate();
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	//! Way to the gate that comes next.
	protected string TellGate(int ahead = 0)
	{
		int next = m_iGate + ahead;
		if (next < 1 || next >= m_aGates.Count())
			return "";

		vector gate = m_aGates[next];
		vector last = m_aGates[next - 1];
		return " Gate " + (next + 1) + ": " + WADE_OS_Tools.Bearing(last, gate) + ", " + FineGrid(gate) + ".";
	}

	//------------------------------------------------------------------------------------------------
	protected void PassGate()
	{
		Forget("gate" + m_iGate);
		m_iGate++;
		if (m_iGate < m_aGates.Count())
			m_vFocus = m_aGates[m_iGate];
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsOnScreen())
		{
			m_fShown += 1;
			if (Every("seen", 7) || Once("seen"))
				Say(Any({"There! A dot! We have you, Saber!", "Got you on the screen! The lieutenant is smiling.", "We see you! Get down, I have money on this!"}));
		}

		if (m_fShown > CAUGHT)
		{
			Lose("Watchtower", "And that's a kill, at least on paper. The lieutenant wants you to know that he's a very happy man. Better luck next time, Saber.");
			return;
		}

		if (m_fClock > m_fDeadline)
		{
			Lose("Watchtower", "Time's up, Saber. The lieutenant says that hiding in a valley until the war is over doesn't count.");
			return;
		}

		if (!IsAtGate(m_vFocus))
			return;

		PassGate();
		if (m_iGate >= m_aGates.Count())
		{
			Win("Watchtower", "You're through? We've lost you three gates ago! The sergeant is dancing, and the lieutenant has gone for a walk. The beer is on its way, Saber.");
			return;
		}

		Say(Any({"The sergeant says you're through another gate. The lieutenant says that's impossible.", "Gate passed. Nothing on the screen but birds."}) + TellGate());
	}
}
