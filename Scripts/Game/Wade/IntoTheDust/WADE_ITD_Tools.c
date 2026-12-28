//! Into the Dust: small helpers shared by the mission's scripts.
class WADE_ITD_Tools
{
	static const FactionKey US = "RHS_USAF";
	static const FactionKey LOCALS = "GC_INSURGENT";
	static const FactionKey CIVILIANS = "CIV";

	protected static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";

	//------------------------------------------------------------------------------------------------
	static vector Ground(vector place)
	{
		place[1] = GetGame().GetWorld().GetSurfaceY(place[0], place[2]);
		return place;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsAlive(IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character || !character.GetCharacterController())
			return false;

		return character.GetCharacterController().GetLifeState() != ECharacterLifeState.DEAD;
	}

	//------------------------------------------------------------------------------------------------
	static FactionKey GetFaction(IEntity entity)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		if (!character)
			return "";

		return character.GetFactionKey();
	}

	//------------------------------------------------------------------------------------------------
	//! Living characters that players of a faction control. Spectators don't count.
	static void GetPlayers(FactionKey faction, notnull array<IEntity> characters)
	{
		PlayerManager manager = GetGame().GetPlayerManager();
		array<int> players = {};
		manager.GetPlayers(players);
		foreach (int player : players)
		{
			IEntity character = manager.GetPlayerControlledEntity(player);
			if (!character || GC_LobbyPlayerController.IsSpectatorEntity(character) || !IsAlive(character))
				continue;

			if (GetFaction(character) == faction)
				characters.Insert(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	static IEntity Spawn(ResourceName prefab, vector place, float heading)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("WADE_ITD | Prefab missing: %1", prefab, level: LogLevel.ERROR);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), params.Transform);
		params.Transform[3] = place;
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	static void Remove(IEntity entity)
	{
		if (entity)
			RplComponent.DeleteRplEntity(entity, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Removes a vehicle and everybody in it.
	static void RemoveWithCrew(IEntity vehicle)
	{
		if (!vehicle)
			return;

		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			IEntity occupant = seat.GetOccupant();
			if (occupant && !EntityUtils.IsPlayer(occupant))
				Remove(occupant);
		}

		Remove(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! Every seat of a vehicle, also in the turrets that sit on it.
	static void CollectSeats(IEntity entity, notnull array<BaseCompartmentSlot> seats)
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
	//! Puts a new soldier straight into the first free seat of a kind.
	static IEntity SeatSoldier(IEntity vehicle, ECompartmentType type, ResourceName prefab, inout AIGroup group)
	{
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() != type || seat.IsOccupied())
				continue;

			IEntity soldier = seat.SpawnCharacterInCompartment(prefab, group);
			if (!soldier || type != ECompartmentType.TURRET)
				return soldier;

			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
			if (combat)
				combat.GC_KeepSpawnedGunnerSeated();

			return soldier;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void MakeInvincible(IEntity entity, bool invincible = true)
	{
		if (!entity)
			return;

		DamageManagerComponent damage = DamageManagerComponent.Cast(entity.FindComponent(DamageManagerComponent));
		if (damage)
			damage.EnableDamageHandling(!invincible);
	}

	//------------------------------------------------------------------------------------------------
	static void Kill(IEntity character)
	{
		if (!character)
			return;

		MakeInvincible(character, false);
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(character);
		if (damage)
			damage.Kill(Instigator.CreateInstigator(character));
	}

	//------------------------------------------------------------------------------------------------
	//! Fills the tanks to a share of what they hold.
	static void SetFuel(IEntity vehicle, float share)
	{
		if (!vehicle)
			return;

		FuelManagerComponent fuel = FuelManagerComponent.Cast(vehicle.FindComponent(FuelManagerComponent));
		if (!fuel)
			return;

		array<BaseFuelNode> tanks = {};
		fuel.GetFuelNodesList(tanks);
		foreach (BaseFuelNode tank : tanks)
		{
			tank.SetFuel(tank.GetMaxFuel() * share);
		}
	}

	//------------------------------------------------------------------------------------------------
	static AIWaypoint AddMove(AIGroup group, vector place, float radius)
	{
		AIWaypoint waypoint = AIWaypoint.Cast(Spawn(MOVE, Ground(place), 0));
		if (!waypoint || !group)
			return null;

		waypoint.SetCompletionRadius(radius);
		group.AddWaypoint(waypoint);
		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearOrders(AIGroup group)
	{
		if (!group)
			return;

		array<AIWaypoint> waypoints = {};
		group.GetWaypoints(waypoints);
		foreach (AIWaypoint waypoint : waypoints)
		{
			group.RemoveWaypoint(waypoint);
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
	//! A new or finished task, on the screens of one side.
	static void ShowTask(FactionKey faction, string title, string text)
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
			if (GetFaction(manager.GetPlayerControlledEntity(player)) != faction)
				continue;

			GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(manager.GetPlayerController(player));
			if (controller)
				controller.DeliverAdminMessage(messageId, 0, "Mission", GC_EAdminMessageAudience.FACTION, text, true, false, true, title);
		}
	}
}
