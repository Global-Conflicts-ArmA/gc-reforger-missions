//! On Station: a vehicle with its crew. Driver, gunner and passengers are separate squads, so each can get
//! its own orders.
class WADE_OS_Ride
{
	static const float NEXT_POINT = 55; // Meters before a road point at which the driver gets the next one
	static const float LEG = 110; // Meters of road in one order. Drivers brake for every order, so short ones make them slow.
	static const float STUCK_AFTER = 24; // Seconds between two looks at the progress
	static const float STUCK_UNDER = 22; // Meters that count as progress in that time
	static const int GIVE_UP = 10; // Looks without progress after which it counts as broken down

	string m_sName;
	ResourceName m_sPrefab;
	vector m_vPlace;
	float m_fHeading;
	bool m_bHostile;
	//! The task depends on this one, so it never counts as broken down.
	bool m_bVital;
	IEntity m_Body;
	ref WADE_OS_Squad m_Driver;
	ref WADE_OS_Squad m_Gunner;
	ref WADE_OS_Squad m_Riders;
	//! Kilometers per hour on an open road.
	float m_fSpeed = 45;
	protected ref array<vector> m_aRoute;
	protected int m_iNext;
	protected bool m_bSpawned;
	protected bool m_bDriving;
	protected bool m_bHalted;
	protected bool m_bArrived;
	protected vector m_vLast;
	protected float m_fStuck;
	protected int m_iTries;
	protected int m_iInRow;
	protected bool m_bBroken;
	protected float m_fRolling;

	//------------------------------------------------------------------------------------------------
	void SpawnBody()
	{
		if (m_bSpawned)
			return;

		m_bSpawned = true;
		vector transform[4];
		Math3D.AnglesToMatrix(Vector(m_fHeading, 0, 0), transform);
		transform[3] = WADE_OS_Tools.Ground(m_vPlace);
		SCR_TerrainHelper.SnapAndOrientToTerrain(transform, GetGame().GetWorld());
		transform[3] = transform[3] + transform[1] * 0.3;
		m_Body = WADE_OS_Tools.Spawn(m_sPrefab, transform);
		m_vLast = m_vPlace;
		if (m_bHalted || !m_bDriving)
			WADE_OS_Tools.SetHandBrake(m_Body, true);
	}

	//------------------------------------------------------------------------------------------------
	void ListSquads(notnull array<WADE_OS_Squad> squads)
	{
		if (m_Driver)
			squads.Insert(m_Driver);

		if (m_Gunner)
			squads.Insert(m_Gunner);

		if (m_Riders)
			squads.Insert(m_Riders);
	}

	//------------------------------------------------------------------------------------------------
	//! Its state in a few words, for the log.
	string Report()
	{
		if (!IsReady())
			return m_sName + " not ready";

		string word = "parked";
		if (IsWrecked())
			word = "wrecked";
		else if (IsStopped())
			word = "stopped";
		else if (m_bArrived)
			word = "arrived";
		else if (m_bHalted)
			word = "halted";
		else if (m_bDriving)
			word = "driving";

		float pace = GetWayDone() / Math.Max(m_fRolling, 1) * 3.6;
		return string.Format("%1 %2, crew %3, %4 m done, %5 m left, %6 tries, %7 of %8 km/h", m_sName, word, CountCrew(), Math.Round(GetWayDone()), Math.Round(GetWayLeft()), m_iTries, Math.Round(pace), m_fSpeed);
	}

