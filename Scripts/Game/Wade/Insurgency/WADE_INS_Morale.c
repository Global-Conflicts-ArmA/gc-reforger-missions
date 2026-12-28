//! Insurgency: how much the whole country supports the platoon, and how confident the insurgents are. Both go from 0 to 100.
class WADE_INS_Morale
{
	protected float m_fSupport = 30;
	protected float m_fSpirit = 30;

	//------------------------------------------------------------------------------------------------
	float GetSupport()
	{
		return m_fSupport;
	}

	//------------------------------------------------------------------------------------------------
	float GetSpirit()
	{
		return m_fSpirit;
	}

	//------------------------------------------------------------------------------------------------
	void Restore(float support, float spirit)
	{
		m_fSupport = support;
		m_fSpirit = spirit;
	}

	//------------------------------------------------------------------------------------------------
	void ChangeSupport(float change)
	{
		m_fSupport = Math.Clamp(m_fSupport + change, 0, 100);
	}

	//------------------------------------------------------------------------------------------------
	void ChangeSpirit(float change)
	{
		m_fSpirit = Math.Clamp(m_fSpirit + change, 0, 100);
	}

	//------------------------------------------------------------------------------------------------
	//! Factor for how many insurgents turn up. 1 at the start.
	float GetStrength()
	{
		return 0.8 + m_fSpirit * 0.0067;
	}

	//------------------------------------------------------------------------------------------------
	//! Factor for the time between two moves of the insurgents. 1 at the start, shorter the more confident they are.
	float GetPause()
	{
		return 1.3 - m_fSpirit * 0.01;
	}

	//------------------------------------------------------------------------------------------------
	string GetPage()
	{
		int support = Math.Round(m_fSupport);
		int spirit = Math.Round(m_fSpirit);
		return string.Format("<p>Support of the people: %1 of 100</p><p>Morale of the insurgents: %2 of 100</p>", support, spirit);
	}
}
