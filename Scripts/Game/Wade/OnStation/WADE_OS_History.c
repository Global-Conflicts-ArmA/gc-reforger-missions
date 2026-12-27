//! On Station: remembers on the server's disk which tasks the last playthroughs had, so none of them comes back
//! soon. One line per playthrough, newest last. Without a writable disk the choice is simply random.
class WADE_OS_History
{
	protected static const string FILE = "$profile:WADE_OnStation_History.txt";
	//! A task may come back after this many other playthroughs.
	static const int REMEMBERED = 10;

	protected ref array<string> m_aGames = {};
	protected ref array<string> m_aNow = {};

	//------------------------------------------------------------------------------------------------
	void Load()
	{
		m_aGames.Clear();
		if (!FileIO.FileExists(FILE))
			return;

		FileHandle file = FileIO.OpenFile(FILE, FileMode.READ);
		if (!file)
			return;

		string line;
		while (file.ReadLine(line) >= 0)
		{
			line.TrimInPlace();
			if (!line.IsEmpty())
				m_aGames.Insert(line);
		}

		file.Close();
	}

	//------------------------------------------------------------------------------------------------
	//! Playthroughs since a task was last played. 1 is the playthrough before this one; a large number means it was
	//! not played in living memory.
	int GetAge(string key)
	{
		int count = m_aGames.Count();
		for (int i = count - 1; i >= 0; i--)
		{
			array<string> keys = {};
			m_aGames[i].Split(" ", keys, true);
			if (keys.Contains(key))
				return count - i;
		}

		return int.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Called when a task starts, not when it ends: a crew that quits halfway has seen it all the same.
	void Remember(string key)
	{
		if (m_aNow.Contains(key))
			return;

		m_aNow.Insert(key);
		Save();
	}

	//------------------------------------------------------------------------------------------------
	protected void Save()
	{
		FileHandle file = FileIO.OpenFile(FILE, FileMode.WRITE);
		if (!file)
		{
			PrintFormat("WADE_OS | Cannot write %1, tasks may repeat sooner", FILE, level: LogLevel.WARNING);
			return;
		}

		int count = m_aGames.Count();
		for (int i = Math.Max(count - REMEMBERED * 3, 0); i < count; i++)
		{
			file.WriteLine(m_aGames[i]);
		}

		file.WriteLine(string.Join(" ", m_aNow, true));
		file.Close();
	}
}
