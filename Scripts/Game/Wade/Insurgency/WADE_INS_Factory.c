//! Insurgency: a room where the insurgents build their roadside bombs. New bombs come twice as fast while it stands.
class WADE_INS_Factory : WADE_INS_Cache
{
	//------------------------------------------------------------------------------------------------
	override float GetWeight()
	{
		return 2;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Bomb factory";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.BOMB;
	}

	//------------------------------------------------------------------------------------------------
	override protected string GetEndLabel()
	{
		return "Bomb factory destroyed";
	}

	//------------------------------------------------------------------------------------------------
	override protected void ReportEnd()
	{
		m_Director.OnFactoryDestroyed(this);
	}
}
