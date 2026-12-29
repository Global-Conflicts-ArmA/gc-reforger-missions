//! The flights of one helicopter to a landing zone and back to its helipad.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sLandingZone")]
class WADE_HC_FlightRoute
{
	[Attribute("", UIWidgets.EditBox, "Name of the landing zone, as used by the airlift component.")]
	string m_sLandingZone;

	[Attribute("", UIWidgets.ResourceNamePicker, "Flight from the helipad to the landing zone.", "conf")]
	ResourceName m_sIn;

	[Attribute("", UIWidgets.ResourceNamePicker, "Flight from the landing zone back to the helipad.", "conf")]
	ResourceName m_sOut;
}

[ComponentEditorProps(category: "GameScripted/Wade", description: "House Call: an AI pilot flies this helicopter along prepared flight tracks.")]
class WADE_HC_FlightComponentClass : ScriptComponentClass
{
}

//! Seats an AI pilot and flies the helicopter along a flight track, on the server only.
//! The aircraft stays a normal physics object with its engine and rotor running, so passengers, damage,
//! sound and network movement work as in any other helicopter. Neither the aircraft nor its pilot can be hurt.
//! If the pilot is lost anyway, the track lets go and the aircraft falls like any other.
class WADE_HC_FlightComponent : ScriptComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Character that flies the helicopter.", "et")]
	protected ResourceName m_sPilotPrefab;

	[Attribute("", UIWidgets.ResourceNamePicker, "Flights in the order they are flown. The first starts on the helipad, each next one starts where the one before ends.", "conf")]
	protected ref array<ResourceName> m_aTracks;

	[Attribute("0", UIWidgets.EditBox, "After the last flight the helicopter goes on with this one, counted from zero.", params: "0 20")]
	protected int m_iRepeatFrom;

	[Attribute("", UIWidgets.Object, "Landing zones this helicopter can be sent to instead of the fixed flights above.")]
	protected ref array<ref WADE_HC_FlightRoute> m_aRoutes;

	protected ref array<ref WADE_HC_FlightTrack> m_aFlights = {};
	protected int m_iNext;
	protected ref WADE_HC_FlightTrack m_Track;
	protected ChimeraCharacter m_Pilot;
	protected HelicopterControllerComponent m_Controller;
	protected float m_fClock;
	protected float m_fEase;
	protected float m_fDeviation;
	protected vector m_vStartShift;
	protected vector m_vStartLean;
	protected bool m_bAtLandingZone;
	protected bool m_bStanding;
	protected bool m_bSpoolingUp;
	protected float m_fSettle;
	protected vector m_vStand[4];

	protected static const int REFUEL_MS = 60000;
	//! How fast position and rotation errors are taken out, per second.
	protected static const float POSITION_GAIN = 5;
	protected static const float ROTATION_GAIN = 7;
	//! Fastest correction on top of the track's own speed, in meters per second.
	protected static const float MAX_CORRECTION = 12;
	//! Height above the start of the track at which the helicopter counts as lifted off, in meters.
	protected static const float OFF_GROUND = 5;
	//! Seconds over which the parked pose is blended into the track.
	protected static const float EASE_SECONDS = 3;
	//! Look-ahead used to read speed from the track, in seconds.
	protected static const float LOOK_AHEAD = 0.02;
	//! Seconds the skids get to settle before the aircraft is held where it stands.
	protected static const float SETTLE_SECONDS = 1.2;
	//! A flight that ends this far from the helipad ends at a landing zone, in meters.
	protected static const float AWAY_DISTANCE = 100;
	//! Main rotor speed below which the aircraft no longer needs holding.
	protected static const float STILL_ROTOR_RPM = 20;
	protected static const ref array<string> ROTOR_SLOTS = {"RotorMain", "RotorTail"};

	//------------------------------------------------------------------------------------------------
	bool IsFlying()
	{
		return m_Track != null;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAtLandingZone()
	{
		return m_bAtLandingZone;
	}

	//------------------------------------------------------------------------------------------------
	//! True in flight, once the skids are well clear of the ground it started from.
	bool HasLiftedOff()
	{
		return m_Track && GetOwner().GetOrigin()[1] > m_Track.GetStart()[1] + OFF_GROUND;
	}

	//------------------------------------------------------------------------------------------------
	//! Distance between the helicopter and its track, in meters.
	float GetDeviation()
	{
		return m_fDeviation;
	}

	//------------------------------------------------------------------------------------------------
	float GetClock()
	{
		return m_fClock;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds until the current flight ends, zero on the ground.
	float GetSecondsLeft()
	{
		if (!m_Track)
			return 0;

		return m_Track.GetDuration() - m_fClock;
	}

	//------------------------------------------------------------------------------------------------
	//! The attack helicopter's burst under way, or the next one if it starts within the lead time.
	WADE_HC_FireWindow GetFireWindow(float lead)
	{
		if (!m_Track)
			return null;

		return m_Track.GetFireWindow(m_fClock, lead);
	}

	//------------------------------------------------------------------------------------------------
	//! The helicopter's own helipad.
	vector GetHome()
	{
		if (m_aFlights.IsEmpty())
			return GetOwner().GetOrigin();

		return m_aFlights[0].GetStart();
	}

	//------------------------------------------------------------------------------------------------
	ChimeraCharacter GetPilot()
	{
		return m_Pilot;
	}

	//------------------------------------------------------------------------------------------------
	//! True while the pilot lives, sits at the controls and the aircraft can still fly.
	bool CanFly()
	{
		if (!m_Pilot || !m_Controller || !GetOwner().GetPhysics())
			return false;

		CharacterControllerComponent character = m_Pilot.GetCharacterController();
		if (!character || character.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		if (CompartmentAccessComponent.GetVehicleIn(m_Pilot) != GetOwner())
			return false;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(GetOwner());
		return !damage || damage.GetState() != EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! True once the main rotor turns at flying speed.
	bool IsRotorReady()
	{
		VehicleHelicopterSimulation simulation = GetSimulation();
		return simulation && simulation.EngineIsOn() && simulation.RotorGetRPM(0) >= simulation.RotorGetRPMTarget(0) * 0.95;
	}

	//------------------------------------------------------------------------------------------------
	float GetRotorSpeed()
	{
		VehicleHelicopterSimulation simulation = GetSimulation();
		if (!simulation)
			return 0;

		return simulation.RotorGetRPM(0);
	}

	//------------------------------------------------------------------------------------------------
	protected VehicleHelicopterSimulation GetSimulation()
	{
		if (!m_Controller)
			return null;

		return m_Controller.GetSimulation();
	}

	//------------------------------------------------------------------------------------------------
	void StartEngine()
	{
		// Asking again during the start would begin it anew.
		if (!m_Controller || m_bSpoolingUp || m_Controller.IsEngineOn())
			return;

		m_Controller.StartEngine();
		if (m_Track)
			return;

		Stand();
		m_bSpoolingUp = true;
	}

	//------------------------------------------------------------------------------------------------
	void StopEngine()
	{
		m_bSpoolingUp = false;
		if (m_Controller && m_Controller.IsEngineOn())
			m_Controller.StopEngine();
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds from lift-off to the first burst of the next flight.
	float GetNextFirstShot()
	{
		if (!m_aFlights.IsIndexValid(m_iNext))
			return 0;

		return m_aFlights[m_iNext].GetFirstShot();
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds the next flight takes.
	float GetNextDuration()
	{
		if (!m_aFlights.IsIndexValid(m_iNext))
			return 0;

		return m_aFlights[m_iNext].GetDuration();
	}

	//------------------------------------------------------------------------------------------------
	bool FlyNextLeg()
	{
		if (!m_aFlights.IsIndexValid(m_iNext) || !Fly(m_aFlights[m_iNext]))
			return false;

		m_iNext++;
		if (!m_aFlights.IsIndexValid(m_iNext))
			m_iNext = m_iRepeatFrom;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Flies one of the prepared flights out of turn. The next flight in line stays the same.
	bool FlyLeg(int index)
	{
		return Fly(GetLeg(index));
	}

	//------------------------------------------------------------------------------------------------
	WADE_HC_FlightTrack GetLeg(int index)
	{
		if (!m_aFlights.IsIndexValid(index))
			return null;

		return m_aFlights[index];
	}

	//------------------------------------------------------------------------------------------------
	WADE_HC_FlightTrack GetNextLeg()
	{
		return GetLeg(m_iNext);
	}

	//------------------------------------------------------------------------------------------------
	//! Where the current flight will be in so many seconds. False when it is over by then, or when there is none.
	bool GetPlaceIn(float seconds, out vector place)
	{
		if (!m_Track || m_fClock + seconds >= m_Track.GetDuration())
			return false;

		vector attitude;
		m_Track.Sample(m_fClock + seconds, place, attitude);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Fly(WADE_HC_FlightTrack track)
	{
		if (!track || m_Track || !CanFly())
			return false;

		IEntity owner = GetOwner();
		vector position;
		vector attitude;
		track.Sample(0, position, attitude);
		vector current[4];
		owner.GetWorldTransform(current);
		m_vStartShift = current[3] - position;
		m_vStartLean = GetAttitude(current) - attitude;
		m_vStartLean[0] = Math.MapAngle(m_vStartLean[0]);
		m_fClock = 0;
		m_fDeviation = 0;
		m_bStanding = false;
		m_Track = track;
		m_Controller.SetPersistentWheelBrake(false);
		Physics physics = owner.GetPhysics();
		physics.SetActive(ActiveState.ALWAYS_ACTIVE);
		physics.EnableGravity(false);
		SetEventMask(owner, EntityEvent.SIMULATE);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Hands the aircraft back to normal physics.
	protected void Release()
	{
		IEntity owner = GetOwner();
		ClearEventMask(owner, EntityEvent.SIMULATE);
		m_Track = null;
		m_bStanding = false;
		Physics physics = owner.GetPhysics();
		if (physics)
		{
			physics.EnableGravity(true);
			physics.SetActive(ActiveState.ACTIVE);
		}

		if (m_Controller)
			m_Controller.SetPersistentWheelBrake(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the aircraft on its skids and keeps it there: a turning rotor slowly pushes it across the ground.
	protected void Stand()
	{
		Release();
		m_bStanding = true;
		m_fSettle = SETTLE_SECONDS;
		Physics physics = GetOwner().GetPhysics();
		if (physics)
			physics.SetActive(ActiveState.ALWAYS_ACTIVE);

		SetEventMask(GetOwner(), EntityEvent.SIMULATE);
	}

	//------------------------------------------------------------------------------------------------
	protected void HoldStill(IEntity owner, float timeSlice)
	{
		if (m_fSettle > 0)
		{
			m_fSettle -= timeSlice;
			owner.GetWorldTransform(m_vStand);
			return;
		}

		bool turning = GetRotorSpeed() > STILL_ROTOR_RPM;
		if (turning)
			m_bSpoolingUp = false;

		if (!turning && !m_bSpoolingUp && !m_Controller.IsEngineOn())
		{
			Release();
			return;
		}

		vector current[4];
		owner.GetWorldTransform(current);
		Physics physics = owner.GetPhysics();
		physics.SetVelocity((m_vStand[3] - current[3]) * POSITION_GAIN);
		physics.SetAngularVelocity(GetTurn(current, m_vStand) * ROTATION_GAIN);
	}

	//------------------------------------------------------------------------------------------------
	//! A full platoon boards around four turning helicopters. Without this, one step into the tail rotor kills
	//! the soldier and breaks the rotor, and the whole flight with it.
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
	//! The engines run for the whole mission, much longer than one filling lasts.
	protected void FillTanks()
	{
		FuelManagerComponent fuel = FuelManagerComponent.Cast(GetOwner().FindComponent(FuelManagerComponent));
		if (!fuel)
			return;

		array<BaseFuelNode> tanks = {};
		fuel.GetFuelNodesList(tanks);
		foreach (BaseFuelNode tank : tanks)
		{
			tank.SetFuel(tank.GetMaxFuel());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The aircraft with everything attached to it: rotors, doors and weapons have damage managers of their own.
	protected void MakeInvincible(IEntity part)
	{
		// Passengers are the business of WADE_HC_AirliftComponent.
		if (ChimeraCharacter.Cast(part))
			return;

		DamageManagerComponent damage = DamageManagerComponent.Cast(part.FindComponent(DamageManagerComponent));
		if (damage)
			damage.EnableDamageHandling(false);

		IEntity child = part.GetChildren();
		while (child)
		{
			MakeInvincible(child);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Heading, nose-up angle and right bank of a transform, in degrees.
	static vector GetAttitude(vector transform[4])
	{
		float heading = Math.Atan2(transform[2][0], transform[2][2]) * Math.RAD2DEG;
		float nose = Math.Asin(Math.Clamp(transform[2][1], -1, 1)) * Math.RAD2DEG;
		float bank = Math.Atan2(-transform[0][1], transform[1][1]) * Math.RAD2DEG;
		return Vector(heading, nose, bank);
	}

	//------------------------------------------------------------------------------------------------
	static void BuildTransform(vector position, vector attitude, out vector transform[4])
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
	//! Track pose at a time, with the parked pose eased out over the first seconds.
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
	protected void Steer(IEntity owner)
	{
		vector now[4];
		vector next[4];
		vector current[4];
		GetTargetTransform(m_fClock, now);
		GetTargetTransform(m_fClock + LOOK_AHEAD, next);
		owner.GetWorldTransform(current);
		Physics physics = owner.GetPhysics();
		vector center = physics.GetCenterOfMass();
		vector goal = center.Multiply4(now);
		vector error = goal - center.Multiply4(current);
		m_fDeviation = error.Length();
		vector correction = error * POSITION_GAIN;
		if (correction.Length() > MAX_CORRECTION)
			correction = correction.Normalized() * MAX_CORRECTION;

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

		// One rifle bullet through the open cockpit would strand a whole squad.
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Pilot);
		if (damage)
			damage.EnableDamageHandling(false);

		CompartmentAccessComponent access = m_Pilot.GetCompartmentAccessComponent();
		return access && access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, false);
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_HC_FlightRoute FindRoute(string landingZone)
	{
		if (!m_aRoutes)
			return null;

		foreach (WADE_HC_FlightRoute route : m_aRoutes)
		{
			if (route.m_sLandingZone == landingZone)
				return route;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Prepares the flights to a landing zone and back, starting with this leg. Everything after
	//! the first two legs repeats.
	//! False when a flight is missing.
	bool SetLandingZone(string landingZone, int leg)
	{
		WADE_HC_FlightRoute route = FindRoute(landingZone);
		if (!route || leg > m_aFlights.Count())
		{
			PrintFormat("WADE_HC | %1: no route to %2", GetOwner().GetName(), landingZone, level: LogLevel.ERROR);
			return false;
		}

		WADE_HC_FlightTrack flightIn = WADE_HC_FlightTrack.Load(route.m_sIn);
		WADE_HC_FlightTrack flightOut = WADE_HC_FlightTrack.Load(route.m_sOut);
		if (!flightIn || !flightOut)
		{
			PrintFormat("WADE_HC | %1: flights to %2 cannot be used", GetOwner().GetName(), landingZone, level: LogLevel.ERROR);
			return false;
		}

		m_aFlights.Resize(leg);
		m_aFlights.Insert(flightIn);
		m_aFlights.Insert(flightOut);
		m_iRepeatFrom = 2;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void LoadFlights()
	{
		if (!m_aTracks)
			return;

		foreach (ResourceName name : m_aTracks)
		{
			WADE_HC_FlightTrack flight = WADE_HC_FlightTrack.Load(name);
			if (flight)
			{
				m_aFlights.Insert(flight);
				continue;
			}

			// Without this flight the ones behind it would start in the wrong place.
			PrintFormat("WADE_HC | %1: flight %2 cannot be used", GetOwner().GetName(), name, level: LogLevel.ERROR);
			return;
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
			PrintFormat("WADE_HC | %1: no helicopter controller", owner.GetName(), level: LogLevel.ERROR);
			return;
		}

		LoadFlights();
		m_Controller.SetEngineStartupChance(100);
		m_Controller.SetPersistentWheelBrake(true);
		MakeRotorsHarmless();
		MakeInvincible(owner);
		if (!SeatPilot())
			PrintFormat("WADE_HC | %1: the pilot could not be seated", owner.GetName(), level: LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnSimulate(IEntity owner, float timeSlice)
	{
		if (timeSlice <= 0 || (!m_Track && !m_bStanding))
			return;

		if (!CanFly())
		{
			Release();
			return;
		}

		if (!m_Track)
		{
			HoldStill(owner, timeSlice);
			return;
		}

		m_fClock += timeSlice;
		if (m_fClock >= m_Track.GetDuration())
		{
			m_bAtLandingZone = vector.DistanceXZ(m_Track.GetEnd(), GetHome()) > AWAY_DISTANCE;
			Stand();
			return;
		}

		Steer(owner);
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
