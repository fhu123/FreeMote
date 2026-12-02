#pragma once
#include <stdint.h>
#include "protocol.h"

// Alle Standardtasten der FreeMote (Codes wie beim Hub, siehe README)
struct KeyDef {
  uint16_t    cmd;
  const char* name;
};

static const KeyDef KEYS[] = {
    {CMD_POWER,    "Power"},
    {CMD_MUTE,     "Mute"},
    {CMD_INPUT,    "Quelle (HDMI)"},
    {CMD_VOL_UP,   "Vol +"},
    {CMD_VOL_DOWN, "Vol -"},
    {CMD_NEXT,     "CH +"},
    {CMD_PREV,     "CH -"},
    {CMD_UP,       "Hoch"},
    {CMD_DOWN,     "Runter"},
    {CMD_LEFT,     "Links"},
    {CMD_RIGHT,    "Rechts"},
    {CMD_OK,       "OK"},
    {CMD_BACK,     "Zurueck"},
    {CMD_HOME,     "Home"},
    {CMD_APPS,     "Menue / Apps"},
    {CMD_NETFLIX,  "Netflix"},
    {CMD_PRIME,    "Prime"},
};

static constexpr int KEY_COUNT = sizeof(KEYS) / sizeof(KEYS[0]);
