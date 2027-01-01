enum GEORGE_IM_EPosture
{
	GARRISON,
	OUTPOST,
	PERIMETER,
	//! Belongs to the company outside the objectives.
	COMPANY
}

//! A crewed armored vehicle. Driver and gunner are separate groups, so that the gunner stays on his gun.
class GEORGE_IM_Armor
{
	IEntity m_Vehicle;
	SCR_AIGroup m_Driver;
	SCR_AIGroup m_Gunner;
	SCR_AIGroup m_Riders;

	//------------------------------------------------------------------------------------------------
	bool CanDrive()
	{
		return GEORGE_IM_Tools.IsAlive(m_Vehicle) && GEORGE_IM_Tools.CountLiving(m_Driver) > 0;
	}
}

//! Something that still has to be brought into the world.
class GEORGE_IM_Arrival
{
	int m_iTown;
	GEORGE_IM_EPosture m_ePosture;
	//! One of these is set. An arrival without any of them is the roving patrol.
	GEORGE_IM_Squad m_Squad;
	ResourceName m_sArmor;
	ResourceName m_sParked;
	//! Number of the armored vehicle or squad on its objective.
	int m_iNumber;
	bool m_bMounted;

	SCR_AIGroup m_Group;
	vector m_vPlace;
	int m_iNext;

	//! Set for everyone who is only brought in while players are near.
	GEORGE_IM_Sleeper m_Sleeper;
	//! The vehicle of this arrival, once it stands there.
	ref GEORGE_IM_Armor m_Armor;
	//! Set for a crew that comes to a vehicle which is already there.
	GEORGE_IM_Arrival m_Hull;
	//! The vehicle comes without a crew.
	bool m_bEmpty;
}

//! A squad that walks around its objective.
class GEORGE_IM_PerimeterPatrol
{
	SCR_AIGroup m_Group;
	vector m_vTown;
	float m_fAngle;
	float m_fDirection;
}

//! The Russian side: a platoon with armored vehicles on each objective, and a patrol or a whole company between them.
class GEORGE_IM_EnemyForce
{
	protected static const int SOLDIERS_PER_TICK = 2;
	protected static const float UPDATE_SECONDS = 2;

	protected GEORGE_IM_EnemyConfig m_Config;
	protected FactionKey m_sPlayers;
	protected ref array<vector> m_aTowns = {};
	//! The forward operating base on each objective, or null where a town is held.
	protected ref array<ref GEORGE_IM_Fob> m_aFobs = {};
	protected vector m_vStart;
	protected ref array<vector> m_aTaken = {};
	protected ref array<ref GEORGE_IM_Arrival> m_aArrivals = {};
	protected ref array<ref GEORGE_IM_PerimeterPatrol> m_aPatrols = {};
	protected ref array<ref GEORGE_IM_Armor> m_aArmor = {};
	protected ref GEORGE_IM_RovingPatrol m_Rover;
	protected ref GEORGE_IM_PatrolCompany m_Company;
	//! Squads that hold the objectives.
	protected ref array<SCR_AIGroup> m_aDefenders = {};
	//! Everyone who was brought into the world. Removed bodies turn into null and count as killed.
	protected ref array<IEntity> m_aSoldiers = {};
	protected float m_fNextUpdate;
	protected static const float VANISH_SECONDS = 60;
	protected ref array<ref GEORGE_IM_Sleeper> m_aSleepers = {};
	//! Vehicles that wait for their crews.
	protected ref array<ref GEORGE_IM_Arrival> m_aHulls = {};

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_EnemyForce(GEORGE_IM_EnemyConfig config, notnull array<vector> towns, notnull array<ref GEORGE_IM_Fob> fobs, vector start, FactionKey players)
	{
		m_Config = config;
		m_sPlayers = players;
		m_aTowns.Copy(towns);
		m_vStart = start;
		foreach (GEORGE_IM_Fob fob : fobs)
			m_aFobs.Insert(fob);

		Plan();
	}

