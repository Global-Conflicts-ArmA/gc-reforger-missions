//! Arsenal permissions for the authored GC slot. Never inspect carried loot.
class TLP_ArmouryKit
{
	ref array<ResourceName> m_aItems = {};

	//------------------------------------------------------------------------------------------------
	//! The same wearable can appear in a loadout slot or packed inside another item.
	protected bool IsRestrictedWearable(ResourceName item)
	{
		return item.Contains("/Characters/") || item.Contains("/Scrim_Scarf/")
			|| item.Contains("/ACE_Facepaint_") || item.Contains("/GC_Facepaint_");
	}

	//------------------------------------------------------------------------------------------------
	protected void AddItem(ResourceName item)
	{
		if (item.IsEmpty() || IsRestrictedWearable(item) || m_aItems.Contains(item))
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
	void Read(ResourceName role, bool rainObserver)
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
					AddIssued(weapon);
			}
			if (kind.IsInherited(BaseLoadoutManagerComponent))
			{
				BaseContainerList slots = component.GetObjectArray("Slots");
				if (!slots)
					continue;
				for (int j; j < slots.Count(); j++)
				{
					ResourceName equipment;
					// Only issued packs qualify. The Back slot also accepts radio equipment.
					if (slots.Get(j).Get("Prefab", equipment) && equipment.Contains("/Equipment/Backpacks/"))
						AddIssued(equipment);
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
						AddIssued(item);
				}
			}
		}
		AddCommonEquipment();
		AddNationalEquipment(role, rainObserver);
		PrintFormat("Domination | Armoury kit %1: %2 items", FilePath.StripPath(role), m_aItems.Count());
	}

	//------------------------------------------------------------------------------------------------
	//! Rebuild restricted categories from the slot policy even if they occur in the initial loadout.
	protected void AddIssued(ResourceName item)
	{
		// Backpack radios can also be packed in inventory. Only grant them explicitly below.
		if (item.EndsWith("/Radio_ANPRC77.et") || item.EndsWith("/Radio_M81_GC_PRC119.et")
			|| item.EndsWith("/Radio_PRC350.et") || item.EndsWith("/Radio_PRC352.et")
			|| item.EndsWith("/Radio_PRC351.et"))
			return;

		if (item.Contains("/Binoculars/") || item.Contains("/Box_556x45_M249_")
			|| item.Contains("/Box_762x51_GPMG_") || item.Contains("/Box_762x51_M60_")
			|| item.Contains("/Handguns/M9/") || item.Contains("/Handguns/HiPower/")
			|| item.Contains("/Magazine_9x19_M9_") || item.Contains("/Magazine_9x19_HiPower_"))
			return;

		AddItem(item);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddCommonEquipment()
	{
		AddItem("{739F928A3FC79817}Prefabs/Items/Equipment/Backpacks/6TP_Jump_Bag.et");
		AddItem("{C47F5D977AC94514}Prefabs/Items/Equipment/Backpacks/6TP_Parachute.et");
		AddItem("{5D694BB6F4A3819B}Prefabs/Weapons/Handguns/Handheld Rocket Flares/Schermuly/Schermuly_Rocket_Flare_Green.et");
		AddItem("{CE4BDC1B0C4C6965}Prefabs/Weapons/Handguns/Handheld Rocket Flares/Schermuly/Schermuly_Rocket_Flare_Orange.et");
		AddItem("{9361BEC03E52E6F8}Prefabs/Weapons/Handguns/Handheld Rocket Flares/Schermuly/Schermuly_Rocket_Flare_White.et");
		AddItem("{62F304402A707F68}Prefabs/Items/Equipment/TacticalLadder/ACE_TacticalLadder.et");
		AddItem("{8554ED3F088BADA6}Prefabs/Items/Equipment/Wirecutters/ACE_Boltcutters.et");
		AddItem("{CBF9B9942E07B6B8}Prefabs/Items/Equipment/Accessories/ZipCuffs/ACE_Captives_ZipCuffs.et");
		AddItem("{33CBDE73AB48172A}Prefabs/Weapons/Explosives/DemoBlock_M112/DemoBlock_M112.et");
		AddItem("{CE0AF733722B3978}Prefabs/Items/Equipment/Detonators/BlastingMachine_M34/BlastingMachine_M34.et");
		AddItem("{9B625CAE6DEE1DAB}Prefabs/Items/Equipment/Tripods/M2/Part_M2_Gun.et");
		AddItem("{6A3EF260029FE220}Prefabs/Items/Equipment/Tripods/M2/Part_M3_Tripod.et");
		AddItem("{C820846B0521423B}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_4AP_1APIT.et");
		AddItem("{50A242E5D9742C62}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_4AP_1Tracer.et");
		AddItem("{CC7F787C3ECF678F}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_4Ball_1Tracer.et");
		AddItem("{25CE9A2A7EAD5B9D}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_AP.et");
		AddItem("{B8921B7BFE8CAEF0}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_Ball.et");
		AddItem("{4068585808DF8DF2}Prefabs/Weapons/Magazines/Box_127x99_M2_100rnd_Tracer.et");
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanDrawBinoculars(string name, bool rainObserver)
	{
		return rainObserver
			|| name == "Character_US_2003_W_SL_P.et"
			|| name == "Character_US_2003_W_TL_P.et"
			|| name == "Character_US_2003_W_RTO_P.et"
			|| name == "Character_US_CrewCommander_P.et"
			|| name == "Character_US_2003_W_MortarCO.et"
			|| name == "Character_CAF_87_1IC.et"
			|| name == "Character_CAF_87_2IC.et"
			|| name == "Character_CAF_87_Signaller.et"
			|| name == "Character_UK_1989_Regulars_SectionCommander.et"
			|| name == "Character_UK_1989_Regulars_Section2IC.et"
			|| name == "Character_UK_1989_Regulars_RTO_P.et";
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPacksAndRadios(string name, bool american, bool british, bool canadian)
	{
		if (american || canadian)
			AddItem("{06B68C58B72EAAC6}Prefabs/Items/Equipment/Backpacks/Backpack_ALICE_Medium.et");
		if (british || canadian)
		{
			AddItem("{816B4F309B3B3D39}Prefabs/Items/Equipment/Backpacks/Rucksack_GS_assembled.et");
			AddItem("{25F3E9A9A45B3C58}Prefabs/Items/Equipment/Backpacks/Backpack_Para_Bergen.et");
		}
		if (american)
			AddItem("{95D4766BBE46F23D}Prefabs/Items/Equipment/Backpacks/Backpack_IIFS_FieldPack.et");
		if (british)
			AddItem("{0960A1A0B891F243}Prefabs/Items/Equipment/Backpacks/Rucksack_P58_Large_Pack.et");

		if (american && name == "Character_US_2003_W_SL_P.et")
			AddItem("{78AD6277BCA654C4}Prefabs/Items/Equipment/Radios/US/Radio_M81_GC_PRC119.et");
		else if (british && name == "Character_UK_1989_Regulars_SectionCommander.et")
			AddItem("{A3E19E754552334B}Prefabs/Items/Equipment/Radios/UK/Radio_PRC351.et");
		else if (canadian && name == "Character_CAF_87_1IC.et")
			AddItem("{9B6B61BB3FE3DFB0}Prefabs/Items/Equipment/Radios/US/Radio_ANPRC77.et");
	}

	//------------------------------------------------------------------------------------------------
	//! Map only the permission checks. Read and cache issued gear by the actual slot prefab.
	protected string GetPermissionName(ResourceName role)
	{
		string name = FilePath.StripPath(role);
		switch (name)
		{
			case "TLP_ChernoDomi_Character_UK_1989_Regulars_SectionCommander_P.et":
				return "Character_UK_1989_Regulars_SectionCommander.et";
			case "TLP_ChernoDomi_Character_UK_1989_Regulars_Section2IC_P.et":
				return "Character_UK_1989_Regulars_Section2IC.et";
			case "TLP_ChernoDomi_Character_UK_1989_Regulars_RTO_P.et":
				return "Character_UK_1989_Regulars_RTO_P.et";
			case "TLP_ChernoDomi_Character_UK_1989_Regulars_Medic_P.et":
				return "Character_UK_1989_Regulars_Medic_P.et";
		}
		return name;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddAntiTankEquipment(string name, bool british, bool canadian)
	{
		switch (name)
		{
			case "Character_US_2003_W_RiflemanLAT_P.et":
			case "TLP_ChernoDomi_Character_UK_1989_Regulars_Rifleman_LAT_P.et":
			case "Character_CAF_87_AT.et":
				break;
			default:
				return;
		}

		// WCS Javelin and LAW66 are issued as complete single-shot launchers.
		int first = m_aItems.Count();
		AddItem("{246737687711A367}Prefabs/Weapons/Launchers/FGM148_Javelin/Launcher_FGM148_Javelin.et");
		AddItem("{AE8BF1F7476AA76D}Prefabs/Weapons/Launchers/MAW_84MM/Launcher_84mm_MAW_Optic.et");
		AddItem("{F2E474689BD7C2E1}Prefabs/Weapons/Ammo/Ammo_Rocket_HEAT_L40.et");
		if (british || canadian)
		{
			AddItem("{E0CFA3FE78FC5190}Prefabs/Weapons/Launchers/M72/Launcher_LAW66_L1A1.et");
			AddItem("{A6ACF0C81DCC2390}Prefabs/Weapons/Launchers/M67/BC_Launcher_M67.et");
			AddItem("{4D44C563104F77BB}Prefabs/Weapons/Ammo/BC_Ammo_Rocket_M37A1.et");
		}
		for (int i = first; i < m_aItems.Count(); i++)
			PrintFormat("Domination | Armoury AT %1 added %2", name, FilePath.StripPath(m_aItems[i]));
	}

	//------------------------------------------------------------------------------------------------
	protected void AddNationalEquipment(ResourceName role, bool rainObserver)
	{
		bool american = role.Contains("/US_Army/") || role.Contains("/RHS_USAF/");
		bool british = role.Contains("/UK_Army/");
		bool canadian = role.Contains("/GC_Canada/");
		if (!american && !british && !canadian)
			return;

		string name = GetPermissionName(role);
		AddAntiTankEquipment(name, british, canadian);
		AddPacksAndRadios(name, american, british, canadian);
		if (american)
		{
			AddItem("{1353C6EAD1DCFE43}Prefabs/Weapons/Handguns/M9/Handgun_M9.et");
			AddItem("{9C05543A503DB80E}Prefabs/Weapons/Magazines/Magazine_9x19_M9_15rnd_Ball.et");
			AddItem("{AAF51CFA75A9CF8B}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_4AP_1Tracer.et");
			AddItem("{4D2C1E8F3A81F894}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_4Ball_1Tracer.et");
			AddItem("{75632A0CA07D3817}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_AP.et");
			AddItem("{982F5BA41A3738CF}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_Ball.et");
			AddItem("{AD8AB93729348C3E}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_Tracer.et");
		}
		else
		{
			AddItem("{D9889FC9DB8C06C0}Prefabs/Weapons/Handguns/HiPower/Handgun_HiPower.et");
			AddItem("{1E7D876C06089E21}Prefabs/Weapons/Magazines/Magazine_9x19_HiPower_13rnd_Ball.et");
			AddItem("{A106689EBCE9FD60}Prefabs/Weapons/Magazines/Magazine_9x19_HiPower_20rnd_Ball.et");
			AddItem("{1C6912B8193EEB8A}Prefabs/Weapons/Magazines/Box_762x51_GPMG_100rnd_1Ball_1Tracer.et");
			AddItem("{D22DF40D07DA4615}Prefabs/Weapons/Magazines/Box_762x51_GPMG_100rnd_4Ball_1Tracer.et");
		}

		if (american || canadian)
		{
			AddItem("{06D722FC2666EB83}Prefabs/Weapons/Magazines/Box_556x45_M249_200rnd_4Ball_1Tracer.et");
			AddItem("{4FCBBDF274FD2157}Prefabs/Weapons/Magazines/Box_556x45_M249_200rnd_Ball.et");
			AddItem("{4EEDDB27C023B8B9}Prefabs/Weapons/Magazines/Box_556x45_M249_200rnd_Tracer.et");
		}

		if (CanDrawBinoculars(name, rainObserver))
		{
			if (british)
				AddItem("{9065E77698E63C1B}Prefabs/Items/Equipment/Binoculars/Binoculars_L12A1_Avimo.et");
			else
				AddItem("{0CF54B9A85D8E0D4}Prefabs/Items/Equipment/Binoculars/Binoculars_M22/Binoculars_M22.et");
		}

		if (name == "Character_US_2003_W_Medic_P.et" || name == "Character_CAF_87_Medic.et"
			|| name == "Character_UK_1989_Regulars_Medic_P.et")
			AddMedicalEquipment(british);

		// Extra belts are available to squadmates, but the guns remain role-specific.
		if (name == "Character_US_2003_W_AR.et")
			AddItem("{403C1BEE8E4AAA53}Prefabs/Weapons/MachineGuns/M240/MG_M240_NoOptics.et");
		else if (name == "Character_UK_1989_Regulars_LSW.et")
			AddItem("{EC30D7419D15FB20}Prefabs/Weapons/MachineGuns/GPMG/MG_GPMG_L7A2_100.et");
		else if (name == "Character_CAF_87_AR.et")
			AddItem("{A78947F2BEBAF83F}Prefabs/Weapons/MachineGuns/GPMG/MG_GPMG_C6A1.et");
	}

	//------------------------------------------------------------------------------------------------
	protected void AddMedicalEquipment(bool british)
	{
		AddItem("{79379D4E43B29B88}Prefabs/Items/Medicine/ChestSeal/ACE_Medical_ChestSeal.et");
		AddItem("{498EBFCE4936F47B}Prefabs/Items/Medicine/KingLT/ACE_Medical_KingLT.et");
		AddItem("{661744F5F88B401C}Prefabs/Items/Medicine/NCDKit/ACE_Medical_NCDKit.et");
		AddItem("{FDFA3EAC0D60C65F}Prefabs/Items/Medicine/OxygenMask/ACE_Medical_OxygenMask.et");
		AddItem("{58CF3AB87C441295}Prefabs/Items/Medicine/AmmoniumCarbonatePackage/ACE_Medical_AmmoniumCarbonatePackage.et");
		AddItem("{5B2FD067D70C1E8F}Prefabs/Items/Medicine/EpinephrineInjection/ACE_Medical_EpinephrineInjection.et");
		AddItem("{D0434D5215B54181}Prefabs/Items/Medicine/MetoprololInjection/ACE_Medical_MetoprololInjection.et");
		AddItem("{02DD34077F51F65E}Prefabs/Items/Medicine/NaloxoneInjection/ACE_Medical_NaloxoneInjection.et");
		AddItem("{9BBA766CD869002C}Prefabs/Items/Medicine/PhenylephrineInjection/ACE_Medical_PhenylephrineInjection.et");
		AddItem("{0D9A5DCF89AE7AA9}Prefabs/Items/Medicine/MorphineInjection_01/MorphineInjection_01.et");
		AddItem("{632CAEF08C102091}Prefabs/Items/Medicine/Splint_01/GC_Splint_01_Base.et");
		if (british)
		{
			AddItem("{0BE70BD35E5EF6DA}Prefabs/Items/Equipment/Kits/MedicalKit_01/MedicalKit_01_UK.et");
			AddItem("{E67E7932C86FBB96}Prefabs/Items/Medicine/FieldDressing_UK_01.et");
			AddItem("{57A7222BCD92A59E}Prefabs/Items/Medicine/SalineBag_01/SalineBag_UK_01.et");
			AddItem("{842E93279EA18647}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_UK_01.et");
		}
		else
		{
			AddItem("{AE578EEA4244D41F}Prefabs/Items/Equipment/Kits/MedicalKit_01/MedicalKit_01_US.et");
			AddItem("{A81F501D3EF6F38E}Prefabs/Items/Medicine/FieldDressing_01/FieldDressing_US_01.et");
			AddItem("{00E36F41CA310E2A}Prefabs/Items/Medicine/SalineBag_01/SalineBag_US_01.et");
			AddItem("{D70216B1B2889129}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_US_01.et");
		}
	}
}

[ComponentEditorProps(category: "GameScripted/Domination")]
class TLP_ArmouryComponentClass : ScriptComponentClass
{
}

class TLP_ArmouryComponent : ScriptComponent
{
	protected ref map<string, ref TLP_ArmouryKit> m_mKits = new map<string, ref TLP_ArmouryKit>();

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
		string key = role;
		bool rainObserver = false;
		if (role.EndsWith("/Character_US_2003_D_FO.et"))
		{
			IEntity rain = GetGame().GetWorld().FindEntityByName("Players_ArtySquad");
			if (rain && slot.GetGroupRplId().IsValid() && slot.GetGroupRplId() == Replication.FindItemId(rain))
			{
				rainObserver = true;
				key += "#Rain";
			}
		}
		TLP_ArmouryKit kit = m_mKits.Get(key);
		if (!kit)
		{
			kit = new TLP_ArmouryKit();
			kit.Read(role, rainObserver);
			m_mKits.Set(key, kit);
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

//! The stock supply UI creates the handle by the controller component's exact runtime type.
typedef SCR_ResourceSystemSubscriptionHandle<TLP_ArmouryRequests> TLP_ArmouryRequestsSubscriptionHandle;

//! Only the mission controller uses this component. Leave ordinary storage and field pickups alone.
class TLP_ArmouryRequests : SCR_ResourcePlayerControllerInventoryComponent
{
	protected static const ResourceName ARTY_BOX = "{6EDAC82F356D1300}worlds/TheLocalPub/Domination_Chernarus/Prefabs/DomArtyBox.et";

	//------------------------------------------------------------------------------------------------
	protected bool IsArtillerySource(SCR_ResourceComponent source)
	{
		return source && source.GetOwner() && source.GetOwner().GetPrefabData() && source.GetOwner().GetPrefabData().GetPrefabName() == ARTY_BOX;
	}

	//------------------------------------------------------------------------------------------------
	//! Use the box's own list and balance even when the faction catalogue also contains this item.
	protected void IssueArtilleryItem(SCR_ResourceComponent source, RplId storageId, ResourceName requested)
	{
		PlayerController player = PlayerController.Cast(GetOwner());
		if (!player || !storageId.IsValid())
			return;

		SCR_ChimeraCharacter user = SCR_ChimeraCharacter.Cast(player.GetControlledEntity());
		if (!TLP_CrewAccess.Qualified(user, TLP_CrewAccess.ARTY))
			return;

		IEntity owner = source.GetOwner();
		if (!user || user.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE || vector.Distance(user.GetOrigin(), owner.GetOrigin()) > 3)
			return;

		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(user.GetCharacterController().GetInventoryStorageManager());
		BaseInventoryStorageComponent destination = BaseInventoryStorageComponent.Cast(Replication.FindItem(storageId));
		if (!inventory || !destination || !inventory.ValidateItemRequest(owner))
			return;

		array<BaseInventoryStorageComponent> ownedStorages = {};
		inventory.GetStorages(ownedStorages);
		if (!ownedStorages.Contains(destination))
			return;

		SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.FindArsenalComponent(owner);
		SCR_ResourceContainer stock = source.GetContainer(EResourceType.SUPPLIES);
		array<SCR_ArsenalItem> items = {};
		if (!stock || !arsenal || !arsenal.IsArsenalEnabled() || !arsenal.GetFilteredOverwriteArsenalItems(items))
			return;

		foreach (SCR_ArsenalItem item : items)
		{
			if (!item || item.GetItemResourceName() != requested)
				continue;

			int cost = item.GetSupplyCost(arsenal.GetSupplyCostType());
			float balance = stock.GetResourceValue();
			if (cost <= 0 || balance < cost || !stock.SetResourceValue(balance - cost))
				return;

			if (!inventory.TrySpawnPrefabToStorage(requested, destination, cb: new SCR_PrefabSpawnCallback(destination)))
				stock.SetResourceValue(balance);
			else
				PrintFormat("Domination | Arty_box %1 cost=%2 remaining=%3", requested, cost, stock.GetResourceValue());

			source.Replicate();
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void RpcAsk_ArsenalRequestItem_(RplId resourceComponentRplId, RplId storageComponentRplId, ResourceName resourceNameItem, EResourceType resourceType)
	{
		SCR_ResourceComponent source = SCR_ResourceComponent.Cast(Replication.FindItem(resourceComponentRplId));
		if (!source)
			return;

		if (IsArtillerySource(source))
		{
			if (resourceType == EResourceType.SUPPLIES)
				IssueArtilleryItem(source, storageComponentRplId, resourceNameItem);
			return;
		}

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

	//------------------------------------------------------------------------------------------------
	//! Artillery points cannot be topped up or withdrawn via inventory transfers.
	override protected void RpcAsk_MergeContainerWithContainerPartial_(RplId rplIdFrom, RplId rplIdTo, EResourceType resourceType, float requestedResources)
	{
		if (IsArtillerySource(SCR_ResourceComponent.Cast(Replication.FindItem(rplIdFrom))) || IsArtillerySource(SCR_ResourceComponent.Cast(Replication.FindItem(rplIdTo))))
			return;

		super.RpcAsk_MergeContainerWithContainerPartial_(rplIdFrom, rplIdTo, resourceType, requestedResources);
	}

	//------------------------------------------------------------------------------------------------
	override protected void RpcAsk_CreatePhysicalContainerWithContainer_(RplId resourceComponentRplId, RplId inventoryManagerRplId, RplId storageComponentRplId, EResourceType resourceType, float requestedResources)
	{
		if (IsArtillerySource(SCR_ResourceComponent.Cast(Replication.FindItem(resourceComponentRplId))))
			return;

		super.RpcAsk_CreatePhysicalContainerWithContainer_(resourceComponentRplId, inventoryManagerRplId, storageComponentRplId, resourceType, requestedResources);
	}
}
