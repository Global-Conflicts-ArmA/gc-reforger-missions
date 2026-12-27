class TLP_GunGameRoads
{
	//! Only send nearby segments, in half-metre offsets from the arena centre.
	static string Collect(vector center, int radius)
	{
		SCR_AIWorld world = SCR_AIWorld.Cast(GetGame().GetAIWorld());
		if (!world || !world.GetRoadNetworkManager())
			return "";

		float span = radius * 1.125 + 10;
		vector extent = Vector(span, 500, span);
		array<BaseRoad> roads = {};
		world.GetRoadNetworkManager().GetRoadsInAABB(center - extent, center + extent, roads);
		array<vector> path = {};
		array<string> lines = {};
		foreach (BaseRoad road : roads)
		{
			if (!road || road.GetWidth() < 1.5)
				continue;

			path.Clear();
			road.GetPoints(path);
			string line;
			for (int i = 1; i < path.Count(); i++)
			{
				vector a = path[i - 1] - center;
				vector b = path[i] - center;
				if (Math.Min(a[0], b[0]) > span || Math.Max(a[0], b[0]) < -span ||
					Math.Min(a[2], b[2]) > span || Math.Max(a[2], b[2]) < -span)
				{
					if (!line.IsEmpty())
						lines.Insert(line);
					line = "";
					continue;
				}

				if (line.IsEmpty())
					line = string.Format("%1,%2,%3", Math.Round(road.GetWidth() * 2), Math.Round(a[0] * 2), Math.Round(a[2] * 2));

				line += string.Format(",%1,%2", Math.Round(b[0] * 2), Math.Round(b[2] * 2));
			}

			if (!line.IsEmpty())
				lines.Insert(line);
		}

		return string.Join(";", lines, true);
	}
}

//! Each view owns its draw commands. Both use the same AO geometry in screen pixels.
class TLP_GunGameOverlay
{
	protected ref LineDrawCommand m_Ring = new LineDrawCommand();
	protected ref TriMeshDrawCommand m_Shade = new TriMeshDrawCommand();

	void TLP_GunGameOverlay(float thickness, int lineColor, int shadeColor)
	{
		m_Ring.m_Vertices = {};
		m_Ring.m_bShouldEnclose = true;
		m_Ring.m_fWidth = thickness;
		m_Ring.m_iColor = lineColor;
		m_Shade.m_Vertices = {};
		m_Shade.m_Indices = {};
		m_Shade.m_iColor = shadeColor;
	}

	//------------------------------------------------------------------------------------------------
	void Build(CanvasWidget canvas, vector center, float radiusMetres, float scale, float width, float height)
	{
		m_Ring.m_Vertices.Clear();
		canvas.TessellateCircle(center, radiusMetres * scale, TLP_GunGameAO.SEGMENTS, m_Ring.m_Vertices);
		GC_MapShapeOutsideFill.Build(m_Ring.m_Vertices, width, height, m_Shade);
	}

	//------------------------------------------------------------------------------------------------
	void Append(array<ref CanvasWidgetCommand> commands)
	{
		commands.Insert(m_Shade);
		commands.Insert(m_Ring);
	}
}

class TLP_GunGameMap
{
	protected Widget m_Root;
	protected CanvasWidget m_Canvas;
	protected ref TLP_GunGameOverlay m_Overlay = new TLP_GunGameOverlay(3, 0xFFF2F2EF, 0xC0000000);
	protected ref array<ref CanvasWidgetCommand> m_aDraw = {};
	protected vector m_vCenter;
	protected int m_iRadius;
	protected vector m_vView;
	protected float m_fWidth;
	protected float m_fHeight;

	//------------------------------------------------------------------------------------------------
	void Close()
	{
		if (m_Root)
			m_Root.RemoveFromHierarchy();

		m_Root = null;
		m_Canvas = null;
		m_fWidth = 0;
		m_vCenter = vector.Zero;
		m_aDraw.Clear();
	}

