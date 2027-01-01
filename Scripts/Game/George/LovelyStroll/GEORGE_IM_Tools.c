//! Lovely Stroll: helpers for places, spawning and orders.
class GEORGE_IM_Tools
{
	static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	static const ResourceName SEARCH = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";

	//------------------------------------------------------------------------------------------------
	//! World clock in seconds.
	static float Now()
	{
		return GetGame().GetWorld().GetWorldTime() / 1000;
	}

	//------------------------------------------------------------------------------------------------
	static vector Ground(vector place)
	{
		place[1] = GetGame().GetWorld().GetSurfaceY(place[0], place[2]);
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! A random place on the ground, at least the first and at most the second distance away.
	static vector Around(vector center, float nearest, float farthest)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = Math.RandomFloatInclusive(nearest, farthest);
		return Ground(center + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance));
	}

	//------------------------------------------------------------------------------------------------
	static bool IsWater(vector place)
	{
		vector point, extents;
		vector transform[4];
		EWaterSurfaceType kind;
		ChimeraWorldUtils.TryGetWaterSurface(GetGame().GetWorld(), place, point, kind, transform, extents);
		return kind != EWaterSurfaceType.WST_NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Height difference across a circle divided by its width.
	static float Steepness(vector place, float radius)
	{
		BaseWorld world = GetGame().GetWorld();
		float east = world.GetSurfaceY(place[0] + radius, place[2]);
		float west = world.GetSurfaceY(place[0] - radius, place[2]);
		float north = world.GetSurfaceY(place[0], place[2] + radius);
		float south = world.GetSurfaceY(place[0], place[2] - radius);
		return Math.Max(Math.AbsFloat(east - west), Math.AbsFloat(north - south)) / (2 * radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Looks for open, dry and fairly level ground in a ring. Places already handed out are kept clear.
	static bool FindPlace(vector center, float nearest, float farthest, float clear, notnull array<vector> taken, out vector place, int tries = 40)
	{
		for (int attempt = 0; attempt < tries; attempt++)
		{
			vector candidate = Around(center, nearest, farthest);
			if (IsWater(candidate) || Steepness(candidate, clear) > 0.3)
				continue;

			vector clearing;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(clearing, candidate, clear * 3, clear, 3))
				continue;

			candidate = Ground(clearing);
			bool free = true;
			foreach (vector other : taken)
			{
				if (vector.DistanceXZ(other, candidate) < clear * 2)
				{
					free = false;
					break;
				}
			}

			if (!free || IsWater(candidate))
				continue;

			taken.Insert(candidate);
			place = candidate;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The road point nearest to a place, or the place itself when there is no road within reach.
	static vector NearestRoad(vector place, float reach)
	{
		ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld || !aiWorld.GetRoadNetworkManager())
			return place;

		BaseRoad road;
		float distance;
		aiWorld.GetRoadNetworkManager().GetClosestRoad(place, road, distance);
		if (!road)
			return place;

		array<vector> points = {};
		road.GetPoints(points);
		vector best = place;
		foreach (vector point : points)
		{
			distance = vector.DistanceXZ(point, place);
			if (distance >= reach)
				continue;

			reach = distance;
			best = point;
		}

		return Ground(best);
	}

	//------------------------------------------------------------------------------------------------
	static float Heading(vector from, vector to)
	{
		return vector.Direction(from, to).ToYaw();
	}

	//------------------------------------------------------------------------------------------------
	static IEntity Spawn(ResourceName prefab, vector place, float heading)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("GEORGE_IM | Prefab missing: %1", prefab, level: LogLevel.ERROR);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), params.Transform);
		params.Transform[3] = place;
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsAlive(IEntity entity)
	{
		if (!entity || entity.IsDeleted())
			return false;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entity);
		return !damage || damage.GetState() != EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	static int CountLiving(SCR_AIGroup group)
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
	//! Living characters of a faction that a player controls.
	static void CollectPlayers(FactionKey faction, notnull array<IEntity> found)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (character && character.GetFactionKey() == faction && IsAlive(character))
				found.Insert(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	static IEntity FindNearest(notnull array<IEntity> entities, vector place, float reach)
	{
		IEntity nearest;
		foreach (IEntity entity : entities)
		{
			float distance = vector.DistanceXZ(entity.GetOrigin(), place);
			if (distance > reach)
				continue;

			reach = distance;
			nearest = entity;
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! Distance to the nearest of some places.
	static float FindNearestPlace(notnull array<vector> places, vector place)
	{
		float nearest = float.MAX;
		foreach (vector other : places)
			nearest = Math.Min(nearest, vector.DistanceXZ(other, place));

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	static vector PlaceOf(notnull SCR_AIGroup group)
	{
		IEntity leader = group.GetLeaderEntity();
		if (leader)
			return leader.GetOrigin();

		return group.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsInCombat(SCR_AIGroup group)
	{
		if (!group)
			return false;

		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
		return info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearOrders(notnull SCR_AIGroup group)
	{
		array<AIWaypoint> orders = {};
		group.GetWaypoints(orders);
		foreach (AIWaypoint old : orders)
		{
			group.RemoveWaypoint(old);
			if (old)
				SCR_EntityHelper.DeleteEntityAndChildren(old);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces whatever the group was told before.
	static void Order(notnull SCR_AIGroup group, ResourceName prefab, vector place, float radius)
	{
		ClearOrders(group);
		AIWaypoint order = AIWaypoint.Cast(Spawn(prefab, place, 0));
		if (!order)
			return;

		order.SetCompletionRadius(radius);
		group.AddWaypoint(order);
	}

	//------------------------------------------------------------------------------------------------
	//! All seats of a vehicle, also those in turrets that are attached to it.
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
	//! Rounds in the guns of a seat. The commander of a BTR sits in a turret too, but has nothing to shoot with.
	static int CountRounds(notnull BaseCompartmentSlot seat)
	{
		TurretControllerComponent controller = TurretControllerComponent.Cast(seat.GetController());
		if (!controller || !controller.GetWeaponManager())
			return 0;

		int rounds;
		array<BaseWeaponComponent> guns = {};
		controller.GetWeaponManager().GetWeapons(guns);
		foreach (BaseWeaponComponent gun : guns)
		{
			if (gun.GetCurrentMagazine())
				rounds += gun.GetCurrentMagazine().GetAmmoCount();
		}

		return rounds;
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

	//------------------------------------------------------------------------------------------------
	//! A driver who still has an order drives on against the hand brake.
	static void Halt(IEntity vehicle, SCR_AIGroup driver)
	{
		if (driver)
			ClearOrders(driver);

		SetHandBrake(vehicle, true);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsRolling(notnull IEntity vehicle)
	{
		Physics physics = vehicle.GetPhysics();
		return physics && physics.GetVelocity().Length() > 1.5;
	}

	//------------------------------------------------------------------------------------------------
	//! Tells everyone in the group who still sits to climb out and not to board again. Returns how many still sat.
	static int GetOut(notnull SCR_AIGroup group)
	{
		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		int seated;
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character || !IsAlive(character))
				continue;

			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access || !access.IsInCompartment())
				continue;

			seated++;
			IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(character);
			if (vehicle && utility)
			{
				SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(vehicle.FindComponent(SCR_AIVehicleUsageComponent));
				if (usage)
					utility.RemoveUsableVehicle(usage);
			}

			// Nobody survives a jump from a moving truck.
			if (vehicle && IsRolling(vehicle))
				continue;

			if (!access.IsGettingOut())
				access.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
		}

		return seated;
	}
}
