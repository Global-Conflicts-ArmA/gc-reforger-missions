// Rotate a local visual around the surveyed trunk base without editing the terrain layer.
class RZ_WestboundFallingTree
{
 protected IEntity m_Top;
 protected vector m_Base[4];
 protected vector m_Fall;
 protected float m_Start;
 protected float m_Duration;

 void Tip(IEntity tree, int index)
 {
  tree.GetWorldTransform(m_Base);
  if (!System.IsConsoleApp())
  {
   ResourceName path = "{BA127DDF78C65FFE}Assets/Vegetation/Tree/Carpinus_Betulus/T_Carpinus_betulus_1f.xob";
   if (index == 0) path = "{07A5F4B2FB079DCC}Assets/Vegetation/Tree/Carpinus_Betulus/T_Carpinus_betulus_3s.xob";
   Resource model = Resource.Load(path);
   if (!model || !model.IsValid()) return;
   VObject mesh = model.GetResource().ToVObject();
   if (!mesh) return;
   EntitySpawnParams sp = new EntitySpawnParams();
   sp.TransformMode = ETransformMode.WORLD;
   for (int j=0;j<4;j++) sp.Transform[j] = m_Base[j];
   m_Top = GetGame().SpawnEntity(GenericEntity,GetGame().GetWorld(),sp);
   if (!m_Top) return;
   m_Top.SetObject(mesh,"");
   m_Top.SetFlags(EntityFlags.VISIBLE);
   float yaw = -0.54+0.21*index;
   m_Fall = Vector(Math.Sin(yaw),0,Math.Cos(yaw));
   m_Start = GetGame().GetWorld().GetWorldTime()+index*65;
   m_Duration = 1650-index*115;
   GetGame().GetCallqueue().CallLater(TickFall,25,true);
  }
  tree.ClearFlags(EntityFlags.VISIBLE | EntityFlags.TRACEABLE,true);
  Physics body = tree.GetPhysics();
  if (body)
  {
   for (int i=0;i<body.GetNumGeoms();i++) body.SetGeomInteractionLayer(i,0);
   body.UpdateGeometries(0,0);
  }
 }

 protected void TickFall()
 {
  float u = Math.Clamp((GetGame().GetWorld().GetWorldTime()-m_Start)/m_Duration,0,1);
  if (!m_Top || u >= 1) GetGame().GetCallqueue().Remove(TickFall);
  if (!m_Top) return;
  float angle = 1.57*u*(0.35+0.65*u);
  float c = Math.Cos(angle);
  float s = Math.Sin(angle);
  vector tr[4];
  for (int i=0;i<3;i++)
  {
   vector v = m_Base[i];
   float along = vector.Dot(v,m_Fall);
   tr[i] = v+m_Fall*(along*(c-1)+v[1]*s)+vector.Up*(v[1]*(c-1)-along*s);
  }
  tr[3] = m_Base[3];
  m_Top.SetTransform(tr);
 }
}

// Client-side visuals only. The server resolves damage against wave members.
class RZ_WestboundFlightVisual
{
 protected IEntity m_Model;
 protected vector m_From;
 protected vector m_To;
 protected float m_Start;
 protected float m_Duration;

 protected float m_Fall;
 protected bool m_Sky;
 protected bool m_DistantRound;
 protected bool m_InUse;
 bool Busy() { return m_InUse; }
 protected bool m_Skip;
 protected vector m_Exit;

 // The same local mesh follows both legs. No projectile, hit or damage event.
 void DistantRound(vector origin, vector contact, vector exitPoint, bool ricochet)
 {
  m_DistantRound = true;
  m_Fall = 0;
  m_Skip = ricochet;
  m_Exit = exitPoint;
  Launch(origin,contact);
 }

 void Launch(vector origin, vector aim, int shellMs = 0, bool sky = false, int skyDuration = 1350)
 {
  ResourceName path = "{D807332FCA58B894}Assets/Weapons/Ammo/Tracers/Tracer_red.xob";
  m_Duration = 210;
  if (m_DistantRound) m_Duration = Math.Max(60,vector.Distance(origin,aim)*1.65);
  m_Sky = sky;
  if (sky)
  {
   path = "{A37E9A18066E204F}Assets/Weapons/Ammo/Tracers/Tracer_yellow.xob";
   m_Duration = skyDuration;
  }
  if (shellMs>0)
  {
   path = "{70EA02B8B882682C}Assets/Stuka/Bomb250.xob";
   m_Duration = shellMs;
   m_Fall = 4.905*(shellMs*0.001)*(shellMs*0.001);
  }
  if (!m_Model)
  {
   Resource model = Resource.Load(path);
   if (!model || !model.IsValid()) return;
   VObject mesh = model.GetResource().ToVObject();
   if (!mesh) return;
   EntitySpawnParams sp = new EntitySpawnParams();
   sp.TransformMode = ETransformMode.WORLD;
   Math3D.MatrixIdentity4(sp.Transform);
   sp.Transform[3] = origin;
   m_Model = GetGame().SpawnEntity(GenericEntity,GetGame().GetWorld(),sp);
   if (!m_Model) return;
   m_Model.SetObject(mesh,"");
  }
  m_InUse = true;
  m_Model.SetFlags(EntityFlags.VISIBLE);
  m_From = origin;
  m_To = aim;
  m_Start = GetGame().GetWorld().GetWorldTime();
  GetGame().GetCallqueue().CallLater(UpdateVisual,16,true);
  UpdateVisual();
 }

 protected void UpdateVisual()
 {
  float u = (GetGame().GetWorld().GetWorldTime()-m_Start)/m_Duration;
  if (m_Skip && u >= 1)
  {
   m_Skip = false;
   m_Start += m_Duration;
   m_From = m_To;
   m_To = m_Exit;
   m_Duration = vector.Distance(m_From,m_To)*2.65;
   m_Fall = 4.905*m_Duration*m_Duration*0.000001;
   u = (GetGame().GetWorld().GetWorldTime()-m_Start)/m_Duration;
  }
  if (!m_Model || u >= 1)
  {
   GetGame().GetCallqueue().Remove(UpdateVisual);
   m_InUse = false;
   if (m_Model && m_DistantRound)
   {
    m_Model.ClearFlags(EntityFlags.VISIBLE,true);
    return;
   }
   if (m_Model) SCR_EntityHelper.DeleteEntityAndChildren(m_Model);
   m_Model = null;
   return;
  }
  vector delta = m_To-m_From;
  vector tr[4];
  vector tangent = delta+vector.Up*(m_Fall*(1-2*u));
  Math3D.AnglesToMatrix(tangent.VectorToAngles(),tr);
  if (m_Sky)
  {
   float scale = Math.Clamp((1-u)*5,0.15,1);
   tr[0] = tr[0]*(3*scale);
   tr[1] = tr[1]*(3*scale);
   tr[2] = tr[2]*(9*scale);
  }
  if (m_DistantRound)
  {
   float glow = 1;
   if (!m_Skip) glow = Math.Clamp((1-u)*6,0.15,1);
   tr[0] = tr[0]*(1.7*glow);
   tr[1] = tr[1]*(1.7*glow);
   tr[2] = tr[2]*(4.6*glow);
  }
  tr[3] = m_From + delta*u + vector.Up*(m_Fall*u*(1-u));
  m_Model.SetTransform(tr);
 }
}

class RZ_WestboundEngineSource
{
 protected AudioHandle m_Engine = AudioHandle.Invalid;
 protected RplId m_AircraftId;
 protected IEntity m_Aircraft;
 protected int m_Checks;
 protected float m_ClosestRange = 800;


