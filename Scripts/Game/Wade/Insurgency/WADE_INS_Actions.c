//! Insurgency: what the actions of this mission have in common. They run on the server and only for the platoon.
class WADE_INS_Action : ScriptedUserAction
{
	protected static const float REACH = 6;

	//------------------------------------------------------------------------------------------------
	protected bool IsSoldier(IEntity user)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(user);
		return character && character.GetFactionKey() == WADE_INS_Tools.PLAYERS && WADE_INS_Tools.IsFit(character);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPossible(IEntity user)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return IsSoldier(user) && IsPossible(user);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		return IsSoldier(user) && IsPossible(user);
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		if (!Replication.IsServer() || !director || !director.IsRunning() || !pUserEntity || !CanBePerformedScript(pUserEntity))
			return;

		if (vector.Distance(pUserEntity.GetOrigin(), pOwnerEntity.GetOrigin()) < REACH)
			Do(director, pOwnerEntity, pUserEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CheckOnServerFirstScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! Talk to a civilian. Everybody talks only once.
class WADE_INS_QuestionAction : WADE_INS_Action
{
	protected WADE_INS_PersonComponent m_Person;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Person = WADE_INS_PersonComponent.Find(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		return m_Person && m_Person.CanBeQuestioned();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		m_Person.SetDone();
		director.OnQuestioned(owner, user);
	}
}

//! Help a family with money before asking them anything.
class WADE_INS_PayAction : WADE_INS_Action
{
	protected WADE_INS_PersonComponent m_Person;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Person = WADE_INS_PersonComponent.Find(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		return m_Person && m_Person.CanBePaid();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		if (director.OnPaid(owner, user))
			m_Person.SetPaid();
	}
}

//! Go through the pockets of a dead insurgent.
class WADE_INS_SearchAction : WADE_INS_Action
{
	protected WADE_INS_PersonComponent m_Person;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Person = WADE_INS_PersonComponent.Find(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		return m_Person && m_Person.CanBeSearched();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		m_Person.SetDone();
		director.OnSearched(m_Person.GetPerson(), user);
	}
}

//! Blow up a cache with the explosives in it.
class WADE_INS_RigCacheAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		WADE_INS_Cache cache = director.FindCache(owner);
		if (!cache)
			return;

		cache.Light();
		director.Whisper(user, "The fuse is burning. You have 30 seconds.");
	}
}

//! Cut the wires of a roadside bomb.
class WADE_INS_DisarmAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		WADE_INS_Bomb bomb = director.FindBomb(owner);
		if (!bomb)
			return;

		bomb.Disarm();
		director.Whisper(user, "The bomb is disarmed.");
	}
}

//! Unload a supply truck and turn the spot into a patrol base.
class WADE_INS_PatrolBaseAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		return character && !character.IsInVehicle() && !WADE_INS_Tools.IsWrecked(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		if (director.GetRespawn().SetPatrolBase(owner))
			director.Whisper(user, "The patrol base is ready. Reinforcements will arrive here.");
		else
			director.Whisper(user, "A patrol base needs open ground, at least one kilometer from the airfield.");
	}
}
