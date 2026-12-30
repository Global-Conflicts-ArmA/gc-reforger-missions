// Keeps a destination until the owning client confirms its position or the character is replaced.
class TLP_GunGameRelocation
{
	// Process a single destination search per callback, including retries.
	protected static const int PICK_INTERVAL_MS = 50;
	protected ref array<ref Tuple3<int, IEntity, int>> m_Pending = {};
	protected ref map<int, vector> m_mMoving = new map<int, vector>();
	protected TLP_GunGameSpawnLogic m_Owner;
	protected TLP_GunGameArena m_Arena;
	protected TLP_GunGameRound m_Round;

	void Bind(TLP_GunGameSpawnLogic owner, TLP_GunGameArena arena, TLP_GunGameRound round)
	{
		m_Owner = owner;
		m_Arena = arena;
		m_Round = round;
	}

	void Clear()
	{
		GetGame().GetCallqueue().Remove(ProcessNext);
		GetGame().GetCallqueue().Remove(QueueRetry);
		m_Pending.Clear();
		m_mMoving.Clear();
	}

	void Forget(int id)
	{
		m_mMoving.Remove(id);
	}

	bool IsMoving(int id)
	{
		return m_mMoving.Contains(id);
	}

	bool IsEmpty()
	{
		return m_mMoving.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	void Schedule(int id, IEntity actor)
	{
		m_mMoving.Set(id, vector.Zero);
		QueueRetry(id, actor, m_Round.m_iRound, 0);
	}

	protected void QueueRetry(int id, IEntity actor, int round, int attempt)
	{
		if (!m_Owner || round != m_Round.m_iRound || !m_mMoving.Contains(id))
			return;

		m_Pending.Insert(new Tuple3<int, IEntity, int>(id, actor, attempt));
		if (m_Pending.Count() == 1)
			GetGame().GetCallqueue().CallLater(ProcessNext, PICK_INTERVAL_MS);
	}

	protected void ProcessNext()
	{
		Tuple3<int, IEntity, int> next = m_Pending[0];
		m_Pending.RemoveOrdered(0);
		if (!m_Pending.IsEmpty())
			GetGame().GetCallqueue().CallLater(ProcessNext, PICK_INTERVAL_MS);

		RetryRelocation(next.param1, next.param2, m_Round.m_iRound, next.param3);
	}

	//------------------------------------------------------------------------------------------------
	void Relocate()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			IEntity actor = players.GetPlayerControlledEntity(id);
			if (!actor || m_Owner.RespawnPending(id) || !SCR_AIDamageHandling.IsAlive(actor))
				continue;

			Schedule(id, actor);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveSurvivor(int id, IEntity actor, vector position)
	{
		m_Owner.UpdateHitRound(id);

		m_mMoving.Set(id, position);
		CheckArrival(id, actor, m_Round.m_iRound, 0);
		m_Owner.ResetSurvivor(actor);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckArrival(int id, IEntity actor, int round, int attempt)
	{
		if (!m_Owner || round != m_Round.m_iRound || !m_mMoving.Contains(id))
			return;

		if (!actor || GetGame().GetPlayerManager().GetPlayerControlledEntity(id) != actor || m_Owner.RespawnPending(id))
		{
			m_mMoving.Remove(id);
			return;
		}

		vector position = m_mMoving.Get(id);
		if (vector.Distance(actor.GetOrigin(), position) < 3)
		{
			m_mMoving.Remove(id);
			m_Owner.OnArenaArrival(id, actor);

			return;
		}

		if (attempt >= 5)
		{
			m_mMoving.Remove(id);
			PrintFormat("Gun Game relocation failed player=%1 round=%2, replacing character", id, round, level: LogLevel.WARNING);
			SCR_EntityHelper.DeleteEntityAndChildren(actor);
			return;
		}

		TLP_GunGameDamageManagerComponent pool = TLP_GunGameDamageManagerComponent.Cast(actor.FindComponent(TLP_GunGameDamageManagerComponent));
		if (pool)
			pool.MoveToArena(position);

		GetGame().GetCallqueue().CallLater(CheckArrival, 750, false, id, actor, round, attempt + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void RetryRelocation(int id, IEntity actor, int round, int attempt)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		if (!m_Owner || m_Round.m_iRound != round || !m_mMoving.Contains(id))
			return;

		if (!actor || players.GetPlayerControlledEntity(id) != actor || m_Owner.RespawnPending(id) || !SCR_AIDamageHandling.IsAlive(actor))
		{
			m_mMoving.Remove(id);
			return;
		}

		array<IEntity> occupied = {};
		array<int> connected = {};
		players.GetPlayers(connected);
		foreach (int otherId : connected)
		{
			IEntity other = players.GetPlayerControlledEntity(otherId);
			if (otherId != id && other && vector.DistanceXZ(other.GetOrigin(), m_Arena.m_vCenter) <= m_Arena.m_iRadius + 10)
				occupied.Insert(other);
		}

		vector position;
		if (!m_Arena.PickSpawn(GetGame().GetWorld(), occupied, position))
		{
			if (attempt >= 15)
			{
				m_mMoving.Remove(id);
				PrintFormat("Gun Game no relocation point player=%1 round=%2, replacing character", id, round, level: LogLevel.WARNING);
				SCR_EntityHelper.DeleteEntityAndChildren(actor);
				return;
			}

			GetGame().GetCallqueue().CallLater(QueueRetry, 200, false, id, actor, round, attempt + 1);
			return;
		}

		MoveSurvivor(id, actor, position);
	}
}
