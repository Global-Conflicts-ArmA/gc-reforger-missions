//! Parts of a playthrough.
enum WADE_OS_EPhase
{
	WAITING,
	PREFLIGHT,
	PATROL,
	TASK,
	RETURN,
	DONE
}

[ComponentEditorProps(category: "GC Missions/Wade", description: "On Station: sends the crews on patrol, hands them one random task after another and calls them home.")]
class WADE_OS_DirectorComponentClass : SCR_BaseGameModeComponentClass
{
}

//! On Station: the mission itself. The crews start on a routine patrol, requests come in one after another, and
//! after the last one they fly home. Runs on the server only.
class WADE_OS_DirectorComponent : SCR_BaseGameModeComponent
{
	static const string FACTION = "RHS_USAF";
	protected static const int TASKING_ORDER = 6;
	protected static const int TICK_MS = 1000;
	protected static const int SPAWN_MS = 200;
	protected static const float CLEAR_RANGE = 2200; // Meters to the crews before the traces of a task may vanish
	protected static const float CLEAR_AFTER = 360; // Seconds after which they vanish in any case out of sight
	protected static const float LAST_CALL = 7200; // Seconds of play after which no new task begins
	protected static const float HARD_END = 8700;
	protected static const float TASKING_EVERY = 8; // Seconds between two updates of the tasking page
	protected static const float LONGEST_BREAK = 420; // Seconds the calls wait for a crew on the airfield

	[Attribute("", UIWidgets.ResourceNamePicker, "Checked places on the map the tasks may use.", "conf class=WADE_OS_SiteBook")]
	protected ResourceName m_sSiteBook;

	[Attribute("OS_Base", UIWidgets.EditBox, "Name of an entity in the middle of the flight line.")]
	protected string m_sBase;

	[Attribute("", UIWidgets.EditBox, "Names of the Kiowas in the world.")]
	protected ref array<string> m_aKiowas;

	protected ref WADE_OS_Sites m_Sites;
	protected ref WADE_OS_Flight m_Flight = new WADE_OS_Flight();
	protected ref WADE_OS_Notes m_Notes = new WADE_OS_Notes();
	protected ref WADE_OS_SpawnQueue m_Queue = new WADE_OS_SpawnQueue();
	protected ref WADE_OS_TaskBook m_Book = new WADE_OS_TaskBook();
	protected ref WADE_OS_Task m_Task;
	protected ref WADE_OS_Task m_Checkpoint;
	//! Ended tasks whose traces are still on the ground.
	protected ref array<ref WADE_OS_Task> m_aEnded = {};
	//! What the debrief shows, on every machine: one line per call with title, outcome and time.
	[RplProp()]
	protected string m_sCalls;

	protected WADE_OS_EPhase m_ePhase = WADE_OS_EPhase.WAITING;
	protected EAISkill m_eEnemySkill = EAISkill.REGULAR;
	protected int m_iAirDefense = 1;
	protected int m_iGoal = 5;
	protected int m_iForced;
	protected int m_iDone;
	protected int m_iWon;
	protected int m_iCheckpoints;
	//! Counts every checkpoint of this patrol. Its random start makes the names differ each time.
	protected int m_iCheckpointNumber;
	protected float m_fClock;
	protected float m_fUntilCall;
	protected float m_fBreak;
	protected float m_fLost;
	//! Tasking page without the list of grids, and when it was last sent.
	protected string m_sTasking;
	protected float m_fTaskingSent;

