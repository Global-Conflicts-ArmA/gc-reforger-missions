//! Insurgency: what the platoon has reached, kept in a file on the server so the next session can go on from there.
//! The file is only written if the settings name one, and it is deleted once the mission is won or lost.
class WADE_INS_Save
{
	protected static const int VERSION = 1;

	protected WADE_INS_DirectorComponent m_Director;
	protected string m_sFile;

	int m_iScore;
	int m_iPaid;
	int m_iCachesDestroyed;
	int m_iTickets;
	float m_fSupport;
	float m_fSpirit;
	ref array<string> m_aClear = {}; // Names of green squares
	ref array<string> m_aTowns = {};
	ref array<float> m_aFeelings = {};
	ref array<int> m_aSoldiers = {};
	ref array<int> m_aDone = {}; // 1 for a town that already paid its points
	ref array<string> m_aCamps = {}; // Held camps that still stand
	ref array<float> m_aGarrisons = {}; // X and Z of the strongholds that still stand
	bool m_bPatrolBase;
	float m_fPatrolX;
	float m_fPatrolZ;
	float m_fPatrolHeading;
	int m_iSandbags;
	int m_iSupplies;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Save(WADE_INS_DirectorComponent director, string name)
	{
		m_Director = director;
		m_sFile = "$profile:" + name + ".json";
	}

	//------------------------------------------------------------------------------------------------
	bool Load()
	{
		if (!FileIO.FileExists(m_sFile))
			return false;

		JsonLoadContext file = new JsonLoadContext();
		int version;
		if (!file.LoadFromFile(m_sFile) || !file.ReadValue("version", version) || version != VERSION)
		{
			Print("WADE_INS | The saved progress can't be read, starting fresh", LogLevel.WARNING);
			return false;
		}

		bool complete = file.ReadValue("score", m_iScore);
		complete &= file.ReadValue("paid", m_iPaid);
		complete &= file.ReadValue("cachesDestroyed", m_iCachesDestroyed);
		complete &= file.ReadValue("tickets", m_iTickets);
		complete &= file.ReadValue("support", m_fSupport);
		complete &= file.ReadValue("spirit", m_fSpirit);
		complete &= file.ReadValue("clear", m_aClear);
		complete &= file.ReadValue("towns", m_aTowns);
		complete &= file.ReadValue("feelings", m_aFeelings);
		complete &= file.ReadValue("soldiers", m_aSoldiers);
		complete &= file.ReadValue("done", m_aDone);
		complete &= file.ReadValue("camps", m_aCamps);
		complete &= file.ReadValue("garrisons", m_aGarrisons);
		complete &= file.ReadValue("patrolBase", m_bPatrolBase);
		complete &= file.ReadValue("patrolX", m_fPatrolX);
		complete &= file.ReadValue("patrolZ", m_fPatrolZ);
		complete &= file.ReadValue("patrolHeading", m_fPatrolHeading);
		complete &= file.ReadValue("sandbags", m_iSandbags);
		complete &= file.ReadValue("supplies", m_iSupplies);
		int towns = m_aTowns.Count();
		if (complete && m_aFeelings.Count() == towns && m_aSoldiers.Count() == towns && m_aDone.Count() == towns)
			return true;

		Print("WADE_INS | The saved progress is incomplete, starting fresh", LogLevel.WARNING);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Empties the lists before the director fills them again.
	void Clear()
	{
		m_aClear.Clear();
		m_aTowns.Clear();
		m_aFeelings.Clear();
		m_aSoldiers.Clear();
		m_aDone.Clear();
		m_aCamps.Clear();
		m_aGarrisons.Clear();
	}

	//------------------------------------------------------------------------------------------------
	void Write()
	{
		JsonSaveContext file = new JsonSaveContext();
		file.WriteValue("version", VERSION);
		file.WriteValue("score", m_iScore);
		file.WriteValue("paid", m_iPaid);
		file.WriteValue("cachesDestroyed", m_iCachesDestroyed);
		file.WriteValue("tickets", m_iTickets);
		file.WriteValue("support", m_fSupport);
		file.WriteValue("spirit", m_fSpirit);
		file.WriteValue("clear", m_aClear);
		file.WriteValue("towns", m_aTowns);
		file.WriteValue("feelings", m_aFeelings);
		file.WriteValue("soldiers", m_aSoldiers);
		file.WriteValue("done", m_aDone);
		file.WriteValue("camps", m_aCamps);
		file.WriteValue("garrisons", m_aGarrisons);
		file.WriteValue("patrolBase", m_bPatrolBase);
		file.WriteValue("patrolX", m_fPatrolX);
		file.WriteValue("patrolZ", m_fPatrolZ);
		file.WriteValue("patrolHeading", m_fPatrolHeading);
		file.WriteValue("sandbags", m_iSandbags);
		file.WriteValue("supplies", m_iSupplies);
		if (!file.SaveToFile(m_sFile))
			Print("WADE_INS | The progress can't be saved", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	void Delete()
	{
		if (FileIO.FileExists(m_sFile))
			FileIO.DeleteFile(m_sFile);
	}
}
