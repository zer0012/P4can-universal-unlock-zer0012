// Signal tuples extracted from the MIT-licensed tesla-can-signal-db (Model 3/Y,
// 2026.26.6.5). Source revisions, coverage and compatibility are in CODE_WIKI.md §14.15.
#pragma once
#include <cstddef>
#include <cstdint>

enum TelemetryBus : uint8_t { TELEMETRY_VEH, TELEMETRY_PARTY };

struct TelemetryField {
  const char *name;
  uint8_t startBit;
  uint8_t width;
  int8_t mux;
  bool isSigned;
  int64_t sna;
  double scale;
  double offset;
  double minimum;
  double maximum;
  uint8_t decimals;
  bool hidden;
};

enum TelemetryFieldId : uint16_t {
  TF_DIR_torqueActual,
  TF_DIR_axleSpeed,
  TF_DI_accelPedalPos,
  TF_DI_brakePedalState,
  TF_SCCM_steeringAngleSpeed,
  TF_BMS_dcLinkVoltage,
  TF_BMS_packCurrent,
  TF_DIF_torqueActual,
  TF_DIF_axleSpeed,
  TF_VCRIGHT_tempEvaporator,
  TF_VCRIGHT_tempEvaporatorTarget,
  TF_VCRIGHT_wattsDemandEvap,
  TF_VCRIGHT_hvacEvapEnabled,
  TF_VCRIGHT_hvacBlowerSpeedRPMReq,
  TF_VCRIGHT_tempDuctLeft,
  TF_VCRIGHT_tempDuctRight,
  TF_BMS_maxDischargePower,
  TF_BMS_maxRegenPower,
  TF_PCS_chgInputPower,
  TF_DIR_elecPower,
  TF_DI_sysRegenPowerMax,
  TF_PTC_voltageHV,
  TF_PTC_leftCurrentHV,
  TF_PTC_rightCurrentHV,
  TF_BMS_socUI,
  TF_BMS_socMin,
  TF_BMS_socMax,
  TF_BMS_socAvg,
  TF_BMS_instantChargePowerCapability,
  TF_CP_evseOutputDcVoltage,
  TF_CP_evseOutputDcCurrent,
  TF_VCRIGHT_tempIncarCabinProbe,
  TF_VCRIGHT_tempIncarCabinMid,
  TF_PCS_dcdcHvBusVolt,
  TF_PCS_dcdcLvBusVolt,
  TF_PCS_dcdcLvOutputCurrent,
  TF_BMS_minBusVoltage,
  TF_BMS_maxBusVoltage,
  TF_BMS_maxChargeCurrent,
  TF_BMS_maxDischargeCurrent,
  TF_VCFRONT_sleepCurrent,
  TF_VCFRONT_headlampLeftFanStatus,
  TF_VCFRONT_headlampRightFanStatus,
  TF_DIF_elecPower,
  TF_DIR_inverterT,
  TF_DIR_pcbT,
  TF_DIR_heatsinkT,
  TF_VCFRONT_tempAmbientFiltered,
  TF_BMS_brickVoltageMin,
  TF_BMS_brickVoltageMax,
  TF_BMS_brickNumVoltageMin,
  TF_BMS_brickNumVoltageMax,
  TF_UI_ratedRange,
  TF_UI_whpm,
  TF_BMS_userFacingSoe,
  TF_BMS_nominalFullPackEnergy,
  TF_BMS_nominalEnergyRemaining,
  TF_BMS_idealEnergyRemaining,
  TF_BMS_expectedEnergyRemaining,
  TF_BMS_energyBuffer,
  TF_BMS_energyToChargeComplete,
  TF_BMS_energyRemainingDisplay,
  TF_BMS_packVoltage,
  TF_BMS_dcChargePowerLimit,
  TF_DIF_inverterT,
  TF_DIF_pcbT,
  TF_DIF_heatsinkT,
  TF_VCFRONT_targetBatActiveCool,
  TF_VCFRONT_targetBatPassive,
  TF_VCFRONT_targetBatActiveHeat,
  TF_VCFRONT_coolantValveRadBypass,
  TF_DIR_oilPumpFluidT,
  TF_DIR_oilPumpFlowActual,
  TF_DIF_oilPumpFluidT,
  TF_DIF_oilPumpFlowActual,
  TF_BMS_cacMin,
  TF_BMS_cacAvg,
  TF_BMS_cacMax,
  TF_BMS_cacMinBrickId,
  TF_BMS_cacMaxBrickId,
  TF_BMS_kwhDischargeTotal,
  TF_BMS_kwhChargeTotal,
  TF_VCLEFT_frontRideHeight,
  TF_VCLEFT_rearRideHeight,
  TF_BMS_acChargerKwhTotal,
  TF_BMS_dcChargerKwhTotal,
  TF_BMS_kwhRegenChargeTotal,
  TF_BMS_kwhDriveDischargeTotal,
  TF_DI_brakeFLTemp,
  TF_DI_brakeFRTemp,
  TF_DI_brakeRLTemp,
  TF_DI_brakeRRTemp,
  TF_BMS_sohEnergyPercent,
  TF_UI_odometer,
  TF_VC_leftHeadlampCurrentVerticalPo,
  TF_VC_rightHeadlampCurrentVerticalP,
  TF_VCRIGHT_tempIncarCabinDeep,
  TF_BMS_packSerialBirthDateBinned,
  TF_COUNT
};

