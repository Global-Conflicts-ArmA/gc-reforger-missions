// Mission flyovers and the separate wave-one attack. The server guides each RMS vehicle and its AI occupant
// between the approach and exit waypoints. No inputs or scripts in the addon are changed.
class RZ_WestboundFlight
{
 protected IEntity m_Plane;
 protected SCR_ChimeraCharacter m_Pilot;
 protected float m_Start;
 protected ref array<ref RZ_WestboundFlight> m_Wingmen = {};
 protected IEntity m_LeadPlane;
 protected float m_Trail;
 protected int m_AudioSlot;
 protected RZ_WestboundEffects m_Audio;
 protected vector m_In;
 protected vector m_Out;
 protected bool m_Raider;
 protected bool m_Fired;
 protected float m_RunX;
 protected ref array<AIGroup> m_RaidGroups;
 protected float m_Distance, m_LastGuide, m_EntryLength, m_StraightLength, m_Deck, m_NextShot;
 protected int m_Shots, m_PulloutShots;
 protected float m_DiveStart;
 protected bool m_Dropped;
 protected bool m_Damaged;
 protected bool m_Banked;
 protected float m_DiveDistance;
 protected float m_TurnSeconds;

 // Staged air combat. Local X runs northeast, local Z northwest.
 protected bool m_Duel;
 // Each aircraft gets another 250 m of straight approach at 80 m/s.
 protected static const float DUEL_EXTRA_APPROACH = 3.125;
 protected vector m_Merge;
 protected ref array<vector> m_Positions;
 protected ref array<vector> m_Tangents;
 protected float m_DuelBank;
 protected int m_ClimbShots;
 protected float m_StrikeTime = -1;

 void StartDuel(ResourceName model, ResourceName pilot, RZ_WestboundEffects effects)
 {
  if (!Replication.IsServer() || m_Plane || !effects) return;
  BaseWorld world = GetGame().GetWorld();
  IEntity supply = world.FindEntityByName("WBTrenchSupplyCenter");
  vector center = "5776.32 107.17 6496.23";
  if (supply) center = supply.GetOrigin();
  center += Vector(562.132,0,-212.132);
  center[1] = world.GetSurfaceY(center[0],center[2]);
  for (int i=0;i<2;i++)
  {
   RZ_WestboundFlight plane = this;
   if (i == 1)
   {
    plane = new RZ_WestboundFlight();
    m_Wingmen.Insert(plane);
   }
   plane.m_Duel = true;
   plane.m_AudioSlot = 13+i;
   plane.m_Merge = center;
   plane.PlanDuel();
   plane.Launch(model,pilot,effects,null,0,0);
   if (!plane.m_Plane) { Finish(); return; }
   plane.m_Start = m_Start;
  }
  PrintFormat("WBDuel merge %1 aircraft ready",center);
 }

 protected void PlanDuel()
 {
  // Knots from the merge onwards at three-second intervals, velocities in m/s.
  if (m_AudioSlot == 14)
  {
   m_Positions = {"0 169 -10","167 185 -104","141 195 -272","-38 162 -302","-190 134 -194","-160 141 -42","20 207 -8"};
   m_Tangents = {"80 0 0","20 9 -68","-49 -6 -38","-65 -12 20","-23 -4 57","48 6 29","54 40 0"};
  }
  else
  {
   m_Positions = {"0 183 10","-171 215 48","-180 243 202","-334 211 216","-389 164 59","-270 132 -8","-58.3 149 -8"};
   m_Tangents = {"-80 0 0","-21 16 52","-24 -3 50","-55 -15 -25","25 -11 -50","67 -3 0","54 40 0"};
  }
 }

 protected vector DuelPoint(float t)
 {
  vector p;
  if (t <= 5) p = m_Positions[0]+m_Tangents[0]*(t-5);
  else if (t < 23)
  {
   int i = Math.Min(5,Math.Floor((t-5)/3.0));
   float u = (t-5)/3.0-i;
   float v = 1-u;
   p = m_Positions[i]*(v*v*(1+2*u))+m_Positions[i+1]*(u*u*(3-2*u))
    +m_Tangents[i]*(3*u*v*v)-m_Tangents[i+1]*(3*u*u*v);
  }
  else
  {
   p = m_Positions[6]+m_Tangents[6]*(t-23);
   // Hold the lead on the same climb line until the last tracer arrives.
   if (m_StrikeTime >= 0 && t > m_StrikeTime)
   {
    float fall = t-m_StrikeTime;
    if (m_AudioSlot == 14)
     p = p+Vector(-1.9*fall*fall,-8*fall*fall,-2.25*fall*fall);
    else
    {
     float peel = fall*fall/(fall+3);
     p = p+Vector(9*peel,-32*peel,34*peel);
    }
   }
  }
  return m_Merge+Vector(0.707107*(p[0]-p[2]),p[1],0.707107*(p[0]+p[2]));
 }

