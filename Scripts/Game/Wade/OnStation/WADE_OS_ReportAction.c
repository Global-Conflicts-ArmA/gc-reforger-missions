//! On Station: in the cockpit of a Kiowa, pilot or co-pilot. Asks whoever is on the ground for a fresh report.
class WADE_OS_ReportAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer())
			return;

		WADE_OS_DirectorComponent director = WADE_OS_DirectorComponent.GetInstance();
		if (director)
			director.RequestReport(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		return character && character.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}
}
