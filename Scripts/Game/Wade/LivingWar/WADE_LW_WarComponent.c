[ComponentEditorProps(category: "GC Missions/Wade", description: "Living war: runs the war on the server, keeps it in a file between sessions and shows it to admins who type /war.")]
class WADE_LW_WarComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Living war: ties the war to the mission. On the server it loads the last war, catches up with the time the server was
//! off, runs the war for as long as the mission is up, with or without players, and saves it. On an admin's machine it offers the /war command.
class WADE_LW_WarComponent : SCR_BaseGameModeComponent
{
	[Attribute("1", UIWidgets.EditBox, "How many times faster than real time the war runs. 1 for play, more only to watch it.", params: "1 600 1")]
	protected float m_fSpeed;

	[Attribute("100", UIWidgets.EditBox, "Real soldiers allowed at the same time around players. The nearest groups come first, the others stay on the map. 0 keeps the whole war on the map.", params: "0 300 1")]
	protected int m_iMostSoldiers;

	[Attribute("GC_TKA", UIWidgets.EditBox, "Faction of the army's soldiers.")]
	protected FactionKey m_sArmy;

	[Attribute(desc: "Factions the army is friends with, usually those of the players.")]
	protected ref array<FactionKey> m_aArmyFriends;

	protected static const int TICK_MS = 250;
	protected static const int ABSENCE_STEPS = 12; // Steps of the time the server was off worked out per tick
	protected static const int MOST_STEPS = 20; // Steps of a fast war worked out per tick
	protected static const float SAVE_EVERY = 600;
	protected static const float VIEW_EVERY = 5;
	protected static const string COMMAND = "war";

	protected ref WADE_LW_Store m_Store;
	protected ref WADE_LW_War m_War;
	protected ref WADE_LW_Handover m_Handover;
	protected bool m_bCatchingUp;
	protected bool m_bPlaying;
	protected bool m_bEnded;
	protected float m_fBehind;
	protected float m_fSinceSave;
	protected float m_fSinceView;
	//! Admins who have the view open.
	protected ref array<int> m_aViewers = {};
	protected bool m_bCommand;

	//------------------------------------------------------------------------------------------------
	static WADE_LW_WarComponent GetInstance()
	{
		if (!GetGame().GetGameMode())
			return null;

		return WADE_LW_WarComponent.Cast(GetGame().GetGameMode().FindComponent(WADE_LW_WarComponent));
	}

	//------------------------------------------------------------------------------------------------
	WADE_LW_War GetWar()
	{
		return m_War;
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode())
			return;

		if (Replication.IsServer())
		{
			LoadWar();
			GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
		}

		if (RplSession.Mode() != RplMode.Dedicated)
			GetGame().GetCallqueue().CallLater(OfferCommand, 2000, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(Tick);
			GetGame().GetCallqueue().Remove(OfferCommand);
		}

