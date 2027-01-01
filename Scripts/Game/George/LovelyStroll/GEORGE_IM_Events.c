enum GEORGE_IM_EEventOrder
{
	SEND_REACTION_FORCE,
	SEND_COUNTERATTACK,
	PLACE_COMMANDER,
	START_COMMANDER,
	BRING_SUPPORT_VEHICLES
}

enum GEORGE_IM_ECommander
{
	NONE,
	WAITING,
	FLEEING,
	ESCAPED,
	STOPPED
}

//! One way the Russians can strike back at an objective they lost.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class GEORGE_IM_Counterattack
{
	[Attribute("", UIWidgets.EditBox, "Name, used by conditions and in the log.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceAssignArray, "Vehicles. Each brings a squad if it has room.", "et")]
	ref array<ResourceName> m_aVehicles;

	[Attribute("0", UIWidgets.EditBox, "Squads that come on foot.", params: "0 12")]
	int m_iFootSquads;

	[Attribute("1", UIWidgets.EditBox, "From how many sides they come.", params: "1 4")]
	int m_iDirections;

	[Attribute("60", UIWidgets.EditBox, "Seconds between the capture and the moment they set out.", params: "0 3600")]
	float m_fDelay;

	[Attribute("0", UIWidgets.CheckBox, "The vehicles drive right up to the objective before the soldiers get out.")]
	bool m_bHasty;
}

//! What the random events are made of.
[BaseContainerProps()]
class GEORGE_IM_EventConfig
{
	[Attribute("", UIWidgets.ResourceAssignArray, "Vehicles the reaction force may come in, picked at random.", "et")]
	ref array<ResourceName> m_aReactionVehicles;

	[Attribute("2", UIWidgets.EditBox, "Vehicles in the reaction force, each with a squad.", params: "1 6")]
	int m_iReactionVehicles;

	[Attribute("", UIWidgets.ResourceNamePicker, "Vehicle of the counterattack.", "et")]
	ResourceName m_sCounterattackVehicle;

	[Attribute("3", UIWidgets.EditBox, "Vehicles in the counterattack, each with a squad.", params: "1 6")]
	int m_iCounterattackVehicles;

	[Attribute("", UIWidgets.Object, "One of these follows every capture but the last. None is used twice.")]
	ref array<ref GEORGE_IM_Counterattack> m_aCounterattacks;

	[Attribute("", UIWidgets.Object, "All of these follow the last capture.")]
	ref array<ref GEORGE_IM_Counterattack> m_aFinalAssault;

	[Attribute("", UIWidgets.ResourceNamePicker, "Car of the commander.", "et")]
	ResourceName m_sCommanderCar;

	[Attribute("", UIWidgets.Object, "The commander, followed by the bodyguards.")]
	ref GEORGE_IM_Squad m_CommanderParty;
}

//! One vehicle that brings a squad to an objective. The squad gets out short of it and attacks on foot.
//! Vehicles with a gun follow up to the edge of the objective.
class GEORGE_IM_AttackVehicle
{
	protected static const float DISMOUNT_DISTANCE = 280;
	protected static const float CONTACT_REACH = 250;
	//! In a hasty assault the soldiers stay in the vehicle until they are close.
	protected static const float HASTY_DISMOUNT_DISTANCE = 130;
	protected static const float HASTY_CONTACT_REACH = 70;
	protected static const float STUCK_SECONDS = 75;
	//! Nobody waits longer than this for the last soldier to get out.
	protected static const float DISMOUNT_SECONDS = 30;

	protected ref GEORGE_IM_Armor m_Armor;
	protected vector m_vTarget;
	protected bool m_bHasty;
	protected int m_iStrength;
	protected bool m_bDriving = true;
	protected bool m_bGettingOut;
	protected float m_fStoppedAt;
	protected bool m_bAttacking;
	protected vector m_vLastPlace;
	protected float m_fLastMoved;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_AttackVehicle(GEORGE_IM_Armor armor, vector target, bool hasty = false)
	{
		m_bHasty = hasty;
		m_Armor = armor;
		m_vTarget = target;
		m_iStrength = GEORGE_IM_Tools.CountLiving(armor.m_Riders);
		m_vLastPlace = armor.m_Vehicle.GetOrigin();
		m_fLastMoved = GEORGE_IM_Tools.Now();
		GEORGE_IM_Tools.SetHandBrake(armor.m_Vehicle, false);
		if (armor.m_Driver)
			GEORGE_IM_Tools.Order(armor.m_Driver, GEORGE_IM_Tools.MOVE, GEORGE_IM_Tools.NearestRoad(target, 250), 20);
	}

	//------------------------------------------------------------------------------------------------
	string Describe()
	{
		vector place;
		if (m_Armor.m_Vehicle)
			place = m_Armor.m_Vehicle.GetOrigin();

		return string.Format("driving=%1 attacking=%2 riders=%3 distance=%4", m_bDriving, m_bAttacking, GEORGE_IM_Tools.CountLiving(m_Armor.m_Riders), vector.DistanceXZ(place, m_vTarget));
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players)
	{
		if (m_bDriving)
			Drive(players);
		else
			Attack(players);
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers that ride in this vehicle, without the crew.
	int CountLiving()
	{
		return GEORGE_IM_Tools.CountLiving(m_Armor.m_Riders);
	}

	//------------------------------------------------------------------------------------------------
	int GetStrength()
	{
		return m_iStrength;
	}

	//------------------------------------------------------------------------------------------------
	bool IsDriving()
	{
		return m_bDriving;
	}

	//------------------------------------------------------------------------------------------------
	protected void Drive(notnull array<IEntity> players)
	{
		if (!m_Armor.CanDrive())
		{
			StopDriving();
			return;
		}

		float now = GEORGE_IM_Tools.Now();
		vector place = m_Armor.m_Vehicle.GetOrigin();
		float dismount = DISMOUNT_DISTANCE;
		float contact = CONTACT_REACH;
		int needed = m_iStrength;
		if (m_bHasty)
		{
			dismount = HASTY_DISMOUNT_DISTANCE;
			contact = HASTY_CONTACT_REACH;
			needed = m_iStrength / 2;
		}

		if (vector.DistanceXZ(place, m_vTarget) < dismount || GEORGE_IM_Tools.FindNearest(players, place, contact) || GEORGE_IM_Tools.CountLiving(m_Armor.m_Riders) < needed)
		{
			StopDriving();
			return;
		}

		if (vector.DistanceXZ(place, m_vLastPlace) > 6)
		{
			m_vLastPlace = place;
			m_fLastMoved = now;
		}
		else if (now - m_fLastMoved > STUCK_SECONDS)
		{
			StopDriving();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StopDriving()
	{
		m_bDriving = false;
		m_bGettingOut = m_Armor.m_Riders != null;
		m_fStoppedAt = GEORGE_IM_Tools.Now();
		GEORGE_IM_Tools.Halt(m_Armor.m_Vehicle, m_Armor.m_Driver);
	}

	//------------------------------------------------------------------------------------------------
	protected void Attack(notnull array<IEntity> players)
	{
		if (m_bGettingOut && GEORGE_IM_Tools.CountLiving(m_Armor.m_Riders) > 0)
		{
			m_bGettingOut = GEORGE_IM_Tools.GetOut(m_Armor.m_Riders) > 0 && GEORGE_IM_Tools.Now() - m_fStoppedAt < DISMOUNT_SECONDS;
			return;
		}

		if (!m_bAttacking)
		{
			m_bAttacking = true;
			if (GEORGE_IM_Tools.CountLiving(m_Armor.m_Riders) > 0)
				GEORGE_IM_Tools.Order(m_Armor.m_Riders, GEORGE_IM_Tools.SEARCH, GEORGE_IM_Tools.Around(m_vTarget, 0, 60), 60);

			// The gun follows the soldiers, but stays out of the houses.
			if (m_Armor.CanDrive() && GEORGE_IM_Tools.CountLiving(m_Armor.m_Gunner) > 0)
			{
				vector place = m_Armor.m_Vehicle.GetOrigin();
				float distance = vector.DistanceXZ(place, m_vTarget);
				float edge = 110;
				if (m_bHasty)
					edge = 70;

				if (distance > edge + 20)
				{
					GEORGE_IM_Tools.SetHandBrake(m_Armor.m_Vehicle, false);
					GEORGE_IM_Tools.Order(m_Armor.m_Driver, GEORGE_IM_Tools.MOVE, GEORGE_IM_Tools.Ground(vector.Lerp(m_vTarget, place, edge / distance)), 20);
				}
			}

			return;
		}

		if (GEORGE_IM_Tools.CountLiving(m_Armor.m_Riders) == 0 || m_Armor.m_Riders.GetCurrentWaypoint())
			return;

		// The area is searched. Go for whoever is still near, or walk through once more.
		vector next = GEORGE_IM_Tools.Around(m_vTarget, 0, 90);
		IEntity prey = GEORGE_IM_Tools.FindNearest(players, m_vTarget, 350);
		if (prey)
			next = GEORGE_IM_Tools.Around(prey.GetOrigin(), 0, 40);

		GEORGE_IM_Tools.Order(m_Armor.m_Riders, GEORGE_IM_Tools.SEARCH, next, 40);
	}
}

//! One squad that attacks an objective on foot.
class GEORGE_IM_AttackSquad
{
	protected SCR_AIGroup m_Squad;
	protected int m_iStrength;
	protected vector m_vTarget;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_AttackSquad(notnull SCR_AIGroup squad, vector target)
	{
		m_Squad = squad;
		m_iStrength = GEORGE_IM_Tools.CountLiving(squad);
		m_vTarget = target;
		GEORGE_IM_Tools.Order(squad, GEORGE_IM_Tools.SEARCH, GEORGE_IM_Tools.Around(target, 0, 60), 60);
	}

	//------------------------------------------------------------------------------------------------
	string Describe()
	{
		if (GEORGE_IM_Tools.CountLiving(m_Squad) == 0)
			return "dead";

		return string.Format("on foot, soldiers=%1 distance=%2", GEORGE_IM_Tools.CountLiving(m_Squad), vector.DistanceXZ(GEORGE_IM_Tools.PlaceOf(m_Squad), m_vTarget));
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers of this squad that are left.
	int CountLiving()
	{
		return GEORGE_IM_Tools.CountLiving(m_Squad);
	}

	//------------------------------------------------------------------------------------------------
	int GetStrength()
	{
		return m_iStrength;
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players)
	{
		if (GEORGE_IM_Tools.CountLiving(m_Squad) == 0 || m_Squad.GetCurrentWaypoint())
			return;

		vector next = GEORGE_IM_Tools.Around(m_vTarget, 0, 90);
		IEntity prey = GEORGE_IM_Tools.FindNearest(players, m_vTarget, 350);
		if (prey)
			next = GEORGE_IM_Tools.Around(prey.GetOrigin(), 0, 40);

		GEORGE_IM_Tools.Order(m_Squad, GEORGE_IM_Tools.SEARCH, next, 40);
	}
}

//! A vehicle or a squad on foot that still has to be brought in.
class GEORGE_IM_Reinforcement
{
	//! Empty for a squad on foot.
	ResourceName m_sVehicle;
	vector m_vTarget;
	vector m_vStart;
	bool m_bHasty;
}

//! A counterattack that waits for its moment.
class GEORGE_IM_PendingAttack
{
	ref GEORGE_IM_Counterattack m_Plan;
	int m_iObjective;
	float m_fAt;
}

//! Russian commander with a car. They wait near an objective and drive off once the attack begins.
class GEORGE_IM_Commander
{
	protected static const float ESCAPE_DISTANCE = 1100;
	protected static const float STUCK_SECONDS = 60;

	protected ref GEORGE_IM_Armor m_Car;
	protected IEntity m_Commander;
	protected GEORGE_IM_ECommander m_eState = GEORGE_IM_ECommander.WAITING;
	protected vector m_vHome;
	protected vector m_vGoal;
	protected bool m_bOnFoot;
	protected vector m_vLastPlace;
	protected float m_fLastMoved;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_Commander(GEORGE_IM_Armor car, IEntity commander)
	{
		m_Car = car;
		m_Commander = commander;
		m_vHome = car.m_Vehicle.GetOrigin();
		GEORGE_IM_Tools.SetHandBrake(car.m_Vehicle, true);
	}

	//------------------------------------------------------------------------------------------------
	GEORGE_IM_ECommander GetState()
	{
		return m_eState;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		if (m_Commander)
			return m_Commander.GetOrigin();

		return m_vHome;
	}

	//------------------------------------------------------------------------------------------------
	//! Heads for the road that is farthest from all players.
	bool Flee(notnull array<IEntity> players)
	{
		if (m_eState != GEORGE_IM_ECommander.WAITING)
			return false;

		float best = -1;
		for (int i = 0; i < 24; i++)
		{
			vector place = GEORGE_IM_Tools.NearestRoad(GEORGE_IM_Tools.Around(m_vHome, 1300, 1700), 300);
			if (GEORGE_IM_Tools.IsWater(place))
				continue;

			float nearest = 5000;
			foreach (IEntity player : players)
				nearest = Math.Min(nearest, vector.DistanceXZ(player.GetOrigin(), place));

			if (nearest <= best)
				continue;

			best = nearest;
			m_vGoal = place;
		}

		if (best < 0)
			return false;

		m_eState = GEORGE_IM_ECommander.FLEEING;
		m_vLastPlace = GetPlace();
		m_fLastMoved = GEORGE_IM_Tools.Now();
		GEORGE_IM_Tools.SetHandBrake(m_Car.m_Vehicle, false);
		if (m_Car.CanDrive())
			GEORGE_IM_Tools.Order(m_Car.m_Driver, GEORGE_IM_Tools.MOVE, m_vGoal, 20);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Update()
	{
		if (m_eState != GEORGE_IM_ECommander.WAITING && m_eState != GEORGE_IM_ECommander.FLEEING)
			return;

		if (!GEORGE_IM_Tools.IsAlive(m_Commander))
		{
			m_eState = GEORGE_IM_ECommander.STOPPED;
			return;
		}

		if (m_eState == GEORGE_IM_ECommander.WAITING)
			return;

		vector place = GetPlace();
		if (vector.DistanceXZ(place, m_vHome) > ESCAPE_DISTANCE || vector.DistanceXZ(place, m_vGoal) < 50)
		{
			m_eState = GEORGE_IM_ECommander.ESCAPED;
			return;
		}

		if (m_bOnFoot)
		{
			if (GEORGE_IM_Tools.GetOut(m_Car.m_Riders) == 0 && !m_Car.m_Riders.GetCurrentWaypoint())
				GEORGE_IM_Tools.Order(m_Car.m_Riders, GEORGE_IM_Tools.MOVE, m_vGoal, 30);

			return;
		}

		float now = GEORGE_IM_Tools.Now();
		if (vector.DistanceXZ(place, m_vLastPlace) > 6)
		{
			m_vLastPlace = place;
			m_fLastMoved = now;
		}

		// With the car lost or stuck, they carry on by foot.
		if (!m_Car.CanDrive() || now - m_fLastMoved > STUCK_SECONDS)
		{
			m_bOnFoot = true;
			GEORGE_IM_Tools.Halt(m_Car.m_Vehicle, m_Car.m_Driver);
		}
	}
}

//! Carries out the events that were drawn for this match.
class GEORGE_IM_Director
{
	//! Room for a vehicle with crew and riders before the next part of an attack comes in.
	protected static const int LARGEST_PARTY = 12;
	protected GEORGE_IM_EventConfig m_Config;
	protected GEORGE_IM_EnemyConfig m_EnemyConfig;
	protected GEORGE_IM_EnemyForce m_Force;
	protected ref array<vector> m_aTowns = {};
	protected float m_fRadius;
	//! For each objective whether players were on it at the last look.
	protected ref array<bool> m_aOccupied = {};
	protected ref array<bool> m_aTouched = {};
	protected int m_iLastTouched = -1;
	protected ref array<ref GEORGE_IM_AttackVehicle> m_aVehicles = {};
	protected ref GEORGE_IM_Commander m_Commander;
	protected bool m_bReactionSent;
	protected bool m_bCounterattackSent;
	//! Vehicles and squads still to come, one at a time.
	protected ref array<ref GEORGE_IM_Reinforcement> m_aQueue = {};
	protected ref array<ref GEORGE_IM_AttackSquad> m_aSquads = {};
	protected ref array<int> m_aLost = {};
	protected float m_fAllTakenAt;
	protected ref array<ref GEORGE_IM_Counterattack> m_aPlans = {};
	protected ref array<ref GEORGE_IM_PendingAttack> m_aPending = {};
	protected ref array<string> m_aSent = {};
	protected ref array<vector> m_aTaken = {};
	protected float m_fNextUpdate;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_Director(GEORGE_IM_EventConfig config, GEORGE_IM_EnemyConfig enemyConfig, GEORGE_IM_EnemyForce force, notnull array<vector> towns, float radius)
	{
		m_Config = config;
		m_EnemyConfig = enemyConfig;
		m_Force = force;
		m_fRadius = radius;
		m_aTowns.Copy(towns);
		foreach (vector town : m_aTowns)
		{
			m_aOccupied.Insert(false);
			m_aTouched.Insert(false);
		}

		if (!m_Config || !m_Config.m_aCounterattacks)
			return;

		foreach (GEORGE_IM_Counterattack plan : m_Config.m_aCounterattacks)
			m_aPlans.Insert(plan);
	}

	//------------------------------------------------------------------------------------------------
	int CountTouched()
	{
		int count;
		foreach (bool touched : m_aTouched)
		{
			if (touched)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	GEORGE_IM_ECommander GetCommanderState()
	{
		if (!m_Commander)
			return GEORGE_IM_ECommander.NONE;

		return m_Commander.GetState();
	}

	//------------------------------------------------------------------------------------------------
	vector GetCommanderPlace()
	{
		if (!m_Commander)
			return vector.Zero;

		return m_Commander.GetPlace();
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players)
	{
		float now = GEORGE_IM_Tools.Now();
		if (now < m_fNextUpdate)
			return;

		m_fNextUpdate = now + 2;
		foreach (int index, vector town : m_aTowns)
		{
			bool occupied = GEORGE_IM_Tools.FindNearest(players, town, m_fRadius) != null;
			if (occupied && !m_aOccupied[index])
			{
				m_iLastTouched = index;
				m_aTouched[index] = true;
				PrintFormat("GEORGE_IM | Players entered objective %1", index + 1);
			}

			m_aOccupied[index] = occupied;
		}

		if (m_Commander)
			m_Commander.Update();

		for (int i = m_aPending.Count() - 1; i >= 0; i--)
		{
			if (now < m_aPending[i].m_fAt)
				continue;

			// With players on every way in, it is tried again a little later.
			if (Launch(m_aPending[i].m_Plan, m_aPending[i].m_iObjective, players))
				m_aPending.Remove(i);
			else
				m_aPending[i].m_fAt = now + 20;
		}

		if (!m_aQueue.IsEmpty() && m_Force.MakeRoom(LARGEST_PARTY, players))
			SendNext(players);

		foreach (GEORGE_IM_AttackSquad squad : m_aSquads)
			squad.Update(players);

		foreach (GEORGE_IM_AttackVehicle vehicle : m_aVehicles)
			vehicle.Update(players);
	}

	//------------------------------------------------------------------------------------------------
	//! Plans what follows the capture of an objective. Objectives are counted from 0.
	bool ObjectiveTaken(int objective)
	{
		if (!m_Config || objective < 0 || objective >= m_aTowns.Count() || m_aLost.Contains(objective))
			return false;

		m_aLost.Insert(objective);
		if (m_aLost.Count() == m_aTowns.Count())
		{
			m_fAllTakenAt = GEORGE_IM_Tools.Now();
			if (m_Config.m_aFinalAssault)
			{
				foreach (GEORGE_IM_Counterattack platoon : m_Config.m_aFinalAssault)
					Prepare(platoon, objective);
			}

			return true;
		}

		if (m_aPlans.IsEmpty())
			return true;

		int pick = Math.RandomInt(0, m_aPlans.Count());
		Prepare(m_aPlans[pick], objective);
		m_aPlans.RemoveOrdered(pick);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! True once all objectives were taken and the attacks that followed are beaten or have had their time.
	//! \param earliest seconds after the last capture before the attack can count as beaten
	//! \param latest seconds after the last capture when it is over in any case
	//! \param share share of the attackers that may still be alive
	bool AreAttacksOver(float earliest, float latest, float share)
	{
		if (m_aTowns.IsEmpty() || m_aLost.Count() < m_aTowns.Count())
			return false;

		float passed = GEORGE_IM_Tools.Now() - m_fAllTakenAt;
		if (passed >= latest)
			return true;

		if (passed < earliest || !m_aPending.IsEmpty() || !m_aQueue.IsEmpty())
			return false;

		int strength;
		int living;
		foreach (GEORGE_IM_AttackVehicle vehicle : m_aVehicles)
		{
			strength += vehicle.GetStrength();
			living += vehicle.CountLiving();
		}

		foreach (GEORGE_IM_AttackSquad squad : m_aSquads)
		{
			strength += squad.GetStrength();
			living += squad.CountLiving();
		}

		return living <= strength * share;
	}

	//------------------------------------------------------------------------------------------------
	//! True once the counterattack with this name has set out.
	bool HasSent(string name)
	{
		return m_aSent.Contains(name);
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare(notnull GEORGE_IM_Counterattack plan, int objective)
	{
		GEORGE_IM_PendingAttack pending = new GEORGE_IM_PendingAttack();
		pending.m_Plan = plan;
		pending.m_iObjective = objective;
		pending.m_fAt = GEORGE_IM_Tools.Now() + plan.m_fDelay;
		m_aPending.Insert(pending);
		PrintFormat("GEORGE_IM | Objective %1 taken, %2 follows in %3 s", objective + 1, plan.m_sName, plan.m_fDelay);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Launch(notnull GEORGE_IM_Counterattack plan, int objective, notnull array<IEntity> players)
	{
		vector target = m_aTowns[objective];
		array<vector> starts = {};
		array<vector> footStarts = {};
		for (int i = 0; i < plan.m_iDirections; i++)
		{
			vector start;
			if (plan.m_aVehicles && !plan.m_aVehicles.IsEmpty())
			{
				// A second group comes along another road, if there is one.
				bool found = FindStart(target, players, start);
				for (int attempt = 0; attempt < 10 && found && GEORGE_IM_Tools.FindNearestPlace(starts, start) < 700; attempt++)
					found = FindStart(target, players, start);

				if (found)
					starts.Insert(start);
			}

			if (plan.m_iFootSquads > 0 && FindFootStart(target, players, footStarts, start))
				footStarts.Insert(start);
		}

		if (starts.IsEmpty() && footStarts.IsEmpty())
			return false;

		if (!starts.IsEmpty())
		{
			foreach (int index, ResourceName vehicle : plan.m_aVehicles)
				Enqueue(vehicle, target, starts[index % starts.Count()], plan.m_bHasty);
		}

		if (!footStarts.IsEmpty())
		{
			for (int squad = 0; squad < plan.m_iFootSquads; squad++)
				Enqueue(string.Empty, target, footStarts[squad % footStarts.Count()], false);
		}

		m_aSent.Insert(plan.m_sName);
		PrintFormat("GEORGE_IM | %1 heads for objective %2, by vehicle from %3, on foot from %4", plan.m_sName, objective + 1, starts, footStarts);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Enqueue(ResourceName vehicle, vector target, vector start, bool hasty)
	{
		GEORGE_IM_Reinforcement next = new GEORGE_IM_Reinforcement();
		next.m_sVehicle = vehicle;
		next.m_vTarget = target;
		next.m_vStart = start;
		next.m_bHasty = hasty;
		m_aQueue.Insert(next);
	}

	//------------------------------------------------------------------------------------------------
	//! Out of sight of the players, and on another side than the squads before.
	protected bool FindFootStart(vector target, notnull array<IEntity> players, notnull array<vector> others, out vector start)
	{
		array<float> distances = {450.0, 300.0};
		foreach (float clear : distances)
		{
			for (int i = 0; i < 80; i++)
			{
				vector place = GEORGE_IM_Tools.Around(target, 550, 800);
				if (GEORGE_IM_Tools.IsWater(place) || GEORGE_IM_Tools.Steepness(place, 8) > 0.35)
					continue;

				if (GEORGE_IM_Tools.FindNearestPlace(others, place) < 500 || GEORGE_IM_Tools.FindNearest(players, place, clear))
					continue;

				start = place;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool Execute(GEORGE_IM_EEventOrder order, notnull array<IEntity> players)
	{
		if (!m_Config)
			return false;

		switch (order)
		{
			case GEORGE_IM_EEventOrder.SEND_REACTION_FORCE:
			{
				if (m_bReactionSent || !m_Config.m_aReactionVehicles || m_Config.m_aReactionVehicles.IsEmpty())
					return false;

				array<ResourceName> vehicles = {};
				for (int i = 0; i < m_Config.m_iReactionVehicles; i++)
					vehicles.Insert(m_Config.m_aReactionVehicles.GetRandomElement());

				m_bReactionSent = Queue(vehicles, players);
				return m_bReactionSent;
			}

			case GEORGE_IM_EEventOrder.SEND_COUNTERATTACK:
			{
				if (m_bCounterattackSent)
					return false;

				array<ResourceName> armor = {};
				for (int k = 0; k < m_Config.m_iCounterattackVehicles; k++)
					armor.Insert(m_Config.m_sCounterattackVehicle);

				m_bCounterattackSent = Queue(armor, players);
				return m_bCounterattackSent;
			}

			case GEORGE_IM_EEventOrder.PLACE_COMMANDER:
				return PlaceCommander();

			case GEORGE_IM_EEventOrder.START_COMMANDER:
				return m_Commander && m_Commander.Flee(players);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the vehicles to the objective entered last.
	protected bool Queue(notnull array<ResourceName> vehicles, notnull array<IEntity> players)
	{
		return Attack(m_iLastTouched, vehicles, players);
	}

	//------------------------------------------------------------------------------------------------
	//! All vehicles of one attack come from the same direction, out of sight. Objectives are counted from 0.
	bool Attack(int objective, notnull array<ResourceName> vehicles, notnull array<IEntity> players)
	{
		if (objective < 0 || objective >= m_aTowns.Count() || vehicles.IsEmpty())
			return false;

		vector target = m_aTowns[objective];
		vector start;
		if (!FindStart(target, players, start))
		{
			Print("GEORGE_IM | No way in found for reinforcements", LogLevel.WARNING);
			return false;
		}

		foreach (ResourceName vehicle : vehicles)
			Enqueue(vehicle, target, start, false);

		PrintFormat("GEORGE_IM | %1 vehicles head for objective %2 from %3", vehicles.Count(), objective + 1, start);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindStart(vector target, notnull array<IEntity> players, out vector start)
	{
		// Rather a little closer than no attack at all.
		array<float> distances = {700.0, 500.0};
		foreach (float clear : distances)
		{
			for (int i = 0; i < 80; i++)
			{
				vector place = GEORGE_IM_Tools.NearestRoad(GEORGE_IM_Tools.Around(target, 900, 1500), 200);
				if (GEORGE_IM_Tools.IsWater(place) || GEORGE_IM_Tools.Steepness(place, 8) > 0.2 || vector.DistanceXZ(place, target) < 750)
					continue;

				if (GEORGE_IM_Tools.FindNearest(players, place, clear))
					continue;

				start = place;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void SendNext(notnull array<IEntity> players)
	{
		GEORGE_IM_Reinforcement next = m_aQueue[0];
		m_aQueue.RemoveOrdered(0);
		vector target = next.m_vTarget;
		vector start = next.m_vStart;
		if (next.m_sVehicle.IsEmpty())
		{
			SendSquad(start, target);
			return;
		}

		vector place;
		if (!GEORGE_IM_Tools.FindPlace(start, 0, 40, 5, m_aTaken, place, 80) && !GEORGE_IM_Tools.FindPlace(start, 0, 120, 4.5, m_aTaken, place, 150))
			place = start;

		GEORGE_IM_Armor armor = m_Force.SpawnArmor(place, GEORGE_IM_Tools.Heading(place, target), m_EnemyConfig.m_aSquads.GetRandomElement(), next.m_sVehicle);
		if (!armor)
			return;

		GEORGE_IM_AttackVehicle vehicle = new GEORGE_IM_AttackVehicle(armor, target, next.m_bHasty);
		m_aVehicles.Insert(vehicle);
		PrintFormat("GEORGE_IM | Reinforcement vehicle: %1", vehicle.Describe());
	}

	//------------------------------------------------------------------------------------------------
	protected void SendSquad(vector start, vector target)
	{
		vector place;
		if (!GEORGE_IM_Tools.FindPlace(start, 0, 60, 3, m_aTaken, place, 80))
			place = start;

		SCR_AIGroup group = m_Force.SpawnGroup(place);
		if (!group)
			return;

		GEORGE_IM_Squad squad = m_EnemyConfig.m_aSquads.GetRandomElement();
		foreach (ResourceName soldier : squad.m_aSoldiers)
			m_Force.SpawnSoldier(soldier, group, place);

		m_aSquads.Insert(new GEORGE_IM_AttackSquad(group, target));
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlaceCommander()
	{
		if (m_Commander || !m_Config.m_CommanderParty)
			return false;

		vector town = m_aTowns.GetRandomElement();
		vector place;
		if (!GEORGE_IM_Tools.FindPlace(GEORGE_IM_Tools.NearestRoad(town, 150), 0, 40, 4, m_aTaken, place, 80) && !GEORGE_IM_Tools.FindPlace(town, 0, 140, 4, m_aTaken, place, 150))
			return false;

		GEORGE_IM_Armor car = m_Force.SpawnArmor(place, Math.RandomFloat(0, 360), m_Config.m_CommanderParty, m_Config.m_sCommanderCar);
		if (!car || !car.m_Riders)
			return false;

		array<AIAgent> agents = {};
		car.m_Riders.GetAgents(agents);
		if (agents.IsEmpty() || !agents[0].GetControlledEntity())
			return false;

		m_Commander = new GEORGE_IM_Commander(car, agents[0].GetControlledEntity());
		PrintFormat("GEORGE_IM | Commander waits at %1", place);
		return true;
	}
}
