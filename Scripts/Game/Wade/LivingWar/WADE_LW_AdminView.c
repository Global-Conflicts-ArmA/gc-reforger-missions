//! Living war: draws the whole war on an admin's map: who holds each place, every group with its job and its goal, and
//! the latest events.
class WADE_LW_AdminView
{
	//! GC Lobby's own see-through layer for drawing on a map.
	protected static const ResourceName LAYOUT = "{8F470B543A20D950}UI/layouts/Mission/Lobby_AOMap.layout";
	protected static const string CANVAS = "AOMapCanvas";
	//! The canvas shows colors much lighter than their numbers say, so these are darker than they look.
	protected static const int ARMY = 0xFF031DA1;
	protected static const int INSURGENT = 0xFF930303;
	protected static const int NOBODY = 0xFF282828;
	protected static const int INK = 0xFF000000;
	protected static const int PAPER = 0xC8FFFFFF;
	protected static const int FIGHT = 0xFFFF6F00;
	protected static const int CORNERS = 20;
	protected static const float TEXT = 15;
	protected static const float ROW = 17;
	protected static const float LETTER = 0.606; // Width of a letter, as a share of the text size

	protected ref WADE_LW_War m_War;
	protected Widget m_wRoot;
	protected CanvasWidget m_wCanvas;
	protected ref array<ref CanvasWidgetCommand> m_aCommands = {};
	protected float m_fOriginX;
	protected float m_fOriginZ;
	protected float m_fZoom;
	protected float m_fScale;

	//------------------------------------------------------------------------------------------------
	void WADE_LW_AdminView()
	{
		SCR_MapEntity.GetOnMapOpen().Insert(OnMapOpen);
		SCR_MapEntity.GetOnMapClose().Insert(OnMapClose);
		SCR_MapEntity.GetOnMapPan().Insert(OnMapPan);
		SCR_MapEntity.GetOnMapZoom().Insert(OnMapZoom);
	}

	//------------------------------------------------------------------------------------------------
	void ~WADE_LW_AdminView()
	{
		SCR_MapEntity.GetOnMapOpen().Remove(OnMapOpen);
		SCR_MapEntity.GetOnMapClose().Remove(OnMapClose);
		SCR_MapEntity.GetOnMapPan().Remove(OnMapPan);
		SCR_MapEntity.GetOnMapZoom().Remove(OnMapZoom);
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Draw);

