//! How the soldiers of a squad stand when they appear.
enum WADE_OS_ELayout
{
	LINE,
	RING,
	LOOSE,
	FILE
}

//! On Station: small helpers shared by the mission's scripts.
class WADE_OS_Tools
{
	//------------------------------------------------------------------------------------------------
	//! Mission clock in seconds.
	static float Now()
	{
		return GetGame().GetWorld().GetWorldTime() / 1000;
	}

	//------------------------------------------------------------------------------------------------
	static bool Chance(float share)
	{
		return Math.RandomFloat01() < share;
	}

	//------------------------------------------------------------------------------------------------
	//! One of several ways to say the same thing.
	static string Any(notnull array<string> texts)
	{
		if (texts.IsEmpty())
			return "";

		return texts.GetRandomElement();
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
	//! A place at a distance along a compass heading, on the ground.
	static vector Offset(vector place, float heading, float distance)
	{
		float angle = heading * Math.DEG2RAD;
		return Ground(place + Vector(Math.Sin(angle) * distance, 0, Math.Cos(angle) * distance));
	}

	//------------------------------------------------------------------------------------------------
	//! A place on the line between two others, measured from the first one.
	static vector Toward(vector from, vector to, float distance)
	{
		return Offset(from, HeadingTo(from, to), distance);
	}

	//------------------------------------------------------------------------------------------------
	static vector Scatter(vector place, float radius)
	{
		return Offset(place, Math.RandomFloat(0, 360), radius * Math.Sqrt(Math.RandomFloat01()));
	}

	//------------------------------------------------------------------------------------------------
	static float HeadingOf(vector direction)
	{
		return Math.Atan2(direction[0], direction[2]) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	static float HeadingTo(vector from, vector to)
	{
		return HeadingOf(to - from);
	}

	//------------------------------------------------------------------------------------------------
	//! Difference between two headings, from 0 to 180 degrees.
	static float TurnBetween(float first, float second)
	{
		float turn = Math.Repeat(first - second, 360);
		if (turn > 180)
			turn = 360 - turn;

		return turn;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsWater(vector place)
	{
		BaseWorld world = GetGame().GetWorld();
		if (world.IsOcean() && world.GetSurfaceY(place[0], place[2]) < world.GetOceanBaseHeight() + 0.3)
			return true;

		return ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, Ground(place) + "0 0.2 0");
	}

	//------------------------------------------------------------------------------------------------
	//! Steepest height difference across a circle, as a share of the distance. 0.2 is a comfortable slope.
	static float SlopeAt(vector place, float radius)
	{
		float low = float.MAX;
		float high = -float.MAX;
		for (int i = 0; i < 8; i++)
		{
			float height = Offset(place, i * 45, radius)[1];
			low = Math.Min(low, height);
			high = Math.Max(high, height);
		}

		return (high - low) / (2 * radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Free ground to stand on near a place. Falls back to the place itself.
	static vector FindSpot(vector place, float radius, float clearance = 0.6)
	{
		vector spot;
		if (SCR_WorldTools.FindEmptyTerrainPosition(spot, Ground(place), radius, clearance, 2) && !IsWater(spot))
			return spot;

		return Ground(place);
	}

	//------------------------------------------------------------------------------------------------
	//! True when nothing solid stands between two points.
	static bool IsClearLine(vector from, vector to, IEntity ignored = null)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.Exclude = ignored;
		return GetGame().GetWorld().TraceMove(trace, null) >= 0.98;
	}

	//------------------------------------------------------------------------------------------------
	//! Looks for ground around a place from which a standing man can see it.
	//! \param[in] heading direction to search in; the search opens up to both sides of it
	//! \param[in] arc how far to either side, 180 searches all around
	static bool FindOverlook(vector place, float nearest, float farthest, float heading, float arc, out vector spot)
	{
		vector eye = Ground(place) + "0 1.6 0";
		float best = -float.MAX;
		for (int i = 0; i < 40; i++)
		{
			float bearing = heading + Math.RandomFloat(-arc, arc);
			vector candidate = Offset(place, bearing, Math.RandomFloat(nearest, farthest));
			if (IsWater(candidate) || SlopeAt(candidate, 4) > 0.55)
				continue;

			if (!IsClearLine(candidate + "0 1.4 0", eye))
				continue;

			// High ground is the natural choice.
			float score = candidate[1] - eye[1] + Math.RandomFloat(0, 12);
			if (score < best)
				continue;

			best = score;
			spot = candidate;
		}

		return best > -float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Place of one soldier in a layout, on free ground.
	static vector SpotIn(WADE_OS_ELayout layout, vector place, float heading, int index, int count, float spacing)
	{
		vector spot = place;
		if (layout == WADE_OS_ELayout.LINE)
		{
			int side = 1;
			if (index % 2 == 1)
				side = -1;

			spot = Offset(place, heading + 90 * side, Math.Ceil(index * 0.5) * spacing);
			spot = Offset(spot, heading + 180, Math.RandomFloat(0, spacing * 0.6));
		}
		else if (layout == WADE_OS_ELayout.RING)
		{
			spot = Offset(place, heading + index * 360 / Math.Max(count, 1), spacing * Math.RandomFloat(0.8, 1.2));
		}
		else if (layout == WADE_OS_ELayout.FILE)
		{
			spot = Offset(place, heading + 180, index * spacing);
		}
		else
		{
			spot = Scatter(place, spacing);
		}

		return FindSpot(spot, 2.5);
	}

	//------------------------------------------------------------------------------------------------
	// Words
	//------------------------------------------------------------------------------------------------
	//! Six-figure grid as it is read over the radio.
	static string Grid(vector place)
	{
		int east = Math.Floor(place[0] / 100);
		int north = Math.Floor(place[2] / 100);
		return east.ToString(3) + " " + north.ToString(3);
	}

	//------------------------------------------------------------------------------------------------
	//! Eight figures, good to ten meters: for the tasking page and for points that have to be hit.
	static string FineGrid(vector place)
	{
		int east = Math.Floor(place[0] / 10);
		int north = Math.Floor(place[2] / 10);
		return east.ToString(4) + " " + north.ToString(4);
	}

	//------------------------------------------------------------------------------------------------
	//! Compass direction from one place to another in words.
	static string Compass(vector from, vector to)
	{
		return CompassOf(HeadingTo(from, to));
	}

	//------------------------------------------------------------------------------------------------
	static string CompassOf(float heading)
	{
		array<string> names = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
		int index = Math.Round(Math.Repeat(heading, 360) / 45);
		return names[index % 8];
	}

	//------------------------------------------------------------------------------------------------
	//! A distance as exact as somebody with a laser range finder would call it: "180 meters", "1.3 kilometers".
	static string ExactRange(float meters)
	{
		int rounded = Math.Max(Math.Round(meters / 10) * 10, 10);
		if (meters >= 300)
			rounded = Math.Round(meters / 50) * 50;

		if (meters < 975)
			return rounded.ToString() + " meters";

		int hundreds = Math.Round(meters / 100);
		int whole = hundreds / 10;
		int rest = hundreds % 10;
		if (rest == 0 && whole == 1)
			return "1 kilometer";

		if (rest == 0)
			return whole.ToString() + " kilometers";

		return whole.ToString() + "." + rest.ToString() + " kilometers";
	}

	//------------------------------------------------------------------------------------------------
	//! Direction and distance for a pilot: "bearing 045, 1.3 kilometers".
	static string Bearing(vector from, vector to)
	{
		int heading = Math.Round(Math.Repeat(HeadingTo(from, to), 360));
		heading = heading % 360;
		return "bearing " + heading.ToString(3) + ", " + ExactRange(vector.DistanceXZ(from, to));
	}

	//------------------------------------------------------------------------------------------------
	//! A distance the way people say it: "350 meters", "2 kilometers".
	static string Range(float meters)
	{
		if (meters < 950)
		{
			int rounded = Math.Max(Math.Round(meters / 50) * 50, 50);
			return string.Format("%1 meters", rounded);
		}

		float kilometers = Math.Round(meters / 500) * 0.5;
		if (kilometers <= 1)
			return "1 kilometer";

		return string.Format("%1 kilometers", kilometers);
	}

	//------------------------------------------------------------------------------------------------
	//! Minutes and seconds left, for countdowns.
	static string Clock(float seconds)
	{
		int total = Math.Max(Math.Round(seconds), 0);
		int minutes = total / 60;
		int rest = total % 60;
		if (minutes == 0)
			return string.Format("%1 seconds", rest);

		if (rest < 10)
			return string.Format("%1 minutes", minutes);

		return string.Format("%1 minutes %2", minutes, rest);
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
	//! True once a target no longer works: gone, burned out or broken apart.
	static bool IsWrecked(IEntity entity)
	{
		if (!entity)
			return true;

		SCR_DestructionMultiPhaseComponent phases = SCR_DestructionMultiPhaseComponent.Cast(entity.FindComponent(SCR_DestructionMultiPhaseComponent));
		if (phases && phases.GetDamagePhase() > 0)
			return true;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(entity);
		return damage && damage.GetState() == EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! Every player who is alive and in the field.
	static void CollectPlayers(notnull array<IEntity> soldiers)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (character && IsAlive(character))
				soldiers.Insert(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	static float DistanceToPlayers(vector place)
	{
		float nearest = float.MAX;
		array<IEntity> players = {};
		CollectPlayers(players);
		foreach (IEntity player : players)
		{
			nearest = Math.Min(nearest, vector.DistanceXZ(player.GetOrigin(), place));
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	// Spawning
	//------------------------------------------------------------------------------------------------
	static IEntity Spawn(ResourceName prefab, vector transform[4])
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("WADE_OS | Prefab missing: %1", prefab, level: LogLevel.ERROR);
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
	//! Puts a prop on the ground and tilts it with the slope, so no side of it floats.
	static IEntity SpawnOnGround(ResourceName prefab, vector place, float heading)
	{
		vector transform[4];
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), transform);
		transform[3] = Ground(place);
		SCR_TerrainHelper.SnapAndOrientToTerrain(transform, GetGame().GetWorld());
		return Spawn(prefab, transform);
	}

	//------------------------------------------------------------------------------------------------
	static void Remove(IEntity entity)
	{
		if (entity)
			SCR_EntityHelper.DeleteEntityAndChildren(entity);
	}

	//------------------------------------------------------------------------------------------------
	//! Every seat of a vehicle, also in the turrets that sit on it.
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
	//! First free seat of a kind.
	static BaseCompartmentSlot FindSeat(IEntity vehicle, ECompartmentType type)
	{
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() == type && !seat.IsOccupied() && seat.IsCompartmentAccessible())
				return seat;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Gives a soldier a seat at once, wherever he stands.
	static bool TakeSeat(IEntity soldier, IEntity vehicle, ECompartmentType type)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(soldier);
		BaseCompartmentSlot seat = FindSeat(vehicle, type);
		if (!character || !seat)
			return false;

		CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
		if (!access || access.IsInCompartment())
			return false;

		return access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, false);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsSeated(IEntity soldier)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(soldier);
		if (!character)
			return false;

		CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
		return access && access.IsInCompartment();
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
	//! Length of a road or a path in meters.
	static float LengthOf(notnull array<vector> points)
	{
		float length;
		for (int i = 1, count = points.Count(); i < count; i++)
		{
			length += vector.DistanceXZ(points[i - 1], points[i]);
		}

		return length;
	}

	//------------------------------------------------------------------------------------------------
	//! The point a distance down a road, and the direction of the road there.
	static vector PointAlong(notnull array<vector> points, float distance, out float heading)
	{
		int last = points.Count() - 1;
		if (last < 1)
			return points[0];

		for (int i = 1; i <= last; i++)
		{
			float step = vector.DistanceXZ(points[i - 1], points[i]);
			heading = HeadingTo(points[i - 1], points[i]);
			if (distance <= step)
				return Offset(points[i - 1], heading, distance);

			distance -= step;
		}

		return points[last];
	}

	//------------------------------------------------------------------------------------------------
	//! How far down a road the point nearest to a place lies.
	static float DistanceAlong(notnull array<vector> points, vector place)
	{
		float best = float.MAX;
		float result;
		float walked;
		for (int i = 1, count = points.Count(); i < count; i++)
		{
			vector from = points[i - 1];
			vector step = points[i] - from;
			step[1] = 0;
			float length = step.Length();
			if (length < 0.1)
				continue;

			vector offset = place - from;
			offset[1] = 0;
			float along = Math.Clamp(vector.Dot(offset, step) / length, 0, length);
			float away = vector.DistanceXZ(place, from + step * (along / length));
			if (away < best)
			{
				best = away;
				result = walked + along;
			}

			walked += length;
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! The stretch of a road between two distances from its start.
	static array<vector> CutRoad(notnull array<vector> points, float from, float to)
	{
		array<vector> road = {};
		float heading;
		road.Insert(PointAlong(points, from, heading));
		float walked;
		for (int i = 1, count = points.Count(); i < count; i++)
		{
			walked += vector.DistanceXZ(points[i - 1], points[i]);
			if (walked > from + 10 && walked < to - 10)
				road.Insert(points[i]);
		}

		road.Insert(PointAlong(points, to, heading));
		return road;
	}

	//------------------------------------------------------------------------------------------------
	static array<vector> Reversed(notnull array<vector> points)
	{
		array<vector> turned = {};
		for (int i = points.Count() - 1; i >= 0; i--)
		{
			turned.Insert(points[i]);
		}

		return turned;
	}

	//------------------------------------------------------------------------------------------------
	//! Time of day in the mission, as in "14:05".
	static string GetClock()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world || !world.GetTimeAndWeatherManager())
			return "";

		int hours;
		int minutes;
		int seconds;
		world.GetTimeAndWeatherManager().GetHoursMinutesSeconds(hours, minutes, seconds);
		return string.Format("%1:%2", hours.ToString(2), minutes.ToString(2));
	}
}
