#pragma once
#include <strings.h>

// One BLE HID-over-GATT keyboard with its own configuration, task and commands.
// The keyboard must expose the Boot Keyboard Input characteristic (0x2A22).
// Only the C6 BLE host and its operation mutex are shared with other clients.
static constexpr uint8_t KEYBOARD_MAX_CANDIDATES = 8;
static constexpr uint8_t KEYBOARD_MAX_BINDINGS = 24;
static constexpr uint32_t KEYBOARD_RETRY_MS = 7000;

struct KeyboardCandidate {
  char address[24];
  char name[32];
  int16_t rssi;
  uint8_t addressType;
};

struct KeyboardBinding {
  uint16_t key; // high byte: HID modifier mask; low byte: HID usage
  uint8_t action;
  uint8_t reserved;
};

static portMUX_TYPE keyboardMux = portMUX_INITIALIZER_UNLOCKED;
static KeyboardCandidate keyboardCandidates[KEYBOARD_MAX_CANDIDATES] = {};
static uint8_t keyboardCandidateCount = 0;
static KeyboardBinding keyboardBindings[KEYBOARD_MAX_BINDINGS] = {};
static char keyboardAddress[24] = "";
static char keyboardName[32] = "";
static char keyboardError[80] = "";
static uint8_t keyboardAddressType = 0;
static bool keyboardScanning = false;
static bool keyboardConnecting = false;
static volatile bool keyboardConnected = false;
static volatile bool keyboardReady = false;
static bool keyboardManualPause = false;
static int16_t keyboardRssi = -127;
static uint16_t keyboardLastKey = 0;
static uint32_t keyboardLastKeySeq = 0;
static uint32_t keyboardEventCount = 0;
static uint32_t keyboardRetryAt = 0;
static bool keyboardLearning = false;
static uint32_t keyboardLearnUntil = 0;
static uint8_t keyboardPreviousKeys[6] = {};
static uint8_t keyboardPreviousMods = 0;
static BLEClient *keyboardClient = nullptr;
static TaskHandle_t keyboardTaskHandle = nullptr;
static bool keyboardEnabled = false;
static bool keyboardAutoConnect = true;
enum KeyboardCommand : uint8_t {
  KEY_CMD_NONE, KEY_CMD_SCAN, KEY_CMD_PAIR, KEY_CMD_CONNECT, KEY_CMD_FORGET, KEY_CMD_DISCONNECT
};
static uint8_t keyboardCommand = KEY_CMD_NONE;
static char keyboardCommandAddress[24] = "";
static uint8_t keyboardActionsPending[16] = {};
static uint8_t keyboardActionHead = 0, keyboardActionTail = 0;

static bool keyboardIsEnabled() {
  bool enabled;
  portENTER_CRITICAL(&keyboardMux);
  enabled = keyboardEnabled;
  portEXIT_CRITICAL(&keyboardMux);
  return enabled;
}

static bool keyboardPersistOptions(bool enabled, bool automatic) {
  Preferences p;
  if (!p.begin("blekbd", false)) return false;
  const bool ok = P4_CAN_DIAG_NVS_WRITE(2, p.putBool("enabled", enabled)) == 1 &&
                  P4_CAN_DIAG_NVS_WRITE(2, p.putBool("auto", automatic)) == 1;
  p.end();
  if (ok) {
    portENTER_CRITICAL(&keyboardMux);
    keyboardEnabled = enabled;
    keyboardAutoConnect = automatic;
    if (enabled) keyboardRetryAt = millis() + 1000;
    else {
      keyboardReady = false;
      keyboardLearning = false;
      keyboardActionHead = keyboardActionTail = 0;
    }
    portEXIT_CRITICAL(&keyboardMux);
  }
  return ok;
}

static bool keyboardQueueCommand(uint8_t cmd, const char *address = nullptr) {
  portENTER_CRITICAL(&keyboardMux);
  if (keyboardCommand != KEY_CMD_NONE) { portEXIT_CRITICAL(&keyboardMux); return false; }
  keyboardCommand = cmd;
  snprintf(keyboardCommandAddress, sizeof(keyboardCommandAddress), "%s", address ? address : "");
  portEXIT_CRITICAL(&keyboardMux);
  return true;
}

