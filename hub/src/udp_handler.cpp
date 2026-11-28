#include "config.h"
#include "udp_protocol.h"
#include <time.h>

void sendBleCommand(uint16_t command);
void sendIRCommand(uint8_t deviceId, uint16_t command);

template <typename T>
static void sendUdpStruct(const T& packet, const IPAddress& ip, uint16_t port) {
  udp.beginPacket(ip, port);
  udp.write(reinterpret_cast<const uint8_t*>(&packet), sizeof(T));
  udp.endPacket();
}

static String normalizeProtocol(String value) {
  value.trim();
  value.toUpperCase();
  return value;
}

static bool deviceHasIrCode(uint8_t deviceId, uint16_t command) {
  String key = String(deviceId) + "_" + String(command);
  JsonVariant v = irCodes[key];
  return !v.isNull();
}

static bool isBleNavigationCommand(uint16_t command) {
  switch (command) {
    case 21: // OK
    case 22: // UP
    case 23: // DOWN
    case 24: // LEFT
    case 25: // RIGHT
    case 26: // HOME
      return true;
    default:
      return false;
  }
}

static JsonObject findDeviceById(uint8_t deviceId) {
  JsonArray arr = devices.as<JsonArray>();
  if (arr.isNull()) return JsonObject();

  for (JsonObject obj : arr) {
    if ((obj["id"] | 0) == deviceId) {
      return obj;
    }
  }

  return JsonObject();
}

static void routeCommand(const remote_cmd_t& receivedData) {
  JsonObject device = findDeviceById(receivedData.deviceId);

  if (device.isNull()) {
    Serial.printf("[ROUTE] Device %u nicht in devices.json gefunden. Fallback IR.\n",
                  receivedData.deviceId);
    sendIRCommand(receivedData.deviceId, receivedData.command);
    return;
  }

  String deviceName = device["name"] | "";
  String protocol = device["type"] | device["protocol"] | "IR";
  protocol = normalizeProtocol(protocol);

  Serial.printf("[ROUTE] Device %u (%s) -> Typ=%s, CMD=%u\n",
                receivedData.deviceId,
                deviceName.c_str(),
                protocol.c_str(),
                receivedData.command);

  if (protocol == "BLE") {
    Serial.printf("[ROUTE] BLE fuer Device %u\n", receivedData.deviceId);
    sendBleCommand(receivedData.command);
    return;
  }

  if (protocol == "IR") {
    Serial.printf("[ROUTE] IR fuer Device %u\n", receivedData.deviceId);
    sendIRCommand(receivedData.deviceId, receivedData.command);
    return;
  }

  if (protocol == "HYBRID" || protocol == "HY") {
    bool hasIr = deviceHasIrCode(receivedData.deviceId, receivedData.command);
    bool navBle = isBleNavigationCommand(receivedData.command);

    if (hasIr) {
      Serial.printf("[ROUTE] HYBRID -> IR fuer Device %u, CMD=%u\n",
                    receivedData.deviceId, receivedData.command);
      sendIRCommand(receivedData.deviceId, receivedData.command);
      return;
    }

    if (navBle) {
      Serial.printf("[ROUTE] HYBRID -> BLE fuer Device %u, CMD=%u\n",
                    receivedData.deviceId, receivedData.command);
      sendBleCommand(receivedData.command);
      return;
    }

    Serial.printf("[ROUTE] HYBRID ohne IR-Code/BLE-Mapping, Fallback IR fuer Device %u, CMD=%u\n",
                  receivedData.deviceId, receivedData.command);
    sendIRCommand(receivedData.deviceId, receivedData.command);
    return;
  }

  Serial.printf("[ROUTE] Unbekannter Typ '%s' fuer Device %u. Fallback IR.\n",
                protocol.c_str(), receivedData.deviceId);
  sendIRCommand(receivedData.deviceId, receivedData.command);
}

