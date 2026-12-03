# Buschfunk – Annahmen, Grenzen und Stand der Erprobung

Der Auftrag lautete, keine Rückfragen zu stellen, sondern Annahmen zu treffen, sie festzuhalten
und umzusetzen. Hier stehen sie – zusammen mit einer ehrlichen Auskunft darüber, was geprüft ist
und was nicht.

## 1. Stand der Erprobung

| Was | Stand |
|---|---|
| Firmware übersetzt und linkt für Heltec V2, V3 und V4, dazu die Repeater-Variante | **geprüft** – automatischer Build auf GitHub bei jedem Stand; am 28.11.2026 alle Varianten (`heltec_v2/v3/v4`, `house1`, `repeater_v2/v3/v4`) lokal übersetzt |
| Flash-Weg aus der Anleitung (`house1` mit `household.h`) übersetzt | **geprüft** – eigener Build-Lauf und vom Besitzer unter Linux gebaut und aufgespielt. Dass eine alte `haushalt.h` mit den früheren deutschen Namen weiter gelesen wird, ist nur übersetzt, nicht mit einer echten Datei geprüft. |
| Ein-Datei-Firmware (`buschfunk-<env>.bin`) wird erzeugt | **geprüft** (erzeugt; der Besitzer spielt per `pio … -t upload` auf, die .bin-Datei selbst ist noch nicht auf ein Gerät geflasht) |
| Logik ohne Hardware: Bestätigungen, Wiederholung, Duplikate, Postfach, Echo-Test, Ping-Runden, Aufzeichnung | **geprüft** – 560 automatische Prüfungen, darunter ein simuliertes Drei-Geräte-Netz mit Paketverlust |
| Tastaturbelegung Schweiz/Deutschland/US, Umlaute, Tastenwiederholung | **geprüft** – automatische Prüfungen (gegen die Belegungstabelle, nicht mit einer echten Tastatur) |
| Web-App lädt ohne Skriptfehler | **geprüft** im Browser ohne Gerät |
| Auf Heltec V2: Aufspielen unter Linux, Start, Anzeige, Senden mit „da ✓“ und „gelesen ✓✓“ | **vom Besitzer bestätigt** |
| Reichweitentest über das Community-Netz | **Raum Winterthur: vom Besitzer gemeldet, geht nicht** (direkt ja, übers Netz keine Antwort; Ursache offen, vermutlich Standort oder Region). **Liechtenstein (27./28.11.2026):** Am Standort ist kein Repeater erreichbar: 97 Echo-Runden über sieben Regionen ohne ein Echo, in Stunden nur eine schwache fremde Station (`94…`, SNR um −9 dB) und selten ein Advert („Walgau 1“, Region `ch-de` einmal gehört); eine Gegenprobe mit Meshtastic blieb 90 Minuten still. Die Region ist dort also nicht die Ursache; in der Schweiz bleibt `ch` richtig. Die Rohmitschnitte liegen nur lokal beim Besitzer (`logs/`, nicht im Repository). |
| Fehler „taub nach Einstellungsänderung“ (gefunden 27.11.2026) | **behoben und auf V2 geprüft:** `setParams()` von MeshCore liess den SX1276 in Bereitschaft; `setRadioParams` in `main.cpp` ruft danach `resetAGC()` auf. Nach `/region ch` antworten die Geräte auf `/test`, ohne vorher selbst gesendet zu haben. |
| `/log`, `/diagnose`, Echo-Erkennung und `/echotest` | **auf V2 benutzt** (27./28.11.2026): Regionen werden im Protokoll richtig benannt; mit „Fisch“ als MeshCore-Repeater kamen 5/5 Echo-Runden zurück, mit und ohne Region; die eigenen Geräte senden Testpakete wie vorgesehen nicht weiter. |
| Direkt-Ping „zero hop“ (früher Teil des Dauertests) | **auf V2 geprüft** (27.11.2026): Geiss antwortet 7/7 Runden direkt (SNR +12); der MeshCore-Repeater daneben sendet keine der Fragen oder Antworten weiter. Antwortet nur mit Firmware ab Nov. 2026. |
| **Aufzeichnung** (Menü *Aufzeichnung 60 Min.*, `/aufzeichnung`, `bfcmd.py --fetch`, 28.11.2026) | **auf V2 geprüft (28.11.2026, per USB, Alpaka):** Dateisystem nach dem ersten Start eingehängt (1528 kB frei), `/aufzeichnung start`/`stop`, Echo-Runden über den Repeater (3/3, mit und ohne Region), Direkt-Ping an Geiss (3/3), Schlussblock, Auslesen mit `bfcmd.py --fetch`. Fusszeile auf Geiss vom Besitzer fotografiert (`Aufz 59:38  P1  E1`, mittig, passt in die Breite). Strom weg nach 11½ Minuten (Geiss): Die Datei war bis wenige Sekunden davor vollständig lesbar, nach dem Neustart lief keine Aufzeichnung weiter. **Noch nicht geprüft:** volle 60 Minuten, Rotation nach 5 Dateien. |
| **Repeater-Variante** `repeater_v2/v3/v4` (28.11.2026) | **auf V2 aufgespielt (28.11.2026, Fisch):** über den bisherigen MeshCore-Repeater ohne Löschen geflasht – Name, Passwort und Regionen blieben erhalten (`ver` 1.18.0, Funk 869,618/62,5/8/8); er sendet die Echo-Testpakete weiter. Ein frisch gelöschtes Board (Vorgaben aus `household.h`, Standard-Region) ist noch nicht geprüft. |
| Neue Ruhe-Anzeige (Zustand in der Kopfzeile, beide Häuser darunter) | übersetzt; auf dem Gerät **noch nicht angesehen** |
| Durchsicht Nov. 2026: Zeitvergleiche, Laufzeit über 49,7 Tage, Zufallsbyte in Bestätigungen, zu lange Displayzeilen, `/ton 0`, Werkseinstellung, Neustart-Meldung | PC-Tests und Build lokal geprüft; auf dem Gerät **noch nicht angesehen** – insbesondere die gekürzten Displayzeilen (Foto erbeten) |
| Bluetooth-Tastatur (Keychron K1 Version 6, BLE) | **auf V2 geprüft (28.11.2026, Alpaka):** Bis dahin verband sich nie eine Tastatur – die Adresse wurde mit umgedrehter Byte-Reihenfolge benutzt (NimBLE-Konstruktor). Gefunden mit `/tastatur suchen`, behoben. Danach koppelt die Keychron mit Code, Texte gehen hinaus, Geiss bestätigt „zugestellt“/„gelesen“, nach einer Schlafpause verbindet sie sich von selbst wieder. Der Hinweis nach *Tastatur neu koppeln* verschwand nach 6 s (Foto des Besitzers); seither eigener Bildschirm, der bis zu 3 Minuten stehen bleibt und den Zustand zeigt – **noch nicht angesehen**. |
| **Ausdrücklich noch nicht bestätigt:** Handy-Kopplung, Summer und Erinnerungston, Speicher über Stromausfall, Reichweite zwischen den Häusern, Zusammenspiel mit echten Community-Repeatern, Dauerbetrieb, CardKB, V3 und V4 | **nicht geprüft** |

