//! Action: starts the story of the two helicopters.
[BaseContainerProps()]
class GENA_StartStory : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GENA_Director director = GENA_Director.GetInstance();
		if (!director)
			return false;

		director.StartStory(manager);
		return true;
	}
}

//! Condition: everybody of the downed crew who is still alive stands at a pickup area.
[BaseContainerProps()]
class GENA_CrewAtPickup : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GENA_Director director = GENA_Director.GetInstance();
		return director && director.IsCrewAtPickup();
	}
}
