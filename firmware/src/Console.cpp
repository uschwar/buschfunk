#include "Console.h"
#include <stdlib.h>
#include <bf_text.h>
#include <bf_time.h>
#include <bf_proto.h>
#include <bf_diag.h>
#include <bf_freq.h>
#include "App.h"
#include "Settings.h"
#include "Ui.h"
#include "BleLink.h"
#include "Buzzer.h"
#include "Recording.h"

namespace console {

static std::string serial_line;

// "/bild": the display buffer is copied a moment after the command (so that a "/taste" sent
// just before is already drawn) and then printed a few rows per pass of the main loop. All 66
// lines at once would hold up the loop for about 200 ms at 115200 baud.
static const uint32_t SCREEN_DUMP_DELAY_MS = 150;
static const int SCREEN_DUMP_ROWS_PER_PASS = 4;      // 4 x 34 bytes = about 12 ms on USB
static uint8_t screen_copy[Ui::SCREEN_BYTES];
static Reply screen_out;
static uint32_t screen_requested_ms = 0;
static int screen_row = -1;                          // -1 = idle, -2 = waiting for the copy, 0..63 = next row

static void pumpScreenDump() {
  if (screen_row == -1) return;
  if (screen_row == -2) {
    if (bf::elapsedMs(millis(), screen_requested_ms) < SCREEN_DUMP_DELAY_MS) return;
    ui.copyScreen(screen_copy);
    screen_out("BILD 128x64");
    screen_row = 0;
    return;
  }
  for (int i = 0; i < SCREEN_DUMP_ROWS_PER_PASS && screen_row < 64; i++) {
    screen_out(bf::screenRowHex(screen_copy, 128, (size_t)screen_row++));
  }
  if (screen_row >= 64) {
    screen_out("BILD ENDE");
    screen_row = -1;
    screen_out = nullptr;
  }
}

// "/taste grün|rot [lang]" (also ok|menü): presses a button without touching the device (for tests)
static void buttonCommand(const std::string& arg, const Reply& out) {
  size_t sp = arg.find(' ');
  std::string which = arg.substr(0, sp);
  std::string how = sp == std::string::npos ? std::string() : bf::trim(arg.substr(sp + 1));
  bool menu = which == "menü" || which == "Menü" || bf::equalsIgnoreCase(which, "menu") ||
              bf::equalsIgnoreCase(which, "menue") || bf::equalsIgnoreCase(which, "rot");
  bool ok = bf::equalsIgnoreCase(which, "ok") || which == "grün" || which == "Grün" ||
            bf::equalsIgnoreCase(which, "gruen");
  bool long_press = bf::equalsIgnoreCase(how, "lang");
  if ((!menu && !ok) || (!how.empty() && !long_press && !bf::equalsIgnoreCase(how, "kurz"))) {
    out("-- /taste grün | grün lang | rot | rot lang   (grün = OK, rot = Menü)");
    return;
  }
  ui.injectPress(menu, long_press);
  out(std::string("-- Taste ") + (menu ? "Rot (Menü)" : "Grün (OK)") + (long_press ? " lang" : " kurz") + " gedrückt.");
}

static void help(const Reply& out) {
  out("-- Buschfunk " BF_VERSION " – Befehle:");
  out("--  (Text ohne /)       Nachricht an alle senden");
  out("--  /ok                 alle neuen Nachrichten als gelesen quittieren");
  out("--  /verlauf            letzte Nachrichten anzeigen");
  out("--  /verlauf löschen    gelesene und gesendete Nachrichten löschen");
  out("--  /status             Einstellungen und Funkstatus");
  out("--  /test               Reichweitentest (wer antwortet?)");
  out("-- Fehlersuche:");
  out("--  /aufzeichnung start  60 Minuten alles Wichtige in eine Datei schreiben (auch im Menü)");
  out("--  /aufzeichnung stop   vorzeitig beenden");
  out("--  /aufzeichnung liste  gespeicherte Aufzeichnungen (die letzten 5)");
  out("--  /aufzeichnung lesen [Nr|alle]  Aufzeichnung ausgeben (ohne Nr = die neueste)");
  out("--  /aufzeichnung löschen  alle Aufzeichnungen löschen");
  out("--  /diagnose           welche Häuser und Stationen das Gerät hört");
  out("--  /log <an|aus>       Funkprotokoll: jedes gehörte/gesendete Paket anzeigen");
  out("--  /echotest [aus]     10 Testpakete im Abstand von 30 s: tragen Repeater uns weiter?");
  out("-- Einrichten:");
  out("--  /name <Name>        Name dieses Geräts (max. 16 Zeichen)");
  out("--  /kanal <Passwort>   gemeinsames Geheimnis (auf allen Geräten gleich!)");
  out("--  /kanal neu          zufälligen Schlüssel erzeugen (dann auf die anderen übertragen)");
  out("--  /partner <Zahl>     wie viele andere Häuser sollen bestätigen (Standard 2)");
  out("--  /region <Name>      MeshCore-Region/Scope, '/region aus' = ohne");
  out("--  /schnell <1-4> <Text>  Vorlage für die Tasten am Gerät");
  out("--  /ton <0|1|2>        0 = stumm, 1 = nur bei Eingang, 2 = mit Erinnerung");
  out("--  /layout <ch|de|us>  Tastaturbelegung");
  out("--  /drehen <an|aus>    Anzeige um 180 Grad drehen");
  out("--  /tastatur neu       Tastatur-Kopplung löschen und neu suchen");
  out("--  /tastatur suchen    60 s lang alle Bluetooth-Geräte anzeigen (warum koppelt sie nicht?)");
  out("-- Für Fortgeschrittene:");
  out("--  /funk <MHz> <kHz> <SF> <CR>   Funkparameter, '/funk standard' = zurücksetzen");
  out("--  /korrektur [<kHz>|standard]  Frequenzkorrektur dieses Geräts (Quarz), z. B. +10.5");
  out("--  /leistung <dBm>     Sendeleistung (-9 bis " + std::to_string(Settings::maxTxPower()) + ")");
  out("--  /relais <an|aus>    eigene Kanalpakete weiterreichen");
  out("--  /pfad <1|2|3>       MeshCore-Pfadkennung in Bytes");
  out("--  /schluessel         Kanalschlüssel anzeigen (für die MeshCore-App)");
  out("--  /zeit <Unix-Sek.>   Uhr stellen (macht die Web-App beim Verbinden)");
  out("--  /vergessen          alle Bluetooth-Kopplungen löschen");
  out("--  /taste <grün|rot> [lang]  Taste am Gerät drücken (zum Testen; grün = OK, rot = Menü)");
  out("--  /bild               Anzeige als 64 Zeilen Hex ausgeben (zum Testen)");
  out("--  /neustart, /werkseinstellung");
}

void status(const Reply& out) {
  char buf[128];
  uint32_t now = millis();
  out("-- Buschfunk " BF_VERSION);
  out("-- Name: " + settings.name);
  out("-- Kanal-Prüfcode: " + settings.channelCheckCode() +
      (settings.has_channel ? " (muss auf allen Geräten gleich sein)" : " – NICHT EINGERICHTET: /kanal <Passwort>"));
  out("-- Region: " + (settings.scope.empty() ? std::string("keine") : settings.scope));
  std::string corr = settings.freq_corr_hz != 0 ? " (" + bf::formatCorrection(settings.freq_corr_hz) + " kHz Korrektur)"
                                                 : std::string();
  snprintf(buf, sizeof(buf), "-- Funk: %.3f MHz%s, BW %.1f kHz, SF%d, CR 4/%d, %d dBm%s", settings.freq, corr.c_str(),
           settings.bw, settings.sf, settings.cr, settings.tx_power, appRadioOk() ? "" : "  !! FUNKMODUL-FEHLER !!");
  out(buf);
  snprintf(buf, sizeof(buf), "-- Gehört: %lu Pakete insgesamt, %lu vom eigenen Kanal, %lu weitergereicht",
           (unsigned long)the_mesh->packetsHeard(), (unsigned long)the_mesh->packetsOurs(),
           (unsigned long)the_mesh->packetsRelayed());
  out(buf);
  snprintf(buf, sizeof(buf), "-- Echos: %lu (eigene Pakete, die ein anderes Gerät weitergesendet hat), eigene Kennung: %s",
           (unsigned long)the_mesh->echoes(), the_mesh->selfHash().c_str());
  out(buf);
  if (appRecordRunning()) {
    const bf::Recorder& r = recording::state();
    out("-- Aufzeichnung " + std::to_string(r.number()) + " läuft, noch " +
        std::to_string((r.remainingMs(now) + 59999) / 60000) + " Min.");
  } else if (appProbeRunning()) {
    out("-- Echo-Test läuft");
  }
  if (the_mesh->everHeard()) {
    snprintf(buf, sizeof(buf), "-- Letztes Paket: %s, %d dBm, SNR %.1f dB",
             bf::formatAge(bf::elapsedMs(now, the_mesh->lastHeardMs()) / 1000).c_str(), (int)the_mesh->lastRssi(),
             the_mesh->lastSnr());
    out(buf);
  } else {
    out("-- Noch kein Funkpaket gehört (kein Netz in Reichweite oder falsche Funkparameter?)");
  }
  snprintf(buf, sizeof(buf), "-- Partner: %d, Ton: %d, Layout: %s, Relais: %s, Pfad: %d Byte", settings.partners,
           settings.sound, settings.layout == bf::Layout::US ? "us" : settings.layout == bf::Layout::CH ? "ch" : "de", settings.relay ? "an" : "aus",
           settings.path_hash_size);
  out(buf);
  snprintf(buf, sizeof(buf), "-- Tastatur: %s, Handy: %s", blelink::keyboardConnected() ? "verbunden" : "nein",
           blelink::phoneConnected() ? "verbunden" : "nein");
  out(buf);
  int pct = appBatteryPercent();
  if (pct >= 0) {
    snprintf(buf, sizeof(buf), "-- Akku: %.2f V (%d %%)", appBatteryMilliVolts() / 1000.0f, pct);
    out(buf);
  }
  uint32_t up = node->uptimeS(now);
  snprintf(buf, sizeof(buf), "-- Läuft seit %lu Tagen %lu Std %lu Min, ungelesen: %d", (unsigned long)(up / 86400),
           (unsigned long)((up / 3600) % 24), (unsigned long)((up / 60) % 60), node->unreadCount());
  out(buf);
  for (int i = 0; i < BF_NUM_QUICK; i++) {
    out("-- Vorlage " + std::to_string(i + 1) + ": " + settings.quick[i]);
  }
}

void diagnose(const Reply& out) {
  uint32_t now = millis();
  const bf::RadioDiag& d = the_mesh->diag();
  char buf[128];
  snprintf(buf, sizeof(buf), "-- Gehört: %lu Pakete; Region passt: %lu, fremde Region: %lu, ohne Region: %lu",
           (unsigned long)the_mesh->packetsHeard(), (unsigned long)d.scopeCount(bf::ScopeMatch::OURS),
           (unsigned long)d.scopeCount(bf::ScopeMatch::OTHER), (unsigned long)d.scopeCount(bf::ScopeMatch::NONE));
  out(buf);
  auto regions = d.otherRegions();
  if (!regions.empty()) out("-- Fremde Regionen (? = unbekannt): " + bf::otherRegionsText(regions));
  int nf = the_mesh->noiseFloor();
  out(nf != 0 ? "-- Rauschen: " + std::to_string(nf) + " dBm" : std::string("-- Rauschen: noch nicht gemessen"));
  out("-- Fehlerhaft empfangen (Prüfsumme falsch): " + std::to_string(appRecvErrors()) + " Pakete");
  if (the_mesh->measuresDeviation()) {
    out(bf::deviationLine(the_mesh->deviation(), settings.freq_corr_hz));
    std::string tip = bf::suggestionLine(the_mesh->deviation(), settings.freq_corr_hz);
    if (!tip.empty()) out(tip);
  } else {
    out("-- Frequenzabweichung: wird auf diesem Funkchip nicht gemessen (nur Heltec V2 / SX1276)");
  }
  const bf::EchoInfo& e = d.lastEcho();
  if (e.valid) {
    out("-- Echos: " + std::to_string(the_mesh->echoes()) + ", zuletzt von [" + bf::idHex(e.from, e.from_len) + "] vor " +
        bf::shortAge(bf::elapsedMs(now, e.at_ms) / 1000) + " über " + std::to_string(e.hops) + " Station(en)");
  } else {
    out("-- Echos: keine (noch kein eigenes Paket von einer anderen Station weitergesendet)");
  }
  out("-- Häuser (Name, zuletzt, dir = direkt mit SNR in dB / Stationen dazwischen):");
  std::vector<bf::HeardPeer> peers = d.peers();
  if (peers.empty()) out("--   noch keins gehört (/test fragt die anderen)");
  for (const auto& p : peers) out("--   " + bf::peerLine(p, now) + "  (" + std::to_string(p.count) + " Pakete)");
  out("-- Direkt gehörte Stationen (Name oder [Kennung], zuletzt, SNR in dB); eigene Kennung: " + the_mesh->selfHash());
  std::vector<bf::Neighbour> nb = d.neighbours();
  if (nb.empty()) out("--   noch keine");
  for (const auto& n : nb) {
    std::string line = "--   " + bf::neighbourLine(n, now) + "  (" + std::to_string(n.count) + " Pakete";
    if (!n.name.empty()) line += ", [" + bf::idHex(n.id, n.id_len) + "] " + n.name;
    out(line + ")");
  }
}

static void history(const Reply& out) {
  uint32_t now = millis();
  if (node->inbox().empty() && node->outbox().empty()) {
    out("-- Noch keine Nachrichten.");
    return;
  }
  for (const auto& m : node->inbox()) {
    uint32_t age;
    std::string when = node->ageOf(m, now, age) ? bf::formatAge(age) : std::string("früher");
    out("<< " + m.from + ": " + m.text + "   (" + when + (m.acked ? "" : ", NEU") + ")");
  }
  for (const auto& m : node->outbox()) {
    std::string st;
    for (const auto& p : m.peers) {
      if (!st.empty()) st += ", ";
      st += p.name + (p.state >= bf::PEER_READ ? " gelesen" : " zugestellt");
    }
    if (st.empty()) st = m.retrying ? "noch keine Bestätigung" : "KEINE Bestätigung";
    out(">> " + m.text + "   (" + bf::formatAge(node->sentAgeS(m, now)) + "; " + st + ")");
  }
}

// "+10.0 kHz -> Funk auf 869.6280 MHz (Netz 869.618 MHz)"
static std::string correctionText() {
  char buf[96];
  snprintf(buf, sizeof(buf), "%s kHz -> Funk auf %.4f MHz (Netz %.3f MHz)",
           bf::formatCorrection(settings.freq_corr_hz).c_str(), bf::tunedFreqMHz(settings.freq, settings.freq_corr_hz),
           settings.freq);
  return buf;
}

static void correctionCommand(const std::string& arg, const Reply& out) {
  if (arg.empty()) {
    out("-- Frequenzkorrektur: " + correctionText() +
        (settings.freqCorrectionStored() ? ", mit /korrektur gesetzt"
                                         : ", Vorgabe " + bf::formatCorrection(Settings::defaultFreqCorrectionHz()) + " kHz"));
    out("-- Ändern: /korrektur <kHz> (z. B. +10.5, -3, 0), zurück zur Vorgabe: /korrektur standard");
    return;
  }
  if (bf::equalsIgnoreCase(arg, "standard")) {
    settings.resetFreqCorrection();
    appApplySettings();
    out("-- Frequenzkorrektur auf Vorgabe: " + correctionText());
    return;
  }
  int32_t hz = 0;
  if (!bf::parseCorrectionKhz(arg, hz)) {
    out("-- Beispiel: /korrektur +10.5   (in kHz, erlaubt -30 bis +30)");
  } else if (!settings.setFreqCorrection(hz)) {
    out("-- Geht nicht: " + bf::formatCorrection(hz) + " kHz verlässt das Band 863–870 MHz.");
  } else {
    appApplySettings();
    out("-- Frequenzkorrektur gespeichert: " + correctionText());
  }
}

static bool onOff(const std::string& arg, bool& value) {
  if (bf::equalsIgnoreCase(arg, "an") || arg == "1" || bf::equalsIgnoreCase(arg, "on")) { value = true; return true; }
  if (bf::equalsIgnoreCase(arg, "aus") || arg == "0" || bf::equalsIgnoreCase(arg, "off")) { value = false; return true; }
  return false;
}

static void recordCommand(const std::string& arg, const Reply& out) {
  size_t sp = arg.find(' ');
  std::string sub = arg.substr(0, sp);
  std::string rest = sp == std::string::npos ? std::string() : bf::trim(arg.substr(sp + 1));
  std::string error;
  if (sub.empty() || bf::equalsIgnoreCase(sub, "start")) {
    if (appRecordStart(error)) {
      ui.onRecordingStarted();
      out("-- Aufzeichnung " + std::to_string(recording::state().number()) +
          " läuft 60 Minuten. Das Gerät bleibt normal benutzbar.");
    } else {
      out("-- Geht nicht: " + error);
    }
  } else if (bf::equalsIgnoreCase(sub, "stop") || bf::equalsIgnoreCase(sub, "aus")) {
    if (appRecordRunning()) appRecordStop();   // reports itself
    else out("-- Es läuft keine Aufzeichnung.");
  } else if (bf::equalsIgnoreCase(sub, "liste")) {
    recording::list(out);
  } else if (bf::equalsIgnoreCase(sub, "lesen")) {
    bool all = bf::equalsIgnoreCase(rest, "alle");
    uint16_t n = all ? 0 : (uint16_t)atoi(rest.c_str());
    if (!recording::dump(n, all, error)) out("-- " + error);
    // the file follows piece by piece from the main loop, framed by start/end lines
  } else if (sub == "löschen" || bf::equalsIgnoreCase(sub, "loeschen")) {
    if (appRecordRunning()) out("-- Zuerst die Aufzeichnung beenden: /aufzeichnung stop");
    else out("-- " + std::to_string(recording::deleteAll()) + " Aufzeichnung(en) gelöscht.");
  } else {
    out("-- /aufzeichnung start | stop | liste | lesen [Nr|alle] | löschen");
  }
}

static void command(const std::string& line, const Reply& out) {
  size_t sp = line.find(' ');
  std::string cmd = (sp == std::string::npos) ? line : line.substr(0, sp);
  std::string arg = (sp == std::string::npos) ? std::string() : bf::trim(line.substr(sp + 1));
  for (auto& c : cmd) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);

