enum WADE_ITD_EFlightState
{
	PARKED,
	HOLDING,
	FLYING,
	FALLING,
	DOWN
}

[ComponentEditorProps(category: "GC Missions/Wade", description: "Into the Dust: an AI pilot holds this helicopter in the air, flies it along prepared tracks or lets it crash.")]
class WADE_ITD_FlightComponentClass : ScriptComponentClass
{
}

//! Seats an AI pilot and moves the helicopter, on the server only. The aircraft stays a normal physics object with
//! its engine and rotor running, so passengers, sound and network movement work as in any other helicopter.
//! Aircraft and pilot cannot be hurt until it has crashed.
class WADE_ITD_FlightComponent : ScriptComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Character that flies the helicopter.", "et")]
	protected ResourceName m_sPilotPrefab;

	[Attribute("", UIWidgets.ResourceNamePicker, "Flights in the order they are flown.", "conf")]
	protected ref array<ResourceName> m_aTracks;

	protected ref array<ref WADE_ITD_FlightTrack> m_aFlights = {};
	protected ref WADE_ITD_FlightTrack m_Track;
	protected WADE_ITD_EFlightState m_eState;
	protected ChimeraCharacter m_Pilot;
	protected HelicopterControllerComponent m_Controller;
	protected float m_fClock;
	protected float m_fStill;
	protected vector m_vStartShift;
	protected vector m_vStartLean;
	protected vector m_vHold[4];

	//! How fast position and rotation errors are taken out, per second.
	protected static const float POSITION_GAIN = 5;
	protected static const float ROTATION_GAIN = 7;
	//! Fastest correction on top of the track's own speed, in meters per second.
	protected static const float MAX_CORRECTION = 12;
	//! Seconds over which the held pose is blended into the track.
	protected static const float EASE_SECONDS = 3;
	//! Look-ahead used to read speed from the track, in seconds.
	protected static const float LOOK_AHEAD = 0.02;
	//! The crash as in the original: a push up, a fall, and a softer last bit.
	protected static const float CRASH_PUSH = 5;
	protected static const float SOFT_HEIGHT = 4.5;
	protected static const float SOFT_SPEED = 4;
	//! Longest fall in seconds, for a wreck that never lies still.
	protected static const float LONGEST_FALL = 8;
	protected static const int REFUEL_MS = 60000;
	protected static const ref array<string> ROTOR_SLOTS = {"RotorMain", "RotorTail"};

	//------------------------------------------------------------------------------------------------
	WADE_ITD_EFlightState GetState()
	{
		return m_eState;
	}

	//------------------------------------------------------------------------------------------------
	ChimeraCharacter GetPilot()
	{
		return m_Pilot;
	}

	//------------------------------------------------------------------------------------------------
	void StartEngine()
	{
		if (m_Controller && !m_Controller.IsEngineOn())
			m_Controller.StartEngine();
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the helicopter somewhere with everybody in it and keeps it there.
	void HoldAt(vector place, float heading)
	{
		IEntity owner = GetOwner();
		BuildTransform(place, Vector(heading, 0, 0), m_vHold);
		BaseGameEntity body = BaseGameEntity.Cast(owner);
		if (body && vector.Distance(owner.GetOrigin(), place) > 1)
			body.Teleport(m_vHold);

		m_Track = null;
		TakeControl(WADE_ITD_EFlightState.HOLDING);
	}

	//------------------------------------------------------------------------------------------------
	//! Starts a flight from wherever the helicopter is.
	bool Fly(int index)
	{
		if (!m_aFlights.IsIndexValid(index))
			return false;

		m_Track = m_aFlights[index];
		vector position;
		vector attitude;
		m_Track.Sample(0, position, attitude);
		vector current[4];
		GetOwner().GetWorldTransform(current);
		m_vStartShift = current[3] - position;
		m_vStartLean = GetAttitude(current) - attitude;
		m_vStartLean[0] = Math.MapAngle(m_vStartLean[0]);
		m_fClock = 0;
		TakeControl(WADE_ITD_EFlightState.FLYING);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The engines quit and the helicopter comes down.
	void Crash()
	{
		m_Track = null;
		m_eState = WADE_ITD_EFlightState.FALLING;
		m_fClock = 0;
		m_fStill = 0;
		if (m_Controller)
			m_Controller.StopEngine();

		Physics physics = GetOwner().GetPhysics();
		physics.EnableGravity(true);
		physics.SetVelocity(Vector(0, CRASH_PUSH, 0));
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeControl(WADE_ITD_EFlightState state)
	{
		IEntity owner = GetOwner();
		m_eState = state;
		if (m_Controller)
			m_Controller.SetPersistentWheelBrake(false);

		Physics physics = owner.GetPhysics();
		physics.SetActive(ActiveState.ALWAYS_ACTIVE);
		physics.EnableGravity(false);
		SetEventMask(owner, EntityEvent.SIMULATE);
	}

	//------------------------------------------------------------------------------------------------
	protected void HoldStill(IEntity owner)
	{
		vector current[4];
		owner.GetWorldTransform(current);
		vector shift = m_vHold[3] - current[3];
		vector turn = GetTurn(current, m_vHold);
		Physics physics = owner.GetPhysics();
		physics.SetVelocity(shift * POSITION_GAIN);
		physics.SetAngularVelocity(turn * ROTATION_GAIN);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fall(IEntity owner, float timeSlice)
	{
		m_fClock += timeSlice;
		Physics physics = owner.GetPhysics();
		vector velocity = physics.GetVelocity();
		vector place = owner.GetOrigin();
		float height = place[1] - owner.GetWorld().GetSurfaceY(place[0], place[2]);
		if (height < SOFT_HEIGHT && velocity[1] < -SOFT_SPEED)
		{
			velocity[1] = -SOFT_SPEED;
			physics.SetVelocity(velocity);
		}

		if (velocity.Length() < 0.4 && m_fClock > 1.5)
			m_fStill += timeSlice;

		if (m_fStill < 0.3 && m_fClock < LONGEST_FALL)
			return;

		m_eState = WADE_ITD_EFlightState.DOWN;
		ClearEventMask(owner, EntityEvent.SIMULATE);
		physics.SetActive(ActiveState.ACTIVE);
		GetGame().GetCallqueue().Remove(FillTanks);
		WADE_ITD_Tools.SetFuel(owner, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Track pose at a time, with the starting pose eased out over the first seconds.
	protected void GetTargetTransform(float seconds, out vector transform[4])
	{
		vector position;
		vector attitude;
		m_Track.Sample(seconds, position, attitude);
		float ease = 1 - Math.Clamp(seconds / EASE_SECONDS, 0, 1);
		ease = ease * ease * (3 - 2 * ease);
		BuildTransform(position + m_vStartShift * ease, attitude + m_vStartLean * ease, transform);
	}

	//------------------------------------------------------------------------------------------------
	//! Steers the physics body: the track's own speed and turn rate, plus a gentle pull back onto the track.
	protected void Steer(IEntity owner, float timeSlice)
	{
		m_fClock += timeSlice;
		if (m_fClock >= m_Track.GetDuration())
		{
			GetTargetTransform(m_Track.GetDuration(), m_vHold);
			m_Track = null;
			m_eState = WADE_ITD_EFlightState.HOLDING;
			return;
		}

		vector now[4];
		vector next[4];
		vector current[4];
		GetTargetTransform(m_fClock, now);
		GetTargetTransform(m_fClock + LOOK_AHEAD, next);
		owner.GetWorldTransform(current);
		Physics physics = owner.GetPhysics();
		vector center = physics.GetCenterOfMass();
		vector goal = center.Multiply4(now);
		vector ahead = center.Multiply4(next);
		vector error = goal - center.Multiply4(current);
		vector correction = error * POSITION_GAIN;
		if (correction.Length() > MAX_CORRECTION)
			correction = correction.Normalized() * MAX_CORRECTION;

		vector turn = GetTurn(now, next) * (1 / LOOK_AHEAD);
		vector turnBack = GetTurn(current, now) * ROTATION_GAIN;
		physics.SetVelocity((ahead - goal) * (1 / LOOK_AHEAD) + correction);
		physics.SetAngularVelocity(turn + turnBack);
	}

	//------------------------------------------------------------------------------------------------
	//! Heading, nose-up angle and right bank of a transform, in degrees.
	protected static vector GetAttitude(vector transform[4])
	{
		float heading = Math.Atan2(transform[2][0], transform[2][2]) * Math.RAD2DEG;
		float nose = Math.Asin(Math.Clamp(transform[2][1], -1, 1)) * Math.RAD2DEG;
		float bank = Math.Atan2(-transform[0][1], transform[1][1]) * Math.RAD2DEG;
		return Vector(heading, nose, bank);
	}

	//------------------------------------------------------------------------------------------------
	protected static void BuildTransform(vector position, vector attitude, out vector transform[4])
	{
		float heading = attitude[0] * Math.DEG2RAD;
		float nose = attitude[1] * Math.DEG2RAD;
		float bank = attitude[2] * Math.DEG2RAD;
		vector forward = Vector(Math.Cos(nose) * Math.Sin(heading), Math.Sin(nose), Math.Cos(nose) * Math.Cos(heading));
		vector side = Vector(Math.Cos(heading), 0, -Math.Sin(heading));
		vector up = forward * side;
		transform[0] = side * Math.Cos(bank) - up * Math.Sin(bank);
		transform[1] = up * Math.Cos(bank) + side * Math.Sin(bank);
		transform[2] = forward;
		transform[3] = position;
	}

	//------------------------------------------------------------------------------------------------
	//! Small rotation that takes one transform to another, as an axis scaled by radians.
	protected static vector GetTurn(vector from[4], vector to[4])
	{
		return (from[0] * to[0] + from[1] * to[1] + from[2] * to[2]) * 0.5;
	}

	//------------------------------------------------------------------------------------------------
	//! People step out right under the rotors.
	protected void MakeRotorsHarmless()
	{
		SlotManagerComponent slots = SlotManagerComponent.Cast(GetOwner().FindComponent(SlotManagerComponent));
		if (!slots)
			return;

		foreach (string name : ROTOR_SLOTS)
		{
			EntitySlotInfo slot = slots.GetSlotByName(name);
			if (!slot || !slot.GetAttachedEntity())
				continue;

			IEntity rotor = slot.GetAttachedEntity();
			SCR_RotorDamageManagerComponent damage = SCR_RotorDamageManagerComponent.Cast(rotor.FindComponent(SCR_RotorDamageManagerComponent));
			if (damage)
				damage.ClearEventMask(rotor, EntityEvent.CONTACT);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FillTanks()
	{
		WADE_ITD_Tools.SetFuel(GetOwner(), 1);
	}

	//------------------------------------------------------------------------------------------------
	//! The aircraft with everything attached to it: rotors, doors and weapons have damage managers of their own.
	protected void MakeInvincible(IEntity part)
	{
		if (ChimeraCharacter.Cast(part))
			return;

		WADE_ITD_Tools.MakeInvincible(part);
		IEntity child = part.GetChildren();
		while (child)
		{
			MakeInvincible(child);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeatPilot()
	{
		PilotCompartmentSlot seat = m_Controller.GetPilotCompartmentSlot();
		Resource resource = Resource.Load(m_sPilotPrefab);
		if (!seat || seat.IsOccupied() || !resource || !resource.IsValid())
			return false;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		seat.GetPassengerPointInfo().GetWorldTransform(params.Transform);
		// The character appears standing before it takes its seated pose, so start it lower.
		params.Transform[3] = params.Transform[3] - params.Transform[1] * 1.1;
		m_Pilot = ChimeraCharacter.Cast(GetGame().SpawnEntityPrefab(resource, null, params));
		if (!m_Pilot)
			return false;

		WADE_ITD_Tools.MakeInvincible(m_Pilot);
		CompartmentAccessComponent access = m_Pilot.GetCompartmentAccessComponent();
		return access && access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void LoadFlights()
	{
		if (!m_aTracks)
			return;

		foreach (ResourceName name : m_aTracks)
		{
			WADE_ITD_FlightTrack flight = WADE_ITD_FlightTrack.Load(name);
			if (!flight)
			{
				PrintFormat("WADE_ITD | %1: flight %2 cannot be used", GetOwner().GetName(), name, level: LogLevel.ERROR);
				return;
			}

			m_aFlights.Insert(flight);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Setup()
	{
		IEntity owner = GetOwner();
		m_Controller = HelicopterControllerComponent.Cast(owner.FindComponent(HelicopterControllerComponent));
		if (!m_Controller)
			m_Controller = HelicopterControllerComponent.Cast(Vehicle.Cast(owner).GetVehicleController());

		if (!m_Controller)
		{
			PrintFormat("WADE_ITD | %1: no helicopter controller", owner.GetName(), level: LogLevel.ERROR);
			return;
		}

		LoadFlights();
		m_Controller.SetEngineStartupChance(100);
		m_Controller.SetPersistentWheelBrake(true);
		MakeRotorsHarmless();
		MakeInvincible(owner);
		if (!SeatPilot())
			PrintFormat("WADE_ITD | %1: the pilot could not be seated", owner.GetName(), level: LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnSimulate(IEntity owner, float timeSlice)
	{
		if (timeSlice <= 0)
			return;

		switch (m_eState)
		{
			case WADE_ITD_EFlightState.HOLDING:
				HoldStill(owner);
				break;

			case WADE_ITD_EFlightState.FLYING:
				Steer(owner, timeSlice);
				break;

			case WADE_ITD_EFlightState.FALLING:
				Fall(owner, timeSlice);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		// The crew needs the seats, which are ready one step after the vehicle itself.
		GetGame().GetCallqueue().CallLater(Setup, 1000);
		GetGame().GetCallqueue().CallLater(FillTanks, REFUEL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Setup);
		GetGame().GetCallqueue().Remove(FillTanks);
		super.OnDelete(owner);
	}
}
