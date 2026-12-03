# Buschfunk – Architektur

*Was gebaut wurde und warum genau so. Für alle, die das System verstehen oder verändern wollen.*

## 1. Ziel und Leitlinien

Drei Haushalte wollen sich kurze Nachrichten schicken können, wenn Internet, Mobilfunk und
Stromnetz ausgefallen sind. Die Menschen, die das System benutzen, sind keine Techniker.

Daraus folgen vier Leitlinien, an denen jede Entscheidung gemessen wurde:

1. **Empfangen braucht nichts.** Kein Handy, keine App, keine Tastatur. Das Gerät piept und zeigt
   den Text, bis jemand eine Taste drückt.
2. **Der Absender weiss, woran er ist.** Angekommen? Gelesen? Oder gar nicht durchgekommen?
3. **Es läuft immer.** Kein Einschalten, kein Anmelden, kein Aufladen-müssen. Nach einem
   Stromausfall startet es von selbst und hat nichts vergessen.
4. **Einfach vor vollständig.** Ein Kanal, drei Geräte, eine Taste. Was nicht gebraucht wird,
   fehlt absichtlich.

## 2. Überblick

```mermaid
flowchart TB
    subgraph Haus["Ein Buschfunk-Gerät (Heltec WiFi LoRa 32 V2)"]
        direction TB
        subgraph Eingabe
            KB["Bluetooth-Tastatur<br/>(BLE HID)"]
            PH["Handy / Web-App<br/>(BLE UART)"]
            USB["PC per USB-Kabel<br/>(seriell)"]
            BTN["Taste am Gerät"]
            CK["CardKB (I2C, optional)"]
        end
        UI["Bedienung<br/>Display · Summer · LED"]
        NODE["Nachrichtenlogik<br/>Postfach · Quittungen · Wiederholung"]
        MESH["Funkschicht<br/>MeshCore-Bibliothek"]
        NVS[("Dauerspeicher<br/>Einstellungen · Postfach")]
        KB --> UI
        CK --> UI
        BTN --> UI
        PH --> CON["Befehlszeile"]
        USB --> CON
        UI --> NODE
        CON --> NODE
        NODE --> UI
        NODE <--> MESH
        NODE <--> NVS
    end
    MESH <-->|"LoRa 869,618 MHz<br/>verschlüsselter Kanal"| AIR(("andere Häuser<br/>+ MeshCore-Repeater"))
```

Jedes der drei Geräte ist gleich aufgebaut und gleichberechtigt. Es gibt keine Zentrale.

| Schicht | Aufgabe | Quelltext |
|---|---|---|
| Funkschicht | Pakete senden/empfangen, verschlüsseln, Duplikate verwerfen, Sendezeit begrenzen | MeshCore (Bibliothek) + `src/BuschMesh.*` |
| Nachrichtenlogik | Postfach, Zustell-/Lesebestätigung, Wiederholung, Reichweitentest | `lib/bfcore/bf_node.*`, `bf_proto.*` |
| Bedienung | Anzeige, Laufschrift, Menü, Töne | `src/Ui.*`, `src/Buzzer.*` |
| Eingabe | Tastatur, Handy, USB, Taste | `src/BleLink.*`, `src/Console.*`, `src/CardKb.*`, `lib/bfcore/bf_keymap.*` |
| Speicher | Einstellungen und Postfach über Stromausfall retten | `src/Settings.*` |

## 3. Weg einer Nachricht

```mermaid
sequenceDiagram
    participant E as Eigenhaus
    participant L as Elternhaus
    participant B as Bruderhaus
    E->>L: Text (verschlüsselt, an alle)
    E->>B: Text
    Note over L,B: Summer + Laufschrift
    L-->>E: „zugestellt“ (nach 1,5–5 s, zufällig)
    B-->>E: „zugestellt“
    Note over E: Anzeige: Elternhaus da ✓ · Bruderhaus da ✓
    Note over L: jemand drückt die Taste
    L-->>E: „gelesen“
    Note over E: Anzeige: Elternhaus gelesen ✓✓
    Note over E: Fehlt nach 60 s eine Bestätigung:<br/>Text noch einmal senden (max. 4 Versuche)
```

