[ComponentEditorProps(category: "Westbound")]
class RZ_WBKubelSoundComponentClass : ScriptComponentClass {}

// Only the two Kubels use this emitter. Read the local wheel simulation on every client.
class RZ_WBKubelSoundComponent : ScriptComponent
{
 protected SCR_VehicleSoundComponent m_Sound;
 protected VehicleWheeledSimulation m_Sim;
 protected AudioHandle m_Loop = AudioHandle.Invalid;
 protected bool m_Running;
 protected bool m_Reported;
 protected int m_Retry;

 override void OnPostInit(IEntity owner)
 {
  super.OnPostInit(owner);
  if (!GetGame().InPlayMode() || RplSession.Mode() == RplMode.Dedicated) return;
  GetGame().GetCallqueue().CallLater(UpdateMotor, 50, true);
 }

 protected void UpdateMotor()
 {
  IEntity car = GetOwner();
  if (!car) return;
  if (!m_Sim) m_Sim = VehicleWheeledSimulation.Cast(car.FindComponent(VehicleWheeledSimulation));
  if (!m_Sound) m_Sound = SCR_VehicleSoundComponent.Cast(car.FindComponent(SCR_VehicleSoundComponent));
  if (!m_Sim || !m_Sound) return;
  bool running = m_Sim.EngineIsOn();
  if (!running && !m_Running) return;

  vector tr[4];
  car.GetTransform(tr);
  tr[3] = car.CoordToParent("0 0.65 -1.25");
  m_Sound.SetTransformation(tr);
  if (!running)
  {
   m_Sound.SetSignalValueStr("EngineOn", 0);
   if (m_Sound && m_Loop != AudioHandle.Invalid) m_Sound.Terminate(m_Loop);
   m_Loop = AudioHandle.Invalid;
   m_Sound.SoundEventTransform("SOUND_ENGINE_STOP", tr);
   m_Running = false;
   m_Retry = 0;
   m_Reported = false;
   return;
  }

  float rpm = Math.Clamp(m_Sim.EngineGetRPM(), 850, 7800);
  m_Sound.SetSignalValueStr("EngineOn", 1);
  m_Sound.SetSignalValueStr("EngineRPM", rpm);
  m_Sound.SetSignalValueStr("EngineThrust", Math.Clamp(m_Sim.EngineGetLoad(), 0, 1));
  m_Sound.SetSignalValueStr("Fuel1", 1);
  if (!m_Running)
  {
   m_Running = true;
   m_Sound.SoundEventTransform("SOUND_ENGINE_START", tr);
  }
  if (m_Loop != AudioHandle.Invalid && AudioSystem.IsSoundPlayed(m_Loop))
  {
   m_Sound.SetSoundTransformation(m_Loop, tr);
   if (!m_Reported)
   {
    PrintFormat("WBKubelAudio %1 engine loop active at %2 RPM", car.GetName(), rpm);
    m_Reported = true;
   }
   return;
  }
  if (m_Retry > 0)
  {
   m_Retry--;
   return;
  }
  m_Loop = m_Sound.SoundEventTransform("SOUND_ENGINE_LP", tr);
  m_Retry = 10;
 }

 override void OnDelete(IEntity owner)
 {
  if (GetGame()) GetGame().GetCallqueue().Remove(UpdateMotor);
  if (m_Sound && m_Loop != AudioHandle.Invalid) m_Sound.Terminate(m_Loop);
  super.OnDelete(owner);
 }
}
