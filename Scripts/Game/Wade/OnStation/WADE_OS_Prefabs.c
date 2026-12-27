//! On Station: every prefab the mission spawns from script, in one place. The header lists the addons these
//! come from, because a script spawn is invisible to GC's mission scanner.
class WADE_OS_Prefabs
{
	// Orders for AI groups
	static const ResourceName MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	static const ResourceName PATROL = "{22A875E30470BD4F}Prefabs/AI/Waypoints/AIWaypoint_Patrol.et";
	static const ResourceName SEARCH = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	static const ResourceName DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	static const ResourceName GROUP = "{000CD338713F2B5A}Prefabs/AI/Groups/Group_Base.et";

	// Smoke that marks places, and what burns
	static const ResourceName SMOKE_WHITE = "{40C0A024A03047EE}Prefabs/Editor/EffectsModuleEntities/EffectModule_Particle_Smoke_White.et";
	static const ResourceName SMOKE_RED = "{002FEEDB0213777D}Prefabs/Editor/EffectsModuleEntities/EffectModule_Particle_Smoke_Red.et";
	static const ResourceName SMOKE_GREEN = "{8EC855526AC1208D}Prefabs/Editor/EffectsModuleEntities/EffectModule_Particle_Smoke_Green.et";
	static const ResourceName SMOKE_YELLOW = "{E57514E340784F3E}Prefabs/Editor/EffectsModuleEntities/EffectModule_Particle_Smoke_Yellow.et";
	static const ResourceName SMOKE_PURPLE = "{6A095A361BB75EB6}Prefabs/Editor/EffectsModuleEntities/EffectModule_Particle_Smoke_Purple.et";
	static const ResourceName FIRE_SMALL = "{69FD426F75925339}Prefabs/Weapons/Warheads/Fires/Fire_Generic_Small.et";
	static const ResourceName FIRE_MEDIUM = "{D4D4E341EA4371A3}Prefabs/Weapons/Warheads/Fires/Fire_Generic_Medium.et";
	static const ResourceName FIRE_LARGE = "{342AA153837E89E5}Prefabs/Weapons/Warheads/Fires/Fire_Generic_Large.et";
	static const ResourceName BLAST_SMALL = "{2F690C7C59FB4DBF}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Small.et";
	static const ResourceName BLAST_MEDIUM = "{564D57EA34A75775}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Medium.et";
	static const ResourceName BLAST_LARGE = "{72BEEF40AF179763}Prefabs/Weapons/Warheads/Explosions/Explosion_Tnt_Large.et";
	static const ResourceName BLAST_FUEL = "{8BC4C95E01FC9BD3}Prefabs/Weapons/Warheads/Explosions/Explosion_Fuel_Large.et";
	static const ResourceName BLAST_FUEL_SMALL = "{B7C039735B4254A5}Prefabs/Weapons/Warheads/Explosions/Explosion_Fuel_Medium.et";
	static const ResourceName BLAST_AMMO = "{BCE4E0823FCFBCB7}Prefabs/Weapons/Warheads/Explosions/Explosion_AmmoRack_Large.et";
	static const ResourceName BLAST_AMMO_SMALL = "{7E091BB73AC18ED0}Prefabs/Weapons/Warheads/Explosions/Explosion_AmmoRack_Medium.et";
	static const ResourceName FLARE_WHITE = "{DD82A3F3C81F45E1}Prefabs/Weapons/Ammo/FlareEffect_82mm_S832S_White_EffectModule.et";
	static const ResourceName FLARE_RED = "{7B321E338CEFF921}Prefabs/Weapons/Ammo/FlareEffect_40mm_M662_Red_EffectModule.et";
	static const ResourceName FLARE_GREEN = "{85BFF44697C474CF}Prefabs/Weapons/Ammo/FlareEffect_40mm_M661_Green_EffectModule.et";
	static const ResourceName SHELL_81 = "{8AEB3E3846780747}Prefabs/Weapons/Ammo/Ammo_Shell_81mm_HE_M821_EffectModule.et";
	static const ResourceName SHELL_82 = "{98EC9C526AFBA282}Prefabs/Weapons/Ammo/Ammo_Shell_82mm_HE_O832DU.et";

