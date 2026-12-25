class TLP_GunGameStage
{
	string m_sLabel;
	ResourceName m_sWeapon;
	ResourceName m_sAmmo;
	int m_iReserve;
	ResourceName m_sSpall;
}

class TLP_GunGameArsenal
{
	static const ResourceName BAYONET = "{98C79F5FAE12F9B6}Prefabs/Weapons/Attachments/Bayonets/Bayonet_6Kh4.et";
	static const ResourceName BUCKSHOT = "{B0DFDF7AAA9C5D39}Prefabs/Weapons/Magazines/Buckshot 00/BC_Shell_12ga_Buckshot_00.et";
	ref array<ref TLP_GunGameStage> m_aStages = {};

	//------------------------------------------------------------------------------------------------
	bool IsStageItem(ResourceName prefab)
	{
		foreach (TLP_GunGameStage stage : m_aStages)
		{
			if (prefab == stage.m_sWeapon || prefab == stage.m_sAmmo)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Add(string label, ResourceName weapon, ResourceName ammo, int reserve, ResourceName spall = "")
	{
		TLP_GunGameStage stage = new TLP_GunGameStage();
		stage.m_sLabel = label;
		stage.m_sWeapon = weapon;
		stage.m_sAmmo = ammo;
		stage.m_iReserve = reserve;
		stage.m_sSpall = spall;
		m_aStages.Insert(stage);
	}

	//------------------------------------------------------------------------------------------------
	void TLP_GunGameArsenal()
	{
		Add("M16A1", "{F1290C76103E99E6}Prefabs/Weapons/Rifles/M16A1/BC_Rifle_M16A1.et", "{2EBF60EF24B108FC}Prefabs/Weapons/Magazines/Magazine_556x45_STANAG_30rnd_M855_Ball.et", 4);
		Add("AKM", "{995B334262EDDA95}Prefabs/Weapons/Rifles/AKM/BC_Rifle_AKM.et", "{E039E897BD5A339E}Prefabs/Weapons/Magazines/AK/BC_Magazine_762x39_AK_30rnd_Ball.et", 4);
		Add("XM177", "{11066EE3755CAD5B}Prefabs/Weapons/Rifles/XM177/BC_Rifle_XM177.et", "{A6CB2341FEC6FD1A}Prefabs/Weapons/Magazines/XM177E2/BC_Magazine_556x45_XM177_20rnd_M855_Ball.et", 5);
		Add("StG 44", "{63A0A8DBB02DCB60}Prefabs/Weapons/Rifles/STG44/BC_Rifle_STG44.et", "{E6E1D3A5D7E15D27}Prefabs/Weapons/Magazines/STG44/BC_Magazine_792x33_STG44_30rnd_Ball.et", 4);
		Add("M1 Garand", "{8F5A4A44DD1D84D6}Prefabs/Weapons/Rifles/M1 Garand/BC_Rifle_M1_Garand.et", "{6224DDAB578E96C0}Prefabs/Weapons/Magazines/M1 Garand/BC_Clip_8rnd_M1_Garand.et", 6);
		Add("M1 Carbine", "{A314981748872A43}Prefabs/Weapons/Rifles/M1 Carbine/BC_Rifle_M1_Carbine.et", "{8A2D5C9766FE4375}Prefabs/Weapons/Magazines/M1 Carbine/BC_Magazine_30_Carbine_M1_Carbine_15rnd_Ball.et", 5);

		Add("M45", "{DD1BCD7922BBB516}Prefabs/Weapons/Rifles/M45/BC_SMG_M45.et", "{2A9A50C23773AC87}Prefabs/Weapons/Magazines/M45/BC_Magazine_9x19_M45_36rnd_Ball.et", 4);
		Add("M1928A1", "{E3E9CB8B5D3A37AB}Prefabs/Weapons/Rifles/M1928A1/BC_SMG_M1928A1.et", "{1D5D4BC1F0777C9B}Prefabs/Weapons/Magazines/M1928A1/BC_Magazine_45acp_M1928A1_30rnd_Stick.et", 4);
		Add("PPSh-41", "{6AA1C567A2F7F8CE}Prefabs/Weapons/Rifles/PPSh41/BC_SMG_PPSh41.et", "{5587A9FD1C78FE17}Prefabs/Weapons/Magazines/PPSh41/BC_Magazine_762x25_PPSh41_35rnd_Stick.et", 4);

		Add("BAR", "{05D871A0CEE5026F}Prefabs/Weapons/MachineGuns/BAR/BC_BAR_M1918A2.et", "{56B8E1007A30A1C3}Prefabs/Weapons/Magazines/BC_Magazine_30-06_BAR_20rnd_M2.et", 4);
		Add("RPK", "{3BFBE9145E9C40BA}Prefabs/Weapons/MachineGuns/RPK/BC_MG_RPK.et", "{9A0E9828AEEBA8B0}Prefabs/Weapons/Magazines/RPK/BC_Magazine_762x39_RPK_40rnd_Ball.et", 3);
		Add("RPD", "{102AC2A328B1229E}Prefabs/Weapons/MachineGuns/RPD/BC_RPD.et", "{5DAA763DEFF104D7}Prefabs/Weapons/Magazines/BC_Drum_762x39_RPD_100rnd_PS.et", 2);
		Add("M60", "{D182DCDD72BF7E34}Prefabs/Weapons/MachineGuns/M60/MG_M60.et", "{982F5BA41A3738CF}Prefabs/Weapons/Magazines/Box_762x51_M60_100rnd_Ball.et", 2);
		Add("PKM", "{A89BC9D55FFB4CD8}Prefabs/Weapons/MachineGuns/PKM/MG_PKM.et", "{A6737DA00653A39C}Prefabs/Weapons/Magazines/Box_762x54_PK_100rnd_Ball.et", 2);

		Add("RPG-7", "{7A82FE978603F137}Prefabs/Weapons/Launchers/RPG7/Launcher_RPG7.et", "{AD2970F05CE0924F}worlds/TheLocalPub/GunGame_Eden/Prefabs/GG_PG7VM.et", 10, "{7CC1697D08638B5C}Prefabs/Weapons/Ammo/Ammo_Rocket_PG7VM_Spall.et");
		Add("M79 Shorty", "{AEE56E1D665AE0AA}Prefabs/Weapons/Launchers/M79/BC_M79_Shorty.et", "{1663496AE5B9F10B}Prefabs/Weapons/Ammo/Ammo_Grenade_HEDP_M433.et", 10, "{EDC9C1FB7F55A32D}Prefabs/Weapons/Ammo/Ammo_Grenade_HEDP_M433_Spall.et");

		Add("Auto-5", "{792C32A8BCFAF3E7}Prefabs/Weapons/Shotguns/Auto5/BC_Shotgun_Auto5.et", BUCKSHOT, 20);
		Add("M37", "{9E8405BDD24BCF69}Prefabs/Weapons/Shotguns/M37/BC_Shotgun_M37.et", BUCKSHOT, 20);
		Add("Double barrel", "{3C4FB3D9D54B46DF}Prefabs/Weapons/Shotguns/Double Barrel/BC_Shotgun_Double_Barrel.et", BUCKSHOT, 20);

		Add("Mosin PU", "{6545DEABED4759E5}Prefabs/Weapons/Rifles/Mosin/BC_Rifle_Mosin_Nagant_9130_PU.et", "{08DB30914359361E}Prefabs/Weapons/Magazines/BC_Magazine_762x54_Stripper_5rnd_Mosin_Nagant.et", 8);
		Add("M40A1", "{182A93106D779AB2}Prefabs/Weapons/Rifles/M40A1/BC_Rifle_M40a1.et", "{22C83E1BA9DAB053}Prefabs/Weapons/Magazines/BC_Magazine_762x51_M40a1.et", 8);
		Add("Mosin 91/30", "{C1B4F7B87B720EE8}Prefabs/Weapons/Rifles/Mosin/BC_Rifle_Mosin_Nagant_9130.et", "{08DB30914359361E}Prefabs/Weapons/Magazines/BC_Magazine_762x54_Stripper_5rnd_Mosin_Nagant.et", 8);

		Add("M9", "{1353C6EAD1DCFE43}Prefabs/Weapons/Handguns/M9/Handgun_M9.et", "{9C05543A503DB80E}Prefabs/Weapons/Magazines/Magazine_9x19_M9_15rnd_Ball.et", 4);
		Add("Makarov", "{C0F7DD85A86B2900}Prefabs/Weapons/Handguns/PM/Handgun_PM.et", "{8B853CDD11BA916E}Prefabs/Weapons/Magazines/Magazine_9x18_PM_8rnd_Ball.et", 5);

		Add("AK-74 bayonet", "{61A027D592686F20}worlds/TheLocalPub/GunGame_Eden/Prefabs/GG_Bayonet.et", "", 0);
	}
}
