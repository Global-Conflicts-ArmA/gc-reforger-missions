//! Insurgency: rules for the platoon: no shooting on the airfield, only pilots fly, and captured weapons sometimes fail.
class WADE_INS_Rules
{
	protected static const float RANGE_REACH = 22; // Around the firing line of the shooting range
	protected static const float QUIET = 8; // Seconds between two reminders for the same player

	protected static const ref array<string> CAPTURED = {"_AK", "_RPG", "_RPK", "_RPD", "_PK", "_SKS", "_SVD"};

	protected WADE_INS_DirectorComponent m_Director;
	protected ref map<int, IEntity> m_mWatched = new map<int, IEntity>();
	protected ref map<int, float> m_mReminded = new map<int, float>();
	protected vector m_vRange;
	protected bool m_bRange;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Rules(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
		IEntity line = GetGame().GetWorld().FindEntityByName("INS_Range");
		if (!line)
			return;

		m_bRange = true;
		m_vRange = line.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second. Everybody gets watched again after coming back from the dead.
	void Update()
	{
		foreach (WADE_INS_Player player : m_Director.GetPlayers().GetAll())
		{
			IEntity known;
			if (m_mWatched.Find(player.m_iId, known) && known == player.m_Entity)
				continue;

			m_mWatched.Set(player.m_iId, player.m_Entity);
			Watch(player.m_Entity);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch(IEntity character)
	{
		EventHandlerManagerComponent events = EventHandlerManagerComponent.Cast(character.FindComponent(EventHandlerManagerComponent));
		if (events && (m_Director.GetSettings().m_fQuietZone > 0 || m_Director.GetSettings().m_fDud > 0))
		{
			events.RegisterScriptHandler("OnProjectileShot", this, OnShot);
			events.RegisterScriptHandler("OnGrenadeThrown", this, OnThrown);
		}

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.FindComponent(SCR_CompartmentAccessComponent));
		if (access && m_Director.GetSettings().m_bPilotsOnly)
			access.GetOnCompartmentEntered().Insert(OnSeat);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the listeners off again when the mission ends.
	void Stop()
	{
		foreach (int player, IEntity character : m_mWatched)
		{
			if (!character)
				continue;

			EventHandlerManagerComponent events = EventHandlerManagerComponent.Cast(character.FindComponent(EventHandlerManagerComponent));
			if (events)
			{
				events.RemoveScriptHandler("OnProjectileShot", this, OnShot);
				events.RemoveScriptHandler("OnGrenadeThrown", this, OnThrown);
			}

			SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.FindComponent(SCR_CompartmentAccessComponent));
			if (access)
				access.GetOnCompartmentEntered().Remove(OnSeat);
		}

		m_mWatched.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void Remind(IEntity character, string text)
	{
		int player = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(character);
		float last;
		if (m_mReminded.Find(player, last) && WADE_INS_Tools.Now() - last < QUIET)
			return;

		m_mReminded.Set(player, WADE_INS_Tools.Now());
		m_Director.Whisper(character, text);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsForbidden(vector place)
	{
		if (vector.DistanceXZ(place, m_Director.GetBase()) > m_Director.GetSettings().m_fQuietZone)
			return false;

		// Whoever defends the airfield may shoot.
		if (m_Director.IsEnemyNear(m_Director.GetBase(), 500))
			return false;

		return !m_bRange || vector.DistanceXZ(place, m_vRange) > RANGE_REACH;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnShot(int playerID, BaseWeaponComponent weapon, IEntity entity)
	{
		IEntity shooter = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerID);
		if (!shooter || !entity || !m_Director.IsRunning())
			return;

		if (IsForbidden(shooter.GetOrigin()))
		{
			GetGame().GetCallqueue().CallLater(Discard, 0, false, entity);
			if (m_bRange)
				Remind(shooter, "No shooting on the base. Use the shooting range.");
			else
				Remind(shooter, "No shooting on the base.");

			return;
		}

		if (!weapon || !IsCaptured(weapon.GetOwner()) || !WADE_INS_Tools.Chance(m_Director.GetSettings().m_fDud))
			return;

		GetGame().GetCallqueue().CallLater(Discard, 0, false, entity);
		Remind(shooter, "That round was a dud. Captured weapons and ammunition aren't reliable.");
	}

	//------------------------------------------------------------------------------------------------
	protected void OnThrown(int playerID, BaseWeaponComponent weapon, IEntity entity)
	{
		IEntity thrower = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerID);
		if (!thrower || !entity || !m_Director.IsRunning() || !IsForbidden(thrower.GetOrigin()))
			return;

		if (weapon && weapon.GetWeaponType() == EWeaponType.WT_SMOKEGRENADE)
			return;

		GetGame().GetCallqueue().CallLater(Discard, 0, false, entity);
		Remind(thrower, "No grenades on the base.");
	}

	//------------------------------------------------------------------------------------------------
	protected void Discard(IEntity projectile)
	{
		if (projectile)
			SCR_EntityHelper.DeleteEntityAndChildren(projectile);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCaptured(IEntity weapon)
	{
		if (!weapon || !weapon.GetPrefabData())
			return false;

		string name = weapon.GetPrefabData().GetPrefabName();
		foreach (string part : CAPTURED)
		{
			if (name.Contains(part))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Part of the file name of a character's prefab says what somebody is.
	static bool IsRole(IEntity character, string part)
	{
		return character && character.GetPrefabData() && character.GetPrefabData().GetPrefabName().Contains(part);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasLeader()
	{
		foreach (WADE_INS_Player player : m_Director.GetPlayers().GetAll())
		{
			if (IsRole(player.m_Entity, "_SL_") || IsRole(player.m_Entity, "_PL_") || IsRole(player.m_Entity, "_PSG_") || IsRole(player.m_Entity, "_TL_"))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSeat(IEntity targetEntity, BaseCompartmentManagerComponent manager, int mgrID, int slotID, bool move)
	{
		if (!manager || !targetEntity || !m_Director.IsRunning())
			return;

		BaseCompartmentSlot seat = manager.FindCompartment(slotID, mgrID);
		if (!seat || seat.GetType() != ECompartmentType.PILOT || !seat.GetOccupant())
			return;

		IEntity vehicle = targetEntity.GetRootParent();
		if (!vehicle || !vehicle.FindComponent(HelicopterControllerComponent))
			return;

		if (!IsRole(seat.GetOccupant(), m_Director.GetPilot()))
		{
			GetGame().GetCallqueue().CallLater(Eject, 500, false, seat.GetOccupant(), "Only the pilots fly.");
			return;
		}

		if (!HasLeader())
			GetGame().GetCallqueue().CallLater(Eject, 500, false, seat.GetOccupant(), "You don't fly before a squad or team leader is on the ground.");
	}

	//------------------------------------------------------------------------------------------------
	protected void Eject(IEntity character, string text)
	{
		if (!character)
			return;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.FindComponent(SCR_CompartmentAccessComponent));
		if (!access)
			return;

		// A player's own game has to take them out of a seat.
		access.AskOwnerToGetOutFromVehicle(EGetOutType.TELEPORT, 0, ECloseDoorAfterActions.INVALID, false);
		m_Director.Whisper(character, text);
	}
}
