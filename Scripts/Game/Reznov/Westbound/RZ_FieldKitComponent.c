[ComponentEditorProps(category: "Westbound")]
class RZ_FieldKitComponentClass : ScriptComponentClass {}
class RZ_FieldKitComponent : ScriptComponent
{
 override void OnPostInit(IEntity owner)
 {
  super.OnPostInit(owner);
  if (GetGame().InPlayMode() && Replication.IsServer())
   GetGame().GetCallqueue().CallLater(CheckKit, 1500, false, true);
 }

 protected string PathOf(IEntity obj)
 {
  if (!obj || !obj.GetPrefabData()) return "";
  return obj.GetPrefabData().GetPrefabName();
 }

 protected void CheckKit(bool fill)
 {
  IEntity soldier = GetOwner();
  if (!soldier) return;
  InventoryStorageManagerComponent inv = InventoryStorageManagerComponent.Cast(soldier.FindComponent(InventoryStorageManagerComponent));
  if (!inv) return;
  array<BaseInventoryStorageComponent> stores = {};
  inv.GetStorages(stores, EStoragePurpose.PURPOSE_DEPOSIT);
  BaseInventoryStorageComponent bag;
  array<IEntity> seen = {};
  bool test = GetGame().GetWorld().FindEntityByName("KitMode") != null;
  foreach (BaseInventoryStorageComponent store : stores)
  {
   string container = PathOf(store.GetOwner());
   if (container.Contains("Backpack_Veshmeshok.et")) bag = store;
   array<IEntity> contents = {};
   store.GetAll(contents, false);
   if (test) PrintFormat("RZKIT storage %1 items %2", container, contents.Count());
   foreach (IEntity item : contents)
   {
    if (!item || seen.Contains(item)) continue;
    seen.Insert(item);
    if (test) PrintFormat("RZKIT %1 in %2", PathOf(item), container);
   }
  }
  if (!fill) return;
  if (bag)
  {
   Ensure(inv, bag, seen, "{A74B9F3DE361AB05}worlds/Reznov/Westbound/PackedMPL50.et", 1);
   Ensure(inv, bag, seen, "{4198718E0E2A3A83}Prefabs/Weapons/Magazines/PPSh41/BC_Magazine_762x25_PPSh41_71rnd_Drum.et", 2);
   Ensure(inv, bag, seen, "{645C73791ECA1698}Prefabs/Weapons/Grenades/Grenade_RGD5.et", 1);
   Ensure(inv, bag, seen, "{77EAE5E07DC4678A}Prefabs/Weapons/Grenades/Smoke_RDG2.et", 1);
  }
  if (test) GetGame().GetCallqueue().CallLater(CheckKit, 1600, false, false);
 }

 protected void Ensure(InventoryStorageManagerComponent inv, BaseInventoryStorageComponent bag, array<IEntity> items, ResourceName prefab, int needed)
 {
  foreach (IEntity item : items)
   if (PathOf(item) == prefab) needed--;
  for (int i = 0; i < needed; i++)
  {
   bool ok = inv.TrySpawnPrefabToStorage(prefab, bag);
   PrintFormat("RZKIT added %1 %2", prefab, ok);
  }
 }
}
