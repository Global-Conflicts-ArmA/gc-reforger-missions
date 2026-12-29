[ComponentEditorProps(category: "GC Missions/Wade", description: "On Station: the calls the crews answered, as the first page of the debrief.")]
class WADE_OS_CallsPageComponentClass : SCR_BaseGameModeComponentClass
{
}

//! On Station: adds an entry "Calls" to the open debrief and shows it first. It only adds widgets of its own to the
//! menu; the menu's class stays as it is. Runs on every machine with a screen, and only during the debrief.
class WADE_OS_CallsPageComponent : SCR_BaseGameModeComponent
{
	protected static const ResourceName PAGE = "{5C1E7A40D2B96310}UI/layouts/Wade/WADE_OS_Calls.layout";
	protected static const ResourceName ENTRY = "{E37A21004D940001}UI/layouts/Lobby_DebriefRow.layout";
	protected static const string ENTRY_NAME = "WADE_OS_CallsEntry";
	protected static const int UPDATE_MS = 100;

	protected Widget m_wContent;
	protected Widget m_wPage;
	protected SCR_ButtonBaseComponent m_Entry;
	protected ref array<SCR_ButtonBaseComponent> m_aOthers = {};
	//! Parts of the menu that are out of sight while the page is open, and how visible they were.
	protected ref array<Widget> m_aHidden = {};
	protected ref array<float> m_aOpacity = {};
	protected bool m_bOpen;
	protected string m_sWritten;

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		MenuManager menus = GetGame().GetMenuManager();
		if (!menus)
			return;

		MenuBase menu = menus.FindMenuByPreset(ChimeraMenuPreset.GC_Lobby_DebriefMenu);
		if (!menu || !menu.GetRootWidget())
			return;

		if (!menu.GetRootWidget().FindAnyWidget(ENTRY_NAME) && !AddPage(menu.GetRootWidget()))
			return;

		if (!m_bOpen || !m_wPage)
			return;

		Write();
		Mark();
	}

	//------------------------------------------------------------------------------------------------
	//! False when the menu doesn't have the parts this page needs. Then the debrief stays as it is.
	protected bool AddPage(notnull Widget root)
	{
		m_bOpen = false;
		m_sWritten = "";
		m_aOthers.Clear();
		m_aHidden.Clear();
		m_aOpacity.Clear();
		m_wContent = root.FindAnyWidget("ReportContent");
		Widget entries = root.FindAnyWidget("DebriefSelections");
		if (!m_wContent || !entries || !entries.GetChildren())
			return false;

		Widget other = entries.GetChildren();
		while (other)
		{
			SCR_ButtonBaseComponent button = SCR_ButtonBaseComponent.Cast(other.FindHandler(SCR_ButtonBaseComponent));
			if (button)
			{
				button.m_OnClicked.Insert(OnOther);
				m_aOthers.Insert(button);
			}

			other = other.GetSibling();
		}

		if (!AddEntry(entries))
			return false;

		m_wPage = GetGame().GetWorkspace().CreateWidgets(PAGE, m_wContent);
		if (!m_wPage)
			return false;

		Open();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddEntry(notnull Widget entries)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(ENTRY, entries);
		if (!row)
			return false;

		row.SetName(ENTRY_NAME);
		row.SetZOrder(-1);
		for (int i = 2; i <= 6; i++)
		{
			Widget cell = row.FindAnyWidget("Cell" + i);
			if (cell)
				cell.GetParent().SetVisible(false);
		}

		TextWidget caption = TextWidget.Cast(row.FindAnyWidget("Cell1"));
		m_Entry = SCR_ButtonBaseComponent.Cast(row.FindHandler(SCR_ButtonBaseComponent));
		if (!caption || !m_Entry)
			return false;

		caption.SetText("Calls");
		FrameSlot.SetAnchorMax(caption.GetParent(), 1, 1);
		Widget part = caption;
		while (part && part != row)
		{
			part.SetFlags(WidgetFlags.IGNORE_CURSOR);
			part = part.GetParent();
		}

		m_Entry.m_OnClicked.Insert(OnEntry);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnEntry(SCR_ButtonBaseComponent button)
	{
		if (m_wPage && !m_bOpen)
			Open();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnOther(SCR_ButtonBaseComponent button)
	{
		if (!m_wPage || !m_bOpen)
			return;

		m_bOpen = false;
		m_wPage.SetVisible(false);
		m_Entry.SetToggled(false, false, false);
		foreach (int i, Widget part : m_aHidden)
		{
			if (part)
				part.SetOpacity(m_aOpacity[i]);
		}

		m_aHidden.Clear();
		m_aOpacity.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! The menu decides by itself what is visible, so its parts only become transparent under this page.
	protected void Open()
	{
		m_bOpen = true;
		Widget part = m_wContent.GetChildren();
		while (part)
		{
			string name = part.GetName();
			if (part != m_wPage && name != "DebriefSelections" && name != "MissionResultTitle" && name != "DebriefBack")
			{
				m_aHidden.Insert(part);
				m_aOpacity.Insert(part.GetOpacity());
				part.SetOpacity(0);
			}

			part = part.GetSibling();
		}

		m_wPage.SetVisible(true);
		Write();
		Mark();
	}

	//------------------------------------------------------------------------------------------------
	//! The menu marks its own entry again whenever new numbers arrive from the server.
	protected void Mark()
	{
		Widget result = m_wContent.FindAnyWidget("MissionResultTitle");
		if (result)
			result.SetVisible(true);

		if (!m_Entry.IsToggled())
			m_Entry.SetToggled(true, false, false);

		foreach (SCR_ButtonBaseComponent other : m_aOthers)
		{
			if (other && other.IsToggled())
				other.SetToggled(false, false, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Write()
	{
		string lines;
		WADE_OS_DirectorComponent director = WADE_OS_DirectorComponent.GetInstance();
		if (director)
			lines = director.GetCalls();

		if (m_sWritten != "" && m_sWritten == lines)
			return;

		m_sWritten = lines;
		array<string> calls = {};
		lines.Split("\n", calls, true);
		int count;
		int won;
		string titles;
		string times;
		string results;
		foreach (string call : calls)
		{
			array<string> parts = {};
			call.Split("|", parts, false);
			if (parts.Count() < 3)
				continue;

			count++;
			if (parts[1] == "Accomplished")
				won++;

			titles = titles + count.ToString() + ". " + parts[0] + "\n";
			times = times + parts[2] + "\n";
			results = results + parts[1] + "\n";
		}

		SetText("CallTitles", titles);
		SetText("CallTimes", times);
		SetText("CallResults", results);
		if (count == 0)
			SetText("CallsStatus", "No calls answered");
		else
			SetText("CallsStatus", string.Format("%1 of %2 calls accomplished", won, count));
	}

	//------------------------------------------------------------------------------------------------
	protected void SetText(string name, string text)
	{
		TextWidget widget = TextWidget.Cast(m_wPage.FindAnyWidget(name));
		if (widget)
			widget.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStateChanged(SCR_EGameModeState state)
	{
		super.OnGameStateChanged(state);
		if (SCR_Global.IsEditMode() || RplSession.Mode() == RplMode.Dedicated)
			return;

		GetGame().GetCallqueue().Remove(Update);
		if (state == SCR_EGameModeState.POSTGAME)
			GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Update);

		super.OnDelete(owner);
	}
}
