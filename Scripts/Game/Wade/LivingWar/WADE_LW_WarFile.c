//! Living war: turns a war into lines of text and back. Every line is a word followed by whole numbers. Meters, morale
//! and supplies are written in hundredths, times in seconds.
class WADE_LW_WarFile
{
	static const int VERSION = 1;

	protected static const int WAR_NUMBERS = 18;
	protected static const int CACHE_NUMBERS = 4;
	protected static const int PLACE_NUMBERS = 9;
	protected static const int GROUP_NUMBERS = 21;
	protected static const int CONTACT_NUMBERS = 3;
	protected static const int ATTACK_NUMBERS = 6;

	//------------------------------------------------------------------------------------------------
	protected static int Pack(float value)
	{
		return Math.Round(value * 100);
	}

	//------------------------------------------------------------------------------------------------
	protected static float Unpack(int value)
	{
		return value / 100.0;
	}

	//------------------------------------------------------------------------------------------------
	protected static int Whole(float value)
	{
		return Math.Round(value);
	}

	//------------------------------------------------------------------------------------------------
	protected static int Flag(bool value)
	{
		if (value)
			return 1;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Line(string word, array<int> numbers)
	{
		string line = word;
		foreach (int number : numbers)
		{
			line += " " + number.ToString();
		}

		return line;
	}

	//------------------------------------------------------------------------------------------------
	//! For the admin view the lines also say which groups have real soldiers. The war file never does.
	static array<string> Write(WADE_LW_War war, bool view = false)
	{
		array<string> lines = {};
		lines.Insert("livingwar " + VERSION.ToString() + " " + war.m_sMap);
		lines.Insert(WriteWar(war));
		int count = war.m_aPlaces.Count();
		for (int i = war.m_iMapPlaces; i < count; i++)
		{
			WADE_LW_Place cache = war.m_aPlaces[i];
			array<int> spot = {cache.m_iParent, Whole(cache.m_fX), Whole(cache.m_fZ), Flag(cache.m_bStanding)};
			lines.Insert(Line("cache", spot));
		}

		foreach (WADE_LW_Place place : war.m_aPlaces)
		{
			lines.Insert(WritePlace(place));
		}

		foreach (WADE_LW_Group group : war.m_aGroups)
		{
			lines.Insert(WriteGroup(group));
		}

		foreach (WADE_LW_Contact contact : war.m_aContacts)
		{
			array<int> pair = {contact.m_iFirst, contact.m_iSecond, Whole(contact.m_fAge)};
			lines.Insert(Line("contact", pair));
		}

		foreach (WADE_LW_Attack attack : war.m_aAttacks)
		{
			array<int> plan = {attack.m_iSide, attack.m_iTarget, attack.m_iRally, Flag(attack.m_bLaunched), Whole(attack.m_fAge), attack.m_aGroups.Count()};
			foreach (int member : attack.m_aGroups)
			{
				plan.Insert(member);
			}

			lines.Insert(Line("attack", plan));
		}

		foreach (string entry : war.m_aLog)
		{
			lines.Insert("log " + entry);
		}

		if (view)
		{
			array<int> awake = {};
			foreach (WADE_LW_Group real : war.m_aGroups)
			{
				if (real.m_bAwake)
					awake.Insert(real.m_iId);
			}

			lines.Insert(Line("awake", awake));
		}

		// the last line proves that the file was written to the end
		lines.Insert("end " + lines.Count().ToString());
		return lines;
	}

	//------------------------------------------------------------------------------------------------
	protected static string WriteWar(WADE_LW_War war)
	{
		array<int> numbers = {};
		numbers.Insert(war.m_Random.GetState());
		numbers.Insert(Whole(war.m_fTime));
		numbers.Insert(war.m_iSession);
		numbers.Insert(war.m_iWinner);
		numbers.Insert(Whole(war.m_fCacheTimer));
		numbers.Insert(war.m_iFights);
		for (int side = 0; side < 2; side++)
		{
			numbers.Insert(Pack(war.m_aPool[side]));
			numbers.Insert(Whole(war.m_aNextOrders[side]));
			numbers.Insert(Whole(war.m_aNextAttack[side]));
			numbers.Insert(war.m_aLost[side]);
			numbers.Insert(war.m_aTaken[side]);
		}

		numbers.Insert(war.m_iSavedAt);

		numbers.Insert(war.m_aGroups.Count());
		return Line("war", numbers);
	}

	//------------------------------------------------------------------------------------------------
	protected static string WritePlace(WADE_LW_Place place)
	{
		array<int> numbers = {};
		numbers.Insert(place.m_iId);
		numbers.Insert(place.m_iHolder);
		numbers.Insert(Pack(place.m_fStock));
		numbers.Insert(Whole(place.m_fCapture));
		numbers.Insert(place.m_iCapturer);
		for (int side = 0; side < 2; side++)
		{
			numbers.Insert(place.m_aSeenMen[side]);
			numbers.Insert(place.m_aSeenAt[side]);
		}

		return Line("place", numbers);
	}

	//------------------------------------------------------------------------------------------------
	protected static string WriteGroup(WADE_LW_Group group)
	{
		array<int> numbers = {};
		numbers.Insert(group.m_iId);
		numbers.Insert(group.m_iSide);
		numbers.Insert(group.m_iMen);
		numbers.Insert(group.m_iMaxMen);
		numbers.Insert(Pack(group.m_fMorale));
		numbers.Insert(Pack(group.m_fAmmo));
		numbers.Insert(group.m_iJob);
		numbers.Insert(group.m_iPlace);
		numbers.Insert(group.m_iLeg);
		numbers.Insert(Pack(group.m_fAlong));
		numbers.Insert(Flag(group.m_bBackward));
		numbers.Insert(group.m_iGoal);
		numbers.Insert(group.m_iStopLeg);
		numbers.Insert(Pack(group.m_fStopAlong));
		numbers.Insert(Whole(group.m_fWait));
		numbers.Insert(Whole(group.m_fStill));
		numbers.Insert(Pack(group.m_fCargo));
		numbers.Insert(group.m_iDeliverTo);
		numbers.Insert(Whole(group.m_fReform));
		numbers.Insert(Whole(group.m_fSlip));
		numbers.Insert(group.m_iContacts);
		return Line("group", numbers);
	}

	//------------------------------------------------------------------------------------------------
	//! Fills a war that holds only its map. Returns false for a file that is damaged, unfinished or from another map or
	//! version. The war is then half filled and must be thrown away.
	static bool Read(WADE_LW_War war, array<string> lines)
	{
		int count = lines.Count();
		if (count < 3 || lines[0] != "livingwar " + VERSION.ToString() + " " + war.m_sMap)
			return false;

		int last = count - 1;
		if (lines[last] != "end " + last.ToString())
			return false;

		int groups = -1;
		int places = 0;
		for (int i = 1; i < last; i++)
		{
			array<string> words = {};
			lines[i].Split(" ", words, true);
			if (words.IsEmpty())
				return false;

			string word = words[0];
			if (word == "log")
			{
				war.m_aLog.Insert(lines[i].Substring(4, lines[i].Length() - 4));
				continue;
			}

			array<int> numbers = {};
			int total = words.Count();
			for (int k = 1; k < total; k++)
			{
				numbers.Insert(words[k].ToInt());
			}

			bool good = false;
			if (word == "awake")
				good = ReadAwake(war, numbers);
			else if (word == "war" && numbers.Count() == WAR_NUMBERS)
			{
				groups = numbers[17];
				good = ReadWar(war, numbers);
			}
			else if (word == "cache" && numbers.Count() == CACHE_NUMBERS)
			{
				good = ReadCache(war, numbers);
			}
			else if (word == "place" && numbers.Count() == PLACE_NUMBERS)
			{
				places += 1;
				good = ReadPlace(war, numbers);
			}
			else if (word == "group" && numbers.Count() == GROUP_NUMBERS)
			{
				good = ReadGroup(war, numbers);
			}
			else if (word == "contact" && numbers.Count() == CONTACT_NUMBERS)
			{
				good = ReadContact(war, numbers);
			}
			else if (word == "attack" && numbers.Count() >= ATTACK_NUMBERS)
			{
				good = ReadAttack(war, numbers);
			}

			if (!good)
				return false;
		}

		return groups > 0 && groups == war.m_aGroups.Count() && places == war.m_aPlaces.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsPlace(WADE_LW_War war, int id, bool orNone)
	{
		return (orNone && id == -1) || (id >= 0 && id < war.m_aPlaces.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLeg(WADE_LW_War war, int id)
	{
		return id >= -1 && id < war.m_aLegs.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsGroup(WADE_LW_War war, int id)
	{
		return id >= 0 && id < war.m_aGroups.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadWar(WADE_LW_War war, array<int> numbers)
	{
		war.m_Random.SetState(numbers[0]);
		war.m_fTime = numbers[1];
		war.m_iSession = numbers[2];
		war.m_iWinner = numbers[3];
		war.m_fCacheTimer = numbers[4];
		war.m_iFights = numbers[5];
		for (int side = 0; side < 2; side++)
		{
			int first = 6 + side * 5;
			war.m_aPool[side] = Unpack(numbers[first]);
			war.m_aNextOrders[side] = numbers[first + 1];
			war.m_aNextAttack[side] = numbers[first + 2];
			war.m_aLost[side] = numbers[first + 3];
			war.m_aTaken[side] = numbers[first + 4];
		}

		war.m_iSavedAt = numbers[16];

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadCache(WADE_LW_War war, array<int> numbers)
	{
		if (numbers[0] < 0 || numbers[0] >= war.m_iMapPlaces)
			return false;

		WADE_LW_Place cache = war.AddCache(numbers[0], numbers[1], numbers[2]);
		cache.m_bStanding = numbers[3] == 1;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadPlace(WADE_LW_War war, array<int> numbers)
	{
		if (!IsPlace(war, numbers[0], false) || numbers[1] < -1 || numbers[1] > 1)
			return false;

		WADE_LW_Place place = war.m_aPlaces[numbers[0]];
		place.m_iHolder = numbers[1];
		place.m_fStock = Unpack(numbers[2]);
		place.m_fCapture = numbers[3];
		place.m_iCapturer = numbers[4];
		for (int side = 0; side < 2; side++)
		{
			place.m_aSeenMen[side] = numbers[5 + side * 2];
			place.m_aSeenAt[side] = numbers[6 + side * 2];
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadGroup(WADE_LW_War war, array<int> numbers)
	{
		if (numbers[0] != war.m_aGroups.Count() || numbers[1] < 0 || numbers[1] > 1 || numbers[2] < 0 || numbers[3] < 1)
			return false;

		if (!IsPlace(war, numbers[7], false) || !IsLeg(war, numbers[8]) || !IsPlace(war, numbers[11], true) || !IsLeg(war, numbers[12]) || !IsPlace(war, numbers[17], true))
			return false;

		WADE_LW_Group group = new WADE_LW_Group();
		group.m_iId = numbers[0];
		group.m_iSide = numbers[1];
		group.m_iMen = numbers[2];
		group.m_iMaxMen = numbers[3];
		group.m_fMorale = Unpack(numbers[4]);
		group.m_fAmmo = Unpack(numbers[5]);
		group.m_iJob = numbers[6];
		group.m_iPlace = numbers[7];
		group.m_iLeg = numbers[8];
		group.m_fAlong = Unpack(numbers[9]);
		group.m_bBackward = numbers[10] == 1;
		group.m_iGoal = numbers[11];
		group.m_iStopLeg = numbers[12];
		group.m_fStopAlong = Unpack(numbers[13]);
		group.m_fWait = numbers[14];
		group.m_fStill = numbers[15];
		group.m_fCargo = Unpack(numbers[16]);
		group.m_iDeliverTo = numbers[17];
		group.m_fReform = numbers[18];
		group.m_fSlip = numbers[19];
		group.m_iContacts = numbers[20];
		war.UpdatePosition(group);
		war.m_aGroups.Insert(group);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadAwake(WADE_LW_War war, array<int> numbers)
	{
		foreach (int id : numbers)
		{
			if (!IsGroup(war, id))
				return false;

			war.m_aGroups[id].m_bAwake = true;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadContact(WADE_LW_War war, array<int> numbers)
	{
		if (!IsGroup(war, numbers[0]) || !IsGroup(war, numbers[1]))
			return false;

		WADE_LW_Contact contact = new WADE_LW_Contact();
		contact.m_iFirst = numbers[0];
		contact.m_iSecond = numbers[1];
		contact.m_fAge = numbers[2];
		war.m_aContacts.Insert(contact);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadAttack(WADE_LW_War war, array<int> numbers)
	{
		if (numbers.Count() != ATTACK_NUMBERS + numbers[5] || !IsPlace(war, numbers[1], false) || !IsPlace(war, numbers[2], false))
			return false;

		WADE_LW_Attack attack = new WADE_LW_Attack();
		attack.m_iSide = numbers[0];
		attack.m_iTarget = numbers[1];
		attack.m_iRally = numbers[2];
		attack.m_bLaunched = numbers[3] == 1;
		attack.m_fAge = numbers[4];
		for (int i = 0; i < numbers[5]; i++)
		{
			int member = numbers[ATTACK_NUMBERS + i];
			if (!IsGroup(war, member))
				return false;

			attack.m_aGroups.Insert(member);
		}

		war.m_aAttacks.Insert(attack);
		return true;
	}
}
