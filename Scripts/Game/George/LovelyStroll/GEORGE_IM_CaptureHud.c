//! How much of one objective the platoon holds, only to show it. The mission conditions of the lobby decide the match.
class GEORGE_IM_CaptureCounter
{
	//! An objective is lost five times as fast as it is taken, like in the mission conditions.
	protected static const float LOSS_RATE = 5;

	protected GC_RadiusAreaEntity m_Area;
	protected float m_fSeconds;
	protected float m_fProgress;
	protected bool m_bTaken;

	//------------------------------------------------------------------------------------------------
	//! Without an area the icon stays empty.
	void GEORGE_IM_CaptureCounter(GC_RadiusAreaEntity area, float seconds)
	{
		m_Area = area;
		m_fSeconds = seconds;
	}

	//------------------------------------------------------------------------------------------------
	//! From zero to one.
	float GetShare()
	{
		if (m_bTaken)
			return 1 - m_fProgress / m_fSeconds;

		return m_fProgress / m_fSeconds;
	}

	//------------------------------------------------------------------------------------------------
	void MarkTaken()
	{
		m_bTaken = true;
		m_fProgress = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! The side with more living soldiers inside gains. Nothing changes while both have the same number.
	void Update(notnull array<IEntity> players, notnull array<IEntity> enemies, float passed)
	{
		if (!m_Area)
			return;

		int inside = CountInside(players);
		if (inside == 0 && !m_bTaken && m_fProgress == 0)
			return;

		int against = CountInside(enemies);
		if (inside == against)
			return;

		bool gains = inside > against;
		if (!gains)
			passed *= LOSS_RATE;

		if (gains == m_bTaken)
		{
			m_fProgress = Math.Max(0, m_fProgress - passed);
			return;
		}

		m_fProgress += passed;
		if (m_fProgress < m_fSeconds)
			return;

		m_bTaken = gains;
		m_fProgress = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountInside(notnull array<IEntity> soldiers)
	{
		int count;
		vector middle = m_Area.GetOrigin();
		float reach = m_Area.GetRadius() * m_Area.GetRadius();
		foreach (IEntity soldier : soldiers)
		{
			if (soldier && vector.DistanceSq(middle, soldier.GetOrigin()) <= reach && GEORGE_IM_Tools.IsAlive(soldier))
				count++;
		}

		return count;
	}
}

//! Three small hexagons in the corner that fill up while the platoon takes an objective, with room for one short line.
class GEORGE_IM_CaptureHud
{
	protected static const ResourceName LAYOUT = "{6B1F4C92D07A35E8}worlds/George/LovelyStroll/UI/IM_CaptureHud.layout";
	protected static const int COLOR_BACK = 0x80101418;
	protected static const int COLOR_EDGE = 0xB0E6E8EA;
	protected static const int COLOR_GAIN = 0xE04A90D9;
	protected static const int COLOR_LOSS = 0xE0D98A3A;
	protected static const int NOTE_MS = 7000;
	protected static const int BRIGHT_MS = 5000;
	protected static const int LAYOUT_MS = 200;
	protected static const float BRIGHT = 0.95;
	protected static const float DIM = 0.45;

	protected Widget m_wRoot;
	protected CanvasWidget m_wCanvas;
	protected ref array<ref CanvasWidgetCommand> m_aCommands = {};
	protected ref array<int> m_aPercent = {0, 0, 0};
	protected ref array<bool> m_aFalling = {false, false, false};
	protected string m_sNote;
	protected float m_fNoteUntil = -1;
	protected bool m_bDrawn;

	//------------------------------------------------------------------------------------------------
	void SetNote(string text)
	{
		m_sNote = text;
		m_fNoteUntil = GEORGE_IM_Tools.Now() + NOTE_MS * 0.001;
		ShowNote();
	}

	//------------------------------------------------------------------------------------------------
	//! False if there is no screen to draw on yet.
	bool Update(notnull array<int> percent, notnull array<string> names)
	{
		if (!m_wRoot && !Create(names))
			return false;

		bool changed = !m_bDrawn;
		foreach (int i, int value : percent)
		{
			if (i >= m_aPercent.Count() || value == m_aPercent[i])
				continue;

			m_aFalling[i] = value < m_aPercent[i];
			m_aPercent[i] = value;
			changed = true;
		}

		if (!changed)
			return true;

		Draw();
		Brighten(BRIGHT_MS);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Bright for a while, then faint again.
	protected void Brighten(int time)
	{
		m_wRoot.SetOpacity(BRIGHT);
		GetGame().GetCallqueue().Remove(Fade);
		GetGame().GetCallqueue().CallLater(Fade, time, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fade()
	{
		if (!m_wRoot)
			return;

		if (GEORGE_IM_Tools.Now() < m_fNoteUntil)
		{
			GetGame().GetCallqueue().CallLater(Fade, BRIGHT_MS, false);
			return;
		}

		m_wRoot.SetOpacity(DIM);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowNote()
	{
		TextWidget note;
		if (m_wRoot)
			note = TextWidget.Cast(m_wRoot.FindAnyWidget("Note"));

		float left = m_fNoteUntil - GEORGE_IM_Tools.Now();
		if (!note || left <= 0)
			return;

		note.SetText(m_sNote);
		note.SetVisible(true);
		GetGame().GetCallqueue().Remove(HideNote);
		GetGame().GetCallqueue().CallLater(HideNote, left * 1000, false);
		Brighten(left * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void HideNote()
	{
		if (!m_wRoot)
			return;

		Widget note = m_wRoot.FindAnyWidget("Note");
		if (note)
			note.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	void Close()
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(Fade);
			GetGame().GetCallqueue().Remove(HideNote);
			GetGame().GetCallqueue().Remove(Draw);
		}

		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();

		m_wRoot = null;
		m_wCanvas = null;
		m_bDrawn = false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Create(notnull array<string> names)
	{
		SCR_HUDManagerComponent hud = SCR_HUDManagerComponent.Cast(GetGame().GetHUDManager());
		if (!hud)
			return false;

		m_wRoot = hud.CreateLayout(LAYOUT, EHudLayers.MEDIUM);
		if (!m_wRoot)
			return false;

		m_wCanvas = CanvasWidget.Cast(m_wRoot.FindAnyWidget("Icons"));
		m_bDrawn = false;
		foreach (int i, string name : names)
		{
			TextWidget letter = TextWidget.Cast(m_wRoot.FindAnyWidget("Letter" + i.ToString()));
			if (letter && !name.IsEmpty())
				letter.SetText(name.Substring(0, 1));
		}

		// The layout has no size yet in its first frame.
		GetGame().GetCallqueue().CallLater(Draw, LAYOUT_MS, false);
		ShowNote();
		return m_wCanvas != null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Draw()
	{
		if (!m_wCanvas)
			return;

		float width, height;
		m_wCanvas.GetScreenSize(width, height);
		if (width <= 0 || height <= 0)
			return;

		m_aCommands.Clear();
		float step = width / m_aPercent.Count();
		float radius = height * 0.46;
		foreach (int i, int percent : m_aPercent)
		{
			array<float> outline = MakeHexagon(step * (i + 0.5), height * 0.5, radius);
			AddPolygon(outline, COLOR_BACK);
			if (percent > 0)
			{
				int color = COLOR_GAIN;
				if (m_aFalling[i])
					color = COLOR_LOSS;

				float level = height * 0.5 + radius - 2 * radius * percent / 100.0;
				AddPolygon(KeepBelow(outline, level), color);
			}

			LineDrawCommand edge = new LineDrawCommand();
			edge.m_iColor = COLOR_EDGE;
			edge.m_fWidth = Math.Max(1, height * 0.04);
			edge.m_bShouldEnclose = true;
			edge.m_Vertices = outline;
			m_aCommands.Insert(edge);
		}

		m_wCanvas.SetDrawCommands(m_aCommands);
		m_bDrawn = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPolygon(notnull array<float> vertices, int color)
	{
		if (vertices.Count() < 6)
			return;

		PolygonDrawCommand polygon = new PolygonDrawCommand();
		polygon.m_iColor = color;
		polygon.m_Vertices = vertices;
		m_aCommands.Insert(polygon);
	}

	//------------------------------------------------------------------------------------------------
	protected array<float> MakeHexagon(float x, float y, float radius)
	{
		array<float> vertices = {};
		for (int i = 0; i < 6; i++)
		{
			float angle = Math.PI / 6 + Math.PI / 3 * i;
			vertices.Insert(x + radius * Math.Cos(angle));
			vertices.Insert(y + radius * Math.Sin(angle));
		}

		return vertices;
	}

	//------------------------------------------------------------------------------------------------
	//! The part of a shape that lies below a line. The screen counts downward.
	protected array<float> KeepBelow(notnull array<float> shape, float level)
	{
		array<float> kept = {};
		int count = shape.Count() / 2;
		for (int i = 0; i < count; i++)
		{
			int next = i + 1;
			if (next == count)
				next = 0;

			float x = shape[2 * i];
			float y = shape[2 * i + 1];
			float nextX = shape[2 * next];
			float nextY = shape[2 * next + 1];
			if (y >= level)
			{
				kept.Insert(x);
				kept.Insert(y);
			}

			if ((y >= level) == (nextY >= level))
				continue;

			float share = (level - y) / (nextY - y);
			kept.Insert(x + (nextX - x) * share);
			kept.Insert(level);
		}

		return kept;
	}
}