static constexpr TelemetryField TELEMETRY_FIELDS[] = {
  {"DIR_torqueActual", 27, 13, -1, true, 4096, 2.0, 0.0, -7500.0, 7500.0, 0, false},
  {"DIR_axleSpeed", 40, 16, -1, true, 32768, 0.1, 0.0, -2750.0, 2750.0, 1, false},
  {"DI_accelPedalPos", 32, 8, -1, false, 255, 0.4, 0.0, 0.0, 100.0, 1, false},
  {"DI_brakePedalState", 19, 2, -1, false, -1, 1.0, 0.0, 0.0, 1.0, 0, false},
  {"SCCM_steeringAngleSpeed", 32, 14, -1, false, -1, 0.5, -4096.0, -4096.0, 4095.5, 1, false},
  {"BMS_dcLinkVoltage", 0, 16, -1, false, -1, 0.01, 0.0, 0.0, 655.35, 2, false},
  {"BMS_packCurrent", 16, 16, -1, true, 32768, 0.1, 0.0, -3276.7, 3276.7, 1, false},
  {"DIF_torqueActual", 27, 13, -1, true, 4096, 2.0, 0.0, -7500.0, 7500.0, 0, false},
  {"DIF_axleSpeed", 40, 16, -1, true, 32768, 0.1, 0.0, -2750.0, 2750.0, 1, false},
  {"VCRIGHT_tempEvaporator", 13, 11, -1, false, 2047, 0.1, -40.0, -40.0, 105.0, 1, false},
  {"VCRIGHT_tempEvaporatorTarget", 24, 8, -1, false, 255, 0.2, 0.0, 0.0, 50.0, 1, false},
  {"VCRIGHT_wattsDemandEvap", 0, 11, -1, false, -1, 5.0, 0.0, 0.0, 10000.0, 0, false},
  {"VCRIGHT_hvacEvapEnabled", 11, 1, -1, false, -1, 1.0, 0.0, 0.0, 1.0, 0, false},
  {"VCRIGHT_hvacBlowerSpeedRPMReq", 32, 10, -1, false, -1, 5.0, 0.0, 0.0, 5115.0, 0, false},
  {"VCRIGHT_tempDuctLeft", 16, 8, 1, false, 255, 0.5, -22.0, -22.0, 105.0, 1, false},
  {"VCRIGHT_tempDuctRight", 32, 8, 1, false, 255, 0.5, -22.0, -22.0, 105.0, 1, false},
  {"BMS_maxDischargePower", 16, 16, -1, false, -1, 0.013, 0.0, 0.0, 850.0, 3, false},
  {"BMS_maxRegenPower", 0, 16, -1, false, -1, 0.01, 0.0, 0.0, 655.35, 2, false},
  {"PCS_chgInputPower", 24, 8, -1, false, -1, 0.1, 0.0, 0.0, 20.0, 1, false},
  {"DIR_elecPower", 0, 11, -1, true, 1024, 0.5, 0.0, -500.0, 500.0, 1, false},
  {"DI_sysRegenPowerMax", 32, 8, -1, false, 255, 1.0, -100.0, -100.0, 0.0, 0, false},
  {"PTC_voltageHV", 32, 10, -1, false, -1, 0.5, 0.0, 0.0, 511.5, 1, false},
  {"PTC_leftCurrentHV", 48, 8, -1, false, -1, 0.2, 0.0, 0.0, 50.0, 1, true},
  {"PTC_rightCurrentHV", 56, 8, -1, false, -1, 0.2, 0.0, 0.0, 50.0, 1, true},
  {"BMS_socUI", 10, 10, -1, false, -1, 0.1, 0.0, 0.0, 100.0, 1, false},
  {"BMS_socMin", 0, 10, -1, false, -1, 0.1, 0.0, 0.0, 102.2, 1, false},
  {"BMS_socMax", 20, 10, -1, false, -1, 0.1, 0.0, 0.0, 102.2, 1, false},
  {"BMS_socAvg", 30, 10, -1, false, -1, 0.1, 0.0, 0.0, 102.2, 1, false},
  {"BMS_instantChargePowerCapability", 48, 16, -1, false, 65535, 0.05, 0.0, 0.0, 3276.7, 2, false},
  {"CP_evseOutputDcVoltage", 16, 13, -1, false, -1, 0.07324219, 0.0, 0.0, 599.92675822, 3, false},
  {"CP_evseOutputDcCurrent", 0, 15, -1, true, -1, 0.125, 0.0, -2048.0, 2047.875, 3, true},
  {"VCRIGHT_tempIncarCabinProbe", 8, 8, 0, false, 255, 0.5, -40.0, -40.0, 85.0, 1, false},
  {"VCRIGHT_tempIncarCabinMid", 32, 8, 0, false, 250, 0.5, -40.0, -40.0, 85.0, 1, false},
  {"PCS_dcdcHvBusVolt", 16, 14, -1, false, -1, 0.1, 0.0, 0.0, 1600.0, 1, false},
  {"PCS_dcdcLvBusVolt", 0, 13, -1, false, -1, 0.01, 0.0, 0.0, 80.0, 2, false},
  {"PCS_dcdcLvOutputCurrent", 32, 13, -1, true, -1, 0.1, 0.0, -400.0, 400.0, 1, false},
  {"BMS_minBusVoltage", 0, 16, -1, false, -1, 0.02, 0.0, 0.0, 1200.0, 2, false},
  {"BMS_maxBusVoltage", 16, 16, -1, false, -1, 0.02, 0.0, 0.0, 1200.0, 2, false},
  {"BMS_maxChargeCurrent", 32, 14, -1, false, -1, 0.1, 0.0, 0.0, 1638.2, 1, false},
  {"BMS_maxDischargeCurrent", 48, 14, -1, false, -1, 0.15, 0.0, 0.0, 2455.0, 2, false},
  {"VCFRONT_sleepCurrent", 24, 12, 1, false, 4095, 0.125, -511.875, -511.875, -0.125, 3, false},
  {"VCFRONT_headlampLeftFanStatus", 60, 1, 0, false, -1, 1.0, 0.0, 0.0, 1.0, 0, false},
  {"VCFRONT_headlampRightFanStatus", 61, 1, 0, false, -1, 1.0, 0.0, 0.0, 1.0, 0, false},
  {"DIF_elecPower", 0, 11, -1, true, 1024, 0.5, 0.0, -500.0, 500.0, 1, false},
  {"DIR_inverterT", 16, 8, 0, false, -1, 1.0, -40.0, -40.0, 215.0, 0, false},
  {"DIR_pcbT", 8, 8, 0, false, 0, 1.0, -40.0, -39.0, 215.0, 0, false},
  {"DIR_heatsinkT", 40, 8, 0, false, 0, 1.0, -40.0, -39.0, 215.0, 0, false},
  {"VCFRONT_tempAmbientFiltered", 40, 8, -1, false, 0, 0.5, -40.0, -39.5, 80.0, 1, false},
  {"BMS_brickVoltageMin", 16, 12, 1, false, -1, 0.002, 0.0, 0.0, 5.0, 3, false},
  {"BMS_brickVoltageMax", 2, 12, 1, false, -1, 0.002, 0.0, 0.0, 5.0, 3, false},
  {"BMS_brickNumVoltageMin", 40, 7, 1, false, -1, 1.0, 1.0, 1.0, 128.0, 0, false},
  {"BMS_brickNumVoltageMax", 32, 7, 1, false, -1, 1.0, 1.0, 1.0, 128.0, 0, false},
  {"UI_ratedRange", 0, 10, -1, false, -1, 1.0, 0.0, 0.0, 1023.0, 0, false},
  {"UI_whpm", 10, 10, -1, false, -1, 1.0, 0.0, 0.0, 1023.0, 0, false},
  {"BMS_userFacingSoe", 52, 11, 2, false, 2047, 0.05, 0.0, 0.0, 100.0, 2, false},
  {"BMS_nominalFullPackEnergy", 16, 16, 0, false, 65535, 0.02, 0.0, 0.0, 1310.68, 2, false},
  {"BMS_nominalEnergyRemaining", 32, 16, 0, false, 65535, 0.02, 0.0, 0.0, 1310.68, 2, false},
  {"BMS_idealEnergyRemaining", 48, 16, 0, false, 65535, 0.02, 0.0, 0.0, 1310.68, 2, false},
  {"BMS_expectedEnergyRemaining", 32, 16, 1, false, 65535, 0.02, 0.0, 0.0, 1310.68, 2, false},
  {"BMS_energyBuffer", 16, 16, 1, false, 65535, 0.01, 0.0, 0.0, 655.34, 2, false},
  {"BMS_energyToChargeComplete", 48, 16, 1, false, 65535, 0.02, 0.0, 0.0, 1310.68, 2, false},
  {"BMS_energyRemainingDisplay", 8, 16, 2, false, 65535, 0.02, 0.0, 0.0, 1310.68, 2, false},
  {"BMS_packVoltage", 48, 16, 13, false, -1, 0.01, 0.0, 0.0, 655.35, 2, false},
  {"BMS_dcChargePowerLimit", 20, 12, 5, true, -1, 1.0, 0.0, -2048.0, 2047.0, 0, false},
  {"DIF_inverterT", 16, 8, 0, false, -1, 1.0, -40.0, -40.0, 215.0, 0, false},
  {"DIF_pcbT", 8, 8, 0, false, 0, 1.0, -40.0, -39.0, 215.0, 0, false},
  {"DIF_heatsinkT", 40, 8, 0, false, 0, 1.0, -40.0, -39.0, 215.0, 0, false},
  {"VCFRONT_targetBatActiveCool", 34, 7, 0, false, -1, 1.0, 0.0, 0.0, 100.0, 0, false},
  {"VCFRONT_targetBatPassive", 48, 7, 0, false, -1, 1.0, -20.0, -20.0, 80.0, 0, false},
  {"VCFRONT_targetBatActiveHeat", 55, 7, 0, false, -1, 1.0, -40.0, -40.0, 60.0, 0, false},
  {"VCFRONT_coolantValveRadBypass", 50, 7, 2, false, 127, 1.0, 0.0, 0.0, 100.0, 0, false},
  {"DIR_oilPumpFluidT", 24, 8, -1, false, 255, 1.0, -40.0, -40.0, 214.0, 0, false},
  {"DIR_oilPumpFlowActual", 16, 8, -1, false, 255, 0.1, 0.0, 0.0, 25.4, 1, false},
  {"DIF_oilPumpFluidT", 24, 8, -1, false, 255, 1.0, -40.0, -40.0, 214.0, 0, false},
  {"DIF_oilPumpFlowActual", 16, 8, -1, false, 255, 0.1, 0.0, 0.0, 25.4, 1, false},
  {"BMS_cacMin", 24, 13, 0, false, -1, 0.1, 0.0, 0.0, 819.1, 1, false},
  {"BMS_cacAvg", 8, 13, 0, false, -1, 0.1, 0.0, 0.0, 819.1, 1, false},
  {"BMS_cacMax", 44, 13, 0, false, -1, 0.1, 0.0, 0.0, 819.1, 1, false},
  {"BMS_cacMinBrickId", 37, 7, 0, false, -1, 1.0, 1.0, 1.0, 128.0, 0, false},
  {"BMS_cacMaxBrickId", 57, 7, 0, false, -1, 1.0, 1.0, 1.0, 128.0, 0, false},
  {"BMS_kwhDischargeTotal", 0, 32, -1, false, -1, 0.001, 0.0, 0.0, 268435.456, 3, false},
  {"BMS_kwhChargeTotal", 32, 32, -1, false, -1, 0.001, 0.0, 0.0, 268435.456, 3, false},
  {"VCLEFT_frontRideHeight", 28, 8, -1, true, 128, 1.0, 0.0, -127.0, 127.0, 0, false},
  {"VCLEFT_rearRideHeight", 36, 8, -1, true, 128, 1.0, 0.0, -127.0, 127.0, 0, false},
  {"BMS_acChargerKwhTotal", 8, 32, 0, false, -1, 0.001, 0.0, 0.0, 268435.456, 3, false},
  {"BMS_dcChargerKwhTotal", 8, 32, 1, false, -1, 0.001, 0.0, 0.0, 268435.456, 3, false},
  {"BMS_kwhRegenChargeTotal", 8, 32, 2, false, -1, 0.001, 0.0, 0.0, 268435.456, 3, false},
  {"BMS_kwhDriveDischargeTotal", 8, 32, 3, false, -1, 0.001, 0.0, 0.0, 268435.456, 3, false},
  {"DI_brakeFLTemp", 12, 10, -1, false, 1023, 1.0, -40.0, -40.0, 982.0, 0, false},
  {"DI_brakeFRTemp", 22, 10, -1, false, 1023, 1.0, -40.0, -40.0, 982.0, 0, false},
  {"DI_brakeRLTemp", 32, 10, -1, false, 1023, 1.0, -40.0, -40.0, 982.0, 0, false},
  {"DI_brakeRRTemp", 42, 10, -1, false, 1023, 1.0, -40.0, -40.0, 982.0, 0, false},
  {"BMS_sohEnergyPercent", 0, 10, -1, false, 1023, 0.1, 0.0, 0.0, 100.0, 1, false},
  {"UI_odometer", 0, 24, -1, false, 16777215, 0.1, 0.0, 0.0, 1677721.4, 1, false},
  {"VC_leftHeadlampCurrentVerticalPo", 6, 10, 3, false, -1, 1.0, 0.0, 0.0, 1022.0, 0, false},
  {"VC_rightHeadlampCurrentVerticalP", 26, 10, 3, false, -1, 1.0, 0.0, 0.0, 1022.0, 0, false},
  {"VCRIGHT_tempIncarCabinDeep", 24, 8, 8, false, 255, 0.5, -40.0, -40.0, 85.0, 1, false},
  {"BMS_packSerialBirthDateBinned", 8, 32, 2, false, -1, 1.0, 0.0, 0.0, 4294967295.0, 0, false},
};
static_assert(sizeof(TELEMETRY_FIELDS) / sizeof(TELEMETRY_FIELDS[0]) == TF_COUNT,
              "Telemetry field index mismatch");

