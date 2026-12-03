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
2. Taste lang → *Status anzeigen* → lang, dann mit kurzem Druck auf **Seite 2** blättern.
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

**In der Schweiz nicht auf `aus` stellen.** meshcore.ch lässt die Repeater Pakete *ohne* Region
verwerfen („Flood Denied“ für `*`, Stand Nov. 2026). Ohne Region kommt man dort also gar nicht
weiter. Umgekehrt kennen Repeater im Ausland `ch` meist nicht: In Österreich etwa sind `*`, `at`,
`at-west` und das Bundesland (Vorarlberg: `at-vbg`) üblich ([meshcore.at](https://meshcore.at/en/)).

**Welche Region die Repeater am Standort benutzen,** zeigen das Funkprotokoll (`/log an`) und die
[Aufzeichnung](#aufzeichnung): Bekannte fremde Regionen stehen dort beim Namen („fremde Region
at-vbg“), und `/diagnose` zählt sie („Fremde Regionen: at-vbg 12, ? 2“). Die gewählte Region dann
auf **allen** Geräten einstellen.

Untereinander verstehen sich die Buschfunk-Geräte immer, egal welche Region eingestellt ist – die
Region entscheidet nur darüber, ob **fremde Repeater** weiterleiten.

Technisch: Aus dem Regionsnamen wird ein Schlüssel berechnet, und jedes Paket bekommt eine damit
errechnete Kennung („Transport-Code“). Der Inhalt bleibt unabhängig davon mit dem Kanal-Passwort
verschlüsselt.

## Schritt 4: Testen

In jedem Haus: Taste lang → *Reichweitentest* → lang.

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

- **Starten:** Taste lang → *Aufzeichnung 60 Min.* → lang (oder `/aufzeichnung start`). Es piept,
  unten auf dem Display steht `Aufz 59:58  P0  E0`: Restzeit, gehörte Pakete, Echos.
- **Ablauf:** Jede Minute geht ein kleines Testpaket hinaus, abwechselnd **mit** und **ohne**
  Region. Sendet ein Repeater es weiter, hört das Gerät es ein zweites Mal: ein **Echo**. Eine
  halbe Minute danach fragt das Gerät die anderen Häuser, wer es **direkt** hört (diese Frage
  reicht kein Repeater weiter). Dazu kommt jedes gehörte Paket mit Region, Weg und Signal, die
  Namen der Stationen aus ihren Bekanntmachungen und alle 10 Minuten ein Zwischenstand
  (`/status` und `/diagnose`).
- **Ende:** nach 60 Minuten von selbst, mit einem Ton. Vorher: Taste lang → *Aufzeichnung
  beenden* → lang, oder `/aufzeichnung stop`. Das Gerät bleibt die ganze Zeit normal benutzbar.
  Ein Stromausfall beendet die Aufzeichnung; was bis wenige Sekunden davor geschrieben war, bleibt.
- **Auslesen:** Gerät per USB anschliessen, dann
  `python3 firmware/tools/bfcmd.py /dev/ttyUSB0 --fetch` (die neueste) oder `--fetch alle`.
  Die Dateien liegen danach in `logs/`. Im Terminalprogramm geht es mit `/aufzeichnung liste` und
  `/aufzeichnung lesen [Nr]`. Das Gerät behält die letzten 5 Aufzeichnungen (bei sehr vollen
  Dateien weniger); `/aufzeichnung löschen` löscht alle.

So sieht eine Aufzeichnung aus (Zeit = Minuten:Sekunden seit dem Start):

```
[00:00] == Buschfunk-Aufzeichnung 7, Gerät Eigenhaus, Firmware 1.1.0, Start 2026-11-28 14:02:10 UTC ==
[00:00] -- Region: ch
[00:01] Funk >> Kanaldaten, Region ch, 21 Byte
[00:02] Funk << ECHO: eigenes Paket nach 1.2 s von [c2] weitergesendet, 1 Station(en) [c2], -98 dBm, SNR 6.0
[00:14] Funk << Advert, Flut, ohne Region, 2 Station(en) [4e c2], -108 dBm, SNR -6.5
[00:14] Funk -- Advert: [c2a17f] Winterthur-Nord
[00:31] Funk >> Kanaldaten, direkt, ohne Region, 21 Byte
[01:00] -- Echo-Test #1 mit Region: 1 Echo(s), erstes nach 1.2 s von [c2], 1 Station(en), -98 dBm, SNR 6.0
[01:00] -- Ping #1: Elternhaus ✓ SNR 4.5, Bruderhaus ✗
[10:00] == Zwischenstand (2026-11-28 14:12:10 UTC) ==
...
[60:00] -- Echo-Test beendet: 52 von 60 Runden mit Echo (mit Region 26/30, ohne 26/30), 412 fremde Pakete gehört
[60:00] -- Einschätzung: Repeater senden unsere Pakete weiter. ...
[60:00] -- Ping direkt beendet: 59 Runden, Elternhaus 57/59 (97 %), Bruderhaus 3/59 (5 %)
[60:00] == Ende (2026-11-28 15:02:10 UTC) ==
...
[60:00] --   Echo-Test weitergesendet von Winterthur-N  52x  +6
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
| „Seit dem Start kein fremdes Paket gehört …“ | Antenne, Funkprofil und Standort prüfen. Funkt das Netz in der Gegend auf einem anderen Profil, alle Geräte per `/funk` umstellen. |

Die anderen Buschfunk-Geräte beantworten das Testpaket nicht und senden es nicht weiter. Ein Echo
stammt also immer von einem Repeater oder einem anderen MeshCore-Gerät, nie vom Elternhaus nebenan.
Das Testpaket ist rund 40 Byte gross und belegt den Funk etwa eine halbe Sekunde. Die Aufzeichnung
sendet rund 120 Pakete in der Stunde; jeder Repeater sendet die Testpakete noch einmal. Deshalb
nicht mehrere Aufzeichnungen gleichzeitig und nicht dauernd laufen lassen.

### Mit Laptop oder Handy

Am Laptop sieht man dasselbe sofort: `/diagnose` zeigt gehörte Häuser, direkt gehörte Stationen
und Regionen, `/echotest` schickt alle 30 Sekunden ein Testpaket (beenden: `/echotest aus`, endet
nach 60 Minuten von selbst) und meldet jede Runde als Zeile.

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

Übrigens reichen die drei Buschfunk-Geräte ihre eigenen Nachrichten auch **gegenseitig** weiter.
Steht das Elternhaus zwischen den beiden anderen, erreichen sich Eigenhaus und Bruderhaus über
das Elternhaus, auch ohne fremden Repeater.

## Was das Community-Netz kann – und was nicht

**Ehrlich eingeordnet:**

- Die Repeater gehören Privatleuten. Niemand garantiert, dass sie laufen. Viele hängen an Solar
  und Akku und überstehen einen Stromausfall, manche stehen aber auf einem Schreibtisch am Netzteil.
- Für den Ernstfall zählt deshalb in dieser Reihenfolge:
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
- **Tests sparsam.** Reichweitentest und Aufzeichnung sind für die Einrichtung, den Monatstest und
  die Fehlersuche gedacht. Die Aufzeichnung sendet höchstens ein Paket pro halbe Minute und endet
  nach 60 Minuten von selbst; ihre Frage an die Häuser reicht kein Repeater weiter.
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
