enum WADE_CL_EAttackState
{
	WAITING,
	DRIVING,
	ATTACKING,
	BROKEN
}

//! The Russian reserve. It leaves Berezino in BTRs once the town is lost, stops on the road just before the town
//! comes into view, and attacks: the soldiers on foot over two of several approaches, the BTRs behind them.
[BaseContainerProps()]
class WADE_CL_Counterattack
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Armored vehicle.", "et")]
	protected ResourceName m_sVehicle;

	[Attribute("", UIWidgets.EditBox, "Role of the driver.")]
	protected string m_sDriver;

	[Attribute("", UIWidgets.EditBox, "Role of the gunner.")]
	protected string m_sGunner;

	[Attribute("", UIWidgets.EditBox, "Roles of the soldiers in the back.")]
	protected ref array<string> m_aPassengers;

	[Attribute("2", UIWidgets.EditBox, "Vehicles against a small platoon.", params: "1 8")]
	protected int m_iMinVehicles;

	[Attribute("3", UIWidgets.EditBox, "Vehicles against a full platoon.", params: "1 8")]
	protected int m_iMaxVehicles;

	[Attribute("9", UIWidgets.EditBox, "Living players for each vehicle.", params: "1 100")]
	protected float m_fPlayersPerVehicle;

	[Attribute("60", UIWidgets.EditBox, "Seconds from the loss of the town until the column sets out.", params: "0 3600")]
	protected float m_fDelay;

	[Attribute("", UIWidgets.EditBox, "Where the vehicles start, first one first: x z; x z; ...")]
	protected string m_sStart;

	[Attribute("", UIWidgets.EditBox, "Road from there to the place where the first vehicle lets its soldiers out: x z; x z; ...")]
	protected string m_sRoad;

	[Attribute("22", UIWidgets.EditBox, "Meters between the vehicles when they stop.", params: "10 100")]
	protected float m_fSpacing;

	[Attribute("", UIWidgets.EditBox, "Approaches into the town, each: x z; x z; ...")]
	protected ref array<string> m_aApproaches;

	[Attribute("", UIWidgets.EditBox, "Firing places of the vehicles on their way into the town, nearest first: x z; x z; ...")]
	protected string m_sSupport;

	[Attribute("0.25", UIWidgets.Slider, "The attack is broken when only this share of the soldiers is left and no vehicle can shoot.", params: "0 1 0.05")]
	protected float m_fBrokenShare;

	protected WADE_CL_DirectorScript m_Director;
	protected WADE_CL_EAttackState m_eState = WADE_CL_EAttackState.WAITING;
	protected float m_fLaunchAt = -1;
	protected float m_fStateSince;
	protected int m_iSoldiers;
	protected ref array<ref WADE_CL_CrewedVehicle> m_aColumn = {};
	protected ref array<vector> m_aRoad = {};
	protected ref array<vector> m_aSupport = {};
	//! What each vehicle does after the stop: time of the stop, zero while it still drives.
	protected ref array<float> m_aStopped = {};
	protected ref array<int> m_aFiringPlace = {};

	//! Nobody should see the vehicles appear, so they wait while a player is this close to their start, in meters.
	protected static const float UNSEEN_REACH = 250;
	//! But they do not wait longer than this many seconds.
	protected static const float MAX_WAIT_SECONDS = 120;
	//! Seconds between two vehicles that set out.
	protected static const float START_SECONDS = 15;
	//! How close a driver has to come to a place on the road before he heads for the next one, in meters.
	protected static const float ROAD_REACH = 20;
	protected static const float STUCK_SECONDS = 40;
	protected static const int MAX_STUCK = 3;
	//! Seconds the vehicles give their soldiers before they follow. Whoever still sits then gets out without climbing.
	protected static const float FOLLOW_SECONDS = 25;
	//! Seconds after which a vehicle moves on even if somebody could not get out.
	protected static const float LAST_OUT_SECONDS = 45;
	//! Seconds a vehicle shoots from one place before it moves up.
	protected static const float PLACE_SECONDS = 60;
	protected static const float HUNT_REACH = 350;
	//! How close the leader of a squad has to come to a place of the approach, in meters.
	protected static const float APPROACH_REACH = 30;
	//! Seconds after which a stalled attack counts as broken.
	protected static const float MAX_SECONDS = 1500;

	//------------------------------------------------------------------------------------------------
	void Launch(notnull WADE_CL_DirectorScript director)
	{
		if (m_fLaunchAt >= 0)
			return;

		m_Director = director;
		m_fLaunchAt = WADE_CL_Tools.Now() + m_fDelay;
		m_aRoad = WADE_CL_Tools.ReadPlaces(m_sRoad);
		m_aSupport = WADE_CL_Tools.ReadPlaces(m_sSupport);
	}

	//------------------------------------------------------------------------------------------------
	WADE_CL_EAttackState GetState()
	{
		return m_eState;
	}

	//------------------------------------------------------------------------------------------------
	array<ref WADE_CL_CrewedVehicle> GetColumn()
	{
		return m_aColumn;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetState(WADE_CL_EAttackState state)
	{
		m_eState = state;
		m_fStateSince = WADE_CL_Tools.Now();
		PrintFormat("WADE_CL | Counterattack: %1", typename.EnumToString(WADE_CL_EAttackState, state));
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players, vector town)
	{
		if (m_fLaunchAt < 0 || m_eState == WADE_CL_EAttackState.BROKEN)
			return;

		float now = WADE_CL_Tools.Now();
		if (m_eState == WADE_CL_EAttackState.WAITING)
		{
			if (CanSetOut(players, now))
				SetOut(players.Count());

			return;
		}

		foreach (int i, WADE_CL_CrewedVehicle unit : m_aColumn)
		{
			if (unit.CountLiving() == 0)
			{
				// Nobody left who could reach the stop. The others attack without them.
				if (m_aStopped[i] == 0)
					m_aStopped[i] = now;

				continue;
			}

			if (m_aStopped[i] == 0)
				Drive(i, unit, players, now);
			else
				Attack(i, unit, players, town, now);
		}

		if (m_eState == WADE_CL_EAttackState.DRIVING && !m_aStopped.Contains(0))
			SetState(WADE_CL_EAttackState.ATTACKING);

		if (IsBroken(now))
			SetState(WADE_CL_EAttackState.BROKEN);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBroken(float now)
	{
		int living;
		bool armor;
		foreach (WADE_CL_CrewedVehicle unit : m_aColumn)
		{
			living += unit.CountLiving();
			if (unit.CanShoot())
				armor = true;
		}

		if (living == 0 || (!armor && living <= m_iSoldiers * m_fBrokenShare))
			return true;

		return m_eState == WADE_CL_EAttackState.ATTACKING && now - m_fStateSince > MAX_SECONDS;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanSetOut(notnull array<IEntity> players, float now)
	{
		if (now < m_fLaunchAt)
			return false;

		array<vector> starts = WADE_CL_Tools.ReadPlaces(m_sStart);
		return starts.IsEmpty() || now >= m_fLaunchAt + MAX_WAIT_SECONDS || !WADE_CL_Tools.FindNearest(players, starts[0], UNSEEN_REACH);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetOut(int players)
	{
		array<vector> starts = WADE_CL_Tools.ReadPlaces(m_sStart);
		int vehicles = Math.Clamp(Math.Ceil(players / m_fPlayersPerVehicle), m_iMinVehicles, m_iMaxVehicles);
		vehicles = Math.Min(vehicles, starts.Count());
		if (vehicles == 0 || m_aRoad.Count() < 2)
		{
			SetState(WADE_CL_EAttackState.BROKEN);
			return;
		}

		for (int i; i < vehicles; i++)
		{
			vector ahead = m_aRoad[0];
			if (i > 0)
				ahead = starts[i - 1];

			vector start = starts[i];
			float heading = WADE_CL_Tools.HeadingOf(ahead - start);
			WADE_CL_CrewedVehicle unit = m_Director.SpawnCrewed(string.Format("BTR %1", i + 1), m_sVehicle, m_sDriver, m_sGunner, m_aPassengers, start, heading);
			if (!unit)
				continue;

			// They start one after the other, so nobody runs into the one ahead.
			unit.m_fLastMoved = WADE_CL_Tools.Now() + 4 + START_SECONDS * i;
			m_iSoldiers += unit.m_iSoldiers;
			m_aColumn.Insert(unit);
			m_aStopped.Insert(0);
			m_aFiringPlace.Insert(-1);
		}

		PrintFormat("WADE_CL | Counterattack: %1 vehicles with %2 soldiers against %3 players", m_aColumn.Count(), m_iSoldiers, players);
		SetState(WADE_CL_EAttackState.DRIVING);
	}

	//------------------------------------------------------------------------------------------------
	// On the road
	//------------------------------------------------------------------------------------------------
	protected void Drive(int index, WADE_CL_CrewedVehicle unit, notnull array<IEntity> players, float now)
	{
		if (!unit.CanDrive())
		{
			LetOut(index, unit, now, "cannot drive");
			return;
		}

		vector place = unit.m_Vehicle.GetOrigin();
		vector stop = m_aRoad[m_aRoad.Count() - 1];
		if (vector.DistanceXZ(place, stop) < 12 + m_fSpacing * index)
		{
			LetOut(index, unit, now, "short of the town");
			return;
		}

		bool contact = WADE_CL_Tools.IsInCombat(unit.m_Squad) || WADE_CL_Tools.IsInCombat(unit.m_Gunner) || unit.CountLiving() < unit.m_iSoldiers;
		if (contact && WADE_CL_Tools.FindNearest(players, place, 300))
		{
			LetOut(index, unit, now, "in contact");
			return;
		}

		if (now < unit.m_fLastMoved)
			return;

		if (vector.DistanceXZ(place, unit.m_vLastPlace) > 6)
		{
			unit.m_vLastPlace = place;
			unit.m_fLastMoved = now;
			unit.m_iStuck = 0;
		}

		bool stuck = now - unit.m_fLastMoved > STUCK_SECONDS;
		if (stuck)
		{
			unit.m_iStuck++;
			unit.m_fLastMoved = now;
			PrintFormat("WADE_CL | %1 is stuck at %2", unit.m_sLabel, place);
			if (unit.m_iStuck > MAX_STUCK)
			{
				LetOut(index, unit, now, "stuck");
				return;
			}
		}

		// The driver gets the whole road at once. With one place at a time he would stop at each of them.
		array<AIWaypoint> orders = {};
		unit.m_Driver.GetWaypoints(orders);
		if (!stuck && !orders.IsEmpty())
			return;

		int first = m_aRoad.Count() - Math.Max(orders.Count(), 1);
		if (!unit.m_bUnderway)
			first = 0;

		unit.m_bUnderway = true;
		WADE_CL_Tools.SetHandBrake(unit.m_Vehicle, false);
		WADE_CL_Tools.ClearOrders(unit.m_Driver);
		int last = m_aRoad.Count() - 1;
		for (int i = first; i < last; i++)
		{
			WADE_CL_Tools.AddOrder(unit.m_Driver, WADE_CL_Tools.MOVE, m_aRoad[i], ROAD_REACH);
		}

		WADE_CL_Tools.AddOrder(unit.m_Driver, WADE_CL_Tools.MOVE, m_aRoad[last], 6);
	}

	//------------------------------------------------------------------------------------------------
	//! Stops a vehicle, lets its soldiers out and gives them an approach into the town.
	protected void LetOut(int index, WADE_CL_CrewedVehicle unit, float now, string reason)
	{
		m_aStopped[index] = now;
		WADE_CL_Tools.SetHandBrake(unit.m_Vehicle, true);
		if (unit.m_Driver)
			WADE_CL_Tools.ClearOrders(unit.m_Driver);

		int count;
		if (unit.m_Squad)
		{
			WADE_CL_Tools.ClearOrders(unit.m_Squad);
			count = WADE_CL_Tools.GetOut(unit.m_Squad);
			if (!m_aApproaches.IsEmpty())
			{
				foreach (vector place : WADE_CL_Tools.ReadPlaces(m_aApproaches[PickApproach(index)]))
				{
					WADE_CL_Tools.AddOrder(unit.m_Squad, WADE_CL_Tools.MOVE, WADE_CL_Tools.Scatter(place, 8), 12);
				}
			}
		}

		if (!WADE_CL_Tools.IsAlive(unit.m_Vehicle))
		{
			if (unit.m_Driver)
				WADE_CL_Tools.GetOut(unit.m_Driver);

			if (unit.m_Gunner)
				WADE_CL_Tools.GetOut(unit.m_Gunner);
		}

		PrintFormat("WADE_CL | %1 lets %2 soldiers out: %3", unit.m_sLabel, count, reason);
	}

	//------------------------------------------------------------------------------------------------
	protected int m_iApproach = -1;

	//------------------------------------------------------------------------------------------------
	//! The squads split over two approaches that differ from one match to the next.
	protected int PickApproach(int index)
	{
		int count = m_aApproaches.Count();
		if (m_iApproach < 0)
			m_iApproach = Math.RandomInt(0, count);

		return (m_iApproach + index % 2) % count;
	}

	//------------------------------------------------------------------------------------------------
	// In the attack
	//------------------------------------------------------------------------------------------------
	protected void Attack(int index, WADE_CL_CrewedVehicle unit, notnull array<IEntity> players, vector town, float now)
	{
		// The vehicle stays until its soldiers are out.
		float stopped = now - m_aStopped[index];
		if (unit.m_Squad && stopped < LAST_OUT_SECONDS && WADE_CL_Tools.GetOut(unit.m_Squad, stopped > FOLLOW_SECONDS) > 0)
			return;

		// On foot: along the approach first, then after every player they can find.
		if (WADE_CL_Tools.CountLiving(unit.m_Squad) > 0)
		{
			vector place = WADE_CL_Tools.GetPlaceOf(unit.m_Squad);
			AIWaypoint order = unit.m_Squad.GetCurrentWaypoint();
			bool approaching = order && !SCR_SearchAndDestroyWaypoint.Cast(order) && stopped < 240;
			if (!approaching || WADE_CL_Tools.FindNearest(players, place, 90))
				WADE_CL_Tools.Hunt(unit.m_Squad, players, town, HUNT_REACH);
			else if (vector.DistanceXZ(place, order.GetOrigin()) < APPROACH_REACH)
				unit.m_Squad.CompleteWaypoint(order);
			else
				WADE_CL_Tools.Press(unit.m_Squad, order.GetOrigin());
		}

		if (!unit.CanDrive() || !unit.CanShoot() || stopped < FOLLOW_SECONDS + 10 * index)
			return;

		// The vehicles move up from one firing place to the next while their gunners have nothing to shoot at.
		if (m_aSupport.IsEmpty() || (m_aFiringPlace[index] >= 0 && now - unit.m_fLastMoved < PLACE_SECONDS))
			return;

		if (WADE_CL_Tools.IsInCombat(unit.m_Gunner) && now - unit.m_fLastMoved < 2 * PLACE_SECONDS)
			return;

		int last = m_aSupport.Count() - 1 - index;
		int next = Math.Min(m_aFiringPlace[index] + 1, Math.Max(last, 0));
		if (next == m_aFiringPlace[index])
			return;

		m_aFiringPlace[index] = next;
		unit.m_fLastMoved = now;
		WADE_CL_Tools.SetHandBrake(unit.m_Vehicle, false);
		WADE_CL_Tools.Order(unit.m_Driver, WADE_CL_Tools.MOVE, m_aSupport[next], 8);
	}
}
