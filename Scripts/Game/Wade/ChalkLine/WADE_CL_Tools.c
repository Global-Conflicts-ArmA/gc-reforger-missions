//! A crewed vehicle. Driver, gunner and passengers are separate groups, so each can get its own orders.
class WADE_CL_CrewedVehicle
{
	string m_sLabel;
	IEntity m_Vehicle;
	SCR_AIGroup m_Driver;
	SCR_AIGroup m_Gunner;
	SCR_AIGroup m_Squad;
	int m_iSoldiers;
	vector m_vLastPlace;
	float m_fLastMoved;
	int m_iStuck;
	bool m_bUnderway;

	//------------------------------------------------------------------------------------------------
	int CountLiving()
	{
		return WADE_CL_Tools.CountLiving(m_Driver) + WADE_CL_Tools.CountLiving(m_Gunner) + WADE_CL_Tools.CountLiving(m_Squad);
	}

	//------------------------------------------------------------------------------------------------
	bool CanDrive()
	{
		return WADE_CL_Tools.IsAlive(m_Vehicle) && WADE_CL_Tools.CountLiving(m_Driver) > 0;
	}

	//------------------------------------------------------------------------------------------------
	bool CanShoot()
	{
		return WADE_CL_Tools.IsAlive(m_Vehicle) && WADE_CL_Tools.CountLiving(m_Gunner) > 0;
	}
}

//! Chalk Line: small helpers shared by the mission's enemy scripts.
class WADE_CL_Tools
{
	static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	//! The same, but nothing that happens on the way makes them stop.
	static const ResourceName MOVE_ANYWAY = "{06E1B6EBD480C6E0}Prefabs/AI/Waypoints/AIWaypoint_ForcedMove.et";
	static const ResourceName PATROL = "{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et";
	static const ResourceName SEARCH = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";

	//! How close to the aim soldiers are left to themselves, in meters.
	protected static const float PRESS_NEAR = 40;
	//! Chance per update that a soldier who lays down fire moves up.
	protected static const float PRESS_CHANCE = 0.15;

	//------------------------------------------------------------------------------------------------
	//! Mission clock in seconds.
	static float Now()
	{
		return GetGame().GetWorld().GetWorldTime() / 1000;
	}

	//------------------------------------------------------------------------------------------------
	//! What a faction chose in a mission parameter, as the key of the option. Empty when there is no such parameter.
	static string ReadChoice(GC_LobbyManager manager, FactionKey faction, string parameter)
	{
		if (!manager)
			return string.Empty;

		GC_LobbyParameterValue choice = manager.GC_ReadParameter(faction, parameter);
		if (!choice || choice.GetType() != GC_ELobbyParameterType.SELECTION)
			return string.Empty;

		return choice.GetSelectionKey();
	}

