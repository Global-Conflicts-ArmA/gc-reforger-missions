//! Metal in the oil. One Kiowa has to land at once, and somebody has to look at the engine.
class WADE_OS_ChipLightTask : WADE_OS_Task
{
	protected static const float CHECK = 20; // Seconds somebody has to spend at the engine

	protected string m_sCrew;
	protected float m_fDeadline;
	protected float m_fChecked;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ChipLightTask()
	{
		SetName("chiplight", "Metal in the Oil", WADE_OS_EKind.SPECIAL);
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Maintenance";
		array<WADE_OS_Aircraft> flying = {};
		GetFlight().ListCrewed(flying);
		for (int i = flying.Count() - 1; i >= 0; i--)
		{
			if (flying[i].GetHeight() < 4)
				flying.RemoveOrdered(i);
		}

		if (flying.IsEmpty())
			return false;

		m_Carrier = flying.GetRandomElement();
		m_sCrew = m_Carrier.GetCallsign();
		WADE_OS_Site site = GetSites().Pick(WADE_OS_ESite.FIELD, m_Carrier.Where(), 500, 2600);
		if (!site)
			return false;

		m_vFocus = site.m_vPlace;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		Note("field", m_vFocus, "Good place to land");
		m_fDeadline = m_fClock + m_Carrier.DistanceTo(m_vFocus) / 38 + 80;
		Call(m_sCrew + ", this is Maintenance. We've just looked at the oil sample from your engine, and there's metal in it. Get that aircraft on the ground now, before the gearbox does it for you. There's a good field at " + Describe(m_vFocus) + ". You have about " + WADE_OS_Tools.Clock(m_fDeadline - m_fClock) + " minutes, over.");
		Brief("Maintenance found metal in the oil sample of " + m_sCrew + ". The engine may fail at any moment.",
			m_sCrew + " lands at once, best at " + Link("field", "this field") + ". One of the crew gets out and looks at the engine. Everybody else keeps them safe.",
			"Any flat spot will do. The check takes about twenty seconds, standing right next to the aircraft. You are not alone out here.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCarrierLost()
	{
		if (m_Carrier.IsFlyable())
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "We've lost " + m_sCrew + ". If anybody is still alive down there, start walking toward the coast. We'll find you.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsCarrierLost())
			return;

		if (m_Carrier.IsLanded(3))
		{
			if (m_Carrier.DistanceTo(GetFlight().GetBase()) < WADE_OS_Flight.BASE_RADIUS)
			{
				Win("Maintenance", "Or you fly it all the way home, sure. We're coming over with a ladder. Nice landing, " + m_sCrew + ".");
				return;
			}

			m_vFocus = m_Carrier.Where();
			Forget("field");
			Note("aircraft", m_vFocus, m_sCrew);
			Say("Good. Now one of you gets out and opens the little door next to the engine. Behind it is a plug with a magnet. Tell me what's sticking to it.");
			Next(ACTION);
			return;
		}

		float left = m_fDeadline - m_fClock;
		if (left < 40 && Once("hurry"))
			Say("You're still flying? My coffee machine makes healthier noises than your gearbox. Land, " + m_sCrew + "!");

		if (left < 0)
			Lose("Maintenance", "Too long, " + m_sCrew + ". If it still turns, that's pure luck. When you get home, that gearbox goes in the trash, and I want to talk to you.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsCarrierLost())
			return;

		if (StageTime() > 7 && Once("patrol"))
		{
			vector from = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 370);
			SendEnemyTeam("patrol", Scale(6), from, m_vFocus);
			Main("Saber, somebody has watched that landing. A patrol is coming your way from the " + WADE_OS_Tools.Compass(m_vFocus, from) + ", " + WADE_OS_Tools.Range(370) + " out.");
		}

		if (IsPlayerAt(m_Carrier.Where(), 5.5) || m_Carrier.IsGhost())
			m_fChecked += 1;

		if (m_fChecked > 8 && Once("found"))
			Say("Read it to me. Slivers, or just gray dust? Take your time, but not too much of it.");

		if (m_fChecked < CHECK)
			return;

		Say("Dust. Just dust! Wipe it off, put it back in and get out of there. We'll have a new filter ready for you.");
		m_eWant = WADE_OS_EWant.WAIT;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (IsCarrierLost())
			return;

		bool away = m_Carrier.GetHeight() > 15 && m_Carrier.DistanceTo(m_vFocus) > 300;
		if (away || m_Carrier.IsGhost())
			Win("Maintenance", "Sounds a lot better on the radio, too. The engine is fine, " + m_sCrew + ". The pilot needs an oil change, probably.");
	}
}
