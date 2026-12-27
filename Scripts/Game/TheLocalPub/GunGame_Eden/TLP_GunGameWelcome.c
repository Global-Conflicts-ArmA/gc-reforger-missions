//! Server state survives character replacement until disconnect.
class TLP_GunGameVisit
{
	protected int m_iEnd = -1;

	// Both peers read the same server clock, including when the menu opens late.
	static int ServerNow()
	{
		ChimeraWorld world = GetGame().GetWorld();
		return world.GetServerTimestamp().DiffMilliseconds(null);
	}

	int Deadline()
	{
		return m_iEnd;
	}

	void Begin()
	{
		if (m_iEnd < 0)
			m_iEnd = ServerNow() + TLP_GunGameRound.GUIDE_MS;
	}

	bool Reading()
	{
		return m_iEnd > 0 && m_iEnd > ServerNow();
	}

	void Close()
	{
		m_iEnd = 0;
	}
}

//! Client display lifetime follows the server's first-visit deadline.
class TLP_GunGameGuide
{
	protected bool m_bShown;

	//------------------------------------------------------------------------------------------------
	void Update(int deadline)
	{
		MenuManager menus = GetGame().GetMenuManager();
		int remaining;
		if (deadline > 0)
			remaining = deadline - TLP_GunGameVisit.ServerNow();
		if (!m_bShown && remaining > 0 && !menus.IsAnyMenuOpen() && !menus.IsAnyDialogOpen() && GetGame().GetPlayerController().GetControlledEntity())
		{
			m_bShown = true;
			menus.OpenMenu(ChimeraMenuPreset.TLP_GunGameWelcome, 0, true, false);
		}

		MenuBase panel = menus.FindMenuByPreset(ChimeraMenuPreset.TLP_GunGameWelcome);
		if (panel && remaining <= 0)
		{
			menus.CloseMenuByPreset(ChimeraMenuPreset.TLP_GunGameWelcome);
			return;
		}
		if (panel && panel.GetRootWidget())
			TLP_GunGameDisplayComponent.Write(panel.GetRootWidget(), "Timeout", string.Format("Protection while open - closes in %1s", Math.Ceil(remaining * 0.001)));
	}
}

modded enum ChimeraMenuPreset
{
	TLP_GunGameWelcome
}

class TLP_GunGameDismiss : ScriptedWidgetEventHandler
{
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button != 0)
			return false;

		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.TLP_GunGameWelcome);
		return true;
	}
}

class TLP_GunGameScrollRail : ScriptedWidgetEventHandler
{
	ScrollLayoutWidget List;
	CanvasWidget Rail;
	protected bool m_bDragging;
	protected float m_fLast = -1;
	protected float m_fHeight;
	protected ref array<ref CanvasWidgetCommand> m_Draw = {};

	override bool OnMouseButtonDown(Widget w, int x, int y, int button)
	{
		if (button != 0)
			return false;

		m_bDragging = true;
		Update();
		return true;
	}

	override bool OnMouseButtonUp(Widget w, int x, int y, int button)
	{
		if (button != 0)
			return false;

		m_bDragging = false;
		return true;
	}

	override bool OnMouseWheel(Widget w, int x, int y, int wheel)
	{
		float left, top;
		List.GetSliderPosPixels(left, top);
		List.SetSliderPosPixels(0, top - wheel * m_fHeight / 5);
		return true;
	}

	protected void Circle(float x, float y, float radius, int color)
	{
		PolygonDrawCommand disc = new PolygonDrawCommand();
		disc.m_Vertices = {};
		disc.m_iColor = color;
		Rail.TessellateCircle(Vector(x, y, 0), radius, 24, disc.m_Vertices);
		m_Draw.Insert(disc);
	}

	void Update()
	{
		if (!List || !Rail)
			return;

		float width, height;
		Rail.GetScreenSize(width, height);
		float radius = width / 6;
		if (height <= 2 * radius || width <= 0)
			return;

		float travel = height - 2 * radius;
		if (m_bDragging)
		{
			int mx, my;
			float rx, ry;
			WidgetManager.GetMousePos(mx, my);
			Rail.GetScreenPos(rx, ry);
			List.SetSliderPos(0, Math.Clamp((my - ry - radius) / travel, 0, 1));
		}

		float left, progress;
		List.GetSliderPos(left, progress);
		Draw(progress, width, height, radius);
	}

	void Draw(float progress, float width, float height, float radius)
	{
		if (width <= 0 || height <= 2 * radius)
			return;

		float travel = height - 2 * radius;
		if (progress == m_fLast && height == m_fHeight)
			return;

		m_fLast = progress;
		m_fHeight = height;
		m_Draw.Clear();
		float x = width * 0.5;
		float half = width / 16;
		LineDrawCommand track = new LineDrawCommand();
		track.m_Vertices = {x, radius, x, height - radius};
		track.m_fWidth = 2 * half;
		track.m_iColor = 0xFF687076;
		m_Draw.Insert(track);
		Circle(x, radius, half, track.m_iColor);
		Circle(x, height - radius, half, track.m_iColor);
		Circle(x, radius + travel * progress, radius, 0xFFFFCE63);
		Rail.SetDrawCommands(m_Draw);
	}
}

class TLP_GunGameWelcome : ChimeraMenuBase
{
	protected ref TLP_GunGameScrollRail m_Scroll = new TLP_GunGameScrollRail();

	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		m_Scroll.Update();
	}

	protected ref TLP_GunGameDismiss m_Close = new TLP_GunGameDismiss();

	override void OnMenuOpen()
	{
		super.OnMenuOpen();
		m_Scroll.List = ScrollLayoutWidget.Cast(GetRootWidget().FindAnyWidget("GuideScroll"));
		m_Scroll.Rail = CanvasWidget.Cast(GetRootWidget().FindAnyWidget("ScrollRail"));
		if (m_Scroll.Rail && m_Scroll.List)
			m_Scroll.Rail.AddHandler(m_Scroll);
		GetRootWidget().FindAnyWidget("Dismiss").AddHandler(m_Close);
		GetGame().GetInputManager().AddActionListener("MenuOpen", EActionTrigger.DOWN, Pause);
	}

	override void OnMenuFocusGained()
	{
		super.OnMenuFocusGained();
		WidgetManager.SetCursor(0);
	}

	protected void Pause()
	{
		if (GetGame().GetMenuManager().GetTopMenu() == this)
			ArmaReforgerScripted.OpenPauseMenu();
	}

	override void OnMenuClose()
	{
		GetGame().GetInputManager().RemoveActionListener("MenuOpen", EActionTrigger.DOWN, Pause);
		PlayerController pc = GetGame().GetPlayerController();
		if (pc && pc.GetControlledEntity())
		{
			TLP_GunGameDamageManagerComponent pool = TLP_GunGameDamageManagerComponent.Cast(pc.GetControlledEntity().FindComponent(TLP_GunGameDamageManagerComponent));
			if (pool)
				pool.CloseGuide();
		}

		AudioSystem.PlaySound("{B2FB4D9367203C14}worlds/TheLocalPub/GunGame_Eden/Audio/panel_close.wav");
		super.OnMenuClose();
	}
}
