//! Living war: the war inside a running mission, where the ground can be looked at.
class WADE_LW_GameWar : WADE_LW_War
{
	protected static const float MAX_CLIMB = 0.7; // Rise per meter on the way to a cache
	protected static const float MAX_SLOPE = 2.5; // Meters of height difference within 8 m of a cache
	protected static const float STRIDE = 20;

	//------------------------------------------------------------------------------------------------
	override protected bool IsGoodGround(WADE_LW_Place parent, float x, float z)
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return true;

		float ground = world.GetSurfaceY(x, z);
		if (ground <= world.GetOceanBaseHeight() + 1)
			return false;

		for (int i = 0; i < 4; i++)
		{
			float angle = i * Math.PI2 / 4;
			if (Math.AbsFloat(world.GetSurfaceY(x + Math.Sin(angle) * 8, z + Math.Cos(angle) * 8) - ground) > MAX_SLOPE)
				return false;
		}

		float length = Distance(parent.m_fX, parent.m_fZ, x, z);
		float last = world.GetSurfaceY(parent.m_fX, parent.m_fZ);
		for (float along = STRIDE; along < length; along += STRIDE)
		{
			float share = along / length;
			float height = world.GetSurfaceY(parent.m_fX + (x - parent.m_fX) * share, parent.m_fZ + (z - parent.m_fZ) * share);
			if (Math.AbsFloat(height - last) > MAX_CLIMB * STRIDE)
				return false;

			last = height;
		}

		return true;
	}
}
