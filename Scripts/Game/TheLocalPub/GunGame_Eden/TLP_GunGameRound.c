// Matches the four Kill rows in GG_HUD.layout.
const int TLP_GUNGAME_FEED_LIMIT = 4;

enum TLP_GunGamePhase
{
	WAITING,
	COUNTDOWN,
	LIVE,
	RESULT
}

class TLP_GunGamePlayer
{
	int m_iStage;
	int m_iWins;
	int m_iBuckshotStage = -1;
	int m_iBuckshotTime;
	int m_iLaunchStage = -1;
	int m_iLaunchTime;
	int m_iOutsideUntil;
	int m_iProtectedUntil;
}

class TLP_GunGameRound
{
	static const int MIN_PLAYERS = 2;
	static const int JOIN_DELAY_MS = 5000;
	static const int COUNTDOWN_SECONDS = 10;
	static const int RESULT_MS = 8000;
	static const int RESPAWN_MS = 5000;
	static const int PROTECTION_MS = 2000;
	static const int GUIDE_MS = 30000;
	static const int FEED_MS = 6000;
	static const int FINAL_ALERT_MS = 3000;

	ref map<string, ref TLP_GunGamePlayer> m_mPlayers = new map<string, ref TLP_GunGamePlayer>();
	TLP_GunGamePhase m_ePhase;
	int m_iRound;
	int m_iDeadline;
	int m_iConnected;
	string m_sWinner;
	int m_iFeedSerial;
	ref array<string> m_Feed = {};
	ref array<int> m_Expiry = {};
	string m_sAlert;
	protected int m_iAlertUntil;
	protected ref array<string> m_aPendingAlerts = {};

	//------------------------------------------------------------------------------------------------
	void AddKill(string killer, string victim, string weapon, int now)
	{
		m_iFeedSerial++;
		m_Feed.InsertAt(string.Format("%1   [%2]   %3", killer, weapon, victim), 0);
		m_Expiry.InsertAt(now + FEED_MS, 0);
		if (m_Feed.Count() > TLP_GUNGAME_FEED_LIMIT)
		{
			m_Feed.Remove(TLP_GUNGAME_FEED_LIMIT);
			m_Expiry.Remove(TLP_GUNGAME_FEED_LIMIT);
		}
	}

	//------------------------------------------------------------------------------------------------
	void Expire(int now)
	{
		while (!m_Expiry.IsEmpty() && m_Expiry[m_Expiry.Count() - 1] <= now)
		{
			m_Expiry.Remove(m_Expiry.Count() - 1);
			m_Feed.Remove(m_Feed.Count() - 1);
		}

		if (m_ePhase != TLP_GunGamePhase.LIVE || now < m_iAlertUntil)
			return;

		if (m_aPendingAlerts.IsEmpty())
		{
			m_sAlert = "";
			return;
		}

		m_sAlert = m_aPendingAlerts[0];
		m_aPendingAlerts.RemoveOrdered(0);
		m_iAlertUntil = now + FINAL_ALERT_MS;
	}

	//------------------------------------------------------------------------------------------------
	TLP_GunGamePlayer Register(string uid)
	{
		TLP_GunGamePlayer player = m_mPlayers.Get(uid);
		if (!player)
		{
			player = new TLP_GunGamePlayer();
			m_mPlayers.Set(uid, player);
		}

		return player;
	}

	//------------------------------------------------------------------------------------------------
	void Begin(int now)
	{
		m_ePhase = TLP_GunGamePhase.COUNTDOWN;
		m_iDeadline = now + COUNTDOWN_SECONDS * 1000;
	}

	//------------------------------------------------------------------------------------------------
	void Prepare()
	{
		m_sWinner = "";
		m_iRound++;
		m_ePhase = TLP_GunGamePhase.WAITING;
		m_iDeadline = 0;
		m_sAlert = "";
		m_iAlertUntil = 0;
		m_aPendingAlerts.Clear();
		m_Feed.Clear();
		m_Expiry.Clear();

		foreach (string uid, TLP_GunGamePlayer player : m_mPlayers)
		{
			player.m_iStage = 0;
			player.m_iBuckshotStage = -1;
			player.m_iLaunchStage = -1;
			player.m_iOutsideUntil = 0;
			player.m_iProtectedUntil = 0;
		}
	}

	//------------------------------------------------------------------------------------------------
	void StartCombat(int now)
	{
		if (m_ePhase != TLP_GunGamePhase.COUNTDOWN || now < m_iDeadline)
			return;

		m_ePhase = TLP_GunGamePhase.LIVE;
		m_iDeadline = 0;
	}

	//------------------------------------------------------------------------------------------------
	bool Score(string killer, string victim, int firedStage, int finalStage, bool bayonet, int now)
	{
		if (m_ePhase != TLP_GunGamePhase.LIVE || killer == victim || !m_mPlayers.Contains(victim))
			return false;

		TLP_GunGamePlayer player = m_mPlayers.Get(killer);
		if (!player || player.m_iStage != firedStage || bayonet != (firedStage == finalStage))
			return false;

		if (firedStage < finalStage)
			player.m_iStage++;
		else
		{
			player.m_iWins++;

			m_ePhase = TLP_GunGamePhase.RESULT;
			m_iDeadline = now + RESULT_MS;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	static string PlayerKey(int id)
	{
		string uid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(id);
		if (uid.IsEmpty() || uid == "00000000-0000-0000-0000-000000000000")
			return "session-" + id.ToString();

		return uid;
	}

	//------------------------------------------------------------------------------------------------
	TLP_GunGamePlayer Award(int id, int victim, TLP_GunGameHit hit, TLP_GunGameArsenal arsenal, int now)
	{
		string key = PlayerKey(id);
		TLP_GunGamePlayer player = Register(key);
		int last = arsenal.m_aStages.Count() - 1;
		int stage = hit.ResolveStage(player, arsenal, last);

		PlayerManager players = GetGame().GetPlayerManager();
		if (id != victim && m_ePhase == TLP_GunGamePhase.LIVE && arsenal.m_aStages.IsIndexValid(stage))
			AddKill(players.GetPlayerName(id), players.GetPlayerName(victim), arsenal.m_aStages[stage].m_sLabel, now);

		if (!Score(key, PlayerKey(victim), stage, last, hit.m_bBayonet, now))
			return null;

		if (player.m_iStage == last && stage != last)
			m_aPendingAlerts.Insert(players.GetPlayerName(id) + " has reached the final weapon!");

		if (m_ePhase == TLP_GunGamePhase.RESULT)
			m_sWinner = players.GetPlayerName(id);

		return player;
	}
}
