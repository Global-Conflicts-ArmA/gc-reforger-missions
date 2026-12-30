//! Server checks and shared map constants. The round monitor excludes pending spawns, deaths and relocations.
class TLP_GunGameAO
{
	static const int SEGMENTS = 60; // Map outline only.
	static const int GRACE_SECONDS = 5;

	static bool Valid(TLP_GunGameArena arena)
	{
		return arena.m_vCenter != vector.Zero && arena.m_iRadius > 0;
	}

	//------------------------------------------------------------------------------------------------
	static bool Check(TLP_GunGameArena arena, TLP_GunGamePlayer player, IEntity actor, DamageManagerComponent damage, int now)
	{
		if (vector.DistanceXZ(actor.GetOrigin(), arena.m_vCenter) <= arena.m_iRadius)
		{
			if (!player.m_iOutsideUntil)
				return false;

			player.m_iOutsideUntil = 0;
			return true;
		}

		if (!player.m_iOutsideUntil)
		{
			player.m_iOutsideUntil = now + GRACE_SECONDS * 1000;
			return true;
		}

		if (now < player.m_iOutsideUntil)
			return false;

		// The death handler uses the original deadline to schedule the respawn.
		TLP_GunGameDamageManagerComponent.RemoveHeldWeapon(actor);
		damage.SetHealthScaled(0);
		return true;
	}
}

//! A local strip of the circle. No network entity, collision or terrain sampling.
class TLP_GunGameBoundaryWall
{
	protected static const float RANGE = 10;
	protected static const int STEPS = 32;
	protected static int s_iSerial;
	protected IEntity m_Surface;
	protected ref Resource m_Mesh;
	protected ref Material m_Material;
	protected float m_fElapsed;
	protected vector m_LastPosition;
	protected vector m_Center;
	protected int m_iRadius;
	protected bool m_bVisible;
	protected bool m_bFailed;

	//------------------------------------------------------------------------------------------------
	void Clear()
	{
		if (m_Surface)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Surface);

		m_Surface = null;
		m_Mesh = null;
		m_Material = null;
		m_bVisible = false;
		m_bFailed = false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Create(BaseWorld world, vector origin)
	{
		map<string, string> settings = new map<string, string>();
		settings.Set("Color", "1 0.063 0.063 1");
		settings.Set("Cull", "none");
		settings.Set("Sort", "translucent");
		settings.Set("BlendMode", "AlphaBlend");
		settings.Set("AlphaMul", "0.5");
		settings.Set("AlphaTest", "0.01");
		settings.Set("CastShadow", "0");
		settings.Set("ReceiveShadow", "0");
		settings.Set("DisablePrexposure", "1");
		settings.Set("AlbedoMap", "{930D6120C56C73C9}Assets/Editor/VirtualArea/VirtualArea_01.edds");
		s_iSerial++;
		m_Material = Material.Create("TLP_GunGameWall_" + s_iSerial.ToString(), "MatCommon", settings);
		if (!m_Material)
			return false;

		EntitySpawnParams spawn = new EntitySpawnParams();
		spawn.TransformMode = ETransformMode.WORLD;
		spawn.Transform[3] = origin;
		m_Surface = GetGame().SpawnEntity(GenericEntity, world, spawn);
		return m_Surface != null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Draw(vector eye, vector radial, float distance)
	{
		vector vertices[66];
		float uv[132];
		int triangles[192];
		vector tangent = Vector(-radial[2], 0, radial[0]);
		float radiusSq = m_iRadius * m_iRadius;
		for (int i = 0; i <= STEPS; i++)
		{
			// Sample along the tangent, solving for the exact circle at each column.
			float x = RANGE * (2.0 * i / STEPS - 1);
			vector offset = tangent * x + radial * (Math.Sqrt(radiusSq - x * x) - distance);
			float strength = Math.Max(0, 1 - offset.Length() / RANGE);
			int v = i * 2;
			vertices[v] = offset - vector.Up * 1.5;
			vertices[v + 1] = offset + vector.Up * 1.5;
			uv[v * 2] = 0.5;
			uv[v * 2 + 1] = 0.9 * strength * strength * (3 - 2 * strength);
			uv[v * 2 + 2] = 0.5;
			uv[v * 2 + 3] = 0;
			if (i == STEPS)
				break;

			int t = 6 * i;
			triangles[t] = v;
			triangles[t + 1] = v + 1;
			triangles[t + 2] = v + 2;
			triangles[t + 3] = v + 2;
			triangles[t + 4] = v + 1;
			triangles[t + 5] = v + 3;
		}

		string name;
		m_Material.GetName(name);
		string materials[1] = {name};
		int counts[1] = {66};
		int indices[1] = {192};
		Resource resource = MeshObject.Create(1, counts, indices, materials, 0);
		if (!resource || !resource.GetResource())
			return false;

		MeshObject mesh = resource.GetResource().ToMeshObject();
		if (!mesh)
			return false;

		mesh.UpdateVerts(0, vertices, uv);
		mesh.UpdateIndices(0, triangles);
		m_Surface.SetObject(mesh, "");
		m_Mesh = resource;
		m_Surface.SetOrigin(eye);
		m_Surface.Update();
		m_Surface.SetFlags(EntityFlags.VISIBLE);
		m_LastPosition = eye;
		m_bVisible = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Update(float dt, IEntity actor, bool live, vector center, int radius)
	{
		if (center != m_Center || radius != m_iRadius)
		{
			Clear();
			m_Center = center;
			m_iRadius = radius;
		}

		if (!live || !actor || radius <= RANGE || !SCR_AIDamageHandling.IsAlive(actor) || SCR_EditorManagerEntity.IsOpenedInstance(false))
		{
			if (m_Surface)
				Clear();
			return;
		}

		m_fElapsed += dt;
		if (m_bFailed || m_fElapsed < 0.033)
			return;

		m_fElapsed = 0;
		vector eye = actor.GetOrigin();
		vector radial = eye - center;
		radial[1] = 0;
		float distance = radial.Length();
		if (Math.AbsFloat(distance - radius) >= RANGE)
		{
			if (m_bVisible && m_Surface)
				m_Surface.ClearFlags(EntityFlags.VISIBLE);
			m_bVisible = false;
			return;
		}

		BaseWorld world = actor.GetWorld();
		vector camera[4];
		world.GetCurrentCamera(camera);
		eye[1] = camera[3][1];
		if (m_bVisible && vector.DistanceSq(eye, m_LastPosition) < 0.0025)
			return;

		if ((!m_Surface && !Create(world, eye)) || !Draw(eye, radial / distance, distance))
		{
			Clear();
			m_bFailed = true;
			Print("Gun Game boundary mesh unavailable", LogLevel.ERROR);
		}
	}
}
