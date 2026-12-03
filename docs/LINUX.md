# Buschfunk – Erste Schritte unter Linux

*Vom leeren Rechner bis zum ersten geflashten Gerät. Zeitbedarf: etwa 30 Minuten, davon die
meiste Zeit Warten auf Downloads.*

Die Befehle sind für **Debian, Ubuntu und Linux Mint** geschrieben. Abweichungen für Fedora und
Arch stehen jeweils dabei. Verdrahtung und Inbetriebnahme stehen in [AUFBAU.md](AUFBAU.md) – hier
geht es nur um den Rechner.

> Stand: Installation und Übersetzen (Schritte 1 und 4–6 bis zum fertigen Build) hat der Besitzer
> unter Linux durchlaufen, ebenso Aufspielen, Start, Anzeige und Senden mit Bestätigungen auf einem
> Heltec V2. Alles Weitere ist noch offen (siehe [ANNAHMEN.md](ANNAHMEN.md#1-stand-der-erprobung)).

---

## 1. Werkzeuge installieren

```bash
sudo apt update
```

```bash
sudo apt install git python3 python3-venv pipx
```

```bash
pipx install platformio
```

```bash
pipx ensurepath
```

Danach **ein neues Terminal öffnen**, damit der Befehl `pio` gefunden wird. Kontrolle:

```bash
pio --version
```

| Distribution | statt `apt install …` |
|---|---|
| Fedora | `sudo dnf install git python3 pipx` |
| Arch / Manjaro | `sudo pacman -S git python python-pipx` |

<details>
<summary>Warum <code>pipx</code> und nicht <code>pip install platformio</code>?</summary>

Neuere Distributionen lehnen `pip install` ausserhalb einer eigenen Umgebung ab
(„externally-managed-environment“). `pipx` richtet diese Umgebung selbst ein. Wer lieber von Hand
arbeitet:

```bash
python3 -m venv ~/.buschfunk-venv
```

```bash
~/.buschfunk-venv/bin/pip install platformio
```

Dann heisst der Befehl überall `~/.buschfunk-venv/bin/pio` statt `pio`.
</details>

## 2. Zugriff auf die USB-Schnittstelle erlauben

Das Board meldet sich als serielle Schnittstelle `/dev/ttyUSB0`. Darauf darf ein normaler
Benutzer erst zugreifen, wenn er in der passenden Gruppe ist:

```bash
sudo usermod -aG dialout $USER
```

(Arch / Manjaro: Gruppe `uucp` statt `dialout`.)

**Danach ab- und wieder anmelden** (oder neu starten) – vorher wirkt die Änderung nicht.
Kontrolle: In der Ausgabe von `groups` muss `dialout` stehen.

Wer nicht neu anmelden mag, holt sich die Gruppe nur für das aktuelle Terminal:

```bash
newgrp dialout
```

**Alternative: udev-Regeln** (ohne Gruppe, ohne neu anmelden). Im Ordner `firmware/tools/` liegt
eine kleine Regeldatei für die Heltec-Boards (V2/V3 mit CP2102, V4 mit eingebautem USB, dazu
CH340-Nachbauten). Sie erlaubt dem angemeldeten Benutzer den Zugriff und hält den ModemManager vom
Board fern, der sonst beim Flashen dazwischenfunken kann. Im Ordner `buschfunk`:

```bash
sudo cp firmware/tools/70-buschfunk.rules /etc/udev/rules.d/
```

```bash
sudo udevadm control --reload-rules && sudo udevadm trigger
```

Danach das Board einmal ab- und wieder anstecken. Kontrolle: `ls -l /dev/ttyUSB0` zeigt ein `+`
hinter den Rechten (`crw-rw----+`), oder `getfacl /dev/ttyUSB0` nennt den eigenen Benutzer.
Der Heltec V4 erscheint als `/dev/ttyACM0` statt `/dev/ttyUSB0`.

Die Regeln gehören auf den Rechner, an dem das Board steckt. Wer in einem Container
(Devcontainer, Docker) arbeitet, richtet sie auf dem Rechner darunter ein und reicht die
Schnittstelle in den Container durch (Docker: `--device=/dev/ttyUSB0`) – oder flasht direkt auf
diesem Rechner.

<details>
<summary>Statt dessen: die allgemeinen udev-Regeln von PlatformIO</summary>

PlatformIO weist beim Flashen mit „Please install `99-platformio-udev.rules`“ auf seine eigenen
Regeln hin (für sehr viele Boards). Die Warnung ist harmlos, wenn die Gruppe oder die
Buschfunk-Regeln eingerichtet sind. Wer lieber die von PlatformIO nimmt:

```bash
curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
```

```bash
sudo udevadm control --reload-rules && sudo udevadm trigger
```
</details>

Der Treiber für den USB-Chip des Boards (CP2102) ist im Linux-Kernel enthalten. Zu installieren
gibt es nichts.

## 3. Board anschliessen und prüfen

**Zuerst die Antenne anschliessen**, dann das Board mit einem Micro-USB-**Datenkabel** verbinden.

```bash
ls /dev/ttyUSB*
```

Erscheint `/dev/ttyUSB0`, ist alles in Ordnung. Wenn nicht:

```bash
sudo dmesg | tail -n 20
```

| Ausgabe von `dmesg` | Bedeutung |
|---|---|
| `cp210x converter now attached to ttyUSB0` | erkannt – alles gut |
| gar nichts Neues beim Einstecken | reines Ladekabel ohne Datenleitungen → anderes Kabel |
| `… cp210x … disconnected` gleich nach dem Anschliessen, oft mit `brltty` in der Nähe | Der Dienst für Braillezeilen schnappt sich die Schnittstelle (bekanntes Problem unter Ubuntu). Wer keine Braillezeile benutzt: `sudo apt remove brltty`, dann Board neu einstecken. |

## 4. Buschfunk herunterladen

```bash
git clone https://github.com/uschwar/buschfunk.git
```

```bash
cd buschfunk
```

## 5. Eigene Einstellungen eintragen

```bash
cp firmware/src/household.example.h firmware/src/household.h
```

```bash
nano firmware/src/household.h
```

Mindestens das **Kanal-Passwort** und die **drei Namen** anpassen (Speichern in `nano`:
`Strg+O`, Enter, dann `Strg+X`). Was die Einträge bedeuten, steht in
[AUFBAU.md](AUFBAU.md#3-einstellungen-eintragen).

Die Datei bleibt auf dem eigenen Rechner – Git übernimmt sie nicht.

## 6. Flashen

Erstes Board angeschlossen? Dann:

```bash
pio run -d firmware -e house1 -t upload
```

Beim **ersten** Mal lädt PlatformIO Compiler und Bibliotheken herunter (rund 1 GB, je nach
Leitung 5–15 Minuten). Jeder weitere Lauf dauert unter einer Minute. Am Ende steht `[SUCCESS]`,
das Board startet neu, piept kurz und zeigt seinen Namen und „Bereit“.

Board abziehen, beschriften, nächstes anschliessen:

```bash
pio run -d firmware -e house2 -t upload
```

```bash
pio run -d firmware -e house3 -t upload
```

Für Heltec **V3** bzw. **V4** heissen die Varianten `house1_v3` … bzw. `house1_v4` ….

Sind mehrere Boards gleichzeitig angeschlossen, die Schnittstelle ausdrücklich angeben:

```bash
pio run -d firmware -e house2 -t upload --upload-port /dev/ttyUSB1
```

## 7. Mit dem Gerät sprechen

```bash
pio device monitor -d firmware
```

Jetzt erscheinen die Meldungen des Geräts. Eingaben werden mit Enter abgeschickt:

```
/status
```

zeigt alle Einstellungen und den Kanal-Code (er muss auf allen drei Geräten gleich sein).
`/hilfe` listet alle Befehle. Eine Zeile ohne `/` am Anfang wird als Nachricht an alle gesendet.
Beenden mit `Strg+C`.

Bei mehreren angeschlossenen Boards die Schnittstelle angeben, z. B.
`pio device monitor -d firmware -p /dev/ttyUSB1`. Welches Board an welcher Schnittstelle hängt,
zeigt `ls -l /dev/serial/by-id/`.

Solange der Monitor läuft, ist die Schnittstelle belegt – vor dem nächsten Flashen beenden.

Weiter geht es mit der Checkliste in [AUFBAU.md](AUFBAU.md#5-inbetriebnahme).

---

## Bedienseite am Linux-Rechner

Die Web-App aus `docs/app/` läuft auch lokal:

```bash
python3 -m http.server 8000 -d docs/app
```

Dann in **Chrome oder Chromium** `http://localhost:8000` öffnen und **„Per USB-Kabel“** wählen.
Firefox kann das nicht.

„Per Bluetooth“ funktioniert in Chrome unter Linux nur eingeschränkt und muss je nach Version
erst unter `chrome://flags` („Experimental Web Platform features“) eingeschaltet werden. Am
Rechner ist das USB-Kabel der verlässlichere Weg; Bluetooth ist fürs Handy gedacht.

## Logik-Tests ausführen

Wer am Code arbeitet, braucht zusätzlich einen C++-Compiler:

```bash
sudo apt install g++
```

```bash
bash firmware/test/host/run.sh
```

Erwartete letzte Zeile: `448 checks, 0 failed` (die Zahl wächst mit neuen Tests; wichtig ist `0 failed`).

## Ohne PlatformIO: fertige Firmware flashen

Auf GitHub liegt zu jedem Stand eine fertig gebaute Datei (Reiter **Actions** → letzter Lauf →
**Artifacts** → `buschfunk-heltec_v2`). Entpacken und mit `esptool` aufspielen:

```bash
pipx install esptool
```

```bash
esptool.py --chip esp32 --port /dev/ttyUSB0 write_flash 0x0 buschfunk-heltec_v2.bin
```

Diese Datei enthält weder Passwort noch Namen. Beides wird danach im Monitor gesetzt
(ohne PlatformIO z. B. mit `screen /dev/ttyUSB0 115200`):

```
/name Eigenhaus
/kanal unser-langer-geheimer-satz-mit-zahl-4711
```

## Wenn etwas nicht klappt

| Meldung / Verhalten | Abhilfe |
|---|---|
| `pio: command not found` | Neues Terminal öffnen; sonst `pipx ensurepath` wiederholen. |
| `error: externally-managed-environment` | `pipx` statt `pip` verwenden (Schritt 1). |
| `Could not open /dev/ttyUSB0, the port doesn't exist` | Die Meldung führt in die Irre: Sie erscheint bei *jedem* Fehler beim Öffnen. Meist fehlt die Berechtigung. Prüfen mit `ls -l /dev/ttyUSB0` und `groups`: Gibt es die Datei und fehlt `dialout` in der Gruppenliste → Schritt 2 (neu anmelden oder `newgrp dialout`). Gibt es die Datei nicht → Schritt 3 (Kabel, `brltty`). Sonst hält ein anderes Programm die Schnittstelle offen. |
| `Permission denied: '/dev/ttyUSB0'` | Gruppe `dialout` fehlt oder noch nicht neu angemeldet, oder die udev-Regeln fehlen (Schritt 2). |
| `/dev/ttyUSB0` erscheint nicht | Anderes Kabel; `dmesg` prüfen; `brltty` entfernen (Schritt 3). |
| `A fatal error occurred: Failed to connect to ESP32` | Board von Hand in den Lademodus bringen: **PRG** gedrückt halten, **RST** kurz drücken, **PRG** loslassen, Befehl erneut starten. Danach einmal RST drücken. |
| `Could not open port … Device or resource busy` | Ein Monitor oder ein anderes Programm hält die Schnittstelle offen – beenden. |
| Upload bricht mittendrin ab | Kabel oder USB-Hub. Direkt am Rechner einstecken. Notfalls langsamer übertragen: in `firmware/platformio.ini` `upload_speed = 115200` setzen. |
| Download von PlatformIO schlägt fehl | Firmen-Proxy oder Firewall. An einem normalen Internetanschluss wiederholen. |
| Im Monitor erscheinen nur wirre Zeichen | Falsche Geschwindigkeit – `pio device monitor -d firmware` verwenden (liest 115200 aus der Projektdatei). |
| Display zeigt „Nicht eingerichtet“ | `household.h` fehlt oder enthält noch den Platzhalter. Schritt 5 wiederholen und neu flashen. |

Alles Weitere – Summer, Tastatur, Reichweite – steht in der
[Fehlersuche von AUFBAU.md](AUFBAU.md#8-fehlersuche).
