//! On Station: every task of the mission. The number of a task is its place in this list, for the "First task"
//! setting. New tasks go at the end of their block.
class WADE_OS_TaskList
{
	static void Fill(notnull array<typename> types)
	{
		// Troops in contact
		types.Insert(WADE_OS_RidgeGunTask);
		types.Insert(WADE_OS_StalledAttackTask);
		types.Insert(WADE_OS_ConvoyAmbushTask);
		types.Insert(WADE_OS_BreakContactTask);
		types.Insert(WADE_OS_SnipersTask);
		types.Insert(WADE_OS_SurroundedTask);
		types.Insert(WADE_OS_RoadblockTask);

		// Defending positions
		types.Insert(WADE_OS_OutpostTask);
		types.Insert(WADE_OS_RelayTask);
		types.Insert(WADE_OS_EngineersTask);
		types.Insert(WADE_OS_HoldTheRoadTask);
		types.Insert(WADE_OS_CounterattackTask);
		types.Insert(WADE_OS_CrashSiteTask);
		types.Insert(WADE_OS_AirfieldTask);

		// Strikes
		types.Insert(WADE_OS_FuelDepotTask);
		types.Insert(WADE_OS_CommandPostTask);
		types.Insert(WADE_OS_CachesTask);
		types.Insert(WADE_OS_GunSiteTask);
		types.Insert(WADE_OS_RocketBatteryTask);
		types.Insert(WADE_OS_SupplyBoatsTask);
		types.Insert(WADE_OS_DenyVehicleTask);
		types.Insert(WADE_OS_LostPalletTask);
		types.Insert(WADE_OS_TimeOnTargetTask);
		types.Insert(WADE_OS_JammerTask);

		// Hunting
		types.Insert(WADE_OS_SupplyConvoyTask);
		types.Insert(WADE_OS_CommanderTask);
		types.Insert(WADE_OS_TechnicalsTask);
		types.Insert(WADE_OS_HiddenArmorTask);
		types.Insert(WADE_OS_MineLayersTask);
		types.Insert(WADE_OS_ShootAndScootTask);
		types.Insert(WADE_OS_CouriersTask);
		types.Insert(WADE_OS_StolenHumveeTask);
		types.Insert(WADE_OS_FootColumnTask);
		types.Insert(WADE_OS_MortarTask);

		// Reconnaissance
		types.Insert(WADE_OS_RouteReconTask);
		types.Insert(WADE_OS_ZoneReconTask);
		types.Insert(WADE_OS_TailTask);
		types.Insert(WADE_OS_OverwatchTask);
		types.Insert(WADE_OS_MissingPatrolTask);
		types.Insert(WADE_OS_DamageCheckTask);
		types.Insert(WADE_OS_LandingZoneTask);
		types.Insert(WADE_OS_SensorsTask);
		types.Insert(WADE_OS_PhotoRunTask);
		types.Insert(WADE_OS_LostHikerTask);

		// Escorts
		types.Insert(WADE_OS_ConvoyEscortTask);
		types.Insert(WADE_OS_VipTask);
		types.Insert(WADE_OS_AmbulanceTask);
		types.Insert(WADE_OS_PrisonerTruckTask);
		types.Insert(WADE_OS_EvacuationTask);
		types.Insert(WADE_OS_BombDisposalTask);
		types.Insert(WADE_OS_DefectorTask);
		types.Insert(WADE_OS_LeadThemHomeTask);

		// Landings and passengers
		types.Insert(WADE_OS_AmmoDropTask);
		types.Insert(WADE_OS_DownedPilotTask);
		types.Insert(WADE_OS_BloodRunTask);
		types.Insert(WADE_OS_DocumentsTask);
		types.Insert(WADE_OS_TechnicianTask);
		types.Insert(WADE_OS_ScoutInsertTask);
		types.Insert(WADE_OS_MechanicTask);
		types.Insert(WADE_OS_GentleHandsTask);

		// Guiding other people's fire
		types.Insert(WADE_OS_ArtilleryTask);
		types.Insert(WADE_OS_AirstrikeTask);
		types.Insert(WADE_OS_MarkOnTopTask);
		types.Insert(WADE_OS_ShowOfForceTask);
		types.Insert(WADE_OS_DrawFireTask);
		types.Insert(WADE_OS_DistractionTask);

		// Everything else
		types.Insert(WADE_OS_CarBombTask);
		types.Insert(WADE_OS_ExchangeTask);
		types.Insert(WADE_OS_ChipLightTask);
		types.Insert(WADE_OS_CastawaysTask);
		types.Insert(WADE_OS_LeafletsTask);
		types.Insert(WADE_OS_StopTheTruckTask);
		types.Insert(WADE_OS_HideAndSeekTask);
		types.Insert(WADE_OS_GeneralTask);
	}
}