	//------------------------------------------------------------------------------------------------
	void Update(vector center, int radius)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !mapEntity.IsOpen() || !mapEntity.GetMapWidget() || center == vector.Zero)
		{
			if (m_Root)
				Close();

			return;
		}

		Widget parent = mapEntity.GetMapWidget().GetParent();
		if (!parent)
			return;

		if (!m_Root || m_Root.GetParent() != parent)
		{
			Close();
			m_Root = GetGame().GetWorkspace().CreateWidgets("{8F470B543A20D950}UI/layouts/Mission/Lobby_AOMap.layout", parent);
			if (!m_Root)
				return;

			m_Canvas = CanvasWidget.Cast(m_Root.FindAnyWidget("AOMapCanvas"));
			m_Overlay.Append(m_aDraw);
		}

		if (!m_Canvas)
			return;

		float width, height, x, z;
		m_Canvas.GetScreenSize(width, height);
		if (width <= 0 || height <= 0)
			return;

		if (m_vCenter != center || m_iRadius != radius)
		{
			m_vCenter = center;
			m_iRadius = radius;
			m_fWidth = 0;
			float fit = Math.Clamp(Math.Min(width, height) / (radius * 2.6), mapEntity.GetMinZoom(), mapEntity.GetMaxZoom());
			mapEntity.ZoomPanSmooth(fit, center[0], center[2], 0.25);
		}

		mapEntity.ScreenToWorld(0, 0, x, z);
		float zoom = mapEntity.GetCurrentZoom();
		vector view = Vector(x, zoom, z);
		if (m_vView == view && width == m_fWidth && height == m_fHeight)
			return;

		m_vView = view;
		m_fWidth = width;
		m_fHeight = height;
		vector screenCenter = Vector((center[0] - x) * zoom, (z - center[2]) * zoom, 0);
		m_Overlay.Build(m_Canvas, screenCenter, radius, zoom, width, height);
		m_Canvas.SetDrawCommands(m_aDraw);
	}
}

class TLP_GunGameRadar
{
	// The radar only needs layer zero. Opening the GM map initialises its own layers.
	protected void DrawArena(SCR_MapEntity source, CanvasWidget terrain, vector center, float scale, vector pan, int radius)
	{
		if (source.IsOpen())
			return;

		SCR_MapConfig config = SCR_MapConfig.Cast(LoadDefaults("{1B8AC767E06A0ACD}Configs/Map/MapFullscreen.conf"));
		if (!config)
			return;

		SCR_MapLayersBase layers = config.m_LayersConfig;
		SCR_MapPropsBase props = config.m_MapPropsConfig;
		SCR_MapDescriptorDefaults icons = config.m_DescriptorDefaultsConfig;
		if (!layers)
			layers = SCR_MapLayersBase.Cast(LoadDefaults(SCR_MapConstants.CFG_LAYERS_DEFAULT));
		if (!props)
			props = SCR_MapPropsBase.Cast(LoadDefaults(SCR_MapConstants.CFG_PROPS_DEFAULT));
		if (!icons)
			icons = SCR_MapDescriptorDefaults.Cast(LoadDefaults(SCR_MapConstants.CFG_DESCTYPES_DEFAULT));
		if (!layers || layers.m_aLayers.IsEmpty() || !props || !icons)
			return;

		source.InitializeLayers(1);
		MapLayer layer = source.GetLayer(0);
		if (!layer)
			return;

		layers.m_aLayers[0].SetLayerProps(layer);
		foreach (SCR_MapPropsConfig defaults : props.m_aMapPropConfigs)
			defaults.SetDefaults(layer);

		array<int> mapping = {};
		for (int i = 0; i < EMapDescriptorType.MDT_COUNT; i++)
			mapping.Insert(-1);

		foreach (SCR_DescriptorDefaultsBase icon : icons.m_aDescriptorDefaults)
		{
			mapping[icon.m_iDescriptorType] = icon.m_iImageSetIndex;
			if (icon.m_bUseFactionColors)
			{
				foreach (SCR_FactionColorDefaults faction : icons.m_aFactionColors)
				{
					MapDescriptorProps coloured = layer.GetPropsFor(faction.m_iFaction, icon.m_iDescriptorType);
					if (coloured)
					{
						icon.SetDefaults(coloured);
						faction.SetColors(coloured);
					}
				}
				continue;
			}

			MapDescriptorProps neutral = layer.GetPropsFor(EFactionMapID.UNKNOWN, icon.m_iDescriptorType);
			if (neutral)
			{
				icon.SetDefaults(neutral);
				icon.SetColors(neutral);
			}
		}

		source.SetImagesetMapping(mapping);
		source.SetLayer(0);
		source.EnableGrid(false);
		source.EnableOverlay(false);
		source.EnableVisualisation(true);
		source.ZoomChange(scale / Math.Max(terrain.PixelPerUnit(), 0.0001));
		source.PosChange(pan[0], pan[1]);
		float halfSpan = radius * 1.125;
		vector extent = Vector(halfSpan, 0, halfSpan);
		source.SetFrame(center - extent, center + extent);
	}

