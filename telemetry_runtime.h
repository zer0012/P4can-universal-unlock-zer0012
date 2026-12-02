#pragma once
#include "telemetry_signals_pure.h"

struct TelemetryReading {
  uint32_t raw;
  uint32_t stamp;
  uint32_t freshnessMs;
  bool valid;
};

struct TelemetrySnapshot {
  TelemetryReading fields[TF_COUNT];
  uint32_t cellStamps[TELEMETRY_CELL_COUNT / TELEMETRY_CELL_SLOTS];
  uint16_t cells[TELEMETRY_CELL_COUNT];
  uint8_t cellSpan;
  uint8_t latestCellPage;
  bool latestCellPageSeen;
  uint32_t latestCellPageStamp;
  uint32_t now;
};

static portMUX_TYPE telemetryMux = portMUX_INITIALIZER_UNLOCKED;
static TelemetrySnapshot telemetryLatest{};
static uint32_t telemetryGeneration = 0;
static uint32_t telemetryCompactHvStamp = 0;
static uint32_t telemetryCompactPcsStamp = 0;
static bool telemetryCompactHvSeen = false;
static bool telemetryCompactPcsSeen = false;

static inline void telemetryInvalidate() {
  portENTER_CRITICAL(&telemetryMux);
  ++telemetryGeneration;
  telemetryLatest = {};
  telemetryCompactHvSeen = false;
  telemetryCompactPcsSeen = false;
  portEXIT_CRITICAL(&telemetryMux);
}

static inline void telemetrySnapshot(TelemetrySnapshot &out) {
  portENTER_CRITICAL(&telemetryMux);
  out = telemetryLatest;
  out.now = millis();
  portEXIT_CRITICAL(&telemetryMux);
}

static inline void telemetryObserve(uint8_t physicalBus, uint32_t id, uint8_t dlc,
                                    const uint8_t *data, uint32_t observedMs) {
  if (id > 0x7ff || !data || activeProfileIsYl() || !activeProfileVehicleBusOnCanA()) return;
  const auto *frame = telemetryFramePure(uint16_t(id));
  if (!frame || dlc != frame->dlc) return;
  const uint8_t expectedBus = frame->bus == TELEMETRY_VEH ? p4CanBusA() : p4CanBusExtra();
  if (physicalBus != expectedBus) return;

  portENTER_CRITICAL(&telemetryMux);
  const uint32_t generation = telemetryGeneration;
  portEXIT_CRITICAL(&telemetryMux);

  const uint64_t payload = telemetryPayloadPure(data, dlc);
  const uint8_t mux = uint8_t(telemetryBitsPure(payload, 0, frame->muxWidth));
  uint8_t firstCell = 0;
  uint16_t cells[TELEMETRY_CELL_SLOTS] = {};
  if (id == TELEMETRY_CELL_FRAME.id && !telemetryCellPagePure(payload, firstCell, cells)) return;

  portENTER_CRITICAL(&telemetryMux);
  if (telemetryGeneration != generation) {
    portEXIT_CRITICAL(&telemetryMux);
    return;
  }
  if (id == 0x132 && telemetryBitsPure(payload, 16, 16) != 0x8000) {
    telemetryCompactHvStamp = observedMs;
    telemetryCompactHvSeen = true;
  }
  if (id == 0x2b4) {
    telemetryCompactPcsStamp = observedMs;
    telemetryCompactPcsSeen = true;
  }
  // 0x352 and other same-DLC reused layouts require corroborating observations
  // of both modern compact frames in this CAN epoch.
  const uint32_t now = millis();
  const bool modern = telemetryCompactHvSeen && now - telemetryCompactHvStamp <= 15000u &&
                      telemetryCompactPcsSeen && now - telemetryCompactPcsStamp <= 15000u;
  if (!frame->needsModernLayout || modern) {
    if (id == TELEMETRY_CELL_FRAME.id) {
      uint8_t lastValidBrick = 0;
      for (uint8_t i = 0; i < TELEMETRY_CELL_SLOTS; ++i) {
        telemetryLatest.cells[firstCell + i] = cells[i];
        if (cells[i]) lastValidBrick = firstCell + i + 1;
      }
      telemetryLatest.cellStamps[firstCell / TELEMETRY_CELL_SLOTS] = observedMs;
      if (lastValidBrick) {
        // A 106S pack can send only one valid reading in the last 3-slot page.
        if (lastValidBrick > telemetryLatest.cellSpan) telemetryLatest.cellSpan = lastValidBrick;
        telemetryLatest.latestCellPage = mux;
        telemetryLatest.latestCellPageSeen = true;
        telemetryLatest.latestCellPageStamp = observedMs;
      }
    } else {
      const uint16_t last = frame->firstField + frame->fieldCount;
      for (uint16_t i = frame->firstField; i < last; ++i) {
        const auto &field = TELEMETRY_FIELDS[i];
        if (field.mux >= 0 && field.mux != mux) continue;
        const uint32_t raw = telemetryBitsPure(payload, field.startBit, field.width);
        const bool valid = telemetryRawValidPure(payload, mux, TelemetryFieldId(i), raw);
        telemetryLatest.fields[i] = {raw, observedMs, frame->freshnessMs, valid};
      }
    }
  }
  portEXIT_CRITICAL(&telemetryMux);
}