struct TelemetryFrame {
  uint16_t id;
  TelemetryBus bus;
  uint8_t dlc;
  uint8_t muxWidth;
  bool needsModernLayout;
  uint32_t freshnessMs;
  uint16_t firstField;
  uint8_t fieldCount;
};

static constexpr TelemetryFrame TELEMETRY_CELL_FRAME = {0x401, TELEMETRY_VEH, 8, 8, false, 90000, TF_COUNT, 0};
static constexpr TelemetryFrame TELEMETRY_FRAMES[] = {
  {0x108, TELEMETRY_PARTY, 8, 0, false, 2000, TF_DIR_torqueActual, 2},
  {0x118, TELEMETRY_VEH, 8, 0, false, 2000, TF_DI_accelPedalPos, 2},
  {0x129, TELEMETRY_VEH, 8, 0, false, 2000, TF_SCCM_steeringAngleSpeed, 1},
  {0x132, TELEMETRY_VEH, 6, 0, false, 2000, TF_BMS_dcLinkVoltage, 2},
  {0x186, TELEMETRY_PARTY, 8, 0, false, 2000, TF_DIF_torqueActual, 2},
  {0x20C, TELEMETRY_VEH, 8, 0, false, 15000, TF_VCRIGHT_tempEvaporator, 5},
  {0x243, TELEMETRY_VEH, 8, 3, false, 15000, TF_VCRIGHT_tempDuctLeft, 2},
  {0x252, TELEMETRY_VEH, 8, 0, false, 15000, TF_BMS_maxDischargePower, 2},
  {0x264, TELEMETRY_VEH, 6, 0, false, 15000, TF_PCS_chgInputPower, 1},
  {0x266, TELEMETRY_VEH, 8, 0, false, 2000, TF_DIR_elecPower, 1},
  {0x268, TELEMETRY_VEH, 5, 0, false, 15000, TF_DI_sysRegenPowerMax, 1},
  {0x287, TELEMETRY_VEH, 8, 0, false, 2000, TF_PTC_voltageHV, 3},
  {0x292, TELEMETRY_VEH, 8, 0, false, 15000, TF_BMS_socUI, 5},
  {0x29D, TELEMETRY_VEH, 5, 0, false, 2000, TF_CP_evseOutputDcVoltage, 2},
  {0x2B3, TELEMETRY_VEH, 8, 5, true, 15000, TF_VCRIGHT_tempIncarCabinProbe, 2},
  {0x2B4, TELEMETRY_VEH, 6, 0, false, 2000, TF_PCS_dcdcHvBusVolt, 3},
  {0x2D2, TELEMETRY_VEH, 8, 0, false, 15000, TF_BMS_minBusVoltage, 4},
  {0x2E1, TELEMETRY_VEH, 8, 3, true, 90000, TF_VCFRONT_sleepCurrent, 3},
  {0x2E5, TELEMETRY_VEH, 8, 0, false, 2000, TF_DIF_elecPower, 1},
  {0x315, TELEMETRY_VEH, 8, 3, false, 15000, TF_DIR_inverterT, 3},
  {0x321, TELEMETRY_VEH, 8, 0, false, 15000, TF_VCFRONT_tempAmbientFiltered, 1},
  {0x332, TELEMETRY_VEH, 6, 2, false, 15000, TF_BMS_brickVoltageMin, 4},
  {0x33A, TELEMETRY_VEH, 8, 0, true, 15000, TF_UI_ratedRange, 2},
  {0x352, TELEMETRY_VEH, 8, 2, true, 15000, TF_BMS_userFacingSoe, 8},
  {0x372, TELEMETRY_VEH, 8, 8, false, 90000, TF_BMS_packVoltage, 2},
  {0x376, TELEMETRY_VEH, 8, 3, false, 15000, TF_DIF_inverterT, 3},
  {0x381, TELEMETRY_VEH, 8, 5, true, 90000, TF_VCFRONT_targetBatActiveCool, 4},
  {0x395, TELEMETRY_VEH, 8, 0, true, 15000, TF_DIR_oilPumpFluidT, 2},
  {0x396, TELEMETRY_PARTY, 8, 0, true, 15000, TF_DIF_oilPumpFluidT, 2},
  {0x3B2, TELEMETRY_VEH, 8, 7, true, 90000, TF_BMS_cacMin, 5},
  {0x3D2, TELEMETRY_VEH, 8, 0, false, 15000, TF_BMS_kwhDischargeTotal, 2},
  {0x3E2, TELEMETRY_VEH, 7, 0, false, 15000, TF_VCLEFT_frontRideHeight, 2},
  {0x3F2, TELEMETRY_VEH, 8, 4, false, 15000, TF_BMS_acChargerKwhTotal, 4},
  {0x3FE, TELEMETRY_VEH, 8, 0, false, 15000, TF_DI_brakeFLTemp, 4},
  {0x492, TELEMETRY_VEH, 7, 0, false, 15000, TF_BMS_sohEnergyPercent, 1},
  {0x5F3, TELEMETRY_VEH, 3, 0, false, 15000, TF_UI_odometer, 1},
  {0x709, TELEMETRY_VEH, 8, 6, true, 90000, TF_VC_leftHeadlampCurrentVerticalPo, 2},
  {0x70B, TELEMETRY_VEH, 8, 4, true, 90000, TF_VCRIGHT_tempIncarCabinDeep, 1},
  {0x72A, TELEMETRY_VEH, 8, 2, true, 90000, TF_BMS_packSerialBirthDateBinned, 1},
};