	//------------------------------------------------------------------------------------------------
	protected Managed LoadDefaults(ResourceName path)
	{
		Resource resource = BaseContainerTools.LoadContainer(path);
		if (!resource || !resource.IsValid())
			return null;

		return BaseContainerTools.CreateInstanceFromContainer(resource.GetResource().ToBaseContainer());
	}

	protected ref TLP_GunGameOverlay m_Overlay = new TLP_GunGameOverlay(1.5, 0xEEFFFFFF, 0x8A101518);
	protected float m_fHeight;
	protected ref array<ref CanvasWidgetCommand> m_Draw = {};
	protected float m_fWidth;
	protected vector m_vCenter;
	protected int m_iRadius;
	protected string m_sPoints;
	protected string m_sRoadData;
	protected int m_iViewer;

	protected ref array<ref CanvasWidgetCommand> m_Roads = {};

	//------------------------------------------------------------------------------------------------
	// The map renders its symbols into the terrain. Leave their footprints clear
	// when drawing roads over it. Work in screen pixels at the current zoom.
	protected bool UnderSymbol(vector point, array<vector> symbols, float clearance)
	{
		foreach (vector symbol : symbols)
		{
			if (vector.DistanceSq(point, symbol) < clearance * clearance)
				return true;
		}

		return false;
	}

