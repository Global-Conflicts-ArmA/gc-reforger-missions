//! Hold the Korengal: sets off an explosion at a named entity and removes that entity with everything attached to it.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Korengal Demolition")]
class GC_KorengalDemolition : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Name of the entity to blow up.")]
	string m_sTarget;

	[Attribute("{564D57EA34A75775}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Medium.et", UIWidgets.ResourceNamePicker, "Explosion.", "et")]
	ResourceName m_sExplosion;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sTarget.IsEmpty() && !m_sExplosion.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		BaseWorld world = GetGame().GetWorld();
		IEntity target = world.FindEntityByName(m_sTarget);
		if (!target)
			return false;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		target.GetWorldTransform(parameters.Transform);
		parameters.Transform[3] = parameters.Transform[3] + "0 0.5 0";

		Resource resource = Resource.Load(m_sExplosion);
		if (resource && resource.IsValid())
		{
			IEntity explosion = GetGame().SpawnEntityPrefab(resource, world, parameters);
			if (explosion)
			{
				BaseTriggerComponent trigger = BaseTriggerComponent.Cast(explosion.FindComponent(BaseTriggerComponent));
				if (trigger)
					trigger.OnUserTrigger(explosion);
			}
		}

		SCR_EntityHelper.DeleteEntityAndChildren(target);
		return true;
	}
}