		RemoveLayer();
	}

	//------------------------------------------------------------------------------------------------
	void Show(WADE_LW_War war)
	{
		m_War = war;
		Draw();
	}

	//------------------------------------------------------------------------------------------------
	void Hide()
	{
		m_War = null;
		RemoveLayer();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMapOpen(MapConfiguration config)
	{
		GetGame().GetCallqueue().CallLater(Draw, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMapClose(MapConfiguration config)
	{
		RemoveLayer();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMapPan(float x, float y, bool adjusted)
	{
		Draw();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMapZoom(float zoom)
	{
		Draw();
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveLayer()
	{
		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();

		m_wRoot = null;
		m_wCanvas = null;
		m_aCommands.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected bool MakeLayer(SCR_MapEntity mapEntity)
	{
		if (m_wCanvas)
			return true;

		RemoveLayer();
		Widget frame = mapEntity.GetMapWidget().GetParent();
		if (!frame)
			return false;

		m_wRoot = GetGame().GetWorkspace().CreateWidgets(LAYOUT, frame);
		if (!m_wRoot)
			return false;

		m_wRoot.SetZOrder(5);
		m_wCanvas = CanvasWidget.Cast(m_wRoot.FindAnyWidget(CANVAS));
		return m_wCanvas != null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Draw()
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!m_War || !mapEntity || !mapEntity.IsOpen() || !mapEntity.GetMapWidget() || !MakeLayer(mapEntity))
			return;

		float originX;
		float originZ;
		mapEntity.ScreenToWorld(0, 0, originX, originZ);
		m_fOriginX = originX;
		m_fOriginZ = originZ;
		m_fZoom = mapEntity.GetCurrentZoom();
		m_fScale = GetGame().GetWorkspace().DPIScale(1);
		m_aCommands.Clear();
		DrawLegs();
		DrawGoals();
		DrawPlaces();
		DrawGroups();
		DrawReport();
		m_wCanvas.SetDrawCommands(m_aCommands);
	}

	//------------------------------------------------------------------------------------------------
	//! Drawing tools, in map meters unless a name says pixels
	//------------------------------------------------------------------------------------------------
	protected float GetPixelX(float x)
	{
		return (x - m_fOriginX) * m_fZoom;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetPixelY(float z)
	{
		return (m_fOriginZ - z) * m_fZoom;
	}

	//------------------------------------------------------------------------------------------------
	protected static int GetColor(int side)
	{
		if (side == WADE_LW_ESide.ARMY)
			return ARMY;

		if (side == WADE_LW_ESide.INSURGENT)
			return INSURGENT;

		return NOBODY;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddLine(array<float> pixels, float width, int color, bool closed)
	{
		LineDrawCommand line = new LineDrawCommand();
		line.m_Vertices = pixels;
		line.m_fWidth = width * m_fScale;
		line.m_iColor = color;
		line.m_fOutlineWidth = 0;
		line.m_bShouldEnclose = closed;
		m_aCommands.Insert(line);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddShape(array<float> pixels, int color)
	{
		PolygonDrawCommand shape = new PolygonDrawCommand();
		shape.m_Vertices = pixels;
		shape.m_iColor = color;
		m_aCommands.Insert(shape);
	}

	//------------------------------------------------------------------------------------------------
	protected array<float> GetCircle(float pixelX, float pixelY, float radius, int corners)
	{
		array<float> pixels = {};
		for (int i = 0; i < corners; i++)
		{
			float angle = i * Math.PI2 / corners;
			pixels.Insert(pixelX + Math.Sin(angle) * radius * m_fScale);
			pixels.Insert(pixelY + Math.Cos(angle) * radius * m_fScale);
		}

		return pixels;
	}

	//------------------------------------------------------------------------------------------------
	//! Text on a light strip, so it can be read on any part of the map.
	protected void AddText(string text, float pixelX, float pixelY, int color)
	{
		AddStrip(pixelX, pixelY, text.Length(), 1);
		AddPlainText(text, pixelX, pixelY, color);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddStrip(float pixelX, float pixelY, int letters, int rows)
	{
		float edge = 2 * m_fScale;
		float right = pixelX + letters * LETTER * TEXT * m_fScale + edge;
		float bottom = pixelY + rows * ROW * m_fScale;
		array<float> pixels = {pixelX - edge, pixelY, right, pixelY, right, bottom, pixelX - edge, bottom};
		AddShape(pixels, PAPER);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPlainText(string text, float pixelX, float pixelY, int color)
	{
		TextDrawCommand command = new TextDrawCommand();
		command.m_sText = text;
		command.m_Position = Vector(pixelX, pixelY, 0);
		command.m_iColor = color;
		command.m_fSize = TEXT * m_fScale;
		m_aCommands.Insert(command);
	}

	//------------------------------------------------------------------------------------------------
	//! Contents
	//------------------------------------------------------------------------------------------------
	protected void DrawLegs()
	{
		foreach (WADE_LW_Leg leg : m_War.m_aLegs)
		{
			if (!m_War.m_aPlaces[leg.m_iTo].m_bStanding)
				continue;

			array<float> pixels = {};
			int count = leg.m_aX.Count();
			for (int i = 0; i < count; i++)
			{
				pixels.Insert(GetPixelX(leg.m_aX[i]));
				pixels.Insert(GetPixelY(leg.m_aZ[i]));
			}

			AddLine(pixels, 2, 0xFF202020, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawGoals()
	{
		foreach (WADE_LW_Group group : m_War.m_aGroups)
		{
			if (!group.IsAlive() || !group.IsMoving())
				continue;

			float x;
			float z;
			if (group.m_iStopLeg >= 0)
			{
				x = m_War.m_aLegs[group.m_iStopLeg].GetX(group.m_fStopAlong);
				z = m_War.m_aLegs[group.m_iStopLeg].GetZ(group.m_fStopAlong);
			}
			else
			{
				x = m_War.m_aPlaces[group.m_iGoal].m_fX;
				z = m_War.m_aPlaces[group.m_iGoal].m_fZ;
			}

			array<float> pixels = {GetPixelX(group.m_fX), GetPixelY(group.m_fZ), GetPixelX(x), GetPixelY(z)};
			AddLine(pixels, 2, (GetColor(group.m_iSide) & 0x00FFFFFF) | 0xB0000000, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawPlaces()
	{
		foreach (WADE_LW_Place place : m_War.m_aPlaces)
		{
			if (place.m_iKind == WADE_LW_EPlace.JUNCTION || !place.m_bStanding)
				continue;

			float pixelX = GetPixelX(place.m_fX);
			float pixelY = GetPixelY(place.m_fZ);
			float radius = 16;
			if (place.m_iKind == WADE_LW_EPlace.CACHE)
				radius = 9;

			AddLine(GetCircle(pixelX, pixelY, radius, CORNERS), 4, GetColor(place.m_iHolder), true);
			int stock = place.m_fStock;
			AddText(place.m_sName + " (" + stock.ToString() + ")", pixelX - radius * m_fScale, pixelY - (radius + ROW + 4) * m_fScale, INK);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Groups at the same spot are listed below each other.
	protected void DrawGroups()
	{
		array<string> spots = {};
		foreach (WADE_LW_Group group : m_War.m_aGroups)
		{
			if (!group.IsAlive())
				continue;

			string spot = "place " + group.m_iPlace.ToString();
			if (group.m_iLeg >= 0)
				spot = "group " + group.m_iId.ToString();

			int row = 0;
			foreach (string other : spots)
			{
				if (other == spot)
					row += 1;
			}

			spots.Insert(spot);
			float pixelX = GetPixelX(group.m_fX);
			float pixelY = GetPixelY(group.m_fZ) + row * ROW * m_fScale;
			int corners = 4;
			if (group.m_iSide == WADE_LW_ESide.ARMY)
				corners = 12;

			if (group.m_iContacts > 0)
				AddShape(GetCircle(pixelX, pixelY, 10, 8), FIGHT);

			if (group.m_bAwake)
				AddLine(GetCircle(pixelX, pixelY, 11, 12), 2, INK, true);

			AddShape(GetCircle(pixelX, pixelY, 7, corners), GetColor(group.m_iSide));
			string text = group.m_iMen.ToString() + " " + GetJob(group);
			AddText(text, pixelX + 11 * m_fScale, pixelY - TEXT * 0.6 * m_fScale, GetColor(group.m_iSide));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetJob(WADE_LW_Group group)
	{
		if (group.m_iContacts > 0)
			return "fighting";

		switch (group.m_iJob)
		{
			case WADE_LW_EJob.PATROL:
				return "patrol";
			case WADE_LW_EJob.AMBUSH:
				return "ambush";
			case WADE_LW_EJob.RESUPPLY:
				return "resupply";
			case WADE_LW_EJob.ATTACK:
				return "attack";
			case WADE_LW_EJob.DEFEND:
				return "defend";
			case WADE_LW_EJob.RETREAT:
				return "retreat";
			case WADE_LW_EJob.REST:
				return "rest";
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawReport()
	{
		array<string> rows = {};
		rows.Insert("Start " + m_War.m_iSession.ToString() + ", " + m_War.GetClock());
		rows.Insert(GetSummary("Takistan Army", WADE_LW_ESide.ARMY));
		rows.Insert(GetSummary("Insurgents", WADE_LW_ESide.INSURGENT) + ", caches " + m_War.CountCaches().ToString());
		rows.Insert("Fights so far: " + m_War.m_iFights.ToString());
		rows.Insert("Groups with real soldiers (ring): " + CountAwake().ToString());
		foreach (string entry : m_War.m_aLog)
		{
			rows.Insert(entry);
		}

		float width;
		float height;
		m_wCanvas.GetScreenSize(width, height);
		float top = height * 0.12;
		int longest;
		foreach (string row : rows)
		{
			longest = Math.Max(longest, row.Length());
		}

		AddStrip(width * 0.03, top, longest, rows.Count());
		foreach (int index, string row : rows)
		{
			AddPlainText(row, width * 0.03, top + index * ROW * m_fScale, INK);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountAwake()
	{
		int awake = 0;
		foreach (WADE_LW_Group group : m_War.m_aGroups)
		{
			if (group.m_bAwake)
				awake += 1;
		}

		return awake;
	}

	//------------------------------------------------------------------------------------------------
	protected string GetSummary(string name, int side)
	{
		int pool = m_War.m_aPool[side];
		return string.Format("%1: ground %2, men %3, replacements %4, lost %5", name, m_War.GetGround(side), m_War.CountMen(side), pool, m_War.m_aLost[side]);
	}
}
