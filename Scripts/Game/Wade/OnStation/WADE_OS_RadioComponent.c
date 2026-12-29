[ComponentEditorProps(category: "GC Missions/Wade", description: "On Station: radio traffic on the crews' screens, and the radio log in the briefing.")]
class WADE_OS_RadioComponentClass : SCR_BaseGameModeComponentClass
{
}

//! One radio call that waits for its turn, or that is on the screen.
class WADE_OS_RadioLine
{
	string m_sSpeaker;
	string m_sText;
	//! Key of the task it belongs to.
	string m_sOwner;
	bool m_bAlert;
	float m_fUntil;
	//! A report the crews asked for. Its words are found at the moment it goes out, so they are never out of date.
	bool m_bReport;
	WADE_OS_Aircraft m_Asker;
}

//! On Station: every voice the crews hear. The server sends one call at a time to everyone; each screen shows the
//! last few. The last calls can be read again on a briefing page.
class WADE_OS_RadioComponent : SCR_BaseGameModeComponent
{
	static const string BASE = "Saber Main";
	protected static const ResourceName LAYOUT = "{5C1E7A40D2B9630F}UI/layouts/Wade/WADE_OS_Radio.layout";
	protected static const int ROWS = 3;
	protected static const int UPDATE_MS = 250;
	protected static const int LOG_ORDER = 7;
	protected static const int LOG_LINES = 30;
	protected static const float LOG_EVERY = 8; // Seconds between two updates of the log page

	protected ref array<ref WADE_OS_RadioLine> m_aQueue = {};
	protected ref array<string> m_aLog = {};
	protected float m_fBusyUntil;
	protected float m_fLogSent;
	protected bool m_bLogChanged;
	protected bool m_bEnded;
	protected ref array<ref WADE_OS_RadioLine> m_aShown = {};
	protected Widget m_wRoot;

	//------------------------------------------------------------------------------------------------
	static WADE_OS_RadioComponent GetInstance()
	{
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (!gameMode)
			return null;

		return WADE_OS_RadioComponent.Cast(gameMode.FindComponent(WADE_OS_RadioComponent));
	}

	//------------------------------------------------------------------------------------------------
	// Server
	//------------------------------------------------------------------------------------------------
	//! Puts a call in line. Calls never talk over each other.
	void Say(string speaker, string text, string owner = "", bool alert = false)
	{
		if (!Replication.IsServer() || text.IsEmpty())
			return;

		WADE_OS_RadioLine line = new WADE_OS_RadioLine();
		line.m_sSpeaker = speaker;
		line.m_sText = text;
		line.m_sOwner = owner;
		line.m_bAlert = alert;
		m_aQueue.Insert(line);
	}