static inline const TelemetryFrame *telemetryFramePure(uint16_t id) {
  if (id == TELEMETRY_CELL_FRAME.id) return &TELEMETRY_CELL_FRAME;
  size_t first = 0;
  size_t last = sizeof(TELEMETRY_FRAMES) / sizeof(TELEMETRY_FRAMES[0]);
  while (first < last) {
    const size_t mid = first + (last - first) / 2;
    if (TELEMETRY_FRAMES[mid].id == id) return &TELEMETRY_FRAMES[mid];
    if (TELEMETRY_FRAMES[mid].id < id) first = mid + 1;
    else last = mid;
  }
  return nullptr;
}

static inline uint32_t telemetryBitsPure(uint64_t payload, uint8_t start, uint8_t width) {
  return uint32_t((payload >> start) & ((uint64_t(1) << width) - 1));
}

static inline uint64_t telemetryPayloadPure(const uint8_t *data, uint8_t dlc) {
  uint64_t payload = 0;
  for (uint8_t i = 0; i < dlc; ++i) payload |= uint64_t(data[i]) << (8 * i);
  return payload;
}

static inline bool telemetryRawValidPure(uint64_t payload, uint8_t mux, TelemetryFieldId field, uint32_t raw) {
  const auto &spec = TELEMETRY_FIELDS[field];
  if (int64_t(raw) == spec.sna) return false;
  switch (field) {
    case TF_VCLEFT_frontRideHeight:
    case TF_VCLEFT_rearRideHeight:
      return !telemetryBitsPure(payload, 48, 1);
    case TF_CP_evseOutputDcCurrent:
    case TF_CP_evseOutputDcVoltage:
      return !telemetryBitsPure(payload, 29, 1);
    case TF_DIF_axleSpeed:
    case TF_DIR_axleSpeed:
      return telemetryBitsPure(payload, 25, 2) == 1;
    case TF_DIF_torqueActual:
    case TF_DIR_torqueActual:
      return telemetryBitsPure(payload, 56, 2) == 1;
    case TF_SCCM_steeringAngleSpeed:
      return telemetryBitsPure(payload, 30, 2) == 1;
    default:
      return spec.mux < 0 || spec.mux == mux;
  }
}

