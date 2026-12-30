// Entry widgets are created lazily and reused while scrolling.
class TLP_GunGameBoardRow
{
	Widget Root;
	Widget Edge;
	TextWidget PlayerName;
	TextWidget Wins;
	TextWidget Weapon;
	TextWidget Ping;

	bool Bind(Widget row)
	{
		if (!row)
			return false;

		Root = row;
		Edge = row.FindAnyWidget("Edge");
		PlayerName = TextWidget.Cast(row.FindAnyWidget("PLAYER"));
		Wins = TextWidget.Cast(row.FindAnyWidget("WINS"));
		Weapon = TextWidget.Cast(row.FindAnyWidget("WEAPON"));
		Ping = TextWidget.Cast(row.FindAnyWidget("PING"));
		return Edge && PlayerName && Wins && Weapon && Ping;
	}
}

//! The local HUD consumes the same server row as the leaderboard.
class TLP_GunGameLeaderboard
{
	int m_iStage;
	int m_iWarning;
	int m_iGuideDeadline;
	int m_iRespawn;

	protected static const int PAGE_SIZE = 10;
	protected ref array<ref array<string>> m_Entries = {};
	protected ref TLP_GunGameScrollRail m_Rail = new TLP_GunGameScrollRail();
	protected int m_iFirst;
	protected int m_iRank;
	protected Widget m_Stage;
	protected Widget m_Final;
	protected TextWidget m_Progress;
	protected TextWidget m_RoundLabel;
	protected Widget m_Board;
	protected ref array<ref TLP_GunGameBoardRow> m_aRows = {};
	protected TLP_GunGameArsenal m_Kit;
	protected string m_sPrevious;
	protected int m_iShownRound;
	protected int m_iLocal;
	protected float m_fNames;

