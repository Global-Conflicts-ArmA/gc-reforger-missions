//! Issued kit plus approved alternatives for the authored GC slot. Never inspect carried loot.
class TLP_ArmouryKit
{
	ref array<ResourceName> m_aItems = {};

	//------------------------------------------------------------------------------------------------
	protected void AddItem(ResourceName item)
	{
		if (item.IsEmpty() || m_aItems.Contains(item))
			return;

		Resource resource = Resource.Load(item);
		if (!resource || !resource.IsValid())
			return;

		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		if (!source)
			return;

		IEntityComponentSource inventory = SCR_ComponentHelper.GetInventoryItemComponentSource(source);
		if (!inventory)
			return;

		SCR_ItemAttributeCollection attributes = SCR_ComponentHelper.GetInventoryItemInfo(inventory);
		if (!attributes)
			return;

		m_aItems.Insert(item);
	}

	//------------------------------------------------------------------------------------------------
	void Read(ResourceName role)
	{
		Resource resource = Resource.Load(role);
		if (!resource || !resource.IsValid())
			return;
		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		if (!source)
			return;

		for (int c; c < source.GetComponentCount(); c++)
		{
			IEntityComponentSource component = source.GetComponent(c);
			if (!component)
				continue;
			typename kind = component.GetClassName().ToType();
			if (!kind)
				continue;

			if (kind.IsInherited(WeaponSlotComponent))
			{
				ResourceName weapon;
				if (component.Get("WeaponTemplate", weapon))
					AddItem(weapon);
			}
			if (kind.IsInherited(BaseLoadoutManagerComponent))
			{
				BaseContainerList slots = component.GetObjectArray("Slots");
				if (!slots)
					continue;
				for (int j; j < slots.Count(); j++)
				{
					ResourceName equipment;
					if (slots.Get(j).Get("Prefab", equipment))
						AddItem(equipment);
				}
			}
			if (kind.IsInherited(InventoryStorageManagerComponent))
			{
				BaseContainerList entries = component.GetObjectArray("InitialInventoryItems");
				if (!entries)
					continue;
				for (int k; k < entries.Count(); k++)
				{
					array<ResourceName> items = {};
					entries.Get(k).Get("PrefabsToSpawn", items);
					foreach (ResourceName item : items)
						AddItem(item);
				}
			}
		}
		AddSupportWeapons(role);
	}

	//------------------------------------------------------------------------------------------------
	//! Authorize only these specific national support slots, independent of carried weapons.
	protected void AddSupportWeapons(ResourceName role)
	{
		bool british = role == "{D0F124C1610D3232}Prefabs/Characters/Factions/BLUFOR/UK_Army/1989/Regulars/Character_UK_1989_Regulars_LSW.et";
		if (role == "{FB34D2733CDD2012}Prefabs/Characters/Factions/BLUFOR/US_Army/2003/Infantry (Woodland)/Character_US_2003_W_AR.et")
		{
			AddItem("{403C1BEE8E4AAA53}Prefabs/Weapons/MachineGuns/M240/MG_M240_NoOptics.et");
			AddItem("{4D2C1E8F3A81F894}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_4Ball_1Tracer.et");
		}
		else if (british)
		{
			AddItem("{EC30D7419D15FB20}Prefabs/Weapons/MachineGuns/GPMG/MG_GPMG_L7A2_100.et");
			AddItem("{D22DF40D07DA4615}Prefabs/Weapons/Magazines/Box_762x51_GPMG_100rnd_4Ball_1Tracer.et");
		}
		else if (role == "{F0DE352D917E33DF}Prefabs/Characters/Factions/BLUFOR/GC_Canada/1987 Canadian Army/Character_CAF_87_AR.et")
		{
			AddItem("{A78947F2BEBAF83F}Prefabs/Weapons/MachineGuns/GPMG/MG_GPMG_C6A1.et");
			AddItem("{D22DF40D07DA4615}Prefabs/Weapons/Magazines/Box_762x51_GPMG_100rnd_4Ball_1Tracer.et");
		}
		else
			return;

		if (british)
		{
			AddItem("{368C6A5B79779B77}Prefabs/Items/Equipment/Tripods/M2/Part_M2_Gun_UK.et");
			AddItem("{B5528AFBA2E014FE}Prefabs/Items/Equipment/Tripods/M2/Part_M3_Tripod_UK.et");
		}
		else
		{
			AddItem("{9B625CAE6DEE1DAB}Prefabs/Items/Equipment/Tripods/M2/Part_M2_Gun.et");
			AddItem("{6A3EF260029FE220}Prefabs/Items/Equipment/Tripods/M2/Part_M3_Tripod.et");
		}
		AddItem("{CC7F787C3ECF678F}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_4Ball_1Tracer.et");
	}
}

