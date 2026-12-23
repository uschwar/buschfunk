# Buschfunk und das MeshCore-Community-Netz

*Für die Person, die die Geräte einrichtet. Nur nötig, wenn ein Haus nicht direkt erreichbar ist –
oder wenn man die Reichweite absichern möchte.*

## Die Idee in drei Sätzen

In vielen Regionen betreiben Freiwillige ein Netz aus **MeshCore-Repeatern** auf Dächern, Türmen
und Bergen. Ein Repeater sendet jedes Paket, das er hört, einmal weiter – auch Pakete, die er
nicht lesen kann. Der Buschfunk spricht dasselbe Funkprotokoll, deshalb tragen diese Repeater
unsere verschlüsselten Nachrichten von Haus zu Haus, **ohne dass wir etwas anmelden müssen und
ohne dass jemand mitlesen kann**.

```mermaid
flowchart LR
    A[Eigenhaus] -- direkt --> B[Elternhaus]
    A -. Funk .-> R1((Repeater<br/>Kirchturm))
    R1 -. Funk .-> R2((Repeater<br/>Berg))
    R2 -. Funk .-> C[Bruderhaus<br/>30 km entfernt]
    B -. Funk .-> R1
```

Das Bruderhaus kann beliebig weit weg sein, solange zwischen ihm und den anderen eine
durchgehende Kette von Repeatern steht (bis zu 64 Stationen).

## Schritt 1: Gibt es bei uns ein Netz?

Am einfachsten zeigt es das Gerät selbst:

1. Gerät am späteren Standort aufstellen und eine Stunde laufen lassen.
2. Menü → *Mehr ...* → *Status anzeigen*, dann mit OK auf **Seite 2** blättern.
3. Dort steht **„Gehört: … Pakete“**.

| Anzeige | Bedeutung |
|---|---|
| Zahl steigt, obwohl die eigenen Geräte nichts senden | Es gibt MeshCore-Verkehr in Reichweite, und die Funkparameter passen. |
| bleibt bei 0 | Kein Netz in Reichweite – *oder* das Netz bei euch nutzt andere Funkparameter (siehe Schritt 2). |

