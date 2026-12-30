//! Insurgency: Afghan soldiers who guard a town the platoon has cleared.
class WADE_INS_Militia : WADE_INS_Squad
{
	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetMan(int kind)
	{
		return "{C4293DB42B06CDB0}worlds/Wade/Insurgency/Prefabs/INS_Militia.et";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetGroupPrefab()
	{
		return WADE_INS_Prefabs.FRIENDLY_GROUP;
	}

	//------------------------------------------------------------------------------------------------
	override protected void ThinkAboutGivingUp()
	{
	}
}
