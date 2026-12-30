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

	[Attribute("Prefabs/Props/", UIWidgets.EditBox, "Folder of small things that stand in the map's buildings. They go too, unless they are in one of the mission's own.")]
	protected string m_sLooseFolder;

	protected ref array<IEntity> m_aFound = {};
	protected ref array<IEntity> m_aLoose = {};
	protected ref array<IEntity> m_aOwn = {};
	protected static const int SECOND_LOOK = 5000;

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!entity || !entity.GetPrefabData())
			return true;

		if (entity.GetName().StartsWith(m_sKeep))
		{
			m_aOwn.Insert(entity);
			return true;
		}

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
				return true;
			}
		}

		// Things that were written straight into a building's prefab have no prefab name of their own.
		if (prefab.IsEmpty())
		{
			if (entity.Type() == GenericEntity && entity.GetVObject())
				m_aLoose.Insert(entity);
		}
		else if (!m_sLooseFolder.IsEmpty() && prefab.Contains(m_sLooseFolder))
			m_aLoose.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Furniture and flower boxes of a building can be separate objects, which stay in the air without it.
	protected bool IsInOwnBuilding(IEntity thing)
	{
		vector place = thing.GetOrigin();
		foreach (IEntity own : m_aOwn)
		{
			vector low, high;
			own.GetWorldBounds(low, high);
			if (place[0] > low[0] - 0.5 && place[0] < high[0] + 0.5 && place[2] > low[2] - 0.5 && place[2] < high[2] + 0.5)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		if (SCR_Global.IsEditMode())
			return;

		Clear(owner);
		// Some things in a building only become objects of their own once it is gone.
		GetGame().GetCallqueue().CallLater(Clear, SECOND_LOOK, false, owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void Clear(IEntity owner)
	{
		vector place = owner.GetOrigin();
		vector reach = m_vSize + "0 1000 0";
		owner.GetWorld().QueryEntitiesByAABB(place - reach, place + reach, Collect);
		foreach (IEntity thing : m_aLoose)
		{
			if (!IsInOwnBuilding(thing))
				m_aFound.Insert(thing);
		}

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

		PrintFormat("WADE_ITD | %1 map objects removed around %2, %3 small things looked at", m_aFound.Count(), place, m_aLoose.Count());
		m_aFound.Clear();
		m_aLoose.Clear();
		m_aOwn.Clear();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Clear);

		super.OnDelete(owner);
	}
}