 protected void GuideDuel(float t)
 {
  if (!m_Audio || t >= 40) { Retire(); return; }
  vector pos = DuelPoint(t);
  vector direction = DuelPoint(t+0.03)-DuelPoint(t-0.03);
  direction.Normalize();
  vector right = Vector(direction[2],0,-direction[0]);
  right.Normalize();
  float elapsed = Math.Max(0,t-m_LastGuide);
  m_LastGuide = t;
  if (m_AudioSlot == 14 && m_StrikeTime >= 0 && t >= m_StrikeTime)
  {
   if (!m_Hit)
   {
    m_Hit = true;
    BaseVehicleControllerComponent motor = BaseVehicleControllerComponent.Cast(m_Plane.FindComponent(BaseVehicleControllerComponent));
    if (motor) motor.ForceStopEngine();
    m_Audio.WingHit(pos+right*3.4,14);
    PrintFormat("WBDuel wing hit %1",pos);
   }
   float drop = t-m_StrikeTime;
   float ground = GetGame().GetWorld().GetSurfaceY(pos[0],pos[2]);
   if (pos[1] <= ground+1)
   {
    pos[1] = ground+1;
    m_Audio.ForestCrash(pos);
    PrintFormat("WBDuel ground %1",pos);
    Retire();
    return;
   }
   BankedPose(pos,direction,-drop*(1.25+0.20*drop)-0.32*Math.Sin(drop*4));
   return;
  }
  vector bend = (DuelPoint(t+0.5)+DuelPoint(t-0.5)-pos*2)*4;
  float lateral = vector.Dot(bend,right);
  float bank = -1.35*lateral/Math.Sqrt(14*14+lateral*lateral);
  m_DuelBank += (bank-m_DuelBank)*Math.Min(1,elapsed*2.8);
  BankedPose(pos,direction,m_DuelBank);
  bool mergeFire = (t >= 2.1 && t < 3.0) || (t >= 3.45 && t < 4.68);
  bool chaseFire = m_AudioSlot == 13 && t >= 23.55 && m_ClimbShots < 12;
  if ((!mergeFire && !chaseFire) || t < m_NextShot) return;
  vector tr[4];
  m_Plane.GetWorldTransform(tr);
  float wing = 3.4;
  float reach = 245;
  if (chaseFire)
  {
   if (m_Wingmen.IsEmpty() || !m_Wingmen[0].m_Plane) return;
   m_ClimbShots++;
   if (m_ClimbShots%2 == 1) wing = -3.4;
   if (m_ClimbShots == 12)
   {
    // The last red streak travels for 210 ms to the right wing.
    m_StrikeTime = t+0.21;
    m_Wingmen[0].m_StrikeTime = m_StrikeTime;
    reach = 1.66*Math.Sqrt(54*54+40*40)-1.4;
    PrintFormat("WBDuel climb shots %1 hit due %2",m_ClimbShots,m_StrikeTime);
   }
  }
  else if (m_Shots%2 == 0) wing = -3.4;
  vector muzzle = pos+tr[0]*wing+tr[2]*1.4;
  m_Audio.AirShot(muzzle,muzzle+tr[2]*reach);
  m_NextShot = t+0.12;
  m_Shots++;
 }

 void StartLoss(ResourceName airframe, ResourceName pilot, RZ_WestboundEffects effects)
 {
  if (!Replication.IsServer() || m_Plane) return;
  m_Damaged = true;
  m_AudioSlot = 9;
  Launch(airframe,pilot,effects,null,0,0);
 }

 void Start(ResourceName airframe, ResourceName pilot, RZ_WestboundEffects effects)
 {
  if (!Replication.IsServer() || m_Plane) return;
  Launch(airframe,pilot,effects,null,0,0);
  if (!m_Plane) return;
  // Slot zero is the lead. Wingmen use slots one through eight.
  // Three three-plane Vs. The two trailing flight leaders are 135 m behind.
  for (int side = -1; side <= 1; side += 2)
  {
   AddWing(airframe,pilot,45,side*51);
   AddWing(airframe,pilot,135,side*153);
   AddWing(airframe,pilot,180,side*102);
   AddWing(airframe,pilot,180,side*204);
  }
 }

 protected void AddWing(ResourceName airframe, ResourceName pilot, float trail, float lateral)
 {
  RZ_WestboundFlight wing = new RZ_WestboundFlight();
  wing.m_AudioSlot = 1 + m_Wingmen.Count();
  wing.Launch(airframe,pilot,m_Audio,m_Plane,trail,lateral);
  m_Wingmen.Insert(wing);
 }

