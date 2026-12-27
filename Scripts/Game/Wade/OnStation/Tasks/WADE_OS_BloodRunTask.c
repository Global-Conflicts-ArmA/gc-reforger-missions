//! A field hospital needs blood within minutes. Nothing else flies fast enough.
class WADE_OS_BloodRunTask : WADE_OS_Task
{
	protected vector m_vHospital;
	protected float m_fDeadline;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_BloodRunTask()
	{
		SetName("blood", "Blood Run", WADE_OS_EKind.LANDING);
		m_fLimit = 2100;
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Dustoff 7";
		if (GetFlight().DistanceTo(GetFlight().GetBase()) > 6000)
			return false;

		m_vFocus = GetFlight().GetBase();
		return PlanSecond(WADE_OS_ESite.FIELD, 3200, 7500, m_vHospital);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading = Math.RandomFloat(0, 360);
		AddProp(WADE_OS_Prefabs.CAMP_US_HOSPITAL, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vHospital, heading, 42), 10, 5), heading);
		AddRide(m_US, "ambulance", WADE_OS_Prefabs.US_AMBULANCE, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vHospital, heading + 60, 34), 8, 2.5), heading, false);
		AddFriends("Dustoff 7", {m_US.m_sMedic, m_US.m_sMedic, m_US.m_sRifleman, m_US.m_sRifleman}, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vHospital, heading, 24), 6), heading + 180);
		Note("base", m_vFocus, "Pick up the blood here");
		Note("hospital", m_vHospital, "Field hospital");
		Call("Saber, Dustoff 7 at the field hospital, " + Describe(m_vHospital) + ". We have a soldier on the table and we're out of blood. There's a cooler waiting for you on the airfield. I need it here in minutes, not hours. You're the fastest thing we have, over.");
		Brief("The surgeons of Dustoff 7 at " + Link("hospital", "the field hospital") + " need blood for an operation that is already running.",
			"Land at " + Link("base", "the airfield") + " and pick up the cooler. Then fly it to the hospital as fast as you can.",
			"The clock starts when the cooler is on board. You have a little more time than a straight flight at full speed takes. Two crews can share the work: only one has to carry it.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsLoaded(m_vFocus, 260, 6))
			return;

		m_fDeadline = m_fClock + vector.DistanceXZ(m_Carrier.Where(), m_vHospital) / 42 + 75;
		Forget("base");
		m_vFocus = m_vHospital;
		Main("The cooler is on your back seat, Saber. The surgeon gives him " + WADE_OS_Tools.Clock(m_fDeadline - m_fClock) + " minutes. Fly!");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (!m_Carrier.IsFlyable())
		{
			Lose("Dustoff 7", "Saber? Saber, where are you? ... He didn't make it. Dustoff 7 out.");
			return;
		}

		float left = m_fDeadline - m_fClock;
		if (left < 60 && Once("minute"))
			Say("One minute, Saber! We have the door open!");

		if (left < 20 && Once("seconds"))
			Say("His pressure is dropping! Where are you?");

		if (left < 0)
		{
			Lose("Dustoff 7", "You can slow down, Saber. We've lost him. You did what you could.");
			return;
		}

		if (IsUnloaded(m_vHospital, 70, 3))
			Win("Dustoff 7", "I've got the cooler! ... Pressure is coming back up. He'll be home for his birthday. That was a hell of a flight, Saber.");
	}
}