static void keyboardSetError(const char *message) {
  portENTER_CRITICAL(&keyboardMux);
  snprintf(keyboardError, sizeof(keyboardError), "%s", message ? message : "Unknown keyboard error");
  keyboardReady = false;
  portEXIT_CRITICAL(&keyboardMux);
}

static BLEClient *keyboardClientPointer() { return keyboardClient; }

static void keyboardRuntimeStopped() {
  portENTER_CRITICAL(&keyboardMux);
  keyboardClient = nullptr;
  keyboardConnected = false;
  keyboardReady = false;
  keyboardConnecting = false;
  keyboardScanning = false;
  keyboardRetryAt = 0;
  keyboardLearning = false;
  keyboardRssi = -127;
  memset(keyboardPreviousKeys, 0, sizeof(keyboardPreviousKeys));
  keyboardPreviousMods = 0;
  portEXIT_CRITICAL(&keyboardMux);
}

static void keyboardDisconnect() {
  if (keyboardClient && keyboardClient->isConnected()) keyboardClient->disconnect();
  portENTER_CRITICAL(&keyboardMux);
  keyboardConnected = false;
  keyboardReady = false;
  keyboardConnecting = false;
  keyboardScanning = false;
  keyboardLearning = false;
  keyboardRetryAt = 0;
  keyboardActionHead = keyboardActionTail = 0;
  memset(keyboardPreviousKeys, 0, sizeof(keyboardPreviousKeys));
  keyboardPreviousMods = 0;
  portEXIT_CRITICAL(&keyboardMux);
}

static bool keyboardSaveBindings() {
  KeyboardBinding snapshot[KEYBOARD_MAX_BINDINGS];
  portENTER_CRITICAL(&keyboardMux);
  memcpy(snapshot, keyboardBindings, sizeof(snapshot));
  portEXIT_CRITICAL(&keyboardMux);
  Preferences p;
  if (!p.begin("blekbd", false)) return false;
  const size_t written = P4_CAN_DIAG_NVS_WRITE(2, p.putBytes("bindings", snapshot, sizeof(snapshot)));
  p.end();
  return written == sizeof(snapshot);
}

static void keyboardLoadConfig() {
  Preferences p;
  if (!p.begin("blekbd", true)) return;
  String address = p.getString("address", "");
  String name = p.getString("name", "BLE Keyboard");
  uint8_t type = p.getUChar("addrType", 0);
  const bool enabled = p.getBool("enabled", false);
  const bool automatic = p.getBool("auto", true);
  KeyboardBinding saved[KEYBOARD_MAX_BINDINGS] = {};
  if (p.getBytesLength("bindings") == sizeof(saved)) p.getBytes("bindings", saved, sizeof(saved));
  p.end();
  if (address.length() != 17 || type > 3) address = "";
  portENTER_CRITICAL(&keyboardMux);
  snprintf(keyboardAddress, sizeof(keyboardAddress), "%s", address.c_str());
  snprintf(keyboardName, sizeof(keyboardName), "%s", name.c_str());
  keyboardAddressType = type;
  keyboardEnabled = enabled;
  keyboardAutoConnect = automatic;
  for (uint8_t i = 0; i < KEYBOARD_MAX_BINDINGS; i++) {
    const uint8_t action = saved[i].action;
    if (saved[i].key && action <= KEY_ACTION_AP_LEFT_LANE_CHANGE)
      keyboardBindings[i] = saved[i];
  }
  keyboardRetryAt = millis() + 3000;
  portEXIT_CRITICAL(&keyboardMux);
}

static bool keyboardPersistIdentity() {
  char address[24], name[32];
  uint8_t type;
  portENTER_CRITICAL(&keyboardMux);
  snprintf(address, sizeof(address), "%s", keyboardAddress);
  snprintf(name, sizeof(name), "%s", keyboardName);
  type = keyboardAddressType;
  portEXIT_CRITICAL(&keyboardMux);
  Preferences p;
  if (!p.begin("blekbd", false)) return false;
  const bool ok = P4_CAN_DIAG_NVS_WRITE(2, p.putString("address", address)) == strlen(address) &&
                  P4_CAN_DIAG_NVS_WRITE(2, p.putString("name", name)) == strlen(name) &&
                  P4_CAN_DIAG_NVS_WRITE(2, p.putUChar("addrType", type)) == 1;
  p.end();
  return ok;
}

