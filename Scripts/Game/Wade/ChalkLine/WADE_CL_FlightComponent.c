[ComponentEditorProps(category: "GameScripted/Wade", description: "Chalk Line: an AI crew flies this helicopter along prepared flight tracks.")]
class WADE_CL_FlightComponentClass : ScriptComponentClass
{
}

//! The flights to one landing zone and back.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sKey")]
class WADE_CL_FlightZone
{
	[Attribute("", UIWidgets.EditBox, "Key of the landing zone, the same as its option in the mission parameter.")]
	string m_sKey;

	[Attribute("", UIWidgets.ResourceNamePicker, "Flights from the airfield to the landing zone. The same place in the list on both helicopters is one formation flight.", "conf")]
	ref array<ResourceName> m_aInboundTracks;

	[Attribute("", UIWidgets.ResourceNamePicker, "Flights from the landing zone back to the airfield.", "conf")]
	ref array<ResourceName> m_aOutboundTracks;
}

//! Seats an AI crew and flies the helicopter along a flight track, on the server only.
//! The aircraft stays a normal physics object with its engine and rotor running, so passengers, sound and
//! network movement work as in any other helicopter. If the crew is lost, the track lets go and the
//! aircraft falls like any other.
class WADE_CL_FlightComponent : ScriptComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Character that flies the helicopter and the one next to him.", "et")]
	protected ResourceName m_sPilotPrefab;

	[Attribute("", UIWidgets.ResourceNamePicker, "Character at the door guns. Empty leaves the guns to the passengers.", "et")]
	protected ResourceName m_sGunnerPrefab;

	[Attribute("{000CD338713F2B5A}Prefabs/AI/Groups/Group_Base.et", UIWidgets.ResourceNamePicker, "Empty AI group for the door gunners.", "et")]
	protected ResourceName m_sGunnerGroup;

	[Attribute("", UIWidgets.Object, "Landing zones this helicopter can fly to.")]
	protected ref array<ref WADE_CL_FlightZone> m_aZones;

	[Attribute("2 3", UIWidgets.EditBox, "Numbers of the cargo doors, which stay open.")]
	protected string m_sCargoDoors;

	//! The landing zone whose flights are loaded.
	protected WADE_CL_FlightZone m_Zone;
	protected ref array<ref WADE_CL_FlightTrack> m_aInbound = {};
	protected ref array<ref WADE_CL_FlightTrack> m_aOutbound = {};
	protected ref WADE_CL_FlightTrack m_Track;
	protected ref array<IEntity> m_aCrew = {};
	protected ChimeraCharacter m_Pilot;
	protected HelicopterControllerComponent m_Controller;
	protected bool m_bCrewed;
	protected bool m_bDisguised;
	protected float m_fClock;
	protected float m_fDeviation;
	protected vector m_vStartShift;
	protected vector m_vStartLean;
	protected bool m_bAtLandingZone;
	protected bool m_bStanding;
	protected bool m_bSpoolingUp;
	protected float m_fSettle;
	protected vector m_vStand[4];

	//! How fast position and rotation errors are taken out, per second.
	protected static const float POSITION_GAIN = 5;
	protected static const float ROTATION_GAIN = 7;
	//! Fastest correction on top of the track's own speed, in meters per second.
	protected static const float MAX_CORRECTION = 12;
	//! Seconds over which the parked pose is blended into the track.
	protected static const float EASE_SECONDS = 3;
	//! Look-ahead used to read speed from the track, in seconds.
	protected static const float LOOK_AHEAD = 0.02;
	//! Seconds the wheels get to settle before the aircraft is held where it stands.
	protected static const float SETTLE_SECONDS = 1.5;
	//! Main rotor speed below which the aircraft no longer needs holding.
	protected static const float STILL_ROTOR_RPM = 20;
	protected static const ref array<string> ROTOR_SLOTS = {"RotorMain", "RotorTail"};

	//------------------------------------------------------------------------------------------------
	//! True once the crew is aboard and the landing zone is known.
	bool IsReady()
	{
		return m_bCrewed && !m_aInbound.IsEmpty() && !m_aOutbound.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! Loads the flights to a landing zone. An unknown key takes the first one. False when there are no flights.
	bool SelectZone(string key)
	{
		if (m_Track || !m_aZones || m_aZones.IsEmpty())
			return false;

		WADE_CL_FlightZone chosen = m_aZones[0];
		foreach (WADE_CL_FlightZone zone : m_aZones)
		{
			if (zone.m_sKey == key)
				chosen = zone;
		}

		if (chosen != m_Zone)
		{
			m_Zone = chosen;
			m_aInbound.Clear();
			m_aOutbound.Clear();
			LoadFlights(chosen.m_aInboundTracks, m_aInbound);
			LoadFlights(chosen.m_aOutboundTracks, m_aOutbound);
		}

		return !m_aInbound.IsEmpty() && !m_aOutbound.IsEmpty();
	}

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
	//! Where the helicopter will be this many seconds from now, if it stays on its flight.
	vector GetPlaceIn(float seconds)
	{
		if (!m_Track)
			return GetOwner().GetOrigin();

		return m_Track.GetPlace(m_fClock + seconds);
	}

	//------------------------------------------------------------------------------------------------
	int CountFlights(bool outbound)
	{
		if (outbound)
			return m_aOutbound.Count();

		return m_aInbound.Count();
	}

	//------------------------------------------------------------------------------------------------
	WADE_CL_FlightTrack GetFlight(bool outbound, int index)
	{
		if (outbound)
			return m_aOutbound[index];

		return m_aInbound[index];
	}

	//------------------------------------------------------------------------------------------------
	bool IsCrew(IEntity person)
	{
		return m_aCrew.Contains(person);
	}

	//------------------------------------------------------------------------------------------------
	void DeleteCrew()
	{
		foreach (IEntity member : m_aCrew)
		{
			if (member)
				SCR_EntityHelper.DeleteEntityAndChildren(member);
		}

		m_aCrew.Clear();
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
		if (!m_Controller || m_Controller.IsEngineOn())
			return;

		m_Controller.StartEngine();
		if (m_Track)
			return;

		Stand();
		m_bSpoolingUp = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Fills the tanks, so the shuttle can run all day.
	void Refuel()
	{
		FuelManagerComponent fuel = FuelManagerComponent.Cast(GetOwner().FindComponent(FuelManagerComponent));
		if (!fuel)
			return;

		array<BaseFuelNode> nodes = {};
		fuel.GetFuelNodesList(nodes);
		foreach (BaseFuelNode node : nodes)
		{
			node.SetFuel(node.GetMaxFuel());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Makes AI soldiers take the aircraft and its crew for another faction, so nobody shoots. Empty shows them again.
	void Disguise(Faction faction)
	{
		m_bDisguised = faction != null;
		SetSeenAs(GetOwner(), faction);
		foreach (IEntity member : m_aCrew)
		{
			SetSeenAs(member, faction);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsDisguised()
	{
		return m_bDisguised;
	}

	//------------------------------------------------------------------------------------------------
	static void SetSeenAs(IEntity entity, Faction faction)
	{
		if (!entity)
			return;

		PerceivableComponent perceivable = PerceivableComponent.Cast(entity.FindComponent(PerceivableComponent));
		if (perceivable && perceivable.GetPerceivedFactionOverride() != faction)
			perceivable.SetPerceivedFactionOverride(faction);
	}

	//------------------------------------------------------------------------------------------------
	bool Fly(bool outbound, int index)
	{
		WADE_CL_FlightTrack track = GetFlight(outbound, index);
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
		m_bAtLandingZone = !outbound;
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
	//! Puts the aircraft on its wheels and keeps it there: a turning rotor slowly pushes it across the ground.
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
	//! A platoon boards around turning helicopters. Without this, one step into the tail rotor kills the
	//! soldier and breaks the rotor, and the shuttle with it.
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
			if (!damage)
				continue;

			damage.ClearEventMask(rotor, EntityEvent.CONTACT);
			damage.EnableDamageHandling(false);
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
	//! Every seat of a vehicle, including the ones in its turrets.
	static void CollectSeats(IEntity entity, notnull array<BaseCompartmentSlot> seats)
	{
		if (!entity)
			return;

		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(entity.FindComponent(BaseCompartmentManagerComponent));
		if (manager)
		{
			array<BaseCompartmentSlot> own = {};
			manager.GetCompartments(own);
			foreach (BaseCompartmentSlot seat : own)
			{
				if (seat && !seats.Contains(seat))
					seats.Insert(seat);
			}
		}

		IEntity child = entity.GetChildren();
		while (child)
		{
			CollectSeats(child, seats);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Puts someone at the controls. He gets no AI group, so he never decides to leave the seat.
	protected ChimeraCharacter SeatPilot(BaseCompartmentSlot seat)
	{
		Resource resource = Resource.Load(m_sPilotPrefab);
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		seat.GetPassengerPointInfo().GetWorldTransform(params.Transform);
		// The character appears standing before it takes its seated pose, so start it lower.
		params.Transform[3] = params.Transform[3] - params.Transform[1] * 1.1;
		ChimeraCharacter pilot = ChimeraCharacter.Cast(GetGame().SpawnEntityPrefab(resource, null, params));
		if (!pilot)
			return null;

		CompartmentAccessComponent access = pilot.GetCompartmentAccessComponent();
		if (access && access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, false))
			return pilot;

		SCR_EntityHelper.DeleteEntityAndChildren(pilot);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Door gunners only shoot back.
	protected IEntity SeatGunner(BaseCompartmentSlot seat)
	{
		AIGroup group;
		IEntity gunner = seat.SpawnCharacterInCompartment(m_sGunnerPrefab, group, m_sGunnerGroup);
		if (!gunner)
			return null;

		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(gunner.FindComponent(SCR_AICombatComponent));
		if (combat)
			combat.GC_KeepSpawnedGunnerSeated();

		SCR_AIGroup crew = SCR_AIGroup.Cast(group);
		if (crew && crew.GetGroupUtilityComponent())
			crew.GetGroupUtilityComponent().SetCombatMode(EAIGroupCombatMode.RETURN_FIRE);

		return gunner;
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatCrew()
	{
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(GetOwner(), seats);
		BaseCompartmentSlot controls = m_Controller.GetPilotCompartmentSlot();
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.IsOccupied())
				continue;

			IEntity member;
			ECompartmentType type = seat.GetType();
			if (type == ECompartmentType.PILOT)
				member = SeatPilot(seat);
			else if (type == ECompartmentType.TURRET && !m_sGunnerPrefab.IsEmpty())
				member = SeatGunner(seat);

			if (!member)
				continue;

			if (seat == controls)
				m_Pilot = ChimeraCharacter.Cast(member);

			m_aCrew.Insert(member);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Slides the cargo doors open for the whole mission.
	protected void OpenCargoDoors()
	{
		if (!m_Pilot)
			return;

		CompartmentAccessComponent access = m_Pilot.GetCompartmentAccessComponent();
		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(GetOwner().FindComponent(BaseCompartmentManagerComponent));
		array<string> doors = {};
		m_sCargoDoors.Split(" ", doors, true);
		foreach (string door : doors)
		{
			int index = door.ToInt();
			if (access && manager && !manager.IsDoorOpen(index))
				access.OpenDoor(GetOwner(), ECharacterDoorAnimType.NO_CHARACTER_ANIM, index);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void LoadFlights(array<ResourceName> names, notnull array<ref WADE_CL_FlightTrack> flights)
	{
		if (!names)
			return;

		foreach (ResourceName name : names)
		{
			WADE_CL_FlightTrack track = WADE_CL_FlightTrack.Load(name);
			if (track)
				flights.Insert(track);
			else
				PrintFormat("WADE_CL | %1: flight %2 cannot be used", GetOwner().GetName(), name, level: LogLevel.ERROR);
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
			PrintFormat("WADE_CL | %1: no helicopter controller", owner.GetName(), level: LogLevel.ERROR);
			return;
		}

		m_Controller.SetEngineStartupChance(100);
		m_Controller.SetPersistentWheelBrake(true);
		MakeRotorsHarmless();
		SeatCrew();
		if (!m_Pilot)
		{
			PrintFormat("WADE_CL | %1: the pilot could not be seated", owner.GetName(), level: LogLevel.ERROR);
			return;
		}

		m_bCrewed = true;
		GetGame().GetCallqueue().CallLater(OpenCargoDoors, 2000);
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
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Setup);
		GetGame().GetCallqueue().Remove(OpenCargoDoors);
		super.OnDelete(owner);
	}
}
