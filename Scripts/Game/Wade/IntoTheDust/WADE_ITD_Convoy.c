enum WADE_ITD_EConvoyState
{
	WAITING,
	TO_HOLD_POINT,
	HOLDING,
	TO_RALLY_POINT,
	THERE
}

//! Into the Dust: one vehicle of the rescue convoy.
class WADE_ITD_ConvoyVehicle
{
	IEntity m_Vehicle;
	AIGroup m_Group;
	ref array<IEntity> m_aCrew = {};
	vector m_vLast;
	int m_iStill;
}

//! Into the Dust: the rescue convoy. It drives to a holding point northwest of the city, waits two to four minutes
//! and goes on to the rally point, where it stays.
[BaseContainerProps()]
class WADE_ITD_Convoy
{
	[Attribute("", UIWidgets.EditBox, "Names of the placed vehicles, in marching order.")]
	ref array<string> m_aVehicles;

	[Attribute("", UIWidgets.ResourceNamePicker, "Everyone in the vehicles.", "et")]
	ResourceName m_sSoldier;

	[Attribute("", UIWidgets.EditBox, "Places on the way to the holding point, in order: x y z. The last one is the holding point.")]
	ref array<string> m_aFirstLeg;

	[Attribute("", UIWidgets.EditBox, "Places between the holding point and the rally point: x y z.")]
	ref array<string> m_aSecondLeg;

	[Attribute("120", UIWidgets.EditBox, "Shortest wait at the holding point, in seconds.")]
	float m_fShortestWait;

	[Attribute("180", UIWidgets.EditBox, "Usual wait at the holding point, in seconds.")]
	float m_fUsualWait;

	[Attribute("240", UIWidgets.EditBox, "Longest wait at the holding point, in seconds.")]
	float m_fLongestWait;

	protected ref array<ref WADE_ITD_ConvoyVehicle> m_aColumn = {};
	protected WADE_ITD_EConvoyState m_eState;
	protected vector m_vRallyPoint;
	protected float m_fClock;
	protected float m_fWait;

	//! Seconds between two vehicles setting off.
	protected static const float INTERVAL = 6;
	protected static const float HOLD_RADIUS = 45;
	//! Distance to the rally point that counts as arrived, and the one that does once the roads end there.
	protected static const float ARRIVED = 30;
	protected static const float NEARLY = 70;
	protected static const int NEARLY_SECONDS = 20;
	//! Longest drive to the holding point in seconds, for a convoy that is blocked on the way.
	protected static const float LONGEST_LEG = 180;

