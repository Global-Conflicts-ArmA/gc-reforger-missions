class TLP_GunGameKit
{
	static IEntity Find(InventoryStorageManagerComponent inventory, ResourceName name)
	{
		array<IEntity> items = {};
		inventory.GetItems(items);
		foreach (IEntity item : items)
		{
			if (item && item.GetPrefabData() && item.GetPrefabData().GetPrefabName() == name)
				return item;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsCurrent(InventoryStorageManagerComponent inventory, TLP_GunGameArsenal arsenal, TLP_GunGameStage stage)
	{
		array<IEntity> items = {};
		inventory.GetItems(items);
		int weapons;
		foreach (IEntity item : items)
		{
			if (!item || !item.GetPrefabData())
				continue;

			ResourceName name = item.GetPrefabData().GetPrefabName();
			if (name == stage.m_sWeapon)
				weapons++;
			else if (!name.IsEmpty() && name != stage.m_sAmmo && arsenal.IsStageItem(name))
				return false;
		}

		return weapons == 1;
	}

	//------------------------------------------------------------------------------------------------
	static bool Issue(IEntity actor, TLP_GunGameArsenal arsenal, int index)
	{
		if (!actor)
			return false;

		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(actor.FindComponent(InventoryStorageManagerComponent));
		if (!inventory)
			return false;

		bool clean = true;
		bool retained;
		TLP_GunGameStage stage = arsenal.m_aStages[index];
		array<IEntity> items = {};
		inventory.GetItems(items);
		foreach (IEntity item : items)
		{
			if (!item || !item.GetPrefabData())
				continue;

			ResourceName name = item.GetPrefabData().GetPrefabName();
			if (name.IsEmpty() || name == stage.m_sAmmo)
				continue;

			if (name == stage.m_sWeapon && !retained)
			{
				retained = true;
				continue;
			}

			if (arsenal.IsStageItem(name) && !inventory.TryDeleteItem(item))
				clean = false;
		}

		IEntity weapon = Find(inventory, stage.m_sWeapon);
		if (!weapon)
		{
			if (!inventory.TrySpawnPrefabToStorage(stage.m_sWeapon, null, -1, EStoragePurpose.PURPOSE_WEAPON_PROXY))
				return false;

			weapon = Find(inventory, stage.m_sWeapon);
		}

		if (!weapon)
			return false;

		if (!stage.m_iReserve)
			return Disarm(weapon) && clean;

		TopUp(inventory, stage, true);
		return clean;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsReserve(InventoryStorageManagerComponent inventory, TLP_GunGameStage stage, IEntity item)
	{
		if (!item || !item.GetPrefabData() || item.GetPrefabData().GetPrefabName() != stage.m_sAmmo)
			return false;

		InventoryItemComponent part = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (part && part.GetParentSlot() && part.GetParentSlot().GetStorage().GetOwner().FindComponent(BaseWeaponComponent))
			return false;

		BaseMagazineComponent mag = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
		if (mag && mag.GetMaxAmmoCount() > 1 && mag.GetAmmoCount() == 0)
		{
			inventory.TryDeleteItem(item);
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	static void Supply(InventoryStorageManagerComponent inventory, TLP_GunGameStage stage, int reserve)
	{
		inventory.TrySpawnPrefabToStorage(stage.m_sAmmo, null, -1, EStoragePurpose.PURPOSE_DEPOSIT, null, stage.m_iReserve - reserve);
	}

	//------------------------------------------------------------------------------------------------
	static int TopUp(InventoryStorageManagerComponent inventory, TLP_GunGameStage stage, bool full)
	{
		if (!stage.m_iReserve)
			return 0;

		array<IEntity> items = {};
		inventory.GetItems(items);
		int reserve = 0;
		foreach (IEntity item : items)
		{
			if (IsReserve(inventory, stage, item))
				reserve++;
		}

		if (reserve < stage.m_iReserve && (full || reserve == 0))
			Supply(inventory, stage, reserve);

		return reserve;
	}

	//------------------------------------------------------------------------------------------------
	static bool Disarm(IEntity weapon)
	{
		BaseWeaponComponent component = BaseWeaponComponent.Cast(weapon.FindComponent(BaseWeaponComponent));
		if (!component || !component.GetCurrentMuzzle())
			return false;

		BaseMuzzleComponent muzzle = component.GetCurrentMuzzle();
		if (component.GetCurrentMagazine())
			component.GetCurrentMagazine().SetAmmoCount(0);

		if (muzzle.IsCurrentBarrelChambered())
			muzzle.ClearChamber(muzzle.GetCurrentBarrelIndex());

		return !muzzle.IsCurrentBarrelChambered() && muzzle.GetAmmoCount() <= 0;
	}
}
