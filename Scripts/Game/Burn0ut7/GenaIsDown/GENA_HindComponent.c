[ComponentEditorProps(category: "GameScripted/Burn0ut7", description: "Gena Is Down: flies this helicopter along a prepared path.")]
class GENA_HindComponentClass : ScriptComponentClass
{
}

//! Keeps the helicopter on its path. A player in the pilot seat owns the aircraft's physics on their own
//! machine while the server keeps correcting it, so both steer along the same path.
class GENA_HindComponent : ScriptComponent
{
	protected static const float POSITION_GAIN = 4;
	protected static const float ROTATION_GAIN = 6;
	protected static const float MAX_CORRECTION = 25;
	protected static const float LOOK_AHEAD = 0.02;
	protected static const ResourceName FIRE = "{93CAB5E5559B5C32}Particles/Vehicle/Vehicle_fire_engine_big.ptc";
	protected static const ResourceName SMOKE = "{9304E578C59182AB}Particles/Vehicle/Vehicle_smoke_BTR_damaged_black_01.ptc";
	protected static const ResourceName BLAST = "{B6275B6B9E29E9ED}Particles/Weapon/Explosion_RPG7V1.ptc";
	protected static const ResourceName BLAST_SOUND = "{6FC67D2C9BF229AB}Sounds/Weapons/Ammo/RPG7/Explosion/Weapons_Ammo_Rocket_RPG7.acp";
	protected static const ResourceName CRASH = "{7406A7D9F088C38D}Particles/Vehicle/Helicopter/Helicopter_Explosion.ptc";
	protected static const vector ENGINE_PLACE = "0 2.6 -1";
	//! Hovers until the crew is aboard, however long that takes.
	protected static const float HOVER_LIMIT = 3600;

	[RplProp(onRplName: "OnPathChanged")]
	protected ref array<vector> m_aPlaces = {};
	[RplProp()]
	protected float m_fSpeed;
	[RplProp()]
	protected float m_fHit;
	//! Moment the ground fire builds up to.
	[RplProp()]
	protected float m_fPeak;
	[RplProp()]
	protected ref array<vector> m_aGuns = {};
	//! Middle of the town that the helicopter strafes.
	[RplProp()]
	protected vector m_vTown;
	//! Ends its flight on the ground below the last place instead of in a crash.
	[RplProp()]
	protected bool m_bLands;
	[RplProp()]
	protected WorldTimestamp m_Start;
	[RplProp(onRplName: "OnFlyingChanged")]
	protected bool m_bFlying;

	protected ref GENA_FlightPath m_Path;
	protected RplComponent m_Rpl;
	protected bool m_bBurning;
	protected bool m_bCrashed;
	protected float m_fEngineTick;
	protected ref GENA_GroundFire m_Fire;
	protected ref GENA_StrafeRun m_Run;

