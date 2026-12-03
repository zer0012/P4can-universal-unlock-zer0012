#pragma once

// Keyboard action IDs are persisted in the blekbd namespace. Keep these values
// stable; they are independent of the S3XY device registry and action queue.
enum KeyboardAction : uint8_t {
  KEY_ACTION_NONE = 0,
  KEY_ACTION_NOA_CANCEL = 1,
  KEY_ACTION_ACCEL_MODE_TOGGLE = 2,
  KEY_ACTION_RESEARCH_CAPTURE_C = 3,
  KEY_ACTION_RESEARCH_CAPTURE_A = 4,
  KEY_ACTION_RESEARCH_CAPTURE_B = 5,
  KEY_ACTION_RESEARCH_CAPTURE_D = 6,
  KEY_ACTION_RESEARCH_CAPTURE_RESET = 7,
  KEY_ACTION_TLSSC_TOGGLE = 8,
  KEY_ACTION_AUTO_BLINKER_TOGGLE = 9,
  KEY_ACTION_PERFORMANCE_MODE = 10,
  KEY_ACTION_LEFT_BLINKER = 11,
  KEY_ACTION_RIGHT_BLINKER = 12,
  KEY_ACTION_BATTERY_PREHEAT = 13,
  KEY_ACTION_FSD_VISUALISATION = 14,
  KEY_ACTION_AP_RIGHT_LANE_CHANGE = 15,
  KEY_ACTION_AP_LEFT_LANE_CHANGE = 16
};

struct KeyboardActionInfo { uint8_t id; const char *code; const char *label; };
static constexpr KeyboardActionInfo keyboardActionList[] = {
  {KEY_ACTION_NONE, "none", "None"},
  {KEY_ACTION_NOA_CANCEL, "noa_cancel", "NOA Lane Change Cancel"},
  {KEY_ACTION_ACCEL_MODE_TOGGLE, "accel_mode_toggle", "Acceleration Mode Toggle"},
  {KEY_ACTION_RESEARCH_CAPTURE_C, "research_capture_c", "Research Capture C"},
  {KEY_ACTION_RESEARCH_CAPTURE_A, "research_capture_a", "Research Capture A"},
  {KEY_ACTION_RESEARCH_CAPTURE_B, "research_capture_b", "Research Capture B"},
  {KEY_ACTION_RESEARCH_CAPTURE_D, "research_capture_d", "Research Capture D"},
  {KEY_ACTION_RESEARCH_CAPTURE_RESET, "research_capture_reset", "Research Capture Reset"},
  {KEY_ACTION_TLSSC_TOGGLE, "tlssc_toggle", "TLSSC Toggle"},
  {KEY_ACTION_AUTO_BLINKER_TOGGLE, "auto_blinker_toggle", "Auto Blinker Toggle"},
  {KEY_ACTION_PERFORMANCE_MODE, "performance_mode", "Performance Mode"},
  {KEY_ACTION_LEFT_BLINKER, "left_blinker", "Left Blinker"},
  {KEY_ACTION_RIGHT_BLINKER, "right_blinker", "Right Blinker"},
  {KEY_ACTION_BATTERY_PREHEAT, "battery_preheat", "Battery Preheating"},
  {KEY_ACTION_FSD_VISUALISATION, "fsd_visualisation", "FSD Visualisation"},
  {KEY_ACTION_AP_RIGHT_LANE_CHANGE, "ap_right_lane_change", "AP Right Lane Change"},
  {KEY_ACTION_AP_LEFT_LANE_CHANGE, "ap_left_lane_change", "AP Left Lane Change"}
};

static const char *keyboardActionCode(uint8_t action) {
  for (const auto &entry : keyboardActionList) if (entry.id == action) return entry.code;
  return "none";
}

static bool keyboardActionParse(const String &code, uint8_t &action) {
  for (const auto &entry : keyboardActionList) {
    if (code == entry.code) { action = entry.id; return true; }
  }
  return false;
}

static bool keyboardActionSupported(uint8_t action) {
  if (action == KEY_ACTION_AP_RIGHT_LANE_CHANGE || action == KEY_ACTION_AP_LEFT_LANE_CHANGE)
    return activeTurnSignalVariant == TURN_SIGNAL_STALK;
  if (action == KEY_ACTION_ACCEL_MODE_TOGGLE || action == KEY_ACTION_PERFORMANCE_MODE)
    return activeProfilePedalMapSupported();
  if (action == KEY_ACTION_AUTO_BLINKER_TOGGLE) return activeProfileAdvancedEapSupported();
  if (action == KEY_ACTION_LEFT_BLINKER || action == KEY_ACTION_RIGHT_BLINKER)
    return activeTurnSignalVariant != TURN_SIGNAL_UNSET;
  if (action == KEY_ACTION_BATTERY_PREHEAT)
    return activeProfilePreheatSupported() && !canMaintenanceActive();
  return action <= KEY_ACTION_AP_LEFT_LANE_CHANGE;
}

static void keyboardRunAction(uint8_t action) {
  if (!keyboardActionSupported(action)) return;
  switch (action) {
    case KEY_ACTION_NOA_CANCEL: handleKeyboardCancelAction(); break;
    case KEY_ACTION_ACCEL_MODE_TOGGLE: requestPedalMapToggleFromButton(); break;
    case KEY_ACTION_PERFORMANCE_MODE: requestPedalMapPerformanceFromButton(); break;
    case KEY_ACTION_RESEARCH_CAPTURE_A: researchCaptureRequest(RESEARCH_CAPTURE_LABEL_A); break;
    case KEY_ACTION_RESEARCH_CAPTURE_B: researchCaptureRequest(RESEARCH_CAPTURE_LABEL_B); break;
    case KEY_ACTION_RESEARCH_CAPTURE_C: researchCaptureRequest(RESEARCH_CAPTURE_LABEL_C); break;
    case KEY_ACTION_RESEARCH_CAPTURE_D: researchCaptureRequest(RESEARCH_CAPTURE_LABEL_D); break;
    case KEY_ACTION_RESEARCH_CAPTURE_RESET: researchCaptureReset(); break;
    case KEY_ACTION_TLSSC_TOGGLE: toggleTlsscEnabledFromButton(); break;
    case KEY_ACTION_AUTO_BLINKER_TOGGLE: toggleAutoBlinkerEnabledFromButton(); break;
    case KEY_ACTION_LEFT_BLINKER: requestTurnSignalPulseFromButton(1); break;
    case KEY_ACTION_RIGHT_BLINKER: requestTurnSignalPulseFromButton(2); break;
    case KEY_ACTION_BATTERY_PREHEAT: togglePreheatEnabledFromButton(); break;
    case KEY_ACTION_FSD_VISUALISATION: toggleFsdSettingsFromButton(); break;
    case KEY_ACTION_AP_RIGHT_LANE_CHANGE: requestApLaneChangeFromButton(2); break;
    case KEY_ACTION_AP_LEFT_LANE_CHANGE: requestApLaneChangeFromButton(1); break;
    default: break;
  }
}
