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
		WADE_INS_Cache cache = director.FindRigged(owner);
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
		{
			director.Empty(owner);
			director.Whisper(user, "The patrol base is ready. Reinforcements will arrive here.");
		}
		else
			director.Whisper(user, "A patrol base needs open ground, at least one kilometer from the base.");
	}
}

//! Unload building supplies at the patrol base.
class WADE_INS_UnloadAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		if (!character || character.IsInVehicle() || !director || !director.HasPatrolPost() || director.GetSettings().m_iSandbags <= 0)
			return false;

		return vector.DistanceXZ(GetOwner().GetOrigin(), director.GetPatrolPost()) < 60;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		director.Unload(owner, user);
	}
}

//! Build the next sandbag wall around the patrol base.
class WADE_INS_FortifyAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		return director && director.GetSettings().m_iSandbags > 0;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		director.Fortify(user);
	}
}

//! Take the radios and codes of a crashed helicopter.
class WADE_INS_RadiosAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		WADE_INS_CrashSituation crash = director.FindCrash(owner);
		if (crash)
			crash.Take();
	}
}

//! Tell somebody to follow, or to wait here.
class WADE_INS_LeadAction : WADE_INS_Action
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		return WADE_INS_Tools.IsFit(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override protected void Do(WADE_INS_DirectorComponent director, IEntity owner, IEntity user)
	{
		if (director.GetEscort().Toggle(owner, user))
			director.Whisper(user, "The pilot follows you, also into a vehicle.");
		else
			director.Whisper(user, "The pilot waits here.");
	}
}

//! Travels between the airfield and the patrol base. Only a player's own game can move their character.
class WADE_INS_TravelAction : WADE_INS_Action
{
	[Attribute("0", UIWidgets.CheckBox, "Goes to the airfield instead of the patrol base.")]
	protected bool m_bHome;

	//------------------------------------------------------------------------------------------------
	override protected bool IsPossible(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		return character && !character.IsInVehicle() && director && director.GetSettings().m_bTravel && director.HasPatrolPost();
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!pUserEntity || pUserEntity != SCR_PlayerController.GetLocalControlledEntity() || !CanBePerformedScript(pUserEntity))
			return;

		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		vector place = director.GetPatrolPost();
		if (m_bHome)
			place = director.FindBase();

		vector spot;
		if (SCR_WorldTools.FindEmptyTerrainPosition(spot, place, 15, 0.7, 2))
			place = spot;

		SCR_Global.TeleportPlayer(SCR_PlayerController.GetLocalPlayerId(), place);
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CheckOnServerFirstScript()
	{
		return false;
	}
}