	//------------------------------------------------------------------------------------------------
	WADE_ITD_EConvoyState GetState()
	{
		return m_eState;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the crews into the placed vehicles. They sit there until the convoy is called.
	void Board()
	{
		foreach (string name : m_aVehicles)
		{
			IEntity vehicle = GetGame().GetWorld().FindEntityByName(name);
			if (!vehicle)
			{
				PrintFormat("WADE_ITD | Convoy vehicle %1 is missing", name, level: LogLevel.ERROR);
				continue;
			}

			WADE_ITD_ConvoyVehicle member = new WADE_ITD_ConvoyVehicle();
			member.m_Vehicle = vehicle;
			IEntity driver = WADE_ITD_Tools.SeatSoldier(vehicle, ECompartmentType.PILOT, m_sSoldier, member.m_Group);
			WADE_ITD_Tools.MakeInvincible(driver);
			member.m_aCrew.Insert(driver);
			AIGroup gunners;
			IEntity gunner = WADE_ITD_Tools.SeatSoldier(vehicle, ECompartmentType.TURRET, m_sSoldier, gunners);
			if (gunner)
				member.m_aCrew.Insert(gunner);

			m_aColumn.Insert(member);
		}
	}

	//------------------------------------------------------------------------------------------------
	void SetOff(vector rallyPoint)
	{
		m_vRallyPoint = rallyPoint;
		m_eState = WADE_ITD_EConvoyState.TO_HOLD_POINT;
		m_fClock = 0;
		foreach (int i, WADE_ITD_ConvoyVehicle member : m_aColumn)
		{
			GetGame().GetCallqueue().CallLater(Order, i * INTERVAL * 1000, false, member, m_aFirstLeg, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Order(WADE_ITD_ConvoyVehicle member, array<string> places, bool toRallyPoint)
	{
		if (!member || !member.m_Group)
			return;

		WADE_ITD_Tools.ClearOrders(member.m_Group);
		foreach (string place : places)
		{
			WADE_ITD_Tools.AddMove(member.m_Group, place.ToVector(), 20);
		}

		if (toRallyPoint)
			WADE_ITD_Tools.AddMove(member.m_Group, m_vRallyPoint, 15);
	}

	//------------------------------------------------------------------------------------------------
	//! Once a second.
	void Update()
	{
		if (m_eState == WADE_ITD_EConvoyState.WAITING || m_eState == WADE_ITD_EConvoyState.THERE)
			return;

		m_fClock += 1;
		switch (m_eState)
		{
			case WADE_ITD_EConvoyState.TO_HOLD_POINT:
				vector holdPoint = m_aFirstLeg[m_aFirstLeg.Count() - 1].ToVector();
				if (!IsAnyoneNear(holdPoint, HOLD_RADIUS) && m_fClock < LONGEST_LEG)
					return;

				m_eState = WADE_ITD_EConvoyState.HOLDING;
				m_fClock = 0;
				m_fWait = PickWait();
				PrintFormat("WADE_ITD | Convoy holds for %1 s", m_fWait);
				break;

			case WADE_ITD_EConvoyState.HOLDING:
				if (m_fClock < m_fWait)
					return;

				m_eState = WADE_ITD_EConvoyState.TO_RALLY_POINT;
				m_fClock = 0;
				foreach (int i, WADE_ITD_ConvoyVehicle member : m_aColumn)
				{
					GetGame().GetCallqueue().CallLater(Order, i * INTERVAL * 1000, false, member, m_aSecondLeg, true);
				}
				break;

			case WADE_ITD_EConvoyState.TO_RALLY_POINT:
				if (IsAnyoneNear(m_vRallyPoint, ARRIVED) || IsStoppedShort())
					Halt();
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Random like the original's countdown: short and long waits are rare, the usual one is likely.
	protected float PickWait()
	{
		float roll = Math.RandomFloat01() + Math.RandomFloat01() - 1;
		if (roll < 0)
			return m_fUsualWait + roll * (m_fUsualWait - m_fShortestWait);

		return m_fUsualWait + roll * (m_fLongestWait - m_fUsualWait);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyoneNear(vector place, float radius)
	{
		foreach (WADE_ITD_ConvoyVehicle member : m_aColumn)
		{
			foreach (IEntity soldier : member.m_aCrew)
			{
				if (WADE_ITD_Tools.IsAlive(soldier) && vector.DistanceXZ(soldier.GetOrigin(), place) < radius)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest road can end a few houses short of the rally point.
	protected bool IsStoppedShort()
	{
		foreach (WADE_ITD_ConvoyVehicle member : m_aColumn)
		{
			if (!member.m_Vehicle)
				continue;

			vector place = member.m_Vehicle.GetOrigin();
			if (vector.DistanceXZ(place, m_vRallyPoint) < NEARLY && vector.Distance(place, member.m_vLast) < 0.5)
				member.m_iStill++;
			else
				member.m_iStill = 0;

			member.m_vLast = place;
			if (member.m_iStill >= NEARLY_SECONDS)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Halt()
	{
		m_eState = WADE_ITD_EConvoyState.THERE;
		foreach (WADE_ITD_ConvoyVehicle member : m_aColumn)
		{
			WADE_ITD_Tools.ClearOrders(member.m_Group);
			WADE_ITD_Tools.SetFuel(member.m_Vehicle, 0);
		}
	}
}
