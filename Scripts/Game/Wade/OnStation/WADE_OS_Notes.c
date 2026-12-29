//! On Station: the places that matter for the current task, by name. Nothing goes on the map: the crews read the
//! grids on the tasking page.
class WADE_OS_Notes
{
	protected ref array<string> m_aNames = {};
	protected ref map<string, vector> m_mPlaces = new map<string, vector>();
	protected ref map<string, string> m_mTexts = new map<string, string>();
	protected bool m_bChanged;

	//------------------------------------------------------------------------------------------------
	//! Writes a place down, or moves it.
	//! \param[in] name used to change, remove or quote it
	void Set(string name, vector place, string text)
	{
		if (!m_aNames.Contains(name))
			m_aNames.Insert(name);

		m_mPlaces.Set(name, place);
		m_mTexts.Set(name, text);
		m_bChanged = true;
	}

	//------------------------------------------------------------------------------------------------
	void Remove(string name)
	{
		int index = m_aNames.Find(name);
		if (index < 0)
			return;

		m_aNames.RemoveOrdered(index);
		m_mPlaces.Remove(name);
		m_mTexts.Remove(name);
		m_bChanged = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Removes everything whose name starts with these letters.
	void Clear(string prefix)
	{
		array<string> names = {};
		names.Copy(m_aNames);
		foreach (string name : names)
		{
			if (name.StartsWith(prefix))
				Remove(name);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool Find(string name, out vector place)
	{
		return m_mPlaces.Find(name, place);
	}

	//------------------------------------------------------------------------------------------------
	//! True once after something has changed.
	bool TakeChange()
	{
		bool changed = m_bChanged;
		m_bChanged = false;
		return changed;
	}

	//------------------------------------------------------------------------------------------------
	//! All places with their grids, for the end of the tasking page.
	string Write(notnull WADE_OS_Sites sites)
	{
		if (m_aNames.IsEmpty())
			return "";

		string page = "<p><b>Grids</b></p>";
		foreach (string name : m_aNames)
		{
			vector place = m_mPlaces.Get(name);
			string text = m_mTexts.Get(name);
			string grid = WADE_OS_Tools.FineGrid(place);
			string near = sites.Near(place);
			page = page + "<p><b>" + text + ":</b> " + grid + ", " + near + "</p>";
		}

		return page;
	}
}