static void keyboardClearSaved() {
  Preferences p;
  if (p.begin("blekbd", false)) {
    P4_CAN_DIAG_NVS_WRITE(2, p.remove("address"));
    P4_CAN_DIAG_NVS_WRITE(2, p.remove("name"));
    P4_CAN_DIAG_NVS_WRITE(2, p.remove("addrType"));
    P4_CAN_DIAG_NVS_WRITE(2, p.remove("bindings"));
    p.end();
  }
  portENTER_CRITICAL(&keyboardMux);
  keyboardAddress[0] = '\0';
  keyboardName[0] = '\0';
  keyboardCandidateCount = 0;
  keyboardReady = false;
  keyboardConnected = false;
  keyboardRetryAt = 0;
  keyboardLearning = false;
  keyboardRssi = -127;
  keyboardManualPause = false;
  keyboardActionHead = keyboardActionTail = 0;
  memset(keyboardBindings, 0, sizeof(keyboardBindings));
  memset(keyboardPreviousKeys, 0, sizeof(keyboardPreviousKeys));
  keyboardPreviousMods = 0;
  portEXIT_CRITICAL(&keyboardMux);
}

static void keyboardAdvertised(BLEAdvertisedDevice dev) {
  char address[24];
  snprintf(address, sizeof(address), "%s", dev.getAddress().toString().c_str());
  if (!dev.haveServiceUUID() || !dev.isAdvertisingService(BLEUUID((uint16_t)0x1812))) return;
  const String advertisedName(dev.getName().c_str());
  portENTER_CRITICAL(&keyboardMux);
  uint8_t index = 0;
  while (index < keyboardCandidateCount && strcasecmp(keyboardCandidates[index].address, address) != 0) index++;
  if (index == keyboardCandidateCount && keyboardCandidateCount < KEYBOARD_MAX_CANDIDATES) keyboardCandidateCount++;
  if (index < KEYBOARD_MAX_CANDIDATES) {
    KeyboardCandidate &candidate = keyboardCandidates[index];
    snprintf(candidate.address, sizeof(candidate.address), "%s", address);
    snprintf(candidate.name, sizeof(candidate.name), "%s", advertisedName.length() ? advertisedName.c_str() : "BLE HID Keyboard");
    candidate.addressType = dev.getAddressType();
    candidate.rssi = (int16_t)dev.getRSSI();
  }
  portEXIT_CRITICAL(&keyboardMux);
}

class KeyboardAdvertisedCallbacks : public BLEAdvertisedDeviceCallbacks {
 public:
  void onResult(BLEAdvertisedDevice dev) override { keyboardAdvertised(dev); }
};
static KeyboardAdvertisedCallbacks keyboardAdvertisedCallbacks;

static void keyboardScan() {
  portENTER_CRITICAL(&keyboardMux);
  keyboardCandidateCount = 0;
  memset(keyboardCandidates, 0, sizeof(keyboardCandidates));
  keyboardScanning = true;
  keyboardError[0] = '\0';
  portEXIT_CRITICAL(&keyboardMux);
  BLEScan *scan = BLEDevice::getScan();
  if (!scan) {
    keyboardSetError("BLE scan unavailable");
    portENTER_CRITICAL(&keyboardMux);
    keyboardScanning = false;
    portEXIT_CRITICAL(&keyboardMux);
    return;
  }
  scan->setAdvertisedDeviceCallbacks(&keyboardAdvertisedCallbacks);
  scan->setActiveScan(true);
  scan->clearResults();
  scan->start(6, false);
  if (p4BleAwaitHostIdle(1000)) scan->clearResults();
  else keyboardSetError("BLE scan callbacks still busy");
  scan->setAdvertisedDeviceCallbacks(&s3xyAdvertisedCallbacks);
  portENTER_CRITICAL(&keyboardMux);
  keyboardScanning = false;
  portEXIT_CRITICAL(&keyboardMux);
}

