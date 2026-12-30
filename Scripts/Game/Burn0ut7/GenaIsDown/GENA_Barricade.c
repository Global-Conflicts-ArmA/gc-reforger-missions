[ComponentEditorProps(category: "GameScripted/Burn0ut7", description: "Gena Is Down: sandbags in a doorway that the crew or the platoon can clear.")]
class GENA_BarricadeComponentClass : GC_MissionInteractionComponentClass
{
}

class GENA_BarricadeComponent : GC_MissionInteractionComponent
{
	//------------------------------------------------------------------------------------------------
	override protected bool PerformInteraction(IEntity user)
	{
		// The action is still running on this entity, so it goes away on the next frame.
		GetGame().GetCallqueue().CallLater(Clear, 0, false, GetOwner());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Clear(IEntity barricade)
	{
		if (barricade)
			SCR_EntityHelper.DeleteEntityAndChildren(barricade);
	}
}

[ComponentEditorProps(category: "GameScripted/Burn0ut7", description: "Gena Is Down: the crew's beacon. Switching it off tells the mission that the platoon has reached them.")]
class GENA_BeaconComponentClass : GC_MissionInteractionComponentClass
{
}

class GENA_BeaconComponent : GC_MissionInteractionComponent
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsEligibleUser(IEntity user)
	{
		GENA_Director director = GENA_Director.GetInstance();
		return director && !director.IsCrew(user) && super.IsEligibleUser(user);
	}
}