Die zufällige Wartezeit vor „zugestellt“ verhindert, dass beide Empfänger gleichzeitig antworten
und sich gegenseitig stören.

## 4. Die Entscheidungen im Einzelnen

### MeshCore oder Meshtastic?

**Entscheidung:** MeshCore.

| | MeshCore | Meshtastic |
|---|---|---|
| Weiterleitung | Nur fest aufgestellte **Repeater** leiten weiter; bis zu **64 Stationen** | Jedes Gerät leitet weiter; üblich 3, höchstens 7 Stationen |
| Einbindung in eigene Firmware | Als **Bibliothek** gedacht, MIT-Lizenz | Eine grosse Gesamt-Firmware (GPL); eigene Bedienung heisst: das ganze Projekt abspalten und pflegen |
| Fremde verschlüsselte Pakete | Repeater leiten sie weiter | werden ebenfalls weitergeleitet |
| Weit entferntes Haus | realistisch, wenn eine Repeater-Kette steht | scheitert oft an der Sprungzahl |
| Heltec V2 | wird als Community-Variante unterstützt | wird unterstützt |

Ausschlaggebend waren zwei Punkte. Erstens die **Reichweite über das Community-Netz**: Die
Anforderung „ein Haus ist viel weiter weg, als der Funk reicht“ verlangt viele Sprünge über
verlässlich platzierte Stationen – genau dafür ist MeshCore gebaut. Zweitens die **Einbettbarkeit**:
Die gewünschte Bedienung (Bluetooth-Tastatur, Laufschrift bis zur Quittung, Bestätigungen je Haus)
gibt es in keiner fertigen Firmware. Mit MeshCore als Bibliothek sind das rund 6000 Zeilen eigener
Code statt der Abspaltung eines sehr grossen Projekts.

*Verworfene Alternative:* Meshtastic-Standardfirmware mit CardKB-Tastatur und dem Modul für
externe Signalgeber. Das käme ohne eigene Software aus, erfüllt aber drei Kernwünsche nicht:
keine Bluetooth-Tastatur, keine Lesebestätigung je Haushalt, und die Bedienung setzt Technikwissen
voraus.

### Eigene Firmware statt MeshCore-Standardfirmware

Die MeshCore-„Companion“-Firmware macht das Board zum Funkmodem für eine Handy-App. Ohne Handy
kann man damit weder lesen noch schreiben – das widerspricht Leitlinie 1. Der Buschfunk nutzt
deshalb nur die unteren Schichten von MeshCore (Funk, Paketformat, Verschlüsselung, Weiterleitung)
und setzt eine eigene Bedienung darauf.

Die Funkpakete bleiben dabei **vollständig MeshCore-kompatibel**. Repeater behandeln sie wie jede
andere Kanalnachricht, und wer möchte, liest in der MeshCore-App mit.

### Ein gemeinsamer Kanal statt Einzelnachrichten

Alle drei Geräte teilen sich **einen** verschlüsselten Kanal; jede Nachricht geht an alle.

- Es gibt nichts auszuwählen. „Tippen, Enter“ genügt.
- Im Notfall sollen ohnehin alle Bescheid wissen.
- Technisch robuster: Kanalnachrichten brauchen keinen vorher ausgehandelten Weg und keinen
  Schlüsseltausch zwischen den Geräten. Ein gemeinsames Passwort reicht.

Der Preis: MeshCore kennt für Kanalnachrichten keine Empfangsbestätigung. Die bringt der
Buschfunk selbst mit (nächster Punkt).

### Bestätigungen in zwei Stufen

| Stufe | Auslöser | Anzeige beim Absender |
|---|---|---|
| zugestellt | Das Gerät im anderen Haus hat die Nachricht empfangen und piept | `Elternhaus: da ✓` |
| gelesen | Dort hat ein Mensch die Taste gedrückt | `Elternhaus: gelesen ✓✓` |

