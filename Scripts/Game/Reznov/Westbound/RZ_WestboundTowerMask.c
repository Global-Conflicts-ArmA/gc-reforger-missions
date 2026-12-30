[EntityEditorProps(category: "Westbound")]
class RZ_WestboundTowerMaskClass : GenericEntityClass {}
class RZ_WestboundTowerMask : GenericEntity
{
 void RZ_WestboundTowerMask(IEntitySource src, IEntity parent)
 {
  SetEventMask(EntityEvent.INIT);
 }
#ifdef WORKBENCH
 override void _WB_OnInit(inout vector mat[4], IEntitySource src)
 {
  thread PreviewMask();
 }
 protected void PreviewMask()
 {
  Sleep(1900);
  if (GetWorld() && !GetGame().InPlayMode()) FindTower();
 }
#endif
 override protected void EOnInit(IEntity owner)
 {
  GetGame().GetCallqueue().CallLater(FindTower, 1000, false);
 }
 void FindTower()
 {
  BaseWorld world = GetWorld();
  vector pos = "5586.234 0 6386.784";
  pos[1] = world.GetSurfaceY(pos[0],pos[2]);
  PrintFormat("WBMask checking %1", pos);
  world.QueryEntitiesBySphere(pos, 40, Mask, null, EQueryEntitiesFlags.ALL);
  m_Masked = 0;
  world.QueryEntitiesBySphere("5748 134 5895",30,OpenPanzerLane,null,EQueryEntitiesFlags.ALL);
  PrintFormat("WBPanzer gaps %1 of %2",m_Masked,m_PanzerGaps.Count());
  m_Masked = 0;
  world.QueryEntitiesBySphere("5860 110 6475",210,HideWallTree,null,EQueryEntitiesFlags.ALL);
  world.QueryEntitiesBySphere("6160 130 6390",125,HideWallTree,null,EQueryEntitiesFlags.ALL);
  PrintFormat("WBWallMask hidden %1 of %2 trees",m_Masked,m_WallTrees.Count());
  m_Masked = 0;
  world.QueryEntitiesBySphere("5840 125 6190",565,HideRoadTree,null,EQueryEntitiesFlags.ALL);
  PrintFormat("WBRoadMask hidden %1 additional trees",m_Masked);
 }
 // Westbound only. Clear two short sections of the continuous southern field wall.
 protected ref array<vector> m_PanzerGaps = {
  "5730.10 0 5899.20","5733.67 0 5898.57","5737.44 0 5897.91",
  "5762.93 0 5891.98","5766.31 0 5890.67"
 };
 protected bool OpenPanzerLane(IEntity obj)
 {
  if (!obj.GetPrefabData() || !obj.GetPrefabData().GetPrefabName().Contains("/StoneWall_02_4m_")) return true;
  foreach (vector section : m_PanzerGaps)
  {
   if (vector.DistanceXZ(obj.GetOrigin(),section)>0.25) continue;
   ClearTrunk(obj);
   break;
  }
  return true;
 }
 protected int m_Masked;
 // Surveyed trunk centres only. Keep the stonework, stumps and adjacent woodland.
 protected ref array<vector> m_WallTrees = {
  "5791.51 0 6532.60",
  "5812.71 0 6574.92",
  "5842.24 0 6640.83",
  "5847.45 0 6314.72",
  "5852.59 0 6642.21",
  "5857.01 0 6641.02",
  "5858.56 0 6636.91",
  "5863.50 0 6316.78",
  "5871.22 0 6325.85",
  "5874.26 0 6630.60",
  "5874.83 0 6637.90",
  "5878.04 0 6326.37",
  "5880.08 0 6630.43",
  "5881.57 0 6633.93",
  "5883.78 0 6635.88",
  "5883.99 0 6631.08",
  "5884.63 0 6329.53",
  "5885.69 0 6632.82",
  "5886.18 0 6628.72",
  "5886.87 0 6634.94",
  "5893.03 0 6628.35",
  "5893.17 0 6334.41",
  "5893.43 0 6601.72",
  "5893.50 0 6621.51",
  "5895.91 0 6585.52",
  "5897.18 0 6572.17",
  "5897.29 0 6612.51",
  "5898.48 0 6559.58",
  "5899.00 0 6561.43",
  "5900.33 0 6570.86",
  "5900.38 0 6548.19",
  "5900.41 0 6544.55",
  "5900.62 0 6337.46",
  "5904.13 0 6524.10",
  "5905.62 0 6533.33",
  "5908.20 0 6511.65",
  "5911.45 0 6500.21",
  "5912.23 0 6492.37",
  "5913.17 0 6488.39",
  "5914.70 0 6484.18",
  "5916.45 0 6475.07",
  "5919.35 0 6460.43",
  "5920.79 0 6447.81",
  "5921.91 0 6349.62",
  "5922.24 0 6443.38",
  "5922.88 0 6428.28",
  "5924.25 0 6435.49",
  "5925.21 0 6415.33",
  "5927.45 0 6401.52",
  "5927.45 0 6405.71",
  "5928.71 0 6385.65",
  "5929.47 0 6377.92",
  "5930.81 0 6369.77",
  "5931.67 0 6356.41",
  "5931.97 0 6360.08",
  // Only trunks within the six T-34 lanes.
  "6127.83 0 6451.75",
  "6133.4 0 6447.91",
  "6139.96 0 6447.38",
  "6146.59 0 6366.72",
  "6148.97 0 6367.21",
  "6162.95 0 6410.15",
  "6165.79 0 6387.56",
  "6170.55 0 6364.73",
  "6172.56 0 6362.75",
  "6176.72 0 6363.73",
  "6180.59 0 6362.92",
  "6186.22 0 6329.02",
  "6186.46 0 6330.39",
  "6189.27 0 6329.49"
 };
 protected bool HideWallTree(IEntity obj)
 {
  if (!obj.GetPrefabData()) return true;
  string path = obj.GetPrefabData().GetPrefabName();
  path.ToLower();
  if (!path.Contains("/trees/t_")) return true;
  vector pos = obj.GetOrigin();
  foreach (vector trunk : m_WallTrees)
  {
   if (vector.DistanceXZ(pos,trunk) > 0.25) continue;
   ClearTrunk(obj);
   break;
  }
  return true;
 }
 protected void ClearTrunk(IEntity obj)
 {
   obj.ClearFlags(EntityFlags.VISIBLE | EntityFlags.TRACEABLE,true);
   Physics body = obj.GetPhysics();
   if (body)
   {
    for (int i=0; i<body.GetNumGeoms(); i++)
     body.SetGeomInteractionLayer(i,0);
    body.UpdateGeometries(0,0);
   }
   if (!(obj.GetFlags() & EntityFlags.VISIBLE)) m_Masked++;
 }
 // Keep the woods beyond the field, the T-34 cover and the northern approach.
 // Belleau survey: 15 additional trunks plus 3 in existing clearances (18 of 33).
 protected ref array<vector> m_BelleauTrees = {
  "5535.53 0 6493.38",
  "5543.32 0 6298.44",
  "5544.18 0 6450.79",
  "5556.09 0 6449.04",
  "5561.17 0 6446.71",
  "5567.54 0 6291.71",
  "5571.06 0 6329.87",
  "5581.42 0 6376.27",
  "5583.58 0 6286.49",
  "5589.31 0 6400.04",
  "5591.84 0 6504.16",
  "5600.87 0 6606.96",
  "5603.47 0 6495.73",
  "5638.95 0 6270.6",
  "5648.31 0 6271.15"
 };
 protected bool HideRoadTree(IEntity obj)
 {
  vector pos = obj.GetOrigin();
  float x = pos[0];
  float z = pos[2];
  bool town = x >= 5530 && x <= 5800 && z >= 6270 && z <= 6610;
  bool field = x >= 5735 && x <= 5938 && z >= 6180 && z <= 6580;
  bool eastRoad = x >= 5690 && x <= 6200 && Math.AbsFloat(z - (6265 - (x - 5706)*0.413)) <= 27;
  bool fork = z >= 6040 && z <= 6260 && Math.AbsFloat(x - (5752 + (6250 - z)*0.57)) <= 30;
  bool south = z >= 5910 && z <= 6280 && Math.AbsFloat(x - (5706 + (z - 6262)*0.156)) <= 22;
  bool lodge = z >= 5760 && z < 5910 && Math.AbsFloat(x - (5651 + (5910 - z)*0.09)) <= 19;
  // Lodge field survey. The rock ring is centred on 6005/6028.
  bool ring = vector.DistanceXZ(pos,"6005 0 6028") <= 16;
  bool dirt = z >= 5775 && z <= 6050 && Math.AbsFloat(x - (5900 + (6000-z)*0.61)) <= 23;
  bool msr = x >= 6150 && x <= 6360 && Math.AbsFloat(z - (6265 - (x-5706)*0.413)) <= 28;
  if (town && !(field || eastRoad || south))
  {
   bool selected = false;
   foreach (vector trunk : m_BelleauTrees)
   {
    if (vector.DistanceXZ(pos,trunk)>0.12) continue;
    selected = true;
    break;
   }
   if (!selected) return true;
  }
  if (!(town || field || eastRoad || fork || south || lodge || ring || dirt || msr)) return true;
  if (!obj.GetPrefabData() || !(obj.GetFlags() & EntityFlags.VISIBLE)) return true;
  string path = obj.GetPrefabData().GetPrefabName();
  path.ToLower();
  if (path.Contains("/trees/t_")) ClearTrunk(obj);
  return true;
 }
 protected bool Mask(IEntity obj)
 {
  if (!obj.GetPrefabData() || vector.DistanceXZ(obj.GetOrigin(), "5586.234 0 6386.784") > 1) return true;
  string path = obj.GetPrefabData().GetPrefabName();
  if (!path.Contains("WaterTower_01_base.et")) return true;
  obj.ClearFlags(EntityFlags.VISIBLE | EntityFlags.TRACEABLE, true);
  Physics body = obj.GetPhysics();
  int mask = 0;
  if (body)
  {
   for (int i = 0; i < body.GetNumGeoms(); i++)
    body.SetGeomInteractionLayer(i, 0);
   body.UpdateGeometries(0, 0);
   for (int j = 0; j < body.GetNumGeoms(); j++)
    mask |= body.GetGeomInteractionLayer(j);
   if (mask != 0)
   {
    body.Destroy();
    if (!obj.GetPhysics()) mask = 0;
   }
  }
  PrintFormat("WBMask tower %1 visible %2 collision %3", obj.GetOrigin(), obj.GetFlags() & EntityFlags.VISIBLE, mask);
  return false;
 }
}