class KeyboardClientCallbacks : public BLEClientCallbacks {
 public:
  void onConnect(BLEClient *client) override {
    (void)client;
    portENTER_CRITICAL(&keyboardMux);
    keyboardConnected = true;
    portEXIT_CRITICAL(&keyboardMux);
  }
  void onDisconnect(BLEClient *client) override {
    (void)client;
    portENTER_CRITICAL(&keyboardMux);
    keyboardConnected = false;
    keyboardReady = false;
    keyboardConnecting = false;
    keyboardRetryAt = millis() + KEYBOARD_RETRY_MS;
    keyboardRssi = -127;
    memset(keyboardPreviousKeys, 0, sizeof(keyboardPreviousKeys));
    keyboardPreviousMods = 0;
    portEXIT_CRITICAL(&keyboardMux);
  }
};
static KeyboardClientCallbacks keyboardClientCallbacks;

static void keyboardHandleKey(uint16_t key) {
  uint8_t action = KEY_ACTION_NONE;
  portENTER_CRITICAL(&keyboardMux);
  keyboardLastKey = key;
  keyboardLastKeySeq++;
  keyboardEventCount++;
  if (keyboardLearning && int32_t(millis() - keyboardLearnUntil) >= 0) keyboardLearning = false;
  if (keyboardEnabled && keyboardReady && !keyboardLearning) {
    for (uint8_t i = 0; i < KEYBOARD_MAX_BINDINGS; i++) {
      if (keyboardBindings[i].key == key) { action = keyboardBindings[i].action; break; }
    }
  }
  portEXIT_CRITICAL(&keyboardMux);
  if (action != KEY_ACTION_NONE) {
    portENTER_CRITICAL(&keyboardMux);
    const uint8_t next = (keyboardActionHead + 1) % 16;
    if (next != keyboardActionTail) {
      keyboardActionsPending[keyboardActionHead] = action;
      keyboardActionHead = next;
    }
    portEXIT_CRITICAL(&keyboardMux);
  }
}

static void keyboardNotify(BLERemoteCharacteristic *chr, uint8_t *data, size_t len, bool isNotify) {
  (void)chr; (void)isNotify;
  if (!data || len != 8) return; // USB/BLE boot keyboard report: modifiers, reserved, six keys.
  for (uint8_t i = 2; i < 8; i++) if (data[i] >= 1 && data[i] <= 3) return; // rollover/error
  uint16_t edges[14] = {};
  uint8_t count = 0;
  portENTER_CRITICAL(&keyboardMux);
  if (keyboardReady) {
    for (uint8_t bit = 0; bit < 8; bit++) {
      const uint8_t mask = 1U << bit;
      if ((data[0] & mask) && !(keyboardPreviousMods & mask))
        edges[count++] = (uint16_t(data[0]) << 8) | (0xe0 + bit);
    }
    for (uint8_t i = 2; i < 8; i++) {
      const uint8_t usage = data[i];
      if (usage < 4) continue;
      bool alreadyPressed = false;
      for (uint8_t j = 0; j < 6; j++) if (keyboardPreviousKeys[j] == usage) alreadyPressed = true;
      if (!alreadyPressed) edges[count++] = (uint16_t(data[0]) << 8) | usage;
    }
    memcpy(keyboardPreviousKeys, data + 2, 6);
    keyboardPreviousMods = data[0];
  }
  portEXIT_CRITICAL(&keyboardMux);
  for (uint8_t i = 0; i < count; i++) keyboardHandleKey(edges[i]);
}

