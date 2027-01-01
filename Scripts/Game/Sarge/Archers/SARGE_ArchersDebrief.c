//! Archers only. Lobby omits unrevealed objectives from the report. Create both
//! records at match start so unfinished objectives appear too, without live tasks.
[BaseContainerProps()]
class SARGE_ArchersDebrief : GC_MissionScript
{
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		bool tanks = Prepare(manager.GC_FindObjective("archers_tanks"));
		bool btrs = Prepare(manager.GC_FindObjective("archers_btrs"));
		return tanks && btrs;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Prepare(GC_MissionObjective objective)
	{
		if (!objective || !objective.Reveal())
			return false;

		SCR_TaskSystem tasks = SCR_TaskSystem.GetInstance();
		tasks.SetTaskVisibility(objective.GetTask(), SCR_ETaskVisibility.NONE);
		tasks.SetTaskUIVisibility(objective.GetTask(), SCR_ETaskUIVisibility.NONE);
		return true;
	}
}
