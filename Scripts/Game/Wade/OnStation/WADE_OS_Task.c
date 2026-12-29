//! Kinds of work, so one playthrough gets a mix of them.
enum WADE_OS_EKind
{
	CONTACT,
	STRIKE,
	HUNT,
	RECON,
	ESCORT,
	DEFEND,
	LANDING,
	FIRES,
	SPECIAL
}

//! What a task wants from the crews at the moment. Only the automatic test reads this.
enum WADE_OS_EWant
{
	WAIT,
	KILL,
	LOOK,
	LAND,
	HOVER,
	PASS,
	STAY
}

//! Something that must be destroyed, with the blast it makes when it goes up.
class WADE_OS_Target
{
	string m_sName;
	IEntity m_Entity;
	ResourceName m_sBlast;
	vector m_vPlace;
	bool m_bDestroyed;
	//! Friendly property, so no report calls it an enemy.
	bool m_bOurs;
}

//! Smoke that is kept going for a while.
class WADE_OS_Smoke
{
	static const float LASTS = 45; // Seconds one cloud keeps rising

	ResourceName m_sPrefab;
	vector m_vPlace;
	float m_fLeft;
	float m_fNext;
}

//! On Station: one request to the crews, from the first call to the last word. Every task is a child of this class
//! that picks its places and forces, makes its calls and watches what happens. The helpers below do the rest.
class WADE_OS_Task
{
	protected static const int APPROACH = 0; // The crews are on their way
	protected static const int ACTION = 1; // The main part
	protected static const int PUSH = 2; // The troops on the ground use the opening
	protected static const int HOLD = 3; // Something has to last
	protected static const int CLOSING = 4; // The end of the task

	protected static const float WAKE_RANGE = 3000; // Soldiers think once a crew is this near
	protected static const float FIGHT_RANGE = 2300; // Both sides open up once a crew is this near

	//! Never changes: the no-repeat memory knows the task by it.
	string m_sKey;
	string m_sTitle;
	WADE_OS_EKind m_eKind;

	protected WADE_OS_DirectorComponent m_Director;
	protected ref WADE_OS_Side m_US;
	protected ref WADE_OS_Side m_Enemy;
	protected ref WADE_OS_Side m_Civilians;
	//! Callsign of whoever asks for help.
	protected string m_sCaller = "Blue 4";
	//! Middle of the action. A task that moves keeps it up to date.
	protected vector m_vFocus;
	//! Where the friendly troops are, and the direction the site or the road there points to.
	protected vector m_vFriends;
	protected float m_fHeading;
	protected WADE_OS_EWant m_eWant = WADE_OS_EWant.KILL;
	//! Seconds in the air after which the task is over in any case.
	protected float m_fLimit = 1500;
	protected string m_sTimeout = "Saber flight, Main. That window has closed. Break off and return to your patrol.";

	protected ref array<ref WADE_OS_Squad> m_aFriends = {};
	protected ref array<ref WADE_OS_Squad> m_aEnemies = {};
	protected ref array<ref WADE_OS_Squad> m_aBystanders = {};
	protected ref array<ref WADE_OS_Ride> m_aRides = {};
	protected ref array<ref WADE_OS_Column> m_aColumns = {};
	protected ref array<ref WADE_OS_Target> m_aTargets = {};
	protected ref array<ref WADE_OS_Smoke> m_aSmokes = {};
	protected ref array<IEntity> m_aProps = {};
	protected ref set<string> m_Said = new set<string>();
	protected ref map<string, float> m_mTimers = new map<string, float>();
	protected int m_iStage;
	protected float m_fStage;
	protected float m_fClock;
	protected bool m_bFight;
	protected bool m_bOver;
	protected bool m_bWon;
	protected float m_fOver;
	protected int m_iPasses;
	protected bool m_bOverhead;
	//! Nobody knows about the enemies yet, so no report gives them away.
	protected bool m_bSecret;
	protected WADE_OS_Target m_Demolish; // Friendly property the crews are cleared to destroy
	//! Meters by which the estimates in a search are off at the moment, and at best. Every report narrows it down.
	protected float m_fDoubt;
	protected float m_fLeastDoubt;
	//! Meters within which the troops on the ground notice enemies.
	protected float m_fSpotRange = 1800;
	//! The Kiowa with the load on board.
	protected WADE_OS_Aircraft m_Carrier;

	//------------------------------------------------------------------------------------------------
	// For the director
	//------------------------------------------------------------------------------------------------
	//! Picks places and forces. False when nothing suitable is in reach right now.
	bool Plan(notnull WADE_OS_DirectorComponent director)
	{
		m_Director = director;
		m_US = WADE_OS_Side.Americans();
		m_Civilians = WADE_OS_Side.Civilians();
		if (WADE_OS_Tools.Chance(0.6))
			m_Enemy = WADE_OS_Side.Russians();
		else
			m_Enemy = WADE_OS_Side.Separatists();

		m_sCaller = GetCallsign();
		return OnPlan();
	}

	//------------------------------------------------------------------------------------------------
	void Start()
	{
		GetSites().Use(m_vFocus);
		OnStart();
	}

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		UpdateUnits(seconds);
		UpdateSmokes(seconds);
		if (m_bOver)
		{
			m_fOver += seconds;
			return;
		}

		UpdateTargets();
		// The clock stands still while everybody is on the ground, so rearming never costs a task.
		if (GetFlight().CountAirborne() > 0)
			m_fClock += seconds;

		m_fStage += seconds;
		if (!m_bFight && IsCrewNear(m_vFocus, FIGHT_RANGE))
			StartFight();

		OnUpdate(seconds);
		if (!m_bOver && m_fClock > m_fLimit)
			OnTimeout();

		if (m_bOver)
			return;

		if (m_fDoubt > 0 && IsSeen("eyes", m_vFocus, 500, 5))
			EndSearch();

