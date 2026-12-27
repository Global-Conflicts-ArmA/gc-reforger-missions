//! Living war: the war files in the server's profile folder. "now" is the running war. "back1" to "back4" are
//! older states of it, about six hours apart.
class WADE_LW_Store
{
	protected static const string FOLDER = "$profile:LivingWar";
	protected static const int BACKUPS = 4;
	protected static const float BACKUP_EVERY = 21600;

	protected string m_sMap;

	//------------------------------------------------------------------------------------------------
	void WADE_LW_Store(string mapName)
	{
		m_sMap = mapName;
		FileIO.MakeDirectory(FOLDER);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetPath(string name)
	{
		return FOLDER + "/" + m_sMap + "_" + name + ".txt";
	}

	//------------------------------------------------------------------------------------------------
	protected string GetBackup(int number)
	{
		return GetPath("back" + number.ToString());
	}

	//------------------------------------------------------------------------------------------------
	protected array<string> ReadLines(string path)
	{
		array<string> lines = {};
		if (!FileIO.FileExists(path))
			return lines;

		FileHandle file = FileIO.OpenFile(path, FileMode.READ);
		if (!file)
			return lines;

		string line;
		while (file.ReadLine(line) >= 0)
		{
			line.TrimInPlace();
			if (!line.IsEmpty())
				lines.Insert(line);
		}

		file.Close();
		return lines;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Load(WADE_LW_War war, string path)
	{
		array<string> lines = ReadLines(path);
		return !lines.IsEmpty() && WADE_LW_WarFile.Read(war, lines);
	}

	//------------------------------------------------------------------------------------------------
	//! Returns the newest war that can be read, or null if there is none.
	WADE_LW_War LoadNewest()
	{
		array<string> paths = {GetPath("now"), GetPath("new")};
		for (int i = 1; i <= BACKUPS; i++)
		{
			paths.Insert(GetBackup(i));
		}

		bool damaged = false;
		foreach (string path : paths)
		{
			WADE_LW_War war = CreateWar();
			if (Load(war, path))
			{
				PrintFormat("WADE_LW | Loaded %1: start %2, %3", path, war.m_iSession, war.GetClock());
				return war;
			}

			if (!FileIO.FileExists(path))
				continue;

			PrintFormat("WADE_LW | Cannot read %1, trying an older file", path, level: LogLevel.WARNING);
			if (!damaged)
				FileIO.CopyFile(path, GetPath("damaged"));

			damaged = true;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static WADE_LW_War CreateWar()
	{
		WADE_LW_War war = new WADE_LW_GameWar();
		WADE_LW_TakistanMap.Build(war);
		return war;
	}

	//------------------------------------------------------------------------------------------------
	//! Writes to a second file first and reads it back, so a crash while saving can't cost the war.
	bool Save(WADE_LW_War war)
	{
		war.m_iSavedAt = System.GetUnixTime();
		array<string> lines = WADE_LW_WarFile.Write(war);
		FileHandle file = FileIO.OpenFile(GetPath("new"), FileMode.WRITE);
		if (!file)
		{
			PrintFormat("WADE_LW | Cannot write %1, the war is not saved", GetPath("new"), level: LogLevel.ERROR);
			return false;
		}

		foreach (string line : lines)
		{
			file.WriteLine(line);
		}

		file.Close();
		if (!Load(CreateWar(), GetPath("new")))
		{
			PrintFormat("WADE_LW | %1 does not read back, the last good file is kept", GetPath("new"), level: LogLevel.ERROR);
			return false;
		}

		return FileIO.CopyFile(GetPath("new"), GetPath("now"));
	}

	//------------------------------------------------------------------------------------------------
	//! Call before a save. Keeps the last saved war if six hours of war have passed since the last backup.
	//! \param[in] always True to keep it in any case, before something that can't be undone otherwise
	void KeepBackup(bool always = false)
	{
		if (!FileIO.FileExists(GetPath("now")))
			return;

		WADE_LW_War now = CreateWar();
		WADE_LW_War last = CreateWar();
		if (!always && Load(now, GetPath("now")) && Load(last, GetBackup(1)))
		{
			float age = now.m_fTime - last.m_fTime;
			if (age >= 0 && age < BACKUP_EVERY)
				return;
		}

		for (int i = BACKUPS; i > 1; i--)
		{
			if (FileIO.FileExists(GetBackup(i - 1)))
				FileIO.CopyFile(GetBackup(i - 1), GetBackup(i));
		}

		FileIO.CopyFile(GetPath("now"), GetBackup(1));
	}

	//------------------------------------------------------------------------------------------------
	//! Goes back to the last backup. Returns that war, or null if there is no backup.
	WADE_LW_War StepBack()
	{
		WADE_LW_War war = CreateWar();
		if (!Load(war, GetBackup(1)))
			return null;

		for (int i = 1; i < BACKUPS; i++)
		{
			if (FileIO.FileExists(GetBackup(i + 1)))
				FileIO.CopyFile(GetBackup(i + 1), GetBackup(i));
			else
				FileIO.DeleteFile(GetBackup(i));
		}

		FileIO.DeleteFile(GetBackup(BACKUPS));
		Save(war);
		return war;
	}
}
