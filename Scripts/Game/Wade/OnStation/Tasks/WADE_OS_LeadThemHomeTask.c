//! A lost convoy follows the Kiowa in front of it, turn by turn.
class WADE_OS_LeadThemHomeTask : WADE_OS_Task
{
	protected static const float NEAREST = 25;
	protected static const float FARTHEST = 420;
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Column m_Column;
	protected float m_fAlone;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_LeadThemHomeTask()
	{
		SetName("leadhome", "Lead Them Home", WADE_OS_EKind.ESCORT);
		m_fSpotRange = 500;
		m_fLimit = 2400;
		m_eWant = WADE_OS_EWant.HOVER;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Packmule";
		m_Road = PlanRoad(1800, 800);
		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_Column = AddColumn(m_US, "Packmule", {WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_TRUCK_OPEN}, m_Road, 70);
		Note("convoy", m_Column.Where(), "Packmule");
		Note("end", m_Road.GetEnd(), "Where they want to go");
		for (int i = 1; i <= 4; i++)
		{
			float heading;
			Note("way" + i, m_Road.At(i * 0.2, heading), "Turn " + i);
		}

		float heading2;
		vector point = m_Road.At(0.6, heading2);
		vector hide;
		if (WADE_OS_Tools.FindOverlook(point, 90, 180, heading2 + 90, 60, hide))
			AddEnemies("ambush", m_Enemy.Squad(Scale(5)), hide, WADE_OS_Tools.HeadingTo(hide, point), WADE_OS_ELayout.LINE, 6).Guard(hide, 14);

		Call("Saber, Packmule. This is not funny, so don't laugh. We're lost. The map is wet, the GPS says we're in Norway, and every road here looks the same. We think we're at " + Describe(m_Column.Where()) + ". Could you fly slowly in front of us and show us the way? We need to get to " + Describe(m_Road.GetEnd()) + ", over.");
		Brief("Packmule has lost its way at " + Link("convoy", "this place") + ". The drivers know neither the roads nor their own position.",
			"Fly low and slowly ahead of the first truck, along the road, until the convoy reaches " + Link("end", "its destination") + ".",
			"The trucks drive as long as they can see a Kiowa up to 400 meters ahead of them, below 80 meters. They stop when they lose sight of it. The turns are listed below. Ask for a report in the cockpit and Main reads you the next stretch of road.");
	}

	//------------------------------------------------------------------------------------------------
	//! A Kiowa low over the road, ahead of the first truck.
	protected bool IsLed()
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		float done = m_Column.GetWayDone();
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.GetHeight() > 80 || aircraft.DistanceTo(m_Column.Where()) > FARTHEST)
				continue;

			float along = WADE_OS_Tools.DistanceAlong(m_Road.m_aPoints, aircraft.Where());
			if (along > done + NEAREST)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		m_vFocus = WADE_OS_Tools.Toward(m_Column.Where(), m_Road.At(0.1, m_fHeading), 120);
		if (!m_Column.IsReady() || !Lasts("led", IsLed(), 5))
			return;

		Say("We see you! Headlights on, everybody follow the helicopter. Not too fast, Saber, these are trucks.");
		m_Column.Drive(m_Road.m_aPoints, 32);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		float heading;
		vector head = m_Column.Where();
		m_vFocus = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, m_Column.GetWayDone() + 160, heading);
		if (Every("mark", 15))
			Note("convoy", head, "Packmule");

		if (m_Column.CountDriving() < 2)
		{
			Lose("Packmule", "Saber, we've lost two trucks and we still don't know where we are. We're digging in. Tell Main to send somebody.");
			return;
		}

		bool danger = CountEnemiesNear(head, 260) > 1;
		if (danger)
			m_eWant = WADE_OS_EWant.KILL;
		else
			m_eWant = WADE_OS_EWant.HOVER;

		if (danger && Once("danger"))
			Say("Somebody is shooting at us! Forget the directions, Saber, do something about them!");

		if (IsLed())
			m_fAlone = 0;
		else
			m_fAlone += 1;

		bool wait = danger || m_fAlone > 12;
		if (wait && !m_Column.IsHalted())
		{
			m_Column.Halt();
			if (!danger)
				Say(Any({"We've lost you, Saber. We're stopping here until we see you again.", "Where did you go? Convoy is holding. Come back low in front of us."}));
		}
		else if (!wait && m_Column.IsHalted())
		{
			m_Column.Go();
			Say(Any({"There you are. Following.", "We have you in sight again. Rolling."}));
		}

		if (m_Column.GetWayLeft() < 60 || m_Column.CountArrived() > 0)
			Win("Packmule", "I know that gate! We're here! Saber, you never tell anyone about this, and we'll never tell anyone who bought the beer.");
	}
}