void initUdp() {
  udp.stop();

  if (udp.begin(UDP_PORT)) {
    Serial.printf("[UDP] Lauscht auf Port %u\n", UDP_PORT);
  } else {
    Serial.printf("[UDP] Start auf Port %u fehlgeschlagen!\n", UDP_PORT);
  }
}

void pollUdp() {
  int packetSize = udp.parsePacket();
  if (packetSize <= 0) return;

  uint8_t packetBuffer[sizeof(sync_chunk_t)] = {0};
  int len = udp.read(packetBuffer, sizeof(packetBuffer));
  if (len <= 0) return;

  lastRemoteIp = udp.remoteIP();
  lastRemotePort = udp.remotePort();
  lastPacketMs = millis();

  Serial.printf("[UDP] Paket von %s:%u, Len=%d\n",
                lastRemoteIp.toString().c_str(), lastRemotePort, len);

  if (len == sizeof(discovery_cmd_t)) {
    discovery_cmd_t discovery;
    memcpy(&discovery, packetBuffer, sizeof(discovery));

    if (discovery.command == UDP_CMD_DISCOVER) {
      discovery_reply_t reply{};
      reply.command = UDP_CMD_DISCOVER_REPLY;
      reply.channel = WiFi.channel();

      IPAddress localIp = WiFi.localIP();
      reply.ip[0] = localIp[0];
      reply.ip[1] = localIp[1];
      reply.ip[2] = localIp[2];
      reply.ip[3] = localIp[3];
      reply.port = UDP_PORT;

      snprintf(reply.hostname, sizeof(reply.hostname), "%s", HOSTNAME);

      sendUdpStruct(reply, lastRemoteIp, lastRemotePort);
      Serial.println("[UDP] Discovery-Reply gesendet.");
      return;
    }
  }

  if (len != sizeof(remote_cmd_t)) {
    Serial.printf("[UDP] Paketlaenge %d passt zu keinem erwarteten Kommando.\n", len);
    return;
  }

  remote_cmd_t receivedData;
  memcpy(&receivedData, packetBuffer, sizeof(receivedData));

  Serial.printf("[UDP] CMD deviceId=%u command=%u protocolHint=%u\n",
                receivedData.deviceId,
                receivedData.command,
                receivedData.protocol);

  if (receivedData.command == UDP_CMD_TIME_REQUEST) {
    struct tm timeinfo;
    time_reply_t reply{};
    reply.command = UDP_CMD_TIME_REPLY;

    if (getLocalTime(&timeinfo)) {
      strftime(reply.timeStr, sizeof(reply.timeStr), "%H:%M", &timeinfo);
    } else {
      strcpy(reply.timeStr, "--:--");
    }

    sendUdpStruct(reply, lastRemoteIp, lastRemotePort);
    Serial.println("[UDP] Time-Reply gesendet.");
    return;
  }

  if (receivedData.deviceId == UDP_SYNC_DEVICE_ID &&
      receivedData.command == UDP_CMD_SYNC_REQUEST) {
    File f = LittleFS.open("/devices.json", "r");
    if (!f) {
      Serial.println("[SYNC] /devices.json konnte nicht geoeffnet werden.");
      return;
    }

    String jsonContent = f.readString();
    f.close();

    sync_chunk_t probe{};
    const int payloadSize = sizeof(probe.payload);
    int totalChunks = (jsonContent.length() + payloadSize - 1) / payloadSize;
    if (totalChunks <= 0) totalChunks = 1;

    for (int i = 0; i < totalChunks; i++) {
      sync_chunk_t chunk{};
      chunk.command = UDP_CMD_SYNC_CHUNK;
      chunk.chunk_idx = i;
      chunk.total_chunks = totalChunks;

      int start = i * payloadSize;
      jsonContent.substring(start, start + payloadSize)
          .toCharArray(chunk.payload, sizeof(chunk.payload));

      sendUdpStruct(chunk, lastRemoteIp, lastRemotePort);
      delay(4);
    }

    Serial.printf("[SYNC] devices.json mit %d Chunks gesendet.\n", totalChunks);
    return;
  }

  routeCommand(receivedData);
}