 protected void Launch(ResourceName airframe, ResourceName pilot, RZ_WestboundEffects effects, IEntity leader, float trail, float lateral)
 {
  m_LeadPlane = leader;
  m_Trail = trail;
  BaseWorld world = GetGame().GetWorld();
  IEntity west = world.FindEntityByName("WBFlightWest");
  IEntity east = world.FindEntityByName("WBFlightEast");
  if (!west || !east) return;
  // Surviving aircraft keep the extended eastern exit marker.
  m_In = west.GetOrigin() - Vector(200,0,0);
  m_Out = east.GetOrigin();
  if (!leader && !m_Damaged && !m_Raider && !m_Duel) PrintFormat("WBFlight exit line %1",m_Out[0]);
  // Hold one altitude 300 m above the previous pass over the MSR.
  // The previous profile rose 33.546 m between the western field and the road.
  m_In[1] = world.GetSurfaceY(m_In[0]+300,m_In[2]) + 13.716 + 33.546 + 300;
  // Apply offsets after setting the common altitude. Each crosses the same exit line.
  m_In = m_In + Vector(-trail,0,lateral);
  float heading = 90;
  if (m_Duel)
  {
   m_In = DuelPoint(-DUEL_EXTRA_APPROACH);
   heading = 45;
   if (m_AudioSlot == 13) heading = -135;
  }
  if (m_Raider)
  {
   heading = 0;
   m_Offset = lateral;
   SetRun(5906);
  }
  if (m_Damaged)
  {
   // Translate the approach with the turn to preserve the original timing.
   heading = -90;
   m_In = "6290 0 6510";
   m_In[1] = world.GetSurfaceY(m_In[0],m_In[2]) + 250;
   m_TurnSeconds = 235.0 / 48.0;
   m_DiveDistance = Math.RandomFloat(210,230);
   m_Out = Vector(m_In[0]-235-65,0,m_In[2]-m_DiveDistance);
   m_Out[1] = world.GetSurfaceY(m_Out[0],m_Out[2]);
   PrintFormat("WBLoss approach %1 impact %2",m_In,m_Out);
  }
  EntitySpawnParams sp = new EntitySpawnParams();
  sp.TransformMode = ETransformMode.WORLD;
  Math3D.AnglesToMatrix(Vector(heading,0,0),sp.Transform);
  sp.Transform[3] = m_In;
  Resource model = Resource.Load(airframe);
  Resource crew = Resource.Load(pilot);
  if (!model || !model.IsValid() || !crew || !crew.IsValid()) return;
  m_Plane = GetGame().SpawnEntityPrefab(model,world,sp);
  if (!m_Plane) return;
  sp.Transform[3] = m_In + vector.Up * 5;
  m_Pilot = SCR_ChimeraCharacter.Cast(GetGame().SpawnEntityPrefab(crew,world,sp));
  if (!m_Pilot) { Retire(); return; }
  SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(m_Pilot.FindComponent(SCR_CompartmentAccessComponent));
  if (!access || !access.MoveInVehicle(m_Plane,ECompartmentType.PILOT,false))
  {
   Print("WBFlight no pilot seat",LogLevel.ERROR);
   Retire();
   return;
  }
  // Scenery pass only. Prevent impacts with trees from creating a live wreck in town.
  Physics airBody = m_Plane.GetPhysics();
  if (airBody) airBody.SetInteractionLayer(0);
  // The raid has one motion source. Do not let the vehicle solver advance it a second time.
  if ((m_Raider || m_Duel) && airBody) airBody.ChangeSimulationState(SimulationState.NONE);
  DamageManagerComponent aircraftHealth = DamageManagerComponent.Cast(m_Plane.FindComponent(DamageManagerComponent));
  if (aircraftHealth) aircraftHealth.EnableDamageHandling(false);
  DamageManagerComponent pilotHealth = DamageManagerComponent.Cast(m_Pilot.FindComponent(DamageManagerComponent));
  if (pilotHealth) pilotHealth.EnableDamageHandling(false);
  BaseVehicleControllerComponent controller = BaseVehicleControllerComponent.Cast(m_Plane.FindComponent(BaseVehicleControllerComponent));
  if (controller) controller.ForceStartEngine();
  m_Audio = effects;
  if (m_Audio) m_Audio.TrackStuka(m_AudioSlot,m_Plane);
  m_Start = world.GetWorldTime();
  PrintFormat("WBFlight airborne %1 pilot %2 controller %3",m_In,m_Pilot,controller);
  GetGame().GetCallqueue().CallLater(Guide,16,true);
  Guide();
 }

 // Only the opening leader sequences these hits. Count across the sky facing east.
 protected float m_FirstDue = -1;
 protected float m_NextOpeningBurst;
 protected int m_OpeningRounds;
 protected float m_LastOpeningTime;
 protected float m_LastOpeningX;
 protected float m_OpeningSpeed = 36;
 protected float m_FirstStrike = -1;
 protected bool m_SecondRound;
 protected bool m_SecondStrike;
 protected bool m_OpeningFall;