  if (cmd == "/hilfe" || cmd == "/help" || cmd == "/?") {
    help(out);
  } else if (cmd == "/status") {
    status(out);
  } else if (cmd == "/verlauf") {
    if (arg == "löschen" || bf::equalsIgnoreCase(arg, "loeschen") || bf::equalsIgnoreCase(arg, "leeren")) {
      int n = node->clearHistory();
      ui.onHistoryCleared();
      out(n > 0 ? "-- Verlauf gelöscht (" + std::to_string(n) + " Einträge). Ungelesenes bleibt erhalten."
                : std::string("-- Der Verlauf war schon leer."));
    } else {
      history(out);
    }
  } else if (cmd == "/ok") {
    int n = appAckAll();
    out(n > 0 ? "-- " + std::to_string(n) + " Nachricht(en) quittiert." : std::string("-- Keine neuen Nachrichten."));
    ui.onAckedElsewhere();
  } else if (cmd == "/diagnose" || cmd == "/diag") {
    diagnose(out);
  } else if (cmd == "/echotest" || cmd == "/echo") {
    bool on = true;
    if (!arg.empty() && !onOff(arg, on)) {
      out("-- /echotest oder /echotest aus");
    } else if (on) {
      // reports itself; each round follows as its own line
      if (!appProbeStart()) out("-- Geht nicht: Die laufende Aufzeichnung enthält schon einen Echo-Test.");
    } else if (appRecordRunning()) {
      out("-- Der Echo-Test gehört zur laufenden Aufzeichnung: /aufzeichnung stop");
    } else {
      bool was = appProbeRunning();
      appProbeStop();
      if (!was) out("-- Der Echo-Test lief nicht.");
    }
  } else if (cmd == "/test") {
    if (arg.empty()) out(appPing() ? "-- Reichweitentest gesendet, warte auf Antworten ..." : "-- Geht nicht: erst /kanal einrichten.");
    else out("-- /test ohne Zusatz");
  } else if (cmd == "/aufzeichnung" || cmd == "/aufz") {
    recordCommand(arg, out);
  } else if (cmd == "/name") {
    if (settings.setName(arg)) { appApplySettings(); out("-- Name: " + settings.name + " (Bluetooth-Name ändert sich nach /neustart)"); }
    else out("-- Ungültig. 1 bis 16 Zeichen, ohne Doppelpunkt.");
  } else if (cmd == "/kanal") {
    if (bf::equalsIgnoreCase(arg, "neu")) {
      settings.setChannelRandom();
      appApplySettings();
      out("-- Neuer Zufallsschlüssel. Auf den anderen Geräten eingeben:");
      out("--   /kanal " + settings.channelKeyHex());
      out("-- Prüfcode: " + settings.channelCheckCode());
    } else if (settings.setChannelFromText(arg)) {
      appApplySettings();
      out("-- Kanal eingerichtet. Prüfcode: " + settings.channelCheckCode() + " (muss auf allen Geräten gleich sein)");
    } else {
      out("-- Ungültig. Passwort mit mindestens 8 Zeichen, 32 Hex-Zeichen oder 'neu'.");
    }
  } else if (cmd == "/schluessel" || cmd == "/schlüssel") {
    if (settings.has_channel) {
      out("-- Kanalschlüssel (geheim halten!): " + settings.channelKeyHex());
      out("-- In der MeshCore-App: Kanal hinzufügen -> privater Kanal -> diesen Schlüssel eintragen.");
    } else {
      out("-- Noch kein Kanal eingerichtet.");
    }
  } else if (cmd == "/partner") {
    if (!arg.empty() && settings.setPartners(atoi(arg.c_str()))) { appApplySettings(); out("-- Partner: " + std::to_string(settings.partners)); }
    else out("-- Zahl von 0 bis 8 angeben.");
  } else if (cmd == "/region" || cmd == "/scope") {
    std::string v = (bf::equalsIgnoreCase(arg, "aus") || arg == "-") ? std::string() : arg;
    if (settings.setScope(v)) { appApplySettings(); out("-- Region: " + (settings.scope.empty() ? std::string("keine") : settings.scope)); }
    else out("-- Ungültiger Regionsname.");
  } else if (cmd == "/schnell") {
    size_t sp2 = arg.find(' ');
    int idx = atoi(arg.c_str());
    if (sp2 != std::string::npos && settings.setQuick(idx - 1, arg.substr(sp2 + 1))) out("-- Vorlage " + std::to_string(idx) + ": " + settings.quick[idx - 1]);
    else out("-- Beispiel: /schnell 1 Alles in Ordnung");
  } else if (cmd == "/ton") {
    if (!arg.empty() && settings.setSound(atoi(arg.c_str()))) { out("-- Ton: " + std::to_string(settings.sound)); buzzer.playSent(); }
    else out("-- 0 = stumm, 1 = nur bei Eingang, 2 = mit Erinnerung");
  } else if (cmd == "/layout") {
    if (bf::equalsIgnoreCase(arg, "ch")) { settings.setLayout(bf::Layout::CH); appApplySettings(); out("-- Tastatur: schweizerdeutsch"); }
    else if (bf::equalsIgnoreCase(arg, "de")) { settings.setLayout(bf::Layout::DE); appApplySettings(); out("-- Tastatur: deutsch"); }
    else if (bf::equalsIgnoreCase(arg, "us")) { settings.setLayout(bf::Layout::US); appApplySettings(); out("-- Tastatur: US-englisch"); }
    else out("-- ch, de oder us angeben.");
  } else if (cmd == "/drehen") {
    bool on;
    if (onOff(arg, on)) { settings.setRotate(on); ui.applyRotation(); out(on ? "-- Anzeige gedreht." : "-- Anzeige normal."); }
    else out("-- an oder aus angeben.");
  } else if (cmd == "/relais") {
    bool on;
    if (onOff(arg, on)) { settings.setRelay(on); appApplySettings(); out(on ? "-- Relais an." : "-- Relais aus."); }
    else out("-- an oder aus angeben.");
  } else if (cmd == "/pfad") {
    if (!arg.empty() && settings.setPathHashSize(atoi(arg.c_str()))) { appApplySettings(); out("-- Pfadkennung: " + std::to_string(settings.path_hash_size) + " Byte"); }
    else out("-- 1, 2 oder 3 angeben.");
  } else if (cmd == "/log") {
    bool on;
    if (onOff(arg, on)) {
      appSetRadioLog(on);
      out(on ? "-- Funkprotokoll an (bis /log aus oder Neustart). Eigene Kennung: " + the_mesh->selfHash() +
                   ". Sendet selbst nichts."
             : std::string("-- Funkprotokoll aus."));
    } else {
      out(std::string("-- an oder aus angeben. Zurzeit: ") + (appRadioLogOn() ? "an" : "aus"));
    }
  } else if (cmd == "/funk") {
    if (bf::equalsIgnoreCase(arg, "standard")) {
      settings.resetRadio();
      appApplySettings();
      out(settings.freq_corr_hz != 0 ? "-- Funkparameter zurückgesetzt (Frequenzkorrektur " +
                                            bf::formatCorrection(settings.freq_corr_hz) + " kHz bleibt)."
                                      : std::string("-- Funkparameter zurückgesetzt."));
    } else {
      float f = 0, b = 0;
      int s = 0, c = 0;
      if (sscanf(arg.c_str(), "%f %f %d %d", &f, &b, &s, &c) == 4 && settings.setRadio(f, b, (uint8_t)s, (uint8_t)c)) {
        appApplySettings();
        out("-- Funkparameter übernommen. ALLE Geräte müssen gleich eingestellt sein!");
      } else {
        out("-- Beispiel: /funk 869.618 62.5 8 8   (nur 863–870 MHz erlaubt, auch mit /korrektur)");
      }
    }
  } else if (cmd == "/korrektur") {
    correctionCommand(arg, out);
  } else if (cmd == "/leistung") {
    if (!arg.empty() && settings.setTxPower(atoi(arg.c_str()))) { appApplySettings(); out("-- Sendeleistung: " + std::to_string(settings.tx_power) + " dBm"); }
    else out("-- Erlaubt: -9 bis " + std::to_string(Settings::maxTxPower()) + " dBm");
  } else if (cmd == "/tastatur" && bf::equalsIgnoreCase(arg, "suchen")) {
    blelink::startKeyboardSearch();
    out("-- Suche 60 s nach Bluetooth-Geräten. Tastatur jetzt in den Kopplungsmodus bringen.");
    out("-- Erscheint sie nicht, ist sie vermutlich kein Bluetooth-LE-Gerät (nur klassisches Bluetooth).");
  } else if (cmd == "/tastatur") {
    ui.startKeyboardPairing();
    out("-- Tastatur-Kopplung gelöscht. Tastatur jetzt in den Kopplungsmodus bringen.");
  } else if (cmd == "/vergessen") {
    blelink::forgetAll();
    out("-- Alle Bluetooth-Kopplungen gelöscht.");
  } else if (cmd == "/taste") {
    buttonCommand(arg, out);
  } else if (cmd == "/bild") {
    if (recording::dumping()) {
      out("-- Geht nicht, solange eine Aufzeichnung ausgelesen wird.");
    } else if (screen_row != -1) {
      out("-- Die Anzeige wird schon ausgegeben.");
    } else {
      screen_out = out;
      screen_requested_ms = millis();
      screen_row = -2;
    }
  } else if (cmd == "/zeit") {
    uint32_t t = (uint32_t)strtoul(arg.c_str(), nullptr, 10);
    if (t > 1700000000UL) { appClock()->setCurrentTime(t); out("-- Uhr gestellt."); }
    else out("-- Unix-Zeit in Sekunden angeben.");
  } else if (cmd == "/neustart") {
    out("-- Neustart ...");
    appRequestRestart();
  } else if (cmd == "/werkseinstellung") {
    if (bf::equalsIgnoreCase(arg, "ja")) {
      out("-- Alles gelöscht (Nachrichten, Kopplungen, Aufzeichnungen, Einstellungen). Neustart ...");
      appFactoryReset();
    } else {
      out("-- Löscht ALLES: Nachrichten, Bluetooth-Kopplungen, Aufzeichnungen und Einstellungen");
      out("-- (wie frisch aufgespielt; im Menü: Zurücksetzen). Zur Bestätigung: /werkseinstellung ja");
    }
  } else {
    out("-- Unbekannter Befehl. /hilfe zeigt alle Befehle.");
  }
}

