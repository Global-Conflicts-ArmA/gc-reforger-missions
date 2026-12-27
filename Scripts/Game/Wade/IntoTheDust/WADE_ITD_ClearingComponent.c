[ComponentEditorProps(category: "GC Missions/Wade", description: "Into the Dust: removes the map's own objects where the mission puts others.")]
class WADE_ITD_ClearingComponentClass : ScriptComponentClass
{
}

//! Into the Dust: takes the map's objects out of a rectangle around its owner, where the mission has its own houses.
//! Every machine does this for itself while the world loads, because objects of the map are not replicated.
//! Objects whose name starts with the kept prefix belong to the mission and stay.
class WADE_ITD_ClearingComponent : ScriptComponent
{
	[Attribute("10 0 10", UIWidgets.EditBox, "Half the size of the rectangle: x y z.")]
	protected vector m_vSize;

	[Attribute("", UIWidgets.EditBox, "Folders of the prefabs to remove.")]
	protected ref array<string> m_aFolders;

	[Attribute("ITD_", UIWidgets.EditBox, "Names of the mission's own objects start with this.")]
	protected string m_sKeep;

	protected ref array<IEntity> m_aFound = {};

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!entity || !entity.GetPrefabData() || entity.GetName().StartsWith(m_sKeep))
			return true;

		IEntity root = entity.GetRootParent();
		if (root != entity)
			return true;

		vector shift = entity.GetOrigin() - GetOwner().GetOrigin();
		if (Math.AbsFloat(shift[0]) > m_vSize[0] || Math.AbsFloat(shift[2]) > m_vSize[2])
			return true;

		string prefab = entity.GetPrefabData().GetPrefabName();
		foreach (string folder : m_aFolders)
		{
			if (prefab.Contains(folder))
			{
				m_aFound.Insert(entity);
				break;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		if (SCR_Global.IsEditMode())
			return;

		vector place = owner.GetOrigin();
		vector reach = m_vSize + "0 1000 0";
		owner.GetWorld().QueryEntitiesByAABB(place - reach, place + reach, Collect);
		foreach (IEntity entity : m_aFound)
		{
			if (!entity)
				continue;

			// What the server replicates it also removes for everyone.
			if (!entity.FindComponent(RplComponent))
				SCR_EntityHelper.DeleteEntityAndChildren(entity);
			else if (Replication.IsServer())
				RplComponent.DeleteRplEntity(entity, false);
		}

		PrintFormat("WADE_ITD | %1 map objects removed around %2", m_aFound.Count(), place);
		m_aFound.Clear();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}
}