	//------------------------------------------------------------------------------------------------
	void Bind(Widget root, TLP_GunGameArsenal kit)
	{
		m_Kit = kit;
		m_sPrevious = "";
		m_aRows.Clear();
		m_Stage = root.FindAnyWidget("Stage");
		if (m_Stage)
		{
			m_Final = m_Stage.FindAnyWidget("Final");
			m_Progress = TextWidget.Cast(m_Stage.FindAnyWidget("Progress"));
		}
		if (!m_Stage || !m_Progress || !m_Final)
		{
			Print("Gun Game HUD: check Stage, Progress and Final.", LogLevel.WARNING);
			if (m_Stage && !m_Progress)
				m_Stage.SetVisible(false);
		}

		m_Board = root.FindAnyWidget("Board");
		if (!m_Board)
		{
			Print("Gun Game HUD: missing Board.", LogLevel.WARNING);
			return;
		}

		m_RoundLabel = TextWidget.Cast(m_Board.FindAnyWidget("Round"));
		m_Rail.Rail = CanvasWidget.Cast(m_Board.FindAnyWidget("BoardRail"));
		if (!m_RoundLabel || !m_Rail.Rail)
			Print("Gun Game HUD: check Round and BoardRail.", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	bool Refresh(string scores, int roundNumber)
	{
		bool newRound = m_iShownRound != roundNumber;
		int id = GetGame().GetPlayerController().GetPlayerId();
		if (m_sPrevious != scores || id != m_iLocal || m_iShownRound != roundNumber)
		{
			m_iLocal = id;
			m_iShownRound = roundNumber;
			m_sPrevious = scores;
			ReadScores();
			m_fNames = 0;
		}
		return newRound;
	}

	//------------------------------------------------------------------------------------------------
	void UpdateVisibility(InputManager input, bool eligible, float timeSlice)
	{
		if (!m_Board)
			return;

		if (eligible)
			input.ActivateAction("Inventory_WeaponSwitching");

		bool show = eligible && input.GetActionValue("Inventory_WeaponSwitching") > 0;
		bool opening = show && !m_Board.IsVisible();
		m_Board.SetVisible(show);
		if (!show)
			return;

		int last = Math.Max(0, m_Entries.Count() - PAGE_SIZE);
		int first = m_iFirst;
		if (opening)
			first = m_iRank - PAGE_SIZE / 2;

		input.ActivateAction("MouseWheel");
		float wheel = input.GetActionValue("MouseWheel");
		if (wheel != 0)
		{
			if (wheel > 0)
				first--;
			else
				first++;

			input.ResetAction("CharacterSwitchWeapon");
			input.ResetAction("WeaponOpticsZoomIn");
			input.ResetAction("WeaponOpticsZoomOut");
			input.ResetAction("CharacterSpeedAnalog");
			input.ResetAction("CharacterStanceAnalog");
			input.ResetAction("SelectAction");
			input.ResetAction("MouseWheel");
		}

		first = Math.ClampInt(first, 0, last);
		m_fNames -= timeSlice;
		if (opening || first != m_iFirst || m_fNames <= 0)
		{
			m_iFirst = first;
			UpdateRows();
			m_fNames = 1;
		}

		if (!m_Board || !m_Rail.Rail)
			return;

		m_Rail.Rail.SetVisible(last > 0);
		if (last > 0)
		{
			float width, height;
			m_Rail.Rail.GetScreenSize(width, height);
			m_Rail.Draw(m_iFirst * 1.0 / last, width, height, width / 4);
		}
	}

	// Parse every score for the local HUD, even when the board is closed.
	protected void ReadScores()
	{
		m_Entries.Clear();
		m_iRank = 0;
		array<string> entries = {};
		m_sPrevious.Split(";", entries, false);
		m_iWarning = 0;
		m_iRespawn = 0;
		m_iGuideDeadline = 0;
		foreach (string entry : entries)
		{
			array<string> values = {};
			entry.Split(",", values, false);
			if (values.Count() != 7)
				continue;

			int id = values[0].ToInt();
			int stage = values[2].ToInt();
			if (!m_Kit.m_aStages.IsIndexValid(stage))
				continue;

			bool local = id == m_iLocal;
			if (local)
			{
				m_iRank = m_Entries.Count();
				m_iStage = stage;
				m_iWarning = values[4].ToInt();
				m_iRespawn = values[5].ToInt();
				m_iGuideDeadline = values[6].ToInt();
			}

			m_Entries.Insert(values);
		}

		if (!m_Stage || !m_Progress)
			return;

		int total = m_Kit.m_aStages.Count();
		bool finalStage = m_iStage == total - 1;
		m_Stage.SetVisible(m_Entries.Count() > 0);
		FrameSlot.SetSize(m_Stage, 150, 60 + 42 * finalStage);
		m_Progress.SetText(string.Format("%1 / %2", m_iStage + 1, total));
		if (m_Final)
			m_Final.SetVisible(finalStage);
	}

	protected void UpdateRows()
	{
		int count = 0;
		int end = Math.Min(m_iFirst + PAGE_SIZE, m_Entries.Count());
		for (int index = m_iFirst; index < end; index++)
		{
			array<string> values = m_Entries[index];
			int id = values[0].ToInt();
			int stage = values[2].ToInt();
			bool local = id == m_iLocal;
			if (count >= m_aRows.Count())
			{
				Widget created = GetGame().GetWorkspace().CreateWidgets("{F3B6DA7A87BB6620}worlds/TheLocalPub/GunGame_Eden/UI/GG_Entry.layout", m_Board);
				TLP_GunGameBoardRow entry = new TLP_GunGameBoardRow();
				if (!entry.Bind(created))
				{
					Print("Gun Game HUD: invalid GG_Entry layout. Board disabled.", LogLevel.WARNING);
					m_Board.SetVisible(false);
					m_Board = null;
					return;
				}

				FrameSlot.SetPos(created, 0, 104 + count * 27);
				m_aRows.Insert(entry);
			}

			TLP_GunGameBoardRow row = m_aRows[count++];
			row.Root.SetVisible(true);
			row.Edge.SetVisible(local);
			row.PlayerName.SetText(GetGame().GetPlayerManager().GetPlayerName(id));
			row.PlayerName.ElideText(1, GetGame().GetWorkspace().DPIScale(340));
			row.Wins.SetText(values[1]);
			row.Weapon.SetText(m_Kit.m_aStages[stage].m_sLabel);
			row.Ping.SetText(values[3] + " ms");
		}

		for (int i = count; i < m_aRows.Count(); i++)
			m_aRows[i].Root.SetVisible(false);

		int height = 128 + count * 27;
		FrameSlot.SetSize(m_Board, 924, height);
		FrameSlot.SetPos(m_Board, -462, -height * 0.5);
		string players = m_Entries.Count().ToString();
		ServerInfo info = GetGame().GetServerInfo();
		if (info && info.GetPlayerLimit() >= m_Entries.Count() && info.GetPlayerLimit() > 0)
			players += "/" + info.GetPlayerLimit().ToString();
		if (m_RoundLabel)
			m_RoundLabel.SetText(string.Format("PLAYERS  %1     ROUND  %2", players, m_iShownRound));
	}
}

// Server-side ranking and serialization for the replicated HUD.
class TLP_GunGameScores
{
	protected int m_iNextPing;
	protected int m_iNextUpdate;
	protected int m_iCount;
	protected string m_sRows;
	protected ref array<TLP_GunGameVisit> m_Readers = {};
	protected static const int PING_INTERVAL_MS = 5000;
	protected ref map<int, int> m_mPing = new map<int, int>();

	void Invalidate()
	{
		m_iNextUpdate = 0;
	}

	void Forget(int id)
	{
		m_mPing.Remove(id);
		Invalidate();
	}

	//------------------------------------------------------------------------------------------------
	//! Wake on the next visible second, even if several timers start between ticks.
	protected int SecondsLeft(int deadline, int now)
	{
		if (deadline <= now)
			return 0;

		int seconds = Math.Ceil((deadline - now) * 0.001);
		m_iNextUpdate = Math.Min(m_iNextUpdate, deadline - (seconds - 1) * 1000);
		return seconds;
	}

	//------------------------------------------------------------------------------------------------
	protected bool GuideClosed()
	{
		foreach (TLP_GunGameVisit reader : m_Readers)
		{
			if (!reader || !reader.Reading())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	string GetRows(array<int> ids, TLP_GunGameRound round, map<int, int> due, map<int, ref TLP_GunGameVisit> visits, int now)
	{
		if (now < m_iNextUpdate && ids.Count() == m_iCount && !GuideClosed())
			return m_sRows;

		bool samplePing = now >= m_iNextPing;
		if (samplePing)
			m_iNextPing = now + PING_INTERVAL_MS;

		m_iNextUpdate = m_iNextPing;
		m_iCount = ids.Count();
		m_Readers.Clear();
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> rank = {};
		array<string> rows = {};
		foreach (int id : ids)
		{
			TLP_GunGamePlayer player = round.Register(TLP_GunGameRound.PlayerKey(id));
			if (samplePing)
			{
				PlayerController controller = players.GetPlayerController(id);
				if (controller)
				{
					RplConnectionStats stats = Replication.GetConnectionStats(controller.GetRplIdentity());
					if (stats)
						m_mPing.Set(id, Math.Round(stats.GetRoundTripTimeInMs()));
				}
			}

			int outside = SecondsLeft(player.m_iOutsideUntil, now);
			int respawn = SecondsLeft(due.Get(id), now);
			int score = player.m_iWins * 100 + player.m_iStage;
			int at = 0;
			while (at < rank.Count() && rank[at] >= score)
				at++;

			rank.InsertAt(score, at);
			int welcome;
			TLP_GunGameVisit reader = visits.Get(id);
			if (reader && reader.Reading())
			{
				m_Readers.Insert(reader);
				welcome = reader.Deadline();
			}
			rows.InsertAt(string.Format("%1,%2,%3,%4,%5,%6,%7", id, player.m_iWins, player.m_iStage, m_mPing.Get(id), outside, respawn, welcome), at);
		}

		m_sRows = string.Join(";", rows, true);
		return m_sRows;
	}
}
