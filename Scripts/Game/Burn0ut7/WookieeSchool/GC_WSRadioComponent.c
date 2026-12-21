[ComponentEditorProps(category: "GC Missions/Wookiee School")]
class GC_WSRadioComponentClass : ScriptComponentClass
{
}

class GC_WSRadioComponent : ScriptComponent
{
	protected BaseRadioComponent m_Radio;
	protected SCR_CharacterControllerComponent m_Controller;
	protected static const string KEY = "WS_Common";

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (SCR_Global.IsEditMode() || !Replication.IsServer() || !GC_WookieeSchoolComponent.Active())
			return;

		m_Radio = BaseRadioComponent.Cast(owner.FindComponent(BaseRadioComponent));
		if (!m_Radio)
			return;

		// GC Units assigns faction keys on spawn and group changes. Preserve manual tuning.
		m_Radio.m_OnEncryptionKeyChanged.Insert(OnKeyChanged);
		GetGame().GetCallqueue().CallLater(TuneIssuedRadio, 1, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnKeyChanged(string key)
	{
		if (key != KEY && Replication.IsServer() && GC_WookieeSchoolComponent.Active())
			m_Radio.SetEncryptionKey(KEY);
	}

	//------------------------------------------------------------------------------------------------
	protected void TuneIssuedRadio()
	{
		GC_WookieeSchoolComponent school = GC_WookieeSchoolComponent.Active();
		if (!school || !m_Radio || !Replication.IsServer())
			return;
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetOwner().GetRootParent());
		if (!character)
			return;
		int frequency = school.GetNetFrequency(character.GetFaction());
		if (frequency < 0)
			return;
		m_Controller = SCR_CharacterControllerComponent.Cast(character.FindComponent(SCR_CharacterControllerComponent));
		if (m_Controller)
			m_Controller.m_OnControlledByPlayer.Insert(OnControlChanged);
		RestoreKey();
		for (int i; i < m_Radio.TransceiversCount(); i++)
			m_Radio.GetTransceiver(i).SetFrequency(frequency);
	}

	//------------------------------------------------------------------------------------------------
	//! Possession can assign a faction key without raising the radio change event locally.
	protected void OnControlChanged(IEntity character, bool controlled)
	{
		if (controlled)
			GetGame().GetCallqueue().CallLater(RestoreKey, 100, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void RestoreKey()
	{
		if (m_Radio)
			OnKeyChanged(m_Radio.GetEncryptionKey());
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_Controller)
			m_Controller.m_OnControlledByPlayer.Remove(OnControlChanged);
		if (m_Radio)
			m_Radio.m_OnEncryptionKeyChanged.Remove(OnKeyChanged);
		GetGame().GetCallqueue().Remove(TuneIssuedRadio);
		GetGame().GetCallqueue().Remove(RestoreKey);
		super.OnDelete(owner);
	}
}
