//! Insurgency: small helpers shared by the mission's scripts.
class WADE_INS_Tools
{
	static const FactionKey PLAYERS = "RHS_USAF";
	static const FactionKey CIVILIANS = "CIV";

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
	//! Somewhere within a circle, every spot as likely as any other.
	static vector Scatter(vector place, float radius)
	{
		return Offset(place, Math.RandomFloat(0, 360), radius * Math.Sqrt(Math.RandomFloat01()));
	}

	//------------------------------------------------------------------------------------------------
	static float HeadingTo(vector from, vector to)
	{
		return Math.Atan2(to[0] - from[0], to[2] - from[2]) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	//! Six-figure grid the way it is read out.
	static string Grid(vector place)
	{
		int east = Math.Floor(place[0] / 100);
		int north = Math.Floor(place[2] / 100);
		return east.ToString(3) + " " + north.ToString(3);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsClearLine(vector from, vector to, IEntity ignored = null)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.Exclude = ignored;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	static ECharacterLifeState GetState(IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character || !character.GetCharacterController())
			return ECharacterLifeState.DEAD;

		return character.GetCharacterController().GetLifeState();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsAlive(IEntity entity)
	{
		return GetState(entity) != ECharacterLifeState.DEAD;
	}

	//------------------------------------------------------------------------------------------------
	//! Alive and conscious.
	static bool IsFit(IEntity entity)
	{
		return GetState(entity) == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	//! True once a thing is gone, burned out or broken apart.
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
	static IEntity Spawn(ResourceName prefab, vector transform[4])
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("WADE_INS | Prefab missing: %1", prefab, level: LogLevel.ERROR);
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
			RplComponent.DeleteRplEntity(entity, false);
	}

	//------------------------------------------------------------------------------------------------
	static void StopThinking(IEntity entity)
	{
		if (!entity)
			return;

		AIControlComponent control = AIControlComponent.Cast(entity.FindComponent(AIControlComponent));
		if (control)
			control.DeactivateAI();
	}

	//------------------------------------------------------------------------------------------------
	//! Gives a gunner his gun at once.
	static bool TakeGun(IEntity soldier, IEntity vehicle)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(soldier);
		if (!character || !vehicle)
			return false;

		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() != ECompartmentType.TURRET || seat.IsOccupied())
				continue;

			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			return access && access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, false);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Every seat of a vehicle, also in the turrets that sit on it.
	protected static void CollectSeats(IEntity entity, notnull array<BaseCompartmentSlot> seats)
	{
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
	//! Civilians and everybody else leave each other alone. Players can still hurt them.
	static void MakeCiviliansNeutral()
	{
		SCR_FactionManager manager = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (!manager)
			return;

		SCR_Faction civilians = SCR_Faction.Cast(manager.GetFactionByKey(CIVILIANS));
		if (!civilians)
			return;

		array<Faction> factions = {};
		manager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction other = SCR_Faction.Cast(faction);
			if (other && other != civilians && !civilians.IsFactionFriendly(other))
				manager.SetFactionsFriendly(civilians, other);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Shows a message to every player of the platoon.
	static void Tell(string title, string text)
	{
		GC_AdminSession session = GC_AdminSession.GetManager();
		if (!session)
			return;

		int messageId = session.NextMessageId();
		PlayerManager manager = GetGame().GetPlayerManager();
		array<int> players = {};
		manager.GetPlayers(players);
		foreach (int player : players)
		{
			GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(manager.GetPlayerController(player));
			if (controller)
				controller.DeliverAdminMessage(messageId, 0, "Mission", GC_EAdminMessageAudience.FACTION, text, true, false, true, title);
		}
	}
}

//! Insurgency: surrender and handcuffs. They come from the captives mod, which is not one of this addon's own
//! dependencies, so it is only called by name.
class WADE_INS_Cuffs
{
	//------------------------------------------------------------------------------------------------
	protected static CharacterControllerComponent GetController(IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character)
			return null;

		return character.GetCharacterController();
	}

	//------------------------------------------------------------------------------------------------
	static void Surrender(IEntity entity)
	{
		CharacterControllerComponent controller = GetController(entity);
		if (!controller)
			return;

		WADE_INS_Tools.StopThinking(entity);
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_SetSurrender", false, null, true);
	}

	//------------------------------------------------------------------------------------------------
	static void Tie(IEntity entity)
	{
		CharacterControllerComponent controller = GetController(entity);
		if (!controller)
			return;

		WADE_INS_Tools.StopThinking(entity);
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_SetCaptive", false, null, true);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsTied(IEntity entity)
	{
		CharacterControllerComponent controller = GetController(entity);
		if (!controller)
			return false;

		bool tied;
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_IsCaptive", false, tied);
		return tied;
	}
}
