//! On Station: friendly AI groups don't mark the enemies they see on the map.
//! The crews get that information by radio. Without this mission's director nothing changes.
modded class SCR_AIEnemyMarkingSystem
{
	//------------------------------------------------------------------------------------------------
	override void MarkTarget(notnull SCR_AITargetInfo targetInfo, notnull SCR_AIGroup spottingGroup)
	{
		if (WADE_OS_DirectorComponent.GetInstance())
			return;

		super.MarkTarget(targetInfo, spottingGroup);
	}
}