		SCR_ChatPanelManager chat = SCR_ChatPanelManager.GetInstance();
		if (chat && m_bCommand)
			chat.GetCommandInvoker(COMMAND).Remove(OnCommand);

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! The war
	//------------------------------------------------------------------------------------------------
	//! A campaign that somebody has won makes way for a new one. Its last state stays in the backups.
	protected void LoadWar()
	{
		m_Store = new WADE_LW_Store(WADE_LW_TakistanMap.NAME);
		m_War = m_Store.LoadNewest();
		if (m_War && m_War.m_iWinner == WADE_LW_ESide.NONE)
		{
			float absence = System.GetUnixTime() - m_War.m_iSavedAt;
			m_War.BeginAbsence(absence);
			m_bCatchingUp = true;
			return;
		}

		StartCampaign();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartCampaign()
	{
		m_War = WADE_LW_Store.CreateWar();
		m_War.Begin(Math.RandomInt(1, 2000000000));
		m_bCatchingUp = false;
		Print("WADE_LW | A new campaign begins");
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		if (m_bCatchingUp)
		{
			// worked out in small pieces while the players are still in the lobby
			m_bCatchingUp = !m_War.RunAbsence(ABSENCE_STEPS);
			if (!m_bCatchingUp)
				PrintFormat("WADE_LW | Caught up with the time the server was off: start %1, %2", m_War.m_iSession, m_War.GetClock());

			return;
		}

		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || m_bEnded)
			return;

		SCR_EGameModeState phase = manager.GetLobbyPhase();
		if (!m_bPlaying)
		{
			if (phase == SCR_EGameModeState.GAME)
				BeginSession();

			return;
		}

		if (phase != SCR_EGameModeState.GAME)
		{
			EndSession();
			return;
		}

		float seconds = TICK_MS / 1000.0;
		RunWar(seconds * m_fSpeed);
		m_Handover.Update(seconds);
		m_fSinceSave += seconds;
		if (m_fSinceSave >= SAVE_EVERY)
		{
			m_fSinceSave = 0;
			SaveWar();
		}

		m_fSinceView += seconds;
		if (m_fSinceView >= VIEW_EVERY)
		{
			m_fSinceView = 0;
			SendViews();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Nothing is written before the match begins, so a restart in the lobby changes nothing.
	protected void BeginSession()
	{
		m_bPlaying = true;
		// a new campaign replaces the finished one, which stays in the backups
		m_Store.KeepBackup(m_War.m_fTime < 1);
		m_Store.Save(m_War);
		if (m_aArmyFriends)
			WADE_LW_Handover.MakeFriends(m_sArmy, m_aArmyFriends);

		m_Handover = new WADE_LW_Handover(m_iMostSoldiers);
		m_Handover.Follow(m_War);
	}

	//------------------------------------------------------------------------------------------------
	protected bool SaveWar()
	{
		m_Handover.CountAmmo();
		m_Store.KeepBackup();
		return m_Store.Save(m_War);
	}

	//------------------------------------------------------------------------------------------------
	//! Saves what the last player did right away. The server may be off before the next regular save.
	override void OnPlayerDisconnected(int playerId, KickCauseCode cause, int timeout)
	{
		super.OnPlayerDisconnected(playerId, cause, timeout);
		if (!Replication.IsServer() || !m_bPlaying || GetGame().GetPlayerManager().GetPlayerCount() > 1)
			return;

		m_fSinceSave = 0;
		SaveWar();
	}

	//------------------------------------------------------------------------------------------------
	protected void EndSession()
	{
		m_bPlaying = false;
		m_bEnded = true;
		if (SaveWar())
			PrintFormat("WADE_LW | Saved at the end of start %1, %2", m_War.m_iSession, m_War.GetClock());
	}

	//------------------------------------------------------------------------------------------------
	protected void RunWar(float seconds)
	{
		m_fBehind += seconds;
		for (int i = 0; i < MOST_STEPS && m_fBehind >= WADE_LW_Settings.STEP; i++)
		{
			m_War.Step(WADE_LW_Settings.STEP);
			m_fBehind -= WADE_LW_Settings.STEP;
		}

		// a server too slow for the chosen speed simply runs the war slower
		m_fBehind = Math.Min(m_fBehind, WADE_LW_Settings.STEP);
	}

	//------------------------------------------------------------------------------------------------
	//! Admin view, server side
	//------------------------------------------------------------------------------------------------
	//! Runs a /war command. The caller has checked that it comes from an admin. Returns the answer for that admin.
	string RunCommand(int playerId, string text)
	{
		text.TrimInPlace();
		text.ToLower();
		array<string> words = {};
		text.Split(" ", words, true);
		if (words.IsEmpty())
			return ToggleView(playerId);

		if (m_bCatchingUp)
			return "The war is still catching up with the time the server was off. Try again in a moment.";

		string word = words[0];
		string value;
		if (words.Count() > 1)
			value = words[1];

		if (word == "speed" && value.ToInt() >= 1 && value.ToInt() <= 600)
		{
			m_fSpeed = value.ToInt();
			return "The war now runs at " + value.ToInt().ToString() + " times real time.";
		}

		if (!m_bPlaying && (word == "save" || word == "back" || word == "restart"))
			return "This works once the match has begun.";

		if (word == "save")
		{
			m_fSinceSave = 0;
			if (SaveWar())
				return "The war is saved.";

			return "The war could not be saved. The server log says why.";
		}

		if (word == "back" && value == "yes")
		{
			WADE_LW_War older = m_Store.StepBack();
			if (!older)
				return "There is no older war to go back to.";

			m_War = older;
			m_Handover.Follow(m_War);
			m_fBehind = 0;
			SendViews();
			return "The war is back at start " + m_War.m_iSession.ToString() + ", " + m_War.GetClock() + ".";
		}

		if (word == "restart" && value == "yes")
		{
			m_Store.KeepBackup(true);
			StartCampaign();
			m_Handover.Follow(m_War);
			m_fBehind = 0;
			m_Store.Save(m_War);
			SendViews();
			return "A new campaign has begun. Type /war back yes to undo this.";
		}

		return "/war shows or hides the war. Also: /war save, /war speed 1 to 600, /war back yes (back to the last backup, up to six hours ago), /war restart yes (new campaign).";
	}

	//------------------------------------------------------------------------------------------------
	protected string ToggleView(int playerId)
	{
		if (m_aViewers.Contains(playerId))
		{
			m_aViewers.RemoveItem(playerId);
			GC_LobbyPlayerController viewer = GetController(playerId);
			if (viewer)
				viewer.WADE_LW_SendView(null);

			return "The war is hidden again.";
		}

		m_aViewers.Insert(playerId);
		SendViews();
		return "Open the map to watch the war. It gives away every enemy position.";
	}

	//------------------------------------------------------------------------------------------------
	protected GC_LobbyPlayerController GetController(int playerId)
	{
		return GC_LobbyPlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
	}

	//------------------------------------------------------------------------------------------------
	protected void SendViews()
	{
		if (m_aViewers.IsEmpty())
			return;

		array<string> lines = WADE_LW_WarFile.Write(m_War, true);
		for (int i = m_aViewers.Count() - 1; i >= 0; i--)
		{
			GC_LobbyPlayerController viewer = GetController(m_aViewers[i]);
			if (viewer && SCR_Global.IsAdmin(m_aViewers[i]))
				viewer.WADE_LW_SendView(lines);
			else
				m_aViewers.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Admin view, on the admin's machine
	//------------------------------------------------------------------------------------------------
	//! Only an admin's chat knows the command, so its name can't show up for other players.
	protected void OfferCommand()
	{
		SCR_ChatPanelManager chat = SCR_ChatPanelManager.GetInstance();
		if (!chat || m_bCommand || !SCR_Global.IsAdmin(SCR_PlayerController.GetLocalPlayerId()))
			return;

		chat.GetCommandInvoker(COMMAND).Insert(OnCommand);
		m_bCommand = true;
		GetGame().GetCallqueue().Remove(OfferCommand);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCommand(SCR_ChatPanel panel, string data)
	{
		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.WADE_LW_AskCommand(data);
	}
}