void handleLine(const std::string& raw, const Reply& out) {
  std::string line = bf::trim(bf::sanitize(raw));
  if (line.empty()) return;
  if (line[0] == '/') {
    command(line, out);
    return;
  }
  if (line.size() > bf::MAX_TEXT_BYTES) {
    out("-- Zu lang (" + std::to_string(line.size()) + " von höchstens " + std::to_string(bf::MAX_TEXT_BYTES) + " Zeichen). Bitte kürzen.");
    return;
  }
  if (appSend(line)) {
    buzzer.playSent();
    ui.onSentFromElsewhere();
  } else {
    out(settings.has_channel ? "-- Senden nicht möglich (Funk belegt?). Bitte nochmal versuchen."
                             : "-- Noch nicht eingerichtet. Zuerst: /kanal <Passwort>   (Hilfe: /hilfe)");
  }
}

void printWelcome(const Reply& out) {
  out("");
  out("-- Buschfunk " BF_VERSION " – Gerät: " + settings.name + " – Kanal-Prüfcode: " + settings.channelCheckCode());
  out("-- Text eingeben + Enter = Nachricht an alle.  /hilfe = Befehle.");
}

void pollSerial() {
  static const Reply reply = [](const std::string& s) { Serial.println(s.c_str()); };
  pumpScreenDump();
  int budget = 64;
  while (Serial.available() > 0 && budget-- > 0) {
    int c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (!serial_line.empty()) {
        Serial.println();
        std::string line = serial_line;
        serial_line.clear();
        handleLine(line, reply);
      }
    } else if (c == 0x08 || c == 0x7F) {
      if (!serial_line.empty()) {
        bf::utf8PopBack(serial_line);
        Serial.print("\b \b");
      }
    } else if (c >= 0x20 && serial_line.size() < 400) {
      serial_line += (char)c;
      Serial.write((uint8_t)c);   // Echo
    }
  }
}

}  // namespace console
