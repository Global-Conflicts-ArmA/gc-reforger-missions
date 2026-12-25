//! Insurgency: draws intel on everyone's map. A circle is where to look, the icon in its middle says for what.
class WADE_INS_Map
{
	static const int HOSTILE = 0xC0E60000; // Fill of a red square
	static const int LIBERATED = 0xC000B400; // Fill of a green square
	static const int CACHE = 0xFFB04A00;
	static const int BOMB = 0xFF9A8200;
	static const int SITUATION = 0xFF031DA1;
	static const int STRONGHOLD = 0xFF930303;
	static const int CLEAR = 0xFF0A5A0A;

	protected static const ResourceName ICONS = "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset";
	protected static const ResourceName ICONS_GLOW = "{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset";
	protected static const float ICON_SIZE = 90; // World meters
	protected static const float ICON_PIXELS = 26; // Never drawn smaller
	protected static const int CORNERS = 24;
	static const int FAINT = 0x24000000; // Intel circles, the map stays readable below them

	//! Empty shapes placed in the world, and what each one shows at the moment.
	protected ref array<GC_MapShapeComponent> m_aShapes = {};
	protected ref array<string> m_aNames = {};

	//------------------------------------------------------------------------------------------------
	//! Finds INS_Area_1, INS_Area_2 and so on.
	void FindShapes()
	{
		for (int i = 1; i <= 40; i++)
		{
			GC_MapShapeComponent shape = FindShape("INS_Area_" + i);
			if (!shape)
				break;

			m_aShapes.Insert(shape);
			m_aNames.Insert("");
		}
	}

	//------------------------------------------------------------------------------------------------
	static GC_MapShapeComponent FindShape(string name)
	{
		IEntity entity = GetGame().GetWorld().FindEntityByName(name);
		if (!entity)
			return null;

		return GC_MapShapeComponent.Cast(entity.FindComponent(GC_MapShapeComponent));
	}

	//------------------------------------------------------------------------------------------------
	void Mark(string name, string icon, int color, vector place, string text)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager)
			manager.SetBriefingMarker(name, ICONS, ICONS_GLOW, icon, place, 0, true, ICON_SIZE, ICON_PIXELS, text, null, SCR_EGameModeState.GAME, false, true, color);
	}

	//------------------------------------------------------------------------------------------------
	void Unmark(string name)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager)
			manager.RemoveBriefingMarker(name);
	}

	//------------------------------------------------------------------------------------------------
	//! Draws a circle, or changes the one of the same name.
	void Circle(string name, vector center, float radius, int color)
	{
		int index = m_aNames.Find(name);
		if (index < 0)
			index = m_aNames.Find("");

		if (index < 0)
		{
			PrintFormat("WADE_INS | No free map shape for %1", name, level: LogLevel.WARNING);
			return;
		}

		array<vector> corners = {};
		for (int i = 0; i < CORNERS; i++)
		{
			float angle = i * Math.PI2 / CORNERS;
			corners.Insert(center + Vector(Math.Cos(angle) * radius, 0, Math.Sin(angle) * radius));
		}

		m_aNames[index] = name;
		GC_MapShapeComponent shape = m_aShapes[index];
		shape.SetPolygon(corners);
		shape.SetStyle(color, 3, false, true, Fade(color, FAINT));
		shape.SetEnabled(true);
	}

	//------------------------------------------------------------------------------------------------
	void RemoveCircle(string name)
	{
		int index = m_aNames.Find(name);
		if (index < 0)
			return;

		m_aNames[index] = "";
		GC_MapShapeComponent shape = m_aShapes[index];
		shape.SetEnabled(false);
	}

	//------------------------------------------------------------------------------------------------
	static int Fade(int color, int strength)
	{
		return (color & 0x00FFFFFF) | strength;
	}
}
