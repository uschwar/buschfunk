# Gehäuse aus Holz (CNC-Fräse)

Ein kleines Tischgehäuse für den Buschfunk: **81 × 50 × 30 mm**, es passt in eine Hand. Die
Seiten sind so belegt:

- **oben** das Display, zwei Tasten und die Antenne (senkrecht nach oben);
- **vorne** die Schalllöcher für den Summer;
- **links** die Öffnung für das USB-Kabel;
- **rechts** der Ein/Aus-Schalter für den Akku;
- runde Kanten und Ecken.

Das Gehäuse ist ein **gefrästes Oberteil** aus einem Holzblock. Unten schliesst ein **Deckel aus
3,5-mm-Sperrholz** mit 3 kleinen Schrauben. Alles wird von unten eingebaut.

![Fertiges Gehäuse aus Fichte mit eingebautem Gerät](img/geraet.jpg)

![Gehäuse von vier Seiten, von unten leer und eingebaut, Block mit fertiger Aussenseite und Deckel, Nest](../enclosure/out/preview.png)

**Stand:** Drei Gehäuse sind so gebaut, das Foto zeigt eines davon. Schalter, USB-Anschluss und
Summer passen. Danach wurden Display-Fenster und Tasten je 1 mm versetzt – **an der neuen Stelle
ist noch keines gefräst.**

