/*
 *    Copyright 2025 UDFOwner
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 *
 *    More details: https://udfsoft.com/
 */

#include "commands.h"
#include "config.h"

#include <stdio.h>

#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>

#include <EEPROM.h>

#include <PinRelayController.h>

#define COMMAND_RESULT_SIZE 128

#define EEPROM_SIZE 512
#define EEPROM_MARKER 12345
#define SETTINGS_VERSION 1

struct DeviceSettings {
  uint16_t marker;
  uint8_t version;
  uint8_t rememberRelayState;
  uint8_t relayStates[RELAY_CHANNELS_COUNT];
};

DeviceSettings deviceSettings;

PinRelayController relay(relayPins, RELAY_CHANNELS_COUNT);

// ========================
// EEPROM SETTINGS
// ========================

bool saveDeviceSettings() {
  EEPROM.put(0, deviceSettings);
  return EEPROM.commit();
}

bool loadDeviceSettings() {
  EEPROM.get(0, deviceSettings);

  if (deviceSettings.marker != EEPROM_MARKER || deviceSettings.version != SETTINGS_VERSION || deviceSettings.rememberRelayState > 1) {
    return false;
  }

  uint8_t count = relay.getChannelsCount();

  if (count > RELAY_CHANNELS_COUNT) {
    count = RELAY_CHANNELS_COUNT;
  }

  for (uint8_t i = 0; i < count; i++) {
    if (deviceSettings.relayStates[i] > 1) {
      return false;
    }
  }

  return true;
}

bool saveRelayStates() {

  if (!deviceSettings.rememberRelayState) {
    return true;
  }

  uint8_t count = relay.getChannelsCount();

  if (count > RELAY_CHANNELS_COUNT) {
    count = RELAY_CHANNELS_COUNT;
  }

  bool changed = false;

  for (uint8_t i = 0; i < count; i++) {

    uint8_t state = relay.getState(i) ? 1 : 0;

    if (deviceSettings.relayStates[i] != state) {
      deviceSettings.relayStates[i] = state;
      changed = true;
    }
  }

  if (changed) {
    return saveDeviceSettings();
  }

  return true;
}

void restoreRelayStates() {

  if (!deviceSettings.rememberRelayState) {
    return;
  }

  uint8_t count = relay.getChannelsCount();

  if (count > RELAY_CHANNELS_COUNT) {
    count = RELAY_CHANNELS_COUNT;
  }

  for (uint8_t i = 0; i < count; i++) {

    if (deviceSettings.relayStates[i]) {
      relay.setOn(i);
    } else {
      relay.setOff(i);
    }
  }
}

// ========================
// END EEPROM SETTINGS
// ========================

void commands_setup() {
  EEPROM.begin(EEPROM_SIZE);

  // Сначала инициализируем GPIO и выключаем реле
  relay.begin();

  if (!loadDeviceSettings()) {

    memset(&deviceSettings, 0, sizeof(deviceSettings));

    deviceSettings.marker = EEPROM_MARKER;
    deviceSettings.version = SETTINGS_VERSION;
    deviceSettings.rememberRelayState = 1;

    saveDeviceSettings();

  } else {

    // Настройки найдены — восстанавливаем реле
    restoreRelayStates();
  }
}

// =======================
// Private Commands
// =======================

static void cmdReboot(char* result, size_t resultSize, const char* param, CommandResultCallback callback) {
  if (callback) {
    callback(COMMAND_REBOOT, param, "Successful");
  }

  delay(300);

  ESP.restart();
}

static void cmdHardReset(char* result, size_t resultSize, const char* param, CommandResultCallback callback) {
  if (callback) {
    callback(COMMAND_HARDRESET, param, "Successful");
  }

  yield();
  delay(500);

  WiFi.disconnect(true);
  delay(200);
  ESP.eraseConfig();
  delay(300);

  ESP.restart();
}

// =======================
// Public Commands
// =======================
void commands_setReboot(const char* param, CommandResultCallback callback) {
  char result[COMMAND_RESULT_SIZE] = { 0 };
  cmdReboot(result, COMMAND_RESULT_SIZE, param, callback);
}

void commands_setHardReset(const char* param, CommandResultCallback callback) {
  char result[COMMAND_RESULT_SIZE] = { 0 };
  cmdHardReset(result, COMMAND_RESULT_SIZE, param, callback);
}

void commands_setRelayOn(const char* param, CommandResultCallback callback) {

  int channel = (param != nullptr) ? atoi(param) : 0;

  if (channel == 0) {

    uint8_t count = relay.getChannelsCount();

    for (uint8_t i = 0; i < count; i++) {
      relay.setOn(i);
    }

  } else {

    relay.setOn(channel);
  }

  bool result = saveRelayStates();

  if (callback) {
    callback(
      COMMAND_RELAY_ON,
      param,
      result ? "Successful" : "EEPROM write error");
  }
}

