//! On Station: every task the mission knows, and which of them comes next. Tasks of the last playthroughs wait
//! until all others have had their turn, and one playthrough mixes the kinds as far as it can.
class WADE_OS_TaskBook
{
	protected ref WADE_OS_History m_History = new WADE_OS_History();
	protected ref array<typename> m_aTypes = {};
	//! One sample of every task that can still come, the best choice first.
	protected ref array<ref WADE_OS_Task> m_aOrder = {};
	protected ref set<string> m_Tried = new set<string>();
	protected ref set<int> m_Kinds = new set<int>();

	//------------------------------------------------------------------------------------------------
	void Load()
	{
		m_History.Load();
		m_aTypes.Clear();
		m_aOrder.Clear();
		WADE_OS_TaskList.Fill(m_aTypes);
		array<float> scores = {};
		foreach (typename type : m_aTypes)
		{
			ref WADE_OS_Task task = WADE_OS_Task.Cast(type.Spawn());
			if (!task)
				continue;

			float score = Math.RandomFloat01();
			int age = m_History.GetAge(task.m_sKey);
			if (age <= WADE_OS_History.REMEMBERED)
				score = score * 0.5 + age - WADE_OS_History.REMEMBERED - 1;

			int index;
			while (index < scores.Count() && scores[index] > score)
			{
				index++;
			}

			scores.InsertAt(score, index);
			m_aOrder.InsertAt(task, index);
		}
	}

	//------------------------------------------------------------------------------------------------
	int CountTasks()
	{
		return m_aTypes.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Task by its number in the list, for hosts who want to see a certain one. 1 is the first.
	WADE_OS_Task Create(int number)
	{
		if (!m_aTypes.IsIndexValid(number - 1))
			return null;

		return WADE_OS_Task.Cast(m_aTypes[number - 1].Spawn());
	}

	//------------------------------------------------------------------------------------------------
	//! The next candidate. Each call brings another one, first those of a kind the crews have not seen today.
	WADE_OS_Task Propose()
	{
		for (int pass = 0; pass < 2; pass++)
		{
			foreach (WADE_OS_Task task : m_aOrder)
			{
				if (m_Tried.Contains(task.m_sKey))
					continue;

				if (pass == 0 && m_Kinds.Contains(task.m_eKind))
					continue;

				m_Tried.Insert(task.m_sKey);
				return WADE_OS_Task.Cast(task.Type().Spawn());
			}
		}

		// Nothing fits from here. The crews fly on, so the same tasks may fit in a while.
		m_Tried.Clear();
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The task begins: it is out of the choice now and in the next playthroughs.
	void Accept(notnull WADE_OS_Task accepted)
	{
		m_Tried.Clear();
		m_Kinds.Insert(accepted.m_eKind);
		if (m_Kinds.Count() >= 9)
			m_Kinds.Clear();

		for (int i = m_aOrder.Count() - 1; i >= 0; i--)
		{
			if (m_aOrder[i].m_sKey == accepted.m_sKey)
				m_aOrder.RemoveOrdered(i);
		}

		m_History.Remember(accepted.m_sKey);
	}
}