	// U.S. Army
	static const ResourceName US_LEADER = "{880C5D691FD13F6E}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_SL.et";
	static const ResourceName US_TEAM_LEADER = "{8FCBA738795785AD}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_TL.et";
	static const ResourceName US_RIFLEMAN = "{9158BEDAA956CF50}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_Rifleman.et";
	static const ResourceName US_AUTORIFLEMAN = "{E584AC762D559D7D}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_AR.et";
	static const ResourceName US_GRENADIER = "{E851D257DAE2F457}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_GL.et";
	static const ResourceName US_LAUNCHER = "{B9D639F7612A91A6}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_LAT.et";
	static const ResourceName US_HEAVY_LAUNCHER = "{AEE605ABAC616BC3}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_HAT.et";
	static const ResourceName US_MACHINE_GUNNER = "{B793726C431A899E}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_MG.et";
	static const ResourceName US_ASSISTANT = "{FE318D512CEDFDC2}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_AMG.et";
	static const ResourceName US_MEDIC = "{28B7DDB2C31820F5}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_Medic.et";
	static const ResourceName US_OFFICER = "{1112E4F002360EFE}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_PL.et";
	static const ResourceName US_RADIOMAN = "{A815B4D520C61944}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_RTO.et";
	static const ResourceName US_MARKSMAN = "{8131B46D0D95D157}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_Rifleman_DMR.et";
	static const ResourceName US_SERGEANT = "{2AAD1D0F3972CC47}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_Sergeant.et";
	static const ResourceName US_CREWMAN = "{9FA8EA484A66D014}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2020/Army Infantry/Character_RHS_USA_Crewman.et";
	static const ResourceName US_PILOT = "{4F478BEF35E18EFC}Prefabs/Characters/Factions/BLUFOR/RHS_USAF/2025/Marines/Woodland/Character_2025_USMC_Pilot.et";

	// Russian infantry
	static const ResourceName RU_LEADER = "{725760D740B6846E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_SL.et";
	static const ResourceName RU_RIFLEMAN = "{3460EFDE6FFC22B7}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_Rifleman.et";
	static const ResourceName RU_AUTORIFLEMAN = "{1FDF91C87232267D}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AR.et";
	static const ResourceName RU_MACHINE_GUNNER = "{4DC84FD21C7D329E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_MG.et";
	static const ResourceName RU_ASSISTANT = "{34335286227B9289}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AMG.et";
	static const ResourceName RU_LAUNCHER = "{C777F8090BBB3821}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AT.et";
	static const ResourceName RU_LAUNCHER_ASSISTANT = "{BE8CE55D35BD9836}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_AAT.et";
	static const ResourceName RU_MEDIC = "{F559FF9DA7FF3BE9}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_Medic.et";
	static const ResourceName RU_SERGEANT = "{6DF0DC3969D62685}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_PSG.et";
	static const ResourceName RU_OFFICER = "{EB49D94E5D51B5FE}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_PL.et";
	static const ResourceName RU_COMMANDER = "{9FEAD24D8697D5C0}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CoyL.et";
	static const ResourceName RU_RADIOMAN = "{62176B022E50760F}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_RTO.et";
	static const ResourceName RU_SHARPSHOOTER = "{C6CC94E52CE7E287}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_Sharpshooter.et";
	static const ResourceName RU_DRIVER = "{B53700BBF8DC1401}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewDriver.et";
	static const ResourceName RU_GUNNER = "{521CA75BD02B1DAC}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_CrewGunner.et";
	static const ResourceName RU_MORTARMAN = "{902059922A46F34D}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_MortarCrew.et";
	static const ResourceName RU_MORTAR_LEADER = "{7E7036EE486ECF5E}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/2008/MSV/Character_AFRF_2008_MortarL.et";