void commands_setRelayOff(const char* param, CommandResultCallback callback) {

  int channel = (param != nullptr) ? atoi(param) : 0;

  if (channel == 0) {

    uint8_t count = relay.getChannelsCount();

    for (uint8_t i = 0; i < count; i++) {
      relay.setOff(i);
    }

  } else {

    relay.setOff(channel);
  }

  bool result = saveRelayStates();

  if (callback) {
    callback(
      COMMAND_RELAY_OFF,
      param,
      result ? "Successful" : "EEPROM write error");
  }
}

void commands_setRememberRelayState(
  const char* param,
  CommandResultCallback callback) {

  uint8_t enabled = (param != nullptr) ? atoi(param) : 0;

  deviceSettings.rememberRelayState = enabled ? 1 : 0;

  if (enabled) {

    uint8_t count = relay.getChannelsCount();

    if (count > RELAY_CHANNELS_COUNT) {
      count = RELAY_CHANNELS_COUNT;
    }

    for (uint8_t i = 0; i < count; i++) {
      deviceSettings.relayStates[i] =
        relay.getState(i) ? 1 : 0;
    }
  }

  bool result = saveDeviceSettings();

  if (callback) {
    callback(
      COMMAND_SET_REMEMBER_RELAY_STATE,
      param,
      result ? "Successful" : "Write error");
  }
}


void commands_getSettings(
  const char* param,
  CommandResultCallback callback) {

  if (!callback) {
    return;
  }

  char result[COMMAND_RESULT_SIZE] = { 0 };

  // Начало JSON
  int written = snprintf(
    result,
    sizeof(result),
    "{\"rememberRelayState\":%u,\"relayStates\":[",
    deviceSettings.rememberRelayState);

  if (written < 0 || written >= sizeof(result)) {
    callback(COMMAND_GET_SETTINGS, param, "Response format error");
    return;
  }

  size_t offset = written;

  // Добавляем состояния реле
  for (uint8_t i = 0; i < RELAY_CHANNELS_COUNT; i++) {

    written = snprintf(
      result + offset,
      sizeof(result) - offset,
      "%s%u",
      (i == 0) ? "" : ",",
      relay.getState(i) ? 1 : 0);

    if (written < 0 || written >= sizeof(result) - offset) {
      callback(COMMAND_GET_SETTINGS, param, "Response too large");
      return;
    }

    offset += written;
  }

  // Конец JSON
  written = snprintf(
    result + offset,
    sizeof(result) - offset,
    "]}");

  if (written < 0 || written >= sizeof(result) - offset) {
    callback(COMMAND_GET_SETTINGS, param, "Response too large");
    return;
  }

  callback(COMMAND_GET_SETTINGS, param, result);
}

void commands_getRelayState(
  const char* param,
  CommandResultCallback callback) {

  if (!callback) {
    return;
  }

  int relayIndex = param ? atoi(param) : 0;

  char result[COMMAND_RESULT_SIZE] = { 0 };

  if (relayIndex < 0 || relayIndex > RELAY_CHANNELS_COUNT) {
    callback(COMMAND_GET_RELAY_STATE, param, "Invalid relay index");
    return;
  }

  // Open JSON
  int written = snprintf(
    result,
    sizeof(result),
    "{\"relayStates\":["
  );

  if (written < 0 || written >= sizeof(result)) {
    callback(COMMAND_GET_RELAY_STATE, param, "Response format error");
    return;
  }

  size_t offset = written;

  uint8_t count = (relayIndex == 0)
    ? RELAY_CHANNELS_COUNT
    : 1;

  for (uint8_t i = 0; i < count; i++) {

    uint8_t index = (relayIndex == 0)
      ? i
      : relayIndex - 1;

    written = snprintf(
      result + offset,
      sizeof(result) - offset,
      "%s%u",
      (i == 0) ? "" : ",",
      relay.getState(index) ? 1 : 0);

    if (written < 0 || written >= sizeof(result) - offset) {
      callback(COMMAND_GET_RELAY_STATE, param, "Response too large");
      return;
    }

    offset += written;
  }

  // Close JSON
  written = snprintf(
    result + offset,
    sizeof(result) - offset,
    "]}");

  if (written < 0 || written >= sizeof(result) - offset) {
    callback(COMMAND_GET_RELAY_STATE, param, "Response too large");
    return;
  }

  callback(COMMAND_GET_RELAY_STATE, param, result);
}