	//------------------------------------------------------------------------------------------------
	// State
	//------------------------------------------------------------------------------------------------
	bool IsReady()
	{
		if (!m_bSpawned)
			return false;

		array<WADE_OS_Squad> squads = {};
		ListSquads(squads);
		foreach (WADE_OS_Squad squad : squads)
		{
			if (!squad.IsReady())
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWrecked()
	{
		return m_bSpawned && WADE_OS_Tools.IsWrecked(m_Body);
	}

	//------------------------------------------------------------------------------------------------
	//! Still has its driver, its engine and its wheels under it.
	bool CanDrive()
	{
		if (!m_bSpawned)
			return true;

		if (m_bBroken || IsWrecked() || !m_Driver || m_Driver.Alive() == 0)
			return false;

		DamageManagerComponent damage = DamageManagerComponent.Cast(m_Body.FindComponent(DamageManagerComponent));
		return !damage || damage.GetMovementDamage() < 1;
	}

	//------------------------------------------------------------------------------------------------
	bool CanShoot()
	{
		return !IsWrecked() && m_Gunner && m_Gunner.Alive() > 0;
	}

	//------------------------------------------------------------------------------------------------
	int CountCrew()
	{
		int count;
		array<WADE_OS_Squad> squads = {};
		ListSquads(squads);
		foreach (WADE_OS_Squad squad : squads)
		{
			count += squad.Alive();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Out of the fight: wrecked, or stopped for good without a gunner.
	bool IsStopped()
	{
		return IsWrecked() || (!CanDrive() && !CanShoot());
	}

	//------------------------------------------------------------------------------------------------
	vector Where()
	{
		if (m_Body)
			return m_Body.GetOrigin();

		if (m_bSpawned)
			return m_vLast;

		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	bool IsNear(vector place, float radius)
	{
		return vector.DistanceXZ(Where(), place) < radius;
	}

	//------------------------------------------------------------------------------------------------
	//! Meters per second.
	float GetPace()
	{
		if (!m_Body || !m_Body.GetPhysics())
			return 0;

		return m_Body.GetPhysics().GetVelocity().Length();
	}

	//------------------------------------------------------------------------------------------------
	// Driving
	//------------------------------------------------------------------------------------------------
	//! Follows a road from the point nearest to the vehicle to its end.
	void Drive(notnull array<vector> route, float speed)
	{
		m_aRoute = {};
		m_aRoute.Copy(route);
		m_fSpeed = speed;
		m_bDriving = true;
		m_bArrived = false;
		m_bHalted = false;
		m_iTries = 0;
		m_iInRow = 0;
		m_fStuck = 0;
		m_iNext = FindNextPoint();
		OrderNext();
	}

	//------------------------------------------------------------------------------------------------
	protected int FindNextPoint()
	{
		float driven = WADE_OS_Tools.DistanceAlong(m_aRoute, Where());
		float walked;
		for (int i = 1, count = m_aRoute.Count(); i < count; i++)
		{
			walked += vector.DistanceXZ(m_aRoute[i - 1], m_aRoute[i]);
			if (walked > driven + LEG)
				return i;
		}

		return m_aRoute.Count() - 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderNext()
	{
		if (!m_Driver || !m_Body || m_bHalted || !m_aRoute.IsIndexValid(m_iNext))
			return;

		WADE_OS_Tools.SetHandBrake(m_Body, false);
		AICarMovementComponent movement = AICarMovementComponent.Cast(m_Body.FindComponent(AICarMovementComponent));
		if (movement)
			movement.SetCruiseSpeed(m_fSpeed);

		m_Driver.MoveTo(m_aRoute[m_iNext], 12);
	}

	//------------------------------------------------------------------------------------------------
	void SetSpeed(float speed)
	{
		if (Math.AbsFloat(speed - m_fSpeed) < 1)
			return;

		m_fSpeed = speed;
		if (!m_Body)
			return;

		AICarMovementComponent movement = AICarMovementComponent.Cast(m_Body.FindComponent(AICarMovementComponent));
		if (movement)
			movement.SetCruiseSpeed(speed);
	}

	//------------------------------------------------------------------------------------------------
	//! Stops where it is. Go() continues the same road.
	void Halt()
	{
		if (m_bHalted)
			return;

		m_bHalted = true;
		if (m_Driver)
			m_Driver.ClearOrders();

		WADE_OS_Tools.SetHandBrake(m_Body, true);
	}

	//------------------------------------------------------------------------------------------------
	void Go()
	{
		if (!m_bHalted)
			return;

		m_bHalted = false;
		m_fStuck = 0;
		if (!m_bDriving || m_bArrived || !m_aRoute)
			return;

		m_iNext = FindNextPoint();
		OrderNext();
	}

	//------------------------------------------------------------------------------------------------
	bool IsHalted()
	{
		return m_bHalted;
	}

	//------------------------------------------------------------------------------------------------
	bool HasArrived()
	{
		return m_bArrived;
	}

	//------------------------------------------------------------------------------------------------
	//! Meters of road left to the end of the route.
	float GetWayLeft()
	{
		if (!m_aRoute)
			return 0;

		return WADE_OS_Tools.LengthOf(m_aRoute) - WADE_OS_Tools.DistanceAlong(m_aRoute, Where());
	}

	//------------------------------------------------------------------------------------------------
	//! Meters driven from the start of the route.
	float GetWayDone()
	{
		if (!m_aRoute)
			return 0;

		return WADE_OS_Tools.DistanceAlong(m_aRoute, Where());
	}

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		array<WADE_OS_Squad> squads = {};
		ListSquads(squads);
		foreach (WADE_OS_Squad squad : squads)
		{
			squad.Update(seconds);
		}

		if (!m_Body)
			return;

		if (!m_bDriving || m_bArrived || m_bHalted || !CanDrive() || !m_Driver.IsReady())
		{
			m_vLast = m_Body.GetOrigin();
			return;
		}

		m_fRolling += seconds;
		UpdateRoad();
		UpdateProgress(seconds);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateRoad()
	{
		vector place = m_Body.GetOrigin();
		int last = m_aRoute.Count() - 1;
		float distance = vector.DistanceXZ(place, m_aRoute[m_iNext]);
		if (m_iNext == last && distance < 18)
		{
			m_bArrived = true;
			m_Driver.ClearOrders();
			WADE_OS_Tools.SetHandBrake(m_Body, true);
			return;
		}

		if (m_iNext < last && distance < NEXT_POINT)
		{
			m_iNext = Math.Max(m_iNext + 1, FindNextPoint());
			OrderNext();
			return;
		}

		// Orders can complete early or never have arrived.
		if (m_Driver.m_Group && !m_Driver.m_Group.GetCurrentWaypoint())
			OrderNext();
	}

	//------------------------------------------------------------------------------------------------
	//! AI drivers sometimes stop for good. First they get the order again, then the vehicle is set back on the
	//! road a little farther on.
	protected void UpdateProgress(float seconds)
	{
		m_fStuck += seconds;
		if (m_fStuck < STUCK_AFTER)
			return;

		vector place = m_Body.GetOrigin();
		float moved = vector.DistanceXZ(place, m_vLast);
		m_vLast = place;
		m_fStuck = 0;
		if (moved > STUCK_UNDER)
		{
			m_iInRow = 0;
			return;
		}

		m_iTries++;
		m_iInRow++;
		if (m_iInRow >= GIVE_UP && !m_bVital)
		{
			PrintFormat("WADE_OS | %1 has broken down", m_sName);
			m_bBroken = true;
			m_Driver.ClearOrders();
			return;
		}

		if (!m_bHostile)
			Repair();

		if (m_iInRow % 2 == 1)
		{
			m_iNext = FindNextPoint();
			OrderNext();
			return;
		}

		PutOnRoad(Math.Min(20 + m_iInRow * 12, 80));
	}

	//------------------------------------------------------------------------------------------------
	//! A driver who has passed out or climbed out, a stalled engine or a flat tire would hold up the column for good.
	protected void Repair()
	{
		m_Driver.Heal();
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Body);
		if (damage && damage.GetState() != EDamageState.UNDAMAGED)
			damage.FullHeal();

		array<IEntity> drivers = {};
		m_Driver.ListLiving(drivers);
		if (!drivers.IsEmpty() && !WADE_OS_Tools.IsSeated(drivers[0]))
			WADE_OS_Tools.TakeSeat(drivers[0], m_Body, ECompartmentType.PILOT);

		BaseVehicleControllerComponent controller = BaseVehicleControllerComponent.Cast(m_Body.FindComponent(BaseVehicleControllerComponent));
		if (controller && !controller.IsEngineOn())
			controller.ForceStartEngine();
	}

	//------------------------------------------------------------------------------------------------
	protected void PutOnRoad(float ahead)
	{
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_aRoute, GetWayDone() + ahead, heading);
		vector transform[4];
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), transform);
		transform[3] = place;
		SCR_TerrainHelper.SnapAndOrientToTerrain(transform, GetGame().GetWorld());
		transform[3] = transform[3] + transform[1] * 0.5;
		BaseGameEntity body = BaseGameEntity.Cast(m_Body);
		if (body)
			body.Teleport(transform);

		if (m_Body.GetPhysics())
			m_Body.GetPhysics().SetVelocity(vector.Zero);

		m_vLast = place;
		m_iNext = FindNextPoint();
		OrderNext();
	}

	//------------------------------------------------------------------------------------------------
	void SetAwake(bool awake)
	{
		array<WADE_OS_Squad> squads = {};
		ListSquads(squads);
		foreach (WADE_OS_Squad squad : squads)
		{
			squad.SetAwake(awake);
		}
	}

	//------------------------------------------------------------------------------------------------
	void HoldFire(bool on)
	{
		array<WADE_OS_Squad> squads = {};
		ListSquads(squads);
		foreach (WADE_OS_Squad squad : squads)
		{
			squad.HoldFire(on);
		}
	}

	//------------------------------------------------------------------------------------------------
	void Delete()
	{
		array<WADE_OS_Squad> squads = {};
		ListSquads(squads);
		foreach (WADE_OS_Squad squad : squads)
		{
			squad.Delete();
		}

		m_bSpawned = true;
		WADE_OS_Tools.Remove(m_Body);
	}
}

//! Vehicles that follow one road together. The first one waits for the others.
class WADE_OS_Column
{
	static const float CLOSE = 16; // Meters between two vehicles at which the rear one stops
	static const float LOOSE = 28; // Meters at which it drives on
	static const float STRETCHED = 170; // Length per vehicle behind at which the first one waits
	static const int PATIENCE = 60; // Seconds it waits. After that the column drives on without the last one.

	ref array<ref WADE_OS_Ride> m_aRides = {};
	protected ref array<vector> m_aRoute;
	protected float m_fSpeed;
	protected bool m_bHalted = true;
	protected bool m_bWaiting;
	protected int m_iWaited;

	//------------------------------------------------------------------------------------------------
	void Drive(notnull array<vector> route, float speed)
	{
		m_aRoute = route;
		m_fSpeed = speed;
		m_bHalted = false;
		foreach (int index, WADE_OS_Ride ride : m_aRides)
		{
			// Those behind may catch up.
			ride.Drive(route, speed + Math.Min(index, 1) * 8);
		}
	}

	//------------------------------------------------------------------------------------------------
	void Halt()
	{
		m_bHalted = true;
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			ride.Halt();
		}
	}

	//------------------------------------------------------------------------------------------------
	void Go()
	{
		m_bHalted = false;
		m_bWaiting = false;
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			ride.Go();
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsHalted()
	{
		return m_bHalted;
	}

	//------------------------------------------------------------------------------------------------
	//! First vehicle that can still drive.
	WADE_OS_Ride GetHead()
	{
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (ride.CanDrive())
				return ride;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	vector Where()
	{
		WADE_OS_Ride head = GetHead();
		if (head)
			return head.Where();

		if (m_aRides.IsEmpty())
			return vector.Zero;

		return m_aRides[0].Where();
	}

	//------------------------------------------------------------------------------------------------
	int CountDriving()
	{
		int count;
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (ride.CanDrive())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	int CountStopped()
	{
		int count;
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (ride.IsStopped())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	int CountArrived()
	{
		int count;
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (ride.HasArrived() && ride.CanDrive())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	bool IsReady()
	{
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (!ride.IsReady())
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Meters driven by the first vehicle.
	float GetWayDone()
	{
		WADE_OS_Ride head = GetHead();
		if (!head)
			return 0;

		return head.GetWayDone();
	}

	//------------------------------------------------------------------------------------------------
	float GetWayLeft()
	{
		WADE_OS_Ride head = GetHead();
		if (!head)
			return 0;

		return head.GetWayLeft();
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the distances. The rides themselves are updated by the task that owns them.
	void Update()
	{
		if (m_bHalted || !m_aRoute)
			return;

		WADE_OS_Ride ahead;
		WADE_OS_Ride head;
		float tail;
		int behind;
		foreach (WADE_OS_Ride ride : m_aRides)
		{
			if (!ride.CanDrive() || !ride.m_Body)
				continue;

			if (!ahead)
			{
				ahead = ride;
				head = ride;
				continue;
			}

			float gap = vector.DistanceXZ(ride.Where(), ahead.Where());
			if (gap < CLOSE)
				ride.Halt();
			else if (gap > LOOSE)
				ride.Go();

			tail = Math.Max(tail, vector.DistanceXZ(ride.Where(), head.Where()));
			behind++;
			ahead = ride;
		}

		if (!head || behind == 0)
			return;

		if (m_iWaited < PATIENCE && tail > STRETCHED + behind * 25)
		{
			m_bWaiting = true;
			head.Halt();
		}

		if (m_bWaiting)
			m_iWaited++;
		else if (m_iWaited > 0 && tail < 100 + behind * 25)
			m_iWaited = 0;

		if (m_bWaiting && (tail < 60 + behind * 25 || m_iWaited >= PATIENCE))
		{
			m_bWaiting = false;
			head.Go();
		}
	}
}
