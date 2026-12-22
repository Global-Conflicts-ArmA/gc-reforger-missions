//! One player's tally for the end screen.
class WADE_ShameEntry
{
	string m_sName;
	ref WADE_ShameVictims m_TeamKills = new WADE_ShameVictims();
	ref WADE_ShameVictims m_Civilians = new WADE_ShameVictims();
}

//! Who one player killed, in order, counting repeats of the same name.
class WADE_ShameVictims
{
	int m_iTotal;
	ref array<string> m_aNames = {};
	ref array<int> m_aCounts = {};

	//------------------------------------------------------------------------------------------------
	void Add(string name)
	{
		m_iTotal++;
		int index = m_aNames.Find(name);
		if (index < 0)
		{
			m_aNames.Insert(name);
			m_aCounts.Insert(1);
			return;
		}
		m_aCounts[index] = m_aCounts[index] + 1;
	}

	//------------------------------------------------------------------------------------------------
	//! One name per line, with a tab and a number after repeated names. Names past the limit are left out; the total still counts them.
	string Pack(int limit)
	{
		string packed;
		foreach (int i, string name : m_aNames)
		{
			if (i >= limit)
				break;
			if (i > 0)
				packed += "\n";
			packed += name;
			if (m_aCounts[i] > 1)
				packed += "\t" + m_aCounts[i].ToString();
		}
		return packed;
	}
}

//! One column as sent to clients, worst offender first.
class WADE_ShameList
{
	int m_iKillers;
	ref array<string> m_aNames = {};
	ref array<int> m_aCounts = {};
	ref array<string> m_aVictims = {};

	//------------------------------------------------------------------------------------------------
	void Set(int killers, notnull array<string> names, notnull array<int> counts, notnull array<string> victims)
	{
		m_iKillers = killers;
		m_aNames.Copy(names);
		m_aCounts.Copy(counts);
		m_aVictims.Copy(victims);
	}

