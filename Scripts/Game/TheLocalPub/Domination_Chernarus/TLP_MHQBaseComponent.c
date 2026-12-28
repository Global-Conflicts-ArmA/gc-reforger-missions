[ComponentEditorProps(category: "GameScripted/Domination")]
class TLP_MHQBaseComponentClass : ScriptComponentClass
{
}

//! Only availability replicates to the pole. The destination truck can be outside client streaming range.
class TLP_MHQBaseComponent : ScriptComponent
{
	protected TLP_MHQComponent m_First;
	protected TLP_MHQComponent m_Second;
	protected int m_iNextLanding;

	[RplProp()]
	protected int m_iAvailable;

	//------------------------------------------------------------------------------------------------
	bool Register(TLP_MHQComponent truck)
	{
		if (truck.m_iNumber == 1 && !m_First)
			m_First = truck;
		else if (truck.m_iNumber == 2 && !m_Second)
			m_Second = truck;
		else
			return false;
		Refresh();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Forget(TLP_MHQComponent truck)
	{
		if (m_First == truck)
			m_First = null;
		if (m_Second == truck)
			m_Second = null;
		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	void Refresh()
	{
		int available;
		if (m_First && m_First.IsDeployed())
			available += 1;
		if (m_Second && m_Second.IsDeployed())
			available += 2;
		if (available == m_iAvailable)
			return;
		m_iAvailable = available;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	bool Available(int number)
	{
		return (number == 1 || number == 2) && (m_iAvailable & number) != 0;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindLanding(vector centre, out vector landing)
	{
		BaseWorld world = GetGame().GetWorld();
		for (int i; i < 12; i++)
		{
			int index = (m_iNextLanding + i) % 12;
			float angle = index * Math.PI2 / 12;
			vector point = centre + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * 7;
			point[1] = world.GetSurfaceY(point[0], point[2]);
			if (!SCR_WorldTools.FindEmptyTerrainPosition(landing, point, 2, 1, 2))
				continue;
			if (!SCR_Global.IsPositionWithinTerrainBounds(landing) || ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, landing))
				continue;
			float distance = vector.DistanceXZ(landing, centre);
			if (distance < 5 || distance > 10 || Math.AbsFloat(landing[1] - centre[1]) > 3)
				continue;
			m_iNextLanding = (index + 1) % 12;
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void Travel(IEntity user, int number)
	{
		if (!Replication.IsServer() || !Available(number) || GetOwner() != GetGame().GetWorld().FindEntityByName("Base_FlagTP"))
			return;
		if (!TLP_MHQAction.CanUse(user) || vector.DistanceSq(user.GetOrigin(), GetOwner().GetOrigin()) > 12.25)
			return;
		TLP_MHQComponent truck = m_First;
		if (number == 2)
			truck = m_Second;
		if (!truck || !truck.IsDeployed() || !truck.IsParked())
			return;

		vector landing;
		if (!FindLanding(truck.GetOwner().GetOrigin(), landing))
		{
			PrintFormat("Domination | No safe arrival near MHQ %1", number, level: LogLevel.WARNING);
			return;
		}

		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(user.FindComponent(SCR_EditableEntityComponent));
		if (!editable)
			return;
		vector transform[4];
		user.GetWorldTransform(transform);
		transform[3] = landing;
		if (editable.GC_SetBoundaryTransform(transform))
			PrintFormat("Domination | MHQ %1 teleport dispatched to %2", number, landing);
	}
}