Zusätzlich lohnt ein Blick auf die Karte der MeshCore-Community (verlinkt auf
[meshcore.ch](https://www.meshcore.ch) und in der MeshCore-App). Die Schweizer Einstellungen
stehen unter [meshcore.ch/settings](https://www.meshcore.ch/settings/) und
[meshcore.ch/regions](https://www.meshcore.ch/regions/).

## Schritt 2: Funkparameter

Alle Stationen eines Netzes müssen auf derselben Frequenz mit denselben Einstellungen arbeiten.
Der Buschfunk ist ab Werk auf das Profil eingestellt, das meshcore.ch für die Schweiz empfiehlt
(es entspricht dem europaweiten **„EU/UK (Narrow)“**):

| Parameter | Wert |
|---|---|
| Frequenz | 869,618 MHz |
| Bandbreite | 62,5 kHz |
| Spreizfaktor | SF 8 |
| Coderate | 4/8 |

Sollte sich die Empfehlung ändern, wird das per USB oder Handy umgestellt – **auf allen drei
Geräten gleich**:

```
/funk 869.525 250 11 5
```

(Beispielwerte. Zurück zum Standard: `/funk standard`.) Die Firmware lässt nur Frequenzen von
863 bis 870 MHz zu.

## Schritt 3: Region („Scope“)

Grössere Netze teilen sich in **Regionen** auf, damit eine Nachricht aus Zürich nicht bis Genf
weitergereicht wird. Jedes Paket trägt dazu eine Regionskennung; Repeater leiten nur Pakete
weiter, deren Region sie kennen.

Für die Schweiz empfiehlt meshcore.ch die Region **`ch`**. Sie ist im Buschfunk **voreingestellt**
(`BF_REGION "ch"` in `household.h`). Wichtig ist nur: **auf allen drei Geräten gleich.**

| Befehl | Wirkung |
|---|---|
| `/region ch` | Schweiz (Vorgabe) |
| `/region ch-de` | Beispiel für eine kleinere Region – nur wenn die Repeater bei euch sie kennen |
| `/region aus` | ohne Region senden |

**In der Schweiz nicht auf `aus` stellen:** Die Repeater von meshcore.ch verwerfen Pakete ohne
Region. Im Ausland kennen Repeater `ch` meist nicht.

**Welche Region die Repeater am Standort benutzen,** zeigen das Funkprotokoll (`/log an`) und die
[Aufzeichnung](#aufzeichnung): Bekannte fremde Regionen stehen dort beim Namen („fremde Region
at-vbg“), und `/diagnose` zählt sie („Fremde Regionen: at-vbg 12, ? 2“). Die gewählte Region dann
auf **allen** Geräten einstellen.

Untereinander verstehen sich die Buschfunk-Geräte immer, egal welche Region eingestellt ist – die
Region entscheidet nur darüber, ob **fremde Repeater** weiterleiten.

## Schritt 4: Testen

In jedem Haus: Menü → *Mehr ...* → *Reichweitentest*.

| Antwort | Bedeutung |
|---|---|
| `Elternhaus direkt +6dB` | direkte Funkverbindung |
| `Bruderhaus 3 Stat.` | lief über drei Zwischenstationen |
| keine Antwort nach einer Minute | kein Weg gefunden – siehe [Fehlersuche](#fehlersuche-über-repeater) |

Über mehrere Repeater dauert alles länger. Zwischen „Gesendet“ und „da ✓“ können dann 10 bis
60 Sekunden liegen. Kommt keine Bestätigung, wiederholt das Gerät die Nachricht von selbst nach
1, 2 und 4 Minuten.

## Fehlersuche über Repeater

Wenn die Geräte sich direkt hören, über das Netz aber nicht, gibt es drei mögliche Stellen:
Das eigene Gerät erreicht keinen Repeater, der Repeater reicht nicht weiter (meist wegen der
Region), oder das andere Haus erreicht keinen Repeater. Ein Gerät am USB-Kabel (Laptop) oder mit
dem Handy verbunden reicht, um das auseinanderzuhalten.

### Aufzeichnung

Die Aufzeichnung beantwortet beide Fragen auf einmal – „Erreiche ich einen Repeater?“ und
„Erreiche ich die anderen Häuser direkt?“ – und braucht dabei keinen PC. Man stellt das Gerät
dorthin, wo man es prüfen will (Dach, Fenster, Estrich), startet sie und liest sie später aus.

- **Starten:** Menü → *Mehr ...* → *Aufzeichnung 60 Min.* (oder `/aufzeichnung start`). Es piept,
  unten auf dem Display steht `Aufz 59:58  P0  E0`: Restzeit, gehörte Pakete, Echos.
- **Ablauf:** Alle fünf Minuten geht ein kleines Testpaket hinaus, abwechselnd **mit** und **ohne**
  Region. Sendet ein Repeater es weiter, hört das Gerät es ein zweites Mal: ein **Echo**. Kommt
  ein Testpaket mit Region zurück, ist die Region richtig, und alle weiteren gehen mit Region
  hinaus. Jede Minute fragt das Gerät ausserdem die anderen Häuser, wer es **direkt** hört (diese
  Frage reicht kein Repeater weiter). Dazu kommt jedes gehörte Paket mit Region, Weg und Signal, die
  Namen der Stationen aus ihren Bekanntmachungen und alle 10 Minuten ein Zwischenstand
  (`/status` und `/diagnose`).
- **Ende:** nach 60 Minuten von selbst, mit einem Ton. Vorher: Menü → *Mehr ...* → *Aufzeichnung
  beenden*, oder `/aufzeichnung stop`. Das Gerät bleibt die ganze Zeit normal benutzbar.
  Ein Stromausfall beendet die Aufzeichnung; was bis wenige Sekunden davor geschrieben war, bleibt.
- **Auslesen:** Gerät per USB anschliessen, dann
  `python3 firmware/tools/bfcmd.py /dev/ttyUSB0 --fetch` (die neueste) oder `--fetch alle`.
  Die Dateien liegen danach in `logs/`. Im Terminalprogramm geht es mit `/aufzeichnung liste` und
  `/aufzeichnung lesen [Nr]`. Das Gerät behält die letzten 5 Aufzeichnungen (bei sehr vollen
  Dateien weniger); `/aufzeichnung löschen` löscht alle.

So sieht eine Aufzeichnung aus (Zeit = Minuten:Sekunden seit dem Start):

```
[00:00] == Buschfunk-Aufzeichnung 7, Gerät Eigenhaus, Firmware 1.2.0, Start 2026-12-12 14:02:10 UTC ==
[00:00] -- Region: ch
[00:01] Funk >> Kanaldaten, Region ch, 21 Byte
[00:02] Funk << ECHO: eigenes Paket nach 1.2 s von [c2] weitergesendet, 1 Station(en) [c2], -98 dBm, SNR 6.0
[00:14] Funk << Advert, Flut, ohne Region, 2 Station(en) [4e c2], -108 dBm, SNR -6.5
[00:14] Funk -- Advert: [c2a17f] Musterdorf-Nord
[00:31] Funk >> Kanaldaten, direkt, ohne Region, 21 Byte
[01:30] -- Ping #1: Elternhaus ✓ SNR 4.5, Bruderhaus ✗
[05:00] -- Echo-Test #1 mit Region: 1 Echo(s), erstes nach 1.2 s von [c2], 1 Station(en), -98 dBm, SNR 6.0
[10:00] == Zwischenstand (2026-12-12 14:12:10 UTC) ==
...
[60:00] -- Echo-Test beendet: 11 von 12 Runden mit Echo (alle mit Region), 412 fremde Pakete gehört
[60:00] -- Einschätzung: Repeater senden unsere Pakete weiter. ...
[60:00] -- Ping direkt beendet: 59 Runden, Elternhaus 57/59 (97 %), Bruderhaus 3/59 (5 %)
[60:00] == Ende (2026-12-12 15:02:10 UTC) ==
...
[60:00] --   Echo-Test weitergesendet von Musterdorf-N  11x  +6
[60:00] == Aufzeichnung beendet: nach 60 Minuten ==
```

Die Uhrzeit steht nur da, wenn die Uhr gestellt ist (über die Bedienseite oder von einem anderen
Haus übernommen). Die **Einschätzung** am Ende sagt in einem Satz, was zu tun ist:

| Einschätzung | Bedeutung und nächster Schritt |
|---|---|
| „Repeater senden unsere Pakete weiter …“ | Mindestens drei von vier Testpaketen kommen zurück. Kommt eine Nachricht trotzdem nicht an, liegt es am anderen Haus: dort eine Aufzeichnung machen. |
| „Nur ein Teil kommt an …“ | Gerät höher oder ans Fenster, Antenne prüfen. Nachrichten werden ohnehin bis zu viermal gesendet. |
| „Nur ohne Region Echo …“ | Die Repeater hier kennen unsere Region nicht. In den Paketzeilen nachsehen, welche Region sie tragen, und diese auf **allen** Geräten einstellen. |
| „Wir hören das Netz, aber kein Repeater sendet uns weiter …“ | Höher stellen, Antenne prüfen; der Repeater ist vielleicht zu weit weg. |
| „Seit dem Start kein fremdes Paket gehört …“ | Antenne, Funkprofil und Standort prüfen, der Reihe nach wie in [Wenn das Gerät gar nichts hört](#wenn-das-gerät-gar-nichts-hört). Funkt das Netz in der Gegend auf einem anderen Profil, alle Geräte per `/funk` umstellen. |

Die anderen Buschfunk-Geräte beantworten das Testpaket nicht: Ein Echo stammt immer von einem
Repeater, nie vom Haus nebenan. Die Aufzeichnung sendet in der Stunde 12 Testpakete, und jeder
Repeater im Netz sendet sie noch einmal. Deshalb nie mehrere Aufzeichnungen gleichzeitig oder
nacheinander laufen lassen (siehe [Rücksicht und Regeln](#rücksicht-und-regeln)).

### Mit Laptop oder Handy

Am Laptop sieht man dasselbe sofort: `/diagnose` zeigt gehörte Häuser, direkt gehörte Stationen
und Regionen, `/echotest` schickt 10 Testpakete im Abstand von 30 Sekunden, meldet jede Runde als
Zeile und endet nach 5 Minuten von selbst mit einer Einschätzung (vorher beenden: `/echotest aus`).
Vor einem zweiten Test ein paar Minuten warten.

**1. Hört das Gerät das Netz?** `/status` → „Gehört: … Pakete insgesamt“ muss steigen, auch wenn
die eigenen Geräte schweigen. Bleibt die Zahl stehen: Funkparameter oder Standort.

**2. Funkprotokoll einschalten:** `/log an`. Jetzt erscheint jedes gehörte Paket, zum Beispiel

```
Funk << Advert, Flut, ohne Region, 3 Station(en) [4e 91 c2], -108 dBm, SNR -6.5
Funk << Kanaltext, Flut, Region ch, direkt gehört, -95 dBm, SNR 3.0
Funk << Kanaltext, Flut, fremde Region at-vbg, 1 Station(en) [c2], -101 dBm, SNR 1.5
Funk << Kanaltext, Flut, fremde Region (3fa2), 1 Station(en) [c2], -101 dBm, SNR 1.5
```

Daran sieht man, welche Regionen die Pakete der Nachbarschaft tragen: Steht oft „Region ch“, ist
`ch` richtig. Bekannte fremde Regionen (Schweiz, Österreich, Nachbarländer) stehen mit Namen da;
eine Zahl in Klammern heisst „unbekannt“.

**3. Trägt ein Repeater unsere Pakete?** `/test` senden und das Protokoll ansehen:

```
Funk >> Kanaldaten, Region ch, 31 Byte
Funk << ECHO: eigenes Paket nach 2.3 s von [c2] weitergesendet, 1 Station(en) [c2], -99 dBm, SNR 2.0
```

Ein **ECHO** heisst: Station `c2` hat unser Paket gehört und weitergesendet – der Hinweg ins Netz
steht. Die Kennungen der eigenen Geräte zeigt `/status` („eigene Kennung“); ist das Echo von dort,
war es ein Familiengerät, kein Repeater. `/status` zählt die Echos auch ohne Protokoll.

| Beobachtung nach `/test` | Bedeutung und nächster Schritt |
|---|---|
| Kein Echo, aber „Gehört“ steigt | Repeater hören uns nicht oder reichen nicht weiter. Welche Region tragen die fremden Pakete? Passt die Region, liegt es am Standort (höher, ans Fenster) oder an der Antenne. |
| Echo kommt, aber keine Antwort vom anderen Haus | Der Hinweg steht. Beim anderen Haus genauso prüfen: hört es das Netz, und hat es dieselbe Region? |
| Echo und Antwort kommen, aber erst nach einer Minute | Viele Stationen; der Reichweitentest wartet 90 Sekunden. |

Wichtig: Die Region muss auf **allen** Buschfunk-Geräten gleich sein. Danach `/log aus` (oder
Neustart). Das Protokoll sendet selbst nichts, es zeigt nur an.

### Wenn das Gerät gar nichts hört

Meldet die Aufzeichnung „Seit dem Start kein fremdes Paket gehört“, oder bleibt „Gehört“ in
`/status` über eine halbe Stunde bei 0, dann kommt am Gerät kein einziges fremdes Paket an. Die
eigenen Geräte hören sich trotzdem, denn über ein paar Meter reicht fast alles. Der Reihe nach
prüfen:

1. **Firmware.** Stände vor 1.2.0 störten den eigenen Empfang: aktuelle Firmware aufspielen.
   Danach zeigt `/diagnose` in der Zeile **Rauschen** auf dem Heltec V2 etwa −113 dBm. Steht dort
   dauerhaft deutlich mehr (z. B. −107), stört etwas in der Nähe (Netzteil, Rechner, Bildschirm):
   Gerät an eine Powerbank hängen und woanders hinstellen.
2. **Frequenzband des Boards.** Den Heltec V2 gibt es für **433 MHz** und für **868/915 MHz**.
   Auf der Rückseite des Boards steht „433“ oder „868-915“. Ein 433-MHz-Board sendet und hört auf
   869 MHz nur sehr schwach: Über den Tisch geht es, über Kilometer nicht. Die Antenne muss
   ebenfalls für 868 MHz sein.
3. **Antenne.** Der kleine Stecker am Board (U.FL) muss spürbar eingerastet sein, die Antenne am
   anderen Ende des Kabels festgeschraubt. Ohne Antenne hört das Board fast nichts. Hört ein
   Gerät viel weniger als das daneben, die Antennen tauschen: Wandert der Fehler mit, ist es die
   Antenne oder ihr Kabel.
4. **Standort.** Am Schreibtisch im Innern des Hauses ist die Reichweite oft null. Gerät an einer
   Powerbank ans Fenster im obersten Stock oder nach draussen stellen und die Aufzeichnung
   wiederholen.
5. **Gibt es ein Netz in Reichweite?** Auf der [Netzkarte von meshcore.ch](https://www.meshcore.ch/map/)
   nachsehen, ob in wenigen Kilometern Umkreis ein Repeater steht – mit Sichtverbindung. Auf den
   Repeater tippen: Bei *Radio params* muss **869,618 MHz, SF 8, CR 8** stehen (Profil
   *EU/UK (Narrow)*), und *Updated* sollte höchstens einen Tag zurückliegen. Steht er hinter einem
   Hügel, reicht das schmale Profil oft schon über wenige Kilometer nicht mehr.
6. **Nah am Repeater testen.** Das deutlichste Zeichen: Gerät an eine Powerbank hängen, so nah
   an den Repeater fahren, dass man seinen Standort sieht (1–2 km), und dort die Aufzeichnung
   starten. Hört das Gerät dort Pakete, sind Board und Buschfunk in Ordnung, und es fehlt nur die
   Funkverbindung zuhause. Hört es auch dort nichts, liegt es am Board oder am Buschfunk.
7. **Kaputte Pakete.** `/diagnose` zeigt „Fehlerhaft empfangen (Prüfsumme falsch)“. Steigt diese
   Zahl, während „Gehört“ bei 0 bleibt, kommt Funk an, aber das Gerät kann ihn nicht lesen –
   beim Heltec V2 meist, weil seine Frequenz zu weit daneben liegt: weiter mit dem
   [Frequenzabgleich](#frequenzabgleich). Erst wenn der nichts ändert, weiter mit Punkt 8.
8. **Gegenprobe mit der offiziellen MeshCore-Firmware**, siehe nächster Abschnitt. Hört auch die
   offizielle Firmware niemanden, liegt es an Board, Antenne oder Standort, nicht am Buschfunk.

### Gegenprobe mit der offiziellen MeshCore-Firmware

Dauert rund eine Stunde. Danach ist klar, ob am Standort ein MeshCore-Netz ankommt – und ob der
Buschfunk schlechter hört als die offizielle Firmware auf demselben Board. Der Buschfunk wird
dabei überschrieben und am Ende wieder aufgespielt.

**Vorher:** Aufzeichnungen vom Gerät holen (`bfcmd.py PORT --fetch alle`), sie gehen sonst
verloren. Am Buschfunk `/diagnose` eingeben und die Zeilen „Gehört“ und „Rauschen“ notieren.

**Man braucht:** den PC mit Chrome oder Edge (andere Browser können nicht über USB flashen), das
USB-Kabel, ein Handy mit der App **MeshCore** (Android und iPhone). Ohne Handy geht es auch am PC,
siehe Schritt 2. Die Bezeichnungen im Flasher und in der App können leicht anders lauten als hier.

**1. Offizielle Firmware aufspielen**

1. Ein Board per USB anschliessen. Ein offenes Programm, das die Schnittstelle benutzt (z. B.
   `pio device monitor`), vorher schliessen.
2. In Chrome [flasher.meshcore.co.uk](https://flasher.meshcore.co.uk) öffnen.
3. Als Gerät den **Heltec V2** wählen, als Firmware **Companion** mit **Bluetooth** (fürs Handy)
   oder mit **USB** (für den PC).
4. **Gerät vorher löschen** (Erase) ankreuzen. Auf *Flash* klicken und die Schnittstelle wählen
   (unter Linux `ttyUSB0`, „CP2102“).
5. Warten, bis der Flasher fertig meldet. Das Board startet neu und zeigt die MeshCore-Anzeige.

**2. Verbinden und Funkprofil einstellen**

1. *Handy:* MeshCore-App öffnen, nach Geräten suchen, das Board wählen. Die PIN steht auf dem
   Display des Boards. *PC (USB-Firmware):* in Chrome `https://app.meshcore.nz` öffnen und über
   USB verbinden.
2. In den Einstellungen unter **Funk / Radio** das Profil **EU/UK (Narrow)** wählen oder von Hand
   eintragen: **869,618 MHz · 62,5 kHz · SF 8 · CR 8**. Speichern.

**3. Zuhören und testen** – das Board an denselben Platz stellen wie vorher (an einer Powerbank,
falls das Handy verbunden ist).

1. 30 Minuten warten. Erscheinen in der Kontaktliste Stationen, oder kommen im Kanal *Public*
   Nachrichten anderer an? Repeater melden sich oft nur alle paar Stunden; eine leere Kontaktliste
   allein beweist deshalb noch nichts.
2. Im Kanal **Public** **eine** kurze Nachricht senden, z. B. „Test“. Das sehen alle im Netz, also
   kurz halten und nicht wiederholen. Unter der eigenen Nachricht zeigt die App nach einigen
   Sekunden, wie oft sie von Repeatern **wiederholt gehört** wurde. Das ist dasselbe wie das Echo
   im Buschfunk.

| Ergebnis | Bedeutung |
|---|---|
| MeshCore hört Stationen, der Buschfunk hörte am selben Platz keine | Der Buschfunk macht etwas falsch. Notieren, was erscheint (Name der Station, Signal), und zusammen mit den Zeilen aus `/diagnose` melden. |
| MeshCore hört Stationen, aber die eigene Nachricht wird nicht wiederholt | Der Repeater erreicht uns, wir erreichen ihn nicht. Das liegt an Antenne, Standort oder Frequenz (siehe [Frequenzabgleich](#frequenzabgleich)), nicht am Buschfunk. Höher stellen, bessere Antenne, oder ein eigener Repeater (siehe unten). |
| Nichts gehört, keine Wiederholung | Es liegt nicht am Buschfunk. Dasselbe mit dem zweiten Board wiederholen (ist eines defekt?), bei der Community von meshcore.ch nach dem nächsten Repeater fragen, oder einen eigenen Repeater aufstellen (siehe unten). |

**4. Buschfunk wieder aufspielen** – wie in [LINUX.md](LINUX.md#6-flashen), vorher einmal
vollständig löschen (die richtige Variante wählen, also `house1`, `house2` oder `house3`):

```bash
pio run -d firmware -e house1 -t erase
```

```bash
pio run -d firmware -e house1 -t upload
```

Das Löschen ist nötig, weil MeshCore den Datenbereich des Boards anders benutzt als der Buschfunk.
Danach gelten wieder die Werte aus `household.h`. Was am Gerät oder per Befehl umgestellt war, ist
zurückgesetzt, der Verlauf ist leer, die Tastatur muss neu gekoppelt werden, und die eigene
Kennung des Geräts ist neu.

### Frequenzabgleich

**Worum es geht.** Der Quarz des Heltec V2 ist ungenau: Drei gemessene Geräte lagen 18 bis 20 kHz
zu tief. Bei 62,5 kHz Bandbreite verträgt der Empfang nur etwa ±15 kHz. Repeater liegen genau auf
869,618 MHz und hören solche Geräte deshalb nicht.

**Woran man es erkennt.**
- Die eigenen Buschfunk-Geräte hören sich gut (sie liegen ungefähr gleich daneben), aber kein
  fremdes Gerät: „Gehört“ in `/diagnose` zählt nur eigene Pakete.
- „Fehlerhaft empfangen (Prüfsumme falsch)“ steigt langsam an: Das sind die Pakete der Repeater,
  die zwar ankommen, aber nicht gelesen werden können.
- Ein Gerät mit genauem Oszillator (oder ein anderes Board) am selben Platz hört das Netz.

**Messen ohne Senden.** Das Gerät stellt man für die Messung stufenweise auf eine leicht andere
Frequenz und hört nur zu. Dabei geht **kein einziges Paket** ins Netz; Quelle sind die Pakete, die
die Repeater ohnehin weiterleiten. Je Stufe wartet man, bis einige Pakete angekommen oder
gescheitert sind (mindestens 4, höchstens 20 Minuten; nachts ist wenig Verkehr).

1. **Grob:** 0, ±5, ±10, ±15, ±20, ±25, ±30 kHz neben 869,618 MHz. Wo Pakete ankommen (und keine
   kaputten mehr), liegt das Fenster. **Abkürzung:** Sobald eine Stufe Pakete
   hört, nennt `/diagnose` die Abweichung und einen Vorschlag für die Korrektur. Die Schritte 2
   und 3 sind dann nur noch eine Gegenprobe.
2. **Fein:** an beiden Rändern des Fensters in Schritten von 1 kHz weiter, bis nichts mehr ankommt.
   Innerhalb des Fensters sehen alle Stufen gleich aus; genau wird die Messung erst über die
   Ränder.
3. **Mitte:** Korrektur = Mitte zwischen dem tiefsten und dem höchsten Wert, bei dem noch
   Pakete ankamen. In der Mitte bleibt nach beiden Seiten Reserve für Temperaturschwankungen.
4. **Eintragen:** `/korrektur <kHz>` am Gerät (z. B. `/korrektur +10.5`) oder dauerhaft in
   `household.h` (`BF_FREQ_CORRECTION_KHZ_1` … `_3`, je Gerät). Die Netzfrequenz bleibt
   869,618 MHz; das Gerät stimmt sich nur um die Korrektur anders ab. `/funk standard` lässt die
   Korrektur stehen.
5. **Prüfen:** `/diagnose` zeigt die **Frequenzabweichung** der zuletzt
   gehörten Pakete. Liegt sie nach der Korrektur nahe 0 (innerhalb ±2 kHz), stimmt es. Weicht sie
   weiter ab, schlägt `/diagnose` eine bessere Korrektur vor. Danach **ein** Reichweitentest
   (`/test`) – nicht mehr: Kommt ein Echo vom Repeater, erreicht das Gerät auch in Senderichtung
   das Netz.

Die Messung übernimmt `firmware/tools/freqscan.py` (nur Python-Standard): Es stellt das Gerät
Stufe für Stufe um, zählt gehörte und kaputte Pakete und stellt am Ende `/funk standard` wieder
her. Beispiel für das Feinraster an beiden Rändern:

```bash
python3 firmware/tools/freqscan.py /dev/ttyUSB0 Eigenhaus 0,5,10,15,20,25,30
python3 firmware/tools/freqscan.py /dev/ttyUSB0 Eigenhaus 4,3,2,33,34,35,36
```

Beispiel: Kommen Pakete von +5 bis +35 kHz an, ist die Korrektur +20 kHz; danach zeigte
`/diagnose` noch +0,1 kHz Abweichung.

Alle Geräte müssen dabei auf **denselben** Repeater hören. Der Gerätename im Aufruf schützt davor,
das falsche Board umzustellen: Alle V2 melden am USB dieselbe Seriennummer.

## Wenn es kein Netz gibt: eigener Repeater

Ein viertes Board (rund 25 €) an einem hohen Punkt zwischen den Häusern löst das Problem oft
vollständig – am besten mit Akku und kleinem Solarmodul, dann läuft es auch bei Stromausfall.

1. Board mit der **MeshCore-Repeater-Firmware** flashen. Am einfachsten mit der Variante aus
   diesem Projekt: `pio run -d firmware -e repeater_v2 -t upload` (siehe
   [AUFBAU.md](AUFBAU.md#repeater)). Sie ist der unveränderte MeshCore-Repeater, bringt aber
   Funkprofil und Region `ch` schon mit; Name und Passwort kommen aus `household.h`.
   Alternativ im Chrome-Browser `flasher.meshcore.co.uk` öffnen, das Board wählen (auch
   „Heltec V2“ wird angeboten), dann „Repeater“.
2. Bei der Alternative die Schweizer Einstellungen von [meshcore.ch](https://www.meshcore.ch/settings/)
   von Hand übernehmen: Funkprofil wie oben **und die Region `ch`**. Ohne eingerichtete Region
   leitet der Repeater die Buschfunk-Pakete nicht weiter.
3. Hoch und frei aufstellen, mit Sicht zu beiden Häusern: Dachboden, Giebel, Hügel. Auf fremdem
   Grund nur mit Erlaubnis des Eigentümers. Den Standort findet man mit dem
   [Meshtastic Site Planner](https://site.meshtastic.org) (Geländeprofil gilt für MeshCore genauso).

Der Repeater kennt das Kanal-Passwort nicht und braucht es auch nicht. Er hilft nebenbei allen
anderen MeshCore-Nutzern in der Gegend – so wächst das Community-Netz.

**Draussen mit Solar:** Laut dem Forum [community.meshcore.ch](https://community.meshcore.ch)
braucht ein Heltec-Board dafür zu viel Strom. Üblich sind sparsame fertige Geräte wie der
**SenseCAP Solar Node P1** mit der MeshCore-Repeater-Firmware.

Übrigens reichen die drei Buschfunk-Geräte ihre eigenen Nachrichten auch **gegenseitig** weiter.
Steht das Elternhaus zwischen den beiden anderen, erreichen sich Eigenhaus und Bruderhaus über
das Elternhaus, auch ohne fremden Repeater.

## Was das Community-Netz kann – und was nicht

- Die Repeater gehören Privatleuten. Niemand garantiert, dass sie laufen. Viele hängen an Solar
  und Akku und überstehen einen Stromausfall, manche stehen aber auf einem Schreibtisch am Netzteil.
- Wenn es darauf ankommt, zählt deshalb in dieser Reihenfolge:
  **direkte Funkverbindung** → **eigener Repeater mit Akku** → **Community-Netz**.
- Einmal im Monat der Reichweitentest zeigt, ob der Weg noch steht.

## Rücksicht und Regeln

Der Buschfunk sendet im Frequenzbereich 869,4–869,65 MHz. Der ist in der Schweiz wie in der EU
**konzessions- und gebührenfrei** nutzbar (Funkanlagen kleiner Reichweite), mit zwei Auflagen,
die die Firmware einhält:

| Auflage | Umsetzung |
|---|---|
| höchstens 500 mW Strahlungsleistung (27 dBm ERP) | Der Heltec V2 sendet mit höchstens 20 dBm (100 mW). Mit einer Antenne von 3–6 dBi bleibt das im erlaubten Rahmen. Keine Richtantenne mit hohem Gewinn anschliessen. |
| höchstens 10 % Sendezeit | Die Firmware legt nach jedem Senden eine Pause von der neunfachen Sendedauer ein. |

Verschlüsselung ist auf diesen Frequenzen erlaubt (anders als im Amateurfunk).

Damit das Netz für alle brauchbar bleibt:

- **Kurz schreiben.** Eine kurze Nachricht belegt den Kanal etwa eine halbe Sekunde, eine mit
  140 Zeichen gut anderthalb – und jeder Repeater auf dem Weg sendet sie noch einmal.
- **Tests sparsam.** Jedes Testpaket von `/echotest` und Aufzeichnung läuft durchs ganze Netz.
  Beides nur einzeln und gezielt starten: Betreiber sperren Kanäle, die in festem Takt senden –
  dann kämen auch die echten Nachrichten nicht mehr durch. Gesperrt wird nach der
  **Kanalkennung**, den ersten zwei Zeichen des Kanal-Prüfcodes (`/status`). Steht sie auf einer
  Sperrliste, hilft nur das Gespräch mit dem Betreiber oder ein neuer Kanalschlüssel auf allen
  Geräten (`/kanal`).
- Der Buschfunk sendet von sich aus **nichts**, solange niemand schreibt oder testet: keine Positionsdaten,
  keine regelmässigen Lebenszeichen, keine Bekanntmachungen im Netz.
- Fremde Pakete reicht der Buschfunk **nicht** weiter. Er ist Nutzer des Netzes, kein Repeater.
  Wer etwas zurückgeben möchte, stellt einen eigenen Repeater auf (siehe oben).

## Mit der MeshCore-App mitlesen und mitschreiben

Die Textnachrichten des Buschfunks sind normale MeshCore-Kanalnachrichten. Wer ein MeshCore-Gerät
mit der Handy-App besitzt, kann den Familienkanal dort eintragen:

1. Am Buschfunk per USB oder Handy `/schluessel` eingeben. Es erscheint der Kanalschlüssel
   (32 Zeichen). **Geheim halten.**
2. In der MeshCore-App einen privaten Kanal mit diesem Schlüssel anlegen.

Solche Teilnehmer sehen alle Nachrichten und können schreiben; am Buschfunk piept es wie gewohnt.
Sie schicken aber keine Empfangs- und Lesebestätigungen – die kennt nur der Buschfunk.

**Meshtastic** ist ein anderes Funksystem und mit dem Buschfunk nicht kompatibel. Warum die Wahl
auf MeshCore fiel, steht in [ARCHITEKTUR.md](ARCHITEKTUR.md#meshcore-oder-meshtastic).
