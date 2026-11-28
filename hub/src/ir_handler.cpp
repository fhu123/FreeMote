#include "config.h"

void sendIRCommand(uint8_t deviceId, uint16_t command) {
  String key = String(deviceId) + "_" + String(command);
  JsonObject codeObj = irCodes[key];

  if (codeObj.isNull()) return;

  String protocol = codeObj["proto"] | "";
  String codeHex = codeObj["code"] | "";
  uint16_t bits = codeObj["bits"] | 0;

  if (protocol.isEmpty() || codeHex.isEmpty() || bits == 0) return;

  uint64_t code = strtoull(codeHex.c_str(), nullptr, 16);

  if (protocol == "NEC") irsend.sendNEC(code, bits);
  else if (protocol == "SAMSUNG") irsend.sendSAMSUNG(code, bits);
  else if (protocol == "SONY") irsend.sendSony(code, bits, 2);
  else if (protocol == "LG") irsend.sendLG(code, bits);
  else if (protocol == "JVC") irsend.sendJVC(code, bits, false);
  else if (protocol == "PANASONIC") irsend.sendPanasonic64(code, bits);
  else if (protocol == "RC5") irsend.sendRC5(code, bits);
  else if (protocol == "RC6") irsend.sendRC6(code, bits);
  else Serial.printf("Protokoll unsupportet: %s\n", protocol.c_str());
}