	// Separatists
	static const ResourceName SEP_LEADER = "{4C362B06571604F9}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_SL.et";
	static const ResourceName SEP_RIFLEMAN = "{917322E3B14A77B7}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_Rifleman.et";
	static const ResourceName SEP_AUTORIFLEMAN = "{1559CC3DA0422836}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_AR.et";
	static const ResourceName SEP_MACHINE_GUNNER = "{73A904030BDDB209}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_MG.et";
	static const ResourceName SEP_GRENADIER = "{188CB21C57F5411C}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_GL.et";
	static const ResourceName SEP_LAUNCHER = "{F916B3D81C1BB8B6}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_AT.et";
	static const ResourceName SEP_MEDIC = "{CB27EDA5465F0582}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_Medic.et";
	static const ResourceName SEP_SERGEANT = "{FC2A26B65689D91D}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_PSG.et";
	static const ResourceName SEP_OFFICER = "{E1CF84BB8F21BBB5}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_PL.et";
	static const ResourceName SEP_SHARPSHOOTER = "{78EF9F722E522CCF}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_Sharpshooter.et";
	static const ResourceName SEP_TEAM_LEADER = "{7F16C773F44030E6}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_TL.et";
	static const ResourceName SEP_CREWMAN = "{D0448B34C8BB43D9}Prefabs/Characters/Factions/OPFOR/GC_SEPARATIST/2020/Character_SEP_Crew.et";

	// Civilians
	static const ResourceName CIV_ANY = "{22E43956740A6794}Prefabs/Characters/Factions/CIV/GenericCivilians/Character_CIV_Randomized.et";
	static const ResourceName CIV_WORKER = "{D97EAE64721478F3}Prefabs/Characters/Factions/CIV/ConstructionWorker/Character_CIV_ConstructionWorker_Randomized.et";
	static const ResourceName CIV_DOCKER = "{5882AE7A4543AFB4}Prefabs/Characters/Factions/CIV/Dockworker/Character_CIV_Dockworker_Randomized.et";
	static const ResourceName CIV_BUSINESSMAN = "{B3AB6D12D247DDB5}Prefabs/Characters/Factions/CIV/Businessman/Character_CIV_Businessman_Randomized.et";
	static const ResourceName CIV_CAR = "{128253A267BE9424}Prefabs/Vehicles/Wheeled/S105/S105_randomized.et";
	static const ResourceName CIV_VAN = "{49C909AFD66E90A1}Prefabs/Vehicles/Wheeled/S1203/S1203_transport_randomized.et";
	static const ResourceName CIV_CARGO_VAN = "{5729759DD092B0F7}Prefabs/Vehicles/Wheeled/S1203/S1203_cargo_randomized.et";
	static const ResourceName CIV_JEEP = "{57A441224AC02CF3}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_covered_CIV_Randomized.et";
	static const ResourceName CIV_BUS = "{767D49C35F87DC1A}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_cargo_CIV_randomized.et";
	static const ResourceName CIV_TRUCK = "{66241E0CEDFCEDFF}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_transport_covered_CIV_orange.et";
	static const ResourceName CIV_TANKER = "{4A59DAEFE645E8A0}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_tanker_CIV_orange.et";