	protected void BuildRoads(string data, vector mid, float scale, SCR_MapEntity source, vector center, int radius)
	{
		m_Roads.Clear();
		array<MapItem> items = {};
		source.GetInsideCircle(items, center, radius * 1.6 + 15);
		array<vector> symbols = {};
		foreach (MapItem item : items)
		{
			if (!item || !item.Entity())
				continue;

			vector delta = item.Entity().GetOrigin() - center;
			symbols.Insert(mid + Vector(delta[0], -delta[2], 0) * scale);
		}

		array<string> lines = {};
		data.Split(";", lines, false);
		array<ref LineDrawCommand> surfaces = {};
		foreach (string line : lines)
		{
			array<string> coords = {};
			line.Split(",", coords, false);
			if (coords.Count() < 5)
				continue;

			float width = coords[0].ToInt() * 0.5;
			float stroke = Math.Max(2, width * scale);
			float clearance = mid[0] * 0.105 + stroke * 0.5;
			array<float> vertices = {};
			vector a = mid + Vector(coords[1].ToInt(), -coords[2].ToInt(), 0) * scale * 0.5;
			for (int i = 3; i + 1 < coords.Count(); i += 2)
			{
				vector b = mid + Vector(coords[i].ToInt(), -coords[i + 1].ToInt(), 0) * scale * 0.5;
				int steps = Math.Clamp(Math.Ceil(vector.Distance(a, b) / 2), 1, 2048);
				for (int j = 0; j <= steps; j++)
				{
					vector point = a + (b - a) * (j * 1.0 / steps);
					if (UnderSymbol(point, symbols, clearance))
					{
						if (!vertices.IsEmpty())
						{
							AddStrip(vertices, surfaces, width, stroke);
							vertices = {};
						}
						continue;
					}

					if (vertices.IsEmpty() || j == steps || UnderSymbol(point + (b - a) * (1.0 / steps), symbols, clearance))
					{
						vertices.Insert(point[0]);
						vertices.Insert(point[1]);
					}
				}
				a = b;
			}
			AddStrip(vertices, surfaces, width, stroke);
		}

		foreach (LineDrawCommand fill : surfaces)
			m_Roads.Insert(fill);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddStrip(array<float> vertices, array<ref LineDrawCommand> surfaces, float width, float stroke)
	{
		if (vertices.Count() < 4)
			return;

		LineDrawCommand surface = new LineDrawCommand();
		surface.m_Vertices = vertices;
		LineDrawCommand edge = new LineDrawCommand();
		edge.m_Vertices = vertices;
		surface.m_fWidth = stroke;
		surface.m_iColor = 0xEBFFBD3D;
		if (width < 4)
			surface.m_iColor = 0xE6CC9660;
		edge.m_fWidth = surface.m_fWidth + 1.5;
		edge.m_iColor = 0xEC413928;
		m_Roads.Insert(edge);
		surfaces.Insert(surface);
	}

	protected void Dot(CanvasWidget canvas, vector pos, float radius, int color)
	{
		PolygonDrawCommand dot = new PolygonDrawCommand();
		dot.m_iColor = color;
		dot.m_Vertices = {};
		canvas.TessellateCircle(pos, radius, 16, dot.m_Vertices);
		m_Draw.Insert(dot);
	}

	void Update(Widget root, vector center, string points, string roads, int radiusMetres)
	{
		SCR_MapEntity sourceMap = SCR_MapEntity.GetMapInstance();
		Widget frame = root.FindAnyWidget("Radar");
		if (!frame || !sourceMap)
			return;

		int viewer = GetGame().GetPlayerController().GetPlayerId();
		frame.SetVisible(!sourceMap.IsOpen() && center != vector.Zero);
		if (!frame.IsVisible())
		{
			m_fWidth = 0;
			return;
		}

		CanvasWidget canvas = CanvasWidget.Cast(frame.FindAnyWidget("Contacts"));
		CanvasWidget terrain = CanvasWidget.Cast(frame.FindAnyWidget("Terrain"));
		if (!canvas || !terrain)
			return;

		float w, h;
		canvas.GetScreenSize(w, h);
		bool viewChanged = m_fWidth != w || m_fHeight != h || m_vCenter != center || m_iRadius != radiusMetres;
		if (w <= 0 || h <= 0 || (!viewChanged && roads == m_sRoadData && points == m_sPoints && viewer == m_iViewer))
			return;

		float scale = w / (radiusMetres * 2.25);
		vector mid = Vector(w / 2, h / 2, 0);
		if (viewChanged)
		{
			terrain.SetSizeInUnits(Vector(sourceMap.GetMapSizeX(), sourceMap.GetMapSizeY(), 0));
			vector offset = sourceMap.Offset();
			vector pan = mid - Vector(center[0] - offset[0], sourceMap.GetMapSizeY() - center[2] + offset[2], 0) * scale;
			DrawArena(sourceMap, terrain, center, scale, pan, radiusMetres);
			m_Overlay.Build(canvas, mid, radiusMetres, scale, w, h);
			m_fHeight = h;
		}
		if (viewChanged || m_sRoadData != roads)
		{
			m_sRoadData = roads;
			BuildRoads(roads, mid, scale, sourceMap, center, radiusMetres);
		}

		m_fWidth = w;
		m_vCenter = center;
		m_iRadius = radiusMetres;
		m_sPoints = points;
		m_iViewer = viewer;
		m_Draw.Clear();
		foreach (CanvasWidgetCommand line : m_Roads)
			m_Draw.Insert(line);

		m_Overlay.Append(m_Draw);
		array<string> coords = {};
		points.Split(",", coords, false);
		float radius = Math.Max(2.8, w * 0.017);
		vector localPos;
		bool localVisible;
		for (int i; i + 2 < coords.Count(); i += 3)
		{
			vector pos = mid + Vector(coords[i].ToInt() - center[0], center[2] - coords[i + 1].ToInt(), 0) * scale;
			pos[0] = Math.Clamp(pos[0], radius + 1, w - radius - 1);
			pos[1] = Math.Clamp(pos[1], radius + 1, h - radius - 1);
			if (coords[i + 2].ToInt() == viewer)
			{
				localVisible = true;
				localPos = pos;
				continue;
			}

			Dot(canvas, pos, radius + 1, 0xDD380909);
			Dot(canvas, pos, radius, 0xFFFF2929);
		}
		if (localVisible)
		{
			Faction blue = GetGame().GetFactionManager().GetFactionByKey("US");
			int color = 0xFF0080FF;
			if (blue)
				color = blue.GetFactionColor().PackToInt();

			Dot(canvas, localPos, radius + 1, 0xFF082343);
			Dot(canvas, localPos, radius, color);
		}
		canvas.SetDrawCommands(m_Draw);
	}
}