static void keyboardConnect(bool automatic) {
  if (!keyboardIsEnabled() || !s3xyBleInitialized) return;
  char address[24];
  uint8_t type;
  int16_t connectedRssi = -127;
  portENTER_CRITICAL(&keyboardMux);
  snprintf(address, sizeof(address), "%s", keyboardAddress);
  type = keyboardAddressType;
  keyboardConnecting = true;
  keyboardError[0] = '\0';
  keyboardRetryAt = millis() + KEYBOARD_RETRY_MS;
  portEXIT_CRITICAL(&keyboardMux);
  if (!address[0] || type > 3) { keyboardSetError("No saved keyboard address"); goto done; }
  if (!keyboardClient) {
    keyboardClient = BLEDevice::createClient();
    s3xyLastCreatedClient = keyboardClient;
    if (!keyboardClient) { keyboardSetError("BLE client unavailable"); goto done; }
    keyboardClient->setClientCallbacks(&keyboardClientCallbacks, false);
  }
  if (keyboardClient->isConnected()) keyboardClient->disconnect();
  portENTER_CRITICAL(&keyboardMux);
  keyboardReady = false;
  portEXIT_CRITICAL(&keyboardMux);
  BLESecurity::resetSecurity();
  BLESecurity::setForceAuthentication(false);
  p4BleSecurityBeginAttempt();
  if (!keyboardClient->connect(BLEAddress(address, type), type)) {
    keyboardSetError("Keyboard connection failed; check pairing mode / power");
    goto done;
  }
  {
    char securityError[64] = {};
    P4BleSecurityResult result;
    if (!p4BleSecureClient(keyboardClient, securityError, sizeof(securityError), &result, keyboardIsEnabled)) {
      keyboardSetError(securityError);
      keyboardClient->disconnect();
      goto done;
    }
  }
  {
    BLERemoteService *hid = keyboardClient->getService(BLEUUID((uint16_t)0x1812));
    if (!hid) { keyboardSetError("HID service 0x1812 missing"); keyboardClient->disconnect(); goto done; }
    BLERemoteCharacteristic *protocol = hid->getCharacteristic(BLEUUID((uint16_t)0x2a4e));
    if (protocol) {
      uint8_t bootMode = 0;
      if (!protocol->writeValue(&bootMode, 1, true)) {
        keyboardSetError("Cannot select keyboard boot protocol");
        keyboardClient->disconnect(); goto done;
      }
    }
    BLERemoteCharacteristic *input = hid->getCharacteristic(BLEUUID((uint16_t)0x2a22));
    if (!input || !input->canNotify()) {
      keyboardSetError("Boot Keyboard Input 0x2A22 unavailable");
      keyboardClient->disconnect(); goto done;
    }
    input->registerForNotify(keyboardNotify);
    vTaskDelay(pdMS_TO_TICKS(100));
    if (!keyboardClient->isConnected()) {
      keyboardSetError("Keyboard disconnected during subscription");
      goto done;
    }
  }
  if (!automatic && !keyboardPersistIdentity()) {
    keyboardSetError("Keyboard settings could not be saved");
    keyboardClient->disconnect();
    goto done;
  }
  connectedRssi = (int16_t)keyboardClient->getRssi();
  portENTER_CRITICAL(&keyboardMux);
  keyboardReady = true;
  keyboardConnected = true;
  keyboardRssi = connectedRssi;
  keyboardError[0] = '\0';
  keyboardManualPause = false;
  memset(keyboardPreviousKeys, 0, sizeof(keyboardPreviousKeys));
  keyboardPreviousMods = 0;
  portEXIT_CRITICAL(&keyboardMux);
done:
  portENTER_CRITICAL(&keyboardMux);
  keyboardConnecting = false;
  portEXIT_CRITICAL(&keyboardMux);
}

static void keyboardPair(const char *address) {
  KeyboardCandidate candidate = {};
  bool found = false;
  portENTER_CRITICAL(&keyboardMux);
  const bool alreadyPaired = keyboardAddress[0] != '\0';
  for (uint8_t i = 0; i < keyboardCandidateCount; i++) {
    if (strcasecmp(address, keyboardCandidates[i].address) == 0) {
      candidate = keyboardCandidates[i]; found = true; break;
    }
  }
  portEXIT_CRITICAL(&keyboardMux);
  if (alreadyPaired) { keyboardSetError("Forget the saved keyboard before pairing another"); return; }
  if (!found) { keyboardSetError("Scan for this keyboard again"); return; }
  if (keyboardClient && keyboardClient->isConnected()) keyboardClient->disconnect();
  portENTER_CRITICAL(&keyboardMux);
  snprintf(keyboardAddress, sizeof(keyboardAddress), "%s", candidate.address);
  snprintf(keyboardName, sizeof(keyboardName), "%s", candidate.name);
  keyboardAddressType = candidate.addressType;
  keyboardManualPause = false;
  portEXIT_CRITICAL(&keyboardMux);
  keyboardConnect(false);
  bool ready;
  portENTER_CRITICAL(&keyboardMux);
  ready = keyboardReady;
  portEXIT_CRITICAL(&keyboardMux);
  if (!ready) {
    if (keyboardClient && keyboardClient->isConnected()) keyboardClient->disconnect();
    portENTER_CRITICAL(&keyboardMux);
    keyboardAddress[0] = '\0';
    keyboardRetryAt = 0;
    portEXIT_CRITICAL(&keyboardMux);
  }
}