 protected void OpeningAA(float seconds)
 {
  if (m_SecondStrike || m_Wingmen.Count() != 8 || !m_Audio) return;
  // Wingmen indices 1 and 6 are slots 2 (south 153 m) and 7 (north 102 m).
  RZ_WestboundFlight casualty = m_Wingmen[1];
  RZ_WestboundFlight survivor = m_Wingmen[6];
  if (m_FirstStrike < 0)
  {
   if (!casualty.m_Plane) return;
   vector pos = casualty.m_Plane.GetOrigin();
   if (m_FirstDue < 0)
   {
    if (pos[0] < 6285) return;
    m_FirstDue = seconds+4.9;
    m_LastOpeningTime = seconds;
    m_LastOpeningX = pos[0];
    m_NextOpeningBurst = seconds;
   }
   float dt = seconds-m_LastOpeningTime;
   if (dt >= 0.12)
   {
    m_OpeningSpeed = Math.Clamp((pos[0]-m_LastOpeningX)/dt,15,85);
    m_LastOpeningTime = seconds;
    m_LastOpeningX = pos[0];
   }
   float untilHit = m_FirstDue-seconds;
   if (seconds >= m_NextOpeningBurst && m_OpeningRounds<8 && untilHit>0)
   {
    vector origin = "6080 0 6245";
    if (m_OpeningRounds%2==1) origin = "6290 0 6635";
    vector offset = Vector(Math.RandomInt(-32,33),Math.RandomInt(12,52),Math.RandomInt(-38,39));
    float duration = 1.1;
    if (m_OpeningRounds==7)
    {
     offset = "0 0 -5";
     duration = untilHit;
    }
    m_Audio.OpeningRound(origin,pos+Vector(m_OpeningSpeed*duration,0,0)+offset,Math.Max(1,Math.Round(duration*1000)));
    m_OpeningRounds++;
    m_NextOpeningBurst = m_FirstDue-4.9+m_OpeningRounds*0.55;
    PrintFormat("WBOpening tracer %1 arrival relative to hit %2",m_OpeningRounds,duration-untilHit);
   }
   if (seconds < m_FirstDue) return;
   Physics body = casualty.m_Plane.GetPhysics();
   if (body) body.ChangeSimulationState(SimulationState.NONE);
   casualty.m_LeadPlane = null;
   casualty.m_HitPoint = pos;
   casualty.m_HitTime = (GetGame().GetWorld().GetWorldTime()-casualty.m_Start)*0.001;
   casualty.m_OpeningFall = true;
   m_FirstStrike = seconds;
   m_Audio.WingHit(pos+Vector(0,0,-5),casualty.m_AudioSlot);
   PrintFormat("WBOpening first strike slot %1 at %2",casualty.m_AudioSlot,pos);
   return;
  }
  if (!survivor.m_Plane) return;
  float remaining = m_FirstStrike+5.0-seconds;
  if (!m_SecondRound && remaining <= 0.9 && remaining > 0)
  {
   m_SecondRound = true;
   m_Audio.OpeningRound("6992 0 6581",survivor.m_Plane.GetOrigin()+Vector(m_OpeningSpeed*remaining,0,0),Math.Max(1,Math.Round(1000*remaining)));
  }
  if (remaining > 0) return;
  m_SecondStrike = true;
  m_Audio.SmokeOnly(survivor.m_AudioSlot);
  PrintFormat("WBOpening smoke slot %1 at %2 elapsed %3",survivor.m_AudioSlot,survivor.m_Plane.GetOrigin(),seconds-m_FirstStrike);
 }

 protected void OpeningDive(float elapsed)
 {
  // A brief nose-over carries the existing 72 m/s into a vertical descent.
  float t = Math.Max(0,elapsed);
  float u = Math.Min(1,t/0.8);
  float angle = 1.5707963*u;
  float radius = 36.6693;
  float down = Math.Max(0,t-0.8);
  vector pos = m_HitPoint+Vector(radius*Math.Sin(angle),-radius*(1-Math.Cos(angle))-72*down-4.905*down*down,0);
  float floorY = GetGame().GetWorld().GetSurfaceY(pos[0],pos[2])+1;
  if (pos[1] <= floorY)
  {
   pos[1] = floorY;
   if (m_Audio) m_Audio.ForestCrash(pos);
   PrintFormat("WBOpening ground impact %1",pos);
   Retire();
   return;
  }
  vector tr[4];
  tr[0] = "0 0 -1";
  tr[1] = Vector(Math.Sin(angle),Math.Cos(angle),0);
  tr[2] = Vector(Math.Cos(angle),-Math.Sin(angle),0);
  tr[3] = pos;
  m_Plane.SetTransform(tr);
 }