[ComponentEditorProps(category: "GameScripted/Domination")]
class TLP_ArmouryComponentClass : ScriptComponentClass
{
}

class TLP_ArmouryComponent : ScriptComponent
{
	protected ref map<ResourceName, ref TLP_ArmouryKit> m_mKits = new map<ResourceName, ref TLP_ArmouryKit>();

	//------------------------------------------------------------------------------------------------
	TLP_ArmouryKit GetKit(IEntity user)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!user || !manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return null;

		PlayerManager players = GetGame().GetPlayerManager();
		int id = players.GetPlayerIdFromControlledEntity(user);
		if (id <= 0)
			return null;
		GC_Slot slot = manager.GetSlotByPlayerId(id);
		if (!slot || slot.GetPlayerId() != id || slot.IsKIA() || slot.GetEntity() != user)
			return null;
		ResourceName role = slot.GetAuthoredPrefab();
		if (role.IsEmpty())
			return null;
		TLP_ArmouryKit kit = m_mKits.Get(role);
		if (!kit)
		{
			kit = new TLP_ArmouryKit();
			kit.Read(role);
			m_mKits.Set(role, kit);
		}
		return kit;
	}

	//------------------------------------------------------------------------------------------------
	void Issue(IEntity user, ResourceName requested, BaseInventoryStorageComponent destination)
	{
		if (!Replication.IsServer() || !user || !destination || vector.Distance(user.GetOrigin(), GetOwner().GetOrigin()) > 3)
			return;

		TLP_ArmouryKit kit = GetKit(user);
		if (!kit)
			return;

		int index = kit.m_aItems.Find(requested);
		if (index < 0)
			return;

		PlayerManager players = GetGame().GetPlayerManager();
		int id = players.GetPlayerIdFromControlledEntity(user);
		SCR_ChimeraCharacter character = GC_LobbyPlayerController.ResolvePlayingCharacter(players, id);
		if (character != user || character.GetCharacterController().IsUnconscious())
			return;

		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(user.FindComponent(InventoryStorageManagerComponent));
		if (!inventory)
			return;

		array<BaseInventoryStorageComponent> ownedStorages = {};
		inventory.GetStorages(ownedStorages);
		if (ownedStorages.Contains(destination))
			inventory.TrySpawnPrefabToStorage(kit.m_aItems[index], destination);
	}
}

class TLP_SlotArsenalComponentClass : SCR_ArsenalComponentClass
{
}

//! The stock inventory requests a fresh list for its local viewer. Never put it in shared box state.
class TLP_SlotArsenalComponent : SCR_ArsenalComponent
{
	override bool GetAvailablePrefabs(out notnull array<ResourceName> availablePrefabs)
	{
		availablePrefabs.Clear();
		PlayerController viewer = GetGame().GetPlayerController();
		TLP_ArmouryComponent box = TLP_ArmouryComponent.Cast(GetOwner().FindComponent(TLP_ArmouryComponent));
		if (!viewer || !box)
			return false;

		TLP_ArmouryKit kit = box.GetKit(viewer.GetControlledEntity());
		if (!kit)
			return false;

		availablePrefabs.Copy(kit.m_aItems);
		return !availablePrefabs.IsEmpty();
	}

	override bool IsArsenalUsingSupplies()
	{
		return false;
	}
}

class TLP_ArmouryRequestsClass : SCR_ResourcePlayerControllerInventoryComponentClass
{
}

//! Only the mission controller uses this component. Leave ordinary storage and field pickups alone.
class TLP_ArmouryRequests : SCR_ResourcePlayerControllerInventoryComponent
{
	override protected void RpcAsk_ArsenalRequestItem_(RplId resourceComponentRplId, RplId storageComponentRplId, ResourceName resourceNameItem, EResourceType resourceType)
	{
		SCR_ResourceComponent source = SCR_ResourceComponent.Cast(Replication.FindItem(resourceComponentRplId));
		if (!source)
			return;

		TLP_ArmouryComponent box = TLP_ArmouryComponent.Cast(source.GetOwner().FindComponent(TLP_ArmouryComponent));
		if (!box)
		{
			super.RpcAsk_ArsenalRequestItem_(resourceComponentRplId, storageComponentRplId, resourceNameItem, resourceType);
			return;
		}

		PlayerController requester = PlayerController.Cast(GetOwner());
		if (requester && resourceType == EResourceType.SUPPLIES)
			box.Issue(requester.GetControlledEntity(), resourceNameItem, BaseInventoryStorageComponent.Cast(Replication.FindItem(storageComponentRplId)));
	}
}
