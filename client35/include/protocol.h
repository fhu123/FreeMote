#pragma once
#include <stdint.h>

// ============================================================
// FreeMote UDP-Protokoll – identisch mit hub/include/udp_protocol.h
// Der Hub bleibt unveraendert, daher hier NICHTS am Format aendern.
// ============================================================

static constexpr uint16_t HUB_UDP_PORT     = 4210;
static constexpr uint16_t CLIENT_UDP_PORT  = 4211;
static constexpr const char* HUB_MDNS_NAME = "freemote-hub";

static constexpr uint8_t  UDP_CMD_DISCOVER       = 254;
static constexpr uint8_t  UDP_CMD_DISCOVER_REPLY = 255;
static constexpr uint16_t UDP_CMD_TIME_REQUEST   = 0;
static constexpr uint16_t UDP_CMD_TIME_REPLY     = 99;

typedef struct __attribute__((packed)) {
  uint8_t  deviceId;
  uint16_t command;
  uint8_t  protocol;   // nur ein Hinweis, der Hub entscheidet selbst
} remote_cmd_t;

typedef struct __attribute__((packed)) {
  uint16_t command;
  char     timeStr[6];
} time_reply_t;

typedef struct __attribute__((packed)) {
  uint8_t command;
  uint8_t reserved;
} discovery_cmd_t;

typedef struct __attribute__((packed)) {
  uint8_t  command;
  uint8_t  channel;
  uint8_t  ip[4];
  uint16_t port;
  char     hostname[16];
} discovery_reply_t;

// Befehlscodes (siehe README im FreeMote-Hauptordner)
enum : uint16_t {
  CMD_VOL_UP    = 16,
  CMD_VOL_DOWN  = 17,
  CMD_NEXT      = 18,   // wird hier fuer CH+ benutzt
  CMD_PREV      = 19,   // wird hier fuer CH- benutzt
  CMD_POWER     = 20,
  CMD_OK        = 21,
  CMD_UP        = 22,
  CMD_DOWN      = 23,
  CMD_LEFT      = 24,
  CMD_RIGHT     = 25,
  CMD_HOME      = 26,
  CMD_APPS      = 27,
  CMD_BACK      = 28,
  CMD_MUTE      = 100,
  CMD_PRIME     = 101,
  CMD_NETFLIX   = 102,
  CMD_INPUT     = 105,  // Quelle / Eingang (HDMI umschalten)
};
