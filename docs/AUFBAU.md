# Buschfunk – Aufbau und Inbetriebnahme

*Für die Person, die die drei Geräte baut. Zeitbedarf: ein Abend.*

Der Ablauf: **1** Teile besorgen → **2** Summer anlöten/anstecken → **3** Einstellungen eintragen →
**4** flashen → **5** auf dem Tisch testen → **6** in den Häusern aufstellen.

---

## 1. Teileliste

### Pro Gerät (also dreimal)

| Teil | Hinweis | ca. Preis |
|---|---|---|
| **Heltec WiFi LoRa 32 V2**, Ausführung 863–928 MHz, mit Antenne | Das sind die vorhandenen Boards (weiss, Micro-USB, Aufdruck „V2“). V3 und V4 gehen ebenfalls, mit eigener Firmware-Variante und anderen Pins – siehe [Andere Boards](#andere-boards-heltec-v3-und-v4). | vorhanden |
| **Passiver Piezo-Summer**, 3–5 V | „Passiv“ heisst: ohne eingebauten Tongenerator. Fertig als Modul „KY-006“ erhältlich, oft schon in einem Sensor-Set vorhanden – siehe [Summer](#summer-2-drähte). *Kein* Magnet-Summer/Lautsprecher mit 8–42 Ω direkt anschliessen – der zieht zu viel Strom. | 1–3 CHF |
| **Micro-USB-Netzteil** 5 V, mind. 1 A, mit Kabel | Ein altes Handy-Ladegerät genügt. Zum Flashen braucht es ein Kabel mit Datenleitungen. | vorhanden |
| 2 kurze Drähte oder Steckbrücken (Dupont) | Für den Summer. | – |

### Zum Schreiben (pro Haus eine der Möglichkeiten – oder keine)

| Möglichkeit | Hinweis |
|---|---|
| **Bluetooth-Tastatur** | Sie **muss „Bluetooth Low Energy“ (BLE)** können. In der Beschreibung steht dann „Bluetooth LE“, „BLE“, „Bluetooth Smart“ oder „Bluetooth 5.x“. **Nicht geeignet:** Tastaturen mit „Bluetooth 3.0“ (Bluetooth Classic) und Funktastaturen mit USB-Stecker (2,4-GHz-Dongle). Voreingestellt ist die **Schweizer Tastaturbelegung**. |
| **Handy** | Android: Chrome. iPhone: kostenlose App „Bluefy“. Kein Zubehör nötig. |
| **M5Stack CardKB** (optional) | Scheckkartengrosse Kabel-Tastatur, bleibt fest am Gerät. Ca. 10 CHF, dazu ein Kabel „Grove auf Dupont, Buchse“. Englische Belegung, ohne Umlaute. |
| *nichts* | Vier Schnellnachrichten lassen sich allein mit der Taste am Gerät senden. |

> **Warum keine USB-Tastatur?** Die Micro-USB-Buchse des Heltec V2 führt nicht zum Prozessor,
> sondern zu einem USB-Seriell-Wandler. Sie kann deshalb keine Tastatur betreiben. Hintergrund in
> [ARCHITEKTUR.md](ARCHITEKTUR.md#warum-keine-usb-tastatur).

### Empfohlen für den Krisenfall

| Teil | Hinweis |
|---|---|
| **LiPo-Akku 3,7 V**, 1000–3000 mAh, Stecker **JST 1,25 mm** | Wird an die kleine Buchse auf der Unterseite gesteckt und vom Board selbst geladen. **Polung prüfen** (Plus/Minus sind auf der Platine beschriftet) – bei vielen Akkus sind die Adern vertauscht, und ein verpolter Akku zerstört das Board. Hält je nach Grösse grob einen halben bis zwei Tage (Schätzung). Beim V2 zeigt der Buschfunk den Akkustand **nicht** an. |
| *oder* **Powerbank / kleine USV** | Powerbank zwischen Netzteil und Gerät: nur Modelle, die während des Ladens weiter Strom abgeben („Pass-through“) und bei kleinem Strom nicht abschalten. Vorher eine Nacht lang ausprobieren. |
| **Aussenantenne 868 MHz**, 3–6 dBi, kurzes Kabel (optional) | Bringt bei 5 km oft mehr als alles andere. Kabel so kurz wie möglich: 10 m dünnes Koaxkabel fressen den Gewinn der Antenne wieder auf. |
| Kleines Gehäuse | Kunststoff, kein Metall. Die Antenne muss frei bleiben. |
| Grosser Taster (optional) | Für ein Gehäuse, in dem die winzige Taste auf dem Board schlecht erreichbar ist. |

---

## 2. Zusammenbauen

> **Wichtig: Immer zuerst die Antenne anschliessen, dann erst Strom geben.**
> Senden ohne Antenne kann den Funkchip beschädigen.

### Vorbereiten

1. **Antenne:** Das kurze Kabel mit dem kleinen goldenen Stecker (U.FL/IPEX) senkrecht auf die
   Buchse neben dem Display drücken, bis es einrastet. Nicht verkanten, die Buchse ist empfindlich.
   Am anderen Ende die schwarze Stabantenne aufschrauben.
   Die Kupferspirale auf dem Board ist die Bluetooth-Antenne – nicht verbiegen.
2. **Schutzfolie** mit der roten Lasche vom Display abziehen.
3. **Stiftleisten** einlöten (liegen bei) – oder die zwei Drähte des Summers direkt anlöten.

### Summer (2 Drähte)

| Summer | Heltec V2 |
|---|---|
| **+** (beim Modul KY-006: Pin **S**) | **GPIO 17** |
| **−** (beim Modul KY-006: Pin **−**) | **GND** |

![Summer am Heltec V2: schwarz von „−“ an GND, gelb von „S“ an GPIO 17](img/anschluss-summer.svg)

So findet man die Pins: Board mit dem Display nach oben hinlegen, USB links. Die Taste **RST**
ist dann unten links. Beide Drähte kommen an die **Stiftreihe auf der RST-Seite**:

- **GND** ist dort der erste Pin, ganz links beim USB.
- **GPIO 17** ist dort der 17. Pin, also der zweitletzte am anderen Ende (bei der Antenne).

Die Reihenfolge der Pins steht auch auf dem Kärtchen, das in der Schachtel liegt, und auf der
Unterseite der Platine. **Bitte dort nachzählen.** GPIO 17 ist der zweitletzte Pin der Reihe, die
mit „GND, 5V, Vext“ beginnt.

> **Nicht verwenden:** GPIO 4, 15 und 16 (Display), GPIO 12 und 2 (bestimmen das Startverhalten
> des Prozessors – ein Summer dort kann verhindern, dass das Board startet).

**Woher nehmen, ohne extra zu bestellen?**

1. **Bastelkiste:** Fast jedes Arduino- oder ESP32-Sensor-Set enthält zwei Summer, einen aktiven
   und einen passiven (Modul KY-006 oder einzeln).
2. **Ausbauen:** Die Piezo-Scheibe aus einer Musik-Grusskarte, einem Küchenwecker, einem alten
   Wecker oder Spielzeug geht direkt am GPIO (zwei Drähte, Polung egal).
3. **Kaufen:** In jedem Elektronikgeschäft als „passiver Piezo-Summer“ oder KY-006, ein paar
   Franken.

**Passiv oder aktiv?** Die Firmware erzeugt die Töne selbst und braucht einen **passiven** Summer.

| | passiv (richtig) | aktiv |
|---|---|---|
| Aussehen | unten meist grüne Platine sichtbar, kein Aufkleber | oft Aufkleber „Remove seal after washing“, etwas höher, unten vergossen |
| an 3,3 V gehalten | klickt nur | piept von selbst |

Ein aktiver Summer geht notfalls auch (Plus an GPIO 17): Er piept, aber rau, und alle Töne klingen
gleich. Für „es ist etwas angekommen“ reicht das.

**Ohne Löten:** zwei Steckbrücken (Buchse–Buchse) auf die Stiftleiste. Beim KY-006 bleibt der
mittlere Pin frei. Liegen die Stiftleisten noch lose in der Schachtel, müssen sie eingelötet oder
die Drähte direkt angelötet werden.

**Testen:** Beim Einschalten kommt ein kurzer Startton. Per USB spielt `/ton 2` sofort einen Ton
(und schaltet die Erinnerung ein); danach piept es bei jeder Antwort auf `/test`. Bleibt es
still: aktiver statt passiver Summer, verpolt (nur beim Modul) oder falscher Pin.

### Optional: grosser Taster

Zwischen **GPIO 23** und **GND**. Er macht genau dasselbe wie die Taste „PRG“ auf dem Board.
Ein Widerstand ist nicht nötig.

### Optional: CardKB-Kabeltastatur

| CardKB (Grove-Kabel) | Heltec V2 |
|---|---|
| GND (schwarz) | GND |
| 5V (rot) | **3V3** – *nicht* an 5 V anschliessen |
| SDA (gelb) | GPIO 33 |
| SCL (weiss) | GPIO 32 |

![CardKB am Heltec V2: vier Drähte an die Stiftreihe auf der PRG-Seite](img/anschluss-cardkb.svg)

Alle vier Drähte kommen an die **Stiftreihe auf der PRG-Seite** (mit USB links die obere Reihe):
GND = 1. Pin, 3V3 = 2. Pin, GPIO 32 = 10. Pin, GPIO 33 = 11. Pin. Der CardKB liegt ein Kabel mit
zwei weissen Grove-Steckern bei. Für das Board braucht es ein Kabel **„Grove auf Dupont,
Buchse“** (ein paar Franken), oder man schneidet einen Stecker ab und lötet die Drähte an.

Die Tastatur wird beim Einschalten automatisch erkannt.

### Welche Taste ist welche?

- **PRG**: die Bedientaste – quittieren, blättern, Menü.
- **RST**: Neustart. Im Alltag nicht nötig.

### Andere Boards: Heltec V3 und V4

| | V2 | V3 / V4 |
|---|---|---|
| Summer + | GPIO 17 | GPIO 4 |
| Taster (optional) | GPIO 23 | GPIO 6 |
| CardKB SDA / SCL | GPIO 33 / 32 | GPIO 41 / 42 |
| USB | Micro-USB | USB-C |
| Flash-Variante | `house1` … | `house1_v3` … bzw. `house1_v4` … |

V2 und V3/V4 können im selben Verbund gemischt werden – das Funkformat ist dasselbe.

---

## 3. Einstellungen eintragen

Auf dem PC wird einmalig [PlatformIO](https://platformio.org/install) gebraucht – entweder als
Erweiterung für VS Code oder auf der Kommandozeile:

```bash
pip install platformio
```

**Unter Linux** führt [LINUX.md](LINUX.md) Schritt für Schritt durch Installation, USB-Zugriff,
Flashen und Monitor – dort steht auch, was zu tun ist, wenn `pip install` abgelehnt wird.

Dann das Repository herunterladen (grüner Knopf „Code“ → „Download ZIP“, oder `git clone`) und im
Ordner `firmware/src/` die Datei **`household.example.h`** kopieren. Die Kopie heisst **`household.h`**.

In `household.h` eintragen:

```c
#define BF_CHANNEL_PASSWORD "unser-langer-geheimer-satz-mit-zahl-4711"

#define BF_NAME_1 "Eigenhaus"
#define BF_NAME_2 "Elternhaus"
#define BF_NAME_3 "Bruderhaus"

#define BF_REGION          "ch"   // Region des Schweizer MeshCore-Netzes
#define BF_KEYBOARD_LAYOUT "ch"   // Schweizer Tastatur ("de" = Deutschland, "us" = USA)
```

- Das **Kanal-Passwort** ist das gemeinsame Geheimnis. Wer es kennt, kann mitlesen. Mindestens
  20 Zeichen, am besten ein ganzer Satz. Aufschreiben und sicher verwahren – wer später ein Gerät
  ersetzt, braucht es wieder.
- Die **Namen** dürfen höchstens 16 Zeichen haben. Sie erscheinen beim Empfänger als Absender.
- Alles Weitere (Schnellnachrichten, Region, Tastatur) kann so bleiben.

`household.h` wird nicht ins Git übernommen, das Passwort bleibt also auf dem eigenen Rechner.

Wer schon eine ältere Datei **`haushalt.h`** hat (frühere Fassung mit deutschen Namen wie
`BF_KANAL_PASSWORT`), kann sie behalten: Sie wird weiterhin gelesen, solange es keine
`household.h` gibt. Die Geräte heissen beim Flashen jetzt aber `house1` … statt `haus1` ….

---

## 4. Flashen

Gerät 1 per Micro-USB anschliessen (Datenkabel, kein reines Ladekabel) und:

```bash
pio run -d firmware -e house1 -t upload
```

Gerät 1 abziehen, einen Aufkleber „Eigenhaus“ draufkleben, Gerät 2 anschliessen:

```bash
pio run -d firmware -e house2 -t upload
```

Dann Gerät 3:

```bash
pio run -d firmware -e house3 -t upload
```

Beim ersten Mal lädt PlatformIO Compiler und Bibliotheken herunter; das dauert einige Minuten.

**Heltec V3 oder V4** statt V2: an den Namen `_v3` bzw. `_v4` anhängen, also z. B. `house1_v3`.

<details>
<summary><b>Wenn das Hochladen nicht klappt</b></summary>

- *„No serial port found“*: anderes USB-Kabel probieren (viele Kabel laden nur). Unter Windows und
  macOS wird gelegentlich der Treiber „CP210x“ von Silicon Labs gebraucht.
- *„Failed to connect“*: Board von Hand in den Lademodus bringen – **PRG** gedrückt halten,
  **RST** kurz drücken, **PRG** loslassen. Dann den Befehl erneut starten. Danach einmal RST drücken.
- Linux: Benutzer muss in der Gruppe `dialout` sein (`sudo usermod -aG dialout $USER`, neu anmelden).
</details>

<details>
<summary><b>Alternative ohne PlatformIO: fertige Firmware-Datei</b></summary>

Bei jedem Stand des Repositorys baut GitHub die Firmware automatisch (Reiter **Actions** → letzter
Lauf → **Artifacts**). Die Datei `buschfunk-heltec_v2.bin` enthält alles und wird an Adresse `0x0`
geschrieben:

```bash
esptool.py --chip esp32 write_flash 0x0 buschfunk-heltec_v2.bin
```

Diese Datei kennt Namen und Passwort noch nicht. Das Display zeigt „Nicht eingerichtet“.
Die Einrichtung geht dann per USB-Kabel:

```bash
pio device monitor -b 115200
```

und dort eintippen (jede Zeile mit Enter):

```
/name Eigenhaus
/kanal unser-langer-geheimer-satz-mit-zahl-4711
```

Bequemer geht es mit der Bedienseite `docs/app/` (Knopf „Per USB-Kabel“, Abschnitt „Einrichten“) –
siehe [Bedienseite fürs Handy](#7-bedienseite-fürs-handy-einrichten).
</details>

### Repeater

Ein zusätzliches Board (oder vorübergehend eines der drei) kann als **Repeater** laufen, etwa auf
dem Dach zwischen den Häusern. Es bekommt dann nicht die Buschfunk-Firmware, sondern den
unveränderten Repeater von MeshCore, gebaut mit denselben Funkwerten wie die Häuser:

```bash
pio run -d firmware -e repeater_v2 -t upload      # V3/V4: repeater_v3, repeater_v4
```

Name und Passwort für die Fernwartung kommen aus `household.h` (`BF_REPEATER_NAME`,
`BF_REPEATER_PASSWORD`), die Region aus `BF_REGION` (Vorgabe `ch`). Ein Repeater zeigt nur seinen
Namen auf dem Display, hat keinen Summer und keine Tastatur und leitet **alle** MeshCore-Pakete
weiter, auch die des Community-Netzes. Den Familienkanal kann er nicht lesen. Einstellen lässt er
sich per USB mit Befehlen ohne Schrägstrich, z. B.:

```bash
python3 firmware/tools/bfcmd.py /dev/ttyUSB0 3 "get radio" "region" "neighbors"
```

**Zurück zum Haus-Gerät:** zuerst den Speicher löschen, dann normal flashen:

```bash
pio run -d firmware -e house1 -t erase
pio run -d firmware -e house1 -t upload
```

Danach gelten wieder die Werte aus `household.h`. Aufzeichnungen auf dem Gerät sind dann weg.

---

## 5. Inbetriebnahme

Alle drei Geräte nebeneinander auf den Tisch, Antennen dran, Strom an.
(Auf dem Tisch dürfen sie dicht beieinander stehen. Für den Dauerbetrieb gehören sie in die Häuser.)

**Checkliste – jeden Punkt abhaken:**

- [ ] **Start:** Jedes Gerät zeigt kurz „Buschfunk“, dann oben links seinen Namen und oben
      rechts **„Bereit“**.
      Der Summer gibt beim Start einen kurzen Doppelton.
- [ ] **Gleicher Kanal:** Auf dem Startbild steht unten „Kanal“ und ein **Code aus vier Zeichen**.
      Er muss auf allen drei Geräten **gleich** sein. (Später nachsehen: Taste lang →
      *Status anzeigen* → lang; dort steht er als „Kanal-Code“.)
- [ ] **Senden ohne Tastatur:** Auf Gerät 1 Taste **lang** drücken, mit **lang** die erste
      Schnellnachricht senden. → Geräte 2 und 3 piepen, der Text läuft durch.
- [ ] **Zustellung:** Gerät 1 zeigt nach einigen Sekunden für beide anderen Häuser **„da ✓“**.
- [ ] **Quittieren:** Auf Gerät 2 Taste **kurz** drücken. → Es verstummt. Gerät 1 zeigt
      **„Elternhaus: gelesen ✓✓“**. Dasselbe auf Gerät 3.
- [ ] **Stromausfall:** Eine Nachricht an Gerät 2 schicken, *nicht* quittieren, Stecker ziehen,
      wieder einstecken. → Die Nachricht ist noch da und piept wieder.
- [ ] **Tastatur koppeln** (siehe unten), einen Satz mit Umlauten tippen, Enter. → kommt richtig an.
- [ ] **Reichweitentest:** Taste lang → *Reichweitentest* → lang. → Beide anderen Häuser erscheinen
      mit „direkt“ und einem Wert für die Empfangsqualität.

### Bluetooth-Tastatur koppeln

1. Am Gerät Taste lang → *Tastatur neu koppeln* → lang. Der Bildschirm **„Tastatur koppeln“**
   bleibt stehen (bis zu 3 Minuten) und zeigt unten, was gerade passiert: *Suche ...*,
   *Verbinde: Keychron K1* oder *Ging nicht, nochmal!*. Abbrechen: Taste drücken.
   (Eine neue Tastatur findet das Gerät auch ohne diesen Schritt – es sucht ständig.)
2. Tastatur einschalten und in den **Kopplungsmodus** bringen (meist eine Taste mit
   Bluetooth-Symbol lange drücken, bis ein Lämpchen schnell blinkt; Keychron: Schalter auf
   Bluetooth, **Fn + 1** etwa 4 Sekunden). Die Tastatur **nah an das Gerät** legen (unter einem Meter).
3. Das Display zeigt einen **sechsstelligen Code**. Den Code auf der Tastatur tippen und
   **Enter** drücken.
4. Im Display erscheint „Tastatur verbunden – einfach lostippen“ und in der Kopfzeile ein
   Kästchen mit **T**.

Einfache Tastaturen koppeln auch ganz ohne Code – dann entfällt Schritt 3.

Danach verbindet sich die Tastatur immer von selbst. Sollte es haken: am Gerät Taste lang →
*Tastatur neu koppeln*, und an der Tastatur die alte Kopplung löschen (Kopplungsmodus neu starten).

Erscheint die Tastatur nie, hilft am PC `/tastatur suchen`: 60 Sekunden lang zeigt das Gerät jedes
Bluetooth-Gerät mit Namen und warum es (nicht) gekoppelt wird. Fehlt die Tastatur dort ganz, kann sie
kein Bluetooth LE (nur klassisches Bluetooth) und geht mit dem Buschfunk nicht.

Jede Tastatur gehört zu **einem** Gerät. Beim Koppeln die anderen beiden Geräte am besten kurz
ausstecken, sonst schnappt sich das falsche die Tastatur.

Die Belegung ist **schweizerdeutsch (QWERTZ)**. Grosse Umlaute wie am PC: Feststelltaste, dann
ü/ö/ä. Für eine deutsche oder US-Tastatur: `/layout de` bzw. `/layout us` (siehe
[TECHNIK.md](TECHNIK.md#befehle)).

---

## 6. Aufstellen

- **Standort:** so hoch wie möglich und am Fenster, das in Richtung der anderen Häuser zeigt.
  Dachgeschoss schlägt Keller um Längen. Antenne senkrecht.
- **Nicht** direkt neben WLAN-Router, Mikrowelle oder in einen Metallschrank stellen.
- Dort, wo man das Piepen **hört** – Flur oder Küche, nicht der Abstellraum.
- Danach in jedem Haus den **Reichweitentest** wiederholen.

**Standort prüfen mit der Aufzeichnung:** Taste lang → *Aufzeichnung 60 Min.* → lang. Das Gerät
schreibt dann eine Stunde lang in eine Datei, was es über Funk hört. Jede Minute schickt es ein
Testpaket, um zu sehen, ob ein Repeater es weitersendet (Echo-Test), und dazwischen eine Frage an
die anderen Häuser, die nur in **direkter** Reichweite beantwortet wird. Unten auf dem Display
steht dabei `Aufz 42:10  P123  E4`: Restzeit, gehörte Pakete, Echos. So kann man ein Gerät mit
Powerbank aufs Dach oder ans Fenster stellen, die Aufzeichnung starten und es später am PC
auslesen:

```bash
python3 firmware/tools/bfcmd.py /dev/ttyUSB0 --fetch          # die neueste Aufzeichnung
python3 firmware/tools/bfcmd.py /dev/ttyUSB0 --fetch alle     # alle (bis zu 5)
```

Die Dateien landen in `logs/` (z. B. `logs/rec-Eigenhaus-0007.txt`). Ohne Python geht es auch im
Terminalprogramm mit `/aufzeichnung liste` und `/aufzeichnung lesen`. Was in der Datei steht,
erklärt [COMMUNITY-NETZ.md](COMMUNITY-NETZ.md#aufzeichnung). Am PC liefern `/status` und
`/diagnose` dieselben Zusammenfassungen sofort.

Faustregel für den Signal-Rausch-Abstand (SNR) beim Funkprofil SF 8: über 0 dB gut, bis etwa
−7 dB geht es noch, darunter wird es unsicher.

| Ergebnis des Reichweitentests | Bedeutung |
|---|---|
| beide Häuser antworten mit „direkt“ | Bestens. Kein Community-Netz nötig. Die Zahl dahinter ist die Empfangsqualität (SNR in dB): über 0 ist gut, unter −10 ist knapp. |
| Antwort mit „2 Stat.“ o. ä. | Die Nachricht lief über so viele Zwischenstationen (Repeater oder das dritte Haus). Funktioniert, hängt aber von diesen ab. |
| ein Haus antwortet nicht | Standort verbessern (höher, Fenster) oder das Community-Netz nutzen → [COMMUNITY-NETZ.md](COMMUNITY-NETZ.md) |

Faustwerte für die direkte Reichweite mit der mitgelieferten Antenne: im Ort von Haus zu Haus
einige hundert Meter bis etwa 2 km, mit freier Sicht (Hang, Dachfenster) deutlich mehr.
**Ob 5 km gehen, entscheidet das Gelände dazwischen, nicht die Distanz.** Vorab lässt sich das
im [Meshtastic Site Planner](https://site.meshtastic.org) abschätzen (Geländeprofil und
Sichtlinie gelten für MeshCore genauso). Am Ende zählt nur der Test vor Ort.

Zum Schluss [BEDIENUNG.md](BEDIENUNG.md) ausdrucken und neben jedes Gerät legen.

---

## 7. Bedienseite fürs Handy einrichten

Die Seite in `docs/app/` ist eine kleine Web-App. Sie spricht per Bluetooth (Handy) oder
USB-Kabel (PC) mit dem Gerät und braucht dafür eine Internetadresse mit `https`.

**Einmalig auf GitHub:** *Settings* → *Pages* → „Deploy from a branch“ → den Zweig mit dem
Buschfunk-Stand und den Ordner **`/docs`** wählen → *Save*. Nach etwa einer Minute ist die Seite
unter `https://<benutzername>.github.io/buschfunk/app/` erreichbar.

**Auf jedem Handy, solange es noch Internet gibt:** Seite öffnen und über das Browser-Menü
**„Zum Startbildschirm hinzufügen“**. Danach funktioniert sie auch ohne Internet.

| Gerät | Browser |
|---|---|
| Android | Chrome |
| iPhone / iPad | App **Bluefy** (Safari kann kein Web-Bluetooth) |
| PC / Mac | Chrome oder Edge – Bluetooth *und* USB-Kabel |

Ohne GitHub Pages geht es am PC auch lokal:

```bash
python3 -m http.server 8000 -d docs/app
```

und dann `http://localhost:8000` in Chrome öffnen.

**Notlösung ohne die Seite:** Jede App, die den „Nordic UART Service“ kann (z. B. *Serial
Bluetooth Terminal* für Android oder *nRF Toolbox* → UART), tut es auch. Eine Zeile Text senden
heisst: Nachricht an alle.

---

## 8. Fehlersuche

| Anzeige / Verhalten | Ursache und Abhilfe |
|---|---|
| Display bleibt dunkel | Kein Strom, oder nur Ruhe-Anzeige (schwach leuchtender Name) – Taste drücken. |
| **Nicht eingerichtet** | Kein Kanal-Passwort. `household.h` vergessen oder Platzhalter nicht ersetzt → neu flashen, oder `/kanal <Passwort>` per USB. |
| **Funk-Fehler!** | Funkchip antwortet nicht. Falsche Firmware-Variante (z. B. V3-Firmware auf einem V2)? Sonst Hardware-Defekt. |
| Board startet nach dem Anschliessen von Summer/Taster nicht mehr | Etwas hängt an GPIO 12 oder 2. Auf die in Abschnitt 2 genannten Pins umstecken. |
| Geräte hören sich nur aus nächster Nähe oder gar nicht, obwohl der Kanal-Code stimmt | Antennenstecker sitzt nicht. Sonst: Die Quarze der V2-Boards weichen leicht voneinander ab, was beim schmalen Funkprofil stören kann – zum Test auf allen Geräten `/funk 869.525 250 11 5` setzen (breiteres Profil, verträgt mehr Abweichung). Wird es damit gut, bei diesem Profil bleiben (dann meist ohne Community-Netz) oder das betroffene Board tauschen. Zurück mit `/funk standard`. |
| Geräte hören einander nicht | Kanal-Code vergleichen (Status Seite 1). Antennen dran? Alle mit denselben Funkparametern (ebenfalls Seite 1)? |
| Direkt geht es, über Repeater nicht (Reichweitentest bleibt leer) | Schritt für Schritt in [COMMUNITY-NETZ.md](COMMUNITY-NETZ.md#fehlersuche-über-repeater). |
| Es kommt an, aber „keine Bestätigung!“ | Der Rückweg ist schlechter als der Hinweg. Standort verbessern. Die Nachricht selbst kann trotzdem angekommen sein. |
| Kein Ton | Summer verpolt oder aktiver statt passiver Summer? Ton abgeschaltet (`/ton 2` schaltet ihn ein)? |
| Tastatur wird nicht gefunden | Ist sie wirklich BLE? Im Kopplungsmodus? Näher ran. Kopplung auf der Tastatur löschen. |
| Tastatur tippt falsche Zeichen | Belegung umstellen: `/layout ch`, `/layout de` oder `/layout us`. |
| Erste Taste nach Pause wird verschluckt | Normal: die Tastatur schläft und braucht ein bis zwei Sekunden zum Aufwachen. |
| Handy findet das Gerät nicht | Bluetooth und (bei Android) Standort eingeschaltet? Ist schon ein anderes Handy verbunden? Es geht nur eines zugleich. |
| Gerät startet immer wieder neu | Netzteil zu schwach oder Kabel schlecht. Anderes Netzteil probieren. |
| Alles verstellt | `/werkseinstellung ja` per USB – danach gelten wieder die Werte aus `household.h`. |

Per USB-Kabel zeigt `/status` alle Einstellungen und die Funkstatistik auf einen Blick:

```bash
pio device monitor -b 115200
```

Wichtig zur Einordnung: Bisher ist nur ein Teil auf echter Hardware bestätigt
(siehe [ANNAHMEN.md](ANNAHMEN.md#1-stand-der-erprobung)). Wenn etwas hier Beschriebenes nicht stimmt, ist das
wahrscheinlich ein Fehler in der Firmware und kein Bedienfehler.