Der Unterschied ist im Notfall wesentlich: „Das Gerät hat es“ heisst noch nicht „jemand weiss es“.
Die Bestätigungen sind eigene kleine Pakete auf demselben Kanal, in einem von MeshCore für
Erweiterungen vorgesehenen Format. Fremde MeshCore-Geräte ignorieren sie.

### Wiederholen statt hoffen

Funk ist unzuverlässig: Pakete stossen zusammen, ein Repeater ist kurz beschäftigt. Fehlt nach
60 Sekunden eine Bestätigung, sendet das Gerät denselben Text erneut – nach weiteren 2 und
4 Minuten noch einmal. Empfänger erkennen die Wiederholung an ihrer Kennung, piepen **nicht**
ein zweites Mal und schicken nur die Bestätigung erneut. Nach vier Versuchen steht beim Absender
unmissverständlich **„keine Bestätigung!“**.

### Die drei Häuser helfen sich gegenseitig

Normale MeshCore-Endgeräte leiten nichts weiter. Der Buschfunk macht eine einzige Ausnahme:
Pakete des **eigenen Kanals** reicht er weiter. Liegt das Elternhaus zwischen den anderen beiden,
wirkt es als Relais – ganz ohne fremde Infrastruktur. Fremde Pakete werden nicht weitergeleitet;
der Buschfunk belastet das Community-Netz also nicht als unkoordinierter Repeater.

### Bluetooth-Tastatur und Handy – beides zugleich

Der Prozessor des Boards (ESP32) spricht Bluetooth Low Energy in zwei Rollen gleichzeitig:

- als **Zentrale** sucht er die Tastatur und liest ihre Tastendrücke,
- als **Peripherie** bietet er dem Handy eine einfache Textverbindung an.

Beide Wege sind gleichwertig und stören sich nicht. LoRa-Funk läuft über einen eigenen Chip auf
einer ganz anderen Frequenz. WLAN bleibt ausgeschaltet.

Die Handy-Anbindung ist bewusst eine **Web-Seite** und keine App: nichts zu installieren (ausser
auf dem iPhone ein Web-Bluetooth-Browser), kein App-Store, und die Seite funktioniert nach dem
ersten Öffnen ohne Internet.

### Warum keine USB-Tastatur?

Die Frage lag nahe. Die Antwort hängt an der Hardware:

- Beim **Heltec V2** (und V3) führt die USB-Buchse zu einem USB-Seriell-Wandler (CP2102), nicht
  zum Prozessor. Der Prozessor des V2 hat gar keinen USB-Anschluss. Eine Tastatur kann dort
  grundsätzlich nicht betrieben werden.
- Beim **Heltec V4** hängt die Buchse zwar direkt am Prozessor, sie ist aber zugleich der
  Stromanschluss. Eine Tastatur bräuchte einen Adapter mit Stromeinspeisung, und die Firmware
  müsste zwischen Betriebsarten umschalten – fehleranfällig und nichts für Laien.
- Funktastaturen mit USB-Stecker (2,4 GHz) brauchen ebenfalls einen USB-Host.

Für alle, die ein Kabel wollen, gibt es die **CardKB**: eine kleine Tastatur, die mit vier
Drähten fest am Gerät hängt und weder Akku noch Kopplung braucht.

### Bedienung mit einer einzigen Taste

Das Board hat eine frei nutzbare Taste. Sie reicht für alles Wesentliche:

- **kurz** = das Naheliegende (quittieren, weiterblättern),
- **lang** = Menü öffnen bzw. auswählen.

Wenn es piept, ist jeder Tastendruck die richtige Reaktion. Niemand kann im Notfall etwas falsch
bedienen.

### Dieselbe Firmware für V2, V3 und V4

