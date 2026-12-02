"""Replay CAN frames against the production decoder and inspect its HTTP JSON."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

FIXTURE = r'''
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
void portENTER_CRITICAL(portMUX_TYPE *mux) { assert((*mux)++ == 0); }
void portEXIT_CRITICAL(portMUX_TYPE *mux) { assert((*mux)-- == 1); }
static uint32_t nowMs = 100;
static bool yl = false, vehicleOnA = true;
uint32_t millis() { return nowMs; }
bool activeProfileIsYl() { return yl; }
bool activeProfileVehicleBusOnCanA() { return vehicleOnA; }
uint8_t p4CanBusA() { return 0; }
uint8_t p4CanBusExtra() { return 2; }
#include "telemetry_runtime.h"

class String : public std::string {
public:
  using std::string::string;
  using std::string::operator+=;
  String &operator+=(unsigned long value) { append(std::to_string(value)); return *this; }
  String &operator+=(long value) { append(std::to_string(value)); return *this; }
};
#include "json_writer_arduino.h"
struct {
  bool vehicleSpeedValid = true;
  uint16_t vehicleSpeedRaw = 0;
  uint32_t lastVehicleSpeedMs = 100;
  int16_t steeringAngleDeciDeg = 0;
  uint32_t lastSteeringMs = 100;
} nagCtx;
static portMUX_TYPE nagCtxMux = 0;
constexpr uint32_t NAG_SPEED_FRESH_MS = 2000, PREHEAT_PACK_FRESH_MS = 5000,
                   PREHEAT_STATOR_PAIR_FRESH_MS = 2000, PREHEAT_HP_POWER_FRESH_MS = 5000;
uint32_t preheatAgeMs(uint32_t now, uint32_t stamp) { return stamp ? now - stamp : UINT32_MAX; }
int32_t nagPartySpeedKphX100Pure(uint16_t raw) { return raw; }
struct {
  bool noStore = false;
  void sendHeader(const char *name, const char *value) {
    noStore = std::string(name) == "Cache-Control" && std::string(value) == "no-store";
  }
  void send(int code, const char *type, const String &body) {
    assert(code == 200 && std::string(type) == "application/json" && noStore);
    puts(body.c_str());
    noStore = false;
  }
} server;
'''

REPLAY = r'''
void frame(uint8_t bus, uint32_t id, uint8_t dlc, uint64_t payload) {
  uint8_t data[8];
  for (unsigned i = 0; i < 8; ++i) data[i] = uint8_t(payload >> (8 * i));
  telemetryObserve(bus, id, dlc, data, nowMs);
}

bool live(TelemetryFieldId id, double expected) {
  TelemetrySnapshot snapshot;
  telemetrySnapshot(snapshot);
  const auto field = telemetryDisplayValue(snapshot, id);
  return field.live && std::abs(field.value - expected) < 1e-6;
}

int main() {
  unsigned nextField = 0, previousId = 0;
  for (const auto &layout : TELEMETRY_FRAMES) {
    assert(layout.id > previousId && layout.firstField == nextField);
    assert(telemetryFramePure(layout.id) == &layout);
    previousId = layout.id;
    for (; nextField < unsigned(layout.firstField + layout.fieldCount);) {
      const auto &field = TELEMETRY_FIELDS[nextField++];
      assert(field.width && field.width <= 32 && field.startBit + field.width <= layout.dlc * 8);
      assert(field.mux == -1 || (layout.muxWidth && field.mux < (1 << layout.muxWidth)));
    }
  }
  assert(nextField == TF_COUNT);

  constexpr uint64_t hv = uint64_t(40000) | (uint64_t(100) << 16);
  const auto publishHv = [] (uint16_t ampsRaw) {
    frame(0, 0x132, 6, uint64_t(40000) | (uint64_t(ampsRaw) << 16));
  };
  frame(2, 0x132, 6, hv);
  frame(0, 0x132, 8, hv);
  frame(0, 0x80000132u, 6, hv);
  frame(0, 0x40000132u, 6, hv);
  yl = true;
  publishHv(100);
  yl = false;
  vehicleOnA = false;
  publishHv(100);
  vehicleOnA = true;
  assert(!live(TF_BMS_packCurrent, 10));

  constexpr uint64_t energy0 = (uint64_t(4000) << 16) | (uint64_t(2000) << 32);
  constexpr uint64_t energy1 = 1 | (uint64_t(500) << 16);
  frame(0, 0x352, 8, energy0);
  assert(!live(TF_BMS_nominalFullPackEnergy, 80));
  publishHv(100);
  assert(live(TF_BMS_packCurrent, 10));
  publishHv(0);
  assert(live(TF_BMS_packCurrent, 0));
  publishHv(0x8000);
  assert(!live(TF_BMS_packCurrent, -3276.8) && live(TF_BMS_dcLinkVoltage, 400));
  frame(0, 0x352, 8, energy0);
  assert(!live(TF_BMS_nominalFullPackEnergy, 80));
  frame(0, 0x2B4, 6, 0);
  publishHv(uint16_t(-100));
  frame(0, 0x352, 8, energy0);
  assert(live(TF_BMS_packCurrent, -10) && live(TF_BMS_nominalFullPackEnergy, 80));
  ++nowMs;
  frame(0, 0x352, 8, energy1);
  frame(0, 0x352, 8, 3 | (uint64_t(5000) << 16));
  assert(live(TF_BMS_nominalFullPackEnergy, 80) && live(TF_BMS_energyBuffer, 5));

  constexpr uint64_t axle = (uint64_t(2) << 27) | (uint64_t(3000) << 40);
  frame(0, 0x108, 8, axle | (uint64_t(1) << 25) | (uint64_t(1) << 56));
  assert(!live(TF_DIR_axleSpeed, 300) && !live(TF_DIR_torqueActual, 4));
  frame(2, 0x108, 8, axle | (uint64_t(1) << 25));
  assert(live(TF_DIR_axleSpeed, 300) && !live(TF_DIR_torqueActual, 4));
  frame(2, 0x108, 8, axle | (uint64_t(1) << 56));
  assert(!live(TF_DIR_axleSpeed, 300) && live(TF_DIR_torqueActual, 4));
  frame(0, 0x129, 8, uint64_t(8220) << 32);
  assert(!live(TF_SCCM_steeringAngleSpeed, 14));
  frame(0, 0x129, 8, (uint64_t(8220) << 32) | (uint64_t(1) << 30));
  assert(live(TF_SCCM_steeringAngleSpeed, 14));

  constexpr uint64_t cells = (uint64_t(1) << 12) | (uint64_t(2) << 10) | (uint64_t(2) << 8) |
                             (uint64_t(40000) << 16) | (uint64_t(50001) << 32) | (uint64_t(41000) << 48);
  frame(0, 0x401, 8, 36 | cells);                 // Page out of bounds.
  frame(2, 0x401, 8, cells);                      // Wrong bus.
  frame(0, 0x401, 8, cells);                      // Only the first slot is valid.
  frame(0, 0x401, 8, 2 | (uint64_t(2) << 8) | (uint64_t(42000) << 16));
  frame(0, 0x401, 8, 35 | (uint64_t(2) << 8));    // Empty page must not extend the span.
  httpTelemetry();

  nowMs += 2001;
  frame(0, 0x401, 8, 2);   // Explicitly invalid page clears its old samples.
  httpTelemetry();
  nowMs += 90000;
  httpTelemetry();

  telemetryInvalidate();
  frame(0, 0x352, 8, energy0);
  assert(!live(TF_BMS_nominalFullPackEnergy, 80));
  httpTelemetry();

  nowMs = UINT32_MAX;
  publishHv(100);
  ++nowMs;
  frame(0, 0x2B4, 6, 0);
  frame(0, 0x352, 8, energy0);
  frame(0, 0x401, 8, cells);
  assert(live(TF_BMS_packCurrent, 10) && live(TF_BMS_nominalFullPackEnergy, 80));
  httpTelemetry();

  telemetryInvalidate();
  frame(0, 0x401, 8, 35 | cells);  // Cell 106 valid, cells 107 and 108 invalid.
  httpTelemetry();
  frame(0, 0x401, 8, 35 | (uint64_t(2) << 12) | (uint64_t(42000) << 48));
  httpTelemetry();                // Cell 108 valid, cells 106 and 107 now missing.
  frame(0, 0x401, 8, 36 | cells);
  httpTelemetry();                // Page 36 is outside of the 108-slot range.
}
'''


def compile_fixture(directory, source, output):
    compiler = os.environ.get('CXX') or shutil.which('g++') or shutil.which('clang++')
    if compiler:
        subprocess.run([compiler, '-std=c++17', '-I', str(ROOT), str(source), '-o', str(output)], check=True)
        return
    if os.name != 'nt':
        raise SystemExit('Install g++/clang++ or set CXX.')
    command = f'cl /nologo /std:c++17 /EHsc /W4 /I"{ROOT}" "{source}" /Fe:"{output}"'
    if not shutil.which('cl'):
        vswhere = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
        install = subprocess.check_output([str(vswhere), '-latest', '-products', '*', '-requires',
                                           'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                                           '-property', 'installationPath'], text=True).strip()
        vcvars = Path(install) / 'VC/Auxiliary/Build/vcvars64.bat'
        if not vcvars.is_file():
            raise SystemExit('Install the Visual Studio C++ build tools or set CXX to g++/clang++.')
        command = f'call "{vcvars}" || exit /b 1\n{command}'
    batch = directory / 'compile.cmd'
    batch.write_text(f'@echo off\n{command}\n', encoding='mbcs')
    subprocess.run(['cmd.exe', '/d', '/c', batch.name], cwd=directory, check=True)


def main():
    web = (ROOT / 'web_api.h').read_text(encoding='utf-8')
    preheat = (ROOT / 'preheat_runtime.h').read_text(encoding='utf-8')
    begin = preheat.index('struct PreheatRuntimeSnapshot {')
    end = preheat.index('\n};', begin) + 3
    thermal_stub = '''
void preheatRuntimeSnapshot(uint32_t, PreheatRuntimeSnapshot &out) {
  out.packSeen = true;
  out.packAgeMs = 0;
  out.packTempMinCx10 = 201;
  out.packTempMaxCx10 = 213;
}
'''
    handlers = web[web.index('static void writeTelemetrySignal('):web.index('static void httpSnapshot() {')]
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        source = directory / 'telemetry.cpp'
        output = directory / ('telemetry.exe' if os.name == 'nt' else 'telemetry')
        source.write_text(FIXTURE + preheat[begin:end] + '\n' + thermal_stub + handlers + REPLAY,
                          encoding='utf-8-sig')
        compile_fixture(directory, source, output)
        live, stale, expired, reset, wrapped, pack106, pack108, out_of_range = map(json.loads, subprocess.check_output([str(output)], text=True).splitlines())

    signals = live['signals']
    assert len(signals) == 129
    assert signals['speed'] == {'value': 0, 'ageMs': 1}
    assert signals['packMin']['value'] == 20.1
    assert signals['BMS_packCurrent']['value'] == -10
    assert signals['batteryBusPower'] == {'value': -4, 'ageMs': 1}
    assert signals['usableRemaining'] == {'value': 35, 'ageMs': 1}
    assert signals['SCCM_steeringAngleSpeed']['value'] == 14
    assert signals['lastCellPage']['value'] == 2
    assert signals['brickAverage']['value'] == 4.1
    assert live['cells'] == [4, None, None, None, None, None, 4.2]
    assert stale['signals']['batteryBusPower'] == {'value': None, 'ageMs': 2002}
    assert stale['signals']['brickAverage']['value'] == 4
    assert stale['cells'] == [4] + [None] * 6
    assert expired['cells'] == [None] * 7
    assert expired['signals']['lastCellPage']['value'] is None
    assert reset['cells'] == []
    assert reset['signals']['BMS_nominalFullPackEnergy'] == {'value': None, 'ageMs': None}
    assert wrapped['signals']['batteryBusPower'] == {'value': 4, 'ageMs': 1}
    assert wrapped['signals']['lastCellPage'] == {'value': 0, 'ageMs': 0}
    assert wrapped['cells'] == [4]
    assert pack106['cells'] == [None] * 105 + [4]
    assert pack108['cells'] == [None] * 107 + [4.2]
    assert out_of_range['cells'] == pack108['cells']
    print('PASS: production telemetry runtime, bus/DLC/profile gating, signed/zero/SNA, quality, mux, expiry, reset, rollover and 129-field HTTP JSON')


if __name__ == '__main__':
    main()
