[ComponentEditorProps(category: "Westbound")]
class RZ_WBDisabledPanzerComponentClass : ScriptComponentClass {}
class RZ_WBDisabledPanzerComponent : ScriptComponent
{
 override void OnPostInit(IEntity owner)
 {
  super.OnPostInit(owner);
  if (!GetGame().InPlayMode()) return;
  GetGame().GetCallqueue().CallLater(KeepDisabled,100,true);
  if (Replication.IsServer())
  {
   DrainFuel(owner);
   GetGame().GetCallqueue().CallLater(Unload,1200,false);
   GetGame().GetCallqueue().CallLater(Unload,4200,false);
  }
 }

 protected void DrainFuel(IEntity tank)
 {
  FuelManagerComponent fuel = FuelManagerComponent.Cast(tank.FindComponent(FuelManagerComponent));
  if (!fuel || fuel.GetTotalFuel() <= 0) return;
  array<BaseFuelNode> nodes = {};
  fuel.GetFuelNodesList(nodes);
  foreach (BaseFuelNode node : nodes)
   if (node && node.GetFuel() > 0) node.SetFuel(0);
 }

 protected void KeepDisabled()
 {
  IEntity tank = GetOwner();
  if (!tank) return;
  BaseVehicleControllerComponent engine = BaseVehicleControllerComponent.Cast(tank.FindComponent(BaseVehicleControllerComponent));
  if (Replication.IsServer()) DrainFuel(tank);
  if (!engine) return;
  if (engine.GetEngineStartupChance() != 0) engine.SetEngineStartupChance(0);
  if (engine.IsEngineOn()) engine.ForceStopEngine();
 }

 protected void Unload()
 {
  IEntity tank = GetOwner();
  if (!tank) return;
  BaseVehicleControllerComponent engine = BaseVehicleControllerComponent.Cast(tank.FindComponent(BaseVehicleControllerComponent));
  FuelManagerComponent fuel = FuelManagerComponent.Cast(tank.FindComponent(FuelManagerComponent));
  if (fuel) PrintFormat("WBDisabled fuel %1",fuel.GetTotalFuel());
  if (engine) PrintFormat("WBDisabled startup %1 running %2 position %3",engine.GetEngineStartupChance(),engine.IsEngineOn(),tank.GetOrigin());
  InventoryStorageManagerComponent inv = InventoryStorageManagerComponent.Cast(tank.FindComponent(InventoryStorageManagerComponent));
  if (!inv) return;
  array<IEntity> items = {};
  inv.GetItems(items);
  int drums, belts, shells, removed;
  foreach (IEntity item : items)
  {
   if (!item || !item.GetPrefabData()) continue;
   string path = item.GetPrefabData().GetPrefabName();
   if (path.Contains("Drum_792x57_MG34")) drums++;
   if (path.Contains("Belt_792x57_MG34")) belts++;
   if (!path.Contains("Ammo_75x243/")) continue;
   shells++;
   if (inv.TryDeleteItem(item)) removed++;
  }
  PrintFormat("WBDisabled shells %1 removed %2 drums %3 belts %4",shells,removed,drums,belts);
  CheckWeapon(tank);
 }

 protected void CheckWeapon(IEntity part)
 {
  BaseWeaponComponent weapon = BaseWeaponComponent.Cast(part.FindComponent(BaseWeaponComponent));
  if (weapon && part.GetPrefabData())
  {
   string path = part.GetPrefabData().GetPrefabName();
   array<BaseMuzzleComponent> muzzles = {};
   weapon.GetMuzzlesList(muzzles);
   foreach (BaseMuzzleComponent muzzle : muzzles)
   {
    if (!muzzle) continue;
    if (path.Contains("WBKwK37_L24.et"))
    {
     BaseMagazineComponent mag = muzzle.GetMagazine();
     if (mag) mag.SetAmmoCount(0);
     for (int i = 0; i < muzzle.GetBarrelsCount(); i++)
      if (muzzle.IsBarrelChambered(i)) muzzle.ClearChamber(i);
    }
    PrintFormat("WBDisabled weapon %1 ammo %2 chamber %3",path,muzzle.GetAmmoCount(),muzzle.IsCurrentBarrelChambered());
   }
  }
  for (IEntity child = part.GetChildren(); child; child = child.GetSibling()) CheckWeapon(child);
 }
}
