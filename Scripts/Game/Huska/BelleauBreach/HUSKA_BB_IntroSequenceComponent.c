//! Belleau Breach — Opening black title card screen (matching Bloody Omaha / Before the Dawn style).
//! Zero modded classes, zero external mod dependencies, and zero recurring timers after fade-out.
[ComponentEditorProps(category: "GameScripted/BelleauBreach", description: "Opening black title card overlay shown once when Match starts")]
class HUSKA_BB_IntroSequenceComponentClass : ScriptComponentClass
{
}

class HUSKA_BB_IntroSequenceComponent : ScriptComponent
{
	protected static const ResourceName LAYOUT_INTRO = "{BB10000100000010}UI/layouts/Huska/BB_IntroOverlay.layout";
	protected static const int MAX_BIND_ATTEMPTS = 20;
	protected static const int BIND_RETRY_MS = 100;
	protected static const int HOLD_BEFORE_GO_MS = 5500;
	protected static const int FADE_START_MS = 7500;
	protected static const float FADE_DURATION_MS = 1800.0;
	protected static const int FADE_TICK_MS = 30;

	protected GC_LobbyManager m_LobbyManager;
	protected Widget m_wOverlay;
	protected int m_iBindAttempts;
	protected int m_iFadeStartTick;
	protected bool m_bSawLobbyPhase;
	protected bool m_bIntroStarted;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		if (!GetGame() || !GetGame().InPlayMode() || System.IsConsoleApp())
			return;

		BindLobbyManager();
	}

	//------------------------------------------------------------------------------------------------
	protected void BindLobbyManager()
	{
		m_iBindAttempts++;
		m_LobbyManager = GC_LobbyManager.GetManager();
		if (m_LobbyManager)
		{
			SCR_EGameModeState current = m_LobbyManager.GetLobbyPhase();
			// Never replay the opening black screen for JIP clients joining mid-match.
			if (current == SCR_EGameModeState.GAME)
			{
				m_LobbyManager = null;
				return;
			}
			if (current == SCR_EGameModeState.SLOTTING || current == SCR_EGameModeState.BRIEFING)
				m_bSawLobbyPhase = true;
			m_LobbyManager.m_OnLobbyPhaseChanged.Insert(OnLobbyPhaseChanged);
			return;
		}

		if (m_iBindAttempts < MAX_BIND_ATTEMPTS && GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(BindLobbyManager, BIND_RETRY_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_LobbyManager)
		{
			m_LobbyManager.m_OnLobbyPhaseChanged.Remove(OnLobbyPhaseChanged);
			m_LobbyManager = null;
		}

		if (GetGame() && GetGame().GetCallqueue())
		{
			ScriptCallQueue cq = GetGame().GetCallqueue();
			cq.Remove(BindLobbyManager);
			cq.Remove(SetGoText);
			cq.Remove(StartFadeOut);
			cq.Remove(TickFadeOut);
		}

		CleanupIntro();
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLobbyPhaseChanged(SCR_EGameModeState phase)
	{
		if (phase == SCR_EGameModeState.SLOTTING || phase == SCR_EGameModeState.BRIEFING)
		{
			m_bSawLobbyPhase = true;
			return;
		}

		if (phase != SCR_EGameModeState.GAME || m_bIntroStarted)
			return;

		m_bIntroStarted = true;
		if (m_LobbyManager)
		{
			m_LobbyManager.m_OnLobbyPhaseChanged.Remove(OnLobbyPhaseChanged);
			m_LobbyManager = null;
		}

		// A client jumping directly from default PREGAME to GAME is receiving JIP state, not a live match start.
		if (!m_bSawLobbyPhase)
			return;

		StartClientIntro();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartClientIntro()
	{
		if (!GetGame() || !GetGame().GetWorkspace())
			return;

		m_wOverlay = GetGame().GetWorkspace().CreateWidgets(LAYOUT_INTRO);
		if (!m_wOverlay)
			return;

		m_wOverlay.SetOpacity(1.0);
		ScriptCallQueue cq = GetGame().GetCallqueue();
		if (cq)
		{
			cq.CallLater(SetGoText, HOLD_BEFORE_GO_MS, false);
			cq.CallLater(StartFadeOut, FADE_START_MS, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetGoText()
	{
		if (!m_wOverlay)
			return;

		TextWidget status = TextWidget.Cast(m_wOverlay.FindAnyWidget("IntroStatus"));
		if (status)
		{
			status.SetText("ROLL OUT  —  CLEAR BOURESCHES");
			status.SetColor(Color.FromRGBA(80, 255, 110, 255));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartFadeOut()
	{
		m_iFadeStartTick = System.GetTickCount();
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(TickFadeOut, FADE_TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void TickFadeOut()
	{
		float elapsed = System.GetTickCount() - m_iFadeStartTick;
		float alpha = Math.Clamp(1.0 - (elapsed / FADE_DURATION_MS), 0.0, 1.0);
		if (m_wOverlay)
			m_wOverlay.SetOpacity(alpha);

		if (elapsed >= FADE_DURATION_MS)
		{
			if (GetGame() && GetGame().GetCallqueue())
				GetGame().GetCallqueue().Remove(TickFadeOut);
			CleanupIntro();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanupIntro()
	{
		if (m_wOverlay)
		{
			m_wOverlay.RemoveFromHierarchy();
			m_wOverlay = null;
		}
	}
}