	// U.S. vehicles
	static const ResourceName US_TRUCK = "{81FDAD5EB644CC3D}Prefabs/Vehicles/Wheeled/M923A1/M923A1_transport_covered.et";
	static const ResourceName US_TRUCK_OPEN = "{F1FBD0972FA5FE09}Prefabs/Vehicles/Wheeled/M923A1/M923A1_transport.et";
	static const ResourceName US_TRUCK_AMMO = "{92264FF932676C13}Prefabs/Vehicles/Wheeled/M923A1/M923A1_ammo.et";
	static const ResourceName US_TRUCK_FUEL = "{2BE1F8B9299B67C1}Prefabs/Vehicles/Wheeled/M923A1/M923A1_tanker.et";
	static const ResourceName US_TRUCK_REPAIR = "{A042ACE5C2B13206}Prefabs/Vehicles/Wheeled/M923A1/M923A1_repair.et";
	static const ResourceName US_TRUCK_COMMAND = "{36BDCC88B17B3BFA}Prefabs/Vehicles/Wheeled/M923A1/M923A1_command.et";
	static const ResourceName US_HUMVEE = "{CC55611936C21F25}Prefabs/Vehicles/Wheeled/M998/M1025_USAF.et";
	static const ResourceName US_HUMVEE_ARMED = "{3277F8B1FA06A2BC}Prefabs/Vehicles/Wheeled/M998/M1025_armed_M2HB_USAF.et";
	static const ResourceName US_HUMVEE_CARGO = "{B4FB836E882E1A05}Prefabs/Vehicles/Wheeled/M998/M998_USAF.et";
	static const ResourceName US_HUMVEE_COVERED = "{923F0A979CE79ACD}Prefabs/Vehicles/Wheeled/M998/M998_covered_USAF.et";
	static const ResourceName US_AMBULANCE = "{4E3A86638BFF9FC6}Prefabs/Vehicles/Wheeled/M998/M997_maxi_ambulance_USAF.et";
	static const ResourceName US_GUNTRUCK = "{03708F7E58BB7A54}Prefabs/Vehicles/Wheeled/M998/M1151/M2HB/GC_M1151_armed_M2HB.et";
	static const ResourceName US_BLACKHAWK = "{420562B2B5D106C3}Prefabs/Vehicles/Helicopters/AUS_MH60/AUS_UH60_unarmed.et";
	static const ResourceName US_BLACKHAWK_MEDICAL = "{847A4C8E73A7C186}Prefabs/Vehicles/Helicopters/AUS_MH60/AUS_UH60_Medical.et";
	static const ResourceName US_BLACKHAWK_WRECK = "{8101DFCCD592F876}Prefabs/Props/Wrecks/H60_Wrecks/AUS_Wreck_H60.et";
	static const ResourceName US_STRYKER = "{126A563BC651CB66}Prefabs/Vehicles/Wheeled/Stryker/M1126/CROWS/MK19/Stryker_CROWS_Cage_MK19.et";

