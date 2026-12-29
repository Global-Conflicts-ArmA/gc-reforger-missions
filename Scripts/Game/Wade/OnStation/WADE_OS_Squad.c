//! On Station: a group of soldiers under one order, on foot or as the crew of a vehicle.
class WADE_OS_Squad
{
	static const float HEAL_EVERY = 5; // Seconds between two checks on a protected squad

	//! Radio callsign, or a plain label for the enemy.
	string m_sName;
	string m_sFaction;
	SCR_AIGroup m_Group;
	//! Where the squad was placed.
	vector m_vPlace;
	int m_iStart;
	int m_iWaiting;
	//! Seconds this squad is hard to kill once the shooting starts. Friendly troops must last until the crews come.
	float m_fProtected;
	EAISkill m_eSkill = EAISkill.REGULAR;
	protected vector m_vLast;
	protected vector m_vRoam;
	protected float m_fRoam;
	protected float m_fHealed;
	protected bool m_bAwake;
	protected bool m_bHoldFire;
	protected bool m_bAsleep;

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Squad Create(string name, string faction, vector place)
	{
		WADE_OS_Squad squad = new WADE_OS_Squad();
		squad.m_sName = name;
		squad.m_sFaction = faction;
		squad.m_vPlace = WADE_OS_Tools.Ground(place);
		squad.m_vLast = squad.m_vPlace;
		return squad;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds one soldier, standing or in a seat. The spawn queue calls this, one soldier at a time.
	void AddSoldier(ResourceName prefab, vector place, float heading, BaseCompartmentSlot seat = null)
	{
		m_iWaiting--;
		SCR_AIGroup group = GetGroup();
		if (!group)
			return;

		IEntity soldier;
		if (seat)
		{
			AIGroup target = group;
			soldier = seat.SpawnCharacterInCompartment(prefab, target);
		}
		else
		{
			soldier = WADE_OS_Tools.SpawnAt(prefab, place, heading);
			if (soldier && !group.AddAIEntityToGroup(soldier))
			{
				WADE_OS_Tools.Remove(soldier);
				return;
			}
		}

		if (!soldier)
			return;

		SetUpSoldier(soldier, seat);
		if (!m_bAsleep)
			return;

		m_bAsleep = false;
		m_Group.ActivateAI();
	}

	//------------------------------------------------------------------------------------------------
	//! A group with orders but without soldiers makes the game's own group movement fail with an error, so an
	//! empty one stops thinking until somebody joins it.
	protected void OnEmpty(AIGroup group)
	{
		m_bAsleep = true;
		group.DeactivateAI();
	}

	//------------------------------------------------------------------------------------------------
	protected void SetUpSoldier(notnull IEntity soldier, BaseCompartmentSlot seat)
	{
		// The squad decides whose side a soldier is on, whatever uniform he wears. Prisoners and guests are neutral.
		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(soldier.FindComponent(FactionAffiliationComponent));
		if (affiliation && affiliation.GetAffiliatedFactionKey() != m_sFaction)
			affiliation.SetAffiliatedFactionByKey(m_sFaction);

		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
		if (combat)
		{
			combat.SetAISkill(m_eSkill);
			if (seat && seat.GetType() == ECompartmentType.TURRET)
				combat.GC_KeepSpawnedGunnerSeated();
		}

		if (m_bAwake)
			SetAwake(true);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup GetGroup()
	{
		if (m_Group)
			return m_Group;

		m_Group = SCR_AIGroup.Cast(WADE_OS_Tools.SpawnAt(WADE_OS_Prefabs.GROUP, m_vPlace, 0));
		if (!m_Group)
			return null;

		m_Group.SetDeleteWhenEmpty(false);
		m_Group.GetOnEmpty().Insert(OnEmpty);
		OnEmpty(m_Group);
		FactionManager factions = GetGame().GetFactionManager();
		if (factions)
		{
			Faction faction = factions.GetFactionByKey(m_sFaction);
			if (faction)
				m_Group.SetFaction(faction);
			else
				PrintFormat("WADE_OS | Faction missing: %1", m_sFaction, level: LogLevel.ERROR);
		}

		HoldFire(m_bHoldFire);
		return m_Group;
	}

	//------------------------------------------------------------------------------------------------
	// State
	//------------------------------------------------------------------------------------------------
	//! Everyone who belongs to it has appeared.
	bool IsReady()
	{
		return m_iWaiting <= 0;
	}

	//------------------------------------------------------------------------------------------------
	void ListLiving(notnull array<IEntity> soldiers)
	{
		if (!m_Group)
			return;

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;

			IEntity soldier = agent.GetControlledEntity();
			if (WADE_OS_Tools.IsAlive(soldier))
				soldiers.Insert(soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers still alive, counting those yet to appear.
	int Alive()
	{
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		return soldiers.Count() + Math.Max(m_iWaiting, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Share of the squad still alive, from 0 to 1.
	float Share()
	{
		if (m_iStart <= 0)
			return 0;

		return Alive() / (float) m_iStart;
	}

	//------------------------------------------------------------------------------------------------
	//! No longer a fighting unit.
	bool IsBroken(float share = 0.35)
	{
		return Share() <= share;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the squad is: its leader, or anyone left of it.
	vector Where()
	{
		if (!m_Group)
			return m_vLast;

		IEntity leader = m_Group.GetLeaderEntity();
		if (WADE_OS_Tools.IsAlive(leader))
		{
			m_vLast = leader.GetOrigin();
			return m_vLast;
		}

		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		if (!soldiers.IsEmpty())
			m_vLast = soldiers[0].GetOrigin();

		return m_vLast;
	}

	//------------------------------------------------------------------------------------------------
	bool IsNear(vector place, float radius)
	{
		return vector.DistanceXZ(Where(), place) < radius;
	}

	//------------------------------------------------------------------------------------------------
	//! Living soldiers within a circle.
	int CountNear(vector place, float radius)
	{
		int count;
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		foreach (IEntity soldier : soldiers)
		{
			if (vector.DistanceXZ(soldier.GetOrigin(), place) < radius)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	bool IsFighting()
	{
		if (!m_Group)
			return false;

		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(m_Group.FindComponent(SCR_AIGroupInfoComponent));
		return info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS;
	}

	//------------------------------------------------------------------------------------------------
	// Orders
	//------------------------------------------------------------------------------------------------
	void ClearOrders()
	{
		m_fRoam = 0;
		if (!m_Group)
			return;

		array<AIWaypoint> orders = {};
		m_Group.GetWaypoints(orders);
		foreach (AIWaypoint order : orders)
		{
			m_Group.RemoveWaypoint(order);
			WADE_OS_Tools.Remove(order);
		}
	}

	//------------------------------------------------------------------------------------------------
	void AddOrder(ResourceName prefab, vector place, float radius)
	{
		SCR_AIGroup group = GetGroup();
		if (!group)
			return;

		AIWaypoint order = AIWaypoint.Cast(WADE_OS_Tools.SpawnAt(prefab, WADE_OS_Tools.Ground(place), 0));
		if (!order)
			return;

		order.SetCompletionRadius(radius);
		group.AddWaypoint(order);
	}

	//------------------------------------------------------------------------------------------------
	//! Goes there and stays there. Leaves the road to fight only as far as its reach allows.
	void MoveTo(vector place, float radius = 8)
	{
		ClearOrders();
		AddOrder(WADE_OS_Prefabs.MOVE, place, radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Goes there and fights whatever it meets.
	void Attack(vector place, float radius = 20)
	{
		ClearOrders();
		AddOrder(WADE_OS_Prefabs.SEARCH, place, radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Holds a place and uses the cover there.
	void Guard(vector place, float radius = 20)
	{
		ClearOrders();
		AddOrder(WADE_OS_Prefabs.DEFEND, place, radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Walks around a place until it gets another order.
	void Roam(vector place, float radius)
	{
		ClearOrders();
		m_vRoam = place;
		m_fRoam = radius;
	}

	//------------------------------------------------------------------------------------------------
	//! How far the squad may go on its own to look into something or to attack it.
	void SetReach(float meters)
	{
		SCR_AIGroup group = GetGroup();
		if (!group)
			return;

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility)
			utility.SetMaxAutonomousDistance(meters);
	}

	//------------------------------------------------------------------------------------------------
	void HoldFire(bool on)
	{
		m_bHoldFire = on;
		if (!m_Group)
			return;

		SCR_AIGroupUtilityComponent utility = m_Group.GetGroupUtilityComponent();
		if (!utility)
			return;

		if (on)
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
		else
			utility.SetCombatMode(EAIGroupCombatMode.FIRE_AT_WILL);
	}

	//------------------------------------------------------------------------------------------------
	void SetPace(EMovementType pace)
	{
		SCR_AIGroup group = GetGroup();
		if (!group)
			return;

		AIGroupMovementComponent movement = AIGroupMovementComponent.Cast(group.FindComponent(AIGroupMovementComponent));
		if (movement)
			movement.SetGroupCharactersWantedMovementType(pace);
	}

	//------------------------------------------------------------------------------------------------
	void SetSkill(EAISkill skill)
	{
		m_eSkill = skill;
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		foreach (IEntity soldier : soldiers)
		{
			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
			if (combat)
				combat.SetAISkill(skill);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps soldiers thinking and moving although every player is far away.
	void SetAwake(bool awake)
	{
		m_bAwake = awake;
		if (!m_Group)
			return;

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		agents.Insert(m_Group);
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;

			if (awake)
				agent.PreventMaxLOD();
			else
				agent.AllowMaxLOD();
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsAwake()
	{
		return m_bAwake;
	}

	//------------------------------------------------------------------------------------------------
	//! Gets everyone out of their vehicle and stops the squad from boarding it again.
	void GetOut()
	{
		if (!m_Group)
			return;

		SCR_AIGroupUtilityComponent utility = m_Group.GetGroupUtilityComponent();
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		foreach (IEntity soldier : soldiers)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(soldier);
			if (!character)
				continue;

			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access || !access.IsInCompartment())
				continue;

			IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(character);
			if (vehicle && utility)
			{
				SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(vehicle.FindComponent(SCR_AIVehicleUsageComponent));
				if (usage)
					utility.RemoveUsableVehicle(usage);
			}

			access.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	int CountSeated()
	{
		int count;
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		foreach (IEntity soldier : soldiers)
		{
			if (WADE_OS_Tools.IsSeated(soldier))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts everyone near a vehicle into its passenger seats. Returns true once nobody is left outside.
	bool Board(IEntity vehicle, float reach)
	{
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		foreach (IEntity soldier : soldiers)
		{
			if (WADE_OS_Tools.IsSeated(soldier) || vector.DistanceXZ(soldier.GetOrigin(), vehicle.GetOrigin()) > reach)
				continue;

			if (!WADE_OS_Tools.TakeSeat(soldier, vehicle, ECompartmentType.CARGO))
				return CountSeated() > 0;
		}

		return CountSeated() == soldiers.Count();
	}

	//------------------------------------------------------------------------------------------------
	// Upkeep
	//------------------------------------------------------------------------------------------------
	//! Called about once a second by the task that owns the squad.
	void Update(float seconds)
	{
		if (!m_Group)
			return;

		if (m_fRoam > 0 && !m_Group.GetCurrentWaypoint())
			AddOrder(WADE_OS_Prefabs.PATROL, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(m_vRoam, m_fRoam), 3), 4);

		if (m_fProtected <= 0 || !m_bAwake)
			return;

		if (IsFighting())
			m_fProtected -= seconds;

		m_fHealed += seconds;
		if (m_fHealed < HEAL_EVERY)
			return;

		m_fHealed = 0;
		Heal();
	}

	//------------------------------------------------------------------------------------------------
	void Heal()
	{
		array<IEntity> soldiers = {};
		ListLiving(soldiers);
		foreach (IEntity soldier : soldiers)
		{
			SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(soldier);
			if (damage && damage.GetState() != EDamageState.UNDAMAGED)
				damage.FullHeal();
		}
	}

	//------------------------------------------------------------------------------------------------
	void Delete()
	{
		m_iWaiting = 0;
		if (!m_Group)
			return;

		ClearOrders();
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (agent)
				WADE_OS_Tools.Remove(agent.GetControlledEntity());
		}

		WADE_OS_Tools.Remove(m_Group);
	}
}
