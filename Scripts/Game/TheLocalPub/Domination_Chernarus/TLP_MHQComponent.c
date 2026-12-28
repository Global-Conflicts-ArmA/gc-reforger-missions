[ComponentEditorProps(category: "GameScripted/Domination")]
class TLP_MHQComponentClass : ScriptComponentClass
{
}

//! A command truck registers with the airfield pole when spawned, even mid-match.
class TLP_MHQComponent : ScriptComponent
{
	[Attribute("1", UIWidgets.SpinBox, "Mobile HQ number", params: "1 2 1")]
	int m_iNumber;

	[RplProp()]
	protected bool m_bDeployed;
	protected vector m_vAnchor;
	protected TLP_MHQBaseComponent m_Base;
	protected int m_iLastMarker;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (SCR_Global.IsEditMode() || !Replication.IsServer())
			return;

		GetGame().GetCallqueue().CallLater(Sample, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	bool IsDeployed()
	{
		return m_bDeployed;
	}

	//------------------------------------------------------------------------------------------------
	bool IsParked()
	{
		IEntity truck = GetOwner();
		if (!truck || !truck.GetPhysics() || truck.GetPhysics().GetVelocity().Length() > 0.3)
			return false;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(truck);
		return damage && !damage.IsDestroyed() && (!m_bDeployed || vector.DistanceSq(m_vAnchor, truck.GetOrigin()) < 1);
	}

	//------------------------------------------------------------------------------------------------
	protected string MarkerName()
	{
		return "TLP_MHQ_" + m_iNumber.ToString();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateMarker()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || !GetOwner())
			return;

		vector position = GetOwner().GetOrigin();
		string label = "MHQ " + m_iNumber.ToString();
		int color = 0xFF1989ED;
		if (m_bDeployed)
		{
			label += " (deployed)";
			color = 0xFF169452;
		}
		else
			label += " (mobile)";

		GC_BriefingMarker current = manager.GetBriefingMarker(MarkerName());
		m_iLastMarker = System.GetTickCount();
		if (current && current.GetDescription() == label && vector.DistanceSq(current.GetWorldPosition(), position) < 0.25)
			return;

		array<string> factions = {"COAL"};
		manager.SetBriefingMarker(MarkerName(), "{3262679C50EF4F01}UI/Textures/Icons/icons_wrapperUI.imageset",
			"{00FE3DBDFD15227B}UI/Textures/Icons/icons_wrapperUI-glow.imageset", "vehicles",
			position, 0, false, 36, 0, label, factions, SCR_EGameModeState.BRIEFING, false, true, color);
	}

	//------------------------------------------------------------------------------------------------
	void SetDeployed(bool deployed)
	{
		if (!Replication.IsServer() || !m_Base || deployed == m_bDeployed || (deployed && !IsParked()))
			return;

		m_vAnchor = GetOwner().GetOrigin();
		m_bDeployed = deployed;
		Replication.BumpMe();
		m_Base.Refresh();
		UpdateMarker();
		PrintFormat("Domination | MHQ %1 deployed=%2 at %3", m_iNumber, deployed, m_vAnchor);
	}

	//------------------------------------------------------------------------------------------------
	protected void Sample()
	{
		if (!GetOwner())
			return;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(GetOwner());
		if (damage && damage.IsDestroyed())
		{
			Unregister();
			return;
		}

		if (!m_Base)
		{
			IEntity pole = GetGame().GetWorld().FindEntityByName("Base_FlagTP");
			if (!pole)
				return;
			TLP_MHQBaseComponent base = TLP_MHQBaseComponent.Cast(pole.FindComponent(TLP_MHQBaseComponent));
			if (!base || !base.Register(this))
				return;
			m_Base = base;
			UpdateMarker();
		}

		if (m_bDeployed && !IsParked())
			SetDeployed(false);
		else if (System.GetTickCount() - m_iLastMarker >= 10000)
			UpdateMarker();
	}

	//------------------------------------------------------------------------------------------------
	protected void Unregister()
	{
		GetGame().GetCallqueue().Remove(Sample);
		if (!m_Base)
			return;
		m_Base.Forget(this);
		m_Base = null;
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager)
			manager.RemoveBriefingMarker(MarkerName());
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (!SCR_Global.IsEditMode() && Replication.IsServer())
			Unregister();
		super.OnDelete(owner);
	}
}
