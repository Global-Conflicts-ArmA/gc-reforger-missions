//! Server-only arbitration. Lobby supplies living characters, phase time, capture
//! memory, replicated briefing pages and the standard end countdown.
class GC_WookieeMatch
{
	protected GC_LobbyManager m_Lobby;
	protected GC_WookieeDeployment m_Plan;
	protected ref GC_AreaPopulation m_Population = new GC_AreaPopulation();
	protected ref GC_AreaCaptureOptions m_Timing = new GC_AreaCaptureOptions();
	protected ref array<ref GC_AreaCaptureState> m_aClocks = {};
	protected ref array<string> m_aKeys = {"US", "USSR", "FIA"};
	protected int m_iDeadline;
	protected int m_iLastSample = -1;
	protected int m_iLastOwner = -3;
	protected int m_iLastReport = -30;
	protected bool m_bOpposed;

	//------------------------------------------------------------------------------------------------
	void GC_WookieeMatch(GC_LobbyManager lobby, GC_WookieeDeployment plan)
	{
		m_Lobby = lobby;
		m_Plan = plan;
		m_iDeadline = Proposal(lobby, "round", 60) * 60;
		m_Timing.m_fSeconds = Proposal(lobby, "download", 20) * 60;
		m_Timing.m_iCheckInterval = 1;
		m_Timing.m_iInterruption = 1;
		m_Timing.m_bSkipDiscovery = true;
		m_Timing.m_bStopAfterFirstChange = true;
		for (int i; i < 3; i++)
			m_aClocks.Insert(new GC_AreaCaptureState());
	}

	//------------------------------------------------------------------------------------------------
	static int Proposal(GC_LobbyManager lobby, string key, int fallback)
	{
		array<string> sides = {"US", "USSR", "FIA"};
		array<int> votes = {};
		foreach (string side : sides)
		{
			GC_LobbyParameterValue value = lobby.GC_ReadParameter(side, key);
			if (!value)
				return fallback;
			votes.Insert(value.GetIntValue());
		}
		votes.Sort();
		return votes[1];
	}

	//------------------------------------------------------------------------------------------------
	protected int Score(int side)
	{
		if (m_aClocks[side].IsCaptured())
			return Math.Round(m_Timing.m_fSeconds);
		return Math.Floor(m_aClocks[side].GetProgress());
	}

	//------------------------------------------------------------------------------------------------
	protected string Clock(int seconds)
	{
		return string.Format("%1:%2", seconds / 60, (seconds % 60).ToString(2));
	}

	//------------------------------------------------------------------------------------------------
	protected string Scores()
	{
		return string.Format("US %1   |   USSR %2   |   FIA %3   |   Goal %4", Clock(Score(0)), Clock(Score(1)), Clock(Score(2)), Clock(Math.Round(m_Timing.m_fSeconds)));
	}

	//------------------------------------------------------------------------------------------------
	protected int Leader()
	{
		int best = -1;
		int winner = -1;
		for (int i; i < 3; i++)
		{
			int score = Score(i);
			if (score > best)
			{
				winner = i;
				best = score;
			}
			else if (score == best)
				winner = -1;
		}
		return winner;
	}

	//------------------------------------------------------------------------------------------------
	bool Update()
	{
		int now = m_Lobby.GetPhaseElapsedSeconds();
		if (now <= m_iLastSample)
			return false;
		m_Population.Sample(m_Lobby, false);
		if (!m_Population.IsAvailable())
			return false;

		m_iLastSample = now;
		set<int> alive = new set<int>();
		set<int> inside = new set<int>();
		foreach (GC_AreaCharacter entry : m_Population.m_aCharacters)
		{
			int side = GC_WookieeSchoolComponent.SideIndex(entry.m_sFaction);
			if (side < 0)
				continue;
			alive.Insert(side);
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entry.m_Entity);
			if (character && !character.GetCharacterController().IsUnconscious()
				&& Math2D.IsPointInPolygonXZ(m_Plan.m_aFootprint, entry.m_vPosition))
				inside.Insert(side);
		}
		// Never infer an elimination from an empty server or a solo test start.
		if (alive.Count() >= 2)
			m_bOpposed = true;
		int owner = -1;
		if (inside.Count() == 1)
			owner = inside[0];
		else if (inside.Count() > 1)
			owner = -2;

		for (int index; index < 3; index++)
		{
			m_aClocks[index].Sample(m_Timing, owner == index, Math.Min(now, m_iDeadline));
			if (m_aClocks[index].IsCaptured())
				return End(index, "Download complete.");
		}
		if (m_bOpposed && now >= 5 && alive.Count() < 2)
		{
			if (alive.IsEmpty())
				return End(-1, "All three forces eliminated.");
			return End(alive[0], "Last surviving force.");
		}
		if (now >= m_iDeadline)
		{
			int winner = Leader();
			if (winner < 0)
				return End(-1, "Time expired with a tied lead.");
			return End(winner, "Time expired. Highest download progress wins.");
		}

		if (owner != m_iLastOwner || now >= m_iLastReport + 30)
		{
			string status = "Building empty";
			if (owner == -2)
				status = "Contested";
			else if (owner >= 0)
				status = m_aKeys[owner] + " downloading";
			string report = string.Format("%1   |   %2 remaining\n%3", status, Clock(m_iDeadline - now), Scores());
			m_Lobby.SetBriefing(5, "Intercept", report, null, SCR_EGameModeState.GAME);
			if (owner != m_iLastOwner || owner >= 0)
				Announce(status + "   |   " + Scores());
			m_iLastOwner = owner;
			m_iLastReport = now;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Announce(string message)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			GC_LobbyPlayerController player = GC_LobbyPlayerController.Cast(players.GetPlayerController(id));
			if (player)
				player.GC_SchoolReply(message);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool End(int winner, string reason)
	{
		int result = 3;
		array<string> factions = {};
		if (winner >= 0)
		{
			result = 1;
			factions.Insert(m_aKeys[winner]);
		}
		else
			factions.Copy(m_aKeys);
		ref SCR_GameModeEndData data = GC_MissionResult.Build(result, factions);
		string summary = reason + " " + Scores();
		if (!data || !m_Lobby.EnterPostGame(data, summary))
			return false;
		m_Lobby.SetBriefing(5, "Intercept", summary, null, SCR_EGameModeState.GAME);
		return true;
	}
}
