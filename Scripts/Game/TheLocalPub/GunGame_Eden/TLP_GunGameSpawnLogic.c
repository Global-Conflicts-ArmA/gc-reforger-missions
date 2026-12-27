[BaseContainerProps(category: "Respawn")]
class TLP_GunGameSpawnLogic : SCR_AutoSpawnLogic
{
	protected ref TLP_GunGameArena m_Arena = new TLP_GunGameArena();
	protected ref TLP_GunGameRound m_Round = new TLP_GunGameRound();
	protected ref TLP_GunGameArsenal m_Arsenal = new TLP_GunGameArsenal();
	protected ref map<int, int> m_mDue = new map<int, int>();
	protected ref map<int, ref TLP_GunGameInventory> m_mInventories = new map<int, ref TLP_GunGameInventory>();
	protected ref TLP_GunGameRelocation m_Relocation = new TLP_GunGameRelocation();
	protected ref map<int, int> m_mTickets = new map<int, int>();
	protected ref map<int, int> m_mAttempts = new map<int, int>();
	protected ref set<int> m_Parked = new set<int>();
	protected int m_iTicket;
	protected static const int SPAWN_ATTEMPTS = 16;
	protected static const int PARK_RETRY_MS = 5000;
	protected int m_iSearch;
	protected int m_iPrep;
	protected bool m_bSearchFailed;
	protected bool m_bRecoveryUsed;
	protected bool m_bHasPlayed;
	protected bool m_bUrban;
	protected ref TLP_GunGameArena m_NextArena;
	protected bool m_bReady;
	protected bool m_bSearching;
	protected bool m_bMonitoring;
	protected bool m_bMissionEnded;
	protected bool m_bArenaAssigned;
	protected ref set<string> m_Visitors = new set<string>();
	protected ref map<int, ref TLP_GunGameVisit> m_Visits = new map<int, ref TLP_GunGameVisit>();
	protected ref map<int, int> m_Joined = new map<int, int>();
	protected ref TLP_GunGameScores m_Scores = new TLP_GunGameScores();
	protected ref TLP_GunGameShots m_Shots = new TLP_GunGameShots();
	protected ref map<int, ref TLP_GunGameHit> m_mHits = new map<int, ref TLP_GunGameHit>();

	//------------------------------------------------------------------------------------------------
	protected void Shot(int id, BaseWeaponComponent weapon, IEntity projectile)
	{
		if (!weapon || !projectile || m_Round.m_ePhase != TLP_GunGamePhase.LIVE)
			return;

		TLP_GunGamePlayer player = m_Round.Register(TLP_GunGameRound.PlayerKey(id));
		if (weapon.GetOwner().GetPrefabData().GetPrefabName() != m_Arsenal.m_aStages[player.m_iStage].m_sWeapon)
			return;

		m_Shots.Record(player, m_Arsenal.m_aStages[player.m_iStage], projectile, Now());
		EndProtection(player, GetGame().GetPlayerManager().GetPlayerControlledEntity(id));
	}

	// The stock melee event runs on the server before it applies contact damage.
	protected void MeleeContact(IEntity actor)
	{
		if (!actor || m_Round.m_ePhase != TLP_GunGamePhase.LIVE)
			return;

		int id = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(actor);
		if (m_Joined.Contains(id))
			EndProtection(m_Round.m_mPlayers.Get(TLP_GunGameRound.PlayerKey(id)), actor);
	}

