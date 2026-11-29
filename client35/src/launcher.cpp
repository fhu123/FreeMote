#include "launcher.h"

#include <SD.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_ota_ops.h>

// Merkt sich, welche Datei zuletzt in den zweiten App-Bereich kopiert wurde.
static String fingerprint(const char* path, size_t size, time_t mtime) {
  return String(path) + "|" + String((unsigned)size) + "|" + String((unsigned long)mtime);
}

String launcher_start(const char* path, void (*progress)(const char* text)) {
  File f = SD.open(path);
  if (!f || f.isDirectory()) return String("Datei fehlt: ") + path;

  size_t size = f.size();
  String fp = fingerprint(path, size, f.getLastWrite());

  const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
  if (!target) return "Kein zweiter App-Bereich im Flash.";
  if (size == 0 || size > target->size) {
    return "Datei passt nicht in den Flash (" + String(size / 1024) + " KB).";
  }

  // Schon drin? Dann nur umschalten und neu starten.
  Preferences p;
  p.begin("fm35launch", true);
  String stored = p.getString(target->label, "");
  p.end();
  esp_app_desc_t desc;
  if (stored == fp && esp_ota_get_partition_description(target, &desc) == ESP_OK) {
    f.close();
    if (progress) progress("Starte ...");
    if (esp_ota_set_boot_partition(target) == ESP_OK) {
      delay(200);
      ESP.restart();
    }
    return "Umschalten fehlgeschlagen.";
  }

  // Kopieren
  if (!Update.begin(size)) return String("Update-Start: ") + Update.errorString();

  static uint8_t buf[4096];
  size_t done = 0;
  int lastPct = -1;
  while (done < size) {
    size_t n = f.read(buf, sizeof(buf));
    if (n == 0) break;
    if (Update.write(buf, n) != n) {
      Update.abort();
      f.close();
      return String("Schreibfehler: ") + Update.errorString();
    }
    done += n;
    int pct = (int)(done * 100 / size);
    if (progress && pct / 5 != lastPct / 5) {
      lastPct = pct;
      char t[48];
      snprintf(t, sizeof(t), "Kopiere ins Flash ... %d %%", pct);
      progress(t);
    }
  }
  f.close();

  if (done != size || !Update.end(true)) {   // end() setzt auch den Boot-Bereich
    return String("Kopieren fehlgeschlagen: ") + Update.errorString();
  }

  p.begin("fm35launch", false);
  p.putString(target->label, fp);
  p.end();

  if (progress) progress("Fertig, starte neu ...");
  delay(300);
  ESP.restart();
  return "";
}
