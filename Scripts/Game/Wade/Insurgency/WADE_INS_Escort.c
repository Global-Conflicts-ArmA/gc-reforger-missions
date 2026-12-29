//! Insurgency: somebody who follows a player, on foot and in a vehicle.
class WADE_INS_Follower
{
	IEntity m_Person;
	IEntity m_Leader;
	SCR_AIGroup m_Group;
	AIWaypoint m_Waypoint;
	vector m_vGoal;
}

//! Insurgency: people the platoon leads out, for example the pilot of a crashed helicopter.
class WADE_INS_Escort
{
	protected static const float BEHIND = 5;
	protected static const float BOARDING = 15;

	protected ref array<ref WADE_INS_Follower> m_aFollowers = {};

	//------------------------------------------------------------------------------------------------
	void Add(IEntity person)
	{
		if (!person)
			return;

		WADE_INS_Follower follower = new WADE_INS_Follower();
		follower.m_Person = person;
		SCR_AIGroup.IgnoreSpawning(true);
		follower.m_Group = SCR_AIGroup.Cast(WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.FRIENDLY_GROUP, person.GetOrigin(), 0));
		SCR_AIGroup.IgnoreSpawning(false);
		if (follower.m_Group)
		{
			follower.m_Group.SetDeleteWhenEmpty(false);
			follower.m_Group.AddAIEntityToGroup(person);
		}

		m_aFollowers.Insert(follower);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the person follows now, false if they wait here
	bool Toggle(IEntity person, IEntity leader)
	{
		foreach (WADE_INS_Follower follower : m_aFollowers)
		{
			if (follower.m_Person != person)
				continue;

			if (follower.m_Leader == leader)
				follower.m_Leader = null;
			else
				follower.m_Leader = leader;

			ClearOrder(follower);
			return follower.m_Leader != null;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearOrder(notnull WADE_INS_Follower follower)
	{
		if (!follower.m_Waypoint)
			return;

		if (follower.m_Group)
			follower.m_Group.RemoveWaypoint(follower.m_Waypoint);

		SCR_EntityHelper.DeleteEntityAndChildren(follower.m_Waypoint);
		follower.m_Waypoint = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		for (int i = m_aFollowers.Count() - 1; i >= 0; i--)
		{
			WADE_INS_Follower follower = m_aFollowers[i];
			if (!WADE_INS_Tools.IsAlive(follower.m_Person))
			{
				ClearOrder(follower);
				WADE_INS_Tools.Remove(follower.m_Group);
				m_aFollowers.Remove(i);
				continue;
			}

			if (follower.m_Leader && WADE_INS_Tools.IsFit(follower.m_Leader))
				Lead(follower);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Lead(notnull WADE_INS_Follower follower)
	{
		SCR_ChimeraCharacter person = SCR_ChimeraCharacter.Cast(follower.m_Person);
		SCR_ChimeraCharacter leader = SCR_ChimeraCharacter.Cast(follower.m_Leader);
		if (!person || !leader)
			return;

		CompartmentAccessComponent access = person.GetCompartmentAccessComponent();
		if (leader.IsInVehicle())
		{
			if (!person.IsInVehicle() && vector.Distance(person.GetOrigin(), leader.GetOrigin()) < BOARDING)
			{
				ClearOrder(follower);
				Board(access, leader.GetRootParent());
			}

			return;
		}

		if (person.IsInVehicle())
		{
			access.GetOutVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);
			return;
		}

		vector goal = leader.GetOrigin();
		if (vector.Distance(goal, person.GetOrigin()) < BEHIND || (follower.m_Waypoint && vector.Distance(goal, follower.m_vGoal) < BEHIND))
			return;

		ClearOrder(follower);
		follower.m_vGoal = goal;
		follower.m_Waypoint = AIWaypoint.Cast(WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.MOVE, goal, 0));
		if (!follower.m_Waypoint || !follower.m_Group)
			return;

		follower.m_Waypoint.SetCompletionRadius(3);
		follower.m_Group.AddWaypoint(follower.m_Waypoint);
	}

	//------------------------------------------------------------------------------------------------
	protected void Board(CompartmentAccessComponent access, IEntity vehicle)
	{
		if (!access || !vehicle)
			return;

		array<BaseCompartmentSlot> seats = {};
		WADE_INS_Tools.CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() != ECompartmentType.CARGO || seat.IsOccupied())
				continue;

			access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, false);
			return;
		}
	}
}
