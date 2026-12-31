//! A place inside a forward operating base, seen from its center. Forward is the front of the base.
[BaseContainerProps()]
class GEORGE_IM_FobPost
{
	[Attribute("0 0 0", UIWidgets.Coords, "Offset from the center in meters.")]
	vector m_vOffset;

	[Attribute("0", UIWidgets.EditBox, "Direction in degrees, zero is the front of the base.")]
	float m_fHeading;
}

//! One way a forward operating base can be laid out.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class GEORGE_IM_FobLayout
{
	[Attribute("", UIWidgets.EditBox, "Name of the layout, used in the log.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Composition with the bunkers, trenches and tents.", "et")]
	ResourceName m_sPrefab;

	[Attribute("", UIWidgets.Object, "Where armored vehicles stand.")]
	ref array<ref GEORGE_IM_FobPost> m_aArmorPosts;

	[Attribute("", UIWidgets.Object, "Where the squads that hold the base gather.")]
	ref array<ref GEORGE_IM_FobPost> m_aSquadPosts;
}

//! Trench systems for objectives that are not in a town.
[BaseContainerProps()]
class GEORGE_IM_FobConfig
{
	[Attribute("0.5", UIWidgets.EditBox, "Chance that a trench system in open country takes the place of one town. Places without a town always get one.", params: "0 1")]
	float m_fChance;

	[Attribute("600", UIWidgets.EditBox, "How far from its center a place without a town may have its trenches, in meters.", params: "0 3000")]
	float m_fReach;

	[Attribute("900", UIWidgets.EditBox, "Shortest way from open country to the other objectives in meters.", params: "300 3000")]
	float m_fApart;

	[Attribute("2000", UIWidgets.EditBox, "Longest way from open country to the other objectives in meters.", params: "300 5000")]
	float m_fSpread;

	[Attribute("", UIWidgets.Object, "Layouts to choose from.")]
	ref array<ref GEORGE_IM_FobLayout> m_aLayouts;
}

//! A forward operating base of this match.
class GEORGE_IM_Fob
{
	protected static const float SPACING = 26;
	protected static const float CLEAR = 13;
	//! Open country has at most this many buildings within this many meters.
	protected static const int FEW_BUILDINGS = 2;
	protected static const float LONELY = 350;
	protected static const float FAR_FROM_TOWNS = 700;
	protected static int s_iBuildings;

	ref GEORGE_IM_FobLayout m_Layout;
	vector m_vCenter;
	float m_fHeading;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_Fob(GEORGE_IM_FobLayout layout, vector center)
	{
		m_Layout = layout;
		m_vCenter = center;
	}

	//------------------------------------------------------------------------------------------------
	vector PlaceOf(notnull GEORGE_IM_FobPost post)
	{
		vector forward = vector.FromYaw(m_fHeading);
		vector right = vector.FromYaw(m_fHeading + 90);
		return GEORGE_IM_Tools.Ground(m_vCenter + right * post.m_vOffset[0] + forward * post.m_vOffset[2]);
	}

	//------------------------------------------------------------------------------------------------
	bool Build(float heading)
	{
		m_fHeading = heading;
		IEntity base = GEORGE_IM_Tools.Spawn(m_Layout.m_sPrefab, m_vCenter, heading);
		if (!base)
			return false;

		// Soldiers have to find their way around the new walls.
		SCR_AIWorld aiWorld = SCR_AIWorld.Cast(GetGame().GetAIWorld());
		if (aiWorld)
			aiWorld.RequestNavmeshRebuildEntity(base);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Looks for a wide, open and fairly level field, away from roads and neither too near nor too far from the other objectives.
	//! With a list of towns it also has to be far from all of them and from other buildings.
	static bool FindSite(vector middle, float farthest, notnull array<vector> others, float apart, float spread, array<vector> towns, out vector site)
	{
		// A few single trees are accepted when there is no field without any.
		for (int accepted = 0; accepted <= 4; accepted += 2)
		{
			for (int attempt = 0; attempt < 250; attempt++)
			{
				vector candidate = GEORGE_IM_Tools.Around(middle, 0, farthest);
				if (GEORGE_IM_Tools.Steepness(candidate, 45) > 0.12 || GEORGE_IM_Tools.Steepness(candidate, 20) > 0.12 || GEORGE_IM_Tools.IsWater(candidate))
					continue;

				if (!IsBetween(candidate, others, apart, spread) || !IsOpen(candidate, accepted))
					continue;

				if (vector.DistanceXZ(GEORGE_IM_Tools.NearestRoad(candidate, 50), candidate) > 0.1)
					continue;

				if (towns && (GEORGE_IM_Tools.FindNearestPlace(towns, candidate) < FAR_FROM_TOWNS || !IsLonely(candidate)))
					continue;

				site = candidate;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsBetween(vector place, notnull array<vector> others, float apart, float spread)
	{
		foreach (vector other : others)
		{
			float distance = vector.DistanceXZ(place, other);
			if (distance < apart || distance > spread)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLonely(vector place)
	{
		s_iBuildings = 0;
		GetGame().GetWorld().QueryEntitiesBySphere(place, LONELY, CountBuilding, null, EQueryEntitiesFlags.STATIC);
		return s_iBuildings <= FEW_BUILDINGS;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CountBuilding(IEntity entity)
	{
		if (SCR_DestructibleBuildingEntity.Cast(entity))
			s_iBuildings++;

		return s_iBuildings <= FEW_BUILDINGS;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsOpen(vector center, int accepted)
	{
		int blocked;
		for (int row = -2; row <= 2; row++)
		{
			for (int column = -2; column <= 2; column++)
			{
				// The corners lie outside the base.
				if (Math.AbsInt(row) + Math.AbsInt(column) == 4)
					continue;

				vector place = GEORGE_IM_Tools.Ground(center + Vector(column * SPACING, 0, row * SPACING));
				if (GEORGE_IM_Tools.IsWater(place) || GEORGE_IM_Tools.Steepness(place, CLEAR) > 0.22)
					return false;

				if (IsClear(place))
					continue;

				blocked++;
				if (blocked > accepted)
					return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Lowers a ball from above. It touches anything that is taller than two meters.
	protected static bool IsClear(vector place)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = CLEAR;
		trace.Start = place + "0 60 0";
		trace.End = place + Vector(0, CLEAR + 2, 0);
		trace.Flags = TraceFlags.ENTS;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}
}
