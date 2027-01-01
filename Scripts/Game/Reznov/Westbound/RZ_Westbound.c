[BaseContainerProps()]
class RZ_Westbound : GC_MissionScript
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Russian infantry", "et")]
	ResourceName m_sInfantry;
	[Attribute("", UIWidgets.ResourceNamePicker, "Escort", "et")]
	ResourceName m_sEscort;
	[Attribute("", UIWidgets.ResourceNamePicker, "Transport", "et")]
	ResourceName m_sTransport;
	[Attribute("", UIWidgets.ResourceNamePicker, "Driver", "et")]
	ResourceName m_sCrew;

	[Attribute("", UIWidgets.ResourceNamePicker, "Wave resource", "et")]
	ResourceName m_sTeam4;
	[Attribute("", UIWidgets.ResourceNamePicker, "Wave resource", "et")]
	ResourceName m_sTeam5;
	[Attribute("", UIWidgets.ResourceNamePicker, "Wave resource", "et")]
	ResourceName m_sTeam6;
	[Attribute("", UIWidgets.ResourceNamePicker, "Wave resource", "et")]
	ResourceName m_sTeam7;
	[Attribute("", UIWidgets.ResourceNamePicker, "Wave resource", "et")]
	ResourceName m_sScout;
	[Attribute("", UIWidgets.ResourceNamePicker, "Wave resource", "et")]
	ResourceName m_sSoviet;
	[Attribute("", UIWidgets.ResourceNamePicker, "Opening flyover", "et")]
 ResourceName m_sStuka;
 protected ref RZ_WestboundFlight m_Flight;
 protected ref RZ_WestboundFlight m_Loss;
 protected ref RZ_WestboundFlight m_Duel;
 protected static const int SOUTH_GROUPS = 5;
 protected int m_LodgeDue;
 protected ref array<int> m_WaveTimes = {300,480,660,960,1140,1320,1500};
 // Same schedule in Workbench and live play, measured from game start.
 protected static const int EXTRACTION_DEADLINE = 55 * 60;
 protected static const int WITHDRAWAL_START = 30 * 60;
 protected static const int CONVOY_START_SECONDS = WITHDRAWAL_START - 90;
 protected static const int SOUTH_WAVES = 4;
 protected int m_SouthStarted;


 protected ref RZ_WestboundFlight m_Raid;
 static RZ_Westbound s_Active;
	GC_LobbyManager m_Manager;
	int m_iResult;
	bool m_bReleased;
	bool m_bTruckAtMSR;
	bool m_bColumnFinished;
	protected IEntity m_Entry;
	protected bool m_bOpeningFired;
 protected int m_iEdgeLeft, m_iWestLeft, m_iNextAA, m_iNextAT, m_iNextShots, m_iNextShells, m_iShells;
	protected int m_iNextSmoke, m_iWave, m_iTotal, m_iState, m_iDue, m_iReady;
 protected int m_iLane, m_iLanes, m_iPeak, m_iScoutRetry;
 protected bool m_bSE, m_bNorth;
 protected RZ_WestboundEffects m_Effects;
 protected ref array<vector> m_aFieldImpacts = {};
 protected int m_iFieldStart, m_iFieldHits, m_iFieldKills;
 protected ref array<AIGroup> m_aWaveGroups = {};
	protected int m_iColumn;
	protected int m_iColumnStart;
	protected int m_iNextProbe;

	protected ref array<vector> m_aLastPosition = {};
	protected ref array<int> m_aLastMovement = {};
	protected bool m_bStarted;
	protected int m_iLiving;
	protected int m_iHome;
	protected ref array<IEntity> m_aPlayers = {};
	protected ref array<IEntity> m_aVehicles = {};
	protected ref array<bool> m_aTurned = {};
	protected ref array<bool> m_aExited = {};
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return false;

		BaseWorld world = GetGame().GetWorld();
		m_Entry = world.FindEntityByName("WBEntry");
		if (!m_Entry)
			return false;

		array<string> names = {"Corner", "Through", "East", "South", "Wood", "Trees", "Flank", "EastGoal", "SouthGoal", "NorthGoal", "Lane0", "Forest0", "Lane1", "Forest1", "Lane2", "Forest2", "Lane3", "Forest3", "Lane4", "Forest4", "Lane5", "Forest5", "Lane6", "Forest6", "Lane7", "Forest7", "Lane8", "Forest8", "Lane9", "Forest9", "SE1", "SE2", "SE3", "SE4", "SE5", "N1", "N2", "N3", "N4", "N5", "N6", "N7", "N8", "N9", "ExitStage0", "ExitStage1", "ExitField", "RearGoal", "NorthPursuit", "TorcyGoal"};
  for (int section=0;section<SOUTH_GROUPS;section++)
  {
   names.Insert("FieldBreach"+section.ToString());
   names.Insert("FieldGoal"+section.ToString());
  }
  for (int lane=0;lane<10;lane++) names.Insert("FieldLane"+lane.ToString());
		foreach (string name : names)
		{
			IEntity waypoint = world.FindEntityByName("WB" + name);
			if (!waypoint)
				return false;

			vector pos = waypoint.GetOrigin();
			pos[1] = world.GetSurfaceY(pos[0], pos[2]);
			waypoint.SetOrigin(pos);
		}

        // Both inherited infantry factions can start allied. Scope this to Westbound GAME.
        SCR_FactionManager fm = SCR_FactionManager.Cast(GetGame().GetFactionManager());
        if (!fm) return false;
        SCR_Faction heer = SCR_Faction.Cast(fm.GetFactionByKey("FH_HEERWW2"));
        SCR_Faction soviets = SCR_Faction.Cast(fm.GetFactionByKey("FH_USSRWW2"));
        if (!heer || !soviets || heer == soviets)
        {
            Print("Westbound: infantry factions unavailable", LogLevel.ERROR);
            return false;
        }
        fm.SetFactionsHostile(heer, soviets);
        PrintFormat("WBInfantry Heer friendly=%1 Soviet friendly=%2", heer.IsFactionFriendly(soviets), soviets.IsFactionFriendly(heer));
		m_Manager = manager;
		s_Active = this;
		m_iResult = 0;
		m_iWave = 0;
  m_NextHealthLog = 0;
  m_aFieldImpacts.Clear();
  m_bOpeningFired = false;
  m_iEdgeLeft = 0;
  m_iWestLeft = 0;
  m_iNextAT = 180;
  m_iNextShots = 120;
  m_iFieldStart = 0;
  m_iNextShells = 180;
  m_iShells = 0;
  m_iState = 0;
  m_iDue = m_WaveTimes[0];
  m_SETime = 120;
  m_SouthStarted = 0;
  m_SESize = 0;
  m_PostIndex = 0;
  m_PostActive = 0;
  IEntity mode = world.FindEntityByName("WBMode");
  if (!mode) return false;
  m_Effects = RZ_WestboundEffects.Cast(mode.FindComponent(RZ_WestboundEffects));
  if (!m_Effects) return false;
		GetGame().GetCallqueue().Remove(GovernColumn);
		m_iColumn = 0;
		m_iNextProbe = CONVOY_START_SECONDS;

		m_aLastPosition.Clear();
		m_aLastMovement.Clear();
		m_bStarted = false;
		m_bReleased = false;
		m_AssaultNames.Clear();
		m_NextPursuit = 0;
		m_bTruckAtMSR = false;
		m_bColumnFinished = false;
  m_ExitTriggered = false;
  m_ExitTeams = 0;
  m_RearTeams = 0;
  m_NorthTeams = 0;
  m_ExitProbe = 0;
		m_aVehicles.Clear();
		m_aTurned.Clear();
		m_aExited.Clear();
		m_UnloadAt = {0,0,0,0};
		m_RiderMode.Clear();
		m_Guards.Clear();
		m_GuardTargets.Clear();
		m_GuardGroups.Clear();
		m_GuardRetry.Clear();
		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().CallLater(Tick, 500, true);
  m_Effects.ApplyMorning();
  ParkExtractionTrucks(world);
  m_Loss = null;
  m_Duel = null;
  m_Raid = null;
  // Use infantry starts, not the smoke lead or current wave counter.
  m_LodgeDue = m_WaveTimes[5];
  m_Flight = null;
  m_iNextAA = 5;
  m_WestGun = null;
  m_EastGun = null;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ParkExtractionTrucks(BaseWorld world)
 {
  // Uncrewed player transport, separate from the four tracked convoy vehicles.
  Resource transport = Resource.Load(m_sTransport);
  if (!transport || !transport.IsValid())
  {
   Print("Westbound extraction truck resource unavailable",LogLevel.ERROR);
   return;
  }
  // Belleau road 24, northbound. Match the local downhill grade.
  array<vector> bays = {"5673.85 0 6575.22","5672.37 0 6589.10","5670.46 0 6600.90"};
  array<vector> tangents = {"-2.58 -3.59 28.5","-3.39 -3.34 25.68","-4.98 -2.74 22.15"};
  for (int i = 0; i < 3; i++)
  {
   string truckName = "WBExtractTruck" + i.ToString();
   if (world.FindEntityByName(truckName)) continue;
   vector pos = bays[i];
   pos[1] = world.GetSurfaceY(pos[0],pos[2]);
   EntitySpawnParams parking = new EntitySpawnParams();
   parking.TransformMode = ETransformMode.WORLD;
   Math3D.AnglesToMatrix(tangents[i].VectorToAngles(),parking.Transform);
   parking.Transform[3] = pos;
   IEntity truck = GetGame().SpawnEntityPrefab(transport,world,parking);
   AssignTruckSide(truck);
   if (!truck)
   {
    PrintFormat("Westbound failed to park %1",truckName,level:LogLevel.ERROR);
    continue;
   }
   truck.SetName(truckName);
   GetGame().GetCallqueue().CallLater(PrepareExtractionTruck,1000,false,truck);
   PrintFormat("Westbound parked %1 at %2",truckName,pos);
  }
 }

 // After prefab initialization, fill only the three parked platoon trucks once.
 protected void PrepareExtractionTruck(IEntity truck)
 {
  if (!truck || !Replication.IsServer()) return;
  FuelManagerComponent fuel = FuelManagerComponent.Cast(truck.FindComponent(FuelManagerComponent));
  BaseVehicleControllerComponent engine = BaseVehicleControllerComponent.Cast(truck.FindComponent(BaseVehicleControllerComponent));
  if (!fuel || !engine)
  {
   PrintFormat("WBExtract missing fuel manager or controller on %1",truck.GetName(),level:LogLevel.ERROR);
   return;
  }
  float initial = fuel.GetTotalFuel();
  float capacity = 0;
  array<BaseFuelNode> tanks = {};
  fuel.GetFuelNodesList(tanks);
  foreach (BaseFuelNode tank : tanks)
  {
   if (!tank || tank.GetMaxFuel() <= 0) continue;
   capacity += tank.GetMaxFuel();
   tank.SetFuel(tank.GetMaxFuel());
  }
  engine.SetEngineStartupChance(100);
  PrintFormat("WBExtract %1 fuel before %2 after %3 capacity %4 startup %5",truck.GetName(),initial,fuel.GetTotalFuel(),capacity,engine.GetEngineStartupChance());
 }

 protected void CountDefenders()
	{
		m_iLiving = 0;
		m_iHome = 0;
		m_aPlayers.Clear();
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter unit = SCR_ChimeraCharacter.Cast(GC_LobbyPlayerController.ResolvePlayingCharacter(players, id));
			if (!unit || !unit.GetCharacterController() || unit.GetCharacterController().IsDead())
				continue;

			if (!unit.GetFaction() || unit.GetFaction().GetFactionKey() != "FH_HEERWW2")
				continue;

			m_aPlayers.Insert(unit);
			m_iLiving++;
			if (vector.DistanceXZ(unit.GetOrigin(), "4776 0 6876") <= 300)
				m_iHome++;

		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool Deploy(GC_PrefabSpawn request, vector pos, float yaw)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		if (!GC_CrewedVehicleSpawn.Cast(request)) pos[1] = pos[1] + 0.25;
		m_Entry.SetOrigin(pos);
		m_Entry.SetYawPitchRoll(Vector(yaw, 0, 0));
		if (m_Manager.GC_SpawnFromMissionAnchor(request, m_Entry))
			return true;

		PrintFormat("Westbound | Spawn failed %1 at %2", request.m_sEntityName, pos, level: LogLevel.WARNING);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	 protected ResourceName Team(int count)
 {
  switch (count)
  {
   case 4: return m_sTeam4;
   case 5: return m_sTeam5;
   case 6: return m_sTeam6;
   case 7: return m_sTeam7;
  }
  return m_sInfantry;
 }

 protected vector EastLaneOrigin(int index)
 {
  // Wooded strip behind the smoke. Keep the approach lanes spread across the field.
  array<vector> sites = {"6221 0 6331", "6217 0 6351", "6197 0 6353", "6207 0 6375", "6193 0 6377", "6189 0 6391", "6183 0 6421", "6183 0 6437", "6163 0 6435", "6161 0 6449"};
  return sites[index];
 }

 protected bool SpawnLane(int lane)
 {
  bool north = lane >= 10;
  int index = lane % 10;
  int count = m_iTotal / m_iLanes;
  if (m_iLane < m_iTotal % m_iLanes) count++;
  GC_AIGroupSpawn group = new GC_AIGroupSpawn();
  group.m_sPrefab = Team(count);
  group.m_sEntityName = "WBVDV" + m_iWave.ToString() + "_" + lane.ToString();
  float yaw = -90;
  vector origin = EastLaneOrigin(index);
  string order = "WBLane" + index.ToString();
  group.m_aWaypoints = {order, "WBEastGoal"};
  if (index < 3) group.m_aWaypoints = {order, "WBSouthGoal"};
  if (north)
  {
   origin = Vector(5725 + index * 30,0,6875);
   yaw = 180;
   string approach = "WBForest" + index.ToString();
   group.m_aWaypoints = {approach, "WBNorthGoal"};
  }
  if (!Deploy(group, origin, yaw)) return false;
  m_AssaultNames.Insert(group.m_sEntityName);
  AIGroup active = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(group.m_sEntityName));
  if (active) m_aWaveGroups.Insert(active);
  else PrintFormat("Westbound missing group %1",group.m_sEntityName,level:LogLevel.ERROR);
  return true;
 }

 protected bool Scout(bool north)
 {
  GC_SpawnCrewGroup crew = new GC_SpawnCrewGroup();
  crew.m_sGroupName = "WBScoutCrew" + m_iWave.ToString();
  crew.m_bDriver = true;
  crew.m_bGunners = true;
  crew.m_bPassengers = false;
  crew.m_bKeepGunnersSeated = true;
  crew.m_aCharacters = {m_sSoviet,m_sSoviet,m_sSoviet};
  crew.m_aWaypoints = {"WBSE1","WBSE2","WBSE3","WBSE4","WBSE5"};
  vector pos = "6259 0 5981";
  float yaw = -56;
  if (north)
  {
   crew.m_sGroupName += "N";
   pos = "5605 0 6910";
   yaw = -166;
   crew.m_aWaypoints = {"WBN1","WBN2","WBN3","WBN4","WBN5","WBN6","WBN7","WBN8","WBN9"};
  }
  GC_CrewedVehicleSpawn car = new GC_CrewedVehicleSpawn();
  car.m_sPrefab = m_sScout;
  car.m_sEntityName = crew.m_sGroupName + "Car";
  car.m_aCrewGroups = {crew};
  return Deploy(car,pos,yaw);
 }

 // Three east-facing posts per southern trench section. Skip traverses, roofs and entrances.
 protected ref array<vector> m_TrenchPosts = {
  "5593.964 131.059 5964.716",
  "5594.026 131.034 5966.239",
  "5594.089 131.040 5967.761",
  "5601.892 129.712 5991.715",
  "5601.939 129.652 5993.238",
  "5601.985 129.540 5994.762",
  "5609.686 128.600 6018.726",
  "5609.844 128.522 6020.242",
  "5610.002 128.440 6021.758",
  "5615.909 127.586 6040.108",
  "5616.764 127.613 6041.369",
  "5617.620 127.585 6042.631",
  "5613.503 127.550 6068.164",
  "5614.411 127.479 6069.388",
  "5615.319 127.513 6070.612",
  "5610.548 127.501 6095.159",
  "5611.452 127.475 6096.386",
  "5612.356 127.470 6097.614",
  "5620.683 127.226 6119.940",
  "5621.343 127.206 6121.313",
  "5622.003 127.168 6122.687",
  "5631.605 126.580 6150.106",
  "5632.458 126.546 6151.369",
  "5633.311 126.496 6152.631",
  "5618.946 126.121 6187.737",
  "5619.161 126.075 6189.246",
  "5619.377 126.026 6190.754",
  "5626.763 124.975 6217.775",
  "5627.113 124.909 6219.258",
  "5627.464 124.844 6220.742",
  "5631.997 124.243 6237.718",
  "5631.909 124.231 6239.239",
  "5631.821 124.194 6240.761",
  "5635.476 123.590 6257.740",
  "5635.248 123.520 6259.247",
  "5635.021 123.467 6260.753"
 };
 protected int m_PostIndex, m_PostActive;
 protected ref array<ResourceName> m_HeerRoles = {
  "{A74B9F3DE3B10002}worlds/Reznov/Westbound/WBBlueRifleman_KAR98.et",
  "{A74B9F3DE3B10007}worlds/Reznov/Westbound/WBBlueSMG.et",
  "{A74B9F3DE3B10008}worlds/Reznov/Westbound/WBBlueMG.et"
 };
 protected void StaffTrenches()
 {
  // Spawn on the authority only, independently of playable platoon slots.
  for (int k=0;k<3 && m_PostIndex<m_TrenchPosts.Count();k++)
  {
   int index = m_PostIndex++;
   int roll = Math.RandomInt(0,100);
   int role = 0;
   if (roll < 15) role = 2;
   else if (roll < 45) role = 1;
   Resource unit = Resource.Load(m_HeerRoles[role]);
   if (!unit || !unit.IsValid()) continue;
   EntitySpawnParams sp = new EntitySpawnParams();
   sp.TransformMode = ETransformMode.WORLD;
   Math3D.AnglesToMatrix("90 0 0",sp.Transform);
   // WBSouthStep pairs sit 0.32 m west of the surveyed floor positions.
   sp.Transform[3] = m_TrenchPosts[index] + Vector(-0.32,0.68,0);
   IEntity soldier = GetGame().SpawnEntityPrefab(unit,GetGame().GetWorld(),sp);
   if (!soldier) continue;
   AIControlComponent ai = AIControlComponent.Cast(soldier.FindComponent(AIControlComponent));
   if (!ai) continue;
   ai.ActivateAI();
   m_PostActive++;
  }
  if (m_PostIndex == m_TrenchPosts.Count())
   PrintFormat("WBTrench staffed %1 of %2",m_PostActive,m_PostIndex);
 }

 // Independent south-field infantry schedule, without a smoke screen.
 protected int m_SETime, m_SEDue, m_SESize, m_SELanes;
 protected ref array<AIGroup> m_SEGroups = {};
 protected void SouthField(int now)
 {
  if (m_bReleased || !m_Effects) return;
  if (m_SouthStarted < SOUTH_WAVES && now >= m_SETime)
  {
   m_SESize = SOUTH_GROUPS * 5;
   m_SELanes = 0;
   m_SEGroups.Clear();
   m_SEDue = m_SETime;
   m_SETime += 300;
   m_SouthStarted++;
   PrintFormat("WBFieldSE %1 soldiers due %2",m_SESize,m_SEDue);
  }
  if (m_SESize == 0 || m_SELanes >= SOUTH_GROUPS) return;
  int due = m_SEDue;
  // Spread five five-man teams across the full original ten-lane frontage.
  int lane = Math.Round(9.0 * m_SELanes / (SOUTH_GROUPS-1));
  int count = m_SESize / SOUTH_GROUPS;
  GC_AIGroupSpawn group = new GC_AIGroupSpawn();
  group.m_sPrefab = Team(count);
  group.m_sEntityName = "WBFieldSE"+due.ToString()+"_"+lane.ToString();
  string approach = "WBFieldLane"+lane.ToString();
  // Cross the trench lip before switching to a local search on the west side.
  string section = m_SELanes.ToString();
  group.m_aWaypoints = {approach,"WBFieldBreach"+section,"WBFieldGoal"+section};
  array<vector> sites = {"5895 0 5709", "5933 0 5693", "5947 0 5699", "5985 0 5683", "5989 0 5667"};
  vector site = sites[m_SELanes];
  if (!Deploy(group,site,-27)) return;
  m_AssaultNames.Insert(group.m_sEntityName);
  AIGroup active = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(group.m_sEntityName));
  if (active) m_SEGroups.Insert(active);
  m_SELanes++;
  if (m_SELanes == SOUTH_GROUPS) PrintFormat("WBFieldSE deployed %1 groups at %2",m_SEGroups.Count(),now);
 }

 protected int CountWaveMembers(array<AIGroup> groups)
 {
  int alive = 0;
  foreach (AIGroup grp : groups)
  {
   if (!grp) continue;
   array<AIAgent> members = {};
   grp.GetAgents(members);
   foreach (AIAgent member : members)
   {
    if (!member) continue;
    SCR_ChimeraCharacter unit = SCR_ChimeraCharacter.Cast(member.GetControlledEntity());
    if (unit && unit.GetCharacterController() && !unit.GetCharacterController().IsDead()) alive++;
   }
  }
  return alive;
 }

 // A new pattern for every wave. The server owns the order, positions and damage.
 protected void PlanFieldFire(int now)
 {
  m_aFieldImpacts.Clear();
  if (m_iWave < 1 || m_iWave > 3) return;
  int columns = 1;
  if (m_iWave == 1) columns = 4;
  if (m_iWave == 2) columns = 2;
  float shift = Math.RandomFloat(-8,8);
  float north = Math.RandomFloat(-6,6);
  for (int row = 0; row < 10; row++)
  {
   float z = 6315 + row * 30 + north;
   float screen = 5953 - Math.Min((z - 6290) * 0.21,50);
   for (int col = 0; col < columns; col++)
   {
    float x = screen - 9 + shift + (col - (columns - 1) * 0.5) * 27;
    vector pos = Vector(x + Math.RandomFloat(-2,2),0,z + Math.RandomFloat(-1.5,1.5));
    pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0],pos[2]) + 0.3;
    m_aFieldImpacts.Insert(pos);
   }
  }
  m_iFieldHits = 0;
  m_iFieldKills = 0;
  m_iWestLeft = 0;
  m_iEdgeLeft = 0;
  m_iFieldStart = now + 7;
  PrintFormat("Westbound wave %1 planned %2 field impacts starting %3",m_iWave,m_aFieldImpacts.Count(),m_iFieldStart);
 }

 // Draw without replacement. Space field impacts independently of the half-second tick.
 protected void FieldFire(int now)
 {
  int count = m_aFieldImpacts.Count();
  if (!count || now < m_iFieldStart || m_bReleased || !m_Effects) return;
  m_iFieldStart = now + Math.RandomInt(5,11);
  int pick = Math.RandomInt(0,count);
  vector pos = m_aFieldImpacts[pick];
  m_aFieldImpacts.Remove(pick);
  m_Effects.FieldImpact(pos);
  foreach (AIGroup grp : m_aWaveGroups)
  {
   if (!grp) continue;
   array<AIAgent> members = {};
   grp.GetAgents(members);
   foreach (AIAgent member : members)
   {
    if (!member) continue;
    SCR_ChimeraCharacter unit = SCR_ChimeraCharacter.Cast(member.GetControlledEntity());
    if (!unit || !unit.GetCharacterController() || unit.GetCharacterController().IsDead()) continue;
    if (GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(unit) > 0) continue;
    float distance = vector.Distance(pos,unit.GetOrigin());
    if (distance > 12) continue;
    SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.Cast(unit.FindComponent(SCR_DamageManagerComponent));
    if (!dmg) continue;
    if (distance <= 6)
     dmg.Kill(Instigator.CreateInstigator(null));
    else
    {
     HitZone zone = dmg.GetDefaultHitZone();
     if (!zone) continue;
     zone.HandleDamage(zone.GetMaxHealth() * (12 - distance) / 6,EDamageType.TRUE,null);
    }
    m_iFieldHits++;
    if (unit && unit.GetCharacterController() && unit.GetCharacterController().IsDead()) m_iFieldKills++;
   }
  }
  PrintFormat("Westbound wave %1 shell at %2, %3 left, %4 hits, %5 confirmed dead",m_iWave,now,count-1,m_iFieldHits,m_iFieldKills);
 }

 protected void Waves(int now)
 {
  if (m_bReleased || !m_Effects) return;
  // The next screen starts on the clock even if the previous wave is still fighting.
  int lead = 60;
  if (m_iWave < m_WaveTimes.Count() && now >= m_WaveTimes[m_iWave] - lead)
  {
   m_iDue = m_WaveTimes[m_iWave];
   m_iWave++;
   m_iTotal = 55;
   m_iLanes = 10;
   m_aFieldImpacts.Clear();
   m_aWaveGroups.Clear();
   m_iLane = 0;
   m_iState = 1;
   m_bSE = m_iWave != 3 && m_iWave != 5;
   m_bNorth = true; // No northern tank reinforcements.
   m_iScoutRetry = now;
   m_iPeak = 0;
   m_iEdgeLeft = 0;
   m_iNextSmoke = now;
   PrintFormat("Westbound wave %1: %2 infantry scheduled at %3",m_iWave,m_iTotal,m_iDue);
  }
  if (m_iState == 0) return;
  // Two identical eastern screens per assault, at T-60 and T-25.
  if (now >= m_iNextSmoke && now < m_iDue)
  {
   m_Effects.Salvo(1,m_iWave);
   m_iNextSmoke = now + 35;
  }
  if (now < m_iDue) return;
  if (now >= m_iScoutRetry)
  {
   if (!m_bSE) m_bSE = Scout(false);
   if (!m_bNorth) m_bNorth = Scout(true);
   m_iScoutRetry = now + 10;
  }
  if (m_iState == 1)
  {
   // Alternate east and north on wave five, spreading initialization over several frames.
   int slot = m_iLane;
   // Five spread-out lanes per front, sharing the same total as every other wave.
   if (m_iWave == 5) slot = (m_iLane / 2) * 2 + 11 * (m_iLane % 2);
   if (!SpawnLane(slot)) return;

   m_iLane++;
   if (m_iLane == m_iLanes)
   {
    m_iState = 2;
    m_iReady = now + 12;
    PlanFieldFire(now);
   }
   return;
  }
  int alive = CountWaveMembers(m_aWaveGroups);
  if (alive > m_iPeak) m_iPeak = alive;
  if (now < m_iReady || m_iPeak == 0 || alive * 5 > m_iTotal) return;
  PrintFormat("Westbound wave %1 passed 80 percent, %2 remain",m_iWave,alive);
  // Casualties stop this screen and start perimeter fire without moving the next wave.
  m_iState = 0;
  m_aFieldImpacts.Clear();
  m_iEdgeLeft = 6;
  m_iWestLeft = 0;
 }
 // Keep all infantry lanes across wave resets. Smoke and air support use only the current wave.
 protected ref array<string> m_AssaultNames = {};
 protected int m_NextPursuit;

 protected void PursueTorcy(int now)
 {
  if (now < m_NextPursuit) return;
  m_NextPursuit = now + 20;
  BaseWorld world = GetGame().GetWorld();
  AIWaypoint goal = AIWaypoint.Cast(world.FindEntityByName("WBTorcyGoal"));
  if (!goal) return;
  array<string> orders = {"WBTorcyGoal"};
  int redirected = 0;
  foreach (string groupName : m_AssaultNames)
  {
   AIGroup group = AIGroup.Cast(world.FindEntityByName(groupName));
   if (!group) continue;
   array<AIWaypoint> assigned = {};
   group.GetWaypoints(assigned);
   if (assigned.Contains(goal)) continue;
   array<AIGroup> current = {group};
   if (CountWaveMembers(current) == 0) continue;
   if (GC_WaypointOrders.Apply(group, orders, true)) redirected++;
  }
  if (redirected > 0) PrintFormat("Westbound | %1 surviving groups ordered to Torcy at %2", redirected, now);
 }

 // Separate withdrawal reinforcements from the seven timed waves.
 protected int m_RearTeams, m_NorthTeams, m_ExitTeams, m_ExitProbe;
 protected bool m_ExitTriggered;

 protected bool PursuitTeam(int slot, bool north)
 {
  GC_AIGroupSpawn team = new GC_AIGroupSpawn();
  team.m_sPrefab = Team(5);
  if (north)
  {
   team.m_sEntityName = "WBWithdrawNorth"+slot.ToString();
   string forest = "WBForest"+slot.ToString();
   team.m_aWaypoints = {forest,"WBNorthPursuit","WBTorcyGoal"};
   return Deploy(team,Vector(5725+slot*30,0,6875),180);
  }
  int lane = slot*2;
  team.m_sEntityName = "WBWithdrawEast"+slot.ToString();
  string approach = "WBLane"+lane.ToString();
  team.m_aWaypoints = {approach,"WBRearGoal","WBTorcyGoal"};
  return Deploy(team,EastLaneOrigin(lane),-90);
 }

 // Check both ends of the line formation as well as its centre, including for scouts.
 protected bool ExitScreened(vector site)
 {
  BaseWorld world = GetGame().GetWorld();
  TraceParam ray = new TraceParam();
  ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
  ray.LayerMask = EPhysicsLayerDefs.Projectile;
  foreach (IEntity player : m_aPlayers)
  {
   if (!player) continue;
   if (vector.DistanceXZ(player.GetOrigin(),site) < 100) return false;
   IEntity observer = player;
   while (observer.GetParent()) observer = observer.GetParent();
   ray.Start = player.GetOrigin() + vector.Up * 1.8;
   if (observer != player) ray.Start = observer.GetOrigin() + vector.Up * 2.8;
   ray.Exclude = observer;
   for (int i=-1;i<=1;i++)
   {
    vector edge = site + Vector(i*8,0,3);
    edge[1] = world.GetSurfaceY(edge[0],edge[2])+2.1;
    ray.End = edge;
    if (world.TraceMove(ray,null) >= 1) return false;
   }
  }
  return true;
 }

 protected void ExitPush(int now)
 {
  if (!m_bReleased || m_iLiving == 0) return;
  // Start both forces on the withdrawal tick. Retry only teams that failed to deploy.
  while (m_NorthTeams < 5)
  {
   if (!PursuitTeam(m_NorthTeams,true)) break;
   m_NorthTeams++;
   if (m_NorthTeams == 5) PrintFormat("WBWithdraw north 25 at %1",now);
  }
  while (m_RearTeams < 5)
  {
   if (!PursuitTeam(m_RearTeams,false)) break;
   m_RearTeams++;
   if (m_RearTeams == 5) PrintFormat("WBWithdraw east 25 at %1",now);
  }

  if (m_ExitTeams >= 2 || now < m_ExitProbe) return;
  if (!m_ExitTriggered)
  {
   // Only living players on the northern dirt road can trip the ambush.
   foreach (IEntity player : m_aPlayers)
   {
    if (!player) continue;
    vector pos = player.GetOrigin();
    if (vector.DistanceXZ(pos,"5479 0 6595") <= 75 ||
        vector.DistanceXZ(pos,"5360 0 6651") <= 75 ||
        vector.DistanceXZ(pos,"5231 0 6702") <= 75)
    {
     m_ExitTriggered = true;
     PrintFormat("WBExit Torcy road triggered at %1",now);
     break;
    }
   }
   if (!m_ExitTriggered) return;
  }
  m_ExitProbe = now+1;
  vector site = "5100 0 6840";
  if (m_ExitTeams == 1) site = "5150 0 6820";
  if (!ExitScreened(site))
  {
   site[2] = site[2]+40;
   if (!ExitScreened(site)) return;
  }
  GC_AIGroupSpawn team = new GC_AIGroupSpawn();
  team.m_sPrefab = Team(6);
  team.m_sEntityName = "WBExitPush"+m_ExitTeams.ToString();
  string stage = "WBExitStage"+m_ExitTeams.ToString();
  team.m_aWaypoints = {stage,"WBExitField"};
  if (!Deploy(team,site,180)) return;
  m_ExitTeams++;
  PrintFormat("WBExit southbound team %1 from %2 at %3",m_ExitTeams,site,now);
 }

 protected bool Hidden(vector pos)
	{
		BaseWorld world = GetGame().GetWorld();
		pos[1] = world.GetSurfaceY(pos[0], pos[2]);
		TraceBox box = new TraceBox();
		box.Start = pos;
		box.Mins = "-2 0.35 -5";
		box.Maxs = "2 3.7 5";
		box.Flags = TraceFlags.ENTS;
		box.LayerMask = EPhysicsLayerDefs.Projectile;
		if (world.TracePosition(box, null) < 0 || box.TraceEnt)
			return false;

		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		ray.LayerMask = EPhysicsLayerDefs.Projectile;
		ray.End = pos + vector.Up * 3.5;
		foreach (IEntity player : m_aPlayers)
		{
			ray.Start = player.GetOrigin() + vector.Up * 1.8;
			ray.Exclude = player;
			if (world.TraceMove(ray, null) >= 1)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Intersect the northbound road with each vehicle's target northing.
	protected bool ColumnRoadPoint(array<BaseRoad> roads, float east, float north, out vector pos, out float yaw)
	{
		float best = 60;
		array<vector> points = {};
		foreach (BaseRoad road : roads)
		{
			points.Clear();
			road.GetPoints(points);
			for (int n = 1; n < points.Count(); n++)
			{
				vector a = points[n - 1];
				vector delta = points[n] - a;
				if (Math.AbsFloat(delta[2]) < 0.01 || Math.AbsFloat(delta[0]) > Math.AbsFloat(delta[2]))
					continue;
				float fraction = (north - a[2]) / delta[2];
				if (fraction < 0 || fraction > 1)
					continue;
				float x = a[0] + fraction * delta[0];
				float distance = Math.AbsFloat(x - east);
				if (distance >= best)
					continue;
				best = distance;
				pos = Vector(x, 0, north);
				vector forward = Vector(delta[0] / delta[2], 0, 1);
				vector angles = forward.VectorToAngles();
				yaw = angles[0];
			}
		}
		return best < 60;
	}

	protected void LaunchColumn()
	{
		ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld || !aiWorld.GetRoadNetworkManager())
			return;
		array<BaseRoad> roads = {};
		aiWorld.GetRoadNetworkManager().GetRoadsInAABB("5530 -100 5600", "5700 1000 5810", roads);
		// Original lead northings minus 200 m, including both concealed alternatives.
		array<vector> options = {"5628.87 0 5787.07", "5623.56 0 5754.10", "5618.57 0 5722.66"};
		foreach (vector start : options)
		{
			array<vector> positions = {};
			array<float> headings = {};
			float east = start[0];
			for (int i = 0; i < 4; i++)
			{
				vector spot;
				float heading;
				if (!ColumnRoadPoint(roads, east, start[2] - 32 * i, spot, heading))
					break;
				if (!Hidden(spot))
					break;
				positions.Insert(spot);
				headings.Insert(heading);
				east = spot[0] - 5.1;
			}
			if (positions.Count() != 4)
				continue;

			m_iColumnStart = m_Manager.GetPhaseElapsedSeconds();
			for (int j = 0; j < 4; j++)
			{
				GC_SpawnCrewGroup crew = new GC_SpawnCrewGroup();
				crew.m_sGroupName = "WBDriver" + j.ToString();
				crew.m_bDriver = true;
				crew.m_bPassengers = false;
				crew.m_bGunners = false;
				crew.m_aCharacters = {m_sCrew};
				crew.m_aWaypoints = {"WBCorner", "WBThrough"};
				crew.m_fWaypointDelay = 2 + j * 10;
				GC_CrewedVehicleSpawn vehicle = new GC_CrewedVehicleSpawn();
				vehicle.m_sPrefab = m_sTransport;
				if (j == 0)
					vehicle.m_sPrefab = m_sEscort;
				vehicle.m_sEntityName = "WBVehicle" + j.ToString();
				vehicle.m_aCrewGroups = {crew};
				// Leave the driver alone in the road-order group. GC stops at the last available cargo seat.
				if (j > 0)
				{
					// One independent post per seat so formation followers do not circle a leader.
					for (int seat = 0; seat < 13; seat++)
					{
						GC_SpawnCrewGroup riders = new GC_SpawnCrewGroup();
						riders.m_sGroupName = GuardName(j,seat);
						riders.m_bDriver = false;
						riders.m_bGunners = false;
						riders.m_bPassengers = true;
						int roll = Math.RandomInt(0,10);
						int role = 0;
						if (roll >= 6) role = 1;
						if (roll == 9) role = 2;
						riders.m_aCharacters = {m_HeerRoles[role]};
						vehicle.m_aCrewGroups.Insert(riders);
					}
				}
				if (!Deploy(vehicle, positions[j], headings[j]))
				{
					PrintFormat("Westbound convoy vehicle %1 unavailable", j);
					m_aVehicles.Insert(null);
					m_aTurned.Insert(false);
					m_aExited.Insert(true);
					m_aLastPosition.Insert(positions[j]);
					m_aLastMovement.Insert(m_iColumnStart + 2 + j * 10);
					continue;
				}
				m_aVehicles.Insert(GetGame().GetWorld().FindEntityByName(vehicle.m_sEntityName));
    if (j > 0) AssignTruckSide(m_aVehicles[j]);
				m_aTurned.Insert(false);
				m_aExited.Insert(false);
				m_aLastPosition.Insert(positions[j]);
				m_aLastMovement.Insert(m_iColumnStart + 2 + j * 10);
			}
			m_iColumn = 1;
			GetGame().GetCallqueue().CallLater(GovernColumn, 50, true);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckProgress(int index, vector pos)
	{
		int now = m_Manager.GetPhaseElapsedSeconds();
		// Only these four single-driver groups ignore contact. HOLD_FIRE prevents
		// the vehicle combat activity from replacing the road orders with a dismount.
		string name = "WBDriver" + index.ToString();
		AIGroup driver = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(name));
		if (index > 0)
		{
			for (int seat = 0; seat < 13; seat++)
			{
				int key = index*13+seat;
				AIGroup riders = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(GuardName(index,seat)));
				if (!riders) continue;
				SCR_AIGroupUtilityComponent passengerAI = SCR_AIGroupUtilityComponent.Cast(riders.FindComponent(SCR_AIGroupUtilityComponent));
				if (!passengerAI) continue;
				if (!m_RiderMode.Contains(key)) m_RiderMode.Set(key, passengerAI.GetCombatModeExternal());
				if (passengerAI.GetCombatModeExternal() != EAIGroupCombatMode.HOLD_FIRE)
					passengerAI.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			}
		}
		if (!driver) return;
		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(driver.FindComponent(SCR_AIGroupUtilityComponent));
		if (utility && utility.GetCombatModeExternal() != EAIGroupCombatMode.HOLD_FIRE)
		{
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			PrintFormat("Westbound | %1 set to hold fire", name);
		}

		// Preserve the staggered departures and allow the crew to finish boarding.
		if (now < m_iColumnStart + 2 + index * 10) return;
		if (vector.DistanceXZ(pos, m_aLastPosition[index]) > 6)
		{
			m_aLastPosition[index] = pos;
			m_aLastMovement[index] = now;
		}

		array<AIAgent> members = {};
		driver.GetAgents(members);
		if (members.Count() != 1 || !members[0]) return;
		// Keep distant drivers active while the column is on the road.
  members[0].PreventMaxLOD(5);
  if (!members[0].IsAIActivated()) members[0].ActivateAI();
  SCR_ChimeraCharacter unit = SCR_ChimeraCharacter.Cast(members[0].GetControlledEntity());
		if (!unit || !unit.GetCharacterController() || unit.GetCharacterController().IsDead()) return;
		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(unit.FindComponent(SCR_CompartmentAccessComponent));
		if (!access || access.IsGettingIn()) return;

		// Recover a surviving driver anywhere on the route, even if the truck is coasting.
		if (!access.IsInCompartment())
		{
			if (vector.DistanceXZ(unit.GetOrigin(), pos) > 30) return;
			IEntity truck = m_aVehicles[index];
			if (!access.MoveInVehicle(truck, ECompartmentType.PILOT, false)) return;
			SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(truck.FindComponent(SCR_AIVehicleUsageComponent));
			if (utility && usage) utility.AddUsableVehicle(usage);
			PrintFormat("Westbound | Returned %1 to its vehicle at %2", name, pos);
		}
		else
		{
			// Allow queues at the junction to clear before refreshing a stalled order.
			int waitSeconds = 12;
			if (vector.DistanceXZ(pos, "5706.71 0 6261.58") <= 45) waitSeconds = 18;
			if (now - m_aLastMovement[index] < waitSeconds) return;
		}
		m_aLastMovement[index] = now;
		array<string> orders = {};
		if (!m_aTurned[index] && pos[2] < 6253 && pos[0] > 5600 && vector.DistanceXZ(pos, "5706.71 0 6261.58") > 16)
			orders.Insert("WBCorner");
		orders.Insert("WBThrough");
		GC_WaypointOrders.Apply(driver, orders, true);
		PrintFormat("Westbound | Reissued road orders to %1 at %2", name, pos);
	}

	//------------------------------------------------------------------------------------------------
	// Server-side governor for the four mission vehicles only. AI cruise requests
	// alone are unreliable when the vehicle agent has no movement component.
	protected float ColumnSpeed(vector pos)
	{
		if (pos[2] > 6260 && pos[0] < 5635) return 0;
		if (pos[2] >= 6200) return 19;
		if (pos[2] >= 6100) return 22;
		if (pos[2] >= 6000) return 26;
		return 31;
	}

	protected void GovernColumn()
	{
		if (!Replication.IsServer() || s_Active != this || !m_Manager || m_Manager != GC_LobbyManager.GetManager()
			|| m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME || m_iResult != 0 || m_iColumn != 1 || m_bColumnFinished)
		{
			GetGame().GetCallqueue().Remove(GovernColumn);
			return;
		}
		foreach (int index, IEntity vehicle : m_aVehicles)
		{
			if (!vehicle || m_aExited[index] || m_aTurned[index]) continue;
			vector pos = vehicle.GetOrigin();
			float limit = ColumnSpeed(pos) / 3.6;
			Physics body = vehicle.GetPhysics();
			if (!body || limit <= 0) continue;
			vector velocity = body.GetVelocity();
			float speed = vector.DistanceXZ(velocity, vector.Zero);
			if (speed <= limit) continue;
			// Limit deceleration to 3 m/s squared. Preserve vertical movement and steering.
			float factor = Math.Max(limit, speed - 0.15) / speed;
			body.SetVelocity(Vector(velocity[0] * factor, velocity[1], velocity[2] * factor));
		}
	}

	protected void SetColumnPace(int index, IEntity vehicle, vector pos)
	{
		if (m_aTurned[index]) return;
		ChimeraAIVehicleControlComponent control = ChimeraAIVehicleControlComponent.Cast(vehicle.FindComponent(ChimeraAIVehicleControlComponent));
		AICarMovementComponent motion = AICarMovementComponent.Cast(vehicle.FindComponent(AICarMovementComponent));
		if (!motion && control)
		{
			AIAgent agent = control.GetControlAIAgent();
			if (agent) motion = AICarMovementComponent.Cast(agent.FindComponent(AICarMovementComponent));
		}
		float cruise = ColumnSpeed(pos);
		if (motion)
		{
			if (cruise > 0) motion.SetCruiseSpeed(cruise);
			else motion.ResetCruiseSpeed();
		}
#ifdef WORKBENCH
		Physics body = vehicle.GetPhysics();
		if (body && cruise > 0)
		{
			vector transform[4];
			vehicle.GetTransform(transform);
			vector upAxis = transform[1];
			PrintFormat("WBDrive %1 pos %2 kmh %3 up %4 target %5", index, pos, Math.Round(body.GetVelocity().Length() * 3.6), upAxis[1], cruise);
		}
#endif
	}

	protected ref array<int> m_UnloadAt = {};
	protected ref map<int, EAIGroupCombatMode> m_RiderMode = new map<int, EAIGroupCombatMode>();

	// Stop short of the preceding truck. Never start unloading at the player extraction boundary.
	protected bool DeployTownGuard(int index, IEntity truck)
	{
		int now = m_Manager.GetPhaseElapsedSeconds();
		BaseWorld world = GetGame().GetWorld();
		if (!m_UnloadAt[index])
		{
			if (vector.DistanceXZ(truck.GetOrigin(), "4776 0 6876") > 26 + index * 14) return false;
			AIGroup driver = AIGroup.Cast(world.FindEntityByName("WBDriver"+index.ToString()));
			if (driver)
			{
				array<AIWaypoint> road = {};
				driver.GetWaypoints(road);
				foreach (AIWaypoint point : road) driver.RemoveWaypoint(point);
			}
			m_UnloadAt[index] = now + 2;
			PrintFormat("Westbound | Vehicle %1 reached Torcy marker approach %2 at %3",index,truck.GetOrigin(),now);
		}
		Physics body = truck.GetPhysics();
		if (now < m_UnloadAt[index] || (body && body.GetVelocity().Length() > 0.8)) return false;
		if (index == 0) return true;
		int boarding = 0;
		int deployed = 0;
		for (int seat = 0; seat < 13; seat++)
		{
			int key = index*13+seat;
			AIGroup riders = AIGroup.Cast(world.FindEntityByName(GuardName(index,seat)));
			if (!riders) continue;
			array<AIAgent> agents = {};
			riders.GetAgents(agents);
			if (agents.IsEmpty() || !agents[0]) continue;
			SCR_ChimeraCharacter unit = SCR_ChimeraCharacter.Cast(agents[0].GetControlledEntity());
			if (!unit || !unit.GetCharacterController() || unit.GetCharacterController().IsDead()) continue;
			if (m_Guards.Contains(unit)) { deployed++; continue; }
			SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(riders.FindComponent(SCR_AIGroupUtilityComponent));
			if (utility)
			{
				SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(truck.FindComponent(SCR_AIVehicleUsageComponent));
				if (usage) utility.RemoveUsableVehicle(usage);
			}
			CompartmentAccessComponent access = unit.GetCompartmentAccessComponent();
			if (access && access.IsInCompartment())
			{
				boarding++;
				if (boarding == 1) access.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
				continue;
			}
			if (utility && m_RiderMode.Contains(key)) utility.SetCombatMode(m_RiderMode.Get(key));
			// A single move completes at the post. No search or patrol task remains.
			vector target = m_TorcyLine[(index-1)*13+seat];
			target[1] = world.GetSurfaceY(target[0],target[2]);
			EntitySpawnParams sp = new EntitySpawnParams();
			sp.TransformMode = ETransformMode.WORLD;
			Math3D.AnglesToMatrix("90 0 0",sp.Transform);
			sp.Transform[3] = target;
			Resource move = Resource.Load("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et");
			AIWaypoint wp = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(move,world,sp));
			if (!wp) { boarding++; continue; }
			wp.SetCompletionRadius(1.25);
			riders.AddWaypoint(wp);
			m_Guards.Insert(unit);
			m_GuardTargets.Insert(target);
			m_GuardGroups.Insert(riders);
			m_GuardRetry.Insert(now + 45);
			deployed++;
		}
		if (boarding == 0 && deployed < 13)
		{
			BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(truck.FindComponent(BaseCompartmentManagerComponent));
			array<BaseCompartmentSlot> seats = {};
			if (manager) manager.GetCompartments(seats);
			foreach (BaseCompartmentSlot slot : seats)
			{
				if (!slot || slot.GetType() != ECompartmentType.CARGO || !slot.IsOccupied()) continue;
				SCR_ChimeraCharacter passenger = SCR_ChimeraCharacter.Cast(slot.GetOccupant());
				if (!passenger || !passenger.GetCharacterController() || passenger.GetCharacterController().IsDead()) continue;
				CompartmentAccessComponent passengerAccess = passenger.GetCompartmentAccessComponent();
				if (!passengerAccess) continue;
				passengerAccess.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
				boarding++;
				break;
			}
		}
		if (boarding > 0)
		{
			m_UnloadAt[index] = now + 2;
			return false;
		}
		PrintFormat("Westbound | Truck %1 unloaded %2 guards at %3",index,deployed,now);
		return true;
	}

	// North, centre, then south. Each truck takes thirteen surveyed positions.
	protected ref array<vector> m_TorcyLine = {
		"4836 0 6918", "4836 0 6914", "4836 0 6910", "4834 0 6906", "4836 0 6902", "4836 0 6898", "4836 0 6894", "4836 0 6890", "4836 0 6886", "4836 0 6882", "4838 0 6878", "4836 0 6874", "4836 0 6870",
		"4836 0 6862", "4840 0 6858", "4840 0 6854", "4840 0 6850", "4840 0 6846", "4836 0 6842", "4836 0 6838", "4836 0 6834", "4836 0 6830", "4836 0 6826", "4832 0 6822", "4828 0 6818", "4828 0 6814",
		"4836 0 6806", "4836 0 6802", "4836 0 6798", "4836 0 6794", "4836 0 6790", "4836 0 6786", "4838 0 6782", "4836 0 6778", "4836 0 6774", "4836 0 6770", "4836 0 6766", "4838 0 6762", "4838 0 6758"
	};

	protected string GuardName(int index, int seat)
	{
		return "WBRiders"+index.ToString()+"_"+seat.ToString();
	}

	protected ref array<SCR_ChimeraCharacter> m_Guards = {};
	protected ref array<vector> m_GuardTargets = {};

	protected ref array<AIGroup> m_GuardGroups = {};
	protected ref array<int> m_GuardRetry = {};

	protected void FaceTownGuards()
	{
		int now = m_Manager.GetPhaseElapsedSeconds();
		foreach (int i, SCR_ChimeraCharacter unit : m_Guards)
		{
			if (!unit || m_GuardTargets[i] == vector.Zero) continue;
			if (vector.DistanceXZ(unit.GetOrigin(),m_GuardTargets[i]) > 2.25)
			{
				// One retry for a guard blocked at the unloading point. Never loop the order.
				AIGroup group = m_GuardGroups[i];
				if (!group || m_GuardRetry[i] < 0 || now < m_GuardRetry[i]) continue;
				m_GuardRetry[i] = -1;
				if (!unit.GetCharacterController() || unit.GetCharacterController().IsDead()) continue;
				EntitySpawnParams retry = new EntitySpawnParams();
				retry.TransformMode = ETransformMode.WORLD;
				Math3D.MatrixIdentity4(retry.Transform);
				retry.Transform[3] = m_GuardTargets[i];
				Resource res = Resource.Load("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et");
				AIWaypoint point = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(res,GetGame().GetWorld(),retry));
				if (!point) continue;
				point.SetCompletionRadius(1.5);
				array<AIWaypoint> prior = {};
				group.GetWaypoints(prior);
				foreach (AIWaypoint old : prior) group.RemoveWaypoint(old);
				group.AddWaypoint(point);
				continue;
			}
			// Face east once on arrival. Leave combat reactions to the AI.
			unit.SetYawPitchRoll("90 0 0");
			m_GuardTargets[i] = vector.Zero;
		}
	}

	protected void TrackColumn()
	{
		int exited = 0;
		foreach (int index, IEntity vehicle : m_aVehicles)
		{
			if (!m_aExited[index])
			{
				SCR_DamageManagerComponent damage;
				if (vehicle)
					damage = SCR_DamageManagerComponent.Cast(vehicle.FindComponent(SCR_DamageManagerComponent));
				if (!vehicle || (damage && damage.IsDestroyed()))
				{
					m_aExited[index] = true;
					exited++;
					continue;
				}
				vector pos = vehicle.GetOrigin();
				SetColumnPace(index, vehicle, pos);
				if (!m_UnloadAt[index]) CheckProgress(index, pos);
                // Index zero is the escort. Record the first covered truck crossing, even if it arrives early.
                if (!m_bTruckAtMSR && index > 0 && vector.DistanceXZ(pos, "5706.71 0 6261.58") <= 12)
                {
                    m_bTruckAtMSR = true;
                    PrintFormat("Westbound withdrawal: truck %1 reached the junction at %2",index,m_Manager.GetPhaseElapsedSeconds());
                }
				if (vector.DistanceXZ(pos, "5568.19 0 6300.83") <= 45)
					m_aTurned[index] = true;
				if (DeployTownGuard(index,vehicle))
				{
					m_aExited[index] = true;
					PrintFormat("Westbound | Vehicle %1 entered Torcy at %2",index,m_Manager.GetPhaseElapsedSeconds());
				}
			}
			if (m_aExited[index])
				exited++;
		}
		m_bColumnFinished = exited == 4;
	}

	//------------------------------------------------------------------------------------------------

 protected int m_NextHealthLog;
 protected ref RZ_LodgeGun m_WestGun, m_EastGun;

 protected void SeatLodgeCrew()
 {
  if (!m_Effects) return;
  m_WestGun = new RZ_LodgeGun();
  m_EastGun = new RZ_LodgeGun();
  // The original wedge now starts behind the ridge. Wait for it to clear the trees.
  m_WestGun.Prepare("5700 134 5916",30.26,0,m_LodgeDue+45,m_sCrew,m_Effects);
  m_EastGun.Prepare("5732 133 6016",93.65,3,m_LodgeDue+96,m_sCrew,m_Effects);
 }

 protected void LodgeFire(int now)
 {
  if (m_WestGun) m_WestGun.LodgeFire(now);
  if (m_EastGun) m_EastGun.LodgeFire(now);
 }

 protected void AssignTruckSide(IEntity truck)
 {
  if (!truck) return;
  FactionAffiliationComponent side = FactionAffiliationComponent.Cast(truck.FindComponent(FactionAffiliationComponent));
  if (side) side.SetAffiliatedFactionByKey("US");
 }

 protected void Tick()
	{
		if (!Replication.IsServer() || s_Active != this || !m_Manager || m_Manager != GC_LobbyManager.GetManager()
			|| m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME || m_iResult != 0)
		{
			GetGame().GetCallqueue().Remove(Tick);
   if (m_Flight) m_Flight.Finish();
   if (m_Loss) m_Loss.Finish();
   if (m_Duel) m_Duel.Finish();
   if (m_Raid) m_Raid.Finish();
			return;
		}

		int now = m_Manager.GetPhaseElapsedSeconds();
  if (m_Effects) m_Effects.SyncWestboundClock(now);
  if (now >= m_LodgeDue && m_Effects)
  {
   m_Effects.StartLodgeAdvance(now);
   if (!m_WestGun) SeatLodgeCrew();
   if (m_WestGun) m_WestGun.Advance();
   if (m_EastGun) m_EastGun.Advance();
  }
  LodgeFire(now);
#ifdef WORKBENCH
  if (now >= m_NextHealthLog)
  {
   m_NextHealthLog = now+10;
   PrintFormat("WBHealth t=%1 nextAA=%2 nextFire=%3 wave=%4",now,m_iNextAA,m_iNextShots,m_iWave);
  }
#endif
  if (now >= m_iNextAA && m_Effects)
  {
   m_Effects.SkyFire();
   m_iNextAA = now+Math.RandomInt(5,16);
  }
  if (now >= 120 && !m_Flight && m_Effects)
  {
   m_Flight = new RZ_WestboundFlight();
   m_Flight.Start(m_sStuka,m_sCrew,m_Effects);
  }
  if (now >= m_WaveTimes[3] && !m_Duel && m_Effects)
  {
   m_Duel = new RZ_WestboundFlight();
   m_Duel.StartDuel(m_sStuka,m_sCrew,m_Effects);
   PrintFormat("WBDuel start %1",now);
  }
  if (now >= m_WaveTimes[2] && !m_Loss)
  {
   m_Loss = new RZ_WestboundFlight();
   m_Loss.StartLoss(m_sStuka,m_sCrew,m_Effects);
   PrintFormat("WBLoss mission second %1",now);
  }
		CountDefenders();
		if (m_iLiving > 0)
			m_bStarted = true;
		if (m_bStarted && m_iLiving == 0)
		{
			m_iResult = 6;
			return;
		}

		if (!m_bOpeningFired && now >= 20 && m_Effects)
  {
   m_bOpeningFired = true;
   m_Effects.Salvo(6,0);
   PrintFormat("Westbound opening barrage: 14 craters plus 4 southern impacts starting at %1",now);
  }
  if (now >= m_iNextAT)
  {
   int sector = Math.RandomInt(0,2);
   // All clients hear the same outcome and delay for each launcher report.
   int delayMs = 0;
   if (Math.RandomInt(0,100) < 85) delayMs = Math.RandomInt(2000,3001);
   m_Effects.LauncherReport(sector,delayMs);
   m_iNextAT = now + 180;
   PrintFormat("Westbound AT report at %1 sector %2 next %3 vehicle delay ms %4",now,sector,m_iNextAT,delayMs);
  }
  if (now >= m_iNextShots)
  {
   // One shared seed per exchange keeps direction and cadence in sync in co-op.
   int seed = Math.RandomInt(1,30001);
   m_Effects.Salvo(4,seed);
   // 25% more starts per minute. Double the pace at wave two.
   if (now+108 <= m_WaveTimes[1]) m_iNextShots = now+108;
   else if (now < m_WaveTimes[1]) m_iNextShots = Math.Max(now+54,m_WaveTimes[1]);
   else m_iNextShots = now+54;
   PrintFormat("Westbound firefight at %1 seed %2 next %3",now,seed,m_iNextShots);
  }
  if (!m_bReleased && now >= m_iNextShells && m_iEdgeLeft == 0 && m_iWestLeft == 0 && m_aFieldImpacts.IsEmpty())
  {
   m_iWestLeft = 4 + (m_iShells % 2);
   m_iNextShells = now + Math.RandomInt(78,127);
  }
  if (m_PostIndex < m_TrenchPosts.Count()) StaffTrenches();
  SouthField(now);
  Waves(now);
  if (!m_bReleased && now >= m_WaveTimes[5] && !m_Raid)
  {
   m_Raid = new RZ_WestboundFlight();
   m_Raid.StartRaid(m_sStuka,m_sCrew,m_Effects,m_aWaveGroups);
   PrintFormat("WBRaid combined launch %1",now);
  }
  FieldFire(now);
  if (!m_bReleased && now >= m_iFieldStart && m_aFieldImpacts.IsEmpty())
  {
   if (m_iEdgeLeft > 0)
   {
    m_Effects.Salvo(0,6 - m_iEdgeLeft);
    m_iEdgeLeft--;
    m_iFieldStart = now + Math.RandomInt(5,11);
   }
   else if (m_iWestLeft > 0)
   {
    int index = 4 + (m_iShells % 2) - m_iWestLeft;
    m_Effects.Salvo(5,m_iShells * 5 + index);
    m_iWestLeft--;
    if (m_iWestLeft == 0) m_iShells++;
    m_iFieldStart = now + Math.RandomInt(5,11);
   }
  }
		if (m_iColumn == 0 && now >= m_iNextProbe)
		{
			m_iNextProbe = now + 5;
			LaunchColumn();
			if (m_iColumn == 0 && now % 30 == 0)
				Print("Westbound | Waiting for a concealed, unobstructed convoy start", LogLevel.WARNING);
		}
		if (m_iColumn == 1 && !m_bColumnFinished)
			TrackColumn();
		if (!m_Guards.IsEmpty()) FaceTownGuards();
		if (m_iResult != 0)
			return;

		// Withdrawal and pursuit start on time even if the convoy is delayed or lost.
		if (now >= WITHDRAWAL_START)
		{
			m_bReleased = true;
			PursueTorcy(now);
		}
		ExitPush(now);

		// A nonempty group must meet the exact threshold, regardless of convoy status.
		if (m_bReleased && m_iLiving > 0 && m_iHome * 100 >= m_iLiving * 80 && now <= EXTRACTION_DEADLINE)
			m_iResult = 4;
		else if (now >= EXTRACTION_DEADLINE && m_iResult == 0)
			m_iResult = 7;
	}
}

