//! On Station: puts the calls the crews answered first in GC Lobby's debrief and opens them by default.
//! Without this mission's director on the game mode nothing changes.
modded class GC_Lobby_DebriefMenu
{
	protected static const string WADE_OS_CALLS = "wade_os_calls";

	//------------------------------------------------------------------------------------------------
	//! GC Lobby adds "All" first and opens whatever is chosen when all entries are in.
	override protected void AddSelection(string label, string key)
	{
		if (key == "all" && WADE_OS_DirectorComponent.GetInstance())
		{
			super.AddSelection("Calls", WADE_OS_CALLS);
			m_sFaction = WADE_OS_CALLS;
			m_sTitle = "Calls";
		}

		super.AddSelection(label, key);
	}

	//------------------------------------------------------------------------------------------------
	override protected void ShowOverview()
	{
		if (m_sFaction != WADE_OS_CALLS)
		{
			super.ShowOverview();
			return;
		}

		m_sView = WADE_OS_CALLS;
		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Refresh()
	{
		super.Refresh();
		if (m_sView != WADE_OS_CALLS)
			return;

		Widget root = GetRootWidget();
		root.FindAnyWidget("MissionResultTitle").SetVisible(true);
		root.FindAnyWidget("ReportTable").SetVisible(true);
		root.FindAnyWidget("ReportTableHeader").SetVisible(true);
		WADE_OS_RenderCalls();
		GetGame().GetCallqueue().Remove(AlignReportHeader);
		GetGame().GetCallqueue().CallLater(AlignReportHeader, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void WADE_OS_RenderCalls()
	{
		int won;
		int count;
		array<string> calls = {};
		WADE_OS_DirectorComponent director = WADE_OS_DirectorComponent.GetInstance();
		if (director)
			director.GetCalls().Split("\n", calls, true);

		MakeRow({"Call", "Time", "Result"}, "", true);
		foreach (string call : calls)
		{
			array<string> parts = {};
			call.Split("|", parts, false);
			if (parts.Count() < 3)
				continue;

			count++;
			if (parts[1] == "Accomplished")
				won++;

			MakeRow({count.ToString() + ". " + parts[0], parts[2], parts[1]}, "");
		}

		if (count == 0)
			SetStatus("No calls answered");
		else
			SetStatus(string.Format("%1 of %2 calls accomplished", won, count));
	}
}