	//------------------------------------------------------------------------------------------------
	//! A crew wants to know what the troops on the ground see. The answer goes before everything else in line.
	void Ask(notnull WADE_OS_Aircraft asker)
	{
		foreach (WADE_OS_RadioLine waiting : m_aQueue)
		{
			if (waiting.m_bReport)
				return;
		}

		WADE_OS_RadioLine line = new WADE_OS_RadioLine();
		line.m_bReport = true;
		line.m_Asker = asker;
		m_aQueue.InsertAt(line, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Forgets the calls of a task that has just ended.
	void Drop(string owner)
	{
		for (int i = m_aQueue.Count() - 1; i >= 0; i--)
		{
			if (m_aQueue[i].m_sOwner == owner)
				m_aQueue.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody is talking and nobody waits to talk.
	bool IsQuiet()
	{
		return m_aQueue.IsEmpty() && WADE_OS_Tools.Now() >= m_fBusyUntil;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateQueue()
	{
		float now = WADE_OS_Tools.Now();
		if (!m_aQueue.IsEmpty() && now >= m_fBusyUntil)
		{
			ref WADE_OS_RadioLine line = m_aQueue[0];
			m_aQueue.RemoveOrdered(0);
			if (line.m_bReport)
				WriteReport(line);

			Send(line);
			m_fBusyUntil = now + GetReadingTime(line.m_sText) * 0.7;
		}

		if (m_bLogChanged && now - m_fLogSent > LOG_EVERY)
		{
			m_bLogChanged = false;
			m_fLogSent = now;
			WriteLog();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteReport(notnull WADE_OS_RadioLine line)
	{
		string speaker;
		string text;
		WADE_OS_DirectorComponent.GetInstance().WriteReport(line.m_Asker, speaker, text);
		line.m_sSpeaker = speaker;
		line.m_sText = text;
	}

	//------------------------------------------------------------------------------------------------
	protected void Send(notnull WADE_OS_RadioLine line)
	{
		Rpc(RpcDo_Line, line.m_sSpeaker, line.m_sText, line.m_bAlert);
		if (RplSession.Mode() != RplMode.Dedicated)
			RpcDo_Line(line.m_sSpeaker, line.m_sText, line.m_bAlert);

		PrintFormat("WADE_OS | Radio %1: %2", line.m_sSpeaker, line.m_sText);
		m_aLog.Insert(string.Format("<p><b>%1 %2:</b> %3</p>", WADE_OS_Tools.GetClock(), line.m_sSpeaker, line.m_sText));
		while (m_aLog.Count() > LOG_LINES)
		{
			m_aLog.RemoveOrdered(0);
		}

		m_bLogChanged = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteLog()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;

		string page;
		for (int i = m_aLog.Count() - 1; i >= 0; i--)
		{
			page = page + m_aLog[i];
		}

		manager.SetBriefing(LOG_ORDER, "Radio Log", page);
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds a call stays readable.
	protected static float GetReadingTime(string text)
	{
		return Math.Clamp(3 + text.Length() * 0.07, 5, 17);
	}

	//------------------------------------------------------------------------------------------------
	// Every screen
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_Line(string speaker, string text, bool alert)
	{
		if (m_bEnded || RplSession.Mode() == RplMode.Dedicated)
			return;

		WADE_OS_RadioLine line = new WADE_OS_RadioLine();
		line.m_sSpeaker = speaker;
		line.m_sText = text;
		line.m_fUntil = WADE_OS_Tools.Now() + GetReadingTime(text);
		m_aShown.Insert(line);
		while (m_aShown.Count() > ROWS)
		{
			m_aShown.RemoveOrdered(0);
		}

		if (alert)
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.TASK_CREATED, true);
		else
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_RADIO_CHANGEFREQUENCY, true);

		ShowRows();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateRows()
	{
		bool changed;
		float now = WADE_OS_Tools.Now();
		for (int i = m_aShown.Count() - 1; i >= 0; i--)
		{
			if (m_aShown[i].m_fUntil > now)
				continue;

			m_aShown.RemoveOrdered(i);
			changed = true;
		}

		if (changed)
			ShowRows();
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowRows()
	{
		if (!m_wRoot && !m_aShown.IsEmpty())
			m_wRoot = GetGame().GetWorkspace().CreateWidgets(LAYOUT);

		if (!m_wRoot)
			return;

		for (int i = 0; i < ROWS; i++)
		{
			Widget row = m_wRoot.FindAnyWidget("Row" + i);
			RichTextWidget text = RichTextWidget.Cast(m_wRoot.FindAnyWidget("Text" + i));
			if (!row || !text)
				continue;

			bool used = m_aShown.IsIndexValid(i);
			row.SetVisible(used);
			if (used)
				text.SetText(Write(m_aShown[i]));
		}

		if (!m_aShown.IsEmpty())
			return;

		m_wRoot.RemoveFromHierarchy();
		m_wRoot = null;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Write(notnull WADE_OS_RadioLine line)
	{
		string color = "140,200,255,255";
		if (line.m_sSpeaker == BASE)
			color = "255,205,110,255";

		return string.Format("<color rgba=\"%1\">%2:</color> %3", color, line.m_sSpeaker, line.m_sText);
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode())
			return;

		if (Replication.IsServer())
			GetGame().GetCallqueue().CallLater(UpdateQueue, UPDATE_MS, true);

		if (RplSession.Mode() != RplMode.Dedicated)
			GetGame().GetCallqueue().CallLater(UpdateRows, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStateChanged(SCR_EGameModeState state)
	{
		super.OnGameStateChanged(state);
		if (state == SCR_EGameModeState.POSTGAME)
		{
			StopTimers();
			m_bEnded = true;
			m_aShown.Clear();
			ShowRows();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StopTimers()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(UpdateQueue);
		GetGame().GetCallqueue().Remove(UpdateRows);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		StopTimers();
		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();

		super.OnDelete(owner);
	}
}
