[ComponentEditorProps(category: "GameScripted/Wade", description: "House Call: this attack helicopter covers the platoon from the landing until everyone is home.")]
class WADE_HC_AirCoverComponentClass : ScriptComponentClass
{
}

//! Sits next to WADE_HC_FlightComponent on an attack helicopter. All of them fly by the same clock, which starts
//! when the first transport touches down: every sortie begins at a fixed second, so the prepared flights never meet.
//! Between two sorties the helicopter stands on its helipad and rearms. Runs on the server only.
class WADE_HC_AirCoverComponent : ScriptComponent
{
	[Attribute("0", UIWidgets.EditBox, "Second of the first shot, counted from the first transport's touchdown. Negative is before it.", params: "-60 600")]
	protected float m_fFirstShot;

	[Attribute("600", UIWidgets.EditBox, "Second of the first shot of the second sortie, counted from the same touchdown.", params: "60 3600")]
	protected float m_fSecondShot;

	[Attribute("675", UIWidgets.EditBox, "Seconds between the starts of all later sorties. Must be the same for every attack helicopter.", params: "60 3600")]
	protected float m_fPeriod;

	[Attribute("30", UIWidgets.EditBox, "Seconds on the helipad after which the weapons are loaded again.", params: "0 600")]
	protected float m_fRearmSeconds;

	protected WADE_HC_FlightComponent m_Flight;
	protected int m_iSortie;
	protected float m_fOnPad;
	protected bool m_bArmed = true;

	protected static const int UPDATE_MS = 200;
	protected static const float UPDATE_SECONDS = 0.2;
	//! A later sortie that cannot start within this many seconds is left out, or it would meet the others.
	protected static const float LATE_LIMIT = 8;

	//------------------------------------------------------------------------------------------------
	//! Second on the common clock at which the next sortie lifts off.
	protected float GetNextLiftOff()
	{
		float shot = m_fFirstShot;
		if (m_iSortie > 0)
			shot = m_fSecondShot + (m_iSortie - 1) * m_fPeriod;

		return shot - m_Flight.GetNextFirstShot();
	}

	//------------------------------------------------------------------------------------------------
	//! Where this helicopter will be in so many seconds, the next sortie included. False while it stands on its helipad.
	bool GetPlaceIn(WADE_HC_AirliftComponent airlift, float seconds, out vector place)
	{
		if (!m_Flight)
			return false;

		if (m_Flight.GetPlaceIn(seconds, place))
			return true;

		WADE_HC_FlightTrack next = m_Flight.GetNextLeg();
		if (!next || !airlift.HasClock())
			return false;

		float flown = airlift.GetClock() + seconds - GetNextLiftOff();
		if (flown <= 0 || flown >= next.GetDuration())
			return false;

		vector attitude;
		next.Sample(flown, place, attitude);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsNeeded(WADE_HC_AirliftComponent airlift)
	{
		WADE_HC_EAirliftState state = airlift.GetState();
		return state != WADE_HC_EAirliftState.PARKED && state != WADE_HC_EAirliftState.LANDED && state != WADE_HC_EAirliftState.GROUNDED;
	}

	//------------------------------------------------------------------------------------------------
	//! On the helipad: rearm, then wait for the next start.
	protected void UpdateOnPad(WADE_HC_AirliftComponent airlift)
	{
		if (!IsNeeded(airlift))
		{
			m_Flight.StopEngine();
			return;
		}

		m_Flight.StartEngine();
		m_fOnPad += UPDATE_SECONDS;
		if (!m_bArmed && m_fOnPad >= m_fRearmSeconds)
		{
			m_bArmed = true;
			WADE_HC_GunshipComponent guns = WADE_HC_GunshipComponent.Cast(GetOwner().FindComponent(WADE_HC_GunshipComponent));
			if (guns)
				guns.Rearm();
		}

		if (!airlift.HasClock())
			return;

		float late = airlift.GetClock() - GetNextLiftOff();
		if (late < 0)
			return;

		if (m_iSortie > 0 && late > LATE_LIMIT)
		{
			m_iSortie++;
			return;
		}

		if (!m_bArmed || !m_Flight.IsRotorReady() || !m_Flight.FlyNextLeg())
			return;

		m_iSortie++;
		m_bArmed = false;
		m_fOnPad = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		if (!m_Flight)
			m_Flight = WADE_HC_FlightComponent.Cast(GetOwner().FindComponent(WADE_HC_FlightComponent));

		if (!airlift || !m_Flight || !m_Flight.CanFly())
			return;

		airlift.AddCover(this);
		if (!m_Flight.IsFlying())
			UpdateOnPad(airlift);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Update);

		super.OnDelete(owner);
	}
}