 protected void Guide()
 {
  float seconds = (GetGame().GetWorld().GetWorldTime()-m_Start)*0.001;
  if (!m_Plane || !m_Pilot || (!m_Raider && seconds > 100) || seconds > 300) { Retire(); return; }
  if (m_Duel) { GuideDuel(seconds-DUEL_EXTRA_APPROACH); return; }
  if (m_Damaged) { GuideLoss(seconds); return; }
  if (m_Raider) { GuideRaid(seconds); return; }
  if (m_OpeningFall) { OpeningDive(seconds-m_HitTime); return; }
  if (m_AudioSlot == 0) OpeningAA(seconds);
  vector pos = m_Plane.GetOrigin();
  if (pos[0] >= m_Out[0]) { Retire(); return; }
  Physics body = m_Plane.GetPhysics();
  if (!body) { Retire(); return; }
  vector transform[4];
  Math3D.AnglesToMatrix(Vector(90,0,0),transform);
  transform[3] = pos;
  m_Plane.SetTransform(transform);
  float climb = (m_In[1] - pos[1])*4;
  body.SetAngularVelocity(vector.Zero);
  float speed = 72;
  if (m_LeadPlane)
  {
   vector leadPos = m_LeadPlane.GetOrigin();
   speed += Math.Clamp((leadPos[0] - m_Trail - pos[0])*2,-10,10);
  }
  body.SetVelocity(Vector(speed,climb,(m_In[2] - pos[2])*4));
 }

 // Lead bombs, wingmen strafe from fixed forward guns.
 void StartRaid(ResourceName model, ResourceName pilot, RZ_WestboundEffects effects, array<AIGroup> groups)
 {
  if (!Replication.IsServer() || m_Plane) return;
  for (int i=0; i<3; i++)
  {
   RZ_WestboundFlight aircraft = this;
   float trail = 0;
   float offset = 0;
   if (i != 0)
   {
    aircraft = new RZ_WestboundFlight();
    m_Wingmen.Insert(aircraft);
    trail = 40;
    offset = 36;
    if (i == 1) offset = -36;
   }
   aircraft.m_AudioSlot = 10+i;
   aircraft.m_Raider = true;
   // Keep a live reference as the other nine lanes join over the next few seconds.
   aircraft.m_RaidGroups = groups;
   aircraft.Launch(model,pilot,effects,null,trail,offset);
  }
 }

 // Travel along two tangent arcs joined by a straight dive. The parameter is
 // distance along the flight path, so the nose rotates without a speed reset.
 protected vector RaidPoint(float distance)
 {
  float arc = distance-m_EntryLength;
  if (arc <= 0) return m_In + Vector(0,0,distance);
  if (arc < 140*1.22)
   return m_In + Vector(0,140*(Math.Cos(arc/140)-1),m_EntryLength+140*Math.Sin(arc/140));
  arc -= 140*1.22;
  if (arc < m_StraightLength)
   return m_In + Vector(0,140*(Math.Cos(1.22)-1)-arc*Math.Sin(1.22),m_EntryLength+140*Math.Sin(1.22)+arc*Math.Cos(1.22));
  arc -= m_StraightLength;
  if (arc < 230*1.22)
  {
   float angle = 1.22-arc/230;
   return Vector(m_RunX,m_Deck+230*(1-Math.Cos(angle)),6460-230*Math.Sin(angle));
  }
  float z = 6460+arc-230*1.22;
  float u = Math.Clamp((z-6520)/740,0,1);
  return Vector(m_RunX,m_Deck+80*u*u*u*(6+u*(3*u-8))+Math.Max(0,z-7260)*(80.0/740.0),z);
 }

 protected float RaidSpeed(vector point)
 {
  // Trade height for speed and carry it through the pullout and climb.
  return Math.Sqrt(47*47+19.62*Math.Max(0,m_In[1]-point[1]));
 }

 protected int m_Pass = 1;
 protected float m_Offset, m_Circuit, m_LoopHeight, m_ReturnHeight, m_ReturnSpeed;
 protected bool m_Returning, m_AAStarted, m_Hit;
 protected vector m_HitPoint, m_Trees;
 protected float m_HitTime;

 protected void SetRun(float center)
 {
  BaseWorld world = GetGame().GetWorld();
  m_RunX = center+m_Offset;
  m_In = Vector(m_RunX,world.GetSurfaceY(center,5460)+550,5460-m_Trail);
  m_Deck = world.GetSurfaceY(center,6460)+38;
  m_Out = Vector(m_RunX,m_Deck+80,7360);
  m_StraightLength = (m_In[1]-m_Deck-370*(1-Math.Cos(1.22)))/Math.Sin(1.22);
  m_EntryLength = 6460-m_In[2]-370*Math.Sin(1.22)-m_StraightLength*Math.Cos(1.22);
 }

 // Reference arc lengths keep wingmen abreast through both left turns.
 protected float SouthRadius()
 {
  if (m_Pass == 1) return 437;
  return 460;
 }

 protected float CircuitLength()
 {
  return 1900+3.14159265*(460+SouthRadius());
 }