**Aufgeräumt am 28.11.2026** (Branch `aufraeumen`): Gestrichen wurde, was nie auf einem Gerät
angesehen oder nur einmal gebraucht wurde: das Untermenü *Fehlersuche* mit Diagnose-, Protokoll-,
Echo-Test- und Dauertest-Bildschirmen, Region an/aus und *Zähler auf 0*, das Test-Funkprofil
(869,525 MHz / SF 11, nach der Korrektur nie geprüft), die Region-Suche `/echotest regionen`
(Ergebnis erledigt, siehe oben) und `/test dauernd` als eigene Funktion. Echo-Test und Direkt-Ping
stecken jetzt in der Aufzeichnung. Wer etwas davon zurückhaben will: Stand vor dem Aufräumen ist
Commit `f1712c5`.

In der Entwicklungsumgebung standen keine Boards zur Verfügung. Der Code wurde gegen die Quelltexte
von MeshCore 1.18.0 und NimBLE-Arduino 1.4.3 geschrieben und gegengelesen. Erste Rückmeldungen vom
Gerät stammen vom Besitzer (siehe Tabelle). Bei allem, was dort nicht als bestätigt steht, ist
weiterhin mit Fehlern zu rechnen.

### Testaufbau des Besitzers (Stand 28.11.2026)

