/*
 *    Copyright 2026 UDFOwner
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

#include "hardware_info.h"

#if defined(ESP8266)

#include <ESP8266WiFi.h>

#elif defined(ESP32)

#include <WiFi.h>
#include <esp_mac.h>
#include <esp_system.h>

#endif


namespace HardwareInfo {

  // =========================================
// CHIP ID
// =========================================

String getChipId() {

  char buf[17];

#if defined(ESP8266)

  snprintf(buf, sizeof(buf), "%06lX",
           (unsigned long)ESP.getChipId());

  return String(buf);

#elif defined(ESP32)

  uint64_t id = ESP.getEfuseMac();

  snprintf(buf, sizeof(buf), "%012llX",
           (unsigned long long)(id & 0xFFFFFFFFFFFFULL));

  return String(buf);

#else
  return "unknown";
#endif
}

}  // namespace HardwareInfo
