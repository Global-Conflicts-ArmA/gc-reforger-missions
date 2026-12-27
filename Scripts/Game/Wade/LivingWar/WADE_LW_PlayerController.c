//! Living war: lets an admin ask for the war and receive it. Nobody else is ever sent any of it. In missions without a
//! living war this does nothing.
modded class GC_LobbyPlayerController
{
	protected static const int WADE_LW_LINES_PER_PART = 20;

	protected ref WADE_LW_AdminView m_WADE_LW_View;
	protected ref array<string> m_aWADE_LW_Lines = {};

	//------------------------------------------------------------------------------------------------
	void WADE_LW_AskCommand(string text)
	{
		Rpc(RpcAsk_WADE_LW_Command, text);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_WADE_LW_Command(string text)
	{
		WADE_LW_WarComponent component = WADE_LW_WarComponent.GetInstance();
		if (!component || !component.GetWar() || !SCR_Global.IsAdmin(GetPlayerId()))
			return;

		Rpc(RpcDo_WADE_LW_Answer, component.RunCommand(GetPlayerId(), text));
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_WADE_LW_Answer(string text)
	{
		SCR_ChatPanelManager chat = SCR_ChatPanelManager.GetInstance();
		if (chat)
			chat.ShowHelpMessage(text);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the whole war in small parts, or null to close the view.
	void WADE_LW_SendView(array<string> lines)
	{
		if (!lines)
		{
			Rpc(RpcDo_WADE_LW_Close);
			return;
		}

		array<string> part = {};
		int last = lines.Count() - 1;
		foreach (int index, string line : lines)
		{
			part.Insert(line);
			if (index < last && part.Count() < WADE_LW_LINES_PER_PART)
				continue;

			Rpc(RpcDo_WADE_LW_Lines, index < WADE_LW_LINES_PER_PART, index == last, part);
			part = {};
		}
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_WADE_LW_Lines(bool first, bool last, array<string> lines)
	{
		if (first)
			m_aWADE_LW_Lines.Clear();

		foreach (string line : lines)
		{
			m_aWADE_LW_Lines.Insert(line);
		}

		if (!last)
			return;

		WADE_LW_War war = new WADE_LW_War();
		WADE_LW_TakistanMap.Build(war);
		if (!WADE_LW_WarFile.Read(war, m_aWADE_LW_Lines))
			return;

		if (!m_WADE_LW_View)
			m_WADE_LW_View = new WADE_LW_AdminView();

		m_WADE_LW_View.Show(war);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_WADE_LW_Close()
	{
		if (m_WADE_LW_View)
			m_WADE_LW_View.Hide();

		m_WADE_LW_View = null;
	}
}