[BaseContainerProps()]
class RZ_WestboundCheck : GC_MissionScript
{
	[Attribute("0")]
	int m_iCode;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		RZ_Westbound state = RZ_Westbound.s_Active;
		if (!state || state.m_Manager != manager)
			return false;

		if (state.m_iResult != 0)
			return state.m_iResult == m_iCode;
		return m_iCode == 2 && state.m_bReleased;
	}
}



// Each AI Panzer owns its crew, target index and reload clock.
class RZ_LodgeGun
{
 protected IEntity m_LodgeTank, m_LodgeTarget;
 protected AIGroup m_LodgeGroup;
 protected TurretControllerComponent m_LodgeTurret;
 protected BaseCompartmentSlot m_LodgeSeat;
 protected int m_First;
 protected RZ_WestboundEffects m_Effects;
 protected int m_NextLodgeRound, m_LodgeShots, m_LodgeIndex, m_LodgeLimit;

 void Prepare(vector startPos, float yaw, int first, int due, ResourceName crew, RZ_WestboundEffects effects)
 {
  m_First = first;
  m_Effects = effects;
  m_LodgeShots = 0;
  m_LodgeIndex = first;
  m_LodgeLimit = ShotLimit();
  m_NextLodgeRound = due;
  BaseWorld world = GetGame().GetWorld();
  Resource tankPrefab = Resource.Load("{8F6DB104F54AC9EE}worlds/Reznov/Westbound/WBEventPanzer.et");
  if (!tankPrefab || !tankPrefab.IsValid())
  {
   Print("WBLodge event Tiger prefab unavailable",LogLevel.ERROR);
   return;
  }
  EntitySpawnParams sp = new EntitySpawnParams();
  sp.TransformMode = ETransformMode.WORLD;
  Math3D.AnglesToMatrix(Vector(yaw,0,0),sp.Transform);
  startPos[1] = world.GetSurfaceY(startPos[0],startPos[2]);
  sp.Transform[3] = startPos;
  m_LodgeTank = GetGame().SpawnEntityPrefab(tankPrefab,world,sp);
  if (!m_LodgeTank)
  {
   PrintFormat("WBLodge failed to spawn Tiger at %1",startPos);
   return;
  }
  SCR_VehicleFactionAffiliationComponent allegiance = SCR_VehicleFactionAffiliationComponent.Cast(m_LodgeTank.FindComponent(SCR_VehicleFactionAffiliationComponent));
  if (allegiance && allegiance.GetAffiliatedFaction()) PrintFormat("WBLodge spawned Tiger at %1 faction %2",startPos,allegiance.GetAffiliatedFaction().GetFactionKey());
  m_LodgeTarget = effects.LodgeTarget(first);
  if (!m_LodgeTarget) return;
  SCR_BaseCompartmentManagerComponent manager = SCR_BaseCompartmentManagerComponent.Cast(m_LodgeTank.FindComponent(SCR_BaseCompartmentManagerComponent));
  if (!manager) return;
  array<BaseCompartmentSlot> seats = {};
  manager.GetCompartments(seats);
  int onboard = 0;
  foreach (BaseCompartmentSlot seat : seats)
  {
   if (!seat || !seat.GetOwner()) continue;
   IEntity station = seat.GetOwner();
   if (seat.GetType() == ECompartmentType.TURRET && station.GetPrefabData())
   {
    string prefab = station.GetPrefabData().GetPrefabName();
    if (prefab.Contains("TigerH1_Turret_Grey.et"))
    {
     m_LodgeSeat = seat;
     m_LodgeTurret = TurretControllerComponent.Cast(station.FindComponent(TurretControllerComponent));
    }
   }
   if (seat.GetOccupant()) continue;
   if (seat.GetType() == ECompartmentType.PILOT)
   {
    m_DriverSeat = seat;
    if (seat.SpawnCharacterInCompartment(crew,m_DriverGroup)) onboard++;
   }
   else if (seat.SpawnCharacterInCompartment(crew,m_LodgeGroup)) onboard++;
  }
  FindLodgeGun(m_LodgeTank);
  PrintFormat("WBLodge crew %1 of %2 turret %3",onboard,seats.Count(),m_LodgeTurret);
 }