Drei Heltec V2 an einem Linux-Rechner, nebeneinander, derzeit in **Liechtenstein** (nicht im
Schweizer Netz). Firmware `house1`–`house3` aus `household.h`; die Namen stehen zusätzlich im
Dauerspeicher.

| USB-Anschluss | Build | Name | Kennung | Region |
|---|---|---|---|---|
| `/dev/ttyUSB1` (28.11.) | `house1`, Firmware 1.1.0 (bis 28.11. 10:40 Repeater, zuletzt `repeater_v2`; dann gelöscht und neu) | Fisch | `9997` (Pfad 2 Byte) | `ch` |
| `/dev/ttyUSB2` (28.11.) | `house2`, Firmware 1.1.0 | Geiss | `d4f4` | `ch` |
| `/dev/ttyUSB0` (28.11.) | `house3`, Firmware 1.1.0 | Alpaka | `9c63` | `ch` |

Fisch lief vom 27.11. bis 28.11. als **MeshCore-Repeater** (`Heltec_v2_repeater` aus MeshCore 1.18, unverändert):
869,618 MHz / 62,5 kHz / SF 8 / CR 4/8, Sendezeit 10 % (`af 9`), Region `ch` und Pakete ohne Region
werden weitergeleitet, kein Standort, eigenes Admin-Passwort (nicht im Repository). Das Display zeigt
nur Name und Funkprofil und geht nach 20 s aus; Zahlen per USB (`stats-packets`, `stats-core`,
`neighbors`) oder per MeshCore-App. Geprüft: Echo-Test von Alpaka 5/5 Runden mit Echo von `[f0]`,
mit und ohne Region. Zurück zu Buschfunk: Flash löschen, `pio run -e house1 -t upload`.

Die Zuordnung der Anschlüsse kann sich nach dem Abstecken ändern – mit `/status` (Name) prüfen,
bei einem unbekannten Gerät aber erst nur zuhören (am 27.11. steckte zeitweise ein anderes Projekt an
`ttyUSB1`).
Befehle ohne Terminalprogramm: `python3 firmware/tools/bfcmd.py /dev/ttyUSB0 3 /status /diagnose`.
Einzige gehörte fremde Station: `94…` (Kennung je nach Pfadlänge `94`, `9471`, `94710e`), SNR um −9 dB;
am 27.11. von 10:28 bis 11:23 gar nicht gehört. Die Rohmitschnitte liegen nur lokal beim Besitzer (`logs/`, nicht im Repository).

### Wo am ehesten etwas hakt (in dieser Reihenfolge)

1. **Bluetooth-Tastatur.** Tastaturen verhalten sich beim Koppeln und Wiederverbinden sehr
   unterschiedlich. Das ist der Teil mit der grössten Unsicherheit.
   *Ausweg:* Schnellnachrichten per Taste und das Handy hängen nicht von der Tastatur ab.
2. **Handy-Kopplung.** Der Ablauf mit sechsstelligem Code hängt von Handy und Browser ab.
   *Ausweg:* USB-Kabel am PC.
3. **Community-Netz.** Ob die Repeater vor Ort die Pakete weiterreichen, hängt von deren
   Einstellungen (Funkprofil, Region) ab – siehe [COMMUNITY-NETZ.md](COMMUNITY-NETZ.md).
