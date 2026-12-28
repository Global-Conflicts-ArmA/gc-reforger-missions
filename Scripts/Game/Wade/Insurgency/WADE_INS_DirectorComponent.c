[ComponentEditorProps(category: "GC Missions/Wade", description: "Insurgency: hides the caches, wakes the towns around the players and keeps track of what the platoon knows.")]
class WADE_INS_DirectorComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Insurgency: the mission itself. Runs on the server only.
class WADE_INS_DirectorComponent : SCR_BaseGameModeComponent
{
	protected static const int TICK_MS = 250;
	protected static const int PER_SECOND = 4;
	protected static const int STATUS_ORDER = 1;
	protected static const float STRAY_RANGE = 900;

	[Attribute("", UIWidgets.Object, "Numbers of the mission.")]
	protected ref WADE_INS_Settings m_Settings;

	[Attribute("", UIWidgets.Object, "Towns with red squares.")]
	protected ref array<ref WADE_INS_Town> m_aTowns;

	[Attribute("", UIWidgets.EditBox, "Names of entities in the middle of the camps in the hills. Some of them are held each time.")]
	protected ref array<string> m_aCamps;

	[Attribute("", UIWidgets.ResourceNamePicker, "Civilians, picked at random.", "et")]
	protected ref array<ResourceName> m_aCivilians;

	[Attribute("INS_Base", UIWidgets.EditBox, "Name of an entity where reinforcements arrive on the airfield. Its heading is theirs.")]
	protected string m_sBase;

	[Attribute("INS_Holding", UIWidgets.EditBox, "Name of an entity where the platoon brings prisoners, hostages and bodies.")]
	protected string m_sHolding;

	[Attribute("INS_Interpreter", UIWidgets.EditBox, "Part of the file name of the interpreter's character. People tell the interpreter everything.")]
	protected string m_sInterpreter;

	protected static WADE_INS_DirectorComponent s_Instance;

	protected ref WADE_INS_Players m_Players = new WADE_INS_Players();
	protected ref WADE_INS_Map m_Map = new WADE_INS_Map();
	protected ref WADE_INS_Intel m_Intel;
	protected ref WADE_INS_Custody m_Custody;
	protected ref WADE_INS_Respawn m_Respawn;
	protected ref array<ref WADE_INS_Cache> m_aCaches = {};
	protected ref array<ref WADE_INS_Bomb> m_aBombs = {};
	protected ref array<ref WADE_INS_Stronghold> m_aStrongholds = {};
	protected ref array<ref WADE_INS_Situation> m_aSituations = {};
	//! Attackers, and men left over from places that are done.
	protected ref array<ref WADE_INS_Squad> m_aStrays = {};
	protected vector m_vBase;
	protected float m_fBaseHeading;
	protected vector m_vHolding;
	protected bool m_bRunning;
	protected bool m_bFailed;
	protected bool m_bPageChanged;
	protected int m_iTick;
	protected int m_iScore;
	protected int m_iTurn;
	protected float m_fUntilFillAgain;

