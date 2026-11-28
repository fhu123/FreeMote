#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <BleKeyboard.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRrecv.h>
#include <Adafruit_NeoPixel.h>

#define IRSENDPIN     4
#define IRRECVPIN     15
#define RGBPIN        48
#define NUMPIXELS     1

#ifndef LED_BUILTIN
#define LED_BUILTIN   21
#endif

extern const char* APNAME;
extern const char* HOSTNAME;

// Globale Variablen (Deklaration)
extern IRsend irsend;
extern IRrecv irrecv;
extern decode_results results;
extern BleKeyboard bleKeyboard;
extern AsyncWebServer server;
extern Adafruit_NeoPixel pixels;
extern WiFiUDP udp;

extern StaticJsonDocument<6144> irCodes;
extern StaticJsonDocument<1024> hubSettings;
extern StaticJsonDocument<2048> devices;

extern bool isLearningMode;
extern bool blePairingMode;
extern unsigned long blePairingStart;
extern decode_type_t lastType;
extern uint64_t lastValue;
extern uint16_t lastBits;
extern String currentSSID;
extern String currentIP;
extern int currentChannel;
extern int lastRssi;
extern unsigned long lastPacketMs;

extern IPAddress lastRemoteIp;
extern uint16_t lastRemotePort;