//! Only living members are sampled. Keep each withdrawal clock with its unit across swap removals.
class TLP_DominationMember
{
	IEntity m_Unit;
	int m_iOutsideSince = -1;
	bool m_bSentry;
	protected bool m_bLocked;
	protected AIAgent m_Agent;

	//------------------------------------------------------------------------------------------------
	void HoldPost()
	{
		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(m_Unit);
		if (!body || EntityUtils.IsPlayer(body))
		{
			ReleasePost();
			return;
		}

		CharacterControllerComponent controller = body.GetCharacterController();
		if (!controller || controller.IsDead())
			return;

		if (!controller.GetDisableMovementControls())
		{
			controller.SetDisableMovementControls(true);
			m_bLocked = true;
		}

		AIControlComponent control = AIControlComponent.Cast(body.FindComponent(AIControlComponent));
		if (!control)
			return;

		AIAgent agent = control.GetControlAIAgent();
		if (agent && agent != m_Agent)
		{
			SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(agent.FindComponent(SCR_AICharacterSettingsComponent));
			if (settings && settings.AddCharacterSetting(SCR_AICharacterStanceSetting.Create(
				SCR_EAISettingOrigin.SCENARIO, SCR_EAIBehaviorCause.ALWAYS, ECharacterStance.STAND), false))
				m_Agent = agent;
		}

		if (control.IsAIActivated() && controller.GetStance() != ECharacterStance.STAND && !controller.IsChangingStance() && !controller.IsUnconscious())
			SCR_AIStanceHandling.SetStance(controller, ECharacterStance.STAND);
	}

	//------------------------------------------------------------------------------------------------
	void ReleasePost()
	{
		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(m_Unit);
		if (m_bLocked && body && body.GetCharacterController())
			body.GetCharacterController().SetDisableMovementControls(false);
		m_bLocked = false;
	}
}

class TLP_DominationGroup
{
	AIGroup m_Group;
	vector m_vPerimeterCentre;
	ref TLP_DominationCrew m_Crew;
	ref TLP_DominationRoute m_Route;
	ref array<ref TLP_DominationMember> m_aMembers = {};
	protected ref array<AIWaypoint> m_aOrders = {};
	protected int m_iEnrolUntil;
	protected int m_iNextCheck;
	protected int m_iStalls;
	protected float m_fBestDistance;
	protected int m_iBunker;
	protected bool m_bRerouted;
	bool m_bInbound;

	//------------------------------------------------------------------------------------------------
	void Add(IEntity unit, bool sentry = false)
	{
		if (!unit || EntityUtils.IsPlayer(unit))
			return;
		foreach (TLP_DominationMember existing : m_aMembers)
		{
			if (existing.m_Unit == unit)
				return;
		}
		TLP_DominationMember member = new TLP_DominationMember();
		member.m_Unit = unit;
		member.m_bSentry = sentry;
		if (sentry)
			member.HoldPost();
		m_aMembers.Insert(member);
	}

	//------------------------------------------------------------------------------------------------
	//! Only the prefab-spawned reinforcement squad populates asynchronously.
	void Enrol(int age)
	{
		if (!m_iEnrolUntil || !m_Group)
			return;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;
			SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (body && !body.GetCharacterController().IsDead())
				Add(body);
		}
		if (age >= m_iEnrolUntil)
			m_iEnrolUntil = 0;
	}

	//------------------------------------------------------------------------------------------------
	bool Pending()
	{
		return m_iEnrolUntil > 0 && m_Group != null;
	}

	//------------------------------------------------------------------------------------------------
	bool Order(TLP_DominationWave wave, ResourceName prefab, vector point, float radius = 0)
	{
		if (!m_Group)
			return false;
		AIWaypoint order = AIWaypoint.Cast(wave.Spawn(prefab, point));
		if (!order)
			return false;
		if (radius > 0)
			order.SetCompletionRadius(radius);
		m_aOrders.Insert(order);
		m_Group.AddWaypoint(order);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void ClearOrders()
	{
		array<AIWaypoint> active = {};
		if (m_Group)
			m_Group.GetWaypoints(active);
		foreach (AIWaypoint order : m_aOrders)
		{
			if (order && m_Group && active.Contains(order))
				m_Group.RemoveWaypoint(order);
			if (order)
				SCR_EntityHelper.DeleteEntityAndChildren(order);
		}
		m_aOrders.Clear();
	}

	//------------------------------------------------------------------------------------------------
	void BeginApproach(int age, int bunker, float distance)
	{
		m_bInbound = true;
		m_iBunker = bunker;
		m_fBestDistance = distance;
		m_iNextCheck = age + 30;
		if (!m_Crew)
			m_iEnrolUntil = age + 20;
	}

	//------------------------------------------------------------------------------------------------
	//! True only for a repeatedly stalled group clear of players. Arrival uses the same 800 m boundary as capture.
	bool CheckApproach(TLP_DominationWave wave, int age, vector nearest, float distance)
	{
		if (!m_bInbound)
			return false;
		if (distance <= 800)
		{
			m_bInbound = false;
			PrintFormat("Domination | Reinforcements entered AO at age %1", age);
			return false;
		}
		if (age < m_iNextCheck)
			return false;

		m_iNextCheck = age + 30;
		if (distance <= m_fBestDistance - 10)
		{
			m_fBestDistance = distance;
			m_iStalls = 0;
			m_bRerouted = false;
			return false;
		}

		SCR_AIGroupInfoComponent info;
		if (m_Group)
			info = SCR_AIGroupInfoComponent.Cast(m_Group.FindComponent(SCR_AIGroupInfoComponent));
		if (info && info.GetGroupControlMode() == EGroupControlMode.AUTONOMOUS)
			return false;

		m_iStalls++;
		if (m_iStalls < 2)
			return false;

		if (!m_bRerouted && m_Group)
		{
			bool redirected = wave.Redirect(this, nearest, m_iBunker);
			m_bRerouted = true;
			m_iStalls = 0;
			PrintFormat("Domination | Stalled reinforcements at %1, new approach assigned=%2", nearest, redirected);
			return false;
		}

		foreach (TLP_DominationMember member : m_aMembers)
		{
			if (member.m_Unit && !wave.ClearOfPlayers(member.m_Unit.GetOrigin(), 350))
				return false;
		}
		PrintFormat("Domination | Retiring stalled reinforcements at %1", nearest);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		if (m_Route)
			m_Route.Clear();
		ClearOrders();
		if (m_Group)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Group);
	}
}