	//------------------------------------------------------------------------------------------------
	static WADE_INS_DirectorComponent GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	bool IsRunning()
	{
		return m_bRunning;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Settings GetSettings()
	{
		return m_Settings;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Players GetPlayers()
	{
		return m_Players;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Map GetMap()
	{
		return m_Map;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Intel GetIntel()
	{
		return m_Intel;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Custody GetCustody()
	{
		return m_Custody;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Respawn GetRespawn()
	{
		return m_Respawn;
	}

	//------------------------------------------------------------------------------------------------
	vector GetBase()
	{
		return m_vBase;
	}

	//------------------------------------------------------------------------------------------------
	vector GetHoldingPoint()
	{
		return m_vHolding;
	}

	//------------------------------------------------------------------------------------------------
	vector GetRespawnPoint()
	{
		return m_vBase;
	}

	//------------------------------------------------------------------------------------------------
	float GetRespawnHeading()
	{
		return m_fBaseHeading;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName GetCivilian()
	{
		return m_aCivilians.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	bool IsWon()
	{
		return m_bRunning && CountCachesLeft() == 0;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLost()
	{
		return m_bRunning && m_Respawn.IsLost();
	}

	//------------------------------------------------------------------------------------------------
	protected int CountCachesLeft()
	{
		int count;
		foreach (WADE_INS_Cache cache : m_aCaches)
		{
			if (cache.IsOpen())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Start
	//------------------------------------------------------------------------------------------------
	protected bool Begin()
	{
		IEntity base = GetGame().GetWorld().FindEntityByName(m_sBase);
		IEntity holding = GetGame().GetWorld().FindEntityByName(m_sHolding);
		if (!base || !holding || !m_Settings || !m_aTowns || m_aTowns.IsEmpty() || !m_aCivilians || m_aCivilians.IsEmpty())
		{
			Print("WADE_INS | Base, holding point, settings, towns or civilians missing", LogLevel.ERROR);
			return false;
		}

		m_vBase = base.GetOrigin();
		m_fBaseHeading = base.GetYawPitchRoll()[0];
		m_vHolding = holding.GetOrigin();
		m_Intel = new WADE_INS_Intel(this);
		m_Custody = new WADE_INS_Custody(this);
		m_Respawn = new WADE_INS_Respawn(this);
		m_Map.FindShapes();
		WADE_INS_Tools.MakeCiviliansNeutral();
		foreach (WADE_INS_Town town : m_aTowns)
		{
			town.Begin(this);
		}

		HidePeopleAndCaches();
		HoldCamps();
		PlantBombs();
		m_Respawn.Begin();
		m_bRunning = !m_aCaches.IsEmpty();
		PlanFillAgain();
		PrintFormat("WADE_INS | Start: %1 towns, %2 caches, %3 bombs, %4 camps, %5 people to find", m_aTowns.Count(), m_aCaches.Count(), m_aBombs.Count(), m_aStrongholds.Count(), m_aSituations.Count());
		ShowPage();
		return m_bRunning;
	}

	//------------------------------------------------------------------------------------------------
	//! Every secret gets a square of its own, away from the others if possible.
	protected void HidePeopleAndCaches()
	{
		array<WADE_INS_Square> squares = {};
		foreach (WADE_INS_Town town : m_aTowns)
		{
			foreach (WADE_INS_Square square : town.GetSquares())
			{
				if (vector.DistanceXZ(square.GetCenter(), m_vBase) >= m_Settings.m_fSecretDistance)
					squares.Insert(square);
			}
		}

		WADE_INS_Houses houses = new WADE_INS_Houses();
		array<vector> used = {};
		int wanted = m_Settings.m_iCaches + 2;
		for (int i = 0; i < wanted; i++)
		{
			vector spot;
			float heading;
			WADE_INS_Square place = FindRoom(houses, squares, used, spot, heading);
			if (!place)
			{
				Print("WADE_INS | Not enough houses with rooms", LogLevel.ERROR);
				return;
			}

			if (i < m_Settings.m_iCaches)
				HideCache(place, spot, heading);
			else
				HidePerson(place, spot, heading, i == m_Settings.m_iCaches);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Square FindRoom(WADE_INS_Houses houses, notnull array<WADE_INS_Square> squares, notnull array<vector> used, out vector spot, out float heading)
	{
		// The first half of the tries wants to be away from the others.
		for (int i = 0; i < 40 && !squares.IsEmpty(); i++)
		{
			int pick = squares.GetRandomIndex();
			WADE_INS_Square square = squares[pick];
			if (i < 20 && IsNear(square.GetCenter(), used, m_Settings.m_fSecretSpacing))
				continue;

			squares.Remove(pick);
			if (!houses.FindRoom(square.GetCenter(), m_Settings.m_fSquare * 0.5, spot, heading))
				continue;

			used.Insert(square.GetCenter());
			return square;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsNear(vector place, notnull array<vector> others, float radius)
	{
		foreach (vector other : others)
		{
			if (vector.DistanceXZ(place, other) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void HideCache(WADE_INS_Square square, vector spot, float heading)
	{
		WADE_INS_Cache cache = new WADE_INS_Cache(this, "INS_Cache_" + m_aCaches.Count(), spot);
		if (!cache.Place(heading))
			return;

		m_aCaches.Insert(cache);
		m_Intel.Add(cache);
		square.AddGuards(5);
		PrintFormat("WADE_INS | Cache at %1", spot);
	}

	//------------------------------------------------------------------------------------------------
	protected void HidePerson(WADE_INS_Square square, vector spot, float heading, bool hostage)
	{
		WADE_INS_Situation situation;
		if (hostage)
			situation = new WADE_INS_HostageSituation(this, "INS_Hostage", spot);
		else
			situation = new WADE_INS_CommanderSituation(this, "INS_Commander", spot);

		situation.SetHeading(heading);
		m_aSituations.Insert(situation);
		m_Intel.Add(situation);
		square.AddGuards(4);
		PrintFormat("WADE_INS | %1 at %2", situation.GetLabel(), spot);
	}

	//------------------------------------------------------------------------------------------------
	protected void HoldCamps()
	{
		array<string> camps = {};
		camps.Copy(m_aCamps);
		while (m_aStrongholds.Count() < m_Settings.m_iStrongholds && !camps.IsEmpty())
		{
			int pick = camps.GetRandomIndex();
			string name = camps[pick];
			camps.Remove(pick);
			IEntity camp = GetGame().GetWorld().FindEntityByName(name);
			if (!camp)
			{
				PrintFormat("WADE_INS | Camp missing: %1", name, level: LogLevel.ERROR);
				continue;
			}

			WADE_INS_Stronghold stronghold = new WADE_INS_Stronghold(this, name + "_Mark", camp.GetOrigin());
			stronghold.SetMen(Math.RandomIntInclusive(8, 11));
			m_aStrongholds.Insert(stronghold);
			m_Intel.Add(stronghold);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Beside the roads between the towns, never close to each other or to the airfield.
	protected void PlantBombs()
	{
		array<vector> places = {};
		array<float> headings = {};
		foreach (WADE_INS_Town town : m_aTowns)
		{
			CollectRoadsides(town.GetCenter(), places, headings);
		}

		for (int i = 0; i < 400 && m_aBombs.Count() < m_Settings.m_iBombs && !places.IsEmpty(); i++)
		{
			int pick = places.GetRandomIndex();
			vector place = places[pick];
			float heading = headings[pick];
			places.Remove(pick);
			headings.Remove(pick);
			if (IsBombNear(place, 450))
				continue;

			WADE_INS_Bomb bomb = new WADE_INS_Bomb(this, "INS_Bomb_" + m_aBombs.Count(), place);
			if (!bomb.Place(heading))
				return;

			m_aBombs.Insert(bomb);
			m_Intel.Add(bomb);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBombNear(vector place, float radius)
	{
		foreach (WADE_INS_Bomb bomb : m_aBombs)
		{
			if (vector.DistanceXZ(bomb.GetPlace(), place) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectRoadsides(vector center, notnull array<vector> places, notnull array<float> headings)
	{
		ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld || !aiWorld.GetRoadNetworkManager())
			return;

		vector reach = "700 0 700";
		array<BaseRoad> roads = {};
		aiWorld.GetRoadNetworkManager().GetRoadsInAABB(center - reach - "0 1000 0", center + reach + "0 1000 0", roads);
		foreach (BaseRoad road : roads)
		{
			array<vector> points = {};
			road.GetPoints(points);
			for (int i = 1, count = points.Count(); i < count; i++)
			{
				vector point = points[i];
				if (vector.DistanceXZ(point, center) > 700 || vector.DistanceXZ(point, m_vBase) < 1000)
					continue;

				float heading = WADE_INS_Tools.HeadingTo(points[i - 1], point);
				float side = 90;
				if (WADE_INS_Tools.Chance(0.5))
					side = -90;

				places.Insert(WADE_INS_Tools.Offset(point, heading + side, road.GetWidth() * 0.5 + 0.8));
				headings.Insert(heading);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Course of the mission
	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (m_bFailed || !manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		float seconds = TICK_MS * 0.001;
		m_Players.Update(seconds);
		if (!m_bRunning)
		{
			m_bFailed = !Begin();
			return;
		}

		foreach (WADE_INS_Bomb bomb : m_aBombs)
		{
			bomb.Watch();
		}

		SpawnOne(seconds);
		m_iTick++;
		if (m_iTick % PER_SECOND == 0)
			UpdateSecond();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSecond()
	{
		foreach (WADE_INS_Town town : m_aTowns)
		{
			town.Update();
			if (m_iTick % (PER_SECOND * 10) == 0)
				town.Stroll();
		}

		foreach (WADE_INS_Cache cache : m_aCaches)
		{
			cache.Update();
		}

		foreach (WADE_INS_Stronghold stronghold : m_aStrongholds)
		{
			stronghold.Update();
		}

		foreach (WADE_INS_Situation situation : m_aSituations)
		{
			situation.Update();
		}

		FillAgain();
		UpdateStrays();
		m_Custody.Update();
		m_Respawn.Update();
		if (m_bPageChanged)
			WritePage();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanFillAgain()
	{
		m_fUntilFillAgain = m_Settings.m_fFillAgain * 60 * Math.RandomFloat(0.6, 1.4);
	}

	//------------------------------------------------------------------------------------------------
	//! Now and then insurgents move back into a few squares the platoon has left. Less often where the people like the platoon.
	protected void FillAgain()
	{
		if (m_Settings.m_fFillAgain <= 0)
			return;

		m_fUntilFillAgain -= 1;
		if (m_fUntilFillAgain > 0)
			return;

		PlanFillAgain();
		array<WADE_INS_Square> squares = {};
		foreach (WADE_INS_Town town : m_aTowns)
		{
			foreach (WADE_INS_Square square : town.GetSquares())
			{
				if (square.CanFillAgain())
					squares.Insert(square);
			}
		}

		if (squares.IsEmpty())
			return;

		WADE_INS_Square first = squares.GetRandomElement();
		if (WADE_INS_Tools.Chance(first.GetTown().m_fFeeling * 0.007))
			return;

		int left = Math.RandomIntInclusive(1, 3);
		foreach (WADE_INS_Square near : squares)
		{
			if (left == 0)
				break;

			if (vector.DistanceXZ(near.GetCenter(), first.GetCenter()) > m_Settings.m_fSquare * 1.6)
				continue;

			near.FillAgain();
			left--;
		}

		ShowPage();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStrays()
	{
		for (int i = m_aStrays.Count() - 1; i >= 0; i--)
		{
			WADE_INS_Squad squad = m_aStrays[i];
			squad.Update();
			if (squad.CountLeft() > 0 && m_Players.GetDistance(squad.GetPosition()) < STRAY_RANGE)
			{
				if (m_iTick % (PER_SECOND * 60) == 0)
					Pursue(squad);

				continue;
			}

			squad.Remove();
			m_aStrays.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Pursue(WADE_INS_Squad squad)
	{
		WADE_INS_Player prey = m_Players.FindNearest(squad.GetPosition());
		if (prey)
			squad.Redirect(prey.m_vPosition);
	}

	//------------------------------------------------------------------------------------------------
	//! Adds one person per tick, taking turns between everybody who still waits for somebody.
	protected void SpawnOne(float seconds)
	{
		array<WADE_INS_Squad> waiting = {};
		int fighters = CollectSquads(waiting);
		m_iTurn++;
		if (m_iTurn % 3 == 0)
		{
			SpawnCivilian();
			return;
		}

		if (waiting.IsEmpty() || fighters >= m_Settings.m_iMostFighters)
			return;

		// Every other time the squad closest to the players, so nobody walks into empty squares.
		if (m_iTurn % 2 == 0)
		{
			WADE_INS_Squad closest = FindClosest(waiting);
			closest.SpawnNext(seconds * 3);
			return;
		}

		// The patience of a squad runs with its own turns, so make up for the others'.
		WADE_INS_Squad squad = waiting[m_iTurn % waiting.Count()];
		squad.SpawnNext(seconds * waiting.Count() * 3);
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Squad FindClosest(notnull array<WADE_INS_Squad> squads)
	{
		float nearest = float.MAX;
		WADE_INS_Squad found = squads[0];
		foreach (WADE_INS_Squad squad : squads)
		{
			float distance = m_Players.GetDistance(squad.GetPosition());
			if (distance >= nearest)
				continue;

			nearest = distance;
			found = squad;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] waiting squads that are not complete yet
	//! \return insurgents on their feet
	protected int CollectSquads(notnull array<WADE_INS_Squad> waiting)
	{
		array<WADE_INS_Squad> squads = {};
		GetSquads(squads);
		int fighters;
		foreach (WADE_INS_Squad squad : squads)
		{
			fighters += squad.CountFit();
			if (squad.CountWaiting() > 0)
				waiting.Insert(squad);
		}

		return fighters;
	}

	//------------------------------------------------------------------------------------------------
	protected void GetSquads(notnull array<WADE_INS_Squad> squads)
	{
		foreach (WADE_INS_Town town : m_aTowns)
		{
			foreach (WADE_INS_Square square : town.GetSquares())
			{
				if (square.GetSquad())
					squads.Insert(square.GetSquad());
			}
		}

		foreach (WADE_INS_Stronghold stronghold : m_aStrongholds)
		{
			if (stronghold.GetSquad() && stronghold.IsOpen())
				squads.Insert(stronghold.GetSquad());
		}

		foreach (WADE_INS_Squad stray : m_aStrays)
		{
			squads.Insert(stray);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnCivilian()
	{
		int people;
		foreach (WADE_INS_Town counted : m_aTowns)
		{
			people += counted.CountPeople();
		}

		if (people >= m_Settings.m_iMostCivilians)
			return;

		int first = m_aTowns.GetRandomIndex();
		for (int i = 0, count = m_aTowns.Count(); i < count; i++)
		{
			WADE_INS_Town town = m_aTowns[(first + i) % count];
			if (town.SpawnNext())
				return;
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsEnemyNear(vector place, float radius)
	{
		array<WADE_INS_Squad> squads = {};
		GetSquads(squads);
		foreach (WADE_INS_Squad squad : squads)
		{
			if (squad.CountFitNear(place, radius) > 0)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! What happens to the platoon
	//------------------------------------------------------------------------------------------------
	//! Sends men from somewhere out of sight, from the direction of a town that isn't clear if there is one.
	void Attack(vector target, int men)
	{
		vector from = WADE_INS_Tools.Offset(target, Math.RandomFloat(0, 360), 450);
		float nearest = 3000;
		foreach (WADE_INS_Town town : m_aTowns)
		{
			foreach (WADE_INS_Square square : town.GetSquares())
			{
				float distance = vector.DistanceXZ(square.GetCenter(), target);
				if (square.IsClear() || distance < 250 || distance + Math.RandomFloat(0, 400) > nearest)
					continue;

				nearest = distance;
				from = WADE_INS_Tools.Offset(target, WADE_INS_Tools.HeadingTo(target, square.GetCenter()), Math.Min(distance, Math.RandomFloat(350, 550)));
			}
		}

		m_aStrays.Insert(new WADE_INS_Squad(this, men, from, 110, WADE_INS_EOrder.HUNT, target));
	}

	//------------------------------------------------------------------------------------------------
	void AddStray(WADE_INS_Squad squad)
	{
		if (squad)
			m_aStrays.Insert(squad);
	}

	//------------------------------------------------------------------------------------------------
	void AddScore(int points)
	{
		m_iScore += points;
		ShowPage();
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Town FindTown(vector place)
	{
		float nearest = float.MAX;
		WADE_INS_Town found;
		foreach (WADE_INS_Town town : m_aTowns)
		{
			float distance = vector.DistanceXZ(town.GetCenter(), place);
			if (distance >= nearest)
				continue;

			nearest = distance;
			found = town;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	void OnCacheDestroyed(WADE_INS_Cache cache)
	{
		AddScore(100);
		FindTown(cache.GetPlace()).ChangeFeeling(20);
		m_Intel.Log("Weapons cache destroyed at grid " + WADE_INS_Tools.Grid(cache.GetPlace()) + ".");
		if (CountCachesLeft() > 0)
			Attack(cache.GetPlace(), Math.RandomIntInclusive(5, 9));
	}

	//------------------------------------------------------------------------------------------------
	void OnStrongholdCleared(WADE_INS_Stronghold stronghold)
	{
		AddScore(150);
		FindTown(stronghold.GetPlace()).ChangeFeeling(15);
		m_Intel.Log("Insurgent camp cleared at grid " + WADE_INS_Tools.Grid(stronghold.GetPlace()) + ".");
		m_Intel.Give("Papers left behind in the camp", 100, 350);
	}

	//------------------------------------------------------------------------------------------------
	void OnQuestioned(IEntity person, IEntity user)
	{
		WADE_INS_Town town = FindTown(person.GetOrigin());
		bool interpreter = IsInterpreter(user);
		float chance = 0.2 + town.m_fFeeling * 0.006;
		if (!interpreter && !WADE_INS_Tools.Chance(chance))
		{
			// Word gets around faster where nobody likes the platoon.
			if (town.m_fFeeling < 30 && WADE_INS_Tools.Chance(0.12))
				Attack(person.GetOrigin(), Math.RandomIntInclusive(2, 4));

			Whisper(user, "This person has nothing to tell you.");
			return;
		}

		town.ChangeFeeling(1);
		if (!m_Intel.Give("A villager in " + town.m_sName + " says", 250, 1100))
			Whisper(user, "This person has nothing new to tell you.");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsInterpreter(IEntity user)
	{
		return user && user.GetPrefabData() && user.GetPrefabData().GetPrefabName().Contains(m_sInterpreter);
	}

	//------------------------------------------------------------------------------------------------
	void OnSearched(WADE_INS_EPerson person, IEntity user)
	{
		if (person == WADE_INS_EPerson.LEADER)
		{
			AddScore(30);
			m_Intel.Log("The insurgent commander is dead.");
			Whisper(user, "This is the commander you were looking for.");
			m_Intel.Give("Notes in the commander's pocket", 80, 250);
			return;
		}

		if (!WADE_INS_Tools.Chance(m_Settings.m_fSearchChance) || !m_Intel.Give("A map found on a dead insurgent shows", 150, 600))
			Whisper(user, "Nothing useful here.");
	}

	//------------------------------------------------------------------------------------------------
	//! A short message to one player.
	void Whisper(IEntity user, string text)
	{
		int player = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(player));
		GC_AdminSession session = GC_AdminSession.GetManager();
		if (controller && session)
			controller.DeliverAdminMessage(session.NextMessageId(), 0, "Mission", GC_EAdminMessageAudience.SELECTED_PLAYERS, text, true, false, true, "");
	}

	//------------------------------------------------------------------------------------------------
	override void OnControllableDestroyed(notnull SCR_InstigatorContextData instigatorContextData)
	{
		super.OnControllableDestroyed(instigatorContextData);
		IEntity victim = instigatorContextData.GetVictimEntity();
		if (!m_bRunning || !Replication.IsServer() || !victim)
			return;

		WADE_INS_PersonComponent person = WADE_INS_PersonComponent.Find(victim);
		if (!person)
			return;

		if (person.GetPerson() == WADE_INS_EPerson.FIGHTER)
		{
			m_Custody.AddDead(victim);
			return;
		}

		if (person.GetPerson() != WADE_INS_EPerson.CIVILIAN || instigatorContextData.GetKillerPlayerID() <= 0)
			return;

		WADE_INS_Town town = FindTown(victim.GetOrigin());
		town.ChangeFeeling(-12);
		AddScore(-5);
		m_Intel.Log("Civilians were hurt in " + town.m_sName + ". The people there trust you less.");
	}

	//------------------------------------------------------------------------------------------------
	//! Status page
	//------------------------------------------------------------------------------------------------
	void ShowPage()
	{
		m_bPageChanged = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WritePage()
	{
		m_bPageChanged = false;
		int total = m_aCaches.Count();
		int destroyed = total - CountCachesLeft();
		string page = string.Format("<h1>Status</h1><p>Weapons caches destroyed: %1 of %2</p><p>Score: %3</p>", destroyed, total, m_iScore);
		string towns;
		int squares;
		int clear;
		foreach (WADE_INS_Town town : m_aTowns)
		{
			squares += town.GetSquares().Count();
			clear += town.CountClear();
			if (!town.IsVisited())
				continue;

			towns += string.Format("<p>%1: %2 of %3 squares clear, people are %4</p>", town.m_sName, town.CountClear(), town.GetSquares().Count(), town.DescribeFeeling());
		}

		page += string.Format("<p>Squares clear: %1 of %2</p>", clear, squares);
		if (!towns.IsEmpty())
			page += "<h2>Towns</h2>" + towns;

		page += "<h2>Intel</h2>" + m_Intel.GetPage();
		GC_LobbyManager.GetManager().SetBriefing(STATUS_ORDER, "Status and Intel", page);
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		s_Instance = this;
		if (SCR_Global.IsEditMode() || !Replication.IsServer())
			return;

		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick);

		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}
}