	//------------------------------------------------------------------------------------------------
	// Places
	//------------------------------------------------------------------------------------------------
	static vector Ground(vector place)
	{
		place[1] = GetGame().GetWorld().GetSurfaceY(place[0], place[2]);
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! Highest thing to stand on within a step above or below a place: a trench floor, a bunker floor or the ground.
	static vector Floor(vector place)
	{
		TraceParam trace = new TraceParam();
		trace.Start = place + "0 1.2 0";
		trace.End = place - "0 2 0";
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		float part = GetGame().GetWorld().TraceMove(trace, null);
		if (part >= 1)
			return Ground(place);

		return vector.Lerp(trace.Start, trace.End, part);
	}

	//------------------------------------------------------------------------------------------------
	static vector Scatter(vector place, float radius)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = radius * Math.Sqrt(Math.RandomFloat(0, 1));
		return Ground(place + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance));
	}

	//------------------------------------------------------------------------------------------------
	//! Reads "x z; x z; ..." as places on the ground.
	static array<vector> ReadPlaces(string text)
	{
		array<vector> places = {};
		array<string> pairs = {};
		text.Split(";", pairs, true);
		foreach (string pair : pairs)
		{
			array<string> parts = {};
			pair.Split(" ", parts, true);
			if (parts.Count() == 2)
				places.Insert(Ground(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat())));
		}

		return places;
	}

	//------------------------------------------------------------------------------------------------
	static float HeadingOf(vector direction)
	{
		return Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	// People
	//------------------------------------------------------------------------------------------------
	static bool IsAlive(IEntity entity)
	{
		if (!entity)
			return false;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entity);
		return !damage || damage.GetState() != EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	static int CountLiving(AIGroup group)
	{
		if (!group)
			return 0;

		int living;
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (agent && IsAlive(agent.GetControlledEntity()))
				living++;
		}

		return living;
	}

	//------------------------------------------------------------------------------------------------
	//! Living soldiers of one faction with a player behind them.
	static void CollectPlayers(FactionKey faction, notnull array<IEntity> soldiers)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (character && character.GetFactionKey() == faction && IsAlive(character))
				soldiers.Insert(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Nearest of these within reach, or nothing.
	static IEntity FindNearest(notnull array<IEntity> entities, vector place, float reach)
	{
		IEntity nearest;
		foreach (IEntity entity : entities)
		{
			if (!entity)
				continue;

			float distance = vector.DistanceXZ(entity.GetOrigin(), place);
			if (distance > reach)
				continue;

			reach = distance;
			nearest = entity;
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	static int CountNear(notnull array<IEntity> entities, vector place, float reach)
	{
		int near;
		foreach (IEntity entity : entities)
		{
			if (entity && vector.DistanceXZ(entity.GetOrigin(), place) < reach)
				near++;
		}

		return near;
	}

	//------------------------------------------------------------------------------------------------
	static vector GetPlaceOf(SCR_AIGroup group)
	{
		IEntity leader = group.GetLeaderEntity();
		if (leader)
			return leader.GetOrigin();

		return group.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsInCombat(AIGroup group)
	{
		if (!group)
			return false;

		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
		return info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS;
	}

	//------------------------------------------------------------------------------------------------
	// Spawning
	//------------------------------------------------------------------------------------------------
	static IEntity Spawn(ResourceName prefab, vector transform[4])
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("WADE_CL | Prefab missing: %1", prefab, level: LogLevel.ERROR);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform = transform;
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	static IEntity SpawnAt(ResourceName prefab, vector place, float heading)
	{
		vector transform[4];
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), transform);
		transform[3] = place;
		return Spawn(prefab, transform);
	}

	//------------------------------------------------------------------------------------------------
	static SCR_AIGroup SpawnGroup(ResourceName prefab, vector place)
	{
		return SCR_AIGroup.Cast(SpawnAt(prefab, place, 0));
	}

	//------------------------------------------------------------------------------------------------
	static IEntity SpawnSoldier(ResourceName prefab, notnull SCR_AIGroup group, vector place, float heading)
	{
		IEntity soldier = SpawnAt(prefab, place, heading);
		if (!soldier)
			return null;

		if (group.AddAIEntityToGroup(soldier))
			return soldier;

		SCR_EntityHelper.DeleteEntityAndChildren(soldier);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes a group out of the world with everybody in it.
	static void DeleteGroup(AIGroup group)
	{
		if (!group)
			return;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (agent && agent.GetControlledEntity())
				SCR_EntityHelper.DeleteEntityAndChildren(agent.GetControlledEntity());
		}

		if (group)
			SCR_EntityHelper.DeleteEntityAndChildren(group);
	}

	//------------------------------------------------------------------------------------------------
	//! How far away a group may go on its own to look into something or to attack it, in meters.
	static void LimitReach(notnull SCR_AIGroup group, float reach)
	{
		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility)
			utility.SetMaxAutonomousDistance(reach);
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a soldier straight into a seat. A gunner stays on his gun.
	static IEntity SpawnInSeat(ResourceName prefab, notnull SCR_AIGroup group, notnull BaseCompartmentSlot seat)
	{
		AIGroup target = group;
		IEntity soldier = seat.SpawnCharacterInCompartment(prefab, target);
		if (!soldier || seat.GetType() != ECompartmentType.TURRET)
			return soldier;

		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
		if (combat)
			combat.GC_KeepSpawnedGunnerSeated();

		return soldier;
	}

	//------------------------------------------------------------------------------------------------
	//! Free seats of a kind, also in the turrets that sit on a vehicle. Seats that a soldier spawned in this frame
	//! is about to take still count as free, so take a list once and go through it.
	static void CollectFreeSeats(IEntity vehicle, ECompartmentType type, notnull array<BaseCompartmentSlot> found)
	{
		array<BaseCompartmentSlot> seats = {};
		WADE_CL_FlightComponent.CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() == type && !seat.IsOccupied() && seat.IsCompartmentAccessible())
				found.Insert(seat);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! First free seat of a kind. For a gunner that is the one with the most rounds in its guns: the commander of a
	//! BTR sits in a turret as well, but all it has is a periscope.
	static BaseCompartmentSlot FindSeat(IEntity vehicle, ECompartmentType type)
	{
		array<BaseCompartmentSlot> seats = {};
		CollectFreeSeats(vehicle, type, seats);
		BaseCompartmentSlot best;
		int most = -1;
		foreach (BaseCompartmentSlot seat : seats)
		{
			int rounds = CountRounds(seat);
			if (rounds <= most)
				continue;

			most = rounds;
			best = seat;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Rounds in the guns of a seat.
	static int CountRounds(notnull BaseCompartmentSlot seat)
	{
		TurretControllerComponent controller = TurretControllerComponent.Cast(seat.GetController());
		if (!controller || !controller.GetWeaponManager())
			return 0;

		array<BaseWeaponComponent> guns = {};
		controller.GetWeaponManager().GetWeapons(guns);
		int rounds;
		foreach (BaseWeaponComponent gun : guns)
		{
			if (gun.GetCurrentMagazine())
				rounds += gun.GetCurrentMagazine().GetAmmoCount();
		}

		return rounds;
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a vehicle on the ground with its crew. No gunner prefab leaves the gun empty.
	static WADE_CL_CrewedVehicle SpawnVehicle(string label, ResourceName vehicle, ResourceName group, ResourceName driver, ResourceName gunner, notnull array<ResourceName> passengers, vector place, float heading)
	{
		vector transform[4];
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), transform);
		transform[3] = Ground(place) + "0 0.4 0";
		IEntity body = Spawn(vehicle, transform);
		if (!body)
			return null;

		WADE_CL_CrewedVehicle unit = new WADE_CL_CrewedVehicle();
		unit.m_sLabel = label;
		unit.m_Vehicle = body;
		unit.m_vLastPlace = transform[3];
		unit.m_fLastMoved = Now();

		BaseCompartmentSlot seat = FindSeat(body, ECompartmentType.PILOT);
		if (seat && !driver.IsEmpty())
		{
			unit.m_Driver = SpawnGroup(group, place);
			if (unit.m_Driver)
				SpawnInSeat(driver, unit.m_Driver, seat);
		}

		seat = FindSeat(body, ECompartmentType.TURRET);
		if (seat && !gunner.IsEmpty())
		{
			unit.m_Gunner = SpawnGroup(group, place);
			if (unit.m_Gunner)
				SpawnInSeat(gunner, unit.m_Gunner, seat);
		}

		array<BaseCompartmentSlot> seats = {};
		CollectFreeSeats(body, ECompartmentType.CARGO, seats);
		foreach (int i, ResourceName passenger : passengers)
		{
			if (i >= seats.Count())
				break;

			if (!unit.m_Squad)
				unit.m_Squad = SpawnGroup(group, place);

			if (unit.m_Squad)
				SpawnInSeat(passenger, unit.m_Squad, seats[i]);
		}

		unit.m_iSoldiers = unit.CountLiving();
		return unit;
	}

	//------------------------------------------------------------------------------------------------
	//! What decides on a soldier's behavior. Nothing for a soldier without AI.
	static SCR_AIUtilityComponent GetUtility(IEntity soldier)
	{
		if (!soldier)
			return null;

		AIControlComponent control = AIControlComponent.Cast(soldier.FindComponent(AIControlComponent));
		if (!control || !control.GetAIAgent())
			return null;

		return SCR_AIUtilityComponent.Cast(control.GetAIAgent().FindComponent(SCR_AIUtilityComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! A comrade who runs out of ammunition or is hurt gets help from any member of his group, also from one who sits
	//! at a gun or holds a post. He cannot walk over, so he would wait and stop shooting. This takes such errands away.
	static void DropErrands(notnull SCR_AIUtilityComponent utility)
	{
		utility.SetStateAllActionsOfType(SCR_AIProvideAmmoBehavior, EAIActionState.FAILED);
		utility.SetStateAllActionsOfType(SCR_AIMedicHealBehavior, EAIActionState.FAILED);
		utility.SetStateAllActionsOfType(SCR_AIPickupInventoryItemsBehavior, EAIActionState.FAILED);
		utility.SetStateAllActionsOfType(SCR_AIMoveIndividuallyBehavior, EAIActionState.FAILED);
	}

	//------------------------------------------------------------------------------------------------
	// Orders
	//------------------------------------------------------------------------------------------------
	//! Removes a group's orders. The waypoints belong to this mission's scripts, so they go too.
	static void ClearOrders(notnull AIGroup group)
	{
		array<AIWaypoint> orders = {};
		group.GetWaypoints(orders);
		foreach (AIWaypoint order : orders)
		{
			group.RemoveWaypoint(order);
			if (order)
				SCR_EntityHelper.DeleteEntityAndChildren(order);
		}
	}

	//------------------------------------------------------------------------------------------------
	static AIWaypoint AddOrder(notnull AIGroup group, ResourceName prefab, vector place, float radius)
	{
		AIWaypoint order = AIWaypoint.Cast(SpawnAt(prefab, place, 0));
		if (!order)
			return null;

		order.SetCompletionRadius(radius);
		group.AddWaypoint(order);
		return order;
	}

	//------------------------------------------------------------------------------------------------
	static AIWaypoint Order(notnull AIGroup group, ResourceName prefab, vector place, float radius)
	{
		ClearOrders(group);
		return AddOrder(group, prefab, place, radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends a group after the nearest player within reach, or to search the goal when there is none. Running
	//! orders are left alone until the aim has moved.
	static void Hunt(notnull SCR_AIGroup group, notnull array<IEntity> players, vector goal, float reach)
	{
		vector aim = goal;
		float scatter = 60;
		IEntity prey = FindNearest(players, GetPlaceOf(group), reach);
		if (prey)
		{
			aim = prey.GetOrigin();
			scatter = 25;
		}

		AIWaypoint order = group.GetCurrentWaypoint();
		if (!order || vector.DistanceXZ(order.GetOrigin(), aim) > scatter + 40)
			order = Order(group, SEARCH, Scatter(aim, scatter), 25);

		if (order)
			Press(group, order.GetOrigin());
	}

	//------------------------------------------------------------------------------------------------
	//! A squad that hears shooting sends a few men ahead while the others cover them from where they stand, even out of
	//! sight of the enemy. This sends whoever stands around toward the aim on his own. Those who can see somebody
	//! fight him first, and those who lay down fire keep it up for a while before they move up.
	static void Press(notnull SCR_AIGroup group, vector aim)
	{
		// Without a fight the whole squad follows its orders.
		if (!IsInCombat(group))
			return;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character || character.IsInVehicle() || !IsAlive(character) || vector.DistanceXZ(character.GetOrigin(), aim) < PRESS_NEAR)
				continue;

			SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
			if (!utility || utility.HasActionOfType(SCR_AIMoveAndInvestigateBehavior))
				continue;

			SCR_AIBehaviorBase behavior = utility.GetCurrentBehavior();
			bool covering = SCR_AISuppressGroupClusterBehavior.Cast(behavior) != null;
			if (covering && Math.RandomFloat01() > PRESS_CHANCE)
				continue;

			if (covering || !behavior || SCR_AIObserveThreatSystemBehavior.Cast(behavior) || SCR_AIIdleBehavior.Cast(behavior))
				utility.AddAction(new SCR_AIMoveAndInvestigateBehavior(utility, null, Scatter(aim, PRESS_NEAR / 2), radius: 15, duration: 10));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Orders the seated members out of their vehicle and stops the group from boarding it again. Soldiers who share a
	//! hatch get in each other's way, so call this again until nobody sits. Quick means without climbing out.
	//! Returns how many still sat.
	static int GetOut(notnull SCR_AIGroup group, bool quick = false)
	{
		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		int count;
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character || !IsAlive(character))
				continue;

			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access || !access.IsInCompartment())
				continue;

			count++;
			IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(character);
			if (vehicle && utility)
			{
				SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(vehicle.FindComponent(SCR_AIVehicleUsageComponent));
				if (usage)
					utility.RemoveUsableVehicle(usage);
			}

			if (quick)
				access.GetOutVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);
			else if (!access.IsGettingOut())
				access.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	static void SetHandBrake(IEntity vehicle, bool on)
	{
		if (!vehicle)
			return;

		CarControllerComponent controller = CarControllerComponent.Cast(vehicle.FindComponent(CarControllerComponent));
		if (controller)
			controller.SetPersistentHandBrake(on);
	}
}
