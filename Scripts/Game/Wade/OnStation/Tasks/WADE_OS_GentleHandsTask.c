//! A badly wounded soldier on the skid. Every hard turn hurts him.
class WADE_OS_GentleHandsTask : WADE_OS_Task
{
	protected static const float FASTEST = 135; // Kilometers per hour
	protected static const float ROUGHEST = 6.5; // Change of speed in one second, in meters per second
	protected vector m_vAid;
	protected ref WADE_OS_Passenger m_Wounded;
	protected float m_fStrength = 100;
	protected vector m_vLastVelocity;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_GentleHandsTask()
	{
		SetName("gentle", "Gentle Hands", WADE_OS_EKind.LANDING);
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		return PlanPlace(WADE_OS_ESite.FIELD) && PlanSecond(WADE_OS_ESite.FIELD, 2600, 5500, m_vAid);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading = Math.RandomFloat(0, 360);
		vector edge = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 26), 8);
		m_Wounded = AddPassenger("wounded", m_US.m_sRifleman, edge, heading + 180);
		m_Wounded.m_Squad.m_fProtected = 900;
		AddFriends(m_sCaller, {m_US.m_sLeader, m_US.m_sMedic, m_US.m_sAutorifleman, m_US.m_sRifleman}, WADE_OS_Tools.Offset(edge, heading, 4), heading, WADE_OS_ELayout.RING, 4);
		AddAidStation(m_vAid, heading);
		Note("wounded", m_vFocus, m_sCaller);
		Note("aid", m_vAid, "Aid station");
		Call("Saber, " + m_sCaller + ". One of my people stepped on something. He's stable, barely. We're at " + Describe(m_vFocus) + ", and the aid station is at " + Describe(m_vAid) + ". Medic says he can't take a rough ride. Can you put him on your skid and fly like you're carrying eggs, over?");
		Brief(m_sCaller + " has a badly wounded soldier at " + Link("wounded", "this field") + ". He has to get to " + Link("aid", "the aid station") + ", and there is no time for a truck.",
			"Land, take him on board and fly him to the aid station. Fly gently.",
			"Stay below " + FASTEST + " kilometers per hour and avoid hard turns, sudden climbs and hard landings. The medic tells you when he gets worse.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (m_Wounded.IsLost())
		{
			Lose(m_sCaller, "He's gone, Saber. He didn't make it that far. Thank you for trying.");
			return;
		}

		if (!IsPickedUp(m_Wounded))
			return;

		Say("He's strapped on. The medic is on the radio with you. Gently, Saber. Please.");
		Forget("wounded");
		m_vFocus = m_vAid;
		m_vLastVelocity = m_Wounded.m_Carrier.GetVelocity();
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		WADE_OS_Aircraft carrier = m_Wounded.m_Carrier;
		if (m_Wounded.IsLost())
		{
			Lose(WADE_OS_RadioComponent.BASE, "We've lost him, and we almost lost you. Come home, Saber.");
			return;
		}

		float jolt = vector.Distance(carrier.GetVelocity(), m_vLastVelocity);
		m_vLastVelocity = carrier.GetVelocity();
		if (jolt > ROUGHEST)
		{
			m_fStrength -= (jolt - ROUGHEST) * 2.2;
			if (Every("rough", 6) || Once("rough"))
				SayAs("Medic", Any({"Easy, easy! He screamed!", "Too rough! He's holding his side!", "That turn hurt him, Saber. Slower!"}));
		}

		if (carrier.GetSpeed() > FASTEST)
		{
			m_fStrength -= 0.8;
			if (Every("fast", 10) || Once("fast"))
				SayAs("Medic", "Too fast, the wind is pulling on him. Slow down.");
		}

		if (m_fStrength < 55 && Once("half"))
			SayAs("Medic", "He's getting weaker. No more surprises, please.");

		if (m_fStrength < 25 && Once("low"))
			SayAs("Medic", "He's hardly answering me anymore. Smooth and straight, Saber, all the way down!");

		if (m_fStrength <= 0)
		{
			Lose("Medic", "Stop... it doesn't matter anymore. He's gone, Saber.");
			return;
		}

		if (!IsSetDown(m_Wounded, m_vAid, 75))
			return;

		if (m_fStrength > 70)
			Win("Medic", "He's asleep. He actually fell asleep on a helicopter skid. That's the best flying I've ever seen, Saber.");
		else
			Win("Medic", "He's alive, and he'll stay that way. He asks you not to become a bus driver. Thank you, Saber.");
	}
}