	// Enemy vehicles
	static const ResourceName RU_TRUCK = "{D9B91FAB817A6033}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_transport_covered.et";
	static const ResourceName RU_TRUCK_OPEN = "{16C1F16C9B053801}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_transport.et";
	static const ResourceName RU_TRUCK_AMMO = "{3336BE330C4F355B}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_ammo.et";
	static const ResourceName RU_TRUCK_FUEL = "{4C81D7ED8F8C0D87}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_tanker.et";
	static const ResourceName RU_TRUCK_COMMAND = "{1BABF6B33DA0AEB6}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_command.et";
	static const ResourceName RU_TRUCK_ZU23 = "{FD109F3702AAB392}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_ZU23.et";
	static const ResourceName RU_JEEP = "{E1A99B5F2DC9B38A}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_Camo.et";
	static const ResourceName RU_JEEP_OPEN = "{03D9932135924AEF}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_Camo_uncovered.et";
	static const ResourceName RU_JEEP_PKM = "{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et";
	static const ResourceName RU_JEEP_AGS = "{3F069520019E9C84}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_AGS.et";
	static const ResourceName RU_VAN = "{01F65EFB8D767A91}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_cargo.et";
	static const ResourceName RU_VAN_TRANSPORT = "{1FBB492E86002BF5}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_transport.et";
	static const ResourceName RU_AMBULANCE = "{43C4AF1EEBD001CE}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_ambulance.et";
	static const ResourceName RU_TIGR = "{6F4D5B56F4905A62}Prefabs/Vehicles/Wheeled/TIGR/Unarmed/GAZ_TIGR_v2_Unarmed_Green.et";
	static const ResourceName RU_TIGR_PKM = "{6B7CD408BDFB94F5}Prefabs/Vehicles/Wheeled/TIGR/PKP/GAZ_TIGR_v2_PKM_Green.et";
	static const ResourceName RU_TIGR_KORD = "{7A16FB788DAD3992}Prefabs/Vehicles/Wheeled/TIGR/KORD/GAZ_TIGR_v2_KORD_Green.et";
	static const ResourceName RU_BRDM = "{9AEDF323A812F9ED}Prefabs/Vehicles/Wheeled/BRDM2/BRDM2_AFRF.et";
	static const ResourceName RU_BTR70 = "{447CFE8D73F95C3E}Prefabs/Vehicles/Wheeled/BTR70/BTR70_AFRF.et";
	static const ResourceName RU_BTR80 = "{21A567BC1D858352}Prefabs/Vehicles/Wheeled/BTR70/GC_BTR80A_AFRF.et";
	static const ResourceName RU_BMP1 = "{6307F39383D2EEB9}Prefabs/Vehicles/Tracked/BMP1/BMP1_Green.et";
	static const ResourceName RU_BMP1P = "{D9E75B0365D0F56F}Prefabs/Vehicles/Tracked/BMP1/BMP1P_Green.et";
	static const ResourceName RU_T72 = "{2BBEDCA4AF118A09}Prefabs/Vehicles/Tracked/T72A/T72A_Green.et";
	static const ResourceName RU_GRAD = "{753091E32C4E2EE3}Prefabs/Vehicles/Wheeled/Ural_4320_Grad/BM 21-1_9M22.et";
	static const ResourceName RU_HOWITZER = "{52B13341B4A2F012}Prefabs/Vehicles/Tracked/2S1/Tank_2S1_Green.et";
	static const ResourceName RU_MI8 = "{DF5CCB7C0FF049F4}Prefabs/Vehicles/Helicopters/Mi8MT/Mi8MT_unarmed_transport.et";
	static const ResourceName RU_BOAT = "{90FB4A19890F9E5C}Prefabs/Vehicles/Naval/RHIB/RHIB_Transport.et";
	static const ResourceName RU_GUNBOAT = "{DDE009B6A29873EE}Prefabs/Vehicles/Naval/RHIB/RHIB_Gunboat.et";
	static const ResourceName SEP_JEEP = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	static const ResourceName SEP_JEEP_PKM = "{22B327C6752EC4D4}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM_FIA.et";
	static const ResourceName MOTORBIKE = "{E6E5E1E5DC66DD8C}Prefabs/Vehicles/Wheeled/Motorbike/motorbike_green.et";
	static const ResourceName MOTORBIKE_PLAIN = "{CFB6A2DF3C7B7BCA}Prefabs/Vehicles/Wheeled/Motorbike/motorbike_green_low_ejection_chance.et";
	static const ResourceName CAR_BOMB = "{E7400CE43119FF91}Prefabs/Vehicles/Wheeled/S105/S105_VIED.et";
	static const ResourceName VAN_BOMB = "{DD988F50099DD689}Prefabs/Vehicles/Wheeled/S1203/S1203_VIED.et";
	static const ResourceName JEEP_BOMB = "{2BBBE0FBCE801CF5}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_VIED.et";
	static const ResourceName TRUCK_BOMB = "{F1C4671BE197E28B}Prefabs/Vehicles/Wheeled/Ural4320/Ural4320_VIED.et";