	//------------------------------------------------------------------------------------------------
	//! Server only. The aircraft hovers at the beginning of its path until Depart is called.
	//! \param[in] hit Seconds into the flight at which a missile hits. Zero for an aircraft that is spared.
	//! \param[in] peak Seconds into the flight at which the strafing run ends and the ground fire is at its worst.
	//! \param[in] guns World positions the ground fire comes from.
	//! \param[in] town Middle of the area the helicopter strafes.
	//! \param[in] lands Ends the flight with a landing.
	void Fly(array<vector> places, float speed, float hit, float peak, array<vector> guns, vector town, bool lands)
	{
		m_vTown = town;
		m_bLands = lands;
		m_aGuns.Copy(guns);
		m_aPlaces.Copy(places);
		m_fSpeed = speed;
		m_fHit = hit;
		m_fPeak = peak;
		m_Start = GetNow().PlusSeconds(HOVER_LIMIT);
		m_bFlying = true;
		Replication.BumpMe();
		OnPathChanged();
		OnFlyingChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. Starts the flight along the path.
	void Depart()
	{
		m_Start = GetNow();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! True once the engine is off and the main rotor has slowed down.
	bool IsSpunDown()
	{
		VehicleHelicopterSimulation simulation = VehicleHelicopterSimulation.Cast(GetOwner().FindComponent(VehicleHelicopterSimulation));
		return !simulation || (!simulation.EngineIsOn() && Math.AbsFloat(simulation.RotorGetRPM(0)) < Math.AbsFloat(simulation.RotorGetRPMTarget(0)) * 0.3);
	}

	//------------------------------------------------------------------------------------------------
	//! True once the main rotor turns at full speed.
	bool IsSpunUp()
	{
		VehicleHelicopterSimulation simulation = VehicleHelicopterSimulation.Cast(GetOwner().FindComponent(VehicleHelicopterSimulation));
		return simulation && simulation.EngineIsOn() && Math.AbsFloat(simulation.RotorGetRPM(0)) >= Math.AbsFloat(simulation.RotorGetRPMTarget(0)) * 0.9;
	}

	//------------------------------------------------------------------------------------------------
	//! Every machine keeps the engine running, because a helicopter flown by AI or by nobody would not start it.
	protected void KeepEngineOn(IEntity owner)
	{
		VehicleHelicopterSimulation simulation = VehicleHelicopterSimulation.Cast(owner.FindComponent(VehicleHelicopterSimulation));
		if (!simulation || simulation.EngineIsOn())
			return;

		if (m_Rpl && (m_Rpl.IsOwner() || !m_Rpl.IsProxy()))
		{
			HelicopterControllerComponent controller = HelicopterControllerComponent.Cast(Vehicle.Cast(owner).GetVehicleController());
			if (controller)
			{
				controller.SetEngineStartupChance(100);
				controller.StartEngine();
			}
		}

		if (!simulation.EngineIsOn())
			simulation.EngineStart();
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. The aircraft becomes an ordinary physics object again.
	void LetGo()
	{
		m_bFlying = false;
		Replication.BumpMe();
		OnFlyingChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected WorldTimestamp GetNow()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		return world.GetServerTimestamp();
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds since the flight began, below zero while hovering at its start.
	float GetClock()
	{
		return GetNow().DiffSeconds(m_Start);
	}

	//------------------------------------------------------------------------------------------------
	float GetDuration()
	{
		if (!m_Path)
			return 0;

		return m_Path.GetDuration();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPathChanged()
	{
		if (m_aPlaces.Count() > 1 && m_fSpeed > 0)
			m_Path = new GENA_FlightPath(m_aPlaces, m_fSpeed, m_fHit, m_fPeak, m_bLands);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFlyingChanged()
	{
		IEntity owner = GetOwner();
		Physics physics = owner.GetPhysics();
		if (m_bFlying)
		{
			OnPathChanged();
			SetEventMask(owner, EntityEvent.SIMULATE | EntityEvent.FRAME);
			if (physics)
				physics.SetActive(ActiveState.ALWAYS_ACTIVE);

			return;
		}

		ClearEventMask(owner, EntityEvent.SIMULATE);
		if (!physics)
			return;

		// One that has landed must not carry any push from the steering into the hands of the pilot.
		if (m_bLands)
		{
			physics.SetVelocity(vector.Zero);
			physics.SetAngularVelocity(vector.Zero);
		}

		physics.EnableGravity(true);
		physics.SetActive(ActiveState.ACTIVE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnSimulate(IEntity owner, float timeSlice)
	{
		Steer(owner, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	protected void Steer(IEntity owner, float timeSlice)
	{
		if (timeSlice <= 0 || !m_bFlying || !m_Path || !m_Rpl || (!m_Rpl.IsOwner() && m_Rpl.IsProxy()))
			return;

		Physics physics = owner.GetPhysics();
		if (!physics)
			return;

		float clock = Math.Max(GetClock(), 0);

		// The engine replays recent physics steps on the pilot's machine whenever the server corrects it. Reading
		// the clock from where the aircraft is, instead of from the time, gives the same answer in every replay.
		if (clock > 0 && m_Rpl.IsProxy())
			clock = m_Path.FindClock(owner.GetOrigin(), clock);

		vector now[4];
		vector next[4];
		vector current[4];
		m_Path.GetTransform(clock, now);
		m_Path.GetTransform(clock + LOOK_AHEAD, next);
		if (GetClock() <= 0)
			Math3D.MatrixCopy(now, next);

		owner.GetWorldTransform(current);
		vector center = physics.GetCenterOfMass();
		vector goal = center.Multiply4(now);
		vector correction = goal - center.Multiply4(current);
		correction = correction * POSITION_GAIN;
		if (correction.Length() > MAX_CORRECTION)
			correction = correction.Normalized() * MAX_CORRECTION;

		physics.SetActive(ActiveState.ALWAYS_ACTIVE);
		physics.EnableGravity(false);
		physics.SetVelocity((center.Multiply4(next) - goal) * (1 / LOOK_AHEAD) + correction);
		physics.SetAngularVelocity(GetTurn(now, next) * (1 / LOOK_AHEAD) + GetTurn(current, now) * ROTATION_GAIN);
	}

	//------------------------------------------------------------------------------------------------
	//! Small rotation that takes one transform to another, as an axis scaled by radians.
	protected vector GetTurn(vector from[4], vector to[4])
	{
		return (from[0] * to[0] + from[1] * to[1] + from[2] * to[2]) * 0.5;
	}

	//------------------------------------------------------------------------------------------------
	//! Shuts down a helicopter that is on the ground.
	protected void StopEngine(IEntity owner)
	{
		HelicopterControllerComponent controller = HelicopterControllerComponent.Cast(Vehicle.Cast(owner).GetVehicleController());
		if (controller && controller.IsEngineOn() && m_Rpl && (m_Rpl.IsOwner() || !m_Rpl.IsProxy()))
			controller.StopEngine(false);
	}

	//------------------------------------------------------------------------------------------------
	//! Every machine shows the ground fire, the hit and the crash on its own, at the same moments of the flight.
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		m_fEngineTick -= timeSlice;
		if (m_bFlying && m_fEngineTick <= 0)
		{
			m_fEngineTick = 0.25;
			if (m_bLands && GetDuration() > 0 && GetClock() >= GetDuration())
				StopEngine(owner);
			else
				KeepEngineOn(owner);
		}

		if (!m_Path || System.IsConsoleApp())
		{
			if (!m_bFlying)
				ClearEventMask(owner, EntityEvent.FRAME);

			return;
		}

		if (!m_Fire)
		{
			m_Fire = new GENA_GroundFire(owner, m_Path, m_aGuns, m_fPeak, m_fHit > 0);
			m_Run = new GENA_StrafeRun(owner, m_Path, m_vTown, m_fPeak);
		}

		float clock = GetClock();
		m_Fire.Update(clock);
		m_Run.Update(clock);
		// What is still in the air when the flight ends has to come down too.
		if (!m_bFlying && m_Fire.IsOver(clock) && m_Run.IsOver(clock))
			ClearEventMask(owner, EntityEvent.FRAME);

		if (m_fHit <= 0 || clock < m_fHit)
			return;

		if (!m_bBurning)
		{
			m_bBurning = true;
			ShowBlast(BLAST, owner.CoordToParent(ENGINE_PLACE));
			GENA_Shots.Shake(owner, 3, 1.2);
			Burn(FIRE);
			Burn(SMOKE);
		}

		if (m_bCrashed || clock < GetDuration())
			return;

		m_bCrashed = true;
		ShowBlast(CRASH, owner.GetOrigin());
		GENA_Shots.Shake(owner, 5, 0.5);
		GENA_Director director = GENA_Director.GetInstance();
		if (director)
			director.OnImpact();
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowBlast(ResourceName effect, vector place)
	{
		GENA_Shots.ShowEffect(effect, place);
		GENA_Shots.Play(BLAST_SOUND, "SOUND_EXPLOSION", place);
	}

	//------------------------------------------------------------------------------------------------
	protected void Burn(ResourceName effect)
	{
		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.Parent = GetOwner();
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = ENGINE_PLACE;
		ParticleEffectEntity.SpawnParticleEffect(effect, params);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		m_Rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		m_Fire = null;
		m_Run = null;
		super.OnDelete(owner);
	}
}