	//------------------------------------------------------------------------------------------------
	static WADE_OS_DirectorComponent GetInstance()
	{
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (!gameMode)
			return null;

		return WADE_OS_DirectorComponent.Cast(gameMode.FindComponent(WADE_OS_DirectorComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! One line per call the crews have answered: title, outcome and time, with a | between them.
	string GetCalls()
	{
		return m_sCalls;
	}

	//------------------------------------------------------------------------------------------------
	// For the tasks
	//------------------------------------------------------------------------------------------------
	WADE_OS_Sites GetSites()
	{
		return m_Sites;
	}

	//------------------------------------------------------------------------------------------------
	WADE_OS_Flight GetFlight()
	{
		return m_Flight;
	}

	//------------------------------------------------------------------------------------------------
	WADE_OS_Notes GetNotes()
	{
		return m_Notes;
	}

	//------------------------------------------------------------------------------------------------
	WADE_OS_SpawnQueue GetQueue()
	{
		return m_Queue;
	}

	//------------------------------------------------------------------------------------------------
	WADE_OS_RadioComponent GetRadio()
	{
		return WADE_OS_RadioComponent.GetInstance();
	}

	//------------------------------------------------------------------------------------------------
	EAISkill GetEnemySkill()
	{
		return m_eEnemySkill;
	}

	//------------------------------------------------------------------------------------------------
	//! 0 small arms only, 1 heavy machine guns, 2 anti-aircraft guns as well.
	int GetAirDefense()
	{
		return m_iAirDefense;
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces the page the crews read their current task on. The grids of all noted places follow by themselves.
	void ShowTasking(string page)
	{
		m_sTasking = page;
		SendTasking();
	}

	//------------------------------------------------------------------------------------------------
	protected void SendTasking()
	{
		m_Notes.TakeChange();
		m_fTaskingSent = WADE_OS_Tools.Now();
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager)
			manager.SetBriefing(TASKING_ORDER, "Current Tasking", m_sTasking + m_Notes.Write(m_Sites));
	}

	//------------------------------------------------------------------------------------------------
	//! Moving places keep their grids up to date on the page.
	protected void UpdateTasking()
	{
		if (WADE_OS_Tools.Now() - m_fTaskingSent > TASKING_EVERY && m_Notes.TakeChange())
			SendTasking();
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody in a cockpit asks for a report.
	void RequestReport(IEntity body)
	{
		if (m_ePhase == WADE_OS_EPhase.WAITING || m_ePhase == WADE_OS_EPhase.DONE)
			return;

		WADE_OS_Aircraft aircraft = m_Flight.FindAircraft(body);
		if (aircraft)
			GetRadio().Ask(aircraft);
	}

	//------------------------------------------------------------------------------------------------
	//! The answer to a crew, true at this very moment. There always is one.
	void WriteReport(notnull WADE_OS_Aircraft asker, out string speaker, out string text)
	{
		if (m_Task && !m_Task.IsOver())
		{
			m_Task.WriteReport(asker, speaker, text);
			return;
		}

		speaker = WADE_OS_RadioComponent.BASE;
		vector base = m_Flight.GetBase();
		string way = WADE_OS_Tools.Bearing(asker.Where(), base);
		text = asker.GetCallsign() + ", Main. ";
		if (m_ePhase == WADE_OS_EPhase.RETURN || !m_Checkpoint)
		{
			text = text + "The airfield is at grid " + WADE_OS_Tools.Grid(base) + ". From you: " + way + ".";
			return;
		}

		vector point = m_Checkpoint.GetFocus();
		string next = WADE_OS_Tools.Bearing(asker.Where(), point);
		text = text + "No calls right now. Your next checkpoint is at grid " + WADE_OS_Tools.Grid(point) + ", from you " + next + ". Airfield: " + way + ".";
	}

	//------------------------------------------------------------------------------------------------
	// Course of the mission
	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		if (m_ePhase == WADE_OS_EPhase.WAITING && !Begin())
			return;

		float seconds = TICK_MS * 0.001;
		m_Flight.Update(seconds);
		UpdateTasks(seconds);
		if (m_ePhase == WADE_OS_EPhase.DONE)
			return;

		UpdateTasking();

		m_fClock += seconds;
		if (IsLost(seconds) || m_fClock > HARD_END)
		{
			Finish();
			return;
		}

		if (m_ePhase == WADE_OS_EPhase.PREFLIGHT)
			UpdatePreflight();
		else if (m_ePhase == WADE_OS_EPhase.PATROL)
			UpdatePatrol(seconds);
		else if (m_ePhase == WADE_OS_EPhase.TASK)
			UpdateTask();
		else if (m_ePhase == WADE_OS_EPhase.RETURN)
			UpdateReturn();
	}

	//------------------------------------------------------------------------------------------------
	//! Match start. False when the world lacks something the mission cannot do without.
	protected bool Begin()
	{
		m_ePhase = WADE_OS_EPhase.DONE;
		IEntity base = GetGame().GetWorld().FindEntityByName(m_sBase);
		if (!base)
		{
			PrintFormat("WADE_OS | Airfield entity missing: %1", m_sBase, level: LogLevel.ERROR);
			return false;
		}

		m_Sites = WADE_OS_Sites.Load(m_sSiteBook, base.GetOrigin());
		if (!m_Sites || !GetRadio())
		{
			Print("WADE_OS | Site book or radio component missing", LogLevel.ERROR);
			return false;
		}

		ReadSettings();
		m_Flight.Find(m_aKiowas, base.GetOrigin());
		m_Book.Load();
		m_iCheckpoints = Math.RandomIntInclusive(1, 3);
		m_iCheckpointNumber = Math.RandomInt(0, 100);
		m_fUntilCall = Math.RandomFloat(360, 480);
		m_ePhase = WADE_OS_EPhase.PREFLIGHT;
		PrintFormat("WADE_OS | Start: %1 sites, %2 roads, %3 tasks, goal %4", m_Sites.CountSites(), m_Sites.CountRoads(), m_Book.CountTasks(), m_iGoal);
		GetRadio().Say(WADE_OS_RadioComponent.BASE, WADE_OS_Tools.Any({
			"Saber flight, Saber Main. Radio check good. Routine patrol today. Cleared for takeoff when ready.",
			"Saber flight, Main. You're on the schedule for the standard patrol loop. Winds are light. Cleared to depart at your discretion.",
			"Morning, Saber flight. This is Main. Nothing on the board yet, so fly the patrol and keep your ears open."}), "", true);
		StartCheckpoint(m_Flight.GetBase());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadSettings()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		GC_LobbyParameterValue goal = manager.GC_ReadAdminParameter("os_tasks");
		if (goal)
			m_iGoal = Math.ClampInt(goal.GetIntValue(), 1, 20);

		GC_LobbyParameterValue forced = manager.GC_ReadAdminParameter("os_first_task");
		if (forced)
			m_iForced = forced.GetIntValue();

		GC_LobbyParameterValue skill = manager.GC_ReadAdminParameter("os_skill");
		if (skill)
		{
			if (skill.GetSelectionKey() == "low")
				m_eEnemySkill = EAISkill.ROOKIE;
			else if (skill.GetSelectionKey() == "high")
				m_eEnemySkill = EAISkill.VETERAN;
		}

		GC_LobbyParameterValue defense = manager.GC_ReadAdminParameter("os_air_defense");
		if (defense)
		{
			if (defense.GetSelectionKey() == "light")
				m_iAirDefense = 0;
			else if (defense.GetSelectionKey() == "heavy")
				m_iAirDefense = 2;
		}

		WADE_OS_Sky.Apply(manager.GC_ReadAdminParameter("os_time"), manager.GC_ReadAdminParameter("os_weather"));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePreflight()
	{
		if (m_Flight.CountAirborne() == 0 || m_Flight.DistanceTo(m_Flight.GetBase()) < 200)
			return;

		m_ePhase = WADE_OS_EPhase.PATROL;
		GetRadio().Say(WADE_OS_RadioComponent.BASE, WADE_OS_Tools.Any({
			"Saber flight, Main has you off the deck. Have a quiet one.",
			"Main copies Saber flight airborne. Proceed to your first checkpoint.",
			"Saber flight, good lift. Call us if you see anything out of place."}));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePatrol(float seconds)
	{
		if (m_Checkpoint && m_Checkpoint.IsOver())
		{
			m_aEnded.Insert(m_Checkpoint);
			m_iCheckpoints--;
			if (m_iCheckpoints <= 0)
				m_fUntilCall = Math.Min(m_fUntilCall, Math.RandomFloat(8, 30));

			StartCheckpoint(m_Flight.Where());
		}

		// Nobody hears a call while everybody sits on the airfield or walks around.
		if (m_Flight.CountAirborne() == 0)
			return;

		m_fUntilCall -= seconds;
		if (m_fUntilCall > 0 || !GetRadio().IsQuiet())
			return;

		if (m_Flight.IsAnyoneHome() && m_fBreak < LONGEST_BREAK)
		{
			m_fBreak += seconds;
			return;
		}

		StartNextTask();
	}

	//------------------------------------------------------------------------------------------------
	//! Tries one task. When it finds no suitable place from here, the next second brings another one.
	protected void StartNextTask()
	{
		WADE_OS_Task task;
		if (m_iForced > 0)
			task = m_Book.Create(m_iForced);
		else
			task = m_Book.Propose();

		m_iForced = 0;
		if (!task || !task.Plan(this))
			return;

		if (m_Checkpoint)
			StopCheckpoint();

		PrintFormat("WADE_OS | Task %1 starts at %2", task.m_sKey, task.GetFocus());
		m_Book.Accept(task);
		m_Task = task;
		m_fBreak = 0;
		m_ePhase = WADE_OS_EPhase.TASK;
		m_Task.Start();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateTask()
	{
		if (!m_Task.IsOver())
			return;

		string outcome = "Not accomplished";
		m_iDone++;
		if (m_Task.IsWon())
		{
			m_iWon++;
			outcome = "Accomplished";
		}

		PrintFormat("WADE_OS | Task %1 ended: %2", m_Task.m_sKey, outcome);
		if (m_sCalls != "")
			m_sCalls = m_sCalls + "\n";

		m_sCalls = m_sCalls + m_Task.m_sTitle + "|" + outcome + "|" + WADE_OS_Tools.GetClock();
		Replication.BumpMe();
		m_aEnded.Insert(m_Task);
		m_Task = null;
		if (m_iDone >= m_iGoal || m_fClock > LAST_CALL)
		{
			StartReturn();
			return;
		}

		m_ePhase = WADE_OS_EPhase.PATROL;
		m_iCheckpoints = Math.RandomIntInclusive(1, 2);
		m_fUntilCall = Math.RandomFloat(70, 160);
		GetRadio().Say(WADE_OS_RadioComponent.BASE, WADE_OS_Tools.Any({
			"Saber flight, Main. Copy all. Return to your patrol. If you're low on anything, the pad is open.",
			"Main copies, Saber. Back to the patrol route. Rearm and refuel if you need it.",
			"Saber flight, Main has the whole picture. Resume your patrol.",
			"Copy, Saber. Nothing new for you right now. Top up at the airfield if you need to, then pick up the patrol."}));
		StartCheckpoint(m_Flight.Where());
	}

	//------------------------------------------------------------------------------------------------
	protected void StartReturn()
	{
		m_ePhase = WADE_OS_EPhase.RETURN;
		m_Notes.Set("home", m_Flight.GetBase(), "Airfield");
		ShowTasking("<p><b>Return to base</b></p><p>Your relief is on its way out. Fly back to the <b>airfield</b> and land. The patrol ends once every crew is on the ground.</p>");
		GetRadio().Say(WADE_OS_RadioComponent.BASE, WADE_OS_Tools.Any({
			"Saber flight, Main. Your relief is taking off now. You're done for today. Come on home.",
			"Saber flight, Saber Main. That was the last one on your shift. Return to base and shut them down.",
			"Main to Saber flight. The next team has the sky from here. Bring them home."}), "", true);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateReturn()
	{
		if (!m_Flight.IsHome())
			return;

		// Crews may have climbed out already. Nobody at all on the airfield means they are still on the way.
		if (m_Flight.CountCrewed() == 0 && WADE_OS_Tools.DistanceToPlayers(m_Flight.GetBase()) > WADE_OS_Flight.BASE_RADIUS)
			return;

		Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! No Kiowa left that flies, or nobody left to fly one.
	protected bool IsLost(float seconds)
	{
		bool lost = m_Flight.CountFlyable() == 0;
		if (!lost && WADE_OS_Tools.DistanceToPlayers(m_Flight.GetBase()) == float.MAX)
			lost = GC_LobbyManager.GetManager().GC_GetFactionRespawnTickets(FACTION) == 0;

		if (lost)
			m_fLost += seconds;
		else
			m_fLost = 0;

		return m_fLost > 45;
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish()
	{
		m_ePhase = WADE_OS_EPhase.DONE;
		StopCheckpoint();
		bool good = m_iDone > 0 && m_iWon * 2 >= m_iDone && m_fLost == 0;
		int result = 4;
		string title = "Patrol failed";
		if (good)
		{
			result = 0;
			title = "Patrol complete";
		}

		string message = string.Format("Saber flight answered %1 calls and accomplished %2 of them.", m_iDone, m_iWon);
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		manager.EnterPostGame(GC_MissionResult.Build(result, {FACTION}), message, false, title);
	}

	//------------------------------------------------------------------------------------------------
	// Patrol checkpoints and what is left of old tasks
	//------------------------------------------------------------------------------------------------
	protected void StartCheckpoint(vector from)
	{
		m_Checkpoint = null;
		WADE_OS_Checkpoint checkpoint = new WADE_OS_Checkpoint();
		checkpoint.m_vFrom = from;
		m_iCheckpointNumber++;
		checkpoint.SetNumber(m_iCheckpointNumber);
		if (!checkpoint.Plan(this))
			return;

		m_Checkpoint = checkpoint;
		m_Checkpoint.Start();
	}

	//------------------------------------------------------------------------------------------------
	//! A call has priority over the patrol. The people at the checkpoint stay until the crews are gone.
	protected void StopCheckpoint()
	{
		if (!m_Checkpoint)
			return;

		GetRadio().Drop(m_Checkpoint.m_sKey);
		m_Notes.Clear(m_Checkpoint.m_sKey + "_");
		m_aEnded.Insert(m_Checkpoint);
		m_Checkpoint = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateTasks(float seconds)
	{
		if (m_Task)
			m_Task.Update(seconds);

		if (m_Checkpoint)
			m_Checkpoint.Update(seconds);

		for (int i = m_aEnded.Count() - 1; i >= 0; i--)
		{
			WADE_OS_Task task = m_aEnded[i];
			task.Update(seconds);
			float distance = m_Flight.DistanceTo(task.GetFocus());
			if (distance < CLEAR_RANGE && (task.GetTimeOver() < CLEAR_AFTER || distance < CLEAR_RANGE * 0.5))
				continue;

			task.CleanUp();
			m_aEnded.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnTick()
	{
		m_Queue.Tick();
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode() || !Replication.IsServer())
			return;

		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
		GetGame().GetCallqueue().CallLater(SpawnTick, SPAWN_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStateChanged(SCR_EGameModeState state)
	{
		super.OnGameStateChanged(state);
		if (state == SCR_EGameModeState.POSTGAME)
			StopTimers();
	}

	//------------------------------------------------------------------------------------------------
	protected void StopTimers()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().Remove(SpawnTick);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		StopTimers();
		super.OnDelete(owner);
	}
}
