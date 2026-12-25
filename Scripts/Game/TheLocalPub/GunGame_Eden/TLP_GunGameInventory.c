//! Inventory changes are authorized only during server issue and replenishment.
class TLP_GunGameInventory
{
	protected SCR_InventoryStorageManagerComponent m_Storage;
	protected ref array<IEntity> m_aIssued = new array<IEntity>();
	protected bool m_bIssuing;
	protected TLP_GunGameStage m_Stage;
	protected TLP_GunGameArsenal m_Arsenal;
	protected int m_iIndex;
	protected int m_iAttempts;
	protected bool m_bClean;
	protected int m_iNextSupply;

	//------------------------------------------------------------------------------------------------
	void Bind(IEntity actor)
	{
		m_Storage = SCR_InventoryStorageManagerComponent.Cast(actor.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!m_Storage)
			return;

		array<IEntity> initial = {};
		m_Storage.GetItems(initial);
		foreach (IEntity entry : initial)
			m_aIssued.Insert(entry);

		m_Storage.m_OnItemAddedInvoker.Insert(Added);
		m_Storage.m_OnItemRemovedInvoker.Insert(Removed);
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		GetGame().GetCallqueue().Remove(Verify);
		GetGame().GetCallqueue().Remove(BeginIssue);
		GetGame().GetCallqueue().Remove(Reject);
		GetGame().GetCallqueue().Remove(Restore);
		if (m_Storage)
		{
			m_Storage.m_OnItemAddedInvoker.Remove(Added);
			m_Storage.m_OnItemRemovedInvoker.Remove(Removed);
		}

		m_Storage = null;
		m_aIssued.Clear();
	}

