[ComponentEditorProps(category: "GC Missions/Wade", description: "Insurgency: hides the caches, wakes the towns around the players and keeps track of what the platoon knows.")]
class WADE_INS_DirectorComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Insurgency: the mission itself. Runs on the server only.
class WADE_INS_DirectorComponent : SCR_BaseGameModeComponent
{
	protected static const int TICK_MS = 250;
	protected static const int PER_SECOND = 4;
	protected static const int STATUS_ORDER = 6;
	protected static const float STRAY_RANGE = 900;
	protected static const float SURPRISE = 900; // New situations start at least this far from players
	protected static const float EARSHOT = 1500; // How far the interpreter hears the insurgents' radios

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
	protected ref WADE_INS_Morale m_Morale = new WADE_INS_Morale();
	protected ref WADE_INS_Motorpool m_Motorpool;
	protected ref array<ref WADE_INS_Cache> m_aCaches = {};
	protected ref array<ref WADE_INS_Bomb> m_aBombs = {};
	protected ref array<ref WADE_INS_Stronghold> m_aStrongholds = {};
	protected ref array<ref WADE_INS_Situation> m_aSituations = {};
	protected ref array<ref WADE_INS_Garrison> m_aGarrisons = {};
	protected ref array<ref WADE_INS_Checkpoint> m_aCheckpoints = {};
	//! Spots beside the roads and the direction of the road there.
	protected ref array<vector> m_aRoadsides = {};
	protected ref array<float> m_aRoadHeadings = {};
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
	protected float m_fUntilSituation;
	protected float m_fUntilCheckpoint;
	protected float m_fUntilChatter;
	protected int m_iPaid;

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
	WADE_INS_Morale GetMorale()
	{
		return m_Morale;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Cache FindCache(IEntity crates)
	{
		foreach (WADE_INS_Cache cache : m_aCaches)
		{
			if (cache.IsAbout(crates))
				return cache;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Bomb FindBomb(IEntity trash)
	{
		foreach (WADE_INS_Bomb bomb : m_aBombs)
		{
			if (bomb.IsAbout(trash))
				return bomb;
		}

		return null;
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
		return m_bRunning && m_iScore >= m_Settings.m_iPointsToWin;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLost()
	{
		return m_bRunning && m_Respawn.IsLost();
	}

	//------------------------------------------------------------------------------------------------
	int CountCachesLeft()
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
	//! All the caches of the mission, also the destroyed ones.
	int CountCaches()
	{
		return m_aCaches.Count();
	}

	//------------------------------------------------------------------------------------------------
	int CountCachesDestroyed()
	{
		return m_aCaches.Count() - CountCachesLeft();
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
		foreach (WADE_INS_Town town : m_aTowns)
		{
			town.Begin(this);
		}

		m_Motorpool = new WADE_INS_Motorpool(this);
		HidePeopleAndCaches();
		HoldCamps();
		HoldTowns();
		foreach (WADE_INS_Town along : m_aTowns)
		{
			CollectRoadsides(along.GetCenter());
		}

		PlantBombs();
		for (int i = 0; i < m_Settings.m_iCheckpoints; i++)
		{
			BlockRoad();
		}

		PlanSituation();
		PlanCheckpoint();
		PlanChatter();
		m_Respawn.Begin();
		m_bRunning = !m_aCaches.IsEmpty();
		PlanFillAgain();
		PrintFormat("WADE_INS | Start: %1 towns, %2 caches, %3 bombs, %4 camps, %5 people to find, %6 strongholds, %7 roadblocks, %8 vehicles", m_aTowns.Count(), m_aCaches.Count(), m_aBombs.Count(), m_aStrongholds.Count(), m_aSituations.Count(), m_aGarrisons.Count(), m_aCheckpoints.Count(), m_Motorpool.Count());
		ShowPage();
		return m_bRunning;
	}

	//------------------------------------------------------------------------------------------------
	//! Every secret gets a square of its own, away from the others if possible.
	protected void HidePeopleAndCaches()
	{
		array<WADE_INS_Square> squares = {};
		CollectSquares(squares, false);
		array<vector> used = {};
		for (int i = 0; i < m_Settings.m_iCaches; i++)
		{
			vector spot;
			float heading;
			WADE_INS_Square place = FindRoom(squares, used, spot, heading);
			if (place)
				HideCache(place, spot, heading);
		}

		HidePerson(squares, used, WADE_INS_ESituation.HOSTAGE);
		HidePerson(squares, used, WADE_INS_ESituation.COMMANDER);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] later only red squares no player is near to
	protected void CollectSquares(notnull array<WADE_INS_Square> squares, bool later)
	{
		foreach (WADE_INS_Town town : m_aTowns)
		{
			foreach (WADE_INS_Square square : town.GetSquares())
			{
				if (vector.DistanceXZ(square.GetCenter(), m_vBase) < m_Settings.m_fSecretDistance)
					continue;

				if (!later || (!square.IsClear() && !square.GetSquad() && m_Players.GetDistance(square.GetCenter()) > SURPRISE))
					squares.Insert(square);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Square FindRoom(notnull array<WADE_INS_Square> squares, notnull array<vector> used, out vector spot, out float heading)
	{
		// The first half of the tries wants to be away from the others.
		WADE_INS_Houses houses = new WADE_INS_Houses();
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

		Print("WADE_INS | Not enough houses with rooms", LogLevel.WARNING);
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
	protected WADE_INS_Cache MakeCache(string name, vector spot)
	{
		return new WADE_INS_Cache(this, name, spot);
	}

	//------------------------------------------------------------------------------------------------
	protected void HideCache(WADE_INS_Square square, vector spot, float heading)
	{
		WADE_INS_Cache cache = MakeCache("INS_Cache_" + m_aCaches.Count(), spot);
		if (!cache.Place(heading))
			return;

		m_aCaches.Insert(cache);
		m_Intel.Add(cache);
		square.AddGuards(8);
		foreach (WADE_INS_Square near : square.GetTown().GetSquares())
		{
			float distance = vector.DistanceXZ(near.GetCenter(), square.GetCenter());
			if (distance > 1 && distance < m_Settings.m_fSquare * 1.6)
				near.AddGuards(2);
		}

		PrintFormat("WADE_INS | Cache at %1", spot);
	}

	//------------------------------------------------------------------------------------------------
	//! A hostage or a commander, in a room of a house.
	protected WADE_INS_Situation HidePerson(notnull array<WADE_INS_Square> squares, notnull array<vector> used, WADE_INS_ESituation kind)
	{
		vector spot;
		float heading;
		WADE_INS_Square square = FindRoom(squares, used, spot, heading);
		if (!square)
			return null;

		WADE_INS_Situation situation;
		string name = "INS_Situation_" + m_aSituations.Count();
		if (kind == WADE_INS_ESituation.HOSTAGE)
			situation = new WADE_INS_HostageSituation(this, name, spot);
		else
			situation = new WADE_INS_CommanderSituation(this, name, spot);

		situation.SetHeading(heading);
		square.AddGuards(6);
		AddSituation(situation);
		return situation;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSituation(notnull WADE_INS_Situation situation)
	{
		m_aSituations.Insert(situation);
		m_Intel.Add(situation);
		PrintFormat("WADE_INS | %1 at %2", situation.GetLabel(), situation.GetPlace());
	}

	//------------------------------------------------------------------------------------------------
	//! Picks towns far from the airfield and from each other that have a few squares close together.
	protected void HoldTowns()
	{
		array<WADE_INS_Square> squares = {};
		array<vector> used = {};
		CollectSquares(squares, false);
		while (m_aGarrisons.Count() < m_Settings.m_iGarrisons && !squares.IsEmpty())
		{
			int pick = squares.GetRandomIndex();
			WADE_INS_Square square = squares[pick];
			squares.Remove(pick);
			if (vector.DistanceXZ(square.GetCenter(), m_vBase) < m_Settings.m_fSecretDistance + 500 || IsNear(square.GetCenter(), used, m_Settings.m_fGarrisonSpacing))
				continue;

			int close;
			foreach (WADE_INS_Square near : square.GetTown().GetSquares())
			{
				if (vector.DistanceXZ(near.GetCenter(), square.GetCenter()) < WADE_INS_Garrison.REACH)
					close++;
			}

			if (close < 4)
				continue;

			used.Insert(square.GetCenter());
			m_aGarrisons.Insert(new WADE_INS_Garrison(this, square.GetTown(), square.GetCenter(), "INS_Garrison_" + m_aGarrisons.Count()));
			PrintFormat("WADE_INS | Stronghold in %1 at %2", square.GetTown().m_sName, square.GetCenter());
		}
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
	//! Finds a spot beside a road.
	//! \param[in] least distance to the place, in meters
	bool FindRoadside(vector place, float least, float most, out vector spot, out float heading)
	{
		if (m_aRoadsides.IsEmpty())
			return false;

		// From a random one on, so it is a different one every time.
		int first = m_aRoadsides.GetRandomIndex();
		for (int i = 0, count = m_aRoadsides.Count(); i < count; i++)
		{
			int pick = (first + i) % count;
			float distance = vector.DistanceXZ(m_aRoadsides[pick], place);
			if (distance < least || distance > most)
				continue;

			spot = m_aRoadsides[pick];
			heading = m_aRoadHeadings[pick];
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Beside the roads between the towns, never close to each other or to the airfield.
	protected void PlantBombs()
	{
		for (int i = 0; i < 400 && m_aBombs.Count() < m_Settings.m_iBombs && !m_aRoadsides.IsEmpty(); i++)
		{
			int pick = m_aRoadsides.GetRandomIndex();
			vector place = m_aRoadsides[pick];
			float heading = m_aRoadHeadings[pick];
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
	protected void CollectRoadsides(vector center)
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

				m_aRoadsides.Insert(WADE_INS_Tools.Offset(point, heading + side, road.GetWidth() * 0.5 + 0.8));
				m_aRoadHeadings.Insert(heading);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a roadblock somewhere no player is near.
	protected bool BlockRoad()
	{
		for (int i = 0; i < 40; i++)
		{
			vector place;
			float heading;
			if (!FindRoadside(m_vBase, 2000, 20000, place, heading))
				return false;

			if (m_Players.GetDistance(place) < 1500 || IsBombNear(place, 150) || IsCheckpointNear(place, 1500))
				continue;

			WADE_INS_Checkpoint checkpoint = new WADE_INS_Checkpoint(this, "INS_Checkpoint_" + m_aCheckpoints.Count(), place);
			checkpoint.Set(heading, Math.RandomIntInclusive(3, 5));
			m_aCheckpoints.Insert(checkpoint);
			m_Intel.Add(checkpoint);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCheckpointNear(vector place, float radius)
	{
		foreach (WADE_INS_Checkpoint checkpoint : m_aCheckpoints)
		{
			if (checkpoint.IsOpen() && vector.DistanceXZ(checkpoint.GetPlace(), place) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Course of the mission
	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;

		if (m_bFailed || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			// The mission is over, or never got going.
			if (m_bFailed || m_bRunning)
				GetGame().GetCallqueue().Remove(Tick);

			return;
		}

		float seconds = TICK_MS * 0.001;
		m_Players.Update(seconds);
		if (!m_bRunning)
		{
			m_bFailed = !Begin();
			return;
		}

		foreach (WADE_INS_Bomb bomb : m_aBombs)
		{
			bomb.Watch(seconds);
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

		foreach (WADE_INS_Garrison garrison : m_aGarrisons)
		{
			garrison.Update();
		}

		foreach (WADE_INS_Checkpoint checkpoint : m_aCheckpoints)
		{
			checkpoint.Update();
		}

		FillAgain();
		StartSituation();
		ReplaceCheckpoint();
		Chatter();
		UpdateStrays();
		m_Motorpool.Update();
		m_Custody.Update();
		m_Respawn.Update();
		if (m_bPageChanged)
			WritePage();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanFillAgain()
	{
		m_fUntilFillAgain = m_Settings.m_fFillAgain * 60 * Math.RandomFloat(0.6, 1.4) * m_Morale.GetPause();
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
		if (WADE_INS_Tools.Chance(first.GetTown().m_fFeeling * 0.004 + m_Morale.GetSupport() * 0.003))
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

		m_Morale.ChangeSpirit(1);
		ShowPage();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanSituation()
	{
		m_fUntilSituation = Math.RandomFloat(300, 600);
	}

	//------------------------------------------------------------------------------------------------
	//! Something new comes up a while after a situation is over.
	protected void StartSituation()
	{
		array<WADE_INS_ESituation> kinds = {WADE_INS_ESituation.HOSTAGE, WADE_INS_ESituation.COMMANDER, WADE_INS_ESituation.TRUCK};
		array<vector> used = {};
		foreach (WADE_INS_Situation running : m_aSituations)
		{
			if (!running.IsOpen())
				continue;

			kinds.RemoveItem(running.GetKind());
			used.Insert(running.GetPlace());
		}

		if (kinds.IsEmpty() || used.Count() >= m_Settings.m_iSituations)
			return;

		m_fUntilSituation -= 1;
		if (m_fUntilSituation > 0)
			return;

		PlanSituation();
		WADE_INS_ESituation kind = kinds.GetRandomElement();
		WADE_INS_Situation situation;
		float radius = 700;
		if (kind == WADE_INS_ESituation.TRUCK)
		{
			situation = LeaveTruck();
			radius = 60;
		}
		else
		{
			foreach (WADE_INS_Cache cache : m_aCaches)
			{
				used.Insert(cache.GetPlace());
			}

			array<WADE_INS_Square> squares = {};
			CollectSquares(squares, true);
			situation = HidePerson(squares, used, kind);
		}

		if (!situation)
			return;

		situation.Reveal(radius, radius * 1.6);
		m_Intel.Log(situation.GetReport());
		WADE_INS_Tools.Tell("New report", situation.GetReport() + " Check your map.");
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Situation LeaveTruck()
	{
		for (int i = 0; i < 30; i++)
		{
			vector place;
			float heading;
			if (!FindRoadside(m_vBase, 2000, 7000, place, heading))
				return null;

			vector spot;
			if (m_Players.GetDistance(place) < SURPRISE || IsBombNear(place, 100) || IsCheckpointNear(place, 300) || !SCR_WorldTools.FindEmptyTerrainPosition(spot, place, 10, 4, 3))
				continue;

			WADE_INS_TruckSituation situation = new WADE_INS_TruckSituation(this, "INS_Situation_" + m_aSituations.Count(), spot);
			situation.SetHeading(heading);
			if (!situation.Place())
				return null;

			AddSituation(situation);
			return situation;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanCheckpoint()
	{
		m_fUntilCheckpoint = Math.RandomFloat(480, 900) * m_Morale.GetPause();
	}

	//------------------------------------------------------------------------------------------------
	protected void ReplaceCheckpoint()
	{
		int open;
		foreach (WADE_INS_Checkpoint checkpoint : m_aCheckpoints)
		{
			if (checkpoint.IsOpen())
				open++;
		}

		if (open >= m_Settings.m_iCheckpoints)
			return;

		m_fUntilCheckpoint -= 1;
		if (m_fUntilCheckpoint > 0)
			return;

		PlanCheckpoint();
		BlockRoad();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanChatter()
	{
		m_fUntilChatter = Math.RandomFloat(240, 420);
	}

	//------------------------------------------------------------------------------------------------
	//! Now and then the interpreter picks up what the insurgents say on their radios.
	protected void Chatter()
	{
		m_fUntilChatter -= 1;
		if (m_fUntilChatter > 0)
			return;

		PlanChatter();
		foreach (WADE_INS_Player player : m_Players.GetAll())
		{
			if (!IsInterpreter(player.m_Entity))
				continue;

			WADE_INS_Secret secret = m_Intel.FindNear(player.m_vPosition, EARSHOT);
			if (!secret)
				continue;

			int meters = Math.Ceil(vector.DistanceXZ(secret.GetPlace(), player.m_vPosition) / 250) * 250;
			string subject = secret.GetLabel();
			subject.ToLower();
			Whisper(player.m_Entity, string.Format("You hear insurgents on the radio. It sounds like this: %1, less than %2 meters from here.", subject, meters));
		}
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
		foreach (WADE_INS_Town guarded : m_aTowns)
		{
			if (guarded.GetMilitia() && guarded.GetMilitia().CountWaiting() > 0)
				waiting.Insert(guarded.GetMilitia());
		}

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

		foreach (WADE_INS_Garrison garrison : m_aGarrisons)
		{
			garrison.GetSquads(squads);
		}

		foreach (WADE_INS_Checkpoint checkpoint : m_aCheckpoints)
		{
			if (checkpoint.GetSquad())
				squads.Insert(checkpoint.GetSquad());
		}

		foreach (WADE_INS_Situation situation : m_aSituations)
		{
			if (situation.GetSquad())
				squads.Insert(situation.GetSquad());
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
		return CountEnemiesNear(place, radius) > 0;
	}

	//------------------------------------------------------------------------------------------------
	int CountEnemiesNear(vector place, float radius)
	{
		array<WADE_INS_Squad> squads = {};
		GetSquads(squads);
		int count;
		foreach (WADE_INS_Squad squad : squads)
		{
			count += squad.CountFitNear(place, radius);
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! What happens to the platoon
	//------------------------------------------------------------------------------------------------
	//! Sends men from somewhere out of sight, from the direction of a town that isn't clear if there is one.
	//! \param[in] reach how far away they start, in meters
	WADE_INS_Squad Attack(vector target, int men, float reach = 450)
	{
		men = Math.Max(Math.Round(men * m_Morale.GetStrength()), 1);
		vector from = WADE_INS_Tools.Offset(target, Math.RandomFloat(0, 360), reach);
		float nearest = 3000;
		foreach (WADE_INS_Town town : m_aTowns)
		{
			foreach (WADE_INS_Square square : town.GetSquares())
			{
				float distance = vector.DistanceXZ(square.GetCenter(), target);
				if (square.IsClear() || distance < 250 || distance + Math.RandomFloat(0, 400) > nearest)
					continue;

				nearest = distance;
				from = WADE_INS_Tools.Offset(target, WADE_INS_Tools.HeadingTo(target, square.GetCenter()), Math.Min(distance, reach + Math.RandomFloat(-100, 100)));
			}
		}

		WADE_INS_Squad squad = new WADE_INS_Squad(this, men, from, 110, WADE_INS_EOrder.HUNT, target);
		m_aStrays.Insert(squad);
		return squad;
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
		m_iScore = Math.Max(m_iScore + points, 0);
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
		m_Morale.ChangeSpirit(-5);
		m_Intel.Log("Weapons cache destroyed at grid " + WADE_INS_Tools.Grid(cache.GetPlace()) + ".");
		Attack(cache.GetPlace(), Math.RandomIntInclusive(5, 10));
	}

	//------------------------------------------------------------------------------------------------
	void OnGarrisonBroken(WADE_INS_Garrison garrison)
	{
		AddScore(150);
		garrison.GetTown().ChangeFeeling(15);
		m_Morale.ChangeSupport(15);
		m_Morale.ChangeSpirit(-10);
		m_Intel.Log("The insurgent stronghold in " + garrison.GetTown().m_sName + " is broken.");
		WADE_INS_Tools.Tell("Stronghold broken", "The insurgent stronghold in " + garrison.GetTown().m_sName + " is broken.");
		m_Intel.Give("Papers found in the stronghold", 100, 350);
	}

	//------------------------------------------------------------------------------------------------
	void OnCheckpointCleared(WADE_INS_Checkpoint checkpoint)
	{
		AddScore(20);
		m_Intel.Log("Insurgent roadblock cleared at grid " + WADE_INS_Tools.Grid(checkpoint.GetPlace()) + ".");
	}

	//------------------------------------------------------------------------------------------------
	//! His men come looking for him.
	void OnCommanderDown(vector place)
	{
		m_Morale.ChangeSpirit(-3);
		Attack(place, Math.RandomIntInclusive(5, 8));
	}

	//------------------------------------------------------------------------------------------------
	void OnTruckReturned()
	{
		AddScore(40);
		m_Intel.Log("The abandoned supply truck is back at the base.");
	}

	//------------------------------------------------------------------------------------------------
	void OnTruckLost()
	{
		AddScore(-5);
		m_Intel.Log("The abandoned supply truck is destroyed.");
	}

	//------------------------------------------------------------------------------------------------
	void OnStrongholdCleared(WADE_INS_Stronghold stronghold)
	{
		AddScore(50);
		FindTown(stronghold.GetPlace()).ChangeFeeling(15);
		m_Intel.Log("Insurgent camp cleared at grid " + WADE_INS_Tools.Grid(stronghold.GetPlace()) + ".");
		m_Intel.Give("Papers left behind in the camp", 100, 350);
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the platoon has no money left
	bool OnPaid(IEntity person, IEntity user)
	{
		if (m_iPaid >= m_Settings.m_iMoney)
		{
			Whisper(user, "The platoon has no money left to give.");
			return false;
		}

		m_iPaid++;
		FindTown(person.GetOrigin()).ChangeFeeling(3);
		m_Morale.ChangeSupport(0.5);
		Whisper(user, string.Format("The family is grateful. There is money left for %1 more.", m_Settings.m_iMoney - m_iPaid));
		ShowPage();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void OnQuestioned(IEntity person, IEntity user)
	{
		WADE_INS_Town town = FindTown(person.GetOrigin());
		bool interpreter = IsInterpreter(user);
		float chance = 0.1 + town.m_fFeeling * 0.005 + m_Morale.GetSupport() * 0.003;
		WADE_INS_PersonComponent about = WADE_INS_PersonComponent.Find(person);
		if (about && about.IsPaid())
			chance += 0.35;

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

		bool byPlayer = instigatorContextData.GetKillerPlayerID() > 0;
		if (person.GetPerson() == WADE_INS_EPerson.FIGHTER)
		{
			m_Custody.AddDead(victim);
			if (byPlayer)
			{
				m_Morale.ChangeSpirit(-0.25);
				m_Morale.ChangeSupport(0.25);
			}

			return;
		}

		if (!byPlayer)
			return;

		WADE_INS_Town town = FindTown(victim.GetOrigin());
		if (person.GetPerson() == WADE_INS_EPerson.MILITIA)
		{
			town.ChangeFeeling(-20);
			m_Morale.ChangeSupport(-5);
			AddScore(-5);
			m_Intel.Log("Afghan soldiers were shot in " + town.m_sName + ". The people there trust you less.");
			return;
		}

		if (person.GetPerson() != WADE_INS_EPerson.CIVILIAN)
			return;

		m_Morale.ChangeSupport(-3);
		m_Morale.ChangeSpirit(1);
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
	protected string GetGuardText(notnull WADE_INS_Town town)
	{
		if (town.IsGuarded())
			return ", guarded by Afghan soldiers";

		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected void WritePage()
	{
		m_bPageChanged = false;
		int total = CountCaches();
		int destroyed = CountCachesDestroyed();
		string page = string.Format("<p>Points: %1 of %2</p><p>Weapons caches destroyed: %3 of %4</p>", m_iScore, m_Settings.m_iPointsToWin, destroyed, total);
		page += m_Morale.GetPage();
		page += string.Format("<p>Money left for families: %1</p>", m_Settings.m_iMoney - m_iPaid);
		string towns;
		int squares;
		int clear;
		foreach (WADE_INS_Town town : m_aTowns)
		{
			squares += town.GetSquares().Count();
			clear += town.CountClear();
			if (!town.IsVisited())
				continue;

			towns += string.Format("<p>%1: %2 of %3 squares clear, people are %4</p>", town.m_sName, town.CountClear(), town.GetSquares().Count(), town.DescribeFeeling() + GetGuardText(town));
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
