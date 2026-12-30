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
   GetGame().GetCallqueue().CallLater(VerifyLoad,4500,false);
   GetGame().GetCallqueue().CallLater(InitializeGuns,500,false);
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

 // Only adjust the two factory magazines once. Never cap player reloads.
 protected bool m_FrontSet;
 protected bool m_RearSet;
 protected int m_Attempts;

 protected void VerifyLoad()
 {
  IEntity vehicle = GetOwner();
  if (!vehicle) return;
  InventoryStorageManagerComponent inv = InventoryStorageManagerComponent.Cast(vehicle.FindComponent(InventoryStorageManagerComponent));
  BaseVehicleControllerComponent engine = BaseVehicleControllerComponent.Cast(vehicle.FindComponent(BaseVehicleControllerComponent));
  FuelManagerComponent fuel = FuelManagerComponent.Cast(vehicle.FindComponent(FuelManagerComponent));
  if (engine && fuel) PrintFormat("WB251 startup %1 running %2 fuel %3",engine.GetEngineStartupChance(),engine.IsEngineOn(),fuel.GetTotalFuel());
  if (!inv) return;
  array<IEntity> items = {};
  inv.GetItems(items);
  int boxes, drums, rounds;
  foreach (IEntity item : items)
  {
   if (!item || !item.GetPrefabData()) continue;
   string name = item.GetPrefabData().GetPrefabName();
   if (name.Contains("Box_792x57_MG34")) boxes++;
   else if (name.Contains("Drum_792x57_MG34")) drums++;
   else continue;
   BaseMagazineComponent ammo = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
   if (ammo) rounds += ammo.GetAmmoCount();
  }
  PrintFormat("WB251 inventory boxes %1 drums %2 rounds %3",boxes,drums,rounds);
 }

 protected void InitializeGuns()
 {
  IEntity vehicle = GetOwner();
  if (!vehicle) return;
  SetInitialLoad(vehicle);
  if (m_FrontSet && m_RearSet) return;
  m_Attempts++;
  if (m_Attempts < 8)
   GetGame().GetCallqueue().CallLater(InitializeGuns,500,false);
  else
   PrintFormat("WB251 magazine initialization incomplete: front %1 rear %2",m_FrontSet,m_RearSet);
 }

 protected void SetInitialLoad(IEntity part)
 {
  BaseWeaponComponent weapon = BaseWeaponComponent.Cast(part.FindComponent(BaseWeaponComponent));
  if (weapon && part.GetPrefabData())
  {
   string path = part.GetPrefabData().GetPrefabName();
   bool front = path.Contains("MG_MG34_pintle_BigMag.et");
   bool rear = path.Contains("MG_MG34_pintle_SDKFZ_251_rear.et");
   if ((front && !m_FrontSet) || (rear && !m_RearSet))
   {
    array<BaseMuzzleComponent> muzzles = {};
    weapon.GetMuzzlesList(muzzles);
    foreach (BaseMuzzleComponent muzzle : muzzles)
    {
     if (!muzzle) continue;
     BaseMagazineComponent mag = muzzle.GetMagazine();
     if (!mag) continue;
     int limit = 25;
     if (front) limit = 150;
     if (mag.GetAmmoCount() > limit) mag.SetAmmoCount(limit);
     if (front) m_FrontSet = true;
     else m_RearSet = true;
     PrintFormat("WB251 %1 loaded %2",path,mag.GetAmmoCount());
     break;
    }
   }
  }
  for (IEntity child = part.GetChildren(); child; child = child.GetSibling()) SetInitialLoad(child);
 }
}