static void keyboardForget() {
  char address[24];
  portENTER_CRITICAL(&keyboardMux);
  snprintf(address, sizeof(address), "%s", keyboardAddress);
  keyboardManualPause = true;
  portEXIT_CRITICAL(&keyboardMux);
  if (keyboardClient && keyboardClient->isConnected()) keyboardClient->disconnect();
  if (address[0]) p4BleSharedRemoveBond(address);
  keyboardClearSaved();
}

static void keyboardAutoTick() {
  char address[24];
  bool ready, connecting, paused, automatic;
  uint32_t retryAt;
  portENTER_CRITICAL(&keyboardMux);
  snprintf(address, sizeof(address), "%s", keyboardAddress);
  ready = keyboardReady;
  connecting = keyboardConnecting;
  paused = keyboardManualPause;
  automatic = keyboardAutoConnect;
  retryAt = keyboardRetryAt;
  portEXIT_CRITICAL(&keyboardMux);
  if (!address[0] || ready || connecting || paused || !automatic || !retryAt ||
      int32_t(millis() - retryAt) < 0) return;
  keyboardConnect(true);
}

static void keyboardSetLearning(bool enabled) {
  portENTER_CRITICAL(&keyboardMux);
  keyboardLearning = enabled && keyboardReady;
  keyboardLearnUntil = millis() + 30000;
  if (enabled) keyboardActionHead = keyboardActionTail = 0;
  portEXIT_CRITICAL(&keyboardMux);
}

static bool keyboardSetBinding(uint16_t key, uint8_t action) {
  if ((key & 0xff) < 4 || action > KEY_ACTION_AP_LEFT_LANE_CHANGE) return false;
  KeyboardBinding old[KEYBOARD_MAX_BINDINGS];
  bool found = false;
  portENTER_CRITICAL(&keyboardMux);
  memcpy(old, keyboardBindings, sizeof(old));
  for (uint8_t i = 0; i < KEYBOARD_MAX_BINDINGS; i++) {
    if (keyboardBindings[i].key == key) {
      keyboardBindings[i].action = action;
      if (action == KEY_ACTION_NONE) keyboardBindings[i].key = 0;
      found = true; break;
    }
  }
  if (!found && action != KEY_ACTION_NONE) {
    for (uint8_t i = 0; i < KEYBOARD_MAX_BINDINGS; i++) {
      if (!keyboardBindings[i].key) {
        keyboardBindings[i] = {key, action, 0}; found = true; break;
      }
    }
  }
  portEXIT_CRITICAL(&keyboardMux);
  if (!found) return action == KEY_ACTION_NONE;
  if (keyboardSaveBindings()) return true;
  portENTER_CRITICAL(&keyboardMux);
  memcpy(keyboardBindings, old, sizeof(old));
  portEXIT_CRITICAL(&keyboardMux);
  return false;
}

static void keyboardTask(void *arg) {
  (void)arg;
  for (;;) {
    uint8_t command = KEY_CMD_NONE;
    char address[24] = {};
    const bool hostReady = s3xyBleInitialized && !p4BleHostDrainIsPending();
    portENTER_CRITICAL(&keyboardMux);
    if (keyboardCommand != KEY_CMD_NONE && (hostReady || !keyboardEnabled)) {
      command = keyboardCommand;
      snprintf(address, sizeof(address), "%s", keyboardCommandAddress);
      keyboardCommand = KEY_CMD_NONE;
    }
    portEXIT_CRITICAL(&keyboardMux);

    if (command != KEY_CMD_NONE || keyboardIsEnabled()) {
      if (bleOperationBegin()) {
        if (!keyboardIsEnabled()) {
          keyboardDisconnect();
          if (!s3xyBluetoothMasterIsEnabled() && s3xyMapperTaskIsRunning()) s3xyRequestRuntimeStop();
        } else if (s3xyBleInitialized && keyboardIsEnabled() && !p4BleHostDrainIsPending()) {
          if (command == KEY_CMD_SCAN) keyboardScan();
          else if (command == KEY_CMD_PAIR) keyboardPair(address);
          else if (command == KEY_CMD_CONNECT) keyboardConnect(false);
          else if (command == KEY_CMD_FORGET) keyboardForget();
          else keyboardAutoTick();
        }
        bleOperationEnd();
      }
    }

    uint8_t action = KEY_ACTION_NONE;
    portENTER_CRITICAL(&keyboardMux);
    if (keyboardActionTail != keyboardActionHead) {
      action = keyboardActionsPending[keyboardActionTail];
      keyboardActionTail = (keyboardActionTail + 1) % 16;
    }
    portEXIT_CRITICAL(&keyboardMux);
    if (action != KEY_ACTION_NONE && keyboardIsEnabled()) keyboardRunAction(action);
    vTaskDelay(pdMS_TO_TICKS(30));
  }
}