		TalkOn();
	}

	//------------------------------------------------------------------------------------------------
	bool IsOver()
	{
		return m_bOver;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWon()
	{
		return m_bWon;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds since the task ended.
	float GetTimeOver()
	{
		return m_fOver;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the crews are needed at the moment.
	vector GetFocus()
	{
		return m_vFocus;
	}

	//------------------------------------------------------------------------------------------------
	//! What the crews should do there. Only the automatic test asks.
	WADE_OS_EWant GetWant()
	{
		return m_eWant;
	}

	//------------------------------------------------------------------------------------------------
	//! Something worth a rocket. Only the automatic test asks.
	bool FindAim(out vector aim)
	{
		if (CountTargetsLeft() > 0)
		{
			aim = GetNextTarget();
			return true;
		}

		vector enemy;
		bool found = FindNearestEnemy(m_vFocus, enemy);
		float best = float.MAX;
		if (found)
			best = vector.DistanceXZ(m_vFocus, enemy);

		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (!ride.m_bHostile || !ride.IsReady() || (ride.IsStopped() && ride.CountCrew() == 0))
				continue;

			vector place = ride.Where();
			if (ride.IsStopped() && ride.m_Riders && ride.m_Riders.Alive() > 0)
				place = ride.m_Riders.Where();

			float distance = vector.DistanceXZ(m_vFocus, place);
			if (distance >= best)
				continue;

			best = distance;
			enemy = place;
			found = true;
		}

		aim = enemy;
		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! State of the task in one line, for the log.
	string Report()
	{
		string line = string.Format("stage %1 for %2 s, clock %3 s, friends %4, enemies %5, bystanders %6, targets %7", m_iStage, m_fStage, m_fClock, CountAlive(m_aFriends), CountAlive(m_aEnemies), CountAlive(m_aBystanders), CountTargetsLeft());
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			line = line + " | " + ride.Report();
		}

		return line;
	}

	//------------------------------------------------------------------------------------------------
	void CleanUp()
	{
		GetNotes().Clear(m_sKey + "_");
		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			squad.Delete();
		}

		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			squad.Delete();
		}

		foreach (WADE_OS_Squad squad : m_aBystanders)
		{
			squad.Delete();
		}

		foreach (WADE_OS_Ride ride : m_aRides)
		{
			ride.Delete();
		}

		foreach (WADE_OS_Target target : m_aTargets)
		{
			WADE_OS_Tools.Remove(target.m_Entity);
		}

		foreach (IEntity prop : m_aProps)
		{
			WADE_OS_Tools.Remove(prop);
		}

		m_aFriends.Clear();
		m_aEnemies.Clear();
		m_aBystanders.Clear();
		m_aRides.Clear();
		m_aColumns.Clear();
		m_aTargets.Clear();
		m_aProps.Clear();
		m_aSmokes.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! For the constructor of a task.
	//! \param[in] key must stay the same forever and must be unique
	protected void SetName(string key, string title, WADE_OS_EKind kind)
	{
		m_sKey = key;
		m_sTitle = title;
		m_eKind = kind;
	}

	//------------------------------------------------------------------------------------------------
	// For the tasks: what each of them fills in
	//------------------------------------------------------------------------------------------------
	protected bool OnPlan()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Forces, marks and the first call.
	protected void OnStart()
	{
	}

	//------------------------------------------------------------------------------------------------
	//! Once a second. Hands over to the method of the current stage.
	protected void OnUpdate(float seconds)
	{
		if (m_iStage == APPROACH)
			OnApproach();
		else if (m_iStage == ACTION)
			OnAction();
		else if (m_iStage == PUSH)
			OnPush();
		else if (m_iStage == HOLD)
			OnHold();
		else
			OnClosing();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnApproach()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAction()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPush()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected void OnHold()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected void OnClosing()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTimeout()
	{
		Lose(WADE_OS_RadioComponent.BASE, m_sTimeout);
	}

	//------------------------------------------------------------------------------------------------
	// Parts of the mission
	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Sites GetSites()
	{
		return m_Director.GetSites();
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Flight GetFlight()
	{
		return m_Director.GetFlight();
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Notes GetNotes()
	{
		return m_Director.GetNotes();
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_SpawnQueue GetQueue()
	{
		return m_Director.GetQueue();
	}

	//------------------------------------------------------------------------------------------------
	//! Place of a kind within reach of the crews.
	protected WADE_OS_Site PickSite(WADE_OS_ESite kind, float nearest = 1500, float farthest = 4500)
	{
		return GetSites().Pick(kind, GetFlight().Where(), nearest, farthest);
	}

	//------------------------------------------------------------------------------------------------
	//! Picks the place of the action.
	protected bool PlanPlace(WADE_OS_ESite kind, float nearest = 1500, float farthest = 4500)
	{
		WADE_OS_Site site = PickSite(kind, nearest, farthest);
		if (!site)
			return false;

		m_vFocus = site.m_vPlace;
		m_fHeading = site.m_fHeading;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Picks a place for the enemy and, within sight of it, one for the friendly troops.
	protected bool PlanFight(WADE_OS_ESite kind, float nearest, float farthest)
	{
		for (int i = 0; i < 4; i++)
		{
			if (!PlanPlace(kind))
				return false;

			if (WADE_OS_Tools.FindOverlook(m_vFocus, nearest, farthest, 0, 180, m_vFriends))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Picks a second place, some way from the first one.
	protected bool PlanSecond(WADE_OS_ESite kind, float nearest, float farthest, out vector place)
	{
		WADE_OS_Site site = GetSites().Pick(kind, m_vFocus, nearest, farthest);
		if (!site)
			return false;

		place = site.m_vPlace;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Picks a stretch of road near the crews, but not right below them. The action starts at its beginning.
	protected WADE_OS_Road PlanRoad(float length, float nearest = 900)
	{
		vector crews = GetFlight().Where();
		for (int i = 0; i < 6; i++)
		{
			WADE_OS_Road road = GetSites().PickRoad(crews, length, 5000);
			if (!road)
				return null;

			if (vector.DistanceXZ(road.GetStart(), crews) < nearest)
				continue;

			m_vFocus = road.GetStart();
			return road;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	// Course of the task
	//------------------------------------------------------------------------------------------------
	protected void Next(int stage)
	{
		m_iStage = stage;
		m_fStage = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds in the current stage.
	protected float StageTime()
	{
		return m_fStage;
	}

	//------------------------------------------------------------------------------------------------
	//! True the first time it is asked for a word. For calls that are made once.
	protected bool Once(string word)
	{
		if (m_Said.Contains(word))
			return false;

		m_Said.Insert(word);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! True once every so many seconds, for the first time after that long.
	protected bool Every(string word, float seconds)
	{
		float now = WADE_OS_Tools.Now();
		float last;
		if (!m_mTimers.Find(word, last))
		{
			m_mTimers.Set(word, now);
			return false;
		}

		if (now - last < seconds)
			return false;

		m_mTimers.Set(word, now);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Counts how long something has been true without a break. False resets the count.
	protected bool Lasts(string word, bool condition, float seconds)
	{
		if (!condition)
		{
			m_mTimers.Remove(word);
			return false;
		}

		float now = WADE_OS_Tools.Now();
		float since;
		if (!m_mTimers.Find(word, since))
		{
			m_mTimers.Set(word, now);
			return seconds <= 0;
		}

		return now - since >= seconds;
	}

	//------------------------------------------------------------------------------------------------
	protected void Win(string speaker, string text)
	{
		Finish(true, speaker, text);
	}

	//------------------------------------------------------------------------------------------------
	protected void Lose(string speaker, string text)
	{
		Finish(false, speaker, text);
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish(bool won, string speaker, string text)
	{
		if (m_bOver)
			return;

		m_bOver = true;
		m_bWon = won;
		GetNotes().Clear(m_sKey + "_");
		m_Director.GetRadio().Drop(m_sKey);
		m_Director.GetRadio().Say(speaker, text);
	}

	//------------------------------------------------------------------------------------------------
	// Radio and briefing
	//------------------------------------------------------------------------------------------------
	//! A callsign for a unit in the field.
	protected static string GetCallsign()
	{
		array<string> platoons = {"Blue", "Red", "White", "Green"};
		return platoons.GetRandomElement() + " " + Math.RandomIntInclusive(1, 4);
	}

	//------------------------------------------------------------------------------------------------
	//! The first call: comes with a tone.
	protected void Call(string text)
	{
		m_Director.GetRadio().Say(m_sCaller, text, m_sKey, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Say(string text)
	{
		m_Director.GetRadio().Say(m_sCaller, text, m_sKey);
	}

	//------------------------------------------------------------------------------------------------
	protected void SayAs(string speaker, string text)
	{
		m_Director.GetRadio().Say(speaker, text, m_sKey);
	}

	//------------------------------------------------------------------------------------------------
	protected void Main(string text, bool alert = false)
	{
		m_Director.GetRadio().Say(WADE_OS_RadioComponent.BASE, text, m_sKey, alert);
	}

	//------------------------------------------------------------------------------------------------
	//! Writes the tasking page. The grids of all noted places follow at its end.
	protected void Brief(string situation, string mission, string remarks)
	{
		string page = "<p><b>" + m_sTitle + "</b></p>";
		page = page + "<p>" + situation + "</p>";
		page = page + "<p><b>Your task:</b> " + mission + "</p>";
		if (!remarks.IsEmpty())
			page = page + "<p>" + remarks + "</p>";

		m_Director.ShowTasking(page);
	}

	//------------------------------------------------------------------------------------------------
	//! Grid and nearest name of a place.
	protected string Describe(vector place)
	{
		return string.Format("grid %1 (%2)", WADE_OS_Tools.Grid(place), GetSites().Near(place));
	}

	//------------------------------------------------------------------------------------------------
	protected string Grid(vector place)
	{
		return "grid " + WADE_OS_Tools.Grid(place);
	}

	//------------------------------------------------------------------------------------------------
	//! For points that have to be hit.
	protected string FineGrid(vector place)
	{
		return "grid " + WADE_OS_Tools.FineGrid(place);
	}

	//------------------------------------------------------------------------------------------------
	protected string Any(notnull array<string> texts)
	{
		return WADE_OS_Tools.Any(texts);
	}

	//------------------------------------------------------------------------------------------------
	// Reports
	//------------------------------------------------------------------------------------------------
	//! What a crew hears when it asks: where the enemy is, or where the crew is needed.
	void WriteReport(notnull WADE_OS_Aircraft asker, out string speaker, out string text)
	{
		vector from = asker.Where();
		string callsign = asker.GetCallsign();
		speaker = WADE_OS_RadioComponent.BASE;
		if (m_fDoubt > 0)
		{
			text = callsign + ", Main. " + Estimate(from);
			return;
		}

		string contacts;
		vector nearest;
		bool found = FindContacts(speaker, contacts, nearest);
		string name = "Main";
		if (speaker != WADE_OS_RadioComponent.BASE)
			name = speaker;

		if (m_Demolish && !m_Demolish.m_bDestroyed)
		{
			text = callsign + ", " + name + ". The " + m_Demolish.m_sName + " you have to destroy is at " + Describe(m_Demolish.m_vPlace) + ". From you: " + WADE_OS_Tools.Bearing(from, m_Demolish.m_vPlace) + ".";
			if (found)
				text = text + " " + contacts;

			return;
		}

		bool fight = m_eWant == WADE_OS_EWant.KILL || m_eWant == WADE_OS_EWant.STAY;
		vector friends;
		if (!found && fight && !m_bSecret && m_sCaller != WADE_OS_RadioComponent.BASE && FindFriends(friends))
		{
			speaker = m_sCaller;
			text = callsign + ", " + speaker + ". No contacts right now, but stay close. We're at " + Describe(friends) + ". From you: " + WADE_OS_Tools.Bearing(from, friends) + ".";
			return;
		}

		text = callsign + ", " + name + ". ";
		if (found && fight)
		{
			text = text + contacts + " From you: " + WADE_OS_Tools.Bearing(from, nearest) + ".";
			ShowSmoke(nearest);
			return;
		}

		text = text + DescribeWant() + " " + Describe(m_vFocus) + ". From you: " + WADE_OS_Tools.Bearing(from, m_vFocus) + ".";
		if (found && m_bFight)
			text = text + " " + contacts;
	}

	//------------------------------------------------------------------------------------------------
	//! What the crews should do at the place in focus.
	protected string DescribeWant()
	{
		if (m_eWant == WADE_OS_EWant.LAND)
			return "Land at";

		if (m_eWant == WADE_OS_EWant.HOVER)
			return "Go low and slow over";

		if (m_eWant == WADE_OS_EWant.PASS)
			return "Your next point is";

		if (m_eWant == WADE_OS_EWant.LOOK)
			return "Take a look at";

		if (m_eWant == WADE_OS_EWant.WAIT)
			return "Keep your eyes on";

		if (m_eWant == WADE_OS_EWant.STAY)
			return "No contacts right now. Stay near";

		return "No contacts right now. Keep watching";
	}

	//------------------------------------------------------------------------------------------------
	//! For things nobody has found yet: a guess that gets better every time somebody asks.
	protected string Estimate(vector from)
	{
		vector guess = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), m_fDoubt * Math.RandomFloat(0.3, 0.9));
		int doubt = Math.Round(m_fDoubt / 50) * 50;
		string text = "Nobody has eyes on it yet. Best estimate is " + Describe(guess) + ", give or take " + doubt + " meters.";
		if (vector.DistanceXZ(from, guess) < m_fDoubt)
			text = text + " You're right in the area.";
		else
			text = text + " From you: " + WADE_OS_Tools.Bearing(from, guess) + ".";

		m_fDoubt = Math.Max(m_fDoubt * 0.6, m_fLeastDoubt);
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Something has to be found first, or the next one of several.
	protected void SetSearch(float doubt, float least)
	{
		m_mTimers.Remove("eyes");
		m_fDoubt = doubt;
		m_fLeastDoubt = least;
	}

	//------------------------------------------------------------------------------------------------
	//! It has been found. From now on reports are exact.
	protected void EndSearch()
	{
		m_fDoubt = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! The troops on the ground talk the crews onto the enemy, without being asked.
	protected void TalkOn()
	{
		if (!m_bFight || m_bSecret || m_fDoubt > 0 || m_eWant != WADE_OS_EWant.KILL || !IsCrewNear(m_vFocus, 2600))
			return;

		if (!m_Director.GetRadio().IsQuiet())
			return;

		bool first = !m_Said.Contains("talkon");
		if (!first && !Every("talkon", 60))
			return;

		string speaker;
		string contacts;
		vector nearest;
		if (!FindContacts(speaker, contacts, nearest))
			return;

		// Main has nobody on the spot, so it speaks up once and then only when asked.
		if (!first && speaker == WADE_OS_RadioComponent.BASE)
			return;

		Once("talkon");
		Every("talkon", 60);
		SayAs(speaker, contacts);
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the nearest enemies into words.
	//! \param[out] nearest where the first group is
	protected bool FindContacts(out string speaker, out string text, out vector nearest)
	{
		speaker = WADE_OS_RadioComponent.BASE;
		if (m_bSecret)
			return false;

		WADE_OS_Contacts contacts = new WADE_OS_Contacts();
		CollectContacts(contacts);
		if (contacts.m_aGroups.IsEmpty())
			return false;

		vector observer;
		bool seen = FindObserver(contacts, observer);
		// Troops on the move only know what is right in front of them.
		if (!seen && m_fSpotRange < 1000)
			return false;

		if (!seen)
			observer = m_vFocus;

		WADE_OS_Contact first = contacts.GetNearest(observer);
		WADE_OS_Contact second = contacts.GetNearest(observer, first);
		nearest = first.m_vPlace;
		if (!seen)
		{
			// Something far from where the crews are needed only leads them away.
			if (m_eWant != WADE_OS_EWant.KILL && vector.DistanceXZ(first.m_vPlace, m_vFocus) > 2500)
				return false;

			if (second && vector.DistanceXZ(first.m_vPlace, second.m_vPlace) > 2500)
				second = null;

			text = "Enemy at " + Describe(first.m_vPlace) + ": " + first.Describe() + ".";
			if (second)
				text = text + " Another group " + Relate(first.m_vPlace, second) + " of that: " + second.Describe() + ", " + Grid(second.m_vPlace) + ".";

			return true;
		}

		string us = "us";
		string here = "We're";
		if (m_sCaller == WADE_OS_RadioComponent.BASE)
		{
			us = "our troops";
			here = "Our troops are";
		}

		speaker = m_sCaller;
		text = "Contact, " + Relate(observer, first) + " of " + us + ": " + first.Describe() + ", " + Grid(first.m_vPlace) + ".";
		if (vector.DistanceXZ(observer, first.m_vPlace) < 100)
			text = text + " That's danger close.";

		if (second && vector.DistanceXZ(observer, second.m_vPlace) < m_fSpotRange)
			text = text + " Second group, " + Relate(observer, second) + ": " + second.Describe() + ", " + Grid(second.m_vPlace) + ".";

		text = text + " " + here + " at " + Grid(observer) + ".";
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! "200 meters northwest"
	protected static string Relate(vector from, notnull WADE_OS_Contact group)
	{
		return WADE_OS_Tools.ExactRange(vector.DistanceXZ(from, group.m_vPlace)) + " " + WADE_OS_Tools.Compass(from, group.m_vPlace);
	}

	//------------------------------------------------------------------------------------------------
	//! Every living enemy, armed vehicle, manned gun and target that is still standing.
	protected void CollectContacts(notnull WADE_OS_Contacts contacts)
	{
		array<IEntity> told = {};
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (!ride.m_bHostile || !ride.IsReady())
				continue;

			int crew = ride.CountCrew();
			if (crew == 0)
				continue;

			vector place = ride.Where();
			bool mounted = !ride.m_Riders || ride.m_Riders.Alive() == 0 || ride.m_Riders.IsNear(place, 40);
			if (!mounted)
				contacts.AddMen(ride.m_Riders.Where(), ride.m_Riders.Alive());

			if (ride.IsWrecked())
			{
				if (mounted)
					contacts.AddMen(place, crew);

				continue;
			}

			contacts.AddThing(place, WADE_OS_Contacts.NameOf(ride.m_sPrefab));
			told.Insert(ride.m_Body);
		}

		foreach (WADE_OS_Target target : m_aTargets)
		{
			if (!target.m_bDestroyed && !target.m_bOurs && !told.Contains(target.m_Entity))
				contacts.AddThing(target.m_vPlace, target.m_sName);
		}

		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			if (squad.IsReady() && squad.Alive() > 0)
				contacts.AddMen(squad.Where(), squad.Alive());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The friendly troops on foot and in vehicles, dead or alive.
	protected void CollectFriends(notnull array<WADE_OS_Squad> eyes)
	{
		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			if (squad.m_sName != "medics")
				eyes.Insert(squad);
		}

		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (ride.m_Driver && ride.m_Driver.m_sFaction == m_US.m_sFaction)
				eyes.Insert(ride.m_Driver);

			if (ride.m_Gunner && ride.m_Gunner.m_sFaction == m_US.m_sFaction)
				eyes.Insert(ride.m_Gunner);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The friendly troops nearest to where the crews are needed, if any are still up.
	protected bool FindFriends(out vector place)
	{
		array<WADE_OS_Squad> eyes = {};
		CollectFriends(eyes);
		float best = 800;
		bool found;
		foreach (WADE_OS_Squad squad : eyes)
		{
			if (!squad.IsReady() || squad.Alive() == 0)
				continue;

			vector where = squad.Where();
			float distance = vector.DistanceXZ(where, m_vFocus);
			if (distance >= best)
				continue;

			best = distance;
			place = where;
			found = true;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! The friendly troops nearest to any enemy, if some are near enough to see one.
	protected bool FindObserver(notnull WADE_OS_Contacts contacts, out vector observer)
	{
		array<WADE_OS_Squad> eyes = {};
		CollectFriends(eyes);
		float best = m_fSpotRange;
		bool found;
		foreach (WADE_OS_Squad squad : eyes)
		{
			if (!squad.IsReady() || squad.Alive() == 0)
				continue;

			vector place = squad.Where();
			WADE_OS_Contact group = contacts.GetNearest(place);
			float distance = vector.DistanceXZ(place, group.m_vPlace);
			if (distance >= best)
				continue;

			best = distance;
			observer = place;
			found = true;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! Troops in a fight throw smoke for a crew that asks where they are.
	protected void ShowSmoke(vector enemy)
	{
		if (!m_bFight || m_aFriends.IsEmpty() || (m_eKind != WADE_OS_EKind.CONTACT && m_eKind != WADE_OS_EKind.DEFEND))
			return;

		if (m_Said.Contains("purple") && !Every("purple", 150))
			return;

		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			if (squad.Alive() == 0 || !IsCrewNear(squad.Where(), 2500))
				continue;

			Once("purple");
			Every("purple", 150);
			Smoke(WADE_OS_Prefabs.SMOKE_PURPLE, WADE_OS_Tools.Toward(squad.Where(), enemy, 6), 90);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	// Places. Names are private to the task, so two tasks never touch each other's notes.
	//------------------------------------------------------------------------------------------------
	//! Puts a place on the tasking page, or moves it. The crews read its grid there.
	protected void Note(string name, vector place, string text)
	{
		GetNotes().Set(m_sKey + "_" + name, place, text);
	}

	//------------------------------------------------------------------------------------------------
	protected void Forget(string name)
	{
		GetNotes().Remove(m_sKey + "_" + name);
	}

	//------------------------------------------------------------------------------------------------
	//! Words for a noted place, with its grid behind them.
	protected string Link(string name, string text)
	{
		return "<b>" + text + "</b> (" + At(name) + ")";
	}

	//------------------------------------------------------------------------------------------------
	//! Grid of a noted place.
	protected string At(string name)
	{
		vector place;
		if (!GetNotes().Find(m_sKey + "_" + name, place))
			return "";

		return Grid(place);
	}

	//------------------------------------------------------------------------------------------------
	// Forces
	//------------------------------------------------------------------------------------------------
	//! Friendly troops on foot. They are hard to kill for the first minutes of a fight and do not hit much, so the
	//! crews get their chance.
	protected WADE_OS_Squad AddFriends(string name, notnull array<ResourceName> soldiers, vector place, float heading, WADE_OS_ELayout layout = WADE_OS_ELayout.LINE, float spacing = 4)
	{
		WADE_OS_Squad squad = WADE_OS_Squad.Create(name, m_US.m_sFaction, place);
		squad.m_fProtected = 300;
		squad.m_eSkill = EAISkill.ROOKIE;
		squad.HoldFire(!m_bFight);
		m_aFriends.Insert(squad);
		GetQueue().AddSquad(squad, soldiers, place, heading, layout, spacing);
		squad.SetReach(60);
		return squad;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Squad AddEnemies(string name, notnull array<ResourceName> soldiers, vector place, float heading, WADE_OS_ELayout layout = WADE_OS_ELayout.LINE, float spacing = 4)
	{
		WADE_OS_Squad squad = WADE_OS_Squad.Create(name, m_Enemy.m_sFaction, place);
		squad.m_eSkill = m_Director.GetEnemySkill();
		squad.HoldFire(!m_bFight);
		m_aEnemies.Insert(squad);
		GetQueue().AddSquad(squad, soldiers, place, heading, layout, spacing);
		squad.SetReach(80);
		return squad;
	}

	//------------------------------------------------------------------------------------------------
	//! Enemy teams of up to five, spread over a circle. Each of them holds the place where it appears.
	protected void AddEnemyTeams(string name, int soldiers, vector place, float radius, float heading)
	{
		int number = 1;
		while (soldiers > 0)
		{
			int count = Math.Min(soldiers, 5);
			if (soldiers == 6)
				count = 3;

			soldiers -= count;
			vector spot = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(place, radius), 6);
			AddEnemies(name + " " + number, m_Enemy.Squad(count), spot, heading).Guard(spot, 15);
			number++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Enemies who stroll around a place until something wakes them up.
	protected WADE_OS_Squad AddPatrol(string name, int soldiers, vector place, float radius)
	{
		vector spot = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(place, radius), 6);
		WADE_OS_Squad patrol = AddEnemies(name, m_Enemy.Guards(soldiers), spot, Math.RandomFloat(0, 360), WADE_OS_ELayout.FILE, 4);
		patrol.SetPace(EMovementType.WALK);
		patrol.Roam(place, radius);
		return patrol;
	}

	//------------------------------------------------------------------------------------------------
	//! One more enemy team that comes from farther out and goes for a place.
	protected WADE_OS_Squad SendEnemyTeam(string name, int soldiers, vector from, vector target)
	{
		vector spot = WADE_OS_Tools.FindSpot(from, 12);
		WADE_OS_Squad team = AddEnemies(name, m_Enemy.Squad(soldiers), spot, WADE_OS_Tools.HeadingTo(spot, target), WADE_OS_ELayout.LINE, 6);
		team.Attack(target, 15);
		return team;
	}

	//------------------------------------------------------------------------------------------------
	//! People nobody shoots at, in any uniform: villagers, prisoners, guests under a white flag.
	protected WADE_OS_Squad AddNeutrals(string name, notnull array<ResourceName> people, vector place, float heading, WADE_OS_ELayout layout = WADE_OS_ELayout.LINE, float spacing = 3)
	{
		WADE_OS_Squad squad = WADE_OS_Squad.Create(name, m_Civilians.m_sFaction, place);
		squad.HoldFire(true);
		m_aBystanders.Insert(squad);
		GetQueue().AddSquad(squad, people, place, heading, layout, spacing);
		return squad;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Squad AddCivilians(string name, int count, vector place, float spacing = 12)
	{
		return AddNeutrals(name, WADE_OS_Side.Many(WADE_OS_Prefabs.CIV_ANY, count), place, 0, WADE_OS_ELayout.LOOSE, spacing);
	}

	//------------------------------------------------------------------------------------------------
	//! A vehicle with a driver, a gunner if it has a gun, and passengers.
	protected WADE_OS_Ride AddRide(notnull WADE_OS_Side side, string name, ResourceName prefab, vector place, float heading, bool driver = true, bool gunner = false, array<ResourceName> riders = null)
	{
		WADE_OS_Ride ride = new WADE_OS_Ride();
		ride.m_sName = name;
		ride.m_sPrefab = prefab;
		ride.m_vPlace = WADE_OS_Tools.Ground(place);
		ride.m_fHeading = heading;
		ride.m_bHostile = side == m_Enemy;
		m_aRides.Insert(ride);
		GetQueue().AddRide(ride);
		if (driver)
		{
			ride.m_Driver = AddCrew(side, name + " driver", ride);
			GetQueue().AddCrew(ride, ride.m_Driver, {side.m_sDriver}, ECompartmentType.PILOT);
		}

		if (gunner)
		{
			ride.m_Gunner = AddCrew(side, name + " gunner", ride);
			GetQueue().AddCrew(ride, ride.m_Gunner, {side.m_sGunner}, ECompartmentType.TURRET);
		}

		if (riders && !riders.IsEmpty())
		{
			ride.m_Riders = AddCrew(side, name + " squad", ride);
			GetQueue().AddCrew(ride, ride.m_Riders, riders, ECompartmentType.CARGO);
		}

		return ride;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Squad AddCrew(notnull WADE_OS_Side side, string name, notnull WADE_OS_Ride ride)
	{
		WADE_OS_Squad squad = WADE_OS_Squad.Create(name, side.m_sFaction, ride.m_vPlace);
		squad.HoldFire(!m_bFight);
		if (side.m_sFaction == m_US.m_sFaction)
			squad.m_fProtected = 300;
		else if (side.m_sFaction == m_Enemy.m_sFaction)
			squad.m_eSkill = m_Director.GetEnemySkill();

		return squad;
	}

	//------------------------------------------------------------------------------------------------
	//! A gun on the ground with a soldier behind it.
	protected WADE_OS_Ride AddGun(notnull WADE_OS_Side side, string name, ResourceName prefab, vector place, float heading)
	{
		return AddRide(side, name, prefab, place, heading, false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Heavy weapons against aircraft, as many as the mission settings allow. Returns nothing on the easiest setting.
	protected WADE_OS_Ride AddAirDefense(vector place, float heading)
	{
		int level = m_Director.GetAirDefense();
		if (level <= 0)
			return null;

		if (level == 1)
			return AddGun(m_Enemy, "heavy machine gun", WADE_OS_Prefabs.GUN_NSV, WADE_OS_Tools.FindSpot(place, 6, 1.5), heading);

		return AddGun(m_Enemy, "anti-aircraft gun", WADE_OS_Prefabs.GUN_ZU23, WADE_OS_Tools.FindSpot(place, 8, 2.5), heading);
	}

	//------------------------------------------------------------------------------------------------
	//! Vehicles one behind another on a road. Those with a gun get a gunner.
	//! \param[in] start meters from the start of the road to the first vehicle
	//! \param[in] riders soldiers in each truck
	protected WADE_OS_Column AddColumn(notnull WADE_OS_Side side, string name, notnull array<ResourceName> prefabs, notnull WADE_OS_Road road, float start, int riders = 0)
	{
		WADE_OS_Column column = new WADE_OS_Column();
		foreach (int index, ResourceName prefab : prefabs)
		{
			float heading;
			vector place = WADE_OS_Tools.PointAlong(road.m_aPoints, start - index * 22, heading);
			bool gun = side.m_aGunCars.Contains(prefab) || side.m_aArmor.Contains(prefab);
			array<ResourceName> squad = {};
			if (riders > 0 && side.m_aTrucks.Contains(prefab))
				squad = side.Squad(riders);

			column.m_aRides.Insert(AddRide(side, name + " " + (index + 1), prefab, place, heading, true, gun, squad));
		}

		m_aColumns.Insert(column);
		return column;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity AddProp(ResourceName prefab, vector place, float heading)
	{
		IEntity prop = WADE_OS_Tools.SpawnOnGround(prefab, place, heading);
		if (prop)
			m_aProps.Insert(prop);

		return prop;
	}

	//------------------------------------------------------------------------------------------------
	//! Tent, ambulance and two medics, for tasks that end with somebody in good hands.
	protected void AddAidStation(vector place, float heading)
	{
		AddProp(WADE_OS_Prefabs.TENT_MEDICAL_US, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(place, heading, 34), 10, 4), heading);
		AddRide(m_US, "ambulance", WADE_OS_Prefabs.US_AMBULANCE, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(place, heading + 25, 36), 6, 2.5), heading + 90, false);
		vector spot = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(place, heading, 26), 6);
		AddFriends("medics", {m_US.m_sMedic, m_US.m_sMedic, m_US.m_sRifleman}, spot, heading + 180);
	}

	//------------------------------------------------------------------------------------------------
	//! Something that has to be destroyed. A blast of its own makes it plain that it went up.
	protected WADE_OS_Target AddTarget(string name, ResourceName prefab, vector place, float heading, ResourceName blast = "")
	{
		WADE_OS_Target target = new WADE_OS_Target();
		target.m_sName = name;
		target.m_sBlast = blast;
		target.m_vPlace = WADE_OS_Tools.Ground(place);
		target.m_Entity = WADE_OS_Tools.SpawnOnGround(prefab, place, heading);
		WADE_OS_Tools.SetHandBrake(target.m_Entity, true);
		m_aTargets.Insert(target);
		return target;
	}

	//------------------------------------------------------------------------------------------------
	//! Makes a vehicle count as a target.
	protected WADE_OS_Target TargetRide(notnull WADE_OS_Ride ride, ResourceName blast = "")
	{
		WADE_OS_Target target = new WADE_OS_Target();
		target.m_sName = ride.m_sName;
		target.m_sBlast = blast;
		target.m_vPlace = ride.m_vPlace;
		target.m_Entity = ride.m_Body;
		m_aTargets.Insert(target);
		return target;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateUnits(float seconds)
	{
		UpdateSquads(m_aFriends, seconds);
		UpdateSquads(m_aEnemies, seconds);
		UpdateSquads(m_aBystanders, seconds);
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			ride.SetAwake(IsCrewNear(ride.Where(), WAKE_RANGE) || ride.CanDrive());
			ride.Update(seconds);
		}

		foreach (WADE_OS_Column column : m_aColumns)
		{
			column.Update();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSquads(notnull array<ref WADE_OS_Squad> squads, float seconds)
	{
		foreach (WADE_OS_Squad squad : squads)
		{
			if (!squad.IsAwake() && IsCrewNear(squad.Where(), WAKE_RANGE))
				squad.SetAwake(true);

			squad.Update(seconds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateTargets()
	{
		foreach (WADE_OS_Target target : m_aTargets)
		{
			if (target.m_bDestroyed)
				continue;

			if (target.m_Entity)
				target.m_vPlace = target.m_Entity.GetOrigin();

			if (!WADE_OS_Tools.IsWrecked(target.m_Entity))
				continue;

			target.m_bDestroyed = true;
			if (!target.m_sBlast.IsEmpty())
				Blast(target.m_sBlast, target.m_vPlace);

			AddProp(WADE_OS_Prefabs.FIRE_MEDIUM, target.m_vPlace, 0);
			OnTargetDestroyed(target);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody comments on a target that went up, as long as there are more.
	protected void ReportTargets(string speaker)
	{
		int left = CountTargetsLeft();
		if (left == 0)
			return;

		SayAs(speaker, Any({"We felt that one from here. " + left + " to go.", "Good secondary explosion, Saber. " + left + " left.", "Copy a big one. Keep at it, " + left + " more."}));
	}

	//------------------------------------------------------------------------------------------------
	protected int CountTargetsLeft()
	{
		int count;
		foreach (WADE_OS_Target target : m_aTargets)
		{
			if (!target.m_bDestroyed)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! First target still standing, for whatever needs a place to look at.
	protected vector GetNextTarget()
	{
		foreach (WADE_OS_Target target : m_aTargets)
		{
			if (!target.m_bDestroyed)
				return target.m_vPlace;
		}

		return m_vFocus;
	}

	//------------------------------------------------------------------------------------------------
	//! Both sides open fire.
	protected void StartFight()
	{
		m_bFight = true;
		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			squad.HoldFire(false);
		}

		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			squad.HoldFire(false);
		}

		foreach (WADE_OS_Ride ride : m_aRides)
		{
			ride.HoldFire(false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static int CountAlive(notnull array<ref WADE_OS_Squad> squads)
	{
		int count;
		foreach (WADE_OS_Squad squad : squads)
		{
			count += squad.Alive();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected static float ShareAlive(notnull array<ref WADE_OS_Squad> squads)
	{
		int start;
		foreach (WADE_OS_Squad squad : squads)
		{
			start += squad.m_iStart;
		}

		if (start == 0)
			return 0;

		return CountAlive(squads) / (float) start;
	}

	//------------------------------------------------------------------------------------------------
	//! The enemy infantry of this task is no longer a threat. A last man in a ditch does not hold anything up.
	protected bool AreEnemiesBeaten(float share = 0.3)
	{
		return ShareAlive(m_aEnemies) <= share;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AreFriendsBroken(float share = 0.35)
	{
		return !m_aFriends.IsEmpty() && ShareAlive(m_aFriends) <= share;
	}

	//------------------------------------------------------------------------------------------------
	//! All friendly squads advance on a place.
	protected void SendFriends(vector place)
	{
		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			squad.m_fProtected = Math.Max(squad.m_fProtected, 150);
			squad.SetSkill(EAISkill.REGULAR);
			squad.Attack(place, 12);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool AreFriendsAt(vector place, float radius)
	{
		foreach (WADE_OS_Squad squad : m_aFriends)
		{
			if (squad.Alive() > 0 && squad.IsNear(place, radius))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Sends all enemies on foot against a place again, because an attack order ends once the place is reached.
	protected void PressAttack(vector place, float seconds)
	{
		if (!Every("attack", seconds))
			return;

		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			if (squad.Alive() > 0 && !squad.IsNear(place, 30))
				squad.Attack(place, 12);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A friendly column stops for enemies near its road and drives on once they are beaten.
	protected void DriveCarefully(notnull WADE_OS_Column column, float radius = 330)
	{
		bool danger = CountEnemiesNear(column.Where(), radius) > 1;
		if (danger && !column.IsHalted())
		{
			column.Halt();
			Say(Any({"Contact, contact! We're stopping. Saber, get them off us!", "We're taking fire! All vehicles halt. Saber, we need you here now!"}));
		}
		else if (column.IsHalted() && Lasts("clear", !danger, 8))
		{
			column.Go();
			Say(Any({"That did it. We're rolling again.", "Fire has stopped. Mounting up, we're moving."}));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Tells the crews how much time is left at five, three and one minutes.
	//! \param[in] text line with %1 where the time goes
	protected void CountDown(float deadline, string speaker, string text)
	{
		array<int> marks = {5, 3, 1};
		foreach (int mark : marks)
		{
			float left = deadline - m_fClock;
			if (left > mark * 60 || left < mark * 60 - 20 || !Once("countdown" + mark))
				continue;

			string time = mark.ToString() + " minutes";
			if (mark == 1)
				time = "one minute";

			SayAs(speaker, string.Format(text, time));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountEnemiesNear(vector place, float radius)
	{
		int count;
		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			count += squad.CountNear(place, radius);
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Middle of the nearest living enemy squad, so calls can point at it.
	protected bool FindNearestEnemy(vector place, out vector enemy)
	{
		float best = float.MAX;
		foreach (WADE_OS_Squad squad : m_aEnemies)
		{
			if (squad.Alive() == 0)
				continue;

			float distance = vector.DistanceXZ(squad.Where(), place);
			if (distance >= best)
				continue;

			best = distance;
			enemy = squad.Where();
		}

		return best < float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Fewer enemies for a lone crew.
	protected int Scale(int soldiers)
	{
		if (GetFlight().CountCrewed() > 1)
			return soldiers;

		return Math.Max(Math.Round(soldiers * 0.7), 1);
	}

	//------------------------------------------------------------------------------------------------
	// Crews
	//------------------------------------------------------------------------------------------------
	protected bool IsCrewNear(vector place, float radius)
	{
		return GetFlight().IsNear(place, radius);
	}

	//------------------------------------------------------------------------------------------------
	//! True once a crew has had its eyes on a place long enough. The time adds up over several looks.
	protected bool IsSeen(string word, vector place, float range, float seconds)
	{
		float seen;
		m_mTimers.Find(word, seen);
		if (seen >= seconds)
			return true;

		if (!GetFlight().GetWatcher(place, range))
			return false;

		seen += 1;
		m_mTimers.Set(word, seen);
		return seen >= seconds;
	}

	//------------------------------------------------------------------------------------------------
	//! Counts low and fast passes over a place. A crew has to leave before the next pass counts.
	//! \param[in] speed kilometers per hour
	protected int CountPasses(vector place, float radius, float height, float speed)
	{
		bool over;
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (aircraft.DistanceTo(place) < radius && aircraft.GetHeight() < height && aircraft.GetSpeed() > speed)
				over = true;
		}

		if (over && !m_bOverhead)
			m_iPasses++;

		m_bOverhead = over;
		return m_iPasses;
	}

	//------------------------------------------------------------------------------------------------
	//! A player on foot is within a few steps of a place.
	protected bool IsPlayerAt(vector place, float radius)
	{
		array<IEntity> players = {};
		WADE_OS_Tools.CollectPlayers(players);
		foreach (IEntity player : players)
		{
			if (!WADE_OS_Tools.IsSeated(player) && vector.Distance(player.GetOrigin(), place) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	// Cargo and passengers
	//------------------------------------------------------------------------------------------------
	//! A Kiowa has stood at a place long enough to get something strapped on. It is the carrier from then on.
	protected bool IsLoaded(vector place, float radius, float seconds)
	{
		WADE_OS_Aircraft aircraft = GetFlight().GetLanded(place, radius);
		if (!Lasts("load", aircraft != null, seconds))
			return false;

		m_Carrier = aircraft;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The carrier stands at a place, or hovers right above it, long enough to get rid of its load.
	protected bool IsUnloaded(vector place, float radius, float seconds)
	{
		bool there = m_Carrier.DistanceTo(place) < radius && m_Carrier.GetHeight() < 7 && m_Carrier.GetSpeed() < 12;
		return Lasts("unload", there, seconds);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody who waits for a Kiowa.
	protected WADE_OS_Passenger AddPassenger(string name, ResourceName prefab, vector place, float heading)
	{
		WADE_OS_Passenger passenger = new WADE_OS_Passenger();
		passenger.m_sPrefab = prefab;
		passenger.m_Squad = AddFriends(name, {prefab}, place, heading);
		passenger.m_Squad.HoldFire(true);
		return passenger;
	}

	//------------------------------------------------------------------------------------------------
	//! A passenger walks to the Kiowa that landed near him and climbs on. True once he is aboard.
	protected bool IsPickedUp(notnull WADE_OS_Passenger passenger, float radius = 50)
	{
		if (passenger.m_Carrier)
			return true;

		WADE_OS_Aircraft aircraft = GetFlight().GetLanded(passenger.m_Squad.Where(), radius);
		if (!aircraft)
		{
			passenger.m_fWaited = 0;
			return false;
		}

		if (passenger.m_fWaited == 0)
			passenger.m_Squad.MoveTo(aircraft.Where(), 3);

		passenger.m_fWaited += 1;
		if (passenger.m_fWaited < 15 && !passenger.m_Squad.IsNear(aircraft.Where(), 4.5))
			return false;

		passenger.Board(aircraft);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The Kiowa with the passenger stands at a place, and he climbs off.
	protected bool IsSetDown(notnull WADE_OS_Passenger passenger, vector place, float radius = 50)
	{
		if (!passenger.m_Carrier || !passenger.m_Carrier.IsLanded() || passenger.m_Carrier.DistanceTo(place) > radius)
			return false;

		passenger.GetOff(GetQueue());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds a crew needs to a place at cruise speed, for deadlines that are fair from anywhere.
	protected float GetFlightTime(vector place)
	{
		return Math.Min(GetFlight().DistanceTo(place), 9000) / 45;
	}

	//------------------------------------------------------------------------------------------------
	// Effects
	//------------------------------------------------------------------------------------------------
	protected void Smoke(ResourceName prefab, vector place, float seconds)
	{
		WADE_OS_Smoke smoke = new WADE_OS_Smoke();
		smoke.m_sPrefab = prefab;
		smoke.m_vPlace = WADE_OS_Tools.Ground(place);
		smoke.m_fLeft = seconds;
		m_aSmokes.Insert(smoke);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSmokes(float seconds)
	{
		for (int i = m_aSmokes.Count() - 1; i >= 0; i--)
		{
			WADE_OS_Smoke smoke = m_aSmokes[i];
			smoke.m_fLeft -= seconds;
			smoke.m_fNext -= seconds;
			if (smoke.m_fNext <= 0 && smoke.m_fLeft > 0)
			{
				smoke.m_fNext = WADE_OS_Smoke.LASTS;
				WADE_OS_Tools.SpawnAt(smoke.m_sPrefab, smoke.m_vPlace, 0);
			}

			if (smoke.m_fLeft <= 0)
				m_aSmokes.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One shell that lands somewhere within a circle.
	protected void Shell(vector place, float radius, bool heavy = false)
	{
		vector impact = WADE_OS_Tools.Scatter(place, radius);
		if (heavy)
			Blast(WADE_OS_Prefabs.BLAST_LARGE, impact);
		else
			Blast(WADE_OS_Prefabs.BLAST_SMALL, impact);
	}

	//------------------------------------------------------------------------------------------------
	protected void Blast(ResourceName prefab, vector place)
	{
		WADE_OS_Tools.SpawnAt(prefab, WADE_OS_Tools.Ground(place) + "0 0.5 0", 0);
	}
}