 protected bool m_Burning;
 protected bool m_Cut;
 protected ParticleEffectEntity m_Flame;
 protected ParticleEffectEntity m_Smoke;

 protected ParticleEffectEntity Attach(ResourceName effect, vector offset)
 {
  ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
  params.FollowParent = m_Aircraft;
  params.TransformMode = ETransformMode.LOCAL;
  Math3D.MatrixIdentity4(params.Transform);
  params.Transform[3] = offset;
  ParticleEffectEntity fx = ParticleEffectEntity.SpawnParticleEffect(effect,params);
  if (fx) fx.SetDeleteWhenStopped(true);
  return fx;
 }

 void TrailSmoke()
 {
  if (m_Aircraft && !m_Smoke)
   m_Smoke = Attach("{30B678ED32C177C2}Particles/Vehicle/Helicopter/Helicopter_Smoke_Damaged.ptc","0 1.1 2.6");
 }

 void BurnRightWing()
 {
  Silence();
  if (!m_Aircraft) return;
  m_Flame = Attach("{93CAB5E5559B5C32}Particles/Vehicle/Vehicle_fire_engine_big.ptc","5 0 0");
  m_Smoke = Attach("{30B678ED32C177C2}Particles/Vehicle/Helicopter/Helicopter_Smoke_Damaged.ptc","5 0 -0.5");
 }

 void Silence()
 {
  m_Cut = true;
  FadeEngine();
 }

 protected ResourceName m_EngineProject;

 void Start(RplId id, IEntity plane, int slot)
 {
  m_Burning = slot == 9;
  // Only the opening formation gets the longer engine fade.
  if (slot >= 0 && slot <= 8)
   m_EngineProject = "{A74B9F3DE36C0019}worlds/Reznov/Westbound/WBStukaOpening.acp";
  else
   m_EngineProject = "{A74B9F3DE36C0003}worlds/Reznov/Westbound/WBStuka.acp";
  m_Aircraft = plane;
  BeginEngineAudio(id);
 }

 protected void BeginEngineAudio(RplId id)
 {
  m_AircraftId = id;
  m_Checks = 0;
  AudioSystem.PlayEventInitialize(m_EngineProject);
  GetGame().GetCallqueue().CallLater(EngineAudio,25,true);
 }

 protected void FadeEngine()
 {
  if (m_Engine != AudioHandle.Invalid)
   AudioSystem.TerminateSoundFadeOut(m_Engine,true,5.0);
  m_Engine = AudioHandle.Invalid;
 }

 void StopEngineAudio()
 {
  GetGame().GetCallqueue().Remove(EngineAudio);
  FadeEngine();
  if (m_Flame) m_Flame.StopEmission();
  if (m_Smoke) m_Smoke.StopEmission();
  m_Aircraft = null;
 }

 protected void EngineAudio()
 {
  m_Checks++;
  if (m_Checks > 4000 || !GetGame().InPlayMode()) { StopEngineAudio(); return; }
  if (!m_Aircraft)
  {
   RplComponent net = RplComponent.Cast(Replication.FindItem(m_AircraftId));
   if (net) m_Aircraft = net.GetEntity();
   if (!m_Aircraft)
   {
    if (m_Engine != AudioHandle.Invalid) StopEngineAudio();
    return;
   }
  }
  if (m_Burning)
  {
   m_Burning = false;
   m_Flame = Attach("{93CAB5E5559B5C32}Particles/Vehicle/Vehicle_fire_engine_big.ptc","-4.4 1.45 0.45");
   m_Smoke = Attach("{30B678ED32C177C2}Particles/Vehicle/Helicopter/Helicopter_Smoke_Damaged.ptc","0 2.05 3.65");
   PrintFormat("WBLoss wing %1 engine %2",m_Flame,m_Smoke);
  }
  if (m_Cut) return;
  vector tr[4];
  m_Aircraft.GetWorldTransform(tr);
  float range = AudioSystem.GetDistance(tr[3]);
  // Follow the replicated plane with one spatial emitter per listener.
  if (m_Engine == AudioHandle.Invalid)
  {
   if (range >= 800 || m_Checks % 12 != 0) return;
   ResourceName project = m_EngineProject;
   float audible = AudioSystem.IsAudible(project,"SOUND_WB_STUKA",tr[3]);
   if (audible < 0) return;
   m_Engine = AudioSystem.PlayEvent(project,"SOUND_WB_STUKA",tr);
   PrintFormat("WBEngine start %1 at %2 m",m_Engine,range);
   if (m_Engine == AudioHandle.Invalid) return;
  }
  // WBStuka uses 1/r attenuation. Shorten the audio path by up to 37%
  // during a dive while preserving bearing and real range for start/stop.
  float dive = Math.Clamp((-tr[2][1] - 0.10) / 0.35, 0.0, 1.0);
  if (dive > 0 && range > 35)
  {
   vector camera[4];
   GetGame().GetWorld().GetCurrentCamera(camera);
   float fraction = Math.Max(35.0 / range, 1.0 - 0.37 * dive);
   tr[3] = camera[3] + (tr[3] - camera[3]) * fraction;
  }
  AudioSystem.SetSoundTransformation(m_Engine,tr);
  // Start the tail while the departing aircraft is still audible.
  // Each plane makes one pass. Silence prevents a second loop during the fade.
  m_ClosestRange = Math.Min(m_ClosestRange,range);
  if (range >= 800 || (range >= 500 && range > m_ClosestRange + 50)) Silence();
 }

}

[ComponentEditorProps(category: "Westbound")]
class RZ_WestboundEffectsClass : ScriptComponentClass {}
class RZ_WestboundEffects : ScriptComponent
{
 // Stable formation slots let each client track and retire engines independently.
 protected ref map<int,ref RZ_WestboundEngineSource> m_Engines = new map<int,ref RZ_WestboundEngineSource>();

