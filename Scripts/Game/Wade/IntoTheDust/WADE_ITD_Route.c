//! Into the Dust: a car that drives through the city, as placed in the world, and the places it passes.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sVehicle")]
class WADE_ITD_Route
{
	[Attribute("", UIWidgets.EditBox, "Name of the placed vehicle.")]
	string m_sVehicle;

	[Attribute("", UIWidgets.ResourceNamePicker, "Driver.", "et")]
	ResourceName m_sDriver;

	[Attribute("1", UIWidgets.Slider, "Chance that the car is there at all.", "0 1 0.01")]
	float m_fChance;

	[Attribute("1", UIWidgets.CheckBox, "Starts over at the first place after the last one. Otherwise the car disappears there.")]
	bool m_bLoop;

	[Attribute("", UIWidgets.EditBox, "Places it drives to, in order: x y z.")]
	ref array<string> m_aPlaces;

	protected IEntity m_Vehicle;
	protected IEntity m_Driver;
	protected AIGroup m_Group;
	protected int m_iNext;
	protected int m_iStuck;
	protected vector m_vLast;

	protected static const float REACHED = 14;
	//! Checks in a row without moving after which the driver goes on to the next place.
	protected static const int PATIENCE = 20;

	//------------------------------------------------------------------------------------------------
	void Start()
	{
		m_Vehicle = GetGame().GetWorld().FindEntityByName(m_sVehicle);
		if (!m_Vehicle)
		{
			PrintFormat("WADE_ITD | Car %1 is missing", m_sVehicle, level: LogLevel.WARNING);
			return;
		}

		if (Math.RandomFloat01() >= m_fChance)
		{
			WADE_ITD_Tools.Remove(m_Vehicle);
			m_Vehicle = null;
			return;
		}

		m_Driver = WADE_ITD_Tools.SeatSoldier(m_Vehicle, ECompartmentType.PILOT, m_sDriver, m_Group);
		if (m_Driver && m_Group)
			Head();
	}

	//------------------------------------------------------------------------------------------------
	//! Once a second.
	void Update()
	{
		if (!m_Vehicle || !m_Group || !WADE_ITD_Tools.IsAlive(m_Driver))
			return;

		vector place = m_Vehicle.GetOrigin();
		vector goal = m_aPlaces[m_iNext].ToVector();
		if (vector.Distance(place, m_vLast) < 0.5)
			m_iStuck++;
		else
			m_iStuck = 0;

		m_vLast = place;
		if (vector.DistanceXZ(place, goal) > REACHED && m_iStuck < PATIENCE)
			return;

		m_iStuck = 0;
		m_iNext++;
		if (m_iNext >= m_aPlaces.Count())
		{
			if (!m_bLoop)
			{
				WADE_ITD_Tools.RemoveWithCrew(m_Vehicle);
				m_Vehicle = null;
				return;
			}

			m_iNext = 0;
		}

		Head();
	}

	//------------------------------------------------------------------------------------------------
	//! Gives the driver the next two places, so the car doesn't stop at each one.
	protected void Head()
	{
		WADE_ITD_Tools.ClearOrders(m_Group);
		int after = m_iNext + 1;
		if (after >= m_aPlaces.Count())
			after = 0;

		WADE_ITD_Tools.AddMove(m_Group, m_aPlaces[m_iNext].ToVector(), REACHED);
		if (m_bLoop || after > 0)
			WADE_ITD_Tools.AddMove(m_Group, m_aPlaces[after].ToVector(), REACHED);
	}
}

//! Into the Dust: a parked civilian car that is not there every time.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sVehicle")]
class WADE_ITD_ParkedCar
{
	[Attribute("", UIWidgets.EditBox, "Name of the placed vehicle.")]
	string m_sVehicle;

	[Attribute("1", UIWidgets.Slider, "Chance that the car is there at all.", "0 1 0.01")]
	float m_fChance;

	[Attribute("1", UIWidgets.Slider, "Share of the tank that is filled.", "0 1 0.01")]
	float m_fFuel;

	//------------------------------------------------------------------------------------------------
	void Start()
	{
		IEntity vehicle = GetGame().GetWorld().FindEntityByName(m_sVehicle);
		if (!vehicle)
		{
			PrintFormat("WADE_ITD | Car %1 is missing", m_sVehicle, level: LogLevel.WARNING);
			return;
		}

		if (Math.RandomFloat01() < m_fChance)
			WADE_ITD_Tools.SetFuel(vehicle, m_fFuel);
		else
			WADE_ITD_Tools.Remove(vehicle);
	}
}