	//------------------------------------------------------------------------------------------------
	bool IsComplete()
	{
		return m_aArrivals.IsEmpty() && CountSoldiers() > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Includes those who were not brought in yet.
	int CountSoldiers()
	{
		int count = m_aSoldiers.Count();
		foreach (GEORGE_IM_Sleeper sleeper : m_aSleepers)
		{
			if (!sleeper.m_bAwake)
				count += sleeper.m_iStrength;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Everyone who was brought in, the dead included. May hold null.
	array<IEntity> GetSoldiers()
	{
		return m_aSoldiers;
	}

	//------------------------------------------------------------------------------------------------
	int CountPresent()
	{
		return m_aSoldiers.Count() - CountKilled();
	}

	//------------------------------------------------------------------------------------------------
	int CountKilled()
	{
		int killed;
		foreach (IEntity soldier : m_aSoldiers)
		{
			if (!GEORGE_IM_Tools.IsAlive(soldier))
				killed++;
		}

		return killed;
	}

	//------------------------------------------------------------------------------------------------
	protected void Plan()
	{
		bool sleeping = m_Config.m_fWakeDistance > 0;
		foreach (int town, vector center : m_aTowns)
		{
			GEORGE_IM_Sleeper garrison;
			if (sleeping)
			{
				garrison = new GEORGE_IM_Sleeper();
				garrison.m_vPlace = center;
				m_aSleepers.Insert(garrison);
			}

			// At least two squads hold the objective itself. The others differ from one match to the next.
			for (int i = 0; i < m_Config.m_iSquads; i++)
			{
				GEORGE_IM_Arrival squad = new GEORGE_IM_Arrival();
				squad.m_iTown = town;
				squad.m_iNumber = i;
				squad.m_Squad = m_Config.m_CommandSquad;
				if (i > 0)
					squad.m_Squad = m_Config.m_aSquads.GetRandomElement();

				if (i == 2)
					squad.m_ePosture = GEORGE_IM_EPosture.PERIMETER;
				else if (i > 2)
					squad.m_ePosture = Math.RandomInt(0, 3);

				if (garrison)
					garrison.Add(squad, squad.m_Squad.m_aSoldiers.Count());
				else
					m_aArrivals.Insert(squad);
			}

			int armor = Math.RandomIntInclusive(m_Config.m_iMinArmor, m_Config.m_iMaxArmor);
			for (int a = 0; a < armor; a++)
			{
				GEORGE_IM_Arrival vehicle = new GEORGE_IM_Arrival();
				vehicle.m_iTown = town;
				vehicle.m_iNumber = a;
				vehicle.m_sArmor = m_Config.m_sArmor;
				m_aArrivals.Insert(vehicle);
				if (!garrison)
					continue;

				// The vehicle can be seen from far away, so it is there from the start. Its driver and gunner come later.
				vehicle.m_bEmpty = true;
				m_aHulls.Insert(vehicle);
				GEORGE_IM_Arrival crew = new GEORGE_IM_Arrival();
				crew.m_iTown = town;
				crew.m_Hull = vehicle;
				garrison.Add(crew, 2);
			}

			if (!m_Config.m_aParked || m_Config.m_aParked.IsEmpty())
				continue;

			int parked = Math.RandomIntInclusive(m_Config.m_iMinParked, m_Config.m_iMaxParked);
			for (int p = 0; p < parked; p++)
			{
				GEORGE_IM_Arrival truck = new GEORGE_IM_Arrival();
				truck.m_iTown = town;
				truck.m_sParked = m_Config.m_aParked.GetRandomElement();
				m_aArrivals.Insert(truck);
			}
		}

		if (m_Config.m_iPatrolSquads > 0)
			PlanCompany();
		else
			m_aArrivals.Insert(new GEORGE_IM_Arrival());
	}

	//------------------------------------------------------------------------------------------------
	//! The squads are spread evenly over the objectives.
	protected void PlanCompany()
	{
		m_Company = new GEORGE_IM_PatrolCompany(m_Config.m_fMinResponse, m_Config.m_fMaxResponse);
		for (int i = 0; i < m_Config.m_iPatrolSquads; i++)
		{
			GEORGE_IM_Arrival squad = new GEORGE_IM_Arrival();
			squad.m_iTown = i % m_aTowns.Count();
			squad.m_iNumber = i / m_aTowns.Count();
			squad.m_Squad = m_Config.m_aSquads.GetRandomElement();
			squad.m_ePosture = GEORGE_IM_EPosture.COMPANY;
			squad.m_bMounted = i < m_Config.m_iPatrolArmor;
			if (m_Config.m_fWakeDistance <= 0)
			{
				m_aArrivals.Insert(squad);
				continue;
			}

			vector town = m_aTowns[squad.m_iTown];
			vector place = FindPatrolPlace(town, squad.m_iNumber, squad.m_bMounted);
			m_aTaken.Insert(place);
			GEORGE_IM_CompanyPatrol patrol = new GEORGE_IM_CompanyPatrol(null, null, town, m_Config.m_fPatrolNearest, m_Config.m_fPatrolFarthest, place, squad.m_bMounted);
			m_Company.Add(patrol);
			GEORGE_IM_Sleeper sleeper = new GEORGE_IM_Sleeper();
			sleeper.m_Patrol = patrol;
			int strength = squad.m_Squad.m_aSoldiers.Count();
			if (squad.m_bMounted)
				strength += 2;

			sleeper.Add(squad, strength);
			m_aSleepers.Insert(sleeper);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! True while soldiers or vehicles are still being brought in.
	bool IsArriving()
	{
		return !m_aArrivals.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! Called several times per second. Brings in a few soldiers at a time, so that the server does not stall.
	void Update(notnull array<IEntity> players)
	{
		if (!m_aArrivals.IsEmpty() && Arrive(m_aArrivals[0]))
		{
			m_aArrivals.RemoveOrdered(0);
			if (m_aArrivals.IsEmpty())
				PrintFormat("GEORGE_IM | Enemy complete: %1 soldiers, %2 of them present, %3 armored vehicles on the objectives, patrol mounted: %4", CountSoldiers(), CountPresent(), m_aArmor.Count(), m_Rover && m_Rover.IsMounted());

			if (m_aArrivals.IsEmpty() && m_Company)
				PrintFormat("GEORGE_IM | Company outside the objectives: %1 squads, %2 mounted", m_Company.CountPatrols(), m_Company.CountMounted());
		}

		float now = GEORGE_IM_Tools.Now();
		if (now < m_fNextUpdate)
			return;

		m_fNextUpdate = now + UPDATE_SECONDS;
		foreach (GEORGE_IM_Sleeper sleeper : m_aSleepers)
			Watch(sleeper, players, now);

		foreach (GEORGE_IM_PerimeterPatrol patrol : m_aPatrols)
			WalkPerimeter(patrol);

		if (m_Rover)
			m_Rover.Update(players);

		if (m_Company)
			m_Company.Update(players, m_aDefenders);
	}

	//------------------------------------------------------------------------------------------------
	//! Brings a garrison or patrol in when players come near, and takes it out again when they have left it alone.
	protected void Watch(notnull GEORGE_IM_Sleeper sleeper, notnull array<IEntity> players, float now)
	{
		vector place = sleeper.GetPlace();
		if (!sleeper.m_bAwake)
		{
			if (sleeper.m_Patrol && GEORGE_IM_Tools.FindNearest(players, place, GEORGE_IM_Watch.TOO_NEAR))
				return;

			if (GEORGE_IM_Watch.ShouldWake(place, sleeper.m_Patrol == null, m_Config.m_fWakeDistance, players) && MayCome(sleeper, players))
				Wake(sleeper);

			return;
		}

		if (!m_aArrivals.IsEmpty() || players.IsEmpty() || GEORGE_IM_Tools.FindNearest(players, place, m_Config.m_fWakeDistance + GEORGE_IM_Watch.LEAVE_EXTRA) || !sleeper.IsUntouched())
		{
			sleeper.m_fAloneSince = -1;
			return;
		}

		if (sleeper.m_fAloneSince < 0)
			sleeper.m_fAloneSince = now;
		else if (now - sleeper.m_fAloneSince > VANISH_SECONDS)
			PutToSleep(sleeper, place);
	}

	//------------------------------------------------------------------------------------------------
	//! Patrols leave room for the garrisons that are still to come, so that no objective is ever found empty.
	protected bool MayCome(notnull GEORGE_IM_Sleeper sleeper, notnull array<IEntity> players)
	{
		if (!sleeper.m_Patrol)
			return MakeRoom(sleeper.m_iStrength, players);

		int reserved;
		foreach (GEORGE_IM_Sleeper other : m_aSleepers)
		{
			if (!other.m_Patrol && !other.m_bAwake)
				reserved += other.m_iStrength;
		}

		return HasRoom(sleeper.m_iStrength + reserved);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasRoom(int strength)
	{
		if (m_Config.m_iMaxPresent <= 0)
			return true;

		int expected = CountPresent() + strength;
		foreach (GEORGE_IM_Arrival arrival : m_aArrivals)
		{
			if (arrival.m_Squad)
				expected += arrival.m_Squad.m_aSoldiers.Count() - arrival.m_iNext;

			if (arrival.m_Hull || (arrival.m_Squad && arrival.m_bMounted))
				expected += 2;
		}

		return expected <= m_Config.m_iMaxPresent;
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the number of living enemies under the limit. If needed, patrols and garrisons far from all players leave.
	bool MakeRoom(int strength, notnull array<IEntity> players)
	{
		if (HasRoom(strength))
			return true;

		if (!m_aArrivals.IsEmpty())
			return false;

		foreach (GEORGE_IM_Sleeper sleeper : m_aSleepers)
		{
			if (!sleeper.m_bAwake || !sleeper.IsUntouched())
				continue;

			vector place = sleeper.GetPlace();
			if (GEORGE_IM_Tools.FindNearest(players, place, m_Config.m_fWakeDistance + GEORGE_IM_Watch.HIDDEN_EXTRA))
				continue;

			PutToSleep(sleeper, place);
			if (HasRoom(strength))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Wake(notnull GEORGE_IM_Sleeper sleeper)
	{
		sleeper.m_bAwake = true;
		sleeper.m_fAloneSince = -1;
		sleeper.m_aGroups.Clear();
		if (sleeper.m_Patrol)
			sleeper.m_Patrol.Prepare();

		foreach (GEORGE_IM_Arrival post : sleeper.m_aPosts)
		{
			post.m_Group = null;
			post.m_iNext = 0;
			m_aArrivals.Insert(post);
		}

		PrintFormat("GEORGE_IM | Players near %1, %2 soldiers come in, %3 are there", sleeper.GetPlace(), sleeper.m_iStrength, CountPresent());
	}

	//------------------------------------------------------------------------------------------------
	protected void PutToSleep(notnull GEORGE_IM_Sleeper sleeper, vector place)
	{
		foreach (SCR_AIGroup group : sleeper.m_aGroups)
		{
			m_aDefenders.RemoveItem(group);
			for (int i = m_aPatrols.Count() - 1; i >= 0; i--)
			{
				if (m_aPatrols[i].m_Group == group)
					m_aPatrols.Remove(i);
			}

			GEORGE_IM_Tools.ClearOrders(group);
			array<AIAgent> agents = {};
			group.GetAgents(agents);
			foreach (AIAgent agent : agents)
			{
				IEntity soldier = agent.GetControlledEntity();
				if (!soldier)
					continue;

				m_aSoldiers.RemoveItem(soldier);
				SCR_EntityHelper.DeleteEntityAndChildren(soldier);
			}
		}

		sleeper.m_aGroups.Clear();
		sleeper.m_bAwake = false;
		if (sleeper.m_Patrol)
		{
			GEORGE_IM_Armor armor = sleeper.m_aPosts[0].m_Armor;
			if (armor && armor.m_Vehicle)
				SCR_EntityHelper.DeleteEntityAndChildren(armor.m_Vehicle);

			sleeper.m_aPosts[0].m_Armor = null;
			sleeper.m_Patrol.Vanish(place);
		}

		PrintFormat("GEORGE_IM | Nobody near %1, %2 soldiers leave, %3 are there", place, sleeper.m_iStrength, CountPresent());
	}

	//------------------------------------------------------------------------------------------------
	//! Remembers who belongs to a garrison or patrol.
	protected void Register(notnull GEORGE_IM_Arrival arrival, SCR_AIGroup group)
	{
		if (arrival.m_Sleeper && group)
			arrival.m_Sleeper.m_aGroups.Insert(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Returns true when there is nothing left to do for this arrival.
	protected bool Arrive(GEORGE_IM_Arrival arrival)
	{
		if (arrival.m_Hull)
		{
			GEORGE_IM_Armor hull = arrival.m_Hull.m_Armor;
			if (!hull || !GEORGE_IM_Tools.IsAlive(hull.m_Vehicle))
				return true;

			hull.m_Driver = null;
			hull.m_Gunner = null;
			ManArmor(hull, null);
			Register(arrival, hull.m_Driver);
			Register(arrival, hull.m_Gunner);
			return true;
		}

		if (arrival.m_Squad && arrival.m_bMounted)
			return ArriveMounted(arrival);

		if (arrival.m_Squad)
			return ArriveSquad(arrival);

		vector town = m_aTowns[arrival.m_iTown];
		vector place;
		if (!arrival.m_sArmor.IsEmpty())
		{
			float heading;
			bool dugIn = FindArmorPost(arrival, place, heading);
			if (!dugIn && !GEORGE_IM_Tools.FindPlace(town, 30, 190, 4.5, m_aTaken, place) && !GEORGE_IM_Tools.FindPlace(town, 30, 320, 4, m_aTaken, place, 120))
				place = GEORGE_IM_Tools.NearestRoad(GEORGE_IM_Tools.Around(town, 60, 200), 200);

			// Guns point away from the town, more or less.
			if (!dugIn)
				heading = GEORGE_IM_Tools.Heading(town, place) + Math.RandomFloat(-40, 40);

			GEORGE_IM_Armor armor = SpawnArmor(place, heading, null, string.Empty, !arrival.m_bEmpty);
			if (armor)
			{
				arrival.m_Armor = armor;
				GEORGE_IM_Tools.SetHandBrake(armor.m_Vehicle, true);
				m_aArmor.Insert(armor);
			}

			return true;
		}

		if (!arrival.m_sParked.IsEmpty())
		{
			if (GEORGE_IM_Tools.FindPlace(town, 15, 170, 4.5, m_aTaken, place))
				GEORGE_IM_Tools.Spawn(arrival.m_sParked, place + "0 0.3 0", Math.RandomFloat(0, 360));

			return true;
		}

		m_Rover = new GEORGE_IM_RovingPatrol(this, m_Config, m_aTowns);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Vehicles at a forward operating base stand in its dugouts, as long as there are any.
	protected bool FindArmorPost(notnull GEORGE_IM_Arrival arrival, out vector place, out float heading)
	{
		GEORGE_IM_Fob fob = m_aFobs[arrival.m_iTown];
		if (!fob || !fob.m_Layout.m_aArmorPosts || arrival.m_iNumber >= fob.m_Layout.m_aArmorPosts.Count())
			return false;

		GEORGE_IM_FobPost post = fob.m_Layout.m_aArmorPosts[arrival.m_iNumber];
		place = fob.PlaceOf(post);
		heading = fob.m_fHeading + post.m_fHeading;
		m_aTaken.Insert(place);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool ArriveMounted(notnull GEORGE_IM_Arrival arrival)
	{
		vector town = m_aTowns[arrival.m_iTown];
		if (arrival.m_Sleeper)
		{
			vector road = GEORGE_IM_Tools.NearestRoad(arrival.m_Sleeper.GetPlace(), 300);
			arrival.m_Armor = SpawnArmor(road, Math.RandomFloat(0, 360), arrival.m_Squad);
			SCR_AIGroup riders;
			if (arrival.m_Armor)
			{
				riders = arrival.m_Armor.m_Riders;
				Register(arrival, riders);
				Register(arrival, arrival.m_Armor.m_Driver);
				Register(arrival, arrival.m_Armor.m_Gunner);
			}

			arrival.m_Sleeper.m_Patrol.Appear(riders, arrival.m_Armor);
			return true;
		}

		vector place = FindPatrolPlace(town, arrival.m_iNumber, true);
		m_aTaken.Insert(place);
		GEORGE_IM_Armor armor = SpawnArmor(place, Math.RandomFloat(0, 360), arrival.m_Squad);
		if (armor && armor.m_Riders)
			m_Company.Add(new GEORGE_IM_CompanyPatrol(armor.m_Riders, armor, town, m_Config.m_fPatrolNearest, m_Config.m_fPatrolFarthest));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Squads of the same objective begin on different sides of it, and never close to where the players start.
	protected vector FindPatrolPlace(vector town, int number, bool onRoad)
	{
		vector best = town;
		float farthest = -1;
		for (int i = 0; i < 40; i++)
		{
			float angle = number * Math.PI2 / 4 + Math.RandomFloat(-0.8, 0.8);
			float distance = Math.RandomFloat(m_Config.m_fPatrolNearest, m_Config.m_fPatrolFarthest);
			vector place = GEORGE_IM_Tools.Ground(town + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance));
			if (onRoad)
				place = GEORGE_IM_Tools.NearestRoad(place, 300);

			if (GEORGE_IM_Tools.IsWater(place) || GEORGE_IM_Tools.Steepness(place, 5) > 0.35 || GEORGE_IM_Tools.FindNearestPlace(m_aTaken, place) < 25)
				continue;

			float away = vector.DistanceXZ(place, m_vStart);
			if (away > 700)
				return place;

			if (away > farthest)
			{
				farthest = away;
				best = place;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected bool ArriveSquad(GEORGE_IM_Arrival arrival)
	{
		vector town = m_aTowns[arrival.m_iTown];
		GEORGE_IM_Fob fob = m_aFobs[arrival.m_iTown];
		if (!arrival.m_Group)
		{
			// Somebody was there already, so the whole squad is dead or gone. Do not start over.
			if (arrival.m_iNext > 0)
			{
				LoseSquad(arrival);
				return true;
			}

			float nearest = 10;
			float farthest = 95;
			if (arrival.m_ePosture == GEORGE_IM_EPosture.OUTPOST)
			{
				nearest = 170;
				farthest = 270;
			}
			else if (arrival.m_ePosture == GEORGE_IM_EPosture.PERIMETER)
			{
				nearest = 100;
				farthest = 160;
			}

			vector center = town;
			if (arrival.m_ePosture == GEORGE_IM_EPosture.COMPANY)
			{
				if (arrival.m_Sleeper)
					center = arrival.m_Sleeper.GetPlace();
				else
					center = FindPatrolPlace(town, arrival.m_iNumber, false);

				nearest = 0;
				farthest = 60;
			}
			else if (fob && arrival.m_ePosture == GEORGE_IM_EPosture.GARRISON && fob.m_Layout.m_aSquadPosts && !fob.m_Layout.m_aSquadPosts.IsEmpty())
			{
				center = fob.PlaceOf(fob.m_Layout.m_aSquadPosts[arrival.m_iNumber % fob.m_Layout.m_aSquadPosts.Count()]);
				nearest = 0;
				farthest = 12;
			}

			if (!GEORGE_IM_Tools.FindPlace(center, nearest, farthest, 3, m_aTaken, arrival.m_vPlace) && !GEORGE_IM_Tools.FindPlace(center, nearest, farthest + 60, 1.5, m_aTaken, arrival.m_vPlace, 120))
				arrival.m_vPlace = GEORGE_IM_Tools.NearestRoad(GEORGE_IM_Tools.Around(center, nearest, farthest), 150);

			arrival.m_Group = SpawnGroup(arrival.m_vPlace);
			if (!arrival.m_Group)
			{
				LoseSquad(arrival);
				return true;
			}
		}

		for (int i = 0; i < SOLDIERS_PER_TICK && arrival.m_iNext < arrival.m_Squad.m_aSoldiers.Count(); i++)
		{
			SpawnSoldier(arrival.m_Squad.m_aSoldiers[arrival.m_iNext], arrival.m_Group, arrival.m_vPlace);
			arrival.m_iNext++;
		}

		if (arrival.m_iNext < arrival.m_Squad.m_aSoldiers.Count())
			return false;

		Register(arrival, arrival.m_Group);
		if (arrival.m_ePosture == GEORGE_IM_EPosture.COMPANY && arrival.m_Sleeper)
		{
			arrival.m_Sleeper.m_Patrol.Appear(arrival.m_Group, null);
			return true;
		}

		if (arrival.m_ePosture == GEORGE_IM_EPosture.COMPANY)
		{
			m_Company.Add(new GEORGE_IM_CompanyPatrol(arrival.m_Group, null, town, m_Config.m_fPatrolNearest, m_Config.m_fPatrolFarthest));
			return true;
		}

		m_aDefenders.Insert(arrival.m_Group);
		if (arrival.m_ePosture == GEORGE_IM_EPosture.PERIMETER)
		{
			GEORGE_IM_PerimeterPatrol patrol = new GEORGE_IM_PerimeterPatrol();
			patrol.m_Group = arrival.m_Group;
			patrol.m_vTown = town;
			patrol.m_fAngle = Math.RandomFloat(0, Math.PI2);
			patrol.m_fDirection = 1;
			if (Math.RandomInt(0, 2) == 0)
				patrol.m_fDirection = -1;

			m_aPatrols.Insert(patrol);
			return true;
		}

		// Defenders look into what they hear, but do not run off to the next town.
		SCR_AIGroupUtilityComponent utility = arrival.m_Group.GetGroupUtilityComponent();
		if (utility)
			utility.SetMaxAutonomousDistance(200);

		GEORGE_IM_Tools.Order(arrival.m_Group, GEORGE_IM_Tools.DEFEND, arrival.m_vPlace, 35);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A patrol that could not be brought in is gone.
	protected void LoseSquad(notnull GEORGE_IM_Arrival arrival)
	{
		if (arrival.m_Sleeper && arrival.m_Sleeper.m_Patrol)
			arrival.m_Sleeper.m_Patrol.Appear(null, null);
	}

	//------------------------------------------------------------------------------------------------
	protected void WalkPerimeter(GEORGE_IM_PerimeterPatrol patrol)
	{
		if (!patrol.m_Group || patrol.m_Group.GetCurrentWaypoint() || GEORGE_IM_Tools.IsInCombat(patrol.m_Group))
			return;

		patrol.m_fAngle += patrol.m_fDirection * Math.RandomFloat(0.6, 1.1);
		float distance = Math.RandomFloat(110, 200);
		vector place = patrol.m_vTown + Vector(Math.Cos(patrol.m_fAngle) * distance, 0, Math.Sin(patrol.m_fAngle) * distance);
		GEORGE_IM_Tools.Order(patrol.m_Group, GEORGE_IM_Tools.MOVE, GEORGE_IM_Tools.Ground(place), 15);
	}

	//------------------------------------------------------------------------------------------------
	SCR_AIGroup SpawnGroup(vector place)
	{
		return SCR_AIGroup.Cast(GEORGE_IM_Tools.Spawn(m_Config.m_sGroup, place, 0));
	}

	//------------------------------------------------------------------------------------------------
	void SpawnSoldier(ResourceName prefab, notnull SCR_AIGroup group, vector place)
	{
		IEntity soldier = GEORGE_IM_Tools.Spawn(prefab, GEORGE_IM_Tools.Around(place, 0.5, 2.5), Math.RandomFloat(0, 360));
		if (!soldier)
			return;

		if (group.AddAIEntityToGroup(soldier))
			m_aSoldiers.Insert(soldier);
		else
			SCR_EntityHelper.DeleteEntityAndChildren(soldier);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup SpawnInSeat(ResourceName prefab, SCR_AIGroup group, notnull BaseCompartmentSlot seat, vector place)
	{
		if (!group)
			group = SpawnGroup(place);

		if (!group)
			return null;

		AIGroup target = group;
		IEntity soldier = seat.SpawnCharacterInCompartment(prefab, target);
		if (!soldier)
			return group;

		m_aSoldiers.Insert(soldier);
		if (seat.GetType() == ECompartmentType.TURRET)
		{
			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
			if (combat)
				combat.GC_KeepSpawnedGunnerSeated();
		}

		return group;
	}

	//------------------------------------------------------------------------------------------------
	//! A vehicle, by default the armored one, with driver and gunner, and with riders in the back if a squad is given.
	GEORGE_IM_Armor SpawnArmor(vector place, float heading, GEORGE_IM_Squad riders, ResourceName prefab = string.Empty, bool crewed = true)
	{
		if (prefab.IsEmpty())
			prefab = m_Config.m_sArmor;

		IEntity vehicle = GEORGE_IM_Tools.Spawn(prefab, place + "0 0.4 0", heading);
		if (!vehicle)
			return null;

		GEORGE_IM_Armor armor = new GEORGE_IM_Armor();
		armor.m_Vehicle = vehicle;
		if (crewed)
			ManArmor(armor, riders);

		return armor;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a driver and a gunner into a vehicle, and riders into the back if a squad is given.
	protected void ManArmor(notnull GEORGE_IM_Armor armor, GEORGE_IM_Squad riders)
	{
		vector place = armor.m_Vehicle.GetOrigin();
		array<BaseCompartmentSlot> seats = {};
		GEORGE_IM_Tools.CollectSeats(armor.m_Vehicle, seats);
		BaseCompartmentSlot gun;
		int most;
		int rider;
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.IsOccupied())
				continue;

			ECompartmentType type = seat.GetType();
			if (type == ECompartmentType.PILOT && !armor.m_Driver)
			{
				armor.m_Driver = SpawnInSeat(m_Config.m_sCrew, null, seat, place);
			}
			else if (type == ECompartmentType.TURRET)
			{
				int rounds = GEORGE_IM_Tools.CountRounds(seat);
				if (!gun || rounds > most)
				{
					gun = seat;
					most = rounds;
				}
			}
			else if (type == ECompartmentType.CARGO && riders && rider < riders.m_aSoldiers.Count() && seat.IsCompartmentAccessible())
			{
				armor.m_Riders = SpawnInSeat(riders.m_aSoldiers[rider], armor.m_Riders, seat, place);
				rider++;
			}
		}

		if (gun)
			armor.m_Gunner = SpawnInSeat(m_Config.m_sCrew, null, gun, place);
	}
}