Die Masse des Boards stammen aus dem Heltec-Datenblatt, Tasten, Schalter, Summer und Akku sind
am Teil gemessen. Für andere Teile zuerst nachmessen (siehe
[Vor dem Fräsen nachmessen](#vor-dem-fräsen-nachmessen)).

## Form und Masse

![Masszeichnung: von oben, innen, Schnitt, von vorne, von rechts, von links](../enclosure/out/drawing.png)

**So klein wie möglich.** Das Gehäuse hat zwei Stockwerke: unten der Akku auf dem Deckel,
darüber das Board mit dem Display an der Decke.

**Eine Zahlenreihe für alle sichtbaren Masse.** In der Reihe **5 · 7 · 12 · 19 · 31 · 50 · 81**
ist jede Zahl die Summe der zwei davor. Zwei Nachbarn stehen dadurch im goldenen Schnitt
(81 : 50 = 1,62). Drei Masse weichen bewusst um 1 mm davon ab: Höhe 30 statt 31, Tasten 11 statt
12 mm von der Vorderkante, und das Display-Fenster sitzt dort, wo das Display leuchtet (Rahmen
bis x 51 statt 50).

| Mass | Wo |
|---|---|
| 81 × 50 × 30 | Länge, Tiefe, Höhe |
| 50 \| 31 | Teilung der Oberseite: links ein Quadrat 50 × 50 für das Display, rechts ein Streifen von 31 mm für Tasten und Antenne. Auf der Teilungslinie liegt die Taste „Menü“. |
| 19 | Abstand der beiden Tasten (gleich wie auf einer Computertastatur) |
| 12 | Abstand der Antenne zu den Kanten, der Taste „OK“ zur rechten Kante, der Schalllöcher zur Oberseite; Abstand der Füsse zu den Kanten |
| 31 | Abstand der Schalllöcher von der linken Kante |

Der Rahmen um das Display misst 30 × 18 mm (5 : 3). Die Ecken sind mit 6,5 mm gerundet, die
oberen Kanten mit 4 mm – auch das ist das Verhältnis 1,62.

**Die Lage des Displays** lässt sich nicht frei wählen: Das Board liegt an der linken Wand (USB)
und an der Rückwand. Daraus ergibt sich, wo das Fenster sitzt.

## Für die rechte Hand

- **Die Tasten liegen vorne rechts**, nebeneinander. Die Hand kommt von vorne rechts und verdeckt
  das Display nicht.
- **„OK“ ist die äussere Taste**, ganz rechts – die Taste, die man am meisten braucht
  (gelesen, senden). „Menü“ liegt links daneben. Das entspricht der gewohnten Reihenfolge
  „Menü – OK“ von links nach rechts.
- Im Dunkeln findet man die Tasten ohne hinzusehen: an der vorderen rechten Ecke entlang tasten,
  die erste Taste ist „OK“. „OK“ bekommt die **grüne**, „Menü“ die **rote** Tastenkappe – das
  Display nennt die Tasten `Grün` und `Rot`.
- **Der Schalter sitzt rechts in der Mitte.** Man braucht ihn selten (Einlagern). Der Hebel
  bewegt sich waagrecht: **nach vorne ist EIN, nach hinten ist AUS**.
- **Kabel und Antenne sind aus dem Weg:** Das USB-Kabel geht links weg, die Antenne steht hinten.
- **Der Ton kommt nach vorne**, zur Person hin.
- Die oberen Kanten sind rund, die untere Kante hat eine kleine Fase. Vier **Gummifüsse** halten
  das leichte Gehäuse fest, wenn man eine Taste drückt oder den Schalter umlegt.

## Teile

Die Dateien liegen in `enclosure/out/`, jedes Teil als **STL** (Dreiecke) und als **STEP**
(`.step`, mit echten Bögen und Zylindern – besser für das CAM-Programm). Masse in Millimeter, alle
so, wie das Gerät auf dem Tisch steht: x nach rechts, y nach hinten, z nach oben. Das Skript
vergleicht jede STEP-Datei mit ihrem STL; sie weichen weniger als 0,03 mm voneinander ab.

| Datei | Was |
|---|---|
| `1_body.stl`, `.step` | Das fertige Oberteil 81 × 50 × 30 mm. Wände 4 mm, Decke 3 mm, Falz 3,6 mm tief für den Deckel, Rippe 5 mm dick, 3 Pfosten mit Vorbohrung. Oben: Display-Fenster mit Fase, 2 Tastenlöcher Ø 7,0 mm, Antennenloch. Vorne 19 Schalllöcher, links USB-Öffnung, rechts Schalterloch. |
| `1_body_outside.stl`, `.step` | Der **volle Block nur mit der Aussenseite** (Schritte 1 und 2): Aussenform und alle Öffnungen, aber kein Innenraum. Jede Öffnung ist 1 mm tiefer als das Holz, durch das sie geht: oben 4 mm (Decke 3 mm), in den Seiten 5 mm (Wand 4 mm). So bricht sie sauber durch, wenn später innen ausgefräst wird. |
| `1_body_inside.stl`, `.step` | Dasselbe Oberteil **nur mit dem Innenraum** (Schritt 3): Aussenform, Falz, beide Stockwerke, Pfosten mit Vorbohrung – aber ohne Fenster, Tasten- und Antennenloch und ohne die Öffnungen in den Seiten. |
| `2_lid.stl`, `.step` | Deckel 74,6 × 43,6 × 3,5 mm mit 3 Schraubenlöchern |
| `3_nest.stl`, `.step` | **Nest** für Schritt 3: Klotz 100 × 58 × 37 mm mit einer Tasche 81,2 × 50,2 mm, 30 mm tief, Ecken Radius 2 mm (enger als die Ecken des Gehäuses, damit der Block für Schritt 2 auch liegend und stehend hineinpasst). Sie nimmt das **ganze Gehäuse kopfüber** auf; seine Unterseite ist bündig mit der Oberseite des Nests. Boden 7 mm, Wände an den Längsseiten 3,9 mm, an den Stirnseiten 9,4 mm. Im Boden **zwei Löcher Ø 8 mm**, um das Gehäuse von unten herauszudrücken (bei x 16 und x 40, y 32,8). Sie liegen unter der Rippe, dort ist die Decke von Holz gestützt. Das Gehäuse liegt **um die Längsachse gedreht** in der Tasche: Seine **Vorderseite liegt hinten** im Nest (y des Gehäuses wird zu 50 − y, x bleibt). So gezeichnet, wie es auf der Fräse liegt (Tasche nach oben): Die Oberseite des Nests ist z = 0, x und y sind die des Gehäuse-Umrisses (0 bis 81, 0 bis 50). |
| `preview.png`, `drawing.png` | die Bilder oben |

**Innen** (Bild „Innen“ in der Masszeichnung):

- **Unten** ist der ganze Innenraum offen, 9,4 mm hoch über dem Deckel: Platz für den Akku
  und die Drähte.
- **Oben** hängt eine 5 mm dicke und 14 mm hohe **Rippe** von der Decke (eine 3 mm dicke
  Rippe ist bei einem Probestück ausgebrochen). Sie rahmt das Board ein und endet 13 mm über
  der Unterseite. Vor der Rippe sitzen Summer und Tasten, rechts vom Board Schalter und
  Antennenbuchse.
- Die zwei schmalen Streifen zwischen der Rippe und den Pfosten davor (je 4,2 mm) sind oben
  **zu**: vorne links und über dem Pfosten in der Mitte (x 56,5 bis 60, bis zum Ende der
  Rippe). Dort bleibt Holz stehen, es verbindet Pfosten und Rippe. Unten sind beide offen.
- Unter der Decke haben die Tasten je eine runde Vertiefung Ø 10 mm über die ganze Höhe des
  oberen Stockwerks (die Taste ist dort 9,5 mm dick).
- **Dünnste Stelle der Rippe:** Die Vertiefung der Taste „Menü“ schneidet 1,3 mm in die Rippe.
  Dort (bei x 50) ist die Rippe nur **3,7 mm** dick statt 5 mm, über ihre ganze Höhe. Eine
  Vertiefung, die nur oben unter der Decke weit ist und darunter enger, lässt sich von unten
  nicht fräsen (Hinterschnitt).
- Der **Deckel** (3,5 mm) liegt in einem Falz, der 3,6 mm tief ist. So steht auch ein etwas zu
  dickes Sperrholz unten nicht vor.
- Der **Schalter** braucht innen 13 × 8 mm und reicht 13 mm in das Gehäuse (gemessen, ohne die
  grosse Scheibe). Das Skript rechnet mit 13 × 13 mm, weil nicht
  feststeht, wie herum er sitzt. Bis zur Rippe bleiben 4 mm Luft, zur Taste „OK“ 3 mm, zur
  Antennenbuchse gut 4 mm.
- **Drei Pfosten** reichen bis zum Deckel und tragen die Schrauben: vorne links in der Ecke,
  vorne zwischen den Tasten, hinten neben dem Board.

## Was man dazu braucht

| Teil | Hinweis |
|---|---|
| Holzblock, mindestens 90 × 58 mm, am Schluss **30 mm dick**, plan. Die Anleitung geht von 90 × 58 × 37 mm aus, plangefräst auf 30 mm. | Fein gewachsenes Hartholz: Nussbaum, Ahorn, Kirsche oder Buche. Eiche ist für die kleinen Schalllöcher zu grobporig. Faser in Längsrichtung. |
| 3,5 mm Sperrholz, etwa 80 × 50 mm | Deckel |
| Ein Holzstück 100 × 58 × 37 mm; dazu Sperrholz als Grundplatte und als Halteplatte, 3 Holzschrauben | Nest; Grundplatte für Schritt 1, Halteplatte für Schritt 3 |
| 2 Einbau-Drucktaster 7 mm (z. B. PBS-110, Mutter M7) | oben; siehe [Zwei Tasten](#zwei-tasten) |
| Kippschalter MTS-102 (Loch 6 mm); innen 13 × 8 mm, 13 mm tief (gemessen, ohne die grosse Scheibe) | rechts; Anschluss siehe [AUFBAU.md](AUFBAU.md#akku-und-einaus-schalter) |
| Passiver Summer, bis Ø 17 mm und 8,5 mm dick | klebt innen an der Frontwand hinter den Schalllöchern; Anschluss siehe [AUFBAU.md](AUFBAU.md#summer-2-drähte) |
| Flacher LiPo mit Schutzschaltung, bis **50 × 34 × 9,5 mm** (längere Akkus passen nicht, auch schmale nicht). Ein 951-mAh-Akku Typ 803132 (32 × 32 × 9 mm) passt. | liegt unter dem Board auf dem Deckel; siehe [AUFBAU.md](AUFBAU.md#akku-und-einaus-schalter) |
| Antennenkabel IPEX (U.FL) → SMA-Buchse zum Einbauen, 10–15 cm | Buchse senkrecht durch die Oberseite |
| Antenne (gerade, ohne Knick) | steht senkrecht – gut für die Reichweite |
| 3 Holzschrauben 2,2 × 8 mm, Linsenkopf | für den Deckel |
| 4 selbstklebende Gummifüsse, Ø 8 mm, 2–3 mm hoch | unter den Deckel, je 12 mm von den Kanten |
| Weicher Schaumstoff, etwa 10 mm dick, 45 × 20 mm | zwischen Akku und Board; drückt das Board an die Decke. Ohne Akku: 20 mm dick. |
| Doppelseitiges Klebeband oder Heisskleber | für den Summer |
| Hartwachsöl oder Möbelöl, Schleifpapier 180 und 240 | Oberfläche |

## Fräsen

Gefräst wird **zuerst aussen, zuletzt innen**: Fenster, Löcher und Aussenform entstehen, solange
der Block noch voll ist. Dann kann keine dünne Wand und keine Rippe ausbrechen. Der Innenraum
kommt zuletzt, das Gehäuse steckt dabei rundum gestützt in einem **Nest**. Die Lage der
Halteschrauben, die Halteplatte und die 0,1 mm Luft im Nest sind Vorschläge des Skripts.

Werkzeuge: Fräser **3,175 mm** (⅛ Zoll; Einstellung `--tool_d`), Fräser oder Bohrer **2 mm**
(Schalllöcher), **Abrundfräser Radius 4 mm**, **V-Fräser 90°** (Fase am Fenster). Der Fräser muss
**mindestens 30 mm** aus der Spannzange ragen (tiefste Tasche 27 mm, Aussenkontur und Tasche des
Nests 30 mm). Alle Innenecken haben den Radius **2 mm** (`--inside_r`) – etwas mehr als der halbe
Fräser (1,59 mm). So kann das CAM jede Ecke wirklich abfahren und muss keine weiter ausrunden.
Das gilt für alle Teile: Innenraum, Fenster, USB-Öffnung und Tasche des Nests. An den vier Ecken
des Boards sind kleine Freibohrungen (Ø 4 mm), damit die eckige Platine hineinpasst. Für einen
anderen Fräser die Dateien mit `--tool_d` und `--inside_r` neu erzeugen.

Das Skript prüft das bei jedem Lauf nach: Es schneidet jedes Teil auf jeder Frästiefe und
schaut, ob ein Fräser von 3,59 mm (also dicker als der echte) überall hinkommt, wo Holz weg
muss. Gebohrt statt gefräst und darum nicht geprüft: Schalllöcher (Ø 2), Vorbohrungen (Ø 1,6),
Schraubenlöcher im Deckel (Ø 2,6). Es prüft auch, dass das Gehäuse in das Nest passt, dass jede
Öffnung der Aussenseite bis in den Innenraum reicht und dass die Halteschrauben nur in Holz
sitzen, das später weggefräst wird.

**Schritt 1 – von oben, Block auf einer Grundplatte.** Eine Grundplatte aus Sperrholz fest auf
den Frästisch spannen. Den Block (90 × 58 × 37 mm) **von unten durch die Grundplatte** mit drei
Schrauben anschrauben, die spätere Oberseite des Gehäuses nach oben. Die Schrauben sitzen im
Holz, das in Schritt 3 weggefräst wird:

| Schraube | ab der vorderen linken Ecke des Gehäuses | ab der vorderen linken Ecke des Blocks 90 × 58 (Gehäuse mittig) |
|---|---|---|
| hinten links (unter dem Board) | x 12 · y 38 | x 16,5 · y 42 |
| vorne (vor der Rippe) | x 33,5 · y 9,5 | x 38 · y 13,5 |
| rechts (neben Schalter) | x 68,5 · y 25 | x 73 · y 29 |

Die Schrauben dürfen **höchstens 20 mm in den Block** reichen. Die Decke beginnt erst bei
27 mm, der Fräser trifft sie von oben also nie. Rund um jede Schraube bleiben mindestens 4 mm
bis zur nächsten Wand, Rippe oder zum nächsten Pfosten (das Skript prüft das).

1. Block auf **30 mm** planfräsen.
2. Display-Fenster 25 × 13 mm, 2 Tastenlöcher Ø 7,0 mm und Antennenloch Ø 6,6 mm, je **4 mm
   tief** (die Decke ist 3 mm dick).
3. Fase 2,5 mm rund um das Fenster (V-Fräser 90°).
4. Aussenkontur mit den runden Ecken (Radius 6,5 mm), 30 mm tief **bis auf die Grundplatte**.
5. Die oberen Kanten rundum mit dem Abrundfräser abrunden.

Haltestege braucht es nicht, die Schrauben halten das Gehäuse. Der äussere Rest des Blocks wird
aber lose, sobald die Kontur durch ist: ihn ebenfalls festschrauben oder ganz wegfräsen (rundum
sind es nur 4 bis 4,5 mm).

**Schritt 2 – seitlich, in den vollen Block, im Nest.** Zuerst das Nest fräsen (siehe
Schritt 3). Den Block in die Tasche stellen oder legen, in eine Ecke schieben und mit Holzkeilen
**verkeilen** – nicht von Hand halten. Für vorne liegt er auf dem Rücken (er ragt 20 mm aus der
Tasche), für links und rechts steht er auf der anderen Stirnseite (er ragt 51 mm heraus). Der
Nullpunkt ist jedes Mal die Ecke der Tasche, in der der Block anliegt.

6. **Vorne** die 19 Schalllöcher Ø 2 mm, je **5 mm tief** (die Wand ist 4 mm dick).
7. **Links** die USB-Öffnung 12 × 8 mm, Ecken Radius 2 mm, 5 mm tief.
8. **Rechts** das Schalterloch Ø 6,2 mm, 5 mm tief.

Die Ecken der Tasche haben den Radius **2 mm** (`--nest_corner_r`), damit der Block liegend und
stehend sauber in der Ecke liegt. **Mit diesem Radius ist noch kein Nest gefräst.** Das Gehäuse
kopfüber (Schritt 3) wird von den geraden Wänden geführt, seine runden Ecken stehen dort frei.

Vorlage für das CAM der Schritte 1 und 2: `1_body_outside`. Exportiert das CAM jede Operation als eigene
Datei, fügt [`enclosure/g-code-merger.html`](../enclosure/g-code-merger.html) (im Browser öffnen) sie mit
Werkzeugwechseln zu einem Programm zusammen.

**Schritt 3 – von unten, im Nest.** Das Nest `3_nest` aus einem Stück 100 × 58 × 37 mm auf dem
Frästisch festschrauben und die Tasche dort fräsen (30 mm tief), dazu die **zwei Löcher Ø 8 mm**
durch den Boden (im Nest bei x 16 · y 32,8 und x 40 · y 32,8, gemessen von der vorderen linken
Ecke der Tasche). Die Löcher gehen durch den 7 mm dicken Boden, also bis 37 mm unter die
Oberseite des Nests: Der Fräser muss dafür 37 mm aus der Spannzange ragen und taucht etwas in die
Unterlage ein – ein Opferbrett unterlegen. Einfacher: die Löcher nur ankörnen (1 mm tief fräsen)
und nach dem Fräsen von Hand bohren. Zum Herausdrücken muss man von unten an die Löcher
kommen: das Nest dafür vom Tisch nehmen.

Das Gehäuse **kopfüber** in die Tasche stecken, **um die Längsachse gedreht**: links bleibt
links, die **Vorderseite** des Gehäuses (Schalllöcher) liegt **hinten** im Nest. Seine Unterseite
ist bündig mit der Oberseite des Nests. Nur in dieser Lage liegen die zwei Löcher unter der
Rippe, wo die Decke von Holz gestützt ist – verkehrt herum läge eines unter dem Fenster und
das andere am Antennenloch unter der dünnen Decke rechts neben dem Board. Eine **Halteplatte** aus Sperrholz mit einem Fenster darüberschrauben. Sie
darf rundum nur etwa **2 mm** über den Rand des Gehäuses greifen, denn der Falz beginnt 3 mm
von der Kante. Die Schrauben der Halteplatte gehören in die Stirnseiten des Nests (dort 9,4 mm
Holz; an den Längsseiten sind es nur 3,9 mm).

9. Falz für den Deckel, **3,6 mm** tief.
10. Unteres Stockwerk bis **13 mm** unter die Oberseite des Nests. Die drei Pfosten bleiben
    stehen.
11. Oberes Stockwerk bis **27 mm**. Die Rippe bleibt stehen, ebenso die zwei Streifen zwischen
    ihr und den Pfosten vorne links und in der Mitte. Dabei verschwinden die Schraubenlöcher aus Schritt 1, und die
    Öffnungen brechen nach innen durch.
12. 3 Vorbohrungen Ø 1,6 mm in den Pfosten, 8 mm tief ab Falzboden.

Vorlage für das CAM: `1_body_inside`, um die Längsachse umgedreht (wie das Gehäuse im Nest
liegt). **Vorne anzeichnen**, am Gehäuse und am Nest (am Nest ist das die hintere Seite): Der
Umriss ist spiegelgleich, das Gehäuse passt auch verkehrt herum in die Tasche – dann sässe
der Innenraum verkehrt zu den Löchern. Nach dem Fräsen das Gehäuse mit zwei Stiften (bis Ø 7 mm)
abwechselnd durch die zwei Löcher herausdrücken. Die Tasche
ist rundum 0,1 mm grösser als das Gehäuse (`--nest_clear`); sitzt es zu stramm oder zu locker,
diesen Wert ändern. Die Tasche hat einen flachen Boden und senkrechte Wände; die runden oberen
Kanten des Gehäuses stehen einfach auf dem Boden. Die Fase der unteren Kante (1 mm, im Modell
gezeichnet) bricht man am Schluss von Hand.

### Lage der Löcher

Lage der Löcher, gemessen von der **vorderen linken unteren** Ecke des Gehäuses:

| Fläche | Was | Lage | Grösse |
|---|---|---|---|
| oben | Display-Fenster (Mitte) | x 36,2 · y 35,15 | 25 × 13 mm, Fase 2,5 |
| oben | Taste „Menü“ | x 50 · y 11 | Ø 7,0 |
| oben | Taste „OK / Senden“ | x 69 · y 11 | Ø 7,0 |
| oben | Antenne | x 69 · y 38 | Ø 6,6 |
| vorne | Schalllöcher: eines in der Mitte, 6 im Kreis mit Radius 3,4 mm (bei 0°, 60°, 120° …), 12 im Kreis mit Radius 6,8 mm (bei 15°, 45°, 75° …) | Mitte x 31 · z 18 (12 mm unter der Oberseite) | 19 × Ø 2 |
| links | USB-Öffnung (Mitte) | y 32,85 · z 23,5 | 12 × 8 mm |
| rechts | Schalter | y 25 · z 15 | Ø 6,2 |
| unten | Vorbohrungen für den Deckel | x 7,5 · y 7,5; x 59,5 · y 7,5; x 59,5 · y 42,5 | Ø 1,6 |
| unten | Halteschrauben für Schritt 1, im Holz, das in Schritt 3 weggefräst wird | x 12 · y 38; x 33,5 · y 9,5; x 68,5 · y 25 | höchstens 20 mm tief |

**Oberfläche:** Nach dem Fräsen von Hand fein schleifen (180, dann 240), Kanten nur brechen,
nicht rund schleifen. Zweimal ölen und trocknen lassen, **bevor** etwas eingebaut wird.

## Zusammenbau

Das Gehäuse liegt dazu umgedreht auf einem weichen Tuch: Oberseite nach unten, die offene Seite
nach oben.

1. **Probe:** Board mit dem Display voran in seinen Rahmen legen (hinten links, USB zur linken
   Wand). Das Display muss mittig im Fenster sitzen, der USB-Stecker durch die Öffnung passen.
   Board wieder herausnehmen.
2. **Tasten** von aussen einsetzen, innen mit der Mutter festschrauben; die Lötfahnen zur Seite
   biegen. **SMA-Buchse** von innen durch das Antennenloch, aussen Scheibe und Mutter.
   **Schalter** von innen ins Loch rechts, aussen die Mutter; der Hebel soll sich waagrecht
   nach vorne und hinten bewegen.
3. **Summer** mit Klebeband oder Heisskleber innen an die Frontwand kleben, die Schallöffnung
   mittig hinter den Löchern. Er hängt damit oben im Gehäuse; unter ihm bleibt Platz für den
   Akku.
4. Verdrahten: Summer an GPIO 17 und GPIO 13, Taste „OK / Senden“ an GPIO 23 und GND, Taste „Menü“
   an GPIO 22 und GND, Akku über den Schalter an die Akkubuchse
   ([AUFBAU.md](AUFBAU.md#akku-und-einaus-schalter)). Den Schalter so anschliessen, dass der
   Akku verbunden ist, wenn der Hebel **nach vorne** zeigt (mit dem Messgerät prüfen). Danach
   **Schalter auf AUS**. **Drähte direkt anlöten**, etwa 8 cm lang, keine Steckbrücken und keine
   Stiftleisten: Dafür ist kein Platz.
5. Antennenkabel auf das Board stecken (IPEX klickt hörbar) und das Board in seinen Rahmen
   legen. Die Drähte laufen am rechten Ende des Boards vorbei, dort ist die Rippe offen.
6. **Schaumstoff** auf das Board, **Akku** darauf. Der Akku liegt an der Rückwand und an der
   linken Wand.
7. **Deckel** in den Falz, 3 Schrauben, 4 Gummifüsse aufkleben.
8. Gehäuse umdrehen, Antenne aufschrauben.

**Warum keine Schrauben am Board?** Das Heltec V2 hat keine Befestigungslöcher, und an beiden
Längskanten liegen die Lötpunkte der Stiftleisten. Ein Schraubenkopf an der Kante könnte zwei
davon verbinden. Der Schaumstoff drückt das Board sicher an die Decke, ohne etwas zu berühren.

**Die Tasten PRG und RST auf dem Board** sind im Gehäuse nicht mehr erreichbar. „OK“ ersetzt
PRG. Zum Neustarten den USB-Stecker ziehen und den Schalter kurz auf AUS stellen.

## Zwei Tasten

Die zwei Tasten liegen vorne rechts nebeneinander: **„Menü / Option“** links, **„OK / Senden“**
rechts aussen.

- „OK / Senden“ an **GPIO 23** und GND: wirkt wie die Taste PRG auf dem Board (gelesen, ältere
  Nachricht, markierten Eintrag nehmen, getippten Text senden).
- „Menü / Option“ an **GPIO 22** und GND: öffnet die Liste der Vorlagen und blättert darin
  weiter. Lange auf Menü = von überall zurück zum Startbild. Im Display heisst „OK“ `Grün` und
  „Menü“ `Rot`.

## Vor dem Fräsen nachmessen

Bitte am eigenen Board und Material messen und beim Erzeugen angeben:

| Mass | Einstellung | Vorgabe |
|---|---|---|
| Mitte des **leuchtenden** Displays, gemessen vom USB-Ende des Boards | `--oled_cx` | 31.8 |
| Versatz dieser Mitte gegenüber der Mittellinie des Boards (+ = nach hinten, zur Taste PRG) | `--oled_cy` | 2.3 (die leuchtende Fläche liegt zur Taste PRG hin) |
| Höhe von der Oberseite der Platine bis zur Oberfläche des Display-Glases. Ist ein anderes Teil höher (Antennenspirale), dessen Höhe nehmen. | `--oled_h` | 5 |
| Mitte der USB-Buchse über der Platine | `--usb_dz` | 1.5 |
| Akku: Länge, Breite, Dicke | `--bat_l`, `--bat_w`, `--bat_t` | 32, 32, 9 (gemessen) |
| Summer: Durchmesser und Dicke | `--piezo_d`, `--piezo_t` | 17, 4 (gemessen) |
| Lochgrösse der Tasten, des Schalters, der Antennenbuchse | `--button_d`, `--switch_d`, `--sma_d` | 7.0, 6.2, 6.6 |
| Taste unter der Decke: dickste Stelle, und die Vertiefung dafür | `--button_nut_d`, `--button_well_d` | 9.5 (gemessen), 10 |
| Lage der Tasten: „OK“ ab der rechten Kante, beide ab der Vorderkante | `--button_edge`, `--button_front` | 12, 11 |
| Schalter innen: grösste Breite (das Skript hält 13 × 13 mm frei) und Tiefe ab der Innenseite der Wand | `--switch_body`, `--switch_len` | 13, 13 (gemessen; der Schalter selbst ist 13 × 8 mm) |
| Dicke des Sperrholzes für den Deckel | `--lid_t` | 3.5 |
| So viel ist der Falz tiefer als der Deckel dick | `--lid_recess` | 0.1 (Falz also 3,6 mm) |
| Höhe des unteren Stockwerks über dem Deckel (Falz + dieser Wert = Unterkante der Rippe, 13 mm) | `--basin_h` | 9.4 |
| Dicke der Rippe | `--rib` | 5 |
| Fräserdurchmesser | `--tool_d` | 3.175 (⅛ Zoll) |
| Radius aller gefrästen Innenecken (mindestens 0,2 mm grösser als der halbe Fräser) | `--inside_r` | 2 |
| Nest: Länge, Breite, Höhe des Stücks | `--nest_l`, `--nest_w`, `--nest_h` | 100, 58, 37 |
| Luft zwischen Gehäuse und Tasche des Nests, je Seite | `--nest_clear` | 0.1 |
| Radius der Ecken in der Tasche des Nests (mindestens `--inside_r`) | `--nest_corner_r` | 2 |
| Zwei Löcher im Boden des Nests zum Herausdrücken: Durchmesser, und x der beiden (y liegt unter der Mitte der Rippe) | `--nest_push_d`, `--nest_push_x1`, `--nest_push_x2` | 8, 16, 40 |
| Abstand, den jede Halteschraube zu Wand, Rippe und Pfosten mindestens hat | `--hold_clear` | 4 |

Länge, Tiefe und Höhe (`--width`, `--depth`, `--height`) lassen sich ändern, die Lage der Teile
rechnet das Skript neu. Die Verhältnisse stimmen dann aber nicht mehr von selbst. Die Dateien in
`enclosure/out/` sind mit den Vorgaben erzeugt (ohne Angaben auf der Befehlszeile).

Neu erzeugen braucht Python 3 und die Bibliothek `manifold3d` (einmalig, in einer eigenen Umgebung):

```bash
python3 -m venv ~/.venv-gehaeuse
~/.venv-gehaeuse/bin/pip install manifold3d matplotlib cadquery-ocp-novtk
~/.venv-gehaeuse/bin/python enclosure/make_enclosure.py --preview --step
```

`--step` schreibt zusätzlich die STEP-Dateien. Das braucht das Paket `cadquery-ocp-novtk`
(OpenCascade, rund 200 MB) und die Systembibliothek `libGL` (Debian/Ubuntu:
`sudo apt install libgl1`). Ohne `--step` genügt `manifold3d`.

Alle Einstellungen: `… make_enclosure.py --help`. Das Skript rechnet nach, ob alles Platz hat:
Es setzt Board, Akku, Summer, Schalter, Tasten und Antennenbuchse mit ihren Nennmassen ins
Gehäuse und bricht ab, wenn eines davon ins Holz oder in ein anderes Teil ragt. `--preview`
schreibt auch `preview.png` und `drawing.png` (braucht `matplotlib`).

Eigene Masse hängt man an, zum Beispiel `--bat_t 6` für einen dünneren Akku. Nach jeder Änderung
mit `--step --preview` neu erzeugen, damit STL, STEP und Bilder zusammenpassen.

**Bei geänderten Massen zuerst ein Probestück** aus Weichholz oder MDF fräsen und Board, Akku und
Summer hineinlegen. Passt alles, das richtige Holz.