	protected void EndProtection(TLP_GunGamePlayer player, IEntity actor)
	{
		if (!player || !actor || !player.m_iProtectedUntil)
			return;

		player.m_iProtectedUntil = 0;
		SetDamage(actor, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerKilled_S(int playerId, IEntity playerEntity, IEntity killerEntity, notnull Instigator killer)
	{
		TLP_GunGameHit hit = m_mHits.Get(playerId);
		if (!hit || hit.m_Body != playerEntity || hit.m_bProcessed)
			return;

		hit.m_bProcessed = true;
		super.OnPlayerKilled_S(playerId, playerEntity, killerEntity, killer);
		// Stock inventory permits looting dead characters. Retire this body after
		// death callbacks finish. The respawn timer is tracked separately.
		if (playerEntity)
			GetGame().GetCallqueue().Call(RemoveCorpse, playerEntity);
		int id = killer.GetInstigatorPlayerID();
		// The engine reports the kill after the death animation. Match the lethal hit for this life.
		if (!hit.m_bLethal || hit.m_iRound != m_Round.m_iRound || id <= 0 || id != hit.m_iKiller || !m_Joined.Contains(id) || m_Joined.Get(id) > hit.m_iWhen)
			return;

		Award(id, playerId, hit);
	}

	//------------------------------------------------------------------------------------------------
	protected void Award(int id, int victim, TLP_GunGameHit hit)
	{
		TLP_GunGamePlayer player = m_Round.Award(id, victim, hit, m_Arsenal, Now());
		if (!player)
			return;

		m_Scores.Invalidate();
		if (m_Round.m_ePhase == TLP_GunGamePhase.LIVE)
		{
			TLP_GunGameInventory kit = m_mInventories.Get(id);
			if (kit && !m_mDue.Contains(id))
				kit.Issue(m_Arsenal, player.m_iStage);
			return;
		}

		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		Publish(ids, Now());
		PrintFormat("Round over. Winner: %1", m_Round.m_sWinner);
		SizeNextArena(ids.Count());
		foreach (int connected : ids)
		{
			SetDamage(players.GetPlayerControlledEntity(connected), false);
		}

		GetGame().GetCallqueue().CallLater(ResetRound, TLP_GunGameRound.RESULT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveCorpse(IEntity body)
	{
		if (!body)
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(body);
		if (character && character.GetCharacterController() && character.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
			SCR_EntityHelper.DeleteEntityAndChildren(body);
	}

	//------------------------------------------------------------------------------------------------
	// Lock the next radius at the winning kill. A cached site must pass the same radius checks.
	protected void SizeNextArena(int population)
	{
		int radius = TLP_GunGameArena.RadiusForPlayers(population);
		if (m_NextArena.m_iRadius == radius)
			return;

		GetGame().GetCallqueue().Remove(PrepareArena);
		m_iPrep = 0;
		m_NextArena.m_iRadius = radius;
		m_bReady = false;
		PrepareArena();
	}

	protected void ResetRound()
	{
		m_mAttempts.Clear();
		foreach (int parked : m_Parked)
			m_mAttempts.Set(parked, 0);
		m_Relocation.Clear();
		m_Shots.Reset();
		GetGame().GetCallqueue().Remove(PrepareArena);
		m_bSearching = true;
		FindArena();
	}

	//------------------------------------------------------------------------------------------------
	protected void PrepareArena()
	{
		vector seed = Vector(Math.RandomFloat(500, 12300), 0, Math.RandomFloat(500, 12300));
		m_bReady = m_NextArena.TrySite(GetGame().GetWorld(), seed, m_bUrban);
		if (!m_bReady && ++m_iPrep < 240)
			GetGame().GetCallqueue().CallLater(PrepareArena, 100);
	}

	//------------------------------------------------------------------------------------------------
	bool RespawnPending(int id)
	{
		return m_mDue.Contains(id);
	}

	//------------------------------------------------------------------------------------------------
	void UpdateHitRound(int id)
	{
		TLP_GunGameHit hit = m_mHits.Get(id);
		if (hit)
			hit.m_iRound = m_Round.m_iRound;
	}

	//------------------------------------------------------------------------------------------------
	void ResetSurvivor(IEntity actor)
	{
		LockControls(actor, m_Round.m_ePhase != TLP_GunGamePhase.LIVE);
		TLP_GunGameDamageManagerComponent health = TLP_GunGameDamageManagerComponent.Cast(actor.FindComponent(TLP_GunGameDamageManagerComponent));
		if (health)
			health.ResetPool();
	}

	//------------------------------------------------------------------------------------------------
	void OnArenaArrival(int id, IEntity actor)
	{
		TLP_GunGameInventory kit = m_mInventories.Get(id);
		LockControls(actor, m_Round.m_ePhase != TLP_GunGamePhase.LIVE);
		if (kit && m_bHasPlayed && m_Round.m_ePhase != TLP_GunGamePhase.LIVE)
			kit.Issue(m_Arsenal, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected int Now()
	{
		return GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	override protected void DoInitialSpawn_S(int playerId)
	{
		string key = TLP_GunGameRound.PlayerKey(playerId);
		if (!m_Visitors.Contains(key))
		{
			m_Visitors.Insert(key);
			m_Visits.Set(playerId, new TLP_GunGameVisit());
		}
		m_Joined.Set(playerId, Now());
		m_Scores.Invalidate();
		if (m_bSearchFailed)
		{
			m_bSearchFailed = false;
			m_iSearch = 0;
			m_bSearching = true;
			FindArena();
		}
		GetPlayerFactionComponent_S(playerId).RequestFaction(GetGame().GetFactionManager().GetFactionByKey("US"));
		DoSpawn_S(playerId);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerEntityLost_S(int playerId)
	{
		if (m_mDue.Contains(playerId))
			return;

		ReleaseInventory(playerId);
		int deathTime = Now();
		TLP_GunGameHit hit = m_mHits.Get(playerId);
		if (hit && hit.m_bLethal)
			deathTime = hit.m_iWhen;

		TLP_GunGamePlayer player = m_Round.Register(TLP_GunGameRound.PlayerKey(playerId));
		if (player.m_iOutsideUntil > 0 && player.m_iOutsideUntil <= deathTime)
			deathTime = player.m_iOutsideUntil;

		player.m_iOutsideUntil = 0;
		m_mDue.Set(playerId, deathTime + TLP_GunGameRound.RESPAWN_MS);
		m_Scores.Invalidate();
		super.OnPlayerEntityLost_S(playerId);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerDisconnected_S(int playerId, KickCauseCode cause, int timeout)
	{
		m_mDue.Remove(playerId);
		m_Relocation.Forget(playerId);
		m_mTickets.Remove(playerId);
		m_mAttempts.Remove(playerId);
		m_Parked.RemoveItem(playerId);
		m_Joined.Remove(playerId);
		m_Visits.Remove(playerId);
		m_mHits.Remove(playerId);
		m_Scores.Forget(playerId);
		ReleaseInventory(playerId);
		super.OnPlayerDisconnected_S(playerId, cause, timeout);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReleaseInventory(int id)
	{
		TLP_GunGameInventory kit = m_mInventories.Get(id);
		if (kit)
			kit.Release();

		m_mInventories.Remove(id);
	}

	//------------------------------------------------------------------------------------------------
	protected void AbortSearch()
	{
		m_bSearching = false;
		m_bSearchFailed = true;
		m_Round.m_ePhase = TLP_GunGamePhase.WAITING;
		Print("Gun Game exhausted safe sites or AO setup attempts. Waiting for next connection.", LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected void FindArena()
	{
		if (!m_bSearching)
			return;

		BaseWorld world = GetGame().GetWorld();
		TLP_GunGameArena target = m_NextArena;
		if (!target)
			target = m_Arena;

		for (int i = 0; i < 6 && !m_bReady; i++)
		{
			if (++m_iSearch > 360)
			{
				Print("Gun Game checking fallback settlements", LogLevel.WARNING);
				m_bReady = target.TryFallback(world) || target.TryEmergency(world);
				if (!m_bReady)
				{
					AbortSearch();
					return;
				}
				break;
			}

			vector seed = Vector(Math.RandomFloat(500, 12300), 0, Math.RandomFloat(500, 12300));
			m_bReady = target.TrySite(world, seed, m_bUrban, m_iSearch > 240);
		}

		if (!m_bReady)
		{
			GetGame().GetCallqueue().CallLater(FindArena, 50);
			return;
		}

		if (!TLP_GunGameAO.Valid(target) && (target.m_bEmergency || !target.TryEmergency(world) || !TLP_GunGameAO.Valid(target)))
		{
			AbortSearch();
			return;
		}

		m_Arena = target;
		m_bReady = false;
		m_iSearch = 0;
		m_iPrep = 0;
		m_NextArena = new TLP_GunGameArena();
		m_NextArena.m_vCenter = m_Arena.m_vCenter;
		m_NextArena.m_iRadius = m_Arena.m_iRadius;
		m_bArenaAssigned = true;
		m_bSearching = false;
		ChimeraWorld chimera = GetGame().GetWorld();
		if (chimera && chimera.GetTimeAndWeatherManager())
		{
			chimera.GetTimeAndWeatherManager().ForceWeatherTo(true, "Clear", 0);
			chimera.GetTimeAndWeatherManager().SetTimeOfTheDay(12);
			chimera.GetTimeAndWeatherManager().SetDayDuration(8640000);
		}
		PrintFormat("Gun Game arena %1 urban %2 radius %3", m_Arena.m_vCenter, m_bUrban || m_Arena.m_bEmergency, m_Arena.m_iRadius);
		m_bUrban = Math.RandomInt(0, 10) < 7;
		GetGame().GetCallqueue().CallLater(PrepareArena, 5100);
		m_Round.Prepare();
		m_Scores.Invalidate();
		m_Relocation.Bind(this, m_Arena, m_Round);
		if (m_Round.m_iRound > 1)
			m_Relocation.Relocate();
		foreach (int waiting : m_Parked)
			ScheduleSpawn(waiting, 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartRound()
	{
		m_Round.StartCombat(Now());
		if (m_Round.m_ePhase != TLP_GunGamePhase.LIVE)
			return;

		m_bHasPlayed = true;
		Print("Gun Game live");
		array<int> ids = {};
		PlayerManager players = GetGame().GetPlayerManager();
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			LockControls(players.GetPlayerControlledEntity(id), false);
			SetDamage(players.GetPlayerControlledEntity(id), true);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void LockControls(IEntity actor, bool locked)
	{
		if (!actor)
			return;

		CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(actor.FindComponent(CharacterControllerComponent));
		if (!ctrl)
			return;

		ctrl.SetDisableViewControls(locked);
		ctrl.SetDisableMovementControls(locked);
		ctrl.SetDisableWeaponControls(locked);
	}

	//------------------------------------------------------------------------------------------------
	protected void Publish(array<int> ids, int now)
	{
		TLP_GunGameDisplayComponent display = TLP_GunGameDisplayComponent.Cast(GetGame().GetGameMode().FindComponent(TLP_GunGameDisplayComponent));
		if (!display)
			return;

		string rows = m_Scores.GetRows(ids, m_Round, m_mDue, m_Visits, now);
		display.Publish(m_Round, m_Arena.m_vCenter, m_Arena.m_iRadius, rows, m_Round.m_sWinner, now);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMissionResult(SCR_GameModeEndData endData)
	{
		StopMonitor();
	}

	//------------------------------------------------------------------------------------------------
	protected void StopMonitor()
	{
		m_bMissionEnded = true;
		GetGame().GetCallqueue().Remove(Monitor);
		m_bMonitoring = false;

		SCR_BaseGameMode mode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (mode)
		{
			mode.GetOnGameModeEnd().Remove(OnMissionResult);
			mode.GetOnGameEnd().Remove(StopMonitor);
		}
		Print("Gun Game monitor stopped");
	}

	//------------------------------------------------------------------------------------------------
	protected void Monitor()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		int now = Now();
		m_Round.m_iConnected = ids.Count();
		m_Round.Expire(now);
		int ready = 0;
		foreach (int connected : ids)
		{
			if (m_mHits.Contains(connected) && !m_Parked.Contains(connected) && m_Joined.Contains(connected) && now - m_Joined.Get(connected) >= TLP_GunGameRound.JOIN_DELAY_MS)
				ready++;
		}

		if (!m_bSearchFailed && m_bArenaAssigned && !m_bSearching && m_Round.m_ePhase != TLP_GunGamePhase.RESULT)
		{
			if (ready < TLP_GunGameRound.MIN_PLAYERS && m_Round.m_ePhase != TLP_GunGamePhase.WAITING)
			{
				m_Round.m_ePhase = TLP_GunGamePhase.WAITING;
				m_Round.m_iDeadline = 0;
				foreach (int remaining : ids)
				{
					IEntity body = players.GetPlayerControlledEntity(remaining);
					SetDamage(body, false);
					LockControls(body, true);
				}
				SizeNextArena(ids.Count());
				ResetRound();
			}
			else if (ready >= TLP_GunGameRound.MIN_PLAYERS && m_Relocation.IsEmpty() && m_Round.m_ePhase == TLP_GunGamePhase.WAITING)
			{
				m_Round.Begin(now);
				foreach (int participant : ids)
					LockControls(players.GetPlayerControlledEntity(participant), true);
				PrintFormat("Gun Game countdown: %1 ready, %2 seconds", ready, TLP_GunGameRound.COUNTDOWN_SECONDS);
			}
			else if (m_Round.m_ePhase == TLP_GunGamePhase.COUNTDOWN && now >= m_Round.m_iDeadline)
				StartRound();
		}

		Publish(ids, now);
		if (m_Round.m_ePhase != TLP_GunGamePhase.LIVE)
			return;

		foreach (int id : ids)
		{
			TLP_GunGameInventory kit = m_mInventories.Get(id);
			if (kit)
				kit.Refill(now, id);

			IEntity actor = players.GetPlayerControlledEntity(id);
			if (!actor || m_mDue.Contains(id) || m_Relocation.IsMoving(id))
				continue;

			TLP_GunGamePlayer player = m_Round.Register(TLP_GunGameRound.PlayerKey(id));
			if (player.m_iProtectedUntil > 0)
			{
				// Also catch swings which miss and never produce a contact event.
				CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(actor.FindComponent(CharacterControllerComponent));
				if (now >= player.m_iProtectedUntil || (ctrl && ctrl.IsMeleeAttack()))
					EndProtection(player, actor);
			}

			DamageManagerComponent damage = DamageManagerComponent.Cast(actor.FindComponent(DamageManagerComponent));
			if (damage && !damage.IsDestroyed() && TLP_GunGameAO.Check(m_Arena, player, actor, damage, now))
				m_Scores.Invalidate();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetDamage(IEntity entity, bool enabled)
	{
		if (!entity)
			return;

		DamageManagerComponent damage = DamageManagerComponent.Cast(entity.FindComponent(DamageManagerComponent));
		TLP_GunGameDamageManagerComponent pool = TLP_GunGameDamageManagerComponent.Cast(damage);
		if (pool)
			pool.m_bVulnerable = enabled;
		else if (damage)
			damage.EnableDamageHandling(enabled);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerSpawned_S(int playerId, IEntity entity)
	{
		super.OnPlayerSpawned_S(playerId, entity);
		m_mTickets.Remove(playerId);
		m_Parked.RemoveItem(playerId);
		if (m_Parked.IsEmpty() && m_mAttempts.Contains(playerId))
			m_bRecoveryUsed = false;
		m_mDue.Remove(playerId);
		m_mAttempts.Remove(playerId);
		TLP_GunGamePlayer player = m_Round.Register(TLP_GunGameRound.PlayerKey(playerId));
		TLP_GunGameHit hit = new TLP_GunGameHit();
		hit.m_Body = entity;
		hit.m_iRound = m_Round.m_iRound;
		hit.m_mShots = m_Shots.m_mShots;
		m_mHits.Set(playerId, hit);
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(entity.FindComponent(SCR_DamageManagerComponent));
		TLP_GunGameDamageManagerComponent pool = TLP_GunGameDamageManagerComponent.Cast(damage);
		if (pool)
		{
			pool.m_Hit = hit;
			pool.m_Visits = m_Visits;
			pool.m_Visit = m_Visits.Get(playerId);
			if (pool.m_Visit)
				pool.m_Visit.Begin();
		}
		else if (damage)
			damage.GetOnDamage().Insert(hit.Record);

		if (!pool)
			Print("Gun Game health component missing", LogLevel.ERROR);

		EventHandlerManagerComponent events = EventHandlerManagerComponent.Cast(entity.FindComponent(EventHandlerManagerComponent));
		if (events)
			events.RegisterScriptHandler("OnProjectileShot", this, Shot);

		SCR_MeleeComponent melee = SCR_MeleeComponent.Cast(entity.FindComponent(SCR_MeleeComponent));
		if (melee)
			melee.GetOnMeleePerformed().Insert(MeleeContact);

		ReleaseInventory(playerId);
		TLP_GunGameInventory kit = new TLP_GunGameInventory();
		m_mInventories.Set(playerId, kit);
		kit.Bind(entity);
		kit.Issue(m_Arsenal, player.m_iStage);
		player.m_iOutsideUntil = 0;
		m_Scores.Invalidate();
		if (m_Round.m_ePhase == TLP_GunGamePhase.LIVE)
			player.m_iProtectedUntil = Now() + TLP_GunGameRound.PROTECTION_MS;

		SetDamage(entity, false);
		LockControls(entity, m_Round.m_ePhase != TLP_GunGamePhase.LIVE);
		// A native spawn requested before a reset may complete after the arena has changed.
		if (m_bArenaAssigned && !m_bSearching && vector.DistanceXZ(entity.GetOrigin(), m_Arena.m_vCenter) > m_Arena.m_iRadius)
		{
			LockControls(entity, true);
			m_Relocation.Schedule(playerId, entity);
		}

		if (m_bMonitoring || m_bMissionEnded)
			return;

		// Round results stay inside the mission. Only postgame or world shutdown stops the timer.
		SCR_BaseGameMode mode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!mode || mode.GetState() == SCR_EGameModeState.POSTGAME)
			return;

		mode.GetOnGameModeEnd().Insert(OnMissionResult);
		mode.GetOnGameEnd().Insert(StopMonitor);
		GetGame().GetCallqueue().CallLater(Monitor, 200, true);
		m_bMonitoring = true;
		Print("Gun Game monitor started");
	}

	//------------------------------------------------------------------------------------------------
	protected void ParkSpawn(int id)
	{
		// Remain excluded from readiness until a spawn actually succeeds.
		ScheduleSpawn(id, PARK_RETRY_MS);
		m_Parked.Insert(id);
		if (m_bRecoveryUsed || m_bSearching || m_Round.m_ePhase == TLP_GunGamePhase.RESULT)
			return;

		if (m_Joined.Count() - m_Parked.Count() >= TLP_GunGameRound.MIN_PLAYERS || m_Joined.Count() < TLP_GunGameRound.MIN_PLAYERS)
			return;

		// End an unplayable round once. Do not cycle worlds forever if the prefab is broken.
		m_bRecoveryUsed = true;
		m_Round.m_ePhase = TLP_GunGamePhase.WAITING;
		m_Round.m_iDeadline = 0;
		foreach (int connected, int joined : m_Joined)
		{
			IEntity actor = GetGame().GetPlayerManager().GetPlayerControlledEntity(connected);
			SetDamage(actor, false);
			LockControls(actor, true);
		}

		Print("Gun Game restarting unplayable arena after spawn exhaustion", LogLevel.WARNING);
		m_bReady = false;
		m_iSearch = 360;
		ResetRound();
	}

	//------------------------------------------------------------------------------------------------
	//! Replace the unbounded AutoSpawn retry with the same per-player scheduler used by placement.
	override void OnPlayerSpawnFailed_S(int playerId)
	{
		if (CanRequestSpawn_S(playerId))
			RetrySpawnRequest(playerId);
	}

	protected void RetrySpawnRequest(int playerId)
	{
		if (!m_Joined.Contains(playerId) || m_mTickets.Contains(playerId))
			return;

		if (m_Parked.Contains(playerId))
		{
			ScheduleSpawn(playerId, PARK_RETRY_MS);
			return;
		}

		int attempts = m_mAttempts.Get(playerId) + 1;
		m_mAttempts.Set(playerId, attempts);
		if (attempts >= SPAWN_ATTEMPTS)
		{
			ParkSpawn(playerId);
			PrintFormat("Gun Game spawn request exhausted player=%1", playerId, level: LogLevel.ERROR);
			return;
		}

		ScheduleSpawn(playerId, 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void ScheduleSpawn(int id, int delay)
	{
		m_iTicket++;
		m_mTickets.Set(id, m_iTicket);
		GetGame().GetCallqueue().CallLater(ResumeSpawn, delay, false, id, m_iTicket);
	}

	//------------------------------------------------------------------------------------------------
	protected void ResumeSpawn(int id, int ticket)
	{
		if (m_mTickets.Get(id) != ticket)
			return;

		m_mTickets.Remove(id);
		TrySpawnPlayer(id);
	}

	//------------------------------------------------------------------------------------------------
	override protected void DoSpawn_S(int playerId)
	{
		if (!m_Parked.Contains(playerId))
			TrySpawnPlayer(playerId);
	}

	protected void TrySpawnPlayer(int playerId)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		if (!players.IsPlayerConnected(playerId) || m_mTickets.Contains(playerId))
			return;

		IEntity actor = players.GetPlayerControlledEntity(playerId);
		if (actor && SCR_AIDamageHandling.IsAlive(actor) && !m_mDue.Contains(playerId))
			return;

		if (m_bSearchFailed)
		{
			m_Parked.Insert(playerId);
			return;
		}

		if (!m_bArenaAssigned && !m_bSearching)
		{
			array<int> initial = {};
			players.GetPlayers(initial);
			m_Arena.m_iRadius = TLP_GunGameArena.RadiusForPlayers(initial.Count());
			m_bUrban = Math.RandomInt(0, 10) < 7;
			m_bSearching = true;
			FindArena();
			if (m_bSearchFailed)
			{
				m_Parked.Insert(playerId);
				return;
			}
		}

		int delay = m_mDue.Get(playerId) - Now();
		if (delay > 0 || m_bSearching || m_Round.m_ePhase == TLP_GunGamePhase.RESULT)
		{
			ScheduleSpawn(playerId, Math.Max(delay, 250));
			return;
		}

		array<int> ids = {};
		array<IEntity> opponents = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			IEntity other = players.GetPlayerControlledEntity(id);
			if (other && id != playerId)
				opponents.Insert(other);
		}

		vector position;
		int attempts = m_mAttempts.Get(playerId);
		if (!m_Arena.PickSpawn(GetGame().GetWorld(), opponents, position, attempts >= 8))
		{
			if (m_Parked.Contains(playerId))
			{
				ScheduleSpawn(playerId, PARK_RETRY_MS);
				return;
			}

			if (attempts >= SPAWN_ATTEMPTS - 1)
			{
				ParkSpawn(playerId);
				PrintFormat("Gun Game safe spawn exhausted player=%1, retrying individually", playerId, level: LogLevel.ERROR);
				return;
			}

			m_mAttempts.Set(playerId, attempts + 1);
			ScheduleSpawn(playerId, 250);
			return;
		}

		SCR_FreeSpawnData data = new SCR_FreeSpawnData("{40D56C7051AC736A}worlds/TheLocalPub/GunGame_Eden/Prefabs/GG_Player.et", position);
		SCR_RespawnComponent respawn = GetPlayerRespawnComponent_S(playerId);
		// A locked request can return false without invoking the failure callback.
		if (!respawn || !respawn.RequestSpawn(data))
			RetrySpawnRequest(playerId);
	}
}
