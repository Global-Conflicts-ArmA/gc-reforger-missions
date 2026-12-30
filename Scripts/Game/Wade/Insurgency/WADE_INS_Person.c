//! Who a person is to the mission.
enum WADE_INS_EPerson
{
	CIVILIAN,
	FIGHTER,
	LEADER,
	HOSTAGE,
	MILITIA,
	PILOT
}

[ComponentEditorProps(category: "GC Missions/Wade", description: "Insurgency: somebody the platoon can question or search.")]
class WADE_INS_PersonComponentClass : ScriptComponentClass
{
}

//! Goes on every civilian and insurgent. Knows whether the platoon already questioned or searched this person.
class WADE_INS_PersonComponent : ScriptComponent
{
	[Attribute("0", UIWidgets.ComboBox, "Who this is.", enums: ParamEnumArray.FromEnum(WADE_INS_EPerson))]
	protected WADE_INS_EPerson m_ePerson;

	[RplProp()]
	protected bool m_bDone;

	[RplProp()]
	protected bool m_bPaid;

	[RplProp()]
	protected bool m_bTurned;

	//------------------------------------------------------------------------------------------------
	static WADE_INS_PersonComponent Find(IEntity entity)
	{
		if (!entity)
			return null;

		return WADE_INS_PersonComponent.Cast(entity.FindComponent(WADE_INS_PersonComponent));
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_EPerson GetPerson()
	{
		if (m_bTurned)
			return WADE_INS_EPerson.FIGHTER;

		return m_ePerson;
	}

	//------------------------------------------------------------------------------------------------
	//! This villager was an insurgent all along.
	void Turn()
	{
		m_bTurned = true;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody has anything new to say the second time.
	void SetDone()
	{
		m_bDone = true;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! The platoon helped this family with money.
	void SetPaid()
	{
		m_bPaid = true;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	bool IsPaid()
	{
		return m_bPaid;
	}

	//------------------------------------------------------------------------------------------------
	bool CanBePaid()
	{
		return !m_bPaid && !m_bDone && GetPerson() == WADE_INS_EPerson.CIVILIAN && WADE_INS_Tools.IsFit(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	bool CanBeQuestioned()
	{
		return !m_bDone && GetPerson() == WADE_INS_EPerson.CIVILIAN && WADE_INS_Tools.IsFit(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	bool CanBeSearched()
	{
		if (m_bDone || (GetPerson() != WADE_INS_EPerson.FIGHTER && GetPerson() != WADE_INS_EPerson.LEADER))
			return false;

		return !WADE_INS_Tools.IsAlive(GetOwner());
	}
}