	// Weapons on the ground
	static const ResourceName GUN_NSV = "{29F0CC704A582154}Prefabs/Weapons/Tripods/6T7/Tripod_6T7_NSV.et";
	static const ResourceName GUN_PKM = "{723870DBB19D30B0}Prefabs/Weapons/Tripods/Tripod_6T5_PKM.et";
	static const ResourceName GUN_SPG9 = "{130214331292D6B5}Prefabs/Weapons/Tripods/Tripod_SPG9.et";
	static const ResourceName GUN_ZU23 = "{1A407760EEAE4156}Prefabs/Vehicles/Static/BaconZU23/BaconZU23_Turret_Deployed.et";
	static const ResourceName GUN_M2 = "{73530808E4B455BA}Prefabs/Weapons/Tripods/Tripod_M3_M2HB.et";
	static const ResourceName MORTAR_82 = "{D1FFE458E8AC4BDB}Prefabs/Weapons/Mortars/2B14/Mortar_2B14.et";
	static const ResourceName MORTAR_81 = "{8094D99689ABE241}Prefabs/Weapons/Mortars/M252/Mortar_M252.et";

	// Camps, nests and stores
	static const ResourceName CAMP_US_BUNKER = "{C7D38772154D45BB}Prefabs/Compositions/Slotted/SlotFlatSmall/Bunker_S_US_01.et";
	static const ResourceName CAMP_US_NEST = "{AC84AEB35260CEF8}Prefabs/Compositions/Slotted/SlotFlatSmall/MachineGunNest_S_US_01.et";
	static const ResourceName CAMP_US_NEST_2 = "{C0D09A53EEA441D6}Prefabs/Compositions/Slotted/SlotFlatSmall/MachineGunNest_S_US_02.et";
	static const ResourceName CAMP_US_SANDBAGS = "{917158017F425567}Prefabs/Compositions/Slotted/SlotFlatSmall/SandbagPosition_S_US_01.et";
	static const ResourceName CAMP_US_SANDBAGS_2 = "{FD256CE1C386DA49}Prefabs/Compositions/Slotted/SlotFlatSmall/SandbagPosition_S_US_02.et";
	static const ResourceName CAMP_US_TOWER = "{AB87B392A989CA95}Prefabs/Compositions/Slotted/SlotFlatSmall/GuardTower_S_US_01.et";
	static const ResourceName CAMP_US_QUARTERS = "{77F90F896D5145C8}Prefabs/Compositions/Slotted/SlotFlatSmall/LivingArea_S_US_01.et";
	static const ResourceName CAMP_US_HEADQUARTERS = "{D4DDD345A352E97B}Prefabs/Compositions/Slotted/SlotFlatSmall/Headquarters_S_US_01.et";
	static const ResourceName CAMP_US_ANTENNA = "{8B4B8BF44162B24E}Prefabs/Compositions/Slotted/SlotFlatSmall/Antenna_S_US_01.et";
	static const ResourceName CAMP_US_SUPPLIES = "{69131FD53AF6C044}Prefabs/Compositions/Slotted/SlotFlatSmall/SupplyStorage_S_US_01.et";
	static const ResourceName CAMP_US_CACHE = "{22D2EFA80AC9DBD1}Prefabs/Compositions/Slotted/SlotFlatSmall/SupplyCache_S_US_01.et";
	static const ResourceName CAMP_US_HOSPITAL = "{CDD0712FD6215F04}Prefabs/Compositions/Slotted/SlotFlatMedium/FieldHospital_M_US_01.et";
	static const ResourceName CAMP_RU_BUNKER = "{7492BAA88AFCEDCE}Prefabs/Compositions/Slotted/SlotFlatSmall/Bunker_S_USSR_01.et";
	static const ResourceName CAMP_RU_NEST = "{7A40BF128BB47EFD}Prefabs/Compositions/Slotted/SlotFlatSmall/MachineGunNest_S_USSR_01.et";
	static const ResourceName CAMP_RU_NEST_2 = "{16148BF23770F1D3}Prefabs/Compositions/Slotted/SlotFlatSmall/MachineGunNest_S_USSR_02.et";
	static const ResourceName CAMP_RU_SANDBAGS = "{8E1DF47DD56E69E6}Prefabs/Compositions/Slotted/SlotFlatSmall/SandbagPosition_S_USSR_01.et";
	static const ResourceName CAMP_RU_SANDBAGS_2 = "{E249C09D69AAE6C8}Prefabs/Compositions/Slotted/SlotFlatSmall/SandbagPosition_S_USSR_02.et";
	static const ResourceName CAMP_RU_QUARTERS = "{FD952CFF9CAD3F2B}Prefabs/Compositions/Slotted/SlotFlatSmall/LivingArea_S_USSR_01.et";
	static const ResourceName CAMP_RU_HEADQUARTERS = "{2A3B53114DEAA60B}Prefabs/Compositions/Slotted/SlotFlatSmall/Headquarters_S_USSR_01.et";
	static const ResourceName CAMP_RU_ANTENNA = "{68ED84218EA1BDC3}Prefabs/Compositions/Slotted/SlotFlatSmall/Antenna_S_USSR_01.et";
	static const ResourceName CAMP_RU_FUEL = "{73604060A04CBB85}Prefabs/Compositions/Slotted/SlotFlatSmall/FuelStorage_S_USSR_01.et";
	static const ResourceName CAMP_RU_AMMO = "{7C20041DA3207191}Prefabs/Compositions/Slotted/SlotFlatSmall/AmmoStorage_S_USSR_01.et";
	static const ResourceName CAMP_RU_CACHE = "{D774D8C83D10DB68}Prefabs/Compositions/Slotted/SlotFlatSmall/SupplyCache_S_USSR_01.et";
	static const ResourceName CAMP_RU_SUPPLIES = "{4093AE33DCEFAD67}Prefabs/Compositions/Slotted/SlotFlatSmall/SupplyStorage_S_USSR_01.et";
	static const ResourceName CAMP_RU_MORTAR = "{28D63631873AA636}Prefabs/Compositions/Slotted/SlotFlatSmall/MortarPlacement_S_USSR_01.et";
	static const ResourceName ROADBLOCK_RU = "{9483333BFD9E2D0F}Prefabs/Compositions/Slotted/SlotRoadSmall/Checkpoint_S_USSR_01.et";
	static const ResourceName ROADBLOCK_US = "{E660DE914A7211EB}Prefabs/Compositions/Slotted/SlotRoadSmall/Checkpoint_S_US_01.et";
	static const ResourceName BARRICADE = "{83A10E8547281E58}Prefabs/Compositions/Slotted/SlotRoadSmall/Barricade_S_USSR_01.et";

