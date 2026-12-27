//! Living war: wakes the groups near players as real soldiers and hands them back to the map once the players are gone.
//! Runs on the server only.
class WADE_LW_Handover
{
	protected static const float BEAT = 1; // Seconds between two looks around
	protected static const float LEAVE = 1.2; // Nearness beyond which players count as gone
	protected static const float LINGER = 120; // Seconds without players before a group goes back to the map
	protected static const float DRAWN = 2; // Nearness up to which a group joins a fight close to players
	protected static const float ARMY_LAST = 1.5; // Friends far away give way to enemies
	protected static const int MOST_NEW = 3; // Groups that may start to appear per look
	protected static const int RUSH = 10; // Men waiting before two appear at once

	protected int m_iMost;
	protected WADE_LW_War m_War;
	protected ref WADE_LW_Observers m_Observers = new WADE_LW_Observers();
	protected ref array<ref WADE_LW_Squad> m_aSquads = {};
	protected float m_fSinceBeat;
	protected int m_iTurn;

	//------------------------------------------------------------------------------------------------
	//! \param[in] most Real soldiers allowed at the same time
	void WADE_LW_Handover(int most)
	{
		m_iMost = most;
	}

	//------------------------------------------------------------------------------------------------
	//! Begins with a war, or goes over to another one. Whatever was in the world for the last one disappears.
	void Follow(WADE_LW_War war)
	{
		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			squad.Vanish();
		}

		m_aSquads.Clear();
		m_War = war;
	}

	//------------------------------------------------------------------------------------------------
	//! The army and its allies don't shoot at each other.
	static void MakeFriends(FactionKey army, notnull array<FactionKey> friends)
	{
		SCR_FactionManager manager = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (!manager)
			return;

		SCR_Faction faction = SCR_Faction.Cast(manager.GetFactionByKey(army));
		foreach (FactionKey key : friends)
		{
			SCR_Faction friend = SCR_Faction.Cast(manager.GetFactionByKey(key));
			if (faction && friend)
				manager.SetFactionsFriendly(faction, friend);
			else
				PrintFormat("WADE_LW | No faction %1 or %2 to make friends", army, key, level: LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	int CountSoldiers()
	{
		int men = 0;
		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			men += squad.CountSoldiers();
		}

		return men;
	}

	//------------------------------------------------------------------------------------------------
	//! Call before the war is saved.
	void CountAmmo()
	{
		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			squad.CountAmmo();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Call several times a second.
	void Update(float seconds)
	{
		if (!m_War || m_iMost <= 0)
			return;

		SpawnWaiting();
		m_fSinceBeat += seconds;
		if (m_fSinceBeat < BEAT)
			return;

		m_Observers.Update(m_fSinceBeat);
		RunSquads(m_fSinceBeat);
		WakeGroups();
		m_fSinceBeat = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! One man at a time, so the server never has to make a whole squad at once. Squads take turns.
	protected void SpawnWaiting()
	{
		int waiting = 0;
		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			waiting += squad.CountMissing();
		}

		int wanted = 1;
		if (waiting > RUSH)
			wanted = 2;

		int count = m_aSquads.Count();
		for (int i = 0; i < count && wanted > 0; i++)
		{
			m_iTurn += 1;
			if (m_aSquads[m_iTurn % count].SpawnNext())
				wanted -= 1;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RunSquads(float seconds)
	{
		for (int i = m_aSquads.Count() - 1; i >= 0; i--)
		{
			WADE_LW_Squad squad = m_aSquads[i];
			float need = GetNeed(squad.GetGroup());
			if (!squad.IsReady())
			{
				if (need > 1 || !squad.GetGroup().IsAlive())
					Dismiss(i);
				else
					squad.Prepare();

				continue;
			}

			if (!squad.Update(seconds) || squad.CountFar(seconds, need > LEAVE) >= LINGER)
				Dismiss(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Dismiss(int index)
	{
		m_aSquads[index].Remove();
		m_aSquads.Remove(index);
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_LW_Squad FindSquad(WADE_LW_Group group)
	{
		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			if (squad.GetGroup() == group)
				return squad;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! How near players are to a group. Somebody who can reach into a fight close to players counts as near as well.
	protected float GetNeed(WADE_LW_Group group)
	{
		float need = m_Observers.GetNearness(group.m_fX, group.m_fZ);
		if (need < 1 || need > DRAWN)
			return need;

		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			WADE_LW_Group other = squad.GetGroup();
			if (other.m_iSide == group.m_iSide || !squad.IsReady())
				continue;

			if (WADE_LW_War.Distance(group.m_fX, group.m_fZ, other.m_fX, other.m_fZ) > WADE_LW_Settings.SIGHT)
				continue;

			if (m_Observers.GetNearness(other.m_fX, other.m_fZ) < 1)
				return 0.99;
		}

		return need;
	}

	//------------------------------------------------------------------------------------------------
	//! Nearest groups first, until the limit is reached. The others stay on the map.
	protected void WakeGroups()
	{
		array<int> ids = {};
		array<float> needs = {};
		foreach (WADE_LW_Group group : m_War.m_aGroups)
		{
			if (!group.IsAlive() || FindSquad(group))
				continue;

			float need = GetNeed(group);
			if (need >= 1)
				continue;

			if (group.m_iSide == WADE_LW_ESide.ARMY)
				need = need * ARMY_LAST;

			int at = 0;
			while (at < needs.Count() && needs[at] <= need)
			{
				at += 1;
			}

			ids.InsertAt(group.m_iId, at);
			needs.InsertAt(need, at);
		}

		int count = Math.Min(ids.Count(), MOST_NEW);
		for (int i = 0; i < count; i++)
		{
			WADE_LW_Group next = m_War.m_aGroups[ids[i]];
			if (!MakeRoom(next.m_iMen))
				return;

			m_aSquads.Insert(new WADE_LW_Squad(m_War, next, m_Observers));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Men who are in the world or about to appear.
	protected int CountPlanned()
	{
		int men = 0;
		foreach (WADE_LW_Squad squad : m_aSquads)
		{
			men += Math.Max(squad.GetGroup().m_iMen, squad.CountSoldiers());
		}

		return men;
	}

	//------------------------------------------------------------------------------------------------
	//! If the limit is reached, groups that players have already left behind go back to the map early, farthest first.
	protected bool MakeRoom(int men)
	{
		while (CountPlanned() + men > m_iMost)
		{
			int farthest = -1;
			float most = 1;
			foreach (int index, WADE_LW_Squad squad : m_aSquads)
			{
				float need = GetNeed(squad.GetGroup());
				if (need <= most || squad.IsFighting())
					continue;

				farthest = index;
				most = need;
			}

			if (farthest < 0)
				return false;

			Dismiss(farthest);
		}

		return true;
	}
}