 protected vector CircuitPoint(float d)
 {
  float u = Math.Clamp(d/CircuitLength(),0,1);
  float h = m_LoopHeight+(m_ReturnHeight-m_LoopHeight)*u*u*(3-2*u)
   + CircuitLength()*(80.0/740.0)*u*(1-u)*(1-u);
  float a = d/460;
  float radius = 460+m_Offset;
  if (a < 3.14159265)
   return Vector(m_RunX-radius*(1-Math.Cos(a)),h,7360+radius*Math.Sin(a));
  float west = m_RunX-2*radius;
  float leg = d-460*3.14159265;
  if (leg < 1900) return Vector(west,h,7360-leg);
  a = (leg-1900)/SouthRadius();
  radius = SouthRadius()+m_Offset;
  return Vector(west+radius*(1-Math.Cos(a)),h,5460-radius*Math.Sin(a));
 }

 protected void BankedPose(vector pos, vector direction, float bank)
 {
  vector tr[4];
  Math3D.AnglesToMatrix(direction.VectorToAngles(),tr);
  vector right = tr[0];
  tr[0] = right*Math.Cos(bank)+tr[1]*Math.Sin(bank);
  tr[1] = tr[1]*Math.Cos(bank)-right*Math.Sin(bank);
  tr[3] = pos;
  m_Plane.SetTransform(tr);
 }

 protected void GuideCircuit(float dt)
 {
  float length = CircuitLength();
  float u = m_Circuit/length;
  m_Circuit += dt*(m_ReturnSpeed+(47-m_ReturnSpeed)*u*u*(3-2*u));
  if (m_Circuit >= length)
  {
   m_Pass++;
   SetRun(5860);
   m_Distance = m_Trail+(m_Circuit-length);
   m_Returning = false;
   m_Dropped = false;
   m_Fired = false;
   m_Shots = 0;
   m_PulloutShots = 0;
   m_DiveStart = 0;
   m_NextShot = 0;
   m_Audio.TrackStuka(m_AudioSlot,m_Plane);

   PrintFormat("WBRaid pass %1 slot %2",m_Pass,m_AudioSlot);
   return;
  }
  float firstEnd = 460*3.14159265;
  float b = Math.Clamp(Math.Min(m_Circuit,firstEnd-m_Circuit)/140,0,1);
  float c = Math.Clamp(Math.Min(m_Circuit-firstEnd-1900,length-m_Circuit)/110,0,1);
  BankedPose(CircuitPoint(m_Circuit),CircuitPoint(m_Circuit+1)-CircuitPoint(m_Circuit-1),1.13*b*b*(3-2*b)+0.56*c*c*(3-2*c));
 }

 protected vector FallingPoint(float u)
 {
  vector delta = m_Trees-m_HitPoint;
  return m_HitPoint+Vector(delta[0]*u*u,delta[1]*u*u,delta[2]*u);
 }

 protected void GuideWreck(float seconds)
 {
  float u = Math.Clamp((seconds-m_HitTime)*m_ReturnSpeed/(m_Trees[2]-m_HitPoint[2]),0,1);
  vector pos = FallingPoint(u);
  float ground = GetGame().GetWorld().GetSurfaceY(pos[0],pos[2]);
  if (pos[1] <= ground+1 || u >= 1)
  {
   pos[1] = ground+1;
   m_Audio.ForestCrash(pos,true);
   PrintFormat("WBRaid forest impact %1",pos);
   Retire();
   return;
  }
  float roll = Math.Min(1,u*1.55);
  BankedPose(pos,FallingPoint(u+0.01)-FallingPoint(u-0.01),-1.85*roll*roll*(3-2*roll));
 }

