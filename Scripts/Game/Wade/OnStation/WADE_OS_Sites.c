//! One place a task can use.
class WADE_OS_Site
{
	WADE_OS_ESite m_eKind;
	vector m_vPlace;
	float m_fHeading;
	float m_fRadius;
}

//! A stretch of road or footpath a task can use.
class WADE_OS_Road
{
	ref array<vector> m_aPoints = {};
	float m_fLength;

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Road Create(notnull array<vector> points)
	{
		WADE_OS_Road road = new WADE_OS_Road();
		road.m_aPoints.Copy(points);
		road.m_fLength = WADE_OS_Tools.LengthOf(points);
		return road;
	}

	//------------------------------------------------------------------------------------------------
	vector GetStart()
	{
		return m_aPoints[0];
	}

	//------------------------------------------------------------------------------------------------
	vector GetEnd()
	{
		return m_aPoints[m_aPoints.Count() - 1];
	}

	//------------------------------------------------------------------------------------------------
	//! The point a share of the way down the road, from 0 to 1.
	vector At(float share, out float heading)
	{
		return WADE_OS_Tools.PointAlong(m_aPoints, m_fLength * share, heading);
	}
}

//! A name on the map.
class WADE_OS_PlaceName
{
	vector m_vPlace;
	string m_sName;
}

//! On Station: finds places for the tasks and says where they are. Places that were used lately are avoided.
class WADE_OS_Sites
{
	static const float CLEAR_OF_BASE = 1600;
	static const float CLEAR_OF_USED = 900;

	protected ref array<ref WADE_OS_Site> m_aSites = {};
	protected ref array<ref WADE_OS_Road> m_aRoads = {};
	protected ref array<ref WADE_OS_Road> m_aTrails = {};
	protected ref array<ref WADE_OS_PlaceName> m_aNames = {};
	protected ref array<vector> m_aUsed = {};
	protected vector m_vBase;
	protected vector m_vLastName;

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Sites Load(ResourceName config, vector base)
	{
		Resource resource = BaseContainerTools.LoadContainer(config);
		if (!resource || !resource.IsValid())
			return null;

		WADE_OS_SiteBook book = WADE_OS_SiteBook.Cast(BaseContainerTools.CreateInstanceFromContainer(resource.GetResource().ToBaseContainer()));
		if (!book)
			return null;

		WADE_OS_Sites sites = new WADE_OS_Sites();
		sites.m_vBase = base;
		sites.Read(book);
		return sites;
	}

	//------------------------------------------------------------------------------------------------
	protected void Read(notnull WADE_OS_SiteBook book)
	{
		foreach (WADE_OS_SiteList list : book.m_aSites)
		{
			foreach (string text : list.m_aPlaces)
			{
				array<string> parts = {};
				text.Split(" ", parts, true);
				if (parts.Count() < 4)
					continue;

				WADE_OS_Site site = new WADE_OS_Site();
				site.m_eKind = list.m_eKind;
				site.m_vPlace = WADE_OS_Tools.Ground(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat()));
				site.m_fHeading = parts[2].ToFloat();
				site.m_fRadius = parts[3].ToFloat();
				m_aSites.Insert(site);
			}
		}

