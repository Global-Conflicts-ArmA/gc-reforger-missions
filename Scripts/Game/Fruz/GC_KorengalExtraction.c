//! Hold the Korengal: sends in helicopters. Each one starts at the approach point, flies to its own landing
//! point and stays on the ground with the engine running. The flag is called when the last one is down.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Korengal Extraction")]
class GC_KorengalExtraction : GC_MissionScript
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Helicopter.", "et")]
	ResourceName m_sPrefab;

	[Attribute("", UIWidgets.EditBox, "Name of the entity where the helicopters appear, in the air.")]
	string m_sApproach;

	[Attribute("", UIWidgets.Auto, "Names of the landing points, one helicopter each. Their direction is the landing heading.")]
	ref array<string> m_aLandingPoints;

	[Attribute("", UIWidgets.EditBox, "Mission Flag to call when all helicopters have landed.")]
	string m_sLandedFlag;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sPrefab.IsEmpty() && !m_sApproach.IsEmpty() && m_aLandingPoints && !m_aLandingPoints.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		GC_KorengalFlight flight = new GC_KorengalFlight();
		return flight.Start(m_sPrefab, m_sApproach, m_aLandingPoints, m_sLandedFlag);
	}
}

//! One helicopter on its way in.
class GC_KorengalHelicopter
{
	IEntity m_Entity;
	vector m_vTarget;
	float m_fHeading;
	float m_fDescentTime;
	float m_fFlightTime;
	bool m_bLanded;
}

//! Flies the helicopters on the server. The engine has no AI pilots for helicopters, so their speed and attitude are set
//! every frame. Clients see the normal vehicle replication.
class GC_KorengalFlight
{
	protected static const float CRUISE_SPEED = 45;
	protected static const float HOVER_HEIGHT = 14;
	protected static const float CRUISE_HEIGHT = 60;
	protected static const float DESCENT_SPEED = 2.5;
	protected static const float SPACING = 45;
	protected static const float DESCENT_TIME_LIMIT = 25;
	protected static const float FLIGHT_TIME_LIMIT = 180;

	//! Keeps the running flight alive. A new world starts with none.
	protected static ref GC_KorengalFlight s_Active;

	protected BaseWorld m_World;
	protected string m_sLandedFlag;
	protected ref array<ref GC_KorengalHelicopter> m_aHelicopters = {};

