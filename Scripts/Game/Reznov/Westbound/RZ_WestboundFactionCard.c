// Westbound uses US for team relationships and the installed Heer artwork for display.
modded class GC_FactionWidgetComponent
{
	protected override void Refresh()
	{
		super.Refresh();
		if (!m_wRoot || !m_LobbyManager || m_FactionKey != "US" || !m_LobbyManager.GetRegisteredFaction(m_FactionKey))
			return;

		if (!GetGame().GetWorld().FindEntityByName("WBHideTower"))
			return;

		Faction heer = GetGame().GetFactionManager().GetFactionByKey("FH_HEERWW2");
		if (!heer || !heer.GetUIInfo())
			return;

		UIInfo info = heer.GetUIInfo();
		ImageWidget flag = ImageWidget.Cast(m_wRoot.FindAnyWidget("Flag"));
		if (flag && !info.GetIconPath().IsEmpty() && flag.LoadImageTexture(0, info.GetIconPath()))
		{
			flag.SetOpacity(1);
			TextWidget label = TextWidget.Cast(m_wRoot.FindAnyWidget("Text"));
			if (label)
				label.SetText(GetLobbyFactionName(heer));
			PrintFormat("Westbound faction card loaded %1", info.GetIconPath());
		}
	}
}

modded class GC_VoiceChannelWidgetComponent
{
	protected override void Refresh()
	{
		super.Refresh();
		if (!m_wRoot || m_ChannelType != GC_VoiceChannelType.FACTION || !m_Faction)
			return;

		if (m_Faction.GetFactionKey() != "US" || !GetGame().GetWorld().FindEntityByName("WBHideTower"))
			return;

		TextWidget heading = TextWidget.Cast(m_wRoot.FindAnyWidget("ChannelName"));
		if (heading)
			heading.SetText("German Army HQ");
	}
}