		ReadRoads(book.m_aRoads, m_aRoads);
		ReadRoads(book.m_aTrails, m_aTrails);
		foreach (string text : book.m_aNames)
		{
			array<string> parts = {};
			text.Split(" ", parts, true);
			if (parts.Count() < 3)
				continue;

			WADE_OS_PlaceName name = new WADE_OS_PlaceName();
			name.m_vPlace = Vector(parts[0].ToFloat(), 0, parts[1].ToFloat());
			name.m_sName = parts[2];
			for (int i = 3, count = parts.Count(); i < count; i++)
			{
				name.m_sName = name.m_sName + " " + parts[i];
			}

			m_aNames.Insert(name);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadRoads(array<ref WADE_OS_RoadEntry> entries, notnull array<ref WADE_OS_Road> roads)
	{
		if (!entries)
			return;

		foreach (WADE_OS_RoadEntry entry : entries)
		{
			array<vector> points = {};
			array<string> pairs = {};
			entry.m_sPoints.Split(";", pairs, true);
			foreach (string pair : pairs)
			{
				array<string> parts = {};
				pair.Split(" ", parts, true);
				if (parts.Count() == 2)
					points.Insert(WADE_OS_Tools.Ground(Vector(parts[0].ToFloat(), 0, parts[1].ToFloat())));
			}

			if (points.Count() > 1)
				roads.Insert(WADE_OS_Road.Create(points));
		}
	}

	//------------------------------------------------------------------------------------------------
	int CountSites()
	{
		return m_aSites.Count();
	}

	//------------------------------------------------------------------------------------------------
	int CountRoads()
	{
		return m_aRoads.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Remembers a place, so the next tasks go somewhere else.
	void Use(vector place)
	{
		m_aUsed.Insert(place);
		if (m_aUsed.Count() > 12)
			m_aUsed.RemoveOrdered(0);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsUsed(vector place, float clearance)
	{
		foreach (vector used : m_aUsed)
		{
			if (vector.DistanceXZ(used, place) < clearance)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A random place of a kind within reach. Looks farther out when there is none, and gives up in the end.
	WADE_OS_Site Pick(WADE_OS_ESite kind, vector near, float nearest, float farthest)
	{
		array<WADE_OS_Site> choices = {};
		for (int i = 0; i < 4; i++)
		{
			Collect(kind, near, nearest * (1 - i * 0.25), farthest * (1 + i * 0.5), CLEAR_OF_USED * (1 - i * 0.3), choices);
			if (!choices.IsEmpty())
				return choices.GetRandomElement();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Several places of a kind near each other, in random order.
	void PickMany(WADE_OS_ESite kind, vector near, float farthest, float apart, int count, notnull array<WADE_OS_Site> picked)
	{
		array<WADE_OS_Site> choices = {};
		Collect(kind, near, 0, farthest, 0, choices);
		while (picked.Count() < count && !choices.IsEmpty())
		{
			int index = choices.GetRandomIndex();
			WADE_OS_Site site = choices[index];
			choices.Remove(index);
			bool free = true;
			foreach (WADE_OS_Site other : picked)
			{
				if (vector.DistanceXZ(other.m_vPlace, site.m_vPlace) < apart)
					free = false;
			}

			if (free)
				picked.Insert(site);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Collect(WADE_OS_ESite kind, vector near, float nearest, float farthest, float clearance, notnull array<WADE_OS_Site> choices)
	{
		foreach (WADE_OS_Site site : m_aSites)
		{
			if (site.m_eKind != kind)
				continue;

			float distance = vector.DistanceXZ(site.m_vPlace, near);
			if (distance < nearest || distance > farthest)
				continue;

			if (vector.DistanceXZ(site.m_vPlace, m_vBase) < CLEAR_OF_BASE || IsUsed(site.m_vPlace, clearance))
				continue;

			choices.Insert(site);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A stretch of road of a length that passes near a place, in either direction.
	WADE_OS_Road PickRoad(vector near, float length, float reach)
	{
		return PickStretch(m_aRoads, near, length, reach);
	}

	//------------------------------------------------------------------------------------------------
	//! A stretch of footpath that passes near a place, in either direction.
	WADE_OS_Road PickTrail(vector near, float length, float reach)
	{
		return PickStretch(m_aTrails, near, length, reach);
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Road PickStretch(notnull array<ref WADE_OS_Road> roads, vector near, float length, float reach)
	{
		array<WADE_OS_Road> choices = {};
		for (int i = 0; i < 4 && choices.IsEmpty(); i++)
		{
			foreach (WADE_OS_Road road : roads)
			{
				if (road.m_fLength < length)
					continue;

				float along = WADE_OS_Tools.DistanceAlong(road.m_aPoints, near);
				float heading;
				if (vector.DistanceXZ(WADE_OS_Tools.PointAlong(road.m_aPoints, along, heading), near) < reach * (1 + i))
					choices.Insert(road);
			}
		}

		array<vector> cut;
		for (int i = 0; i < 12 && !choices.IsEmpty(); i++)
		{
			WADE_OS_Road road = choices.GetRandomElement();
			float along = WADE_OS_Tools.DistanceAlong(road.m_aPoints, near) - length * Math.RandomFloat(0.2, 0.8);
			float start = Math.Clamp(along, 0, road.m_fLength - length);
			cut = WADE_OS_Tools.CutRoad(road.m_aPoints, start, start + length);
			if (IsClearOfBase(cut))
				break;
		}

		if (!cut || !IsClearOfBase(cut))
			return null;

		if (WADE_OS_Tools.Chance(0.5))
			cut = WADE_OS_Tools.Reversed(cut);

		return WADE_OS_Road.Create(cut);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsClearOfBase(notnull array<vector> points)
	{
		foreach (vector point : points)
		{
			if (vector.DistanceXZ(point, m_vBase) < CLEAR_OF_BASE * 0.7)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The road point nearest to a place, and the direction of the road there.
	bool FindRoad(vector place, float reach, out vector point, out float heading)
	{
		float best = reach;
		foreach (WADE_OS_Road road : m_aRoads)
		{
			float direction;
			vector candidate = WADE_OS_Tools.PointAlong(road.m_aPoints, WADE_OS_Tools.DistanceAlong(road.m_aPoints, place), direction);
			float distance = vector.DistanceXZ(candidate, place);
			if (distance >= best)
				continue;

			best = distance;
			point = candidate;
			heading = direction;
		}

		return best < reach;
	}

	//------------------------------------------------------------------------------------------------
	//! A road that ends at a place and starts farther out, for vehicles that arrive there.
	WADE_OS_Road FindApproach(vector place, float length, float reach)
	{
		array<ref WADE_OS_Road> choices = {};
		foreach (WADE_OS_Road road : m_aRoads)
		{
			float along = WADE_OS_Tools.DistanceAlong(road.m_aPoints, place);
			float heading;
			if (vector.DistanceXZ(WADE_OS_Tools.PointAlong(road.m_aPoints, along, heading), place) > reach)
				continue;

			if (along >= length)
				choices.Insert(WADE_OS_Road.Create(WADE_OS_Tools.CutRoad(road.m_aPoints, along - length, along)));

			if (road.m_fLength - along >= length)
				choices.Insert(WADE_OS_Road.Create(WADE_OS_Tools.Reversed(WADE_OS_Tools.CutRoad(road.m_aPoints, along, along + length))));
		}

		if (choices.IsEmpty())
			return null;

		ref WADE_OS_Road choice = choices.GetRandomElement();
		return choice;
	}

	//------------------------------------------------------------------------------------------------
	//! Where a place is, the way people say it: "at Gorshkovo", "1.5 kilometers southeast of Ugoldar".
	string Near(vector place)
	{
		float best;
		string name = FindName(place, best);
		if (name == "")
			return "in your area";

		if (best < 350)
			return "at " + name;

		return string.Format("%1 %2 of %3", WADE_OS_Tools.Range(best), WADE_OS_Tools.Compass(m_vLastName, place), name);
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest name on the map.
	string Around(vector place)
	{
		float best;
		string name = FindName(place, best);
		if (name == "")
			return "your area";

		return name;
	}

	//------------------------------------------------------------------------------------------------
	protected string FindName(vector place, out float best)
	{
		WADE_OS_PlaceName nearest;
		best = float.MAX;
		foreach (WADE_OS_PlaceName name : m_aNames)
		{
			float distance = vector.DistanceXZ(name.m_vPlace, place);
			if (distance >= best)
				continue;

			best = distance;
			nearest = name;
		}

		if (!nearest)
			return "";

		m_vLastName = nearest.m_vPlace;
		return nearest.m_sName;
	}
}