4. **Funk zwischen V2-Boards beim schmalen Profil.** Der V2 hat einen einfachen Quarz ohne
   Temperaturausgleich. Bei 62,5 kHz Bandbreite dürfen zwei Geräte in der Frequenz nur wenig
   voneinander abweichen. In der Regel klappt das (das MeshCore-Netz nutzt dieses Profil auch mit
   V2-Boards), einzelne Exemplare können aber aus der Reihe fallen.
   *Ausweg:* breiteres Funkprofil, siehe Fehlersuche in [AUFBAU.md](AUFBAU.md#8-fehlersuche).
5. **Anschluss-Pins auf dem V2.** Die Wahl (Summer GPIO 17, Taster 23, CardKB 33/32) stützt sich
   auf das Pinout des Herstellers, nicht auf einen Versuch. Die Anschlussbilder in
   [AUFBAU.md](AUFBAU.md#summer-2-drähte) (`docs/img/`, erzeugt mit `gen_wiring.py`) folgen dem
   Pinout von espboards.dev: Die Reihe „GND, 5V, Vext … 17, 16“ liegt auf der Seite der Taste RST.
   Die frühere Textskizze hatte die beiden Reihen vertauscht (am 28.11.2026 ersetzt).
6. **Dauerbetrieb über Wochen.** Nur ein Langzeittest zeigt Speicherlecks oder seltene Hänger.
   Der Wächter-Zeitgeber startet das Gerät in dem Fall neu; ungelesene Nachrichten bleiben erhalten.

**Empfehlung:** Die Checkliste in [AUFBAU.md](AUFBAU.md#5-inbetriebnahme) der Reihe nach
abarbeiten und die Geräte danach zwei Wochen im Probebetrieb laufen lassen, bevor man sich darauf
verlässt. Bei Problemen liefert `/status` per USB die wichtigsten Hinweise.

## 2. Annahmen

### Ausgangslage

| Nr. | Offene Frage | Annahme bzw. Stand |
|---|---|---|
| 1 | Der Auftrag verweist auf einen „Report“. | Der Report („Heltec LoRa 32 V2: Möglichkeiten, LoRa-Netze und Notfallkommunikation“) und ein Foto des Boards wurden **nachgereicht**, als die erste Fassung fertig war. Diese war von einem Heltec V3 in Deutschland ausgegangen. Daraufhin geändert: Zielboard V2, Pins, Schweizer Tastatur, Region `ch`, Hinweise zu Notruf und Notfalltreffpunkt, Schweizer Schreibweise. |
| 2 | Welches Board? | **Heltec WiFi LoRa 32 V2** (ESP32, SX1276, Micro-USB, 863–928 MHz) laut Report und Foto. V3 und V4 werden als Nachkauf-Möglichkeit weiter unterstützt. Ob es V2.0 oder V2.1 ist, ist unbekannt – deshalb ist die Akkumessung abgeschaltet (sie unterscheidet sich zwischen beiden). |
| 3 | Land / Funkregeln | **Schweiz**, Band 869,4–869,65 MHz, 10 % Sendezeit, höchstens 500 mW ERP – dieselben Werte wie in der EU. |
| 4 | Was aus dem Report wird umgesetzt? | Nur das Notfall-Textnetz für die Familie (Varianten A–C des Reports). Sensordaten, TTN/LoRaWAN, Gateways und Amateurfunk sind nicht Teil des Buschfunks. |

### Netz

| Nr. | Offene Frage | Annahme | Änderbar |
|---|---|---|---|
| 4a | MeshCore oder Meshtastic? | **MeshCore** – wie im Report empfohlen; Begründung in [ARCHITEKTUR.md](ARCHITEKTUR.md#meshcore-oder-meshtastic). | nein (Grundsatzentscheidung) |
| 5 | Welches Funkprofil nutzt das Netz vor Ort? | Die Empfehlung von meshcore.ch: 869,618 MHz, 62,5 kHz, SF 8, CR 4/8. | `/funk` |
| 6 | Verlangt das Netz vor Ort eine Region? | **Ja, `ch`** – meshcore.ch empfiehlt sie für alle Schweizer Repeater und lässt Pakete *ohne* Region verwerfen (`*` = „Flood Denied“, Stand Nov. 2026). `/region aus` ist in der Schweiz deshalb kein Ausweg. Im Ausland (z. B. Liechtenstein/Vorarlberg: `*`, `at`, `at-west`, `at-vbg`) passt `ch` meist nicht; welche Region die Repeater dort tragen, zeigen `/log an`, `/diagnose` und die Aufzeichnung. | `/region`, `BF_REGION` |
| 7 | Darf der Buschfunk fremde Pakete weiterleiten? | **Nein.** Nur eigene Kanalpakete, damit die drei Häuser einander helfen. | `/relais` |
| 8 | Sollen die Geräte im MeshCore-Netz sichtbar sein? | **Nein.** Sie senden keine Bekanntmachungen und tauchen auf keiner Karte auf. | – |
| 8b | Wie sieht ein eigener Repeater aus? | **Der unveränderte MeshCore-Repeater** (`simple_repeater` der festgeschriebenen Version), als Variante `repeater_v2/v3/v4` mit den Buschfunk-Funkwerten, Region aus `BF_REGION` als Standard-Region, Name und Admin-Passwort aus `household.h`. Keine eigene Weiterleitungslogik, damit nichts zu pflegen ist; er hilft dem ganzen Community-Netz. Ohne WLAN-Update, weil das einen offenen Zugangspunkt öffnen würde. Geeignet für ein viertes Board oder ein umgeflashtes Haus-Gerät. | `platformio.ini`, `src/repeater_config.h` |
| 8a | Wie viel darf eine Aufzeichnung senden, ohne das Netz zu belasten? | **Ein Paket alle 30 s, höchstens 60 Minuten**: jede Minute ein Echo-Testpaket (Flut, jeder Repeater sendet es noch einmal), dazwischen ein Direkt-Ping „zero hop“, den kein Repeater und kein Buschfunk-Gerät weiterreicht. Die Häuser antworten auf den Direkt-Ping nach 0,3–3 s (zufällig, damit sie selten gleichzeitig senden). | `bf_record.h` |

### Bedienung

| Nr. | Offene Frage | Annahme | Änderbar |
|---|---|---|---|
| 9 | An wen geht eine Nachricht? | **Immer an alle** anderen Geräte. Keine Einzelnachrichten. | – |
| 10 | Wie viele Geräte? | **Drei.** Mehr sind möglich: gleiches Passwort, eigener Name, `/partner` anpassen. | `/partner`, `BF_PARTNERS` |
| 11 | Wie lang darf eine Nachricht sein? | **140 Zeichen** (Umlaute zählen doppelt). | im Quelltext |
| 12 | Wie lange soll das Gerät erinnern? | Bis zur Quittung: alle 30 s, nach 5 Minuten alle 2 Minuten. Kein automatisches Verstummen. | `/ton` |
| 13 | Sprache und Tastatur | Deutsch, Tastaturbelegung **Schweiz (QWERTZ)**. Tottasten (^ ` ´ ~) liefern das Zeichen direkt; das Trema (¨) hat keine Funktion. | `/layout`, `BF_KEYBOARD_LAYOUT` |
| 14 | Was sieht der Absender? | Je Haus „da ✓“ und „gelesen ✓✓“ – über den Wortlaut des Auftrags hinaus, weil es im Notfall entscheidend ist. | – |
| 15 | Bedienung ohne Tastatur? | Vier feste **Schnellnachrichten** per Taste – ebenfalls über den Auftrag hinaus. | `/schnell` |
| 15a | Was löscht „Verlauf löschen“? | Alle **gelesenen** empfangenen und alle abgeschlossenen gesendeten Nachrichten. Ungelesene bleiben (sie sollen weiter piepen, und der Absender wartet auf „gelesen“), ebenso Sendungen, die noch auf Bestätigung warten. Vor dem Löschen fragt das Gerät nach. | – |
| 15b | Fehlersuche ohne PC? | **Aufzeichnung** im Hauptmenü (*Aufzeichnung 60 Min.*, vorletzter Eintrag): Das Gerät schreibt eine Stunde lang alles Nötige in eine Datei, die man später am PC ausliest (`bfcmd.py --fetch`). Keine Auswertung auf dem Display – die Bildschirme dafür wurden nie angesehen und sind gestrichen; die Fusszeile zeigt nur Restzeit, Pakete und Echos. Die letzten 5 Aufzeichnungen bleiben (Grenze 400 kB je Datei, bei vollen Dateien weniger), ein Neustart beendet die Aufzeichnung. Das Gerät bleibt dabei normal benutzbar. | `bf_record.h` (`DURATION_MS`, `KEEP_FILES`, `MAX_FILE_BYTES`) |
| 15c | Wie prüft man, ob die Pakete ins Netz kommen? | **Echo-Test**: ein Testpaket, das ein Repeater weitersenden soll – mit `/echotest` alle **30 s** (Vorgabe des Besitzers), in der Aufzeichnung jede Minute. Bei gesetzter Region abwechselnd mit und ohne, weil die Region die häufigste Ursache ist. Das Testpaket ist eine eigene Art (`5`), die andere Buschfunk-Geräte weder beantworten noch weiterleiten – sonst würde ein Familiengerät in Reichweite ein funktionierendes Netz vortäuschen. Endet nach **60 Minuten**. Einschätzung „gut“ ab 75 % Echos; ohne Echo erst nach 4 Runden ein Urteil. | `bf_probe.h` (`INTERVAL_MS`, `DURATION_MS`) |

### Hardware

| Nr. | Offene Frage | Annahme | Änderbar |
|---|---|---|---|
| 16 | „Lautsprecher / Summer“ | **Passiver Piezo-Summer an GPIO 17** (V3/V4: GPIO 4). Das Board hat keinen eingebaut. | `platformio.ini` |
| 17 | „Bluetooth- (oder USB-A-Kabel??) Tastatur“ | **Bluetooth Low Energy.** USB geht nicht: Die Buchse des V2 führt zu einem Seriell-Wandler. Bluetooth Classic könnte der Prozessor des V2 zwar, die Firmware nutzt es aber nicht. Kabel-Alternative: CardKB. | – |
| 18 | „Bluetooth-gepairtes Handy“ | Über eine **Web-Seite** (Web Bluetooth) statt einer eigenen App. iPhones brauchen dafür den Browser „Bluefy“. | – |
| 19 | Stromversorgung | **USB-Netzteil dauerhaft**, Akku, Powerbank oder USV empfohlen. Beim V2 gibt es keine Akkuanzeige und keine Warnung bei leerem Akku. Die Stromaufnahme ist nicht gemessen; geschätzt 60–100 mA. Die Laufzeitangaben für Akkus in der Anleitung sind entsprechend grobe Schätzungen. | – |
| 20 | Display im Dauerbetrieb | OLED-Anzeigen brennen ein. Nach 3 Minuten erscheint eine dunkle, wandernde Ruhe-Anzeige. | im Quelltext |

### Sicherheit und Sonstiges

| Nr. | Offene Frage | Annahme |
|---|---|---|
| 21 | Wie stark muss die Verschlüsselung sein? | Das Verfahren von MeshCore genügt: Schutz vor Mitlesen durch Nachbarn und Repeater-Betreiber, nicht vor Fachleuten mit viel Aufwand. |
| 22 | Uhrzeit | Die Geräte haben keine Uhr. Statt Uhrzeiten zeigt das Display „vor 5 Min“. |
| 23 | Lizenz | **MIT**, mit dem Platzhalter „Buschfunk-Autoren“ als Rechteinhaber. Beides ist frei gewählt und kann geändert werden. |
| 24 | Veröffentlichung der Web-App | Über GitHub Pages aus dem Ordner `docs/`. Das muss einmalig in den Repository-Einstellungen eingeschaltet werden. |
| 25 | Namen der Häuser | Eigenhaus, Elternhaus, Bruderhaus – als Beispiel aus dem Auftrag übernommen. |
| 26 | Sprache im Quelltext | Auf Wunsch des Besitzers ist der **Quelltext englisch** (Bezeichner, Kommentare, Dateinamen, Build-Varianten, Einstellungsnamen). **Deutsch bleiben** die Doku, alles, was auf Display, USB-Konsole und Handy erscheint, und die `/befehle`. Umbenannt wurden dabei `haushalt.h` → `household.h`, `haus1` … → `house1` … sowie `BF_KANAL_PASSWORT` → `BF_CHANNEL_PASSWORD`, `BF_PARTNER` → `BF_PARTNERS`, `BF_TASTATUR` → `BF_KEYBOARD_LAYOUT`, `BF_SCHNELL_1…4` → `BF_QUICK_1…4`, `BF_GERAET` → `BF_DEVICE`, `BF_AKKU_MESSUNG` → `BF_BATTERY_SENSE`. Eine vorhandene `haushalt.h` mit den alten Namen wird weiter gelesen, damit nichts neu eingerichtet werden muss. Gespeicherte Einstellungen im Gerät (Schlüsselnamen im Flash) und das Funkformat sind unverändert. |
| 27 | Wiederholte Bestätigungen über Repeater | Jedes Steuerpaket (Bestätigung, Test, Echo-Test) bekommt zwei Zufallsbyte hinter dem Datenblock. Sonst wäre eine wiederholte Bestätigung identisch mit der ersten, und Repeater würden sie als Duplikat verwerfen. Die Bytes liegen ausserhalb der Längenangabe; ältere Firmware versteht die Pakete weiter. |
| 28 | `/ton 0` | Heisst wirklich stumm: auch Tastenklick, Startton und Fehlerton schweigen. |
| 29 | Werkseinstellung | Löscht alles ausser dem höchsten benutzten Zeitstempel (`lastts`), damit Schnellnachrichten nach dem Zurücksetzen nicht als Duplikat verworfen werden. |

## 3. Bekannte Grenzen

- **Kein Ersatz für den Notruf.** Der Buschfunk verbindet nur die drei Häuser. Der offizielle Weg
  bei einem Blackout ist der Notfalltreffpunkt der Gemeinde.
- **Der Heltec V2 ist ein Auslaufmodell.** MeshCore unterstützt ihn als Community-Variante; ob
  künftige MeshCore-Versionen das beibehalten, ist offen. Die hier festgeschriebene Version bleibt
  davon unberührt.
- **Keine Zustellgarantie.** Funk kann scheitern. Das Gerät zeigt dann „keine Bestätigung!“ –
  die Nachricht kann trotzdem angekommen sein, wenn nur der Rückweg gestört war.
- **Community-Repeater sind fremde Infrastruktur.** Sie können ausfallen oder ihre Einstellungen
  ändern. Verlässlich sind nur direkte Verbindungen und eigene Repeater.
- **Tastaturen mit ungewöhnlichem Datenformat** werden nicht verstanden. Unterstützt ist das
  übliche Format mit 8 Byte je Tastenmeldung.
- **Tastaturen, die ihre Funkadresse laufend wechseln,** verbinden sich nach dem Koppeln
  möglicherweise nicht von selbst wieder.
- **Das Display stellt nur westeuropäische Zeichen dar.** Emojis und andere Schriften erscheinen
  als „?“. Die MeshCore-App und die Web-App zeigen sie richtig.
- **Wer das Passwort kennt, gehört dazu.** Es gibt keine Prüfung, ob ein Absendername echt ist.
- **Passwortwechsel** heisst: auf allen Geräten neu eintragen (`/kanal`) oder neu flashen.
- **Ein Handy zur Zeit** je Gerät.
- **Firmware-Update nur per USB-Kabel.**

## 4. Was sich später ergänzen liesse

Bewusst nicht umgesetzt, um das System einfach zu halten – aber im Aufbau vorgesehen oder
naheliegend:

- Einzelnachrichten an ein bestimmtes Haus
- Uhrzeit-Anzeige mit Echtzeituhr-Baustein oder GPS
- grösserer Lautsprecher oder Blitzleuchte über einen Schaltausgang
- frei wählbare Texte ohne Tastatur (Buchstabenwahl per Taste)
- Stromsparbetrieb für reinen Akku-/Solarbetrieb
