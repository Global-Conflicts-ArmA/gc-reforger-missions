[ComponentEditorProps(category: "Westbound")]
class RZ_WestboundSupplyComponentClass : ScriptComponentClass {}
class RZ_WestboundSupplyComponent : ScriptComponent
{
 [Attribute("0")]
 protected bool m_bSniper;

 override void OnPostInit(IEntity owner)
 {
  super.OnPostInit(owner);
  if (GetGame().InPlayMode() && Replication.IsServer())
   GetGame().GetCallqueue().CallLater(Equip, 1500, false);
 }

 protected void Equip()
 {
  IEntity owner = GetOwner();
  if (!owner) return;
  InventoryStorageManagerComponent inv = InventoryStorageManagerComponent.Cast(owner.FindComponent(InventoryStorageManagerComponent));
  if (!inv)
  {
   PrintFormat("WB supply no manager %1",owner.GetName());
   return;
  }
  ResourceName drum = "{D0EA2CB85EF196E4}Prefabs/Weapons/Magazines/MG34/Drum_792x57_MG34_50rnd_4Ball_1Tracer.et";
  if (Vehicle.Cast(owner))
  {
   // The two HQ cars carry their spare drums in their placed storage slots.
   array<IEntity> cargo = {};
   inv.GetItems(cargo);
   int spare;
   foreach (IEntity entry : cargo)
   {
    if (entry && entry.GetPrefabData() && entry.GetPrefabData().GetPrefabName() == drum)
     spare++;
   }
   array<BaseMagazineComponent> seen = {};
   int loaded = MountedRounds(owner, seen);
   // Count each magazine once, even when multiple muzzles share it.
   int goal = 4000;
   if (owner.GetName() == "WBHQTechnical2") goal = 3050;
   if (owner.GetName() == "WBHQTechnical" || owner.GetName() == "WBHQTechnical2")
   {
    BaseInventoryStorageComponent car = BaseInventoryStorageComponent.Cast(owner.FindComponent(SCR_UniversalInventoryStorageComponent));
    if (car && loaded == 50 && spare*50+loaded == goal-50)
    {
     if (inv.TrySpawnPrefabToStorage(drum,car)) spare++;
    }
   }
   PrintFormat("WB car %1 drums %2 loaded %3",owner.GetName(),spare,loaded);
   return;
  }
  if (!SCR_ChimeraCharacter.Cast(owner))
  {
   BaseInventoryStorageComponent box = BaseInventoryStorageComponent.Cast(owner.FindComponent(SCR_UniversalInventoryStorageComponent));
   if (!box) return;
   array<BaseInventoryStorageComponent> linked = {};
   inv.GetStorages(linked);
   if (!linked.Contains(box)) inv.AddStorage(box);
   Stock(inv, box, "{15F0473A1454A801}Prefabs/Weapons/Launchers/Panzerfaust/Launcher_Panzerfaust60.et", 2);
   Stock(inv, box, "{0D9A5DCF89AE7AA9}Prefabs/Items/Medicine/MorphineInjection_01/MorphineInjection_01.et", 4);
   Stock(inv, box, "{5B2FD067D70C1E8F}Prefabs/Items/Medicine/EpinephrineInjection/ACE_Medical_EpinephrineInjection.et", 4);
   Stock(inv, box, drum, 16);
   Stock(inv, box, "{059A75CBD85137B0}Prefabs/Weapons/Magazines/Kar98k/Clip_792x57_Kar98k_5rnd_Ball_sP.et", 48);
   Stock(inv, box, "{1946CD4A12B3FC3B}Prefabs/Weapons/Magazines/Gewehr43/Magazine_792x57_Gewehr43_10rnd_Ball_sP.et", 8);
   Stock(inv, box, "{20E4A0615C0ABC16}Prefabs/Weapons/Magazines/MP38/Magazine_9x19_MP38_32rnd.et", 10);
   Stock(inv, box, "{98B2277F51D41062}Prefabs/Weapons/Magazines/P38/Magazine_9x19_P38_8rnd_Ball_sE.et", 4);
   Stock(inv, box, "{483FB766D038C15B}Prefabs/Weapons/Magazines/STG44/Magazine_792x33_STG44_30rnd_Ball_SmE.et", 8);
   Stock(inv, box, "{6D4D4C91CDC5D021}Prefabs/Weapons/Magazines/MG34/Belt_792x57_MG34_100rnd_4Ball_1Tracer.et", 6);
   Stock(inv, box, "{4CA69D103DC7B2E2}Prefabs/Weapons/Magazines/MG34/Box_792x57_MG34_300rnd_4Ball_1Tracer.et", 2);
   Stock(inv, box, "{497BEFA61452A6B5}Prefabs/Weapons/Magazines/M1_Carbine/Magazine_762x33_M1_Carbine_15rnd_Ball_M1.et", 8);
   Stock(inv, box, "{C13716F9532136B8}Prefabs/Weapons/Grenades/M24_Stielhandgranate/Grenade_M24.et", 8);
   Stock(inv, box, "{BE26CD5EB5FF1374}Prefabs/Weapons/Grenades/M39_Eihandgranate/Grenade_M39.et", 4);
   Stock(inv, box, "{25FEB029453493DA}Prefabs/Weapons/Grenades/M39_Nebelhandgranate/Smoke_M39.et", 4);
   Stock(inv, box, "{882C6D916E53AADD}Prefabs/Weapons/Ammo/Rifle_Grenades/Ammo_Grenade_HE_GSprng30.et", 4);
   Stock(inv, box, "{7E7AF588B3FF82FF}Prefabs/Weapons/Ammo/Rifle_Grenades/Ammo_Grenade_HEAT_GGP40.et", 2);
   array<IEntity> contents = {};
   box.GetAll(contents, false);
   int launchers = 0;
   int morphine = 0;
   int epi = 0;
   foreach (IEntity supply : contents)
   {
    if (!supply || !supply.GetPrefabData()) continue;
    string supplyPath = supply.GetPrefabData().GetPrefabName();
    if (supplyPath.Contains("MorphineInjection_01.et")) morphine++;
    if (supplyPath.Contains("ACE_Medical_EpinephrineInjection.et")) epi++;
    if (supplyPath.Contains("Launcher_Panzerfaust60.et"))
     launchers++;
   }
   PrintFormat("WB supply %1 items %2 Panzerfaust60 %3 morphine %4 epi %5",owner.GetName(),contents.Count(),launchers,morphine,epi);
   return;
  }

  array<BaseInventoryStorageComponent> stores = {};
  inv.GetStorages(stores, EStoragePurpose.PURPOSE_DEPOSIT);
  int clips = 0;
  int seals = 0;
  int kits = 0;
  int medicEpi = 0;
  int tourniquets = 0;
  bool binoculars = false;
  array<IEntity> seen = {};
  foreach (BaseInventoryStorageComponent store : stores)
  {
   array<IEntity> gear = {};
   store.GetAll(gear, false);
   foreach (IEntity item : gear)
   {
    if (!item || !item.GetPrefabData() || seen.Contains(item)) continue;
    seen.Insert(item);
    string path = item.GetPrefabData().GetPrefabName();
    if (path.Contains("Clip_792x57_Kar98k")) clips++;
    if (path.Contains("ACE_Medical_ChestSeal.et")) seals++;
    if (path.Contains("ACE_Medical_NCDKit.et")) kits++;
    if (path.Contains("ACE_Medical_EpinephrineInjection.et")) medicEpi++;
    if (path.Contains("Tourniquet_")) tourniquets++;
    if (path.Contains("Binoculars_")) binoculars = true;
   }
  }
  if (!m_bSniper && owner.GetPrefabData() && owner.GetPrefabData().GetPrefabName().Contains("/WBMedic.et"))
  {
   Stock(inv, null, "{79379D4E43B29B88}Prefabs/Items/Medicine/ChestSeal/ACE_Medical_ChestSeal.et", 4 - seals);
   Stock(inv, null, "{661744F5F88B401C}Prefabs/Items/Medicine/NCDKit/ACE_Medical_NCDKit.et", 2 - kits);
   Stock(inv, null, "{5B2FD067D70C1E8F}Prefabs/Items/Medicine/EpinephrineInjection/ACE_Medical_EpinephrineInjection.et", 6 - medicEpi);
   Stock(inv, null, "{D70216B1B2889129}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_US_01.et", 6 - tourniquets);
  }
  if (m_bSniper && !binoculars)
   Stock(inv, null, "{30D6485A99328588}Prefabs/Items/Equipment/Binoculars/Binoculars_Dienatglas_6x30/Binoculars_Dienatglas_6x30.et", 1);
  Stock(inv, null, "{059A75CBD85137B0}Prefabs/Weapons/Magazines/Kar98k/Clip_792x57_Kar98k_5rnd_Ball_sP.et", 8 - clips);
 }

 protected int MountedRounds(IEntity part, array<BaseMagazineComponent> seen)
 {
  int total;
  BaseWeaponComponent weapon = BaseWeaponComponent.Cast(part.FindComponent(BaseWeaponComponent));
  if (weapon)
  {
   array<BaseMuzzleComponent> muzzles = {};
   weapon.GetMuzzlesList(muzzles);
   foreach (BaseMuzzleComponent muzzle : muzzles)
    if (muzzle && muzzle.GetMagazine()) total += muzzle.GetMagazine().GetAmmoCount();
  }
  for (IEntity child = part.GetChildren(); child; child = child.GetSibling()) total += MountedRounds(child, seen);
  return total;
 }

 protected void Stock(InventoryStorageManagerComponent inv, BaseInventoryStorageComponent storage, ResourceName prefab, int amount)
 {
  for (int i = 0; i < amount; i++)
  {
   if (inv.TrySpawnPrefabToStorage(prefab, storage)) continue;
   PrintFormat("WB supply failed %1 %2 after %3",GetOwner().GetName(),prefab,i);
   break;
  }
 }
}