 void TrackStuka(int slot, IEntity plane)
 {
  RplId id = RplId.Invalid();
  if (plane)
  {
   RplComponent net = RplComponent.Cast(plane.FindComponent(RplComponent));
   if (net) id = net.Id();
  }
  Rpc(ReceiveStuka,slot,id);
  if (!System.IsConsoleApp()) LocalEngine(slot,id,plane);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveStuka(int slot, RplId id)
 {
  LocalEngine(slot,id,null);
 }

 protected void LocalEngine(int slot, RplId id, IEntity plane)
 {
  RZ_WestboundEngineSource source = m_Engines.Get(slot);
  if (source)
  {
   source.StopEngineAudio();
   m_Engines.Remove(slot);
  }
  if (!plane && !id.IsValid()) return;
  source = new RZ_WestboundEngineSource();
  m_Engines.Set(slot,source);
  source.Start(id,plane,slot);
 }

 void CutMotor()
 {
  Rpc(ReceiveCutMotor);
  if (!System.IsConsoleApp()) ReceiveCutMotor();
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveCutMotor()
 {
  RZ_WestboundEngineSource source = m_Engines.Get(9);
  if (source) source.Silence();
 }

 void Crash(vector site)
 {
  Rpc(ReceiveCrash,site);
  if (!System.IsConsoleApp()) ReceiveCrash(site);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveCrash(vector site)
 {
  ParticleEffectEntitySpawnParams fx = new ParticleEffectEntitySpawnParams();
  fx.TransformMode = ETransformMode.WORLD;
  Math3D.MatrixIdentity4(fx.Transform);
  fx.Transform[3] = site;
  ParticleEffectEntity blast = ParticleEffectEntity.SpawnParticleEffect("{7406A7D9F088C38D}Particles/Vehicle/Helicopter/Helicopter_Explosion.ptc",fx);
  VehicleBlastSound(site);
  PrintFormat("WBLoss impact %1",blast);
 }


 protected Widget m_WBCard;
 protected float m_WBCardStart;
 protected void WatchOpening()
 {
  GC_LobbyManager lobby = GC_LobbyManager.GetManager();
  if (!lobby || lobby.GetLobbyPhase() != SCR_EGameModeState.GAME) return;
  // Wait for GC's replicated game clock before deciding whether this is a late join.
  int phaseSeconds = lobby.GetPhaseElapsedSeconds();
  if (phaseSeconds < 0 || !GetGame().GetWorkspace()) return;
  GetGame().GetCallqueue().Remove(WatchOpening);
  if (phaseSeconds > 12) return;
  m_WBCard = GetGame().GetWorkspace().CreateWidgets("{A74B9F3DE36F9071}UI/layouts/Reznov/Westbound1944.layout");
  if (!m_WBCard) return;
  m_WBCardStart = GetGame().GetWorld().GetWorldTime();
  Print("WB opening title started");
  GetGame().GetCallqueue().CallLater(AnimateOpening,25,true);
 }

 protected void AnimateOpening()
 {
  float elapsed = (GetGame().GetWorld().GetWorldTime()-m_WBCardStart)*0.001;
  if (!m_WBCard || elapsed>=10)
  {
   GetGame().GetCallqueue().Remove(AnimateOpening);
   if (m_WBCard) m_WBCard.RemoveFromHierarchy();
   m_WBCard = null;
   return;
  }
  for (int i=0;i<5;i++)
  {
   Widget line = m_WBCard.FindAnyWidget("Line"+i.ToString());
   float delay = 0.35+i*0.82;
   if (i==4) delay=4.6;
   float fraction = Math.Clamp((elapsed-delay)/1.05,0,1);
   if (line) line.SetOpacity(fraction*fraction*(3-2*fraction));
  }
  m_WBCard.SetOpacity(Math.Clamp((10-elapsed)/1.7,0,1));
 }

 void ~RZ_WestboundEffects()
 {
  if (m_WBCard) m_WBCard.RemoveFromHierarchy();
 }

 // Local scenery only. Replicated mode creation also covers late joiners.
 override void OnPostInit(IEntity owner)
 {
  super.OnPostInit(owner);
  if (GetGame().InPlayMode() && !System.IsConsoleApp()) GetGame().GetCallqueue().CallLater(WatchOpening,100,true);
  if (GetGame().InPlayMode()) GetGame().GetCallqueue().CallLater(StageLodgeTargets,1000,false);
  if (GetGame().InPlayMode() && Replication.IsServer())
   GetGame().GetCallqueue().CallLater(ApplyMorning,1500,false);
  if (GetGame().InPlayMode() && !System.IsConsoleApp())
  {
   GetGame().GetCallqueue().CallLater(PlaceFires, 1800, false);
   AudioSystem.PlayEventInitialize("{F2C321427F210363}Sounds/Weapons/Ammo/Shells/105mm_M1/FH_Ammo_Shell_105mm_HE_Explosion.acp");
   GetGame().GetCallqueue().CallLater(KeepRain,5000,true);
  }
 }

 // Keep client precipitation active after lobby transitions and late joins.
 protected void KeepRain()
 {
  if (!GetGame().InPlayMode() || !GetOwner()) { GetGame().GetCallqueue().Remove(KeepRain); return; }
  ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
  if (!world) return;
  TimeAndWeatherManagerEntity sky = world.GetTimeAndWeatherManager();
  if (sky && sky.GetRainIntensity() < 0.49) sky.SetRainIntensityOverride(true,0.5);
 }

 void ApplyMorning()
 {
  if (!Replication.IsServer()) return;
  ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
  if (!world) return;
  TimeAndWeatherManagerEntity sky = world.GetTimeAndWeatherManager();
  if (!sky) return;
  int year,month,day;
  sky.GetDate(year,month,day);
  if (year != 1944 || month != 6 || day != 24) sky.SetDate(1944,6,24);
  sky.GetDate(year,month,day);
  PrintFormat("WBDate scenario %1/%2/%3",year,month,day);
  sky.SetHoursMinutesSeconds(5,15,0);
  sky.SetIsDayAutoAdvanced(false);
  // Belleau defaults to Clear, even when a precipitation override is set.
  sky.ForceWeatherTo(true,"Rainy",0);
  sky.SetFogAmountOverride(true,0.25);
  sky.SetFogHeightDensityOverride(true,0.25);
  sky.SetRainIntensityOverride(true,0.5);
  sky.SetCurrentWetness(0.5);
  GetGame().GetCallqueue().CallLater(CheckLocalSky,2500,false);
  // The scenario wind slider spans 0 to 20 m/s.
  sky.SetWindSpeedOverride(true,2);
  PrintFormat("WBMorning hour %1 fog %2 density %3 rain %4 wind %5",sky.GetTimeOfTheDay(),sky.GetFogAmount(),sky.GetFogHeightDensity(),sky.GetRainIntensity(),sky.GetWindSpeed());
 }

 protected void CheckLocalSky()
 {
  ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
  if (!world) return;
  TimeAndWeatherManagerEntity sky = world.GetTimeAndWeatherManager();
  if (!sky) return;
  LocalWeatherSituation localSky = new LocalWeatherSituation();
  vector site = Vector(5674,world.GetSurfaceY(5674,6510)+1.7,6510);
  if (sky.TryGetCompleteLocalWeather(localSky,1,site))
   PrintFormat("WBSky MSR %1 overcast %2 rain %3 fog %4 wet %5",sky.GetCurrentWeatherState().GetStateName(),localSky.GetOvercast(),localSky.GetRainIntensity(),localSky.GetFog(),localSky.GetWetness());
 }

 protected void PlaceFires()
 {
  BaseWorld w = GetGame().GetWorld();
  if (!w) return;
  EntitySpawnParams ambience = new EntitySpawnParams();
  ambience.TransformMode = ETransformMode.WORLD;
  Math3D.MatrixIdentity4(ambience.Transform);
  ambience.Transform[3] = Vector(6390,w.GetSurfaceY(6390,6040)+4,6040);
  Resource distant = Resource.Load("{9F30DB750634F493}Prefabs/Sounds/BattleAmbience/FH_BattleAmbience_DistantArtillery.et");
  if (distant && distant.IsValid()) GetGame().SpawnEntityPrefabLocal(distant,w,ambience);
  // Forest fringe, eight high ruin surfaces and two rubble heaps.
  array<vector> sites = {"5995 0 6667",
   "5622.23 131.64 6482.12","5727.48 123.61 6460.8","5705.2 132.57 6384.86",
   "5715.31 129.001 6338.55","5693.88 126.123 6435.63","5560.37 128.654 6463.27",
   "5612.21 121.276 6520.08","5592.92 124.915 6459.09",
   "5692.96 110.65 6559.9","5634.77 118.4 6511.33"};
  // Shell-damaged birches on the east side of the southern MSR.
  array<vector> debris = {"5809.1 0 6297.1","5817.2 0 6244.4"};
  Resource branches = Resource.Load("{316C84B0306B198C}Prefabs/Vegetation/Plant/c_branches_debris_large_01.et");
  foreach (vector patch : debris)
  {
   patch[1] = w.GetSurfaceY(patch[0],patch[2]);
   EntitySpawnParams litter = new EntitySpawnParams();
   litter.TransformMode = ETransformMode.WORLD;
   Math3D.MatrixIdentity4(litter.Transform);
   litter.Transform[3] = patch;
   if (branches && branches.IsValid()) GetGame().SpawnEntityPrefabLocal(branches,w,litter);
   sites.Insert(patch);
  }
  int count = 0;
  foreach (vector site : sites)
  {
   if (site[1] == 0) site[1] = w.GetSurfaceY(site[0],site[2]);
   ParticleEffectEntitySpawnParams settings = new ParticleEffectEntitySpawnParams();
   settings.TransformMode = ETransformMode.WORLD;
   settings.Transform[3] = site + vector.Up * 0.08;
   ParticleEffectEntity fx = ParticleEffectEntity.SpawnParticleEffect("{C0E2E7DC28B71E2C}Particles/Enviroment/Campfire_medium_normal.ptc",settings);
   if (!fx) continue;
   Particles particles = fx.GetParticles();
   if (!particles) continue;
   particles.MultParam(-1,EmitterParam.BIRTH_RATE,0.5);
   count++;
  }
  PrintFormat("Westbound scenery fires at half rate %1",count);
 }

 protected void FireReport(vector origin, ResourceName sound)
 {
  if (!GetGame().InPlayMode()) return;
  BaseWorld world = GetGame().GetWorld();
  if (!world) return;
  vector camera[4];
  world.GetCurrentCamera(camera);
  float distance = vector.Distance(origin,camera[3]);
  vector transform[4];
  Math3D.MatrixIdentity4(transform);
  transform[3] = origin;
  array<string> signals = {"Distance","UnderPlayerControl","IsADS","NotInCabin"};
  array<float> values = {distance,0,0,1};
  AudioSystem.PlayEvent(sound,"SOUND_SHOT",transform,signals,values);
 }

 // Expand a burst only as it starts. No reports beyond the 52-second cutoff.
 protected void FireBurst(vector origin, ResourceName sound, int shots, int interval, int remaining, int tracerSeed = 0)
 {
  RandomGenerator pattern;
  vector muzzle = origin;
  float bearing;
  if (tracerSeed > 0)
  {
   pattern = new RandomGenerator();
   pattern.SetSeed(tracerSeed);
   muzzle = muzzle+Vector(pattern.RandInt(-14,15),0,pattern.RandInt(-12,13));
   muzzle[1] = GetGame().GetWorld().GetSurfaceY(muzzle[0],muzzle[2])+1.6;
   bearing = pattern.RandInt(4,42);
  }
  int next = 0;
  for (int k = 0; k < shots && k * interval < remaining; k++)
  {
   int delay = 1+k*interval;
   GetGame().GetCallqueue().CallLater(FireReport,delay,false,origin,sound);
   if (!pattern || k != next) continue;
   if (interval == 50) next += pattern.RandInt(4,7);
   else next += pattern.RandInt(1,3);
   GetGame().GetCallqueue().CallLater(FireTrace,delay,false,muzzle,bearing,pattern.RandInt(1,1000000));
  }
 }

 // Reuse local streak meshes across bursts. Never delete a background tracer mid-frame.
 protected ref array<ref RZ_WestboundFlightVisual> m_FirePool = {};
 protected void FireTrace(vector muzzle,float bearing,int seed)
 {
  if (!GetGame().InPlayMode()) return;
  BaseWorld world = GetGame().GetWorld();
  if (!world) return;
  RandomGenerator rng = new RandomGenerator();
  rng.SetSeed(seed);
  float az = (bearing+rng.RandInt(-4,5))*0.017453293;
  vector direction = Vector(Math.Cos(az),0,-Math.Sin(az));
  bool high = muzzle[2] > 6800 && rng.RandInt(0,5) == 0;
  bool bounce = !high && rng.RandInt(0,100) < 42;
  float distance = rng.RandInt(150,281);
  vector end = muzzle+direction*distance;
  end[1] = world.GetSurfaceY(end[0],end[2]);
  if (high) end[1] = Math.Max(muzzle[1],end[1])+rng.RandInt(65,146);
  // Stop at the first rise on the actual terrain, even on the downhill lodge approach.
  for (int i = 1; i <= 48; i++)
  {
   vector sample = muzzle+(end-muzzle)*(i/48.0);
   float surface = world.GetSurfaceY(sample[0],sample[2])+0.08;
   if (sample[1] > surface) continue;
   sample[1] = surface;
   end = sample;
   break;
  }
  vector away = end;
  if (bounce)
  {
   float deflect = Math.Clamp(az+rng.RandInt(-7,8)*0.017453293,0,0.78539816);
   float carry = rng.RandInt(125,241);
   away = end+Vector(Math.Cos(deflect),0,-Math.Sin(deflect))*carry;
   away[1] = Math.Max(end[1],world.GetSurfaceY(away[0],away[2]))+rng.RandInt(42,106);
  }
  foreach (RZ_WestboundFlightVisual item : m_FirePool)
  {
   if (item.Busy()) continue;
   item.DistantRound(muzzle,end,away,bounce);
   return;
  }
  if (m_FirePool.Count()>=12) return;
  RZ_WestboundFlightVisual trace = new RZ_WestboundFlightVisual();
  m_FirePool.Insert(trace);
  trace.DistantRound(muzzle,end,away,bounce);
 }

 protected void BackgroundFire(int seed)
 {
  BaseWorld w = GetGame().GetWorld();
  if (!w) return;
  RandomGenerator rng = new RandomGenerator();
  rng.SetSeed(seed);
  // World positions match WBPlatoonLodge and WBPlatoonGivry. Camera only affects attenuation.
  vector center = "5664 0 5775";
  vector lateral = "1 0 0";
  if (seed % 2 == 1)
  {
   center = "6233 0 6930";
   lateral = "0.707107 0 -0.707107";
  }
  vector soviet = center - lateral * 14;
  vector german = center + lateral * 14;
  soviet[1] = w.GetSurfaceY(soviet[0],soviet[2]) + 2;
  german[1] = w.GetSurfaceY(german[0],german[2]) + 2;
  ResourceName ppsh = "{C0A90F246CC742E2}Sounds/Weapons/Rifles/PPSh41/Weapons_Rifles_PPSh41_Shot.acp";
  ResourceName mg = "{F9F75A3FF26FFF72}Sounds/Weapons/Machineguns/MG42/Weapons_Machineguns_MG42_Shot.acp";
  ResourceName kar = "{33DBED912B1682F7}Sounds/Weapons/Rifles/K98k/Weapons_Rifles_K98k_Shot.acp";
  ResourceName gewehr = "{53913F0C586E7020}Sounds/Weapons/Rifles/G43/Weapons_Rifles_G43_Shot.acp";
  ResourceName stg = "{7DC7974260BA815F}Sounds/Weapons/Machineguns/STG44/Weapons_Rifles_STG44_Shot.acp";
  int at = 1;
  int groupIndex = 0;
  int durationMs = 52000;
  while (at < durationMs - 3000)
  {
   int red = at;
   int blue = at;
   if (rng.RandInt(0,2) == 0) blue += rng.RandInt(250,1550);
   else red += rng.RandInt(250,1550);
   GetGame().GetCallqueue().CallLater(FireBurst,red,false,soviet,ppsh,rng.RandInt(6,20),67,durationMs - red,0);
   if (rng.RandInt(0,3) != 0)
   {
    int reply = red + rng.RandInt(1450,2600);
    if (reply < durationMs - 1000)
     GetGame().GetCallqueue().CallLater(FireBurst,reply,false,soviet,ppsh,rng.RandInt(4,12),67,durationMs - reply,0);
   }
   if (groupIndex % 3 == 0)
    GetGame().GetCallqueue().CallLater(FireBurst,blue,false,german,mg,rng.RandInt(19,61),50,durationMs - blue,seed+groupIndex*31+1);
   else
    GetGame().GetCallqueue().CallLater(FireBurst,blue,false,german,stg,rng.RandInt(3,10),105,durationMs - blue,0);
   int rifle = at + rng.RandInt(350,2300);
   if (groupIndex % 2 == 0)
    GetGame().GetCallqueue().CallLater(FireBurst,rifle,false,german,kar,rng.RandInt(1,3),1750,durationMs - rifle,seed+groupIndex*31+2);
   else
    GetGame().GetCallqueue().CallLater(FireBurst,rifle,false,german,gewehr,rng.RandInt(2,5),rng.RandInt(210,430),durationMs - rifle,seed+groupIndex*31+3);
   groupIndex++;
   at += rng.RandInt(2750,5800);
  }
  // A short final volley gives the quiet interval a distinct start.
  if (rng.RandInt(0,2) == 0)
   GetGame().GetCallqueue().CallLater(FireBurst,durationMs - 800,false,soviet,ppsh,12,67,800,0);
  else
   GetGame().GetCallqueue().CallLater(FireBurst,durationMs - 800,false,german,stg,8,105,800,0);
 }

 protected void OpeningBarrage()
 {
  // Crater floors in the field under the central eastern attack arrow.
  array<vector> targets = {
   "5858 0 6474",
   "5895 0 6455",
   "5818 0 6484",
   "5841 0 6405",
   "5884 0 6494",
   "5875 0 6411",
   "5835 0 6455",
   "5847 0 6509",
   "5866 0 6362",
   "5908 0 6358",
   "5822 0 6545",
   "5849 0 6551",
   "5865 0 6591",
   "5833 0 6577",
   // Finish in open ground south of the crater strip.
   "5970 0 6240","5900 0 6220","5860 0 6190","5930 0 6200"
  };
  // Offsets from T+20. Final impact at T+170.
  array<int> seconds = {0,10,18,27,37,42,52,60,69,79,88,97,106,114,124,132,141,150};
  foreach (int i, vector target : targets)
   GetGame().GetCallqueue().CallLater(Impact,1 + seconds[i] * 1000,false,target,false,true,0);
 }

 protected void WesternSalvo(int sequence)
 {
  array<vector> field = {"5380 0 6488","5462 0 6557","5298 0 6446","5426 0 6396","5320 0 6549","5500 0 6477","5385 0 6609","5476 0 6417","5247 0 6522"};
  array<vector> ruins = {"5560.37 128.65 6463.27","5612.21 121.28 6520.08","5647.86 115.74 6540.67","5715.31 129 6338.55"};
  int index = sequence % 5;
  int batch = sequence / 5;
  if (index == 4) Impact(ruins[(batch / 2) % ruins.Count()],false,true,0);
  else Impact(field[(batch * 4 + index) % field.Count()],false,true,0);
 }

 // Clients render the same impact. Only the server handles wave infantry damage.
 protected ref array<ref RZ_WestboundFlightVisual> m_RaidVisuals = {};

 // One seed per salvo keeps positions and timing identical on all clients.

 // The advance shares one clock. Each wreck persists at its own final world position.
 [RplProp(onRplName: "SyncLodgeTank")]
 protected int m_LodgeMotion;
 [RplProp(onRplName: "SyncLodgeTank")]
 protected vector m_LodgeWreck0;
 [RplProp(onRplName: "SyncLodgeTank")]
 protected vector m_LodgeWreck1;
 [RplProp(onRplName: "SyncLodgeTank")]
 protected vector m_LodgeWreck2;
 [RplProp(onRplName: "SyncLodgeTank")]
 protected vector m_LodgeWreck3;
 [RplProp(onRplName: "SyncLodgeTank")]
 protected vector m_LodgeWreck4;
 [RplProp(onRplName: "SyncLodgeTank")]
 protected vector m_LodgeWreck5;
 protected float m_LodgeClock;
 protected bool m_LodgeRunning;
 protected ref array<vector> m_LodgeStart = {"6205 0 6385","6265 0 6402","6235 0 6429","6276 0 6304","6350 0 6292","6298 0 6360"};

 // Separate lanes through the grove toward the Belleau trench line.
 protected ref array<vector> m_LodgeEnds = {"5800 0 6421", "5800 0 6430", "5800 0 6519", "5800 0 6362", "5800 0 6418", "5800 0 6377"};
 vector LodgeDestination(int index)
 {
  return m_LodgeEnds[index];
 }

 // Keep the eastern formation moving through its 1/3/1 sequence.
 float EastSpeed(int index)
 {
  if (index == 3) return 2.78;
  if (index == 4) return 2.52;
  return 2.45;
 }

 protected string LodgeSuffix(int index)
 {
  if (index == 0) return "";
  return index.ToString();
 }

 IEntity LodgeTarget(int index)
 {
  return GetGame().GetWorld().FindEntityByName("WBStaticT34"+LodgeSuffix(index));
 }

 // Keep the static T-34s below the field until DriveLodgeTank puts them on their routes.
 protected void StageLodgeTargets()
 {
  if (!GetGame().InPlayMode() || m_LodgeMotion > 0) return;
  for (int i=0;i<m_LodgeStart.Count();i++)
  {
   IEntity target = LodgeTarget(i);
   if (!target) continue;
   vector pos = m_LodgeStart[i];
   pos[1] = 45;
   target.SetOrigin(pos);
   target.Update();
  }
 }

 void StartLodgeAdvance(int now)
 {
  if (m_LodgeMotion != 0) return;
  m_LodgeMotion = Math.Max(1,now);
  Replication.BumpMe();
  SyncLodgeTank();
 }

 protected void SyncLodgeTank()
 {
  if (!GetGame().InPlayMode() || m_LodgeMotion <= 0) return;
  BaseWorld world = GetGame().GetWorld();
  if (!world) return;
  if (!m_LodgeRunning)
  {
   GC_LobbyManager lobby = GC_LobbyManager.GetManager();
   int elapsed = 0;
   if (lobby) elapsed = Math.Max(0,lobby.GetPhaseElapsedSeconds()-m_LodgeMotion);
   m_LodgeClock = world.GetWorldTime()-1000*elapsed;
   m_LodgeRunning = true;
   GetGame().GetCallqueue().CallLater(DriveLodgeTank,50,true);
  }
  for (int i=0;i<m_LodgeStart.Count();i++)
  {
   vector wreck = LodgeWreck(i);
   if (wreck[0]<=0) continue;
   IEntity tank = LodgeTarget(i);
   if (tank) SCR_EntityHelper.DeleteEntityAndChildren(tank);
   IEntity hull = world.FindEntityByName("WBLodgeHull"+LodgeSuffix(i));
   if (!hull) continue;
   hull.SetOrigin(wreck-vector.Up*0.03);
   hull.Update();
  }
  DriveLodgeTank();
 }

 protected vector LodgeWreck(int i)
 {
  if (i==0) return m_LodgeWreck0;
  if (i==1) return m_LodgeWreck1;
  if (i==2) return m_LodgeWreck2;
  if (i==3) return m_LodgeWreck3;
  if (i==4) return m_LodgeWreck4;
  return m_LodgeWreck5;
 }

 protected void DriveLodgeTank()
 {
  BaseWorld world = GetGame().GetWorld();
  if (!world || !GetGame().InPlayMode() || (m_LodgeWreck2[0]>0 && m_LodgeWreck5[0]>0))
  {
   GetGame().GetCallqueue().Remove(DriveLodgeTank);
   return;
  }
  float travel = (world.GetWorldTime()-m_LodgeClock)/360.0;
  for (int i=0;i<m_LodgeStart.Count();i++)
  {
   vector stopped = LodgeWreck(i);
   if (stopped[0]>0) continue;
   IEntity tank = LodgeTarget(i);
   if (!tank) continue;
   vector origin = m_LodgeStart[i];
   vector dest = LodgeDestination(i);
   vector dir = dest-origin;
   dir.Normalize();
   float distance = Math.Min(travel,vector.DistanceXZ(origin,dest));
   if (i >= 3)
   {
    // Hold on the field side of the MSR even if the gun is delayed.
    float limit = 273;
    if (i == 4) limit = 308;
    if (i == 5) limit = 319;
    distance = Math.Min(travel * 0.36 * EastSpeed(i),limit);
   }
   vector loc = origin+dir*distance;
   loc[1] = world.GetSurfaceY(loc[0],loc[2])-0.06;
   tank.SetOrigin(loc);
   tank.Update();
  }
  if (travel>=450) GetGame().GetCallqueue().Remove(DriveLodgeTank);
 }

 void DestroyLodgeTank(int index)
 {
  vector stopped = LodgeWreck(index);
  if (!Replication.IsServer() || m_LodgeMotion <= 0 || stopped[0]>0) return;
  IEntity tank = LodgeTarget(index);
  if (!tank) return;
  vector site = tank.GetOrigin();
  if (index==0) m_LodgeWreck0 = site;
  else if (index==1) m_LodgeWreck1 = site;
  else if (index==2) m_LodgeWreck2 = site;
  else if (index==3) m_LodgeWreck3 = site;
  else if (index==4) m_LodgeWreck4 = site;
  else m_LodgeWreck5 = site;
  Replication.BumpMe();
  SyncLodgeTank();
  Rpc(ReceiveLodgeBlast,site,index);
  if (!System.IsConsoleApp()) ReceiveLodgeBlast(site,index);
  PrintFormat("WBLodge wreck %1 at %2",index,site);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveLodgeBlast(vector site,int index)
 {
  IEntity intact = LodgeTarget(index);
  if (intact) intact.ClearFlags(EntityFlags.VISIBLE,true);
  ReceiveForestCrash(site+vector.Up*1.6,false);
  Impact(site+vector.Up*0.5,false,false,0);
  GetGame().GetCallqueue().CallLater(Impact,145,false,site+Vector(0.7,2.6,-0.5),false,false,0);
  Resource model = Resource.Load("{379639313427A64B}t34turretnew.xob");
  if (!model || !model.IsValid()) return;
  VObject mesh = model.GetResource().ToVObject();
  if (!mesh) return;
  vector origin = site+vector.Up*2.0;
  EntitySpawnParams sp = new EntitySpawnParams();
  sp.TransformMode = ETransformMode.WORLD;
  Math3D.MatrixIdentity4(sp.Transform);
  sp.Transform[3] = origin;
  IEntity turret = GetGame().SpawnEntity(GenericEntity,GetGame().GetWorld(),sp);
  if (!turret) return;
  turret.SetObject(mesh,"");
  turret.SetFlags(EntityFlags.VISIBLE);
  TossLodgeTurret(turret,origin,GetGame().GetWorld().GetWorldTime(),index);
 }

 // A second blast can occur mid-flight. Each turret schedules only its own next frame.
 protected void TossLodgeTurret(IEntity turret,vector origin,float start,int index)
 {
  if (!turret || !GetGame().InPlayMode()) return;
  BaseWorld world = GetGame().GetWorld();
  float t = Math.Clamp((world.GetWorldTime()-start)*0.001,0,6);
  vector pt = origin+Vector(2.7*t,19*t-4.905*t*t,-2.05*t);
  float ground = world.GetSurfaceY(pt[0],pt[2]);
  vector tr[4];
  if (t < 6 && (t < 2 || pt[1] > ground+0.4))
  {
   Math3D.AnglesToMatrix(Vector(-90+123*t,180*t,92*t),tr);
   tr[3] = pt;
   turret.SetTransform(tr);
   turret.Update();
   GetGame().GetCallqueue().CallLater(TossLodgeTurret,16,false,turret,origin,start,index);
   return;
  }
  Math3D.AnglesToMatrix(Vector(-90+123*t,0,8),tr);
  pt[1] = ground;
  tr[3] = pt;
  turret.SetTransform(tr);
  turret.Update();
  vector lo,hi;
  turret.GetWorldBounds(lo,hi);
  pt[1] = pt[1]+ground-lo[1]-0.06;
  tr[3] = pt;
  turret.SetTransform(tr);
  turret.Update();
  turret.GetWorldBounds(lo,hi);
  PrintFormat("WBLodge turret %1 landed after %2 s, ground offset %3",index,t,lo[1]-ground);
 }

 void LodgeReport(vector origin,vector direction)
 {
  Rpc(ReceiveLodgeReport,origin,direction);
  if (!System.IsConsoleApp()) ReceiveLodgeReport(origin,direction);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveLodgeReport(vector origin,vector direction)
 {
  ParticleEffectEntitySpawnParams fx = new ParticleEffectEntitySpawnParams();
  fx.TransformMode = ETransformMode.WORLD;
  Math3D.AnglesToMatrix(direction.VectorToAngles(),fx.Transform);
  fx.Transform[3] = origin;
  ParticleEffectEntity flash = ParticleEffectEntity.SpawnParticleEffect("{39EA657B13F1E3D6}Particles/Weapons/Muzzle_120mm_Cannon.ptc",fx);
  if (flash) flash.SetDeleteWhenStopped(true);
  FireReport(origin,"{218D4E6555DD7ECA}Sounds/Weapons/HeavyWeapons/2A46/Weapons_HeavyWeapons_2A46_Shot.acp");
 }

 void SkyFire()
 {
  int seed = Math.RandomInt(1,1000000);
  Rpc(ReceiveSkyFire,seed);
  if (!System.IsConsoleApp()) ReceiveSkyFire(seed);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveSkyFire(int seed)
 {
  array<vector> sites = {
   "6945 0 6054","6852 0 6100","6999 0 6170","6719 0 6239",
   "6862 0 6266","6653 0 6349","6956 0 6381","6761 0 6433",
   "6931 0 6486","6875 0 6550","6992 0 6581","6836 0 6626",
   "6621 0 6678","6544 0 6731","6421 0 6662","6580 0 6549"
  };
  RandomGenerator rng = new RandomGenerator();
  rng.SetSeed(seed);
  int count = rng.RandInt(1,5);
  for (int i=0; i<count; i++)
  {
   int index = rng.RandInt(0,sites.Count());
   vector site = sites[index];
   sites.Remove(index);
   site[1] = GetGame().GetWorld().GetSurfaceY(site[0],site[2])+3;
   vector target = Vector(rng.RandInt(5970,6410),site[1]+rng.RandInt(460,730),site[2]+rng.RandInt(-360,361));
   int delay = 1+i*1050;
   GetGame().GetCallqueue().CallLater(SkyShot,delay,false,site,target);
   GetGame().GetCallqueue().CallLater(SkyShot,delay+500,false,site,target+Vector(9,0,14));
  }
 }

 // Keep reports distinct even when several sites have different sound travel times.
 protected float m_NextFlakReport;

 protected void DistantCannon(vector site)
 {
  float now = GetGame().GetWorld().GetWorldTime();
  float arrival = Math.Max(now+1000*AudioSystem.GetDistance(site)/343,m_NextFlakReport);
  m_NextFlakReport = arrival+460;
  int delay = Math.Round(arrival-now);
  GetGame().GetCallqueue().CallLater(FireReport,delay,false,site,"{C747266E223891C1}Sounds/Weapons/Cannons/HeavyAA/FH_Cannon_HeavyAA_Shot.acp");
 }

 protected void SkyShot(vector site,vector target)
 {
  MakeStreak(site,target,1350);
 }

 protected void MakeStreak(vector site,vector target,int duration)
 {
  RZ_WestboundFlightVisual streak = new RZ_WestboundFlightVisual();
  m_RaidVisuals.Insert(streak);
  streak.Launch(site,target,0,true,duration);
  DistantCannon(site);
  GetGame().GetCallqueue().CallLater(ReleaseStreak,duration+500,false,streak);
 }

 protected void ReleaseStreak(RZ_WestboundFlightVisual streak)
 {
  m_RaidVisuals.RemoveItem(streak);
 }

 // Two timed rounds from existing eastern AA sites, independent of random sky fire.
 void OpeningRound(vector site,vector target,int duration)
 {
  site[1] = GetGame().GetWorld().GetSurfaceY(site[0],site[2])+3;
  Rpc(ReceiveOpeningRound,site,target,duration);
  if (!System.IsConsoleApp()) ReceiveOpeningRound(site,target,duration);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveOpeningRound(vector site,vector target,int duration)
 {
  MakeStreak(site,target,duration);
  PrintFormat("WBOpening local AA %1 to %2",site,target);
 }

 void SmokeOnly(int slot)
 {
  Rpc(ReceiveSmokeOnly,slot);
  if (!System.IsConsoleApp()) ReceiveSmokeOnly(slot);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveSmokeOnly(int slot)
 {
  RZ_WestboundEngineSource source = m_Engines.Get(slot);
  if (source) source.TrailSmoke();
 }

 void Intercept(vector target,int duration)
 {
  Rpc(ReceiveIntercept,target,duration);
  if (!System.IsConsoleApp()) ReceiveIntercept(target,duration);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveIntercept(vector target,int duration)
 {
  vector site = Vector(6160,GetGame().GetWorld().GetSurfaceY(6160,6480)+4,6480);
  // The centre round meets the wing at pullout. Six misses keep travelling.
  array<vector> offsets = {
   "0 41 -122","0 19 -57","0 23 -43","0 0 0",
   "0 12 54","0 24 63","0 15 129"
  };
  int travel = Math.Max(100,duration-960);
  foreach (int n, vector offset : offsets)
  {
   vector end = target+offset;
   int flight = travel;
   if (n != 3)
   {
    end = site+(end-site)*1.8;
    flight = Math.Round(travel*1.8);
   }
   GetGame().GetCallqueue().CallLater(MakeStreak,1+n*320,false,site,end,flight);
  }
 }

 void WingHit(vector site,int slot = 12)
 {
  Rpc(ReceiveWingHit,site,slot);
  if (!System.IsConsoleApp()) ReceiveWingHit(site,slot);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveWingHit(vector site,int slot)
 {
  RZ_WestboundEngineSource source = m_Engines.Get(slot);
  if (source) source.BurnRightWing();
  Impact(site,false,true,0);
 }

 protected ref array<ref RZ_WestboundFallingTree> m_Fallen = {};
 protected ref array<IEntity> m_ImpactTrees = {};

 protected bool FindImpactTree(IEntity obj)
 {
  if (!obj.GetPrefabData() || !(obj.GetFlags() & EntityFlags.VISIBLE)) return true;
  string path = obj.GetPrefabData().GetPrefabName();
  path.ToLower();
  if (path.Contains("/trees/t_carpinus_betulus_")) m_ImpactTrees.Insert(obj);
  return true;
 }

 protected void KnockDownTrees(vector site)
 {
  if (!m_Fallen.IsEmpty()) return;
  array<vector> bases = {"5863.79 0 6642","5871.06 0 6642.54","5870.87 0 6647.26","5866.21 0 6651.11"};
  GetGame().GetWorld().QueryEntitiesBySphere(site,14,FindImpactTree,null,EQueryEntitiesFlags.ALL);
  foreach (int index, vector basePos : bases)
  {
   foreach (IEntity tree : m_ImpactTrees)
   {
    if (!tree || vector.DistanceXZ(tree.GetOrigin(),basePos)>0.35) continue;
    RZ_WestboundFallingTree fall = new RZ_WestboundFallingTree();
    m_Fallen.Insert(fall);
    fall.Tip(tree,index);
    break;
   }
  }
  m_ImpactTrees.Clear();
  PrintFormat("WBRaid impact trees matched %1",m_Fallen.Count());
 }

 void ForestCrash(vector site,bool treeStrike = false)
 {
  Rpc(ReceiveForestCrash,site,treeStrike);
  if (!System.IsConsoleApp()) ReceiveForestCrash(site,treeStrike);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveForestCrash(vector site,bool treeStrike)
 {
  if (treeStrike) KnockDownTrees(site);
  ReceiveCrash(site);
  ParticleEffectEntitySpawnParams fx = new ParticleEffectEntitySpawnParams();
  fx.TransformMode = ETransformMode.WORLD;
  Math3D.MatrixIdentity4(fx.Transform);
  fx.Transform[3] = site-vector.Up*0.75;
  ParticleEffectEntity fire = ParticleEffectEntity.SpawnParticleEffect("{93CAB5E5559B5C32}Particles/Vehicle/Vehicle_fire_engine_big.ptc",fx);
  if (fire)
  {
   fire.SetDeleteWhenStopped(true);
   GetGame().GetCallqueue().CallLater(fire.StopEmission,90000,false);
  }
 }

 void RaidDrop(vector origin, vector site, int duration)
 {
  Rpc(ReceiveDrop,origin,site,duration);
  if (!System.IsConsoleApp()) ReceiveDrop(origin,site,duration);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveDrop(vector origin, vector site, int duration)
 {
  RZ_WestboundFlightVisual shell = new RZ_WestboundFlightVisual();
  m_RaidVisuals.Insert(shell);
  shell.Launch(origin,site,duration);
 }

 // Air-to-air tracers never produce ground impacts or damage wave infantry.
 void AirShot(vector muzzle, vector endpoint)
 {
  Rpc(ReceiveAirShot,muzzle,endpoint);
  if (!System.IsConsoleApp()) ReceiveAirShot(muzzle,endpoint);
 }

 [RplRpc(RplChannel.Unreliable, RplRcver.Broadcast)]
 protected void ReceiveAirShot(vector muzzle, vector endpoint)
 {
  RaidShot(muzzle,endpoint);
 }

 void RaidFire(vector muzzle, vector site)
 {
  Rpc(ReceiveRaid,muzzle,site);
  if (!System.IsConsoleApp()) ReceiveRaid(muzzle,site);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveRaid(vector muzzle, vector site)
 {
  RaidShot(muzzle,site);
  GetGame().GetCallqueue().CallLater(RaidDust,210,false,site);
 }

 protected void RaidVisual(vector origin, vector aim)
 {
  RZ_WestboundFlightVisual fx = new RZ_WestboundFlightVisual();
  m_RaidVisuals.Insert(fx);
  fx.Launch(origin,aim);
  GetGame().GetCallqueue().CallLater(ReleaseStreak,750,false,fx);
 }

 protected void RaidShot(vector origin,vector aim)
 {
  FireReport(origin,"{F9F75A3FF26FFF72}Sounds/Weapons/Machineguns/MG42/Weapons_Machineguns_MG42_Shot.acp");
  RaidVisual(origin,aim);
 }

 protected void RaidDust(vector site)
 {
  ParticleEffectEntitySpawnParams fx = new ParticleEffectEntitySpawnParams();
  fx.TransformMode = ETransformMode.WORLD;
  Math3D.MatrixIdentity4(fx.Transform);
  fx.Transform[3] = site;
  ParticleEffectEntity.SpawnParticleEffect("{2647741E60BE9355}Particles/Enviroment/Hit_dirt_enter_01.ptc",fx);
 }

 void FieldImpact(vector pos)
 {
  Rpc(ReceiveFieldImpact,pos);
  if (!System.IsConsoleApp()) ReceiveFieldImpact(pos);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveFieldImpact(vector pos)
 {
  Impact(pos,false,true,0);
 }

 void LauncherReport(int sector, int delayMs)
 {
  Rpc(ReceiveLauncherReport,sector,delayMs);
  if (!System.IsConsoleApp()) ReceiveLauncherReport(sector,delayMs);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveLauncherReport(int sector, int delayMs)
 {
   BaseWorld w = GetGame().GetWorld();
   if (!w) return;
   vector site = "5664 0 5775";
   if (sector == 1) site = "6233 0 6930";
   site[1] = w.GetSurfaceY(site[0],site[2]) + 2;
   // The installed FH Panzerfaust 60 uses the following shared launcher project.
   FireReport(site,"{910AB3BC20ED9A93}Sounds/Weapons/Launchers/M72A3_LAW/Weapons_Launchers_M72A3_LAW_Shot.acp");
   if (delayMs > 0)
    GetGame().GetCallqueue().CallLater(VehicleBlastSound,delayMs,false,site);
 }

 protected void VehicleBlastSound(vector site)
 {
  if (!GetGame().InPlayMode()) return;
  BaseWorld w = GetGame().GetWorld();
  if (!w) return;
  vector camera[4];
  w.GetCurrentCamera(camera);
  vector transform[4];
  Math3D.MatrixIdentity4(transform);
  transform[3] = site;
  array<string> signals = {"Distance","UnderPlayerControl","NotInCabin"};
  array<float> values = {vector.Distance(site,camera[3]),0,1};
  AudioSystem.PlayEvent("{BA8A5BD290F5FB34}Sounds/Vehicles/_SharedData/Destruction/Vehicles_Destruction.acp","SOUND_VEHICLE_DESTRUCTION",transform,signals,values);
 }

 // All other salvos remain cosmetic.
 protected ref array<int> m_SmokeCounts = {0,0,0,0};
 void Salvo(int type, int pass)
 {
  // One server seed keeps the ripple identical on every client.
  if (type == 3) return; // Retired southern extension.
  if (type == 1 || type == 2)
  {
   // Encode the fourth salvo in the server seed so late joiners use the same count.
   m_SmokeCounts[type] = m_SmokeCounts[type] + 1;
   pass = pass * 10000 + Math.RandomInt(1,5000);
   if ((m_SmokeCounts[type] % 4) == 0) pass += 5000;
  }
  Rpc(ReceiveSalvo, type, pass);
  if (!System.IsConsoleApp()) ReceiveSalvo(type, pass);
 }

 [RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
 protected void ReceiveSalvo(int type, int pass)
 {
  if (type == 6)
  {
   OpeningBarrage();
   return;
  }
  if (type == 4)
  {
   BackgroundFire(pass);
   return;
  }
  if (type == 5)
  {
   WesternSalvo(pass);
   return;
  }
  if (type == 0)
  {
   array<vector> edge = {"5845 0 6300","5440 0 6515","5775 0 6715","5500 0 6350","5860 0 6540","5410 0 6400"};
   Impact(edge[pass],false,true,0);
   return;
  }
  // Overlap smoke banks without extending the initial flash or impact trails.
  float lifetime = 135;
  // 45 instead of 60 impacts per four salvos. Preserve the original outer limits.
  int count = 11;
  if ((pass % 10000) >= 5000) count = 12;
  array<vector> bank = {};
  vector bend = "5900 0 6528";
  for (int n = 0; n < count; n++)
  {
   float fraction = n * 1.0 / (count-1);
   float along = fraction * 392.0;
   vector pos = "5950 0 6290";
   float leg = vector.Distance(pos,bend);
   if (along <= leg) pos = pos + (bend-pos)*(along/leg);
   else pos = bend + Vector(0,0,along-leg);
   if (type == 1)
   {
    // Stagger three rounds west onto measured crater floors, clear of the trench.
    if (n == 2) pos = "5866 0 6362";
    if (n == 4) pos = "5895 0 6455";
    if (n == 6) pos = "5847 0 6509";
   }
   if (type == 2)
   {
    vector northAxis = "322 0 -10";
    pos = Vector(5861,0,6800) + northAxis * ((fraction-0.5)*(1.0 + 70.0/vector.Distance(vector.Zero,northAxis)));
   }
   bank.Insert(pos);
   int j = n;
   while (j > 0)
   {
    vector prior = bank[j-1];
    if (prior[2] >= pos[2]) break;
    bank[j] = prior;
    j--;
   }
   bank[j] = pos;
  }
  // Shuffle intervals totalling 34 seconds inside each 35-second refresh.
  RandomGenerator ripple = new RandomGenerator();
  ripple.SetSeed(pass);
  array<int> gaps = {2,2,3,3,3,3,4,4,5,5};
  if (count == 12) { gaps.Remove(9); gaps.Insert(2); gaps.Insert(3); }
  int delay = 100;
  foreach (int k, vector point : bank)
  {
   GetGame().GetCallqueue().CallLater(Impact,delay,false,point,true,true,lifetime);
   if (gaps.IsEmpty()) break;
   int sel = ripple.RandInt(0,gaps.Count());
   delay += gaps[sel]*1000;
   gaps.Remove(sel);
  }
  PrintFormat("Westbound smoke wave %1 sector %2 rounds %3",pass/10000,type,bank.Count());
 }

 protected void Impact(vector pos, bool smoke, bool audible, float lifetime)
 {
  BaseWorld world = GetGame().GetWorld();
  if (!world) return;
  if (pos[1] == 0) pos[1] = world.GetSurfaceY(pos[0],pos[2]) + 0.3;
  ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
  params.TransformMode = ETransformMode.WORLD;
  Math3D.MatrixIdentity4(params.Transform);
  params.Transform[3] = pos;
  ResourceName effect = "{31912E28A7319196}Particles/Weapon/FH_Explosion_Shell_105mm.ptc";
  if (smoke) effect = "{273A8DD1950A31DA}Particles/Weapon/Smoke_Mortar_Shell.ptc";
  ParticleEffectEntity cloud = ParticleEffectEntity.SpawnParticleEffect(effect, params);
  if (smoke && cloud && cloud.GetParticles())
  {
   Particles emitters = cloud.GetParticles();
   array<string> names = {};
   emitters.GetEmitterNames(names);
   foreach (int idx, string name : names)
   {
    if (name == "Smoke_Dense" || name == "Smoke_After")
    {
     emitters.MultParam(idx,EmitterParam.BIRTH_RATE,1.25);
     emitters.SetParam(idx,EmitterParam.LIFETIME,lifetime);
    }
   }
  }
  if (audible) AudioSystem.PlayEvent("{F2C321427F210363}Sounds/Weapons/Ammo/Shells/105mm_M1/FH_Ammo_Shell_105mm_HE_Explosion.acp","SOUND_EXPLOSION",params.Transform);
 }
}
