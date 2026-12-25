//! Insurgency on Zargabad: true once every ammo cache is destroyed.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Insurgency on Zargabad: caches destroyed")]
class WADE_IZ_CachesDestroyedScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		WADE_IZ_DirectorComponent director = WADE_IZ_DirectorComponent.GetInstance();
		return director && director.IsWon();
	}
}
