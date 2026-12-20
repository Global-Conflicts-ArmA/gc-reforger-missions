[ComponentEditorProps(category: "GC Missions/ToySoldiers")]
class TLP_VestItemColorComponentClass : ScriptComponentClass
{
}

//! The item inherits its original mesh. Remap only while in a ToySoldiers vest holder.
class TLP_VestItemColorComponent : ScriptComponent
{
	[Attribute("")]
	protected string m_sSlot;
	[Attribute("", UIWidgets.ResourceNamePicker, "", "emat")]
	protected ResourceName m_Red;
	[Attribute("", UIWidgets.ResourceNamePicker, "", "emat")]
	protected ResourceName m_Blu;

	protected InventoryItemComponent m_Item;
	protected InventoryStorageSlot m_LastSlot;
	protected bool m_Tinted;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!System.IsConsoleApp())
			SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName HolderColor(InventoryStorageSlot slot)
	{
		if (!slot || !slot.GetStorage())
			return "";

		IEntity holder = slot.GetStorage().GetOwner();
		if (!holder || !holder.GetPrefabData())
			return "";

		string prefab = holder.GetPrefabData().GetPrefabName();
		if (prefab.Contains("worlds/TheLocalPub/ToySoldiers/Prefabs/Clothing/Red/Canteen_Holder_") || prefab.Contains("worlds/TheLocalPub/ToySoldiers/Prefabs/Clothing/Red/Scabbard_Bayonet_"))
			return m_Red;
		if (prefab.Contains("worlds/TheLocalPub/ToySoldiers/Prefabs/Clothing/Blu/Canteen_Holder_") || prefab.Contains("worlds/TheLocalPub/ToySoldiers/Prefabs/Clothing/Blu/Scabbard_Bayonet_"))
			return m_Blu;
		return "";
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_Item)
			m_Item = InventoryItemComponent.Cast(owner.FindComponent(InventoryItemComponent));
		if (!m_Item)
			return;

		InventoryStorageSlot slot = m_Item.GetParentSlot();
		if (slot == m_LastSlot && (slot || !m_Tinted))
			return;

		VObject mesh = owner.GetVObject();
		if (!mesh)
			return;
		ResourceName material = HolderColor(slot);
		if (!material.IsEmpty())
			owner.SetObject(mesh, string.Format("$remap '%1' '%2'", m_sSlot, material));
		else if (m_Tinted)
			owner.SetObject(mesh, "");

		m_Tinted = !material.IsEmpty();
		m_LastSlot = slot;
	}
}