Ausgangspunkt sind vorhandene **Heltec V2** (ESP32, Funkchip SX1276). Dieses Modell wird nicht
mehr hergestellt; Nachkäufe wären V3 oder V4 (ESP32-S3, Funkchip SX1262). Der Buschfunk baut
deshalb aus demselben Quelltext für alle drei. Unterschiede – Funkchip, Pins, Sendeleistung –
stecken allein in `platformio.ini` und in den Board-Beschreibungen von MeshCore. Die Boards
lassen sich in einem Verbund mischen.

### Robustheit

| Risiko | Vorkehrung |
|---|---|
| Programm hängt sich auf | Wächter-Zeitgeber startet das Gerät nach wenigen Sekunden neu |
| Stromausfall mit ungelesener Nachricht | Postfach liegt im Dauerspeicher; nach dem Neustart piept es wieder |
| Uhr steht nach Neustart falsch | Geräte übernehmen die Zeit voneinander; die Anzeige „vor 5 Min“ rechnet mit der eigenen Laufzeit, nicht mit der Uhr |
| Gleiche Nachricht kurz nach Neustart wird als Duplikat verworfen | Der höchste benutzte Zeitstempel wird gespeichert und nie unterschritten |
| Display brennt ein | Nach drei Minuten wechselt die Anzeige in einen dunklen, wandernden Ruhezustand |
| Kanal überlastet | Sendezeit auf 10 % begrenzt, Wiederholungen mit wachsendem Abstand |
| Tastatur schläft ein / Verbindung reisst ab | Ständige Suche im Hintergrund, automatisches Wiederverbinden |

### Sicherheit – angemessen, nicht maximal

- Der Kanal ist mit einem Schlüssel verschlüsselt, der aus dem gemeinsamen Passwort berechnet
  wird (AES-128, Verfahren von MeshCore). Repeater und Fremde sehen nur, *dass* gesendet wird.
- Das Handy braucht zum Koppeln einen sechsstelligen Code vom Display. Tastaturen ohne
  Code-Eingabe werden nur aus nächster Nähe angenommen (Signal mindestens −80 dBm) und nur, wenn
  man die Kopplung am Gerät auslöst bzw. noch keine Tastatur gekoppelt ist.
- **Grenzen:** Das MeshCore-Verfahren ist einfach gehalten und schützt nicht gegen einen
  entschlossenen, fachkundigen Angreifer. Wer das Passwort kennt, kann mitlesen und im Namen der
  Familie schreiben. Für „Uns geht es gut, wir kommen rüber“ ist das angemessen – für
  Geheimnisse nicht.

### Logik und Hardware getrennt

Alles, was keine Hardware braucht – Paketformate, Postfach, Bestätigungen, Wiederholung,
Tastaturbelegung, Textumbruch –, liegt in `lib/bfcore/` und kennt weder Funkchip noch Display.
Dieser Teil wird auf dem PC übersetzt und mit über 400 automatischen Prüfungen getestet, darunter
ein simuliertes Netz aus drei Geräten mit Paketverlust. So lassen sich die heiklen Abläufe
prüfen, ohne drei Boards auf dem Tisch zu haben.

## 5. Bewusste Grenzen

| Was fehlt | Warum |
|---|---|
| Einzelnachrichten an nur ein Haus | Würde eine Auswahl erfordern; für drei Familien unnötig |
| Mehr als ein Kanal, Gruppen, Kontakte | Einfachheit |
| Standort, Sensoren, Telemetrie | Nicht gefragt; spart Sendezeit |
| Nachrichten über 140 Zeichen | Lange Pakete gehen häufiger verloren und belegen den Kanal |
| Bluetooth-Classic-Tastaturen | Die Firmware spricht nur Bluetooth Low Energy (einfacher, sparsamer, und auf V3/V4 das einzig Mögliche) |
| Zustellgarantie | Funk kann scheitern. Das System sagt aber ehrlich, *wenn* es gescheitert ist |

Weitere Annahmen und der Stand der Erprobung stehen in [ANNAHMEN.md](ANNAHMEN.md), die
technischen Einzelheiten in [TECHNIK.md](TECHNIK.md).