static inline double telemetryValuePure(TelemetryFieldId field, uint32_t raw) {
  const auto &spec = TELEMETRY_FIELDS[field];
  int64_t value = raw;
  if (spec.isSigned && (raw & (uint32_t(1) << (spec.width - 1)))) value -= int64_t(1) << spec.width;
  return value * spec.scale + spec.offset;
}

static inline bool telemetryValueInRangePure(const TelemetryField &spec, double value) {
  constexpr double roundingTolerance = 0.000001;
  return value >= spec.minimum - roundingTolerance && value <= spec.maximum + roundingTolerance;
}

// The DBC defines at most 108 brick slots. The car's observed page span is
// reported separately from the count of usable samples.
static constexpr uint8_t TELEMETRY_CELL_COUNT = 108;
static constexpr uint8_t TELEMETRY_CELL_SLOTS = 3;
static inline bool telemetryCellPagePure(uint64_t payload, uint8_t &first, uint16_t (&values)[3]) {
  const uint8_t page = uint8_t(payload);
  if (page >= TELEMETRY_CELL_COUNT / TELEMETRY_CELL_SLOTS) return false;
  first = page * TELEMETRY_CELL_SLOTS;
  for (uint8_t i = 0; i < TELEMETRY_CELL_SLOTS; ++i) {
    const uint16_t value = uint16_t(telemetryBitsPure(payload, 16 + 16 * i, 16));
    const auto status = telemetryBitsPure(payload, 8 + 2 * i, 2);
    values[i] = status == 2 && value > 0 && value <= 50000 ? value : 0;
  }
  return true;
}
