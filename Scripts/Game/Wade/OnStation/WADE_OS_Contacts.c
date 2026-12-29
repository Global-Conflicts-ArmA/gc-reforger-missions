//! Enemies close enough together for one call.
class WADE_OS_Contact
{
	vector m_vPlace;
	int m_iMen;
	ref array<string> m_aThings = {};

	//------------------------------------------------------------------------------------------------
	//! "BTR and about 6 infantry"
	string Describe()
	{
		string text;
		array<string> told = {};
		foreach (string thing : m_aThings)
		{
			if (told.Contains(thing))
				continue;

			told.Insert(thing);
			int count = CountThings(thing);
			string words = thing;
			if (count > 1)
				words = count.ToString() + " " + thing + "s";

			if (!text.IsEmpty())
				text = text + ", ";

			text = text + words;
		}

		if (m_iMen == 0)
			return text;

		string men = "about " + m_iMen + " infantry";
		if (m_iMen == 1)
			men = "one man on foot";
		else if (m_iMen == 2)
			men = "two men on foot";

		if (text.IsEmpty())
			return men;

		return text + " and " + men;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountThings(string name)
	{
		int count;
		foreach (string thing : m_aThings)
		{
			if (thing == name)
				count++;
		}

		return count;
	}
}

//! On Station: sorts living enemies into groups the way somebody with binoculars would call them out.
class WADE_OS_Contacts
{
	protected static const float TOGETHER = 80; // Meters within which enemies count as one group

	ref array<ref WADE_OS_Contact> m_aGroups = {};

	//------------------------------------------------------------------------------------------------
	void AddMen(vector place, int count)
	{
		if (count <= 0)
			return;

		WADE_OS_Contact group = FindGroup(place);
		group.m_iMen += count;
	}

	//------------------------------------------------------------------------------------------------
	void AddThing(vector place, string name)
	{
		WADE_OS_Contact group = FindGroup(place);
		// A vehicle or a gun is easier to spot than the soldiers around it.
		if (group.m_aThings.IsEmpty())
			group.m_vPlace = place;

		group.m_aThings.Insert(name);
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_Contact FindGroup(vector place)
	{
		foreach (WADE_OS_Contact group : m_aGroups)
		{
			if (vector.DistanceXZ(group.m_vPlace, place) < TOGETHER)
				return group;
		}

		WADE_OS_Contact added = new WADE_OS_Contact();
		added.m_vPlace = place;
		m_aGroups.Insert(added);
		return added;
	}

	//------------------------------------------------------------------------------------------------
	//! The group nearest to a place, leaving out one that has been called already.
	WADE_OS_Contact GetNearest(vector place, WADE_OS_Contact except = null)
	{
		WADE_OS_Contact nearest;
		float best = float.MAX;
		foreach (WADE_OS_Contact group : m_aGroups)
		{
			float distance = vector.DistanceXZ(group.m_vPlace, place);
			if (group == except || distance >= best)
				continue;

			best = distance;
			nearest = group;
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! What people call a vehicle or a gun on the radio.
	static string NameOf(ResourceName prefab)
	{
		if (prefab == WADE_OS_Prefabs.GUN_ZU23)
			return "anti-aircraft gun";

		if (prefab == WADE_OS_Prefabs.GUN_NSV)
			return "heavy machine gun";

		if (prefab == WADE_OS_Prefabs.GUN_PKM)
			return "machine gun";

		if (prefab == WADE_OS_Prefabs.GUN_SPG9)
			return "recoilless gun";

		if (prefab == WADE_OS_Prefabs.MORTAR_82)
			return "mortar";

		if (prefab == WADE_OS_Prefabs.RU_T72)
			return "tank";

		if (prefab == WADE_OS_Prefabs.RU_BRDM)
			return "BRDM";

		if (prefab == WADE_OS_Prefabs.RU_BTR70 || prefab == WADE_OS_Prefabs.RU_BTR80)
			return "BTR";

		if (prefab == WADE_OS_Prefabs.RU_BMP1 || prefab == WADE_OS_Prefabs.RU_BMP1P)
			return "BMP";

		if (prefab == WADE_OS_Prefabs.RU_GRAD)
			return "rocket launcher truck";

		if (prefab == WADE_OS_Prefabs.US_HUMVEE_ARMED)
			return "stolen Humvee";

		if (prefab == WADE_OS_Prefabs.RU_HOWITZER)
			return "self-propelled howitzer";

		if (prefab == WADE_OS_Prefabs.RU_MI8)
			return "helicopter";

		if (prefab == WADE_OS_Prefabs.RU_BOAT)
			return "boat";

		if (prefab == WADE_OS_Prefabs.RU_GUNBOAT)
			return "gunboat";

		if (prefab == WADE_OS_Prefabs.RU_TRUCK_COMMAND)
			return "command truck";

		if (prefab == WADE_OS_Prefabs.RU_TRUCK_ZU23 || prefab == WADE_OS_Prefabs.RU_JEEP_AGS || prefab == WADE_OS_Prefabs.RU_TIGR_KORD)
			return "gun truck";

		if (prefab == WADE_OS_Prefabs.RU_TRUCK_AMMO || prefab == WADE_OS_Prefabs.RU_TRUCK_FUEL)
			return "truck";

		if (prefab == WADE_OS_Prefabs.RU_TIGR || prefab == WADE_OS_Prefabs.RU_VAN || prefab == WADE_OS_Prefabs.RU_AMBULANCE)
			return "light vehicle";

		WADE_OS_Side russians = WADE_OS_Side.Russians();
		WADE_OS_Side separatists = WADE_OS_Side.Separatists();
		if (russians.m_aGunCars.Contains(prefab) || separatists.m_aGunCars.Contains(prefab))
			return "gun truck";

		if (russians.m_aTrucks.Contains(prefab) || separatists.m_aTrucks.Contains(prefab))
			return "truck";

		if (russians.m_aCars.Contains(prefab) || separatists.m_aCars.Contains(prefab))
			return "light vehicle";

		return "vehicle";
	}
}