	// Single props
	static const ResourceName NET_SMALL = "{6691C384066A2B1C}Prefabs/Compositions/Misc/FreeRoamBuilding/CamoNetSmall_S_USSR_01.et";
	static const ResourceName NET_MEDIUM = "{44F9B9567125F735}Prefabs/Compositions/Misc/FreeRoamBuilding/CamoNetMedium_S_USSR_01.et";
	static const ResourceName NET_LARGE = "{4DB3DF28BAFD3B32}Prefabs/Compositions/Misc/FreeRoamBuilding/CamoNetLarge_M_USSR_01.et";
	static const ResourceName NET_AMMO = "{A01592070907F081}Prefabs/Props/Military/Camps/CamoNet_PalletAmmo_Soviet.et";
	static const ResourceName NET_FUEL = "{3ADFF2151F37334C}Prefabs/Props/Military/Camps/CamoNet_PalletFuel_Soviet.et";
	static const ResourceName FUEL_TRAILER = "{3AE0A97C6595801F}Prefabs/Props/Military/WaterTanks/MobileWaterTank_USSR_01.et";
	static const ResourceName ANTENNA_RU = "{5BA978B9D36641DD}Prefabs/Props/Military/Compositions/USSR/Antenna_01_USSR.et";
	static const ResourceName ANTENNA_US = "{CF4F7AEE0BFA7B25}Prefabs/Props/Military/Compositions/US/Antenna_01_US.et";
	static const ResourceName TENT_COMMAND_RU = "{1D2887BB9A7D4670}Prefabs/Compositions/Misc/SubCompositions/Tents/Tent_CommandPost_USSR_01.et";
	static const ResourceName TENT_BARRACKS_RU = "{607E00F1C367D129}Prefabs/Compositions/Misc/SubCompositions/Tents/Tent_Barracks_USSR_01.et";
	static const ResourceName TENT_SUPPLY_RU = "{621AD664E58BC26B}Prefabs/Compositions/Misc/SubCompositions/Tents/Tent_Supply_Small_USSR_01.et";
	static const ResourceName TENT_COMMAND_US = "{F09296B9255F6704}Prefabs/Compositions/Misc/SubCompositions/Tents/Tent_CommandPost_US_01.et";
	static const ResourceName TENT_MEDICAL_US = "{36B55E2B9C47373C}Prefabs/Compositions/Misc/SubCompositions/Tents/Tent_Medical_US_01.et";
	static const ResourceName CRATES_RU = "{65CD3EE14677E3AA}Prefabs/Props/Military/AmmoBoxes/EquipmentBoxStack/USSR/EquipmentBoxStack_USSR_01_V1.et";
	static const ResourceName CRATES_US = "{E25E6578ED58CEF3}Prefabs/Props/Military/AmmoBoxes/EquipmentBoxStack/US/EquipmentBoxStack_US_01_V1.et";
	static const ResourceName GENERATOR = "{7F671B405CDBF0A2}Prefabs/Props/Airport/GeneratorAirfield_US_01/GeneratorAirfield_US_01.et";
	static const ResourceName ROCK_BLOCK = "{64C9C1D1C2C1B38D}Prefabs/Props/Infrastructure/Roadblocks/RoadBlock_01.et";
	static const ResourceName HEDGEHOG = "{AE28D47CF26E91EA}Prefabs/Props/Military/Fortification/CzechHedgehog_01_rusty.et";