	//------------------------------------------------------------------------------------------------
	void Save(ScriptBitWriter writer)
	{
		writer.WriteInt(m_iKillers);
		writer.WriteInt(m_aNames.Count());
		foreach (int i, string name : m_aNames)
		{
			writer.WriteString(name);
			writer.WriteInt(m_aCounts[i]);
			writer.WriteString(m_aVictims[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool Load(ScriptBitReader reader)
	{
		int rows;
		if (!reader.ReadInt(m_iKillers) || !reader.ReadInt(rows))
			return false;
		m_aNames.Clear();
		m_aCounts.Clear();
		m_aVictims.Clear();
		for (int i = 0; i < rows; i++)
		{
			string name, victims;
			int count;
			if (!reader.ReadString(name) || !reader.ReadInt(count) || !reader.ReadString(victims))
				return false;
			m_aNames.Insert(name);
			m_aCounts.Insert(count);
			m_aVictims.Insert(victims);
		}
		return true;
	}
}

[ComponentEditorProps(category: "GC Missions/Wade", description: "Lists team killers and civilian killers on screen for the last seconds of the ending countdown.")]
class WADE_ShameBoardComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Add to a mission's GC_LobbyGameMode. The server tallies kills during the match and sends the list once an
//! ending countdown starts. Each client shows it from the lobby's own countdown, whichever script or admin
//! started it, so extending or cancelling the ending also hides the screen.
class WADE_ShameBoardComponent : SCR_BaseGameModeComponent
{
	[Attribute("10", UIWidgets.EditBox, "Seconds before the debrief at which the screen appears.", params: "1 120")]
	protected int m_iSeconds;

	[Attribute("CIV", UIWidgets.EditBox, "Faction whose members count as civilians.")]
	protected FactionKey m_sCivilianFaction;

	protected ref map<string, ref WADE_ShameEntry> m_mEntries = new map<string, ref WADE_ShameEntry>();
	protected ref set<EntityID> m_CountedVictims = new set<EntityID>();
	protected int m_iSentGeneration = -1;
	protected bool m_bChanged;

	protected ref WADE_ShameList m_TeamKills = new WADE_ShameList();
	protected ref WADE_ShameList m_Civilians = new WADE_ShameList();
	protected int m_iReceivedGeneration = -1;
	protected Widget m_wBoard;

	protected static const ResourceName BOARD_LAYOUT = "{5C1E7A90D3B24F68}UI/layouts/Wade/WADE_ShameBoard.layout";
	protected static const ResourceName ROW_LAYOUT = "{8F42B6D11E7C4A35}UI/layouts/Wade/WADE_ShameRow.layout";
	protected static const int MAX_ROWS = 9;
	protected static const int MAX_VICTIMS = 12;
	protected static const int NAME_HEIGHT = 48;
	protected static const int LINE_HEIGHT = 28;
	protected static const int LINE_CHARACTERS = 54;
	protected static const int UPDATE_MS = 250;
	protected static const float UNEXPLAINED_DEATH_SECONDS = 300;

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode() || GC_LobbyGameMode.GetGameMode() != GetOwner())
			return;

		// This event runs before the lobby's own statistics forget the victim's last attacker.
		if (Replication.IsServer())
			m_pGameMode.GetOnControllableDestroyed().Insert(OnCharacterKilled);
		GetGame().GetCallqueue().CallLater(Tick, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;
		if (Replication.IsServer())
			SendList(manager);
		if (RplSession.Mode() != RplMode.Dedicated)
			UpdateScreen(manager);
	}

	//------------------------------------------------------------------------------------------------
	//! Same credit rules as the lobby debrief: a player who bleeds out, or dies with no other killer,
	//! counts against whoever hit them last.
	protected void OnCharacterKilled(notnull SCR_InstigatorContextData data)
	{
		if (!Replication.IsServer() || m_pGameMode.GetState() != SCR_EGameModeState.GAME)
			return;
		IEntity victim = data.GetVictimEntity();
		if (!ChimeraCharacter.Cast(victim) || victim.FindComponent(GC_LobbySpectatorBodyComponent)
			|| m_CountedVictims.Contains(victim.GetID()))
			return;
		m_CountedVictims.Insert(victim.GetID());

		string victimFaction = FactionOf(victim);
		int killerId = data.GetKillerPlayerID();
		IEntity killer = data.GetKillerEntity();
		bool unexplained = killer == victim || (!killer && killerId <= 0);

		GC_SessionEvent hit = LastHit(victim, unexplained);
		if (hit)
		{
			if (hit.m_sActorKind == "player")
				AddKill(hit.m_sActor, hit.m_sActorName, hit.m_sActorFaction, victimFaction, VictimName(data));
			return;
		}

		if (unexplained || killerId <= 0 || killerId == data.GetVictimPlayerID())
			return;
		if (data.GetInstigator() && data.GetInstigator().GetInstigatorType() == InstigatorType.INSTIGATOR_GM)
			return;

		string killerFaction = FactionOf(killer);
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		// The killer's body can be gone, for example when a grenade outlives its thrower.
		if (killerFaction.IsEmpty() && manager && manager.GetPlayerFaction(killerId))
			killerFaction = manager.GetPlayerFaction(killerId).GetFactionKey();
		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(killerId);
		if (identity.IsEmpty())
			identity = "player:" + killerId.ToString();
		AddKill(identity, GetGame().GetPlayerManager().GetPlayerName(killerId), killerFaction, victimFaction, VictimName(data));
	}

	//------------------------------------------------------------------------------------------------
	//! The hit that explains a delayed death, or null when the engine's killer should be used.
	protected GC_SessionEvent LastHit(IEntity victim, bool unexplained)
	{
		GC_SessionLogComponent logs = GC_SessionLogComponent.GetInstance();
		if (!logs)
			return null;
		GC_SessionEvent hit = logs.GetLastMeaningfulDamage(victim);
		if (!hit)
			return null;
		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(victim.FindComponent(SCR_CharacterDamageManagerComponent));
		if (damage && damage.GetBloodHitZone() && damage.GetBloodHitZone().GetDamageState() == ECharacterBloodState.DESTROYED)
			return hit;
		// An old, treated wound should not blame anyone for a later accident.
		if (unexplained && logs.GetSessionMilliseconds() * 0.001 - hit.m_fSeconds <= UNEXPLAINED_DEATH_SECONDS)
			return hit;
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddKill(string identity, string name, string killerFaction, string victimFaction, string victimName)
	{
		if (identity.IsEmpty() || killerFaction.IsEmpty() || victimFaction.IsEmpty())
			return;
		bool civilian = victimFaction == m_sCivilianFaction;
		// Civilian players fighting each other are not shamed; mission rules can allow it.
		if (killerFaction == m_sCivilianFaction || (!civilian && killerFaction != victimFaction))
			return;

		WADE_ShameEntry entry = m_mEntries.Get(identity);
		if (!entry)
		{
			entry = new WADE_ShameEntry();
			m_mEntries.Set(identity, entry);
		}
		if (!name.IsEmpty())
			entry.m_sName = name;
		if (civilian)
			entry.m_Civilians.Add(victimName);
		else
			entry.m_TeamKills.Add(victimName);
		m_bChanged = true;
		PrintFormat("WADE | Shame board: %1 team kills=%2 civilians=%3", entry.m_sName, entry.m_TeamKills.m_iTotal, entry.m_Civilians.m_iTotal);
	}

	//------------------------------------------------------------------------------------------------
	//! Player name, or the soldier's or civilian's own name marked as AI.
	protected string VictimName(notnull SCR_InstigatorContextData data)
	{
		string name;
		if (data.GetVictimPlayerID() > 0)
			name = GetGame().GetPlayerManager().GetPlayerName(data.GetVictimPlayerID());
		if (!name.IsEmpty())
			return name;

		CharacterIdentityComponent identity = CharacterIdentityComponent.Cast(data.GetVictimEntity().FindComponent(CharacterIdentityComponent));
		if (identity && identity.GetIdentity())
			name = identity.GetIdentity().GetName() + " " + identity.GetIdentity().GetSurname();
		name.TrimInPlace();
		if (name.IsEmpty())
			return "AI";
		return name + " (AI)";
	}

	//------------------------------------------------------------------------------------------------
	protected string FactionOf(IEntity entity)
	{
		if (!entity)
			return string.Empty;
		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(entity.FindComponent(FactionAffiliationComponent));
		if (!affiliation || !affiliation.GetAffiliatedFaction())
			return string.Empty;
		return affiliation.GetAffiliatedFaction().GetFactionKey();
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the list when a countdown starts and again if someone adds to it before the debrief.
	protected void SendList(GC_LobbyManager manager)
	{
		if (manager.GetEndingRemaining() <= 0)
			return;
		int generation = manager.GetEndingGeneration();
		if (generation == m_iSentGeneration && !m_bChanged)
			return;
		m_iSentGeneration = generation;
		m_bChanged = false;

		WADE_ShameList teamKills = Rank(false);
		WADE_ShameList civilians = Rank(true);
		Rpc(RpcDo_List, generation, teamKills.m_iKillers, teamKills.m_aNames, teamKills.m_aCounts, teamKills.m_aVictims);
		Rpc(RpcDo_CivilianList, civilians.m_iKillers, civilians.m_aNames, civilians.m_aCounts, civilians.m_aVictims);
		// The server keeps a copy for its own screen and for players who join during the countdown.
		RpcDo_List(generation, teamKills.m_iKillers, teamKills.m_aNames, teamKills.m_aCounts, teamKills.m_aVictims);
		RpcDo_CivilianList(civilians.m_iKillers, civilians.m_aNames, civilians.m_aCounts, civilians.m_aVictims);
	}

	//------------------------------------------------------------------------------------------------
	//! Worst offenders first.
	protected WADE_ShameList Rank(bool civilians)
	{
		array<WADE_ShameEntry> ranked = {};
		array<int> totals = {};
		foreach (string identity, WADE_ShameEntry entry : m_mEntries)
		{
			int total = VictimsOf(entry, civilians).m_iTotal;
			if (total <= 0)
				continue;
			int index;
			while (index < totals.Count() && totals[index] >= total)
				index++;
			if (index == totals.Count())
			{
				ranked.Insert(entry);
				totals.Insert(total);
			}
			else
			{
				ranked.InsertAt(entry, index);
				totals.InsertAt(total, index);
			}
		}

		WADE_ShameList list = new WADE_ShameList();
		list.m_iKillers = ranked.Count();
		for (int i = 0; i < Math.Min(ranked.Count(), MAX_ROWS); i++)
		{
			list.m_aNames.Insert(ranked[i].m_sName);
			list.m_aCounts.Insert(totals[i]);
			list.m_aVictims.Insert(VictimsOf(ranked[i], civilians).Pack(MAX_VICTIMS));
		}
		return list;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_ShameVictims VictimsOf(notnull WADE_ShameEntry entry, bool civilians)
	{
		if (civilians)
			return entry.m_Civilians;
		return entry.m_TeamKills;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_List(int generation, int killers, array<string> names, array<int> counts, array<string> victims)
	{
		m_iReceivedGeneration = generation;
		m_TeamKills.Set(killers, names, counts, victims);
		if (m_wBoard)
			FillBoard();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_CivilianList(int killers, array<string> names, array<int> counts, array<string> victims)
	{
		m_Civilians.Set(killers, names, counts, victims);
		if (m_wBoard)
			FillBoard();
	}

	//------------------------------------------------------------------------------------------------
	override bool RplSave(ScriptBitWriter writer)
	{
		if (!super.RplSave(writer))
			return false;
		writer.WriteInt(m_iReceivedGeneration);
		m_TeamKills.Save(writer);
		m_Civilians.Save(writer);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		if (!super.RplLoad(reader))
			return false;
		return reader.ReadInt(m_iReceivedGeneration) && m_TeamKills.Load(reader) && m_Civilians.Load(reader);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateScreen(GC_LobbyManager manager)
	{
		float remaining = manager.GetEndingRemaining();
		if (remaining <= 0 || remaining > m_iSeconds || m_iReceivedGeneration != manager.GetEndingGeneration())
		{
			CloseBoard();
			return;
		}
		if (m_wBoard)
			return;
		m_wBoard = GetGame().GetWorkspace().CreateWidgets(BOARD_LAYOUT, GetGame().GetWorkspace());
		if (m_wBoard)
			FillBoard();
	}

	//------------------------------------------------------------------------------------------------
	protected void FillBoard()
	{
		FillColumn(m_wBoard.FindAnyWidget("TeamKillRows"), m_TeamKills);
		FillColumn(m_wBoard.FindAnyWidget("CivilianRows"), m_Civilians);
	}

	//------------------------------------------------------------------------------------------------
	protected void FillColumn(Widget rows, notnull WADE_ShameList list)
	{
		if (!rows)
			return;
		while (rows.GetChildren())
			rows.GetChildren().RemoveFromHierarchy();

		if (list.m_aNames.IsEmpty())
		{
			AddRow(rows, "Nobody");
			return;
		}
		// A short list has room to name more victims.
		int lines = 1;
		if (list.m_aNames.Count() <= 5)
			lines = 3;
		else if (list.m_aNames.Count() <= 7)
			lines = 2;
		foreach (int i, string name : list.m_aNames)
			AddRow(rows, name, list.m_aCounts[i], VictimText(list.m_aVictims[i], list.m_aCounts[i], lines * LINE_CHARACTERS));
		if (list.m_iKillers > list.m_aNames.Count())
			AddRow(rows, string.Format("%1 more", list.m_iKillers - list.m_aNames.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Names as many victims as fit, for example "Killed Smith x2, Jones and 3 more".
	protected string VictimText(string packed, int total, int limit)
	{
		array<string> names = {};
		packed.Split("\n", names, true);
		string text;
		int named;
		foreach (string name : names)
		{
			int repeats = 1;
			array<string> parts = {};
			name.Split("\t", parts, true);
			string shown = Translate(parts[0]);
			if (parts.Count() > 1)
			{
				repeats = parts[1].ToInt();
				shown += " x" + parts[1];
			}
			if (named > 0 && text.Length() + shown.Length() + 14 > limit)
				break;
			if (named > 0)
				text += ", ";
			else
				text = "Killed ";
			text += shown;
			named += repeats;
		}
		if (total > named)
			text += string.Format(" and %1 more", total - named);
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! AI names can be text keys, which each player's game shows in its own language.
	protected string Translate(string name)
	{
		if (!name.Contains("#"))
			return name;
		array<string> words = {};
		name.Split(" ", words, true);
		string text;
		foreach (int i, string word : words)
		{
			if (i > 0)
				text += " ";
			if (word.StartsWith("#"))
				word = WidgetManager.Translate(word);
			text += word;
		}
		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddRow(Widget rows, string name, int count = 0, string victims = "")
	{
		SizeLayoutWidget row = SizeLayoutWidget.Cast(GetGame().GetWorkspace().CreateWidgets(ROW_LAYOUT, rows));
		if (!row)
			return;
		TextWidget.Cast(row.FindAnyWidget("ShameName")).SetText(name);
		if (count > 0)
			TextWidget.Cast(row.FindAnyWidget("ShameCount")).SetText(count.ToString());
		if (victims.IsEmpty())
			return;
		TextWidget.Cast(row.FindAnyWidget("ShameVictims")).SetText(victims);
		int lines = (victims.Length() + LINE_CHARACTERS - 1) / LINE_CHARACTERS;
		row.SetHeightOverride(NAME_HEIGHT + lines * LINE_HEIGHT);
	}

	//------------------------------------------------------------------------------------------------
	protected void CloseBoard()
	{
		if (m_wBoard)
			m_wBoard.RemoveFromHierarchy();
		m_wBoard = null;
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick);
		if (m_pGameMode)
			m_pGameMode.GetOnControllableDestroyed().Remove(OnCharacterKilled);
		CloseBoard();
		super.OnDelete(owner);
	}
}