static String keyboardJsonEscape(const char *value) {
  String out;
  for (const char *p = value ? value : ""; *p; ++p) {
    if (*p == '"' || *p == '\\') out += '\\';
    if ((uint8_t)*p >= 0x20) out += *p;
  }
  return out;
}

static String keyboardStatsToJson() {
  KeyboardCandidate candidates[KEYBOARD_MAX_CANDIDATES];
  KeyboardBinding bindings[KEYBOARD_MAX_BINDINGS];
  char address[24], name[32], error[80];
  uint8_t count;
  bool scanning, connecting, connected, ready, enabled, automatic;
  bool learning;
  uint16_t lastKey;
  uint32_t lastSeq, events;
  int16_t rssi;
  portENTER_CRITICAL(&keyboardMux);
  memcpy(candidates, keyboardCandidates, sizeof(candidates));
  memcpy(bindings, keyboardBindings, sizeof(bindings));
  count = keyboardCandidateCount;
  snprintf(address, sizeof(address), "%s", keyboardAddress);
  snprintf(name, sizeof(name), "%s", keyboardName);
  snprintf(error, sizeof(error), "%s", keyboardError);
  scanning = keyboardScanning;
  connecting = keyboardConnecting;
  connected = keyboardConnected;
  ready = keyboardReady;
  enabled = keyboardEnabled;
  automatic = keyboardAutoConnect;
  learning = keyboardLearning && int32_t(millis() - keyboardLearnUntil) < 0;
  lastKey = keyboardLastKey;
  lastSeq = keyboardLastKeySeq;
  events = keyboardEventCount;
  rssi = keyboardRssi;
  portEXIT_CRITICAL(&keyboardMux);
  String j;
  j.reserve(1900);
  JsonWriterArduino jw(j);
  jw.boolean("bluetoothEnabled", enabled);
  jw.boolean("autoConnect", automatic);
  jw.boolean("scanning", scanning);
  jw.boolean("connecting", connecting);
  jw.boolean("connected", connected);
  jw.boolean("ready", ready);
  jw.boolean("learning", learning);
  jw.string("address", keyboardJsonEscape(address));
  jw.string("name", keyboardJsonEscape(name));
  jw.string("error", keyboardJsonEscape(error));
  jw.i32("rssi", rssi);
  jw.u32("lastKey", lastKey);
  jw.u32("lastKeySeq", lastSeq);
  jw.u32("eventCount", events);
  jw.finish();
  j.remove(j.length() - 1);
  j += ",\"candidates\":[";
  for (uint8_t i = 0; i < count; i++) {
    if (i) j += ',';
    j += "{\"address\":\"" + keyboardJsonEscape(candidates[i].address) + "\",\"name\":\"" +
         keyboardJsonEscape(candidates[i].name) + "\",\"rssi\":" + String(candidates[i].rssi) + "}";
  }
  j += "],\"bindings\":[";
  bool first = true;
  for (uint8_t i = 0; i < KEYBOARD_MAX_BINDINGS; i++) {
    if (!bindings[i].key || !bindings[i].action) continue;
    if (!first) j += ',';
    first = false;
    j += "{\"key\":" + String(bindings[i].key) + ",\"action\":\"" +
         keyboardActionCode(bindings[i].action) + "\"}";
  }
  j += "]}";
  return j;
}
