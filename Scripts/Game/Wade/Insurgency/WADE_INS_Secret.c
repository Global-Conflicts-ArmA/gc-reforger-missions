//! Insurgency: something the platoon has to find. Intel draws a circle around it that shrinks with every new hint.
class WADE_INS_Secret
{
	protected static const float SMALLEST = 35;

	protected WADE_INS_DirectorComponent m_Director;
	protected string m_sName;
	protected vector m_vPlace;
	//! Radius of the circle on the map. 0 while the platoon knows nothing.
	protected float m_fKnown;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Secret(WADE_INS_DirectorComponent director, string name, vector place)
	{
		m_Director = director;
		m_sName = name;
		m_vPlace = place;
	}

	//------------------------------------------------------------------------------------------------
	string GetName()
	{
		return m_sName;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	bool IsKnown()
	{
		return m_fKnown > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! False once it is destroyed, freed or gone.
	bool IsOpen()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! How often people talk about it, compared to the other secrets.
	float GetWeight()
	{
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! What the intel page and the map call it.
	string GetLabel()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected int GetColor()
	{
		return WADE_INS_Map.SITUATION;
	}

	//------------------------------------------------------------------------------------------------
	protected string GetIcon()
	{
		return "mark-question";
	}

	//------------------------------------------------------------------------------------------------
	bool IsPrecise()
	{
		return m_fKnown > 0 && m_fKnown <= SMALLEST;
	}

	//------------------------------------------------------------------------------------------------
	//! Marks it on the map. A new hint is never worse than the last one.
	//! \return radius of the circle
	float Reveal(float least, float most)
	{
		float radius = Math.RandomFloat(least, most);
		if (m_fKnown > 0)
			radius = Math.Min(radius, m_fKnown * 0.65);

		m_fKnown = Math.Max(radius, SMALLEST);
		vector center = WADE_INS_Tools.Scatter(m_vPlace, m_fKnown * 0.8);
		m_Director.GetMap().Circle(m_sName, center, m_fKnown, GetColor());
		m_Director.GetMap().Mark(m_sName, GetIcon(), GetColor(), center, GetLabel());
		return m_fKnown;
	}

	//------------------------------------------------------------------------------------------------
	protected void Forget()
	{
		if (m_fKnown <= 0)
			return;

		m_Director.GetMap().RemoveCircle(m_sName);
		m_Director.GetMap().Unmark(m_sName);
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
	}
}
