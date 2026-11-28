#pragma once
#include <Arduino.h>

static constexpr uint16_t UDP_PORT = 4210;

static constexpr uint8_t UDP_CMD_DISCOVER       = 254;
static constexpr uint8_t UDP_CMD_DISCOVER_REPLY = 255;
static constexpr uint16_t UDP_CMD_TIME_REQUEST  = 0;
static constexpr uint16_t UDP_CMD_TIME_REPLY    = 99;
static constexpr uint8_t UDP_SYNC_DEVICE_ID     = 253;
static constexpr uint16_t UDP_CMD_SYNC_REQUEST  = 251;
static constexpr uint8_t UDP_CMD_SYNC_CHUNK     = 252;

typedef struct __attribute__((packed)) {
  uint8_t deviceId;
  uint16_t command;
  uint8_t protocol;
} remote_cmd_t;

typedef struct __attribute__((packed)) {
  uint16_t command;
  char timeStr[6];
} time_reply_t;

typedef struct __attribute__((packed)) {
  uint8_t command;
  uint8_t reserved;
} discovery_cmd_t;

typedef struct __attribute__((packed)) {
  uint8_t command;
  uint8_t channel;
  uint8_t ip[4];
  uint16_t port;
  char hostname[16];
} discovery_reply_t;

typedef struct __attribute__((packed)) {
  uint8_t command;
  uint8_t chunk_idx;
  uint8_t total_chunks;
  char payload[230];
} sync_chunk_t;