	// Wrecks
	static const ResourceName WRECK_TRUCK = "{7783AE4B44D3CF29}Prefabs/Props/Wrecks/M923A1_wreck/M923A1_wreck.et";
	static const ResourceName WRECK_HUMVEE = "{02A8148519E81867}Prefabs/Props/Wrecks/M998_wreck/M998_wreck.et";
	static const ResourceName WRECK_BMP = "{25B265F3E7CBDFC8}Prefabs/Props/Wrecks/BMP1_wreck/BMP1_wreck.et";
	static const ResourceName WRECK_BRDM = "{C707F02B5A64AA08}Prefabs/Props/Wrecks/BRDM2_wreck/BRDM2_wreck.et";
	static const ResourceName WRECK_BTR = "{75FEF1CA582431F3}Prefabs/Props/Wrecks/BTR70_Wreck/BTR70_wreck.et";
	static const ResourceName WRECK_CAR = "{84CBCE9163176B3E}Prefabs/Props/Wrecks/S105_wreck/S105_wreck.et";
	static const ResourceName WRECK_VAN = "{45D056CC11985141}Prefabs/Props/Wrecks/S1203_wreck/S1203_wreck.et";
	static const ResourceName WRECK_MI8 = "{38E750A0E7C3B350}Prefabs/Props/Wrecks/Mi8MT_wreck/Mi8MT_wreck.et";
	static const ResourceName WRECK_BOAT = "{4923E218F59644B9}Prefabs/Props/Wrecks/BoatWreck_01/BoatWreck_01.et";
	static const ResourceName WRECK_LAV = "{1D0B32AA80873228}Prefabs/Props/Wrecks/LAV25_wreck/LAV25_wreck.et";
}