 protected void GuideRaid(float seconds)
 {
  float dt = Math.Max(0,seconds-m_LastGuide);
  m_LastGuide = seconds;
  if (m_Hit) { GuideWreck(seconds); return; }
  if (m_Returning) { GuideCircuit(dt); return; }
  while (dt > 0)
  {
   float step = Math.Min(dt,0.02);
   m_Distance += RaidSpeed(RaidPoint(m_Distance))*step;
   dt -= step;
  }
  vector pos = RaidPoint(m_Distance);
  if (m_Pass == 3 && pos[2] >= 7360 && m_AudioSlot != 12) { Retire(); return; }
  if (pos[2] >= m_Out[2])
  {
   m_Returning = true;
   m_Circuit = pos[2]-7360;
   m_LoopHeight = m_Deck+80+8000.0/740;
   m_ReturnHeight = GetGame().GetWorld().GetSurfaceY(5860,5460)+550;
   m_ReturnSpeed = RaidSpeed(pos);
   GuideCircuit(0);
   return;
  }
  vector velocity = (RaidPoint(m_Distance+0.5)-RaidPoint(m_Distance-0.5))*RaidSpeed(pos);
  vector tr[4];
  Math3D.AnglesToMatrix(velocity.VectorToAngles(),tr);
  tr[3] = pos;
  m_Plane.SetTransform(tr);
  if (!m_Audio) return;
  if (m_Pass == 3 && m_AudioSlot == 12)
  {
   // Predict pullout time along the same arc and speed curve as GuideRaid.
   float remaining = m_EntryLength+370*1.22+m_StraightLength-m_Distance;
   if (!m_AAStarted && remaining <= 170)
   {
    m_AAStarted = true;
    float travel = 0;
    for (int k=0;k<16;k++)
     travel += remaining/16/RaidSpeed(RaidPoint(m_Distance+remaining*(k+0.5)/16));
    m_Audio.Intercept(Vector(m_RunX+5,m_Deck,6460),Math.Round(1000*travel));
    PrintFormat("WBRaid AA seven rounds, fourth arrival in %1 s",travel);
   }
   if (pos[2] >= 6460)
   {
    m_Hit = true;
    m_HitTime = seconds;
    m_HitPoint = pos;
    m_ReturnSpeed = RaidSpeed(pos);
    m_Trees = Vector(5866,GetGame().GetWorld().GetSurfaceY(5866,6645)+1,6645);
    BaseVehicleControllerComponent engine = BaseVehicleControllerComponent.Cast(m_Plane.FindComponent(BaseVehicleControllerComponent));
    if (engine) engine.ForceStopEngine();
    m_Audio.WingHit(pos+tr[0]*5);
    return;
   }
  }
  if (m_Fired) return;
  // Release on the pullout arc, independent of target visibility and frame rate.
  if ((m_Pass == 1 && m_AudioSlot == 10) || (m_Pass == 2 && m_AudioSlot != 10))
  {
   if (pos[2] < 6360) return;
   m_Fired = true;
   DropBomb(pos,velocity);
   return;
  }
  // Time each gunner from its own pitch-over on each pass.
  if (m_Distance < m_EntryLength) return;
  if (m_DiveStart == 0) m_DiveStart = seconds;
  if (seconds < m_DiveStart+4.0 || seconds < m_NextShot || tr[2][1] >= -0.20) return;
  float wing = 3.4;
  if (m_Shots%2 == 0) wing = -3.4;
  vector muzzle = pos + tr[0]*wing + tr[2]*1.4;
  TraceParam ray = new TraceParam();
  ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
  ray.LayerMask = EPhysicsLayerDefs.Projectile;
  ray.Start = muzzle;
  ray.End = muzzle + tr[2]*800;
  ray.Exclude = m_Plane;
  float fraction = GetGame().GetWorld().TraceMove(ray,null);
  vector site = muzzle + tr[2]*(800*fraction);
  if (site[2] > 6590) { m_Fired = true; return; }
  if (fraction >= 1 || site[2] < 6200) return;
  m_Audio.RaidFire(muzzle,site);
  GetGame().GetCallqueue().CallLater(ResolveAttack,210,false,site,muzzle);
  if (m_Shots == 0) PrintFormat("WBRaid guns pass %1 slot %2 dive seconds %3",m_Pass,m_AudioSlot,seconds-m_DiveStart);
  m_NextShot = Math.Max(m_NextShot+0.065,seconds+0.032);
  if (m_Shots == 0) m_NextShot = seconds+0.065;
  m_Shots++;
  // Only the original pullout segment counts toward the eleven-shot cutoff.
  if (pos[2] >= 6325 && site[2] >= 6440) m_PulloutShots++;
  if (m_PulloutShots >= 11) m_Fired = true;
 }

 // Shared bomb mesh trajectory, with terrain contact resolved on the server.
 protected void DropBomb(vector pos,vector velocity)
 {
  vector origin = pos-vector.Up*1.4;
  BaseWorld world = GetGame().GetWorld();
  float t = 0;
  vector site = origin;
  for (int i=1;i<=500;i++)
  {
   t = i*0.01;
   site = origin+velocity*t-vector.Up*(4.905*t*t);
   float ground = world.GetSurfaceY(site[0],site[2]);
   if (site[1] > ground) continue;
   site[1] = ground+0.15;
   m_Dropped = true;
   int duration = Math.Round(1000*t);
   m_Audio.RaidDrop(origin,site,duration);
   GetGame().GetCallqueue().CallLater(ResolveAttack,duration,false,site,origin);
   PrintFormat("WBRaid bomb %1 release %2 impact %3 flight ms %4",m_AudioSlot,origin,site,duration);
   return;
  }
 }

 protected SCR_ChimeraCharacter RaiderEnemy(AIAgent agent)
 {
  if (!agent) return null;
  SCR_ChimeraCharacter unit = SCR_ChimeraCharacter.Cast(agent.GetControlledEntity());
  if (!unit || !unit.GetCharacterController() || unit.GetCharacterController().IsDead()) return null;
  if (GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(unit)>0) return null;
  return unit;
 }