 protected void FindLodgeGun(IEntity obj)
 {
  if (!obj || m_LodgeTurret) return;
  TurretControllerComponent control = TurretControllerComponent.Cast(obj.FindComponent(TurretControllerComponent));
  if (control && control.GetWeaponManager())
  {
   array<IEntity> guns = {};
   control.GetWeaponManager().GetWeaponsList(guns);
   foreach (IEntity gun : guns)
   {
    if (!gun || !gun.GetPrefabData()) continue;
    string path = gun.GetPrefabData().GetPrefabName();
    if (!path.Contains("Tiger1_cannon")) continue;
    m_LodgeTurret = control;
    m_LodgeSeat = control.GetCompartmentSlot();
    return;
   }
  }
  for (IEntity child = obj.GetChildren(); child; child = child.GetSibling()) FindLodgeGun(child);
 }

 protected int ShotLimit()
 {
  if (m_First == 0) return Math.RandomInt(2,5);
  if (m_LodgeIndex == m_First+1) return 3;
  return 1;
 }

 protected vector m_FieldPost;
 protected AIGroup m_DriverGroup;
 protected BaseCompartmentSlot m_DriverSeat;
 protected AIWaypoint m_Move;
 protected bool m_InPosition, m_Stopped, m_Ordered;
 protected int m_Settled, m_Returns;
 protected SCR_ChimeraCharacter m_Pilot;
 protected float m_EmptySince;

