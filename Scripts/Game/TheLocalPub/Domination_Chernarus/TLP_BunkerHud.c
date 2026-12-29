//! One GC capture state per dynamically positioned bunker. The AO ticks only in Game.
class TLP_BunkerHud
{
	protected ref GC_AreaCaptureOptions m_Options = new GC_AreaCaptureOptions();
	protected ref array<ref GC_AreaCaptureState> m_States = {};

	void TLP_BunkerHud()
	{
		m_Options.m_fSeconds = 180;
		m_Options.m_iCheckInterval = 1;
		m_Options.m_iInterruption = 0;
		m_Options.m_bSkipDiscovery = true;
		m_Options.m_bStopAfterFirstChange = true;
	}

	bool IsCaptured(int index)
	{
		return m_States.IsIndexValid(index) && m_States[index].IsCaptured();
	}

	protected void Show(GC_LobbyPlayerController owner, int index)
	{
		float seconds = m_States[index].GetProgress();
		float duration = m_Options.m_fSeconds;
		int number = index + 1;
		int remaining = Math.Max(1, Math.Ceil(duration - seconds));
		string time = string.Format("%1:%2", remaining / 60, (remaining % 60).ToString(2));
		array<string> titles = {string.Format("CAPTURING BUNKER %1", number)};
		array<string> left = {""};
		array<string> right = {"COAL"};
		array<string> states = {time};
		array<vector> bars = {Vector(0, Math.Clamp(seconds / duration, 0, 1), 1)};
		array<bool> dual = {false};
		owner.GC_SendCaptureHud(titles, left, right, states, bars, dual);
	}

	void Reset()
	{
		m_States.Clear();
		array<GC_RadiusAreaEntity> empty = {};
		Update(empty, 0);
	}

	void Update(array<GC_RadiusAreaEntity> areas, int age)
	{
		if (!Replication.IsServer())
			return;

		while (m_States.Count() < areas.Count())
			m_States.Insert(new GC_AreaCaptureState());

		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		array<int> inside = {};
		array<bool> coalition = {};
		array<bool> other = {};
		coalition.Resize(areas.Count());
		other.Resize(areas.Count());

		// Only connected GC players with a living body participate. AI and
		// spectators neither advance nor contest the original player-only rule.
		foreach (int id : ids)
		{
			int index = -1;
			GC_LobbyPlayerController owner = GC_LobbyPlayerController.Cast(players.GetPlayerController(id));
			if (owner)
			{
				SCR_ChimeraCharacter body = owner.GetPlayingCharacter();
				if (body)
				{
					foreach (int i, GC_RadiusAreaEntity area : areas)
					{
						if (!area || IsCaptured(i) || vector.Distance(body.GetOrigin(), area.GetOrigin()) > area.GetRadius())
							continue;
						if (body.GetFactionKey() == "COAL")
						{
							coalition[i] = true;
							index = i;
						}
						else
							other[i] = true;
						break;
					}
				}
			}
			inside.Insert(index);
		}

		foreach (int i, GC_AreaCaptureState state : m_States)
		{
			if (state.IsCaptured())
				continue;
			state.Sample(m_Options, coalition[i] && !other[i], age);
			if (state.IsCaptured())
				PrintFormat("Domination | GC bunker %1 captured at AO second %2", i + 1, age);
		}

		array<string> empty = {};
		array<vector> bars = {};
		array<bool> dual = {};
		foreach (int playerIndex, int playerId : ids)
		{
			GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(players.GetPlayerController(playerId));
			if (!controller)
				continue;
			int bunker = inside[playerIndex];
			if (bunker >= 0 && !IsCaptured(bunker))
				Show(controller, bunker);
			else
				controller.GC_SendCaptureHud(empty, empty, empty, empty, bars, dual);
		}
	}
}