 // Only pursue wave infantry out in the field, never targets in the town.
 protected bool ClearSight(vector origin, SCR_ChimeraCharacter unit)
 {
  TraceParam ray = new TraceParam();
  ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
  ray.LayerMask = EPhysicsLayerDefs.Projectile;
  ray.Start = origin;
  ray.End = unit.GetOrigin()+vector.Up;
  ray.Exclude = m_Plane;
  return GetGame().GetWorld().TraceMove(ray,null) >= 1 || ray.TraceEnt == unit;
 }

 protected void ResolveAttack(vector site, vector muzzle)
 {
  if (!m_Audio || !Replication.IsServer()) return;
  if (m_Dropped) m_Audio.FieldImpact(site);
  int hits = 0;
  foreach (AIGroup group : m_RaidGroups)
  {
   if (!group) continue;
   array<AIAgent> agents = {};
   group.GetAgents(agents);
   foreach (AIAgent agent : agents)
   {
    SCR_ChimeraCharacter unit = RaiderEnemy(agent);
    if (!unit) continue;
    vector delta = unit.GetOrigin()-site;
    if (m_Dropped)
    {
     if (vector.Distance(site,unit.GetOrigin()) > 12) continue;
    }
    else
    {
     if (delta.LengthSq() > 6.25) continue;
     if (!m_Plane || !ClearSight(muzzle,unit)) continue;
    }
    SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(unit.FindComponent(SCR_DamageManagerComponent));
    if (!damage) continue;
    damage.Kill(Instigator.CreateInstigator(m_Pilot));
    hits++;
   }
  }
  if (m_Dropped || hits > 0) PrintFormat("WBRaid aircraft %1 impact %2 hits %3 bomb %4",m_AudioSlot,site,hits,m_Dropped);
 }

 // A level westbound approach feeds into a banked quarter turn and accelerating descent.
 protected vector LossPosition(float seconds)
 {
  if (seconds <= m_TurnSeconds) return m_In - Vector(48*seconds,0,0);
  float t = seconds - m_TurnSeconds;
  float arc = Math.Min(t * 48 / 65,1.5707963);
  float south = 65*(1 - Math.Cos(arc));
  if (t > 2.12712)
  {
   float u = (t-2.12712)/(5.0-2.12712);
   float coast = 48*(5.0-2.12712);
   south += coast*u+(m_DiveDistance-65-coast)*u*u;
  }
  return Vector(m_Out[0]+65*(1-Math.Sin(arc)),m_In[1] - (m_In[1]-m_Out[1])*t*t/25,m_In[2]-south);
 }

 protected void GuideLoss(float seconds)
 {
  Physics body = m_Plane.GetPhysics();
  if (!body) { Retire(); return; }
  float t = seconds - m_TurnSeconds;
  if (!m_Banked && t >= 0)
  {
   m_Banked = true;
   BaseVehicleControllerComponent motor = BaseVehicleControllerComponent.Cast(m_Plane.FindComponent(BaseVehicleControllerComponent));
   if (motor) motor.ForceStopEngine();
   if (m_Audio) m_Audio.CutMotor();
   PrintFormat("WBLoss turn %1",m_Plane.GetOrigin());
  }
  vector pos = LossPosition(seconds);
  float ground = GetGame().GetWorld().GetSurfaceY(pos[0],pos[2]);
  if (t >= 5 || pos[1] <= ground + 1)
  {
   if (t >= 5) pos = m_Out;
   pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0],pos[2]) + 1;
   PrintFormat("WBLoss ground %1",pos);
   if (m_Audio) m_Audio.ForestCrash(pos);
   Retire();
   return;
  }
  vector velocity = (LossPosition(seconds+0.02)-LossPosition(seconds-0.02))*25;
  vector angles = velocity.VectorToAngles();
  angles[2] = 67 * Math.Clamp((t+0.45)/0.85,0,1) * Math.Clamp((4.7-t)/2.6,0,1);
  vector tr[4];
  Math3D.AnglesToMatrix(angles,tr);
  tr[3] = pos;
  m_Plane.SetTransform(tr);
  body.SetAngularVelocity(vector.Zero);
  body.SetVelocity(velocity);
 }

 // Mission cancellation removes the entire formation, even after the leader exits.
 void Finish()
 {
  foreach (RZ_WestboundFlight wing : m_Wingmen) wing.Retire();
  m_Wingmen.Clear();
  Retire();
 }

 protected void Retire()
 {
  m_LeadPlane = null;
  GetGame().GetCallqueue().Remove(Guide);
  GetGame().GetCallqueue().Remove(ResolveAttack);
  m_RaidGroups = null;
  if (m_Audio) m_Audio.TrackStuka(m_AudioSlot,null);
  m_Audio = null;
  if (m_Plane) PrintFormat("WBFlight removing %1",m_Plane.GetOrigin());
  if (m_Pilot) SCR_EntityHelper.DeleteEntityAndChildren(m_Pilot);
  if (m_Plane) SCR_EntityHelper.DeleteEntityAndChildren(m_Plane);
  m_Pilot = null;
  m_Plane = null;
 }
}