 // Keep the original AI driver with this vehicle during the staged engagement.
 protected bool CheckDriver(float elapsed)
 {
  if (!m_DriverSeat || !m_DriverGroup) return false;
  IEntity occupant = m_DriverSeat.GetOccupant();
  if (!m_Pilot || !m_Pilot.GetCharacterController() || m_Pilot.GetCharacterController().IsDead()) return false;
  if (occupant == m_Pilot)
  {
   m_EmptySince = 0;
   return true;
  }
  if (occupant || m_Returns >= 3 || GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(m_Pilot)>0) return false;
  if (m_EmptySince == 0) m_EmptySince = elapsed;
  if (elapsed-m_EmptySince > 8 || vector.DistanceXZ(m_LodgeTank.GetOrigin(),m_Pilot.GetOrigin()) > 15) return false;
  SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(m_Pilot.FindComponent(SCR_CompartmentAccessComponent));
  if (!access) return false;
  if (access.IsGettingIn() || access.IsInCompartment()) return true;
  if (!access.MoveInVehicle(m_LodgeTank,ECompartmentType.PILOT,false)) return true;
  m_Returns++;
  HoldFire(m_DriverGroup);
  SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_DriverGroup.FindComponent(SCR_AIGroupUtilityComponent));
  SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(m_LodgeTank.FindComponent(SCR_AIVehicleUsageComponent));
  if (utility && usage && !utility.IsUsableVehicle(usage)) utility.AddUsableVehicle(usage);
  if (!m_InPosition)
  {
   ParkTiger();
   m_Move = null;
   m_Ordered = false;
   m_Settled = 0;
  }
  PrintFormat("WBTiger %1 driver returned at %2",m_First,elapsed);
  return true;
 }
 protected float m_AdvanceStart;

 // Let only the driver own the move order. The gun crew follows the event clock.
 protected void HoldFire(AIGroup group)
 {
  if (!group) return;
  SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
  if (utility) utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
 }

 protected void ParkTiger()
 {
  if (m_DriverGroup && m_Move) m_DriverGroup.RemoveWaypoint(m_Move);
  if (m_Move) SCR_EntityHelper.DeleteEntityAndChildren(m_Move);
  CarControllerComponent car = CarControllerComponent.Cast(m_LodgeTank.FindComponent(CarControllerComponent));
  if (car) car.SetPersistentHandBrake(true);
 }

 void Advance()
 {
  if (m_Stopped || !m_LodgeTank || (!m_InPosition && !m_LodgeTarget)) return;
  BaseWorld world = GetGame().GetWorld();
  if (m_AdvanceStart == 0)
  {
   m_AdvanceStart = world.GetWorldTime();
   m_FieldPost = "5756 0 6012";
   if (m_First == 3) m_FieldPost = "5780 0 6013";
   m_FieldPost[1] = world.GetSurfaceY(m_FieldPost[0],m_FieldPost[2]);
   HoldFire(m_DriverGroup);
   HoldFire(m_LodgeGroup);
   return;
  }
  float elapsed = (world.GetWorldTime()-m_AdvanceStart)*0.001;
  if (elapsed < 2) return;
  DamageManagerComponent health = DamageManagerComponent.Cast(m_LodgeTank.FindComponent(DamageManagerComponent));
  if (health && health.GetState()==EDamageState.DESTROYED) { m_Stopped = true; return; }
  if (m_InPosition)
  {
   if (elapsed > 200 || !CheckDriver(elapsed)) m_Stopped = true;
   return;
  }
  if (!m_Pilot && m_DriverSeat && !m_Ordered) m_Pilot = SCR_ChimeraCharacter.Cast(m_DriverSeat.GetOccupant());
  Physics body = m_LodgeTank.GetPhysics();
  if (!body || elapsed > 150 || !CheckDriver(elapsed))
  {
   PrintFormat("WBTiger %1 stopped before arrival at %2 after %3",m_First,m_LodgeTank.GetOrigin(),elapsed);
   ParkTiger();
   m_Stopped = true;
   return;
  }
  if (!m_DriverSeat.GetOccupant()) return;
  if (!m_Ordered)
  {
   EntitySpawnParams sp = new EntitySpawnParams();
   sp.TransformMode = ETransformMode.WORLD;
   Math3D.MatrixIdentity4(sp.Transform);
   sp.Transform[3] = m_FieldPost;
   Resource move = Resource.Load("{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et");
   if (!move || !move.IsValid()) { m_Stopped = true; return; }
   m_Move = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(move,world,sp));
   if (!m_Move) { m_Stopped = true; return; }
   m_Move.SetCompletionRadius(5);
   CarControllerComponent car = CarControllerComponent.Cast(m_LodgeTank.FindComponent(CarControllerComponent));
   ChimeraAIVehicleControlComponent control = ChimeraAIVehicleControlComponent.Cast(m_LodgeTank.FindComponent(ChimeraAIVehicleControlComponent));
   if (car)
   {
    car.SetPersistentHandBrake(false);
    car.ForceStartEngine();
   }
   m_Ordered = true;
   m_DriverGroup.AddWaypoint(m_Move);
   if (control && control.GetControlAIAgent())
   {
    AICarMovementComponent motion = AICarMovementComponent.Cast(control.GetControlAIAgent().FindComponent(AICarMovementComponent));
    if (motion) motion.SetCruiseSpeed(16);
   }
  }
  array<AIAgent> drivers = {};
  m_DriverGroup.GetAgents(drivers);
  foreach (AIAgent driver : drivers)
  {
   if (!driver) continue;
   driver.PreventMaxLOD(5);
   if (!driver.IsAIActivated()) driver.ActivateAI();
  }
  vector pos = m_LodgeTank.GetOrigin();
  float remaining = vector.DistanceXZ(pos,m_FieldPost);
  vector tr[4];
  m_LodgeTank.GetTransform(tr);
  vector up = tr[1];
  float speed = body.GetVelocity().Length();
  if (remaining > 12 || up[1] < 0.90 || speed > 0.65) { m_Settled = 0; return; }
  m_Settled++;
  if (m_Settled < 3) return;
  ParkTiger();
  m_InPosition = true;
  PrintFormat("WBPanzer %1 arrived at %2 after %3 s",m_First,pos,elapsed);
 }

 void LodgeFire(int now)
 {
  if (!m_InPosition || m_LodgeIndex >= m_First+3 || !m_LodgeTank || !m_Effects || now < m_NextLodgeRound-2) return;
  m_LodgeTarget = m_Effects.LodgeTarget(m_LodgeIndex);
  if (!m_LodgeTarget) return;
  if (!m_LodgeTurret) FindLodgeGun(m_LodgeTank);
  if (!m_LodgeTurret) return;
  if (!m_LodgeSeat) m_LodgeSeat = m_LodgeTurret.GetCompartmentSlot();
  if (!m_LodgeSeat) return;
  SCR_ChimeraCharacter gunner = SCR_ChimeraCharacter.Cast(m_LodgeSeat.GetOccupant());
  if (!gunner || !gunner.GetCharacterController() || gunner.GetCharacterController().IsDead()) return;
  if (GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(gunner)>0) return;
  DamageManagerComponent health = DamageManagerComponent.Cast(m_LodgeTank.FindComponent(DamageManagerComponent));
  if (health && health.GetState() == EDamageState.DESTROYED) return;
  vector target = m_LodgeTarget.GetOrigin()+vector.Up*1.65;
  vector velocity = m_Effects.LodgeDestination(m_LodgeIndex) - m_LodgeTarget.GetOrigin();
  velocity[1] = 0;
  velocity.Normalize();
  float lead = vector.DistanceXZ(target,m_LodgeTank.GetOrigin())* (1000.0 / 360.0) / 773.0;
  if (m_First == 3)
   lead = vector.DistanceXZ(target,m_LodgeTank.GetOrigin()) * m_Effects.EastSpeed(m_LodgeIndex) / 773.0;
  target += velocity*lead;
  vector aim = m_LodgeTank.VectorToLocal(target-(m_LodgeTank.GetOrigin()+vector.Up*2.25)).VectorToAngles();
  vector rotation = aim*0.017453293;
  m_LodgeTurret.SetAimingAngles(rotation[0],rotation[1]);
  TurretComponent turret = m_LodgeTurret.GetTurretComponent();
  if (turret) turret.SetAimingRotation(rotation);
  if (now < m_NextLodgeRound) return;
  BaseWeaponManagerComponent weapons = m_LodgeTurret.GetWeaponManager();
  if (!weapons) return;
  vector muzzle[4];
  vector pivot = m_LodgeTank.GetOrigin()+vector.Up*2.25;
  vector bore = target-pivot;
  bore.Normalize();
  vector start = pivot+bore*5.2;
  if (weapons.GetCurrentMuzzleTransform(muzzle) && vector.Distance(muzzle[3],start)<1.75) start = muzzle[3];
  vector direction = target-start;
  direction.Normalize();
  EntitySpawnParams params = new EntitySpawnParams();
  params.TransformMode = ETransformMode.WORLD;
  Math3D.AnglesToMatrix(direction.VectorToAngles(),params.Transform);
  params.Transform[3] = start+direction*0.45;
  m_NextLodgeRound = now+7;
  if (m_First == 3) m_NextLodgeRound = now+8;
  Resource shell = Resource.Load("{F817439ADDC68A66}Prefabs/Weapons/Ammo/TigerH1/Ammo_PzGr.39.et");
  if (!shell || !shell.IsValid()) return;
  IEntity shot = GetGame().SpawnEntityPrefab(shell,GetGame().GetWorld(),params);
  if (!shot) return;
  ProjectileMoveComponent move = ProjectileMoveComponent.Cast(shot.FindComponent(ProjectileMoveComponent));
  if (!move) { SCR_EntityHelper.DeleteEntityAndChildren(shot); return; }
  move.Launch(direction,vector.Zero,1,shot,gunner,m_LodgeTank,null,null);
  m_Effects.LodgeReport(start,direction);
  m_LodgeShots++;
  PrintFormat("WBLodge target %1 round %2 of %3",m_LodgeIndex,m_LodgeShots,m_LodgeLimit);
  if (m_LodgeShots >= m_LodgeLimit)
  {
   // Delay the staged kill by the KwK projectile's flight time.
   int travelMs = Math.Max(1,Math.Round(1000*vector.Distance(start,target)/773));
   GetGame().GetCallqueue().CallLater(m_Effects.DestroyLodgeTank,travelMs,false,m_LodgeIndex);
   m_LodgeIndex++;
   m_LodgeShots = 0;
   m_LodgeLimit = ShotLimit();
  }
  PrintFormat("WBLodge round %1 from %2 to %3",now,start,target);
 }
}