	//------------------------------------------------------------------------------------------------
	bool Start(ResourceName prefab, string approach, array<string> landingPoints, string landedFlag)
	{
		m_World = GetGame().GetWorld();
		m_sLandedFlag = landedFlag;

		IEntity start = m_World.FindEntityByName(approach);
		Resource resource = Resource.Load(prefab);
		if (!start || !resource || !resource.IsValid())
			return false;

		foreach (int index, string name : landingPoints)
		{
			IEntity landing = m_World.FindEntityByName(name);
			if (!landing)
				continue;

			EntitySpawnParams parameters = new EntitySpawnParams();
			parameters.TransformMode = ETransformMode.WORLD;
			start.GetWorldTransform(parameters.Transform);
			parameters.Transform[3] = parameters.Transform[3] + parameters.Transform[0] * (index * SPACING) - parameters.Transform[2] * (index * SPACING);

			IEntity entity = GetGame().SpawnEntityPrefab(resource, m_World, parameters);
			if (!entity || !entity.GetPhysics())
				continue;

			GC_KorengalHelicopter helicopter = new GC_KorengalHelicopter();
			helicopter.m_Entity = entity;
			helicopter.m_vTarget = landing.GetOrigin();
			helicopter.m_fHeading = landing.GetYawPitchRoll()[0];
			Prepare(entity, parameters.Transform[2]);
			m_aHelicopters.Insert(helicopter);
		}

		if (m_aHelicopters.IsEmpty())
			return false;

		s_Active = this;
		GetGame().GetCallqueue().CallLater(Fly, 0, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare(IEntity entity, vector direction)
	{
		VehicleHelicopterSimulation simulation = VehicleHelicopterSimulation.Cast(entity.FindComponent(VehicleHelicopterSimulation));
		if (simulation)
		{
			simulation.EngineStart();
			simulation.SetThrottle(1);
			simulation.RotorSetForceScaleState(0, 1);
			simulation.RotorSetForceScaleState(1, 1);
		}

		// The flight is the way home. It must not be shot down before the players can use it.
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entity);
		if (damage)
			damage.EnableDamageHandling(false);

		Physics physics = entity.GetPhysics();
		physics.SetActive(ActiveState.ALWAYS_ACTIVE);
		physics.SetVelocity(direction * CRUISE_SPEED);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fly()
	{
		if (s_Active != this || GetGame().GetWorld() != m_World)
		{
			GetGame().GetCallqueue().Remove(Fly);
			return;
		}

		float timeSlice = m_World.GetTimeSlice();
		if (timeSlice <= 0)
			return;

		bool allLanded = true;
		foreach (GC_KorengalHelicopter helicopter : m_aHelicopters)
		{
			if (!helicopter.m_Entity || helicopter.m_bLanded)
				continue;

			allLanded = false;
			Steer(helicopter, Math.Min(timeSlice, 0.1));
		}

		if (!allLanded)
			return;

		GetGame().GetCallqueue().Remove(Fly);
		s_Active = null;
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager && !m_sLandedFlag.IsEmpty())
			manager.CallFlag(m_sLandedFlag);
	}

	//------------------------------------------------------------------------------------------------
	protected void Steer(GC_KorengalHelicopter helicopter, float timeSlice)
	{
		Physics physics = helicopter.m_Entity.GetPhysics();
		vector position = helicopter.m_Entity.GetOrigin();
		vector velocity = physics.GetVelocity();
		vector flat = helicopter.m_vTarget - position;
		flat[1] = 0;
		float distance = flat.Length();

		// A helicopter that gets stuck on the way must not keep the mission from ending
		helicopter.m_fFlightTime += timeSlice;
		if (helicopter.m_fFlightTime > FLIGHT_TIME_LIMIT)
		{
			Land(helicopter, physics);
			return;
		}

		vector wanted;
		float heading = helicopter.m_fHeading;
		if (helicopter.m_fDescentTime > 0 || distance < 2.5)
		{
			// Straight down on the landing point
			helicopter.m_fDescentTime += timeSlice;
			wanted = flat * 0.5;
			wanted[1] = -DESCENT_SPEED;
			if (position[1] - helicopter.m_vTarget[1] < 4)
				wanted[1] = -1.2;

			bool touching = helicopter.m_fDescentTime > 3 && velocity[1] > -0.25;
			if (touching || helicopter.m_fDescentTime > DESCENT_TIME_LIMIT)
			{
				Land(helicopter, physics);
				return;
			}
		}
		else
		{
			// Fly in level, then come down to a hover above the landing point
			vector direction = flat.Normalized();
			wanted = direction * Math.Min(CRUISE_SPEED, 1.5 + distance * 0.18);
			float height = Math.Lerp(HOVER_HEIGHT, CRUISE_HEIGHT, Math.Clamp((distance - 40) / 400, 0, 1));
			float ground = Math.Max(helicopter.m_vTarget[1], m_World.GetSurfaceY(position[0], position[2]));
			float ahead = m_World.GetSurfaceY(position[0] + velocity[0] * 3, position[2] + velocity[2] * 3);
			wanted[1] = Math.Clamp((Math.Max(ground, ahead) + height - position[1]) * 0.6, -7, 10);
			if (distance > 60)
				heading = direction.ToYaw();
		}

		vector change = wanted - velocity;
		physics.SetVelocity(velocity + change * Math.Min(1, timeSlice * 1.6));

		// Nose down to speed up, nose up to slow down
		vector angles = Vector(heading, 0, 0);
		vector level[3];
		Math3D.AnglesToMatrix(angles, level);
		vector flatChange = change;
		flatChange[1] = 0;
		angles[1] = Math.Clamp(-vector.Dot(flatChange, level[2]) * 1.5, -10, 10);
		if (distance > 100)
			angles[1] = angles[1] - 4;

		Math3D.AnglesToMatrix(angles, level);
		vector current[4];
		helicopter.m_Entity.GetWorldTransform(current);
		vector turn = current[0] * level[0] + current[1] * level[1] + current[2] * level[2];
		float turnSpeed = turn.Length() * 1.2;
		if (turnSpeed > 0.7)
			turn = turn * (0.7 / turnSpeed);

		physics.SetAngularVelocity(turn * 1.2);
	}

	//------------------------------------------------------------------------------------------------
	protected void Land(GC_KorengalHelicopter helicopter, Physics physics)
	{
		helicopter.m_bLanded = true;
		physics.SetVelocity(vector.Zero);
		physics.SetAngularVelocity(vector.Zero);

		VehicleHelicopterSimulation simulation = VehicleHelicopterSimulation.Cast(helicopter.m_Entity.FindComponent(VehicleHelicopterSimulation));
		if (!simulation)
			return;

		// Rotors keep turning but no longer lift
		simulation.RotorSetForceScaleState(0, 0);
		simulation.RotorSetForceScaleState(1, 0);
	}
}
