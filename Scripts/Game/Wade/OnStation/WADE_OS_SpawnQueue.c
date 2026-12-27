//! On Station: one thing to spawn.
class WADE_OS_SpawnJob
{
	//------------------------------------------------------------------------------------------------
	void Run();
}

//! One soldier, standing or in a seat of a vehicle that has already appeared.
class WADE_OS_SoldierJob : WADE_OS_SpawnJob
{
	ref WADE_OS_Squad m_Squad;
	ref WADE_OS_Ride m_Ride;
	ECompartmentType m_eSeat;
	ResourceName m_sPrefab;
	vector m_vPlace;
	float m_fHeading;
	WADE_OS_ELayout m_eLayout;
	int m_iIndex;
	int m_iCount;
	float m_fSpacing;

	//------------------------------------------------------------------------------------------------
	override void Run()
	{
		// The task ended before this soldier's turn.
		if (m_Squad.m_iWaiting <= 0)
			return;

		if (!m_Ride)
		{
			vector place = WADE_OS_Tools.SpotIn(m_eLayout, m_vPlace, m_fHeading, m_iIndex, m_iCount, m_fSpacing);
			m_Squad.AddSoldier(m_sPrefab, place, m_fHeading);
			return;
		}

		BaseCompartmentSlot seat;
		if (m_Ride.m_Body)
			seat = WADE_OS_Tools.FindSeat(m_Ride.m_Body, m_eSeat);

		if (seat)
		{
			m_Squad.AddSoldier(m_sPrefab, m_vPlace, m_fHeading, seat);
			return;
		}

		// The vehicle has fewer seats than soldiers. Without its driver or gunner it is useless, though.
		if (m_eSeat != ECompartmentType.CARGO)
			PrintFormat("WADE_OS | No seat for %1 in %2", m_Squad.m_sName, m_Ride.m_sPrefab, level: LogLevel.WARNING);

		m_Squad.m_iWaiting--;
		m_Squad.m_iStart--;
	}
}

//! One vehicle.
class WADE_OS_RideJob : WADE_OS_SpawnJob
{
	ref WADE_OS_Ride m_Ride;

	//------------------------------------------------------------------------------------------------
	override void Run()
	{
		m_Ride.SpawnBody();
	}
}

//! Spreads spawning over time, so a new task never freezes the server or the crews' screens.
class WADE_OS_SpawnQueue
{
	protected ref array<ref WADE_OS_SpawnJob> m_aJobs = {};

	//------------------------------------------------------------------------------------------------
	void Add(notnull WADE_OS_SpawnJob job)
	{
		m_aJobs.Insert(job);
	}

	//------------------------------------------------------------------------------------------------
	//! Places a squad on foot. Its soldiers appear one after another.
	void AddSquad(notnull WADE_OS_Squad squad, notnull array<ResourceName> soldiers, vector place, float heading, WADE_OS_ELayout layout, float spacing)
	{
		int count = soldiers.Count();
		squad.m_iStart += count;
		squad.m_iWaiting += count;
		foreach (int index, ResourceName soldier : soldiers)
		{
			WADE_OS_SoldierJob job = new WADE_OS_SoldierJob();
			job.m_Squad = squad;
			job.m_sPrefab = soldier;
			job.m_vPlace = place;
			job.m_fHeading = heading;
			job.m_eLayout = layout;
			job.m_iIndex = index;
			job.m_iCount = count;
			job.m_fSpacing = spacing;
			Add(job);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Puts soldiers into the seats of a vehicle once it stands.
	void AddCrew(notnull WADE_OS_Ride ride, notnull WADE_OS_Squad squad, notnull array<ResourceName> soldiers, ECompartmentType seat)
	{
		squad.m_iStart += soldiers.Count();
		squad.m_iWaiting += soldiers.Count();
		foreach (ResourceName soldier : soldiers)
		{
			WADE_OS_SoldierJob job = new WADE_OS_SoldierJob();
			job.m_Squad = squad;
			job.m_Ride = ride;
			job.m_eSeat = seat;
			job.m_sPrefab = soldier;
			job.m_vPlace = ride.m_vPlace;
			job.m_fHeading = ride.m_fHeading;
			Add(job);
		}
	}

	//------------------------------------------------------------------------------------------------
	void AddRide(notnull WADE_OS_Ride ride)
	{
		WADE_OS_RideJob job = new WADE_OS_RideJob();
		job.m_Ride = ride;
		Add(job);
	}

	//------------------------------------------------------------------------------------------------
	bool IsEmpty()
	{
		return m_aJobs.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns the next thing in line.
	void Tick()
	{
		if (m_aJobs.IsEmpty())
			return;

		ref WADE_OS_SpawnJob job = m_aJobs[0];
		m_aJobs.RemoveOrdered(0);
		job.Run();
	}
}
