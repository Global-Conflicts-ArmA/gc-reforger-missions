//! Insurgency: true once the platoon has enough points.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Insurgency platoon won")]
class WADE_INS_PlatoonWonScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		return director && director.IsWon();
	}
}

//! Insurgency: true once everybody is dead and there are no reinforcements left.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Insurgency platoon lost")]
class WADE_INS_PlatoonLostScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		return director && director.IsLost();
	}
}
