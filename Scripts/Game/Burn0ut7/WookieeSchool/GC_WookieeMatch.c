//! The map shape's authored vertices are placeholders. Use the same final
//! world-space building outline that the approved deployment draws on the map.
class GC_WookieeBuildingArea : GC_MissionAreaGeometry
{
	void GC_WookieeBuildingArea(GC_AreaEntityReference building, array<vector> footprint)
	{
		m_Reference = building;
		m_aWorldPoints.Copy(footprint);
		BuildPolygon();
	}

	//------------------------------------------------------------------------------------------------
	override void Sample()
	{
		// The footprint is fixed after briefing, membership changes each sample.
		m_mMembership.Clear();
	}
}

//! Lobby owns the three-way objective, population, timer state and capture HUD.
//! The mission supplies the deployment, admin duration and round victory rules.
class GC_WookieeMatch : GC_MissionAreaTracker
{
	protected static const string OBJECTIVE = "Transmitter";
	protected ref array<string> m_aKeys = {"US", "USSR", "FIA"};
	protected ref array<ref GC_RuleCondition> m_aSides = {};
	protected int m_iDeadline;
	protected int m_iLastSample = -1;
	protected bool m_bOpposed;

	//------------------------------------------------------------------------------------------------
	bool Start(GC_WookieeDeployment plan)
	{
		m_iDeadline = RoundMinutes(m_Manager) * 60;
		int seconds = DownloadMinutes(m_Manager) * 60;
		m_mAreas.Set(OBJECTIVE, new GC_WookieeBuildingArea(GetReference("WS_Building"), plan.m_aFootprint));
		foreach (string key : m_aKeys)
		{
			GC_AreaControlCondition control = new GC_AreaControlCondition();
			control.m_sArea = OBJECTIVE;
			control.m_sFaction = key;
			control.m_fCaptureSeconds = seconds;
			control.m_bTugOfWar = true;
			control.m_bShowProgress = GC_ECaptureAudience.EVERYONE;
			GC_RuleCondition check = control.BuildCheck();
			if (!check || !Register(check))
				return false;
			m_aSides.Insert(check);
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static int RoundMinutes(GC_LobbyManager lobby)
	{
		return ReadMinutes(lobby, "round", 120);
	}

	//------------------------------------------------------------------------------------------------
	static int DownloadMinutes(GC_LobbyManager lobby)
	{
		return ReadMinutes(lobby, "download", 20);
	}

	//------------------------------------------------------------------------------------------------
	static int ReadMinutes(GC_LobbyManager lobby, string key, int fallback)
	{
		GC_LobbyParameterValue value = lobby.GC_ReadAdminParameter(key);
		if (!value)
			return fallback;
		return value.GetIntValue();
	}

	//------------------------------------------------------------------------------------------------
	bool Update()
	{
		int now = m_Manager.GetPhaseElapsedSeconds();
		if (now <= m_iLastSample)
			return false;
		m_iLastSample = now;
		array<GC_RuleCondition> changed = {};
		Sample(changed, false, Math.Min(now, m_iDeadline));
		if (!m_Population.IsAvailable())
			return false;

		// A tug of war has at most one side above neutral. Use the same state
		// as the HUD for the deadline, including a draw at exactly neutral.
		int leader = -1;
		foreach (int index, GC_RuleCondition check : m_aSides)
		{
			if (PassesCondition(check))
				return End(index);
			if (m_mCaptures.Get(check).GetProgress() > 0)
				leader = index;
		}

		set<int> alive = new set<int>();
		foreach (GC_AreaCharacter entry : m_Population.m_aCharacters)
		{
			int side = GC_WookieeSchoolComponent.SideIndex(entry.m_sFaction);
			if (side >= 0)
				alive.Insert(side);
		}
		// Never infer elimination from an empty server or a solo test start.
		if (alive.Count() >= 2)
			m_bOpposed = true;
		if (m_bOpposed && now >= 5 && alive.Count() < 2)
		{
			if (alive.IsEmpty())
				return End(-1);
			return End(alive[0]);
		}
		if (now >= m_iDeadline)
			return End(leader);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool End(int winner)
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
		return data && m_Manager.EnterPostGame(data);
	}
}
