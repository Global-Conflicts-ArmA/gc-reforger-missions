//! A civilian car on its way through.
class WADE_CL_CivilianCar
{
	IEntity m_Vehicle;
	SCR_AIGroup m_Group;
	vector m_vEnd;
	vector m_vLastPlace;
	float m_fLastMoved;
}

//! A road through the area. A car appears on its first place and is gone at the last one.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_CivilianRoad
{
	[Attribute("", UIWidgets.EditBox, "Name for whoever reads the settings.")]
	string m_sName;

	[Attribute("", UIWidgets.EditBox, "Places along the road: x z; x z; ...")]
	string m_sPlaces;

	ref array<vector> m_aPlaces = {};
	ref array<AIWaypoint> m_aOrders = {};
}

//! Civilian cars that drive through the area one after the other. They come and go where no player sees it.
[BaseContainerProps()]
class WADE_CL_CivilianTraffic
{
	[Attribute("", UIWidgets.Object, "Roads the cars take, one for each direction.")]
	protected ref array<ref WADE_CL_CivilianRoad> m_aRoads;

	[Attribute("", UIWidgets.ResourceNamePicker, "Cars, picked at random.", "et")]
	protected ref array<ResourceName> m_aCars;

	[Attribute("6", UIWidgets.EditBox, "Most cars on the road at a time.", params: "0 12")]
	protected int m_iMostCars;

	[Attribute("35", UIWidgets.EditBox, "Shortest time between two cars, in seconds.", params: "5 3600")]
	protected float m_fShortestGap;

	[Attribute("95", UIWidgets.EditBox, "Longest time between two cars, in seconds.", params: "5 3600")]
	protected float m_fLongestGap;

	[Attribute("0.35", UIWidgets.Slider, "Chance that a driver takes somebody along.", params: "0 1 0.05")]
	protected float m_fPassengerChance;

	protected ref array<ref WADE_CL_CivilianCar> m_aDriving = {};
	protected bool m_bClosed;
	protected float m_fNextCar;

	protected static const float ROAD_REACH = 15;
	//! How close to the last place a car has arrived, in meters.
	protected static const float ARRIVED = 35;
	//! Room a new car needs, in meters.
	protected static const float START_ROOM = 30;
	protected static const float STUCK_SECONDS = 120;
	protected static const float RETRY_SECONDS = 15;

	//------------------------------------------------------------------------------------------------
	bool IsValid()
	{
		return m_aRoads && !m_aRoads.IsEmpty() && m_aCars && !m_aCars.IsEmpty() && m_fLongestGap >= m_fShortestGap;
	}

	//------------------------------------------------------------------------------------------------
	void Open()
	{
		foreach (WADE_CL_CivilianRoad road : m_aRoads)
		{
			road.m_aPlaces = WADE_CL_Tools.ReadPlaces(road.m_sPlaces);
			road.m_aOrders.Clear();
			for (int i = 1; i < road.m_aPlaces.Count(); i++)
			{
				AIWaypoint order = AIWaypoint.Cast(WADE_CL_Tools.SpawnAt(WADE_CL_Tools.MOVE, road.m_aPlaces[i], 0));
				if (!order)
					continue;

				order.SetCompletionRadius(ROAD_REACH);
				road.m_aOrders.Insert(order);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Lets no more cars into the area. Those that nobody is close to disappear, the others drive on.
	void Close()
	{
		m_bClosed = true;
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull WADE_CL_CivilianScript civilians, notnull array<IEntity> players, float now)
	{
		for (int i = m_aDriving.Count() - 1; i >= 0; i--)
		{
			WADE_CL_CivilianCar car = m_aDriving[i];
			// A car that was shot up or left behind stays where it is.
			if (!WADE_CL_Tools.IsAlive(car.m_Vehicle) || CountSeated(car.m_Group) == 0)
			{
				m_aDriving.Remove(i);
				continue;
			}

			vector place = car.m_Vehicle.GetOrigin();
			if (vector.DistanceXZ(place, car.m_vLastPlace) > 5)
			{
				car.m_vLastPlace = place;
				car.m_fLastMoved = now;
			}

			bool done = m_bClosed || vector.DistanceXZ(place, car.m_vEnd) < ARRIVED || now - car.m_fLastMoved > STUCK_SECONDS;
			if (!done || !civilians.IsUnseen(place, players))
				continue;

			TakeAway(car);
			m_aDriving.Remove(i);
		}

		if (m_bClosed || now < m_fNextCar || m_aDriving.Count() >= m_iMostCars)
			return;

		if (SendCar(civilians, players, now))
			m_fNextCar = now + Math.RandomFloat(m_fShortestGap, m_fLongestGap);
		else
			m_fNextCar = now + RETRY_SECONDS;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountSeated(AIGroup group)
	{
		if (!group)
			return 0;

		int seated;
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (character && character.IsInVehicle() && WADE_CL_Tools.IsAlive(character))
				seated++;
		}

		return seated;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SendCar(notnull WADE_CL_CivilianScript civilians, notnull array<IEntity> players, float now)
	{
		array<WADE_CL_CivilianRoad> free = {};
		foreach (WADE_CL_CivilianRoad road : m_aRoads)
		{
			if (!road.m_aOrders.IsEmpty() && civilians.IsUnseen(road.m_aPlaces[0], players) && HasRoom(road.m_aPlaces[0]))
				free.Insert(road);
		}

		if (free.IsEmpty())
			return false;

		WADE_CL_CivilianRoad way = free.GetRandomElement();
		vector start = way.m_aPlaces[0];
		WADE_CL_CivilianCar car = new WADE_CL_CivilianCar();
		car.m_vEnd = way.m_aPlaces[way.m_aPlaces.Count() - 1];
		car.m_vLastPlace = start;
		car.m_fLastMoved = now;
		car.m_Vehicle = WADE_CL_Tools.SpawnAt(m_aCars.GetRandomElement(), start + "0 0.5 0", WADE_CL_Tools.HeadingOf(way.m_aPlaces[1] - start));
		if (!car.m_Vehicle)
			return false;

		BaseCompartmentSlot wheel = WADE_CL_Tools.FindSeat(car.m_Vehicle, ECompartmentType.PILOT);
		car.m_Group = civilians.SpawnGroup(start);
		if (!wheel || !car.m_Group || !WADE_CL_Tools.SpawnInSeat(civilians.PickPerson(), car.m_Group, wheel))
		{
			TakeAway(car);
			return false;
		}

		array<BaseCompartmentSlot> seats = {};
		WADE_CL_Tools.CollectFreeSeats(car.m_Vehicle, ECompartmentType.CARGO, seats);
		if (!seats.IsEmpty() && Math.RandomFloat01() < m_fPassengerChance)
			WADE_CL_Tools.SpawnInSeat(civilians.PickPerson(), car.m_Group, seats[0]);

		foreach (AIWaypoint order : way.m_aOrders)
		{
			car.m_Group.AddWaypoint(order);
		}

		m_aDriving.Insert(car);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasRoom(vector place)
	{
		foreach (WADE_CL_CivilianCar car : m_aDriving)
		{
			if (car.m_Vehicle && vector.DistanceXZ(car.m_Vehicle.GetOrigin(), place) < START_ROOM)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeAway(notnull WADE_CL_CivilianCar car)
	{
		WADE_CL_Tools.DeleteGroup(car.m_Group);
		if (car.m_Vehicle)
			SCR_EntityHelper.DeleteEntityAndChildren(car.m_Vehicle);
	}
}
