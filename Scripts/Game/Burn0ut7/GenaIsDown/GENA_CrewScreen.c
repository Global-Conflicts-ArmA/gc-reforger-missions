//! Black screen and one line of text for the helicopter crew. Exists on the crew's own machines only.
class GENA_CrewScreen
{
	protected static const ResourceName LAYOUT = "{6E1D0A5B7C3F4E50}UI/Burn0ut7/GenaIsDown/GENA_CrewScreen.layout";

	protected Widget m_wRoot;
	protected Widget m_wBlack;
	protected TextWidget m_wText;

	//------------------------------------------------------------------------------------------------
	void GENA_CrewScreen()
	{
		m_wRoot = GetGame().GetWorkspace().CreateWidgets(LAYOUT);
		if (!m_wRoot)
			return;

		m_wRoot.SetZOrder(5000);
		m_wBlack = m_wRoot.FindAnyWidget("Black");
		m_wText = TextWidget.Cast(m_wRoot.FindAnyWidget("Text"));
		m_wBlack.SetOpacity(0);
		m_wText.SetOpacity(0);
	}

	//------------------------------------------------------------------------------------------------
	void ~GENA_CrewScreen()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(HideText);

		if (!m_wRoot)
			return;

		AnimateWidget.StopAllAnimations(m_wBlack);
		AnimateWidget.StopAllAnimations(m_wText);
		m_wRoot.RemoveFromHierarchy();
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] black One for a black screen, zero for a clear one.
	void FadeTo(float black, float seconds)
	{
		if (!m_wBlack)
			return;

		AnimateWidget.StopAllAnimations(m_wBlack);
		if (seconds > 0)
			AnimateWidget.Opacity(m_wBlack, black, 1 / seconds);
		else
			m_wBlack.SetOpacity(black);
	}

	//------------------------------------------------------------------------------------------------
	void ShowText(string text, float seconds)
	{
		if (!m_wText)
			return;

		AnimateWidget.StopAllAnimations(m_wText);
		m_wText.SetText(text);
		m_wText.SetOpacity(1);
		GetGame().GetCallqueue().Remove(HideText);
		GetGame().GetCallqueue().CallLater(HideText, (seconds - 1) * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void HideText()
	{
		AnimateWidget.Opacity(m_wText, 0, 1);
	}
}