	//------------------------------------------------------------------------------------------------
	void Issue(TLP_GunGameArsenal arsenal, int index, bool fresh = false)
	{
		if (!m_Storage)
			return;

		GetGame().GetCallqueue().Remove(Verify);
		GetGame().GetCallqueue().Remove(BeginIssue);
		m_Arsenal = arsenal;
		m_iIndex = index;
		m_Stage = arsenal.m_aStages[index];
		m_iAttempts = 0;
		if (fresh)
		{
			m_iNextSupply = 0;
			m_bIssuing = true;
			array<IEntity> old = {};
			m_Storage.GetItems(old);
			foreach (IEntity item : old)
			{
				if (!item || !item.GetPrefabData())
					continue;

				ResourceName name = item.GetPrefabData().GetPrefabName();
				if (name == m_Stage.m_sWeapon || name == m_Stage.m_sAmmo)
					m_Storage.TryDeleteItem(item);
			}

			m_bIssuing = false;
			GetGame().GetCallqueue().CallLater(BeginIssue, 500);
			return;
		}

		BeginIssue();
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginIssue()
	{
		if (!m_Storage || !SCR_AIDamageHandling.IsAlive(m_Storage.GetOwner()))
			return;

		Apply();
		GetGame().GetCallqueue().CallLater(Verify, 250);
	}

	//------------------------------------------------------------------------------------------------
	protected void Apply()
	{
		m_bIssuing = true;
		array<IEntity> before = {};
		m_Storage.GetItems(before);
		m_bClean = TLP_GunGameKit.Issue(m_Storage.GetOwner(), m_Arsenal, m_iIndex);
		array<IEntity> items = {};
		m_Storage.GetItems(items);
		array<IEntity> current = new array<IEntity>();
		foreach (IEntity item : items)
		{
			if (m_aIssued.Contains(item) || !before.Contains(item))
				current.Insert(item);
			else
				GetGame().GetCallqueue().CallLater(Reject, 1, false, item);
		}

		m_aIssued = current;

		m_bIssuing = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Verify()
	{
		if (!m_Storage || !SCR_AIDamageHandling.IsAlive(m_Storage.GetOwner()))
			return;

		IEntity actor = m_Storage.GetOwner();
		IEntity weapon = TLP_GunGameKit.Find(m_Storage, m_Stage.m_sWeapon);
		bool ready = m_bClean && weapon != null && TLP_GunGameKit.IsCurrent(m_Storage, m_Arsenal, m_Stage);
		if (ready && !m_Stage.m_iReserve)
			ready = TLP_GunGameKit.Disarm(weapon);
		else if (ready)
		{
			m_bIssuing = true;
			ready = TLP_GunGameKit.TopUp(m_Storage, m_Stage, false) > 0;
			m_bIssuing = false;
		}

		CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(actor.FindComponent(CharacterControllerComponent));
		if (ready && ctrl)
		{
			BaseWeaponManagerComponent manager = ctrl.GetWeaponManagerComponent();
			if (manager && manager.GetCurrentWeapon() && manager.GetCurrentWeapon().GetOwner() == weapon)
				return;

			ctrl.TryEquipRightHandItem(weapon, EEquipItemType.EEquipTypeWeapon, true);
		}

		if (++m_iAttempts >= 8)
		{
			if (ready)
				PrintFormat("Gun Game equip confirmation timed out actor=%1 stage=%2 weapon=%3", actor, m_iIndex + 1, m_Stage.m_sLabel, level: LogLevel.WARNING);
			else
				PrintFormat("Gun Game issue failed actor=%1 stage=%2 weapon=%3", actor, m_iIndex + 1, m_Stage.m_sLabel, level: LogLevel.ERROR);
			return;
		}

		if (!ready)
			Apply();

		GetGame().GetCallqueue().CallLater(Verify, 500);
	}

	//------------------------------------------------------------------------------------------------
	void Refill(int now, int playerId)
	{
		// Spread first checks over the 200 ms monitor ticks, then keep the usual cadence.
		if (!m_iNextSupply)
			m_iNextSupply = now + (playerId % 8) * 200;

		if (now < m_iNextSupply || !m_Storage || !m_Stage)
			return;

		m_iNextSupply = now + 1500;
		array<IEntity> items = {};
		m_Storage.GetItems(items);
		int reserve;
		foreach (IEntity item : items)
		{
			if (!item)
				continue;

			if (!m_aIssued.Contains(item))
				Reject(item);
			else if (m_Stage.m_iReserve)
			{
				m_bIssuing = true;
				if (TLP_GunGameKit.IsReserve(m_Storage, m_Stage, item))
					reserve++;

				m_bIssuing = false;
			}
		}

		if (reserve || !m_Stage.m_iReserve)
			return;

		m_bIssuing = true;
		TLP_GunGameKit.Supply(m_Storage, m_Stage, 0);
		m_bIssuing = false;

		// Only a refill can introduce new supplies. Keep the fallback for delayed add events.
		array<IEntity> after = {};
		m_Storage.GetItems(after);
		foreach (IEntity supplied : after)
		{
			if (supplied && !m_aIssued.Contains(supplied) && !items.Contains(supplied))
				m_aIssued.Insert(supplied);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Added(IEntity item, BaseInventoryStorageComponent storage)
	{
		if (!item || !m_Storage)
			return;

		if (m_bIssuing)
		{
			if (!m_aIssued.Contains(item))
				m_aIssued.Insert(item);
		}
		else if (!m_aIssued.Contains(item))
			GetGame().GetCallqueue().CallLater(Reject, 1, false, item);
	}

	//------------------------------------------------------------------------------------------------
	protected void Reject(IEntity item)
	{
		if (!item || !m_Storage || m_aIssued.Contains(item))
			return;

		InventoryItemComponent part = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (part && part.GetParentSlot() && part.GetParentSlot().GetStorage().GetHierarchyManager() == m_Storage)
		{
			m_Storage.TryDeleteItem(item);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Removed(IEntity item, BaseInventoryStorageComponent storage)
	{
		if (!m_bIssuing && item && m_aIssued.Contains(item))
			GetGame().GetCallqueue().CallLater(Restore, 1, false, item, storage, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void Restore(IEntity item, BaseInventoryStorageComponent storage, int attempt)
	{
		if (!m_Storage || !item || !storage || !m_aIssued.Contains(item))
			return;

		InventoryItemComponent part = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!part || part.GetParentSlot())
			return;

		if (item.GetPrefabData() && item.GetPrefabData().GetPrefabName() == m_Stage.m_sAmmo)
		{
			if (item.FindComponent(ProjectileMoveComponent))
				return;
		}

		// Reusing a detached rifle can leave its remote weapon proxy unregistered.
		if (item.GetPrefabData() && item.GetPrefabData().GetPrefabName() == m_Stage.m_sWeapon)
		{
			if (!SCR_AIDamageHandling.IsAlive(m_Storage.GetOwner()))
				return;

			m_aIssued.RemoveItem(item);
			SCR_EntityHelper.DeleteEntityAndChildren(item);
			Issue(m_Arsenal, m_iIndex);
			TLP_GunGameDamageManagerComponent body = TLP_GunGameDamageManagerComponent.Cast(m_Storage.GetOwner().FindComponent(TLP_GunGameDamageManagerComponent));
			if (body)
				body.WeaponRestored();
			return;
		}

		if (m_Storage.TryInsertItemInStorage(item, storage) || m_Storage.TryInsertItem(item))
			return;

		if (attempt < 3)
			GetGame().GetCallqueue().CallLater(Restore, 100, false, item, storage, attempt + 1);
		else
			PrintFormat("Gun Game restore failed for %1", item, level: LogLevel.WARNING);
	}
}

//! Deny outside inventory access, including to corpses. Native weapon reloads stay internal.
modded class SCR_InventoryStorageManagerComponent
{
	override protected bool HandleAccessValidation(InventoryStorageManagerComponent instigatorManager, IEntity item, EInventoryManagerOperation operation)
	{
		if (instigatorManager != this && GetOwner() && GetOwner().FindComponent(TLP_GunGameDamageManagerComponent))
			return false;

		return super.HandleAccessValidation(instigatorManager, item, operation);
	}
}
