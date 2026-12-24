Translated from PLAYING.md at commit a4ebda2647e995a10c7d6df4bce4ce270c23d7b1

# Pokémon Stars Deluxe spielen

Stars Deluxe ist Pokémon Ultra Sun auf einem einzigen 16:9-Bildschirm, mit in HD neu gezeichneten
Menüs. Es ist ein inoffizielles Fanprojekt und enthält keine Spieldateien: Du brauchst deine eigene
Kopie des Spiels.

## Was du brauchst

- Ein Android-Smartphone oder -Handheld (Android 10 oder neuer), einen Mac mit Apple Silicon oder
  einen 64-Bit-PC mit Windows 10/11 (Community-Build von HXW: siehe unten). Auf dem Smartphone
  ersetzen die Bildschirmtasten einen Controller (siehe Schritt 6 der Android-Installation); auf
  einem Mac oder PC nimmst du einen Controller oder die Tastatur. Entwickelt und getestet auf dem
  AYN Thor und auf Macs mit M-Chip; andere Geräte können funktionieren, wurden aber noch nicht so
  ausführlich getestet.
- Deine eigene Kopie von **Pokémon Ultra Sun (USA)**, gedumpt von deinem eigenen Modul oder deinem
  eigenen digitalen Kauf, und ihr **v1.2-Update**, beide entschlüsselt. Beides ist nicht enthalten
  und darf niemals weitergegeben werden: Stars Deluxe stellt keine Spieldateien bereit und verlinkt
  auch keine. Ultra Moon und andere Spiele funktionieren nicht: Die App meldet "Das ist nicht
  Pokémon Ultrasonne" (einmal pro Spiel), und **Trotzdem starten** startet es als normales Spiel,
  ohne Stars Deluxe.
  Meldet die App "Diese Datei ist verschlüsselt, deshalb kann Stars Deluxe sie nicht nutzen" (oder
  auf dem Smartphone "Diese Spieldatei ist noch verschlüsselt"), entschlüssle sie auf deinem eigenen
  gemoddeten 3DS mit GodMode9: Drück A auf der Datei, wähl "CIA image options" (bei einer `.3ds`- oder
  `.cci`-Datei "NCSD image options") und dann "Decrypt file". Die neue Kopie liegt in `gm9/out` auf
  der SD-Karte. Oder dumpe sie neu nach der Dumping-Anleitung auf 3ds.hacks.guide.
- Den Stars-Deluxe-Download für dein Gerät, ausschließlich von der Release-Seite des Projekts:
  - Android: `StarsDeluxe-<version>.apk` (die `-android.zip` enthält dieselbe App mit dieser
    Anleitung und dem Quellcode).
  - Mac: `StarsDeluxe-<version>-macos-arm64.zip`.
  - Windows: `StarsDeluxe-<version>-windows.zip`.

  Die einzelne `usum-onescreen-<version>.3gx` brauchst du nicht: Die Apps legen das Plugin selbst
  an seinen Platz.

## Empfohlene Hardware

- **Android**: Android 10 oder neuer (64 Bit), 6 GB RAM oder mehr. Am besten auf einem Snapdragon
  mit einer Adreno 730 oder neuer (Snapdragon 8 Gen 1 und darüber, der AYN Thor) oder einer
  Mali-G710 oder neuer / Immortalis. Ältere Adreno, ältere Mali (die meisten günstigen
  MediaTek-Smartphones) und PowerVR funktionieren, aber langsamer: Die App startet sie mit 2x (1x
  auf den schwächsten) und manche mit OpenGL ES.
  Auf einem langsamen Smartphone probier außerdem X-Menü › Optionen › Im Test › Begleiter-Pokémon:
  Aus (das gibt den Speicher und die Rechenzeit frei, die das mitlaufende Pokémon braucht).
- **Mac**: Apple Silicon (M1 oder neuer), macOS 13.4 oder neuer. Intel-Macs werden nicht
  unterstützt.
- **Windows** (Community-Build von HXW): 64-Bit-Windows 10 oder 11, eine GPU mit Vulkan (am besten)
  oder OpenGL 4.3.
- **Alle**: dein eigenes Pokémon Ultra Sun (USA) und sein v1.2-Update sowie etwa 1 GB freier
  Speicher.

## Installation unter Android

1. Lade `StarsDeluxe-<version>.apk` von der Release-Seite herunter. Erlaube deinem Dateimanager oder
   Browser "install unknown apps" (Unbekannte Apps installieren), installiere die App, danach kannst
   du diese Berechtigung wieder ausschalten. Warnt Google Play Protect vor einer unbekannten App,
   tipp auf **More details > Install anyway** (Weitere Details > Trotzdem installieren) oder
   **Install without scanning**. Die App ist nicht im Play Store, deshalb kennt Play Protect sie
   nicht.
2. Öffne Stars Deluxe: Get started (Erste Schritte), Dateizugriff erlauben, dann **Select User
   Folder** (Wähle ein Nutzerverzeichnis aus). Geh in der Auswahl ganz nach oben in deinen Speicher,
   leg einen neuen Ordner namens `StarsDeluxe` an und nimm diesen. (Die Auswahl öffnet sich
   eventuell im Ordner einer anderen App, etwa in Azahars Ordner `3ds`: Nimm den nicht, sonst würden
   sich beide Apps Spielstände und Einstellungen teilen.) Dann **Applications** (Spiele): der Ordner,
   in dem deine Ultra-Sun-Spieldatei liegt (`.3ds` oder `.cci`). Ist dein Spiel eine `.cia`-Datei,
   erscheint es dort nicht: Installier es mit **Install CIA file** wie in Schritt 3. Danach startet
   die App es von selbst, genau wie eine Spieldatei: Du musst es nicht antippen.
3. Installiere das v1.2-Update: auf dem Startbildschirm der App **Options (…) > Install CIA file**
   (Einstellungen (…) > CIA-Datei installieren) und wähl deine v1.2-Updatedatei (etwa 67 MB; eine
   Datei mit mehreren GB ist das Spiel selbst). Halte etwa 1 GB frei und warte. Wenn die
   Installation fertig ist, zeigt die App das Ergebnis in einem Fenster:
   - Es hat geklappt: Die App fragt, ob das Spiel jetzt starten soll. Danach startet das Spiel bei
     jedem Öffnen der App von selbst.
   - Die Datei ist verschlüsselt: Es wurde nichts installiert. Entschlüssle sie zuerst (siehe "Was
     du brauchst") und installiere dann die entschlüsselte Kopie.
   - Die Datei ist ungültig: Sie ist beschädigt oder schlecht konvertiert. Dumpe sie neu.
   - Die Installation wurde abgebrochen: Installier sie noch einmal.

   Bis das Update drin ist, bleibt die App auf ihrem Startbildschirm. Wähl vorher nicht **Trotzdem
   starten**: Ohne das Update läuft das Spiel ohne Stars Deluxe.
4. Sonst musst du nichts kopieren: Die App legt das Stars-Deluxe-Plugin selbst an seinen Platz und
   aktualisiert es, wenn du eine neuere Version der App installierst. (Wenn du das Plugin danach
   durch einen eigenen Build ersetzt, lässt die App deinen in Ruhe und sagt dir das. Um
   zurückzuwechseln, lösch `sdmc/luma/plugins/00040000001B5000/usum-onescreen.3gx` in deinem
   Benutzerordner und starte die App.)
5. Funktioniert es? Du siehst den Stars-Deluxe-Titelbildschirm mit Nachthimmel und eigener Musik.
   Startet stattdessen das normale Spiel, sagt dir Stars Deluxe auf dem Bildschirm, warum (meistens
   fehlt das v1.2-Update). Ohne das Update fragt die App erst nach, wenn du das Spiel in der Liste
   antippst: **Update installieren**, **Trotzdem starten** oder **Zurück**.
6. Auf dem Smartphone erscheinen die Bildschirmtasten von selbst, wenn kein Controller verbunden
   ist. Falls nicht (manche Smartphones melden einen eingebauten Controller), drück beim Spielen
   **Back** (Zurück) (oder wisch vom Bildschirmrand zurück), um das Seitenmenü zu öffnen, dann
   **Overlay Options > Show Controller Overlay** (Overlay-Einstellungen > Controller Overlay
   anzeigen). Die Einstellung bleibt ab dann an; mit demselben Schalter blendest du die Tasten
   wieder aus. Sie erscheinen auch von selbst, wenn ein Controller wegfällt, und verschwinden
   wieder, wenn er zurück ist. ZL, ZR und der C-Stick (für die Karte, den Touch-Cursor und Pokémon
   Refresh) sind von Anfang an da; wenn du eine ältere Version gespielt hast, schalte sie unter
   **Overlay Options > Toggle Controls** (Overlay-Einstellungen > Knöpfe ein-/ausschalten) ein.

**Aktualisieren:** Installiere die neue APK über die alte. Deinstalliere vorher nicht. Deine
Spielstände liegen im Ordner `StarsDeluxe`; sichere sie vor jedem Update (siehe unten).

## Installation unter macOS (Apple Silicon)

Du brauchst einen Mac mit Apple Silicon (M1 oder neuer) und macOS 13.4 (Ventura) oder neuer;
Intel-Macs können diesen Build nicht ausführen.

1. Entpacke `StarsDeluxe-<version>-macos-arm64.zip` und verschieb `Stars Deluxe.app` (im
   entpackten Ordner) in den Ordner Applications (Programme).
2. Die App ist nicht mit einem Apple-Entwicklerkonto signiert, deshalb blockiert macOS den ersten
   Start:
   - Doppelklick einmal auf die App. macOS meldet, dass es sie nicht überprüfen kann: Klick auf
     **Done** oder **Cancel** (nicht auf Move to Trash).
   - Öffne System Settings > Privacy & Security (Systemeinstellungen > Datenschutz & Sicherheit),
     scroll nach unten und klick unter der Meldung zu Stars Deluxe auf **Open Anyway** ("Dennoch
     öffnen"), dann gib dein Passwort ein. Die Schaltfläche erscheint erst nach diesem ersten Versuch
     und nur für etwa eine Stunde.

   Das ist nur einmal nötig. (Wenn macOS meldet, die App "is damaged" ("ist beschädigt"), führ
   `xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` im Terminal aus.)
3. Installiere das v1.2-Update: **File > Install Game Update...** (Datei > Spiel-Update
   installieren...) und wähl die `.cia` des Updates (oder zieh die `.cia` aufs Fenster). Dann füg
   dein Spiel hinzu: Ist die Spieleliste leer, doppelklick darauf und wähl den Ordner mit deiner
   Ultra-Sun-Datei. Doppelklick auf Ultra Sun, um zu spielen. Ist das Update noch nicht drin,
   bietet die App an, es zuerst zu installieren, und fragt dann, ob das Spiel starten soll. Das
   Plugin wird automatisch an seinen Platz gelegt, wie unter Android.
4. Die Tastatur funktioniert sofort (die Tasten stehen unter "Controls" (Steuerung)); einen
   Controller musst du einmal einrichten: Schließ ihn an, öffne die Einstellungen (**Stars Deluxe >
   Settings...** in der Menüleiste), geh zu **Controls > Input** (Steuerung > Eingabe) und klick auf
   **Auto Map** (Automatisch belegen). Klick auf OK, drück innerhalb von fünf Sekunden die A-Taste
   (rechts) am Controller und klick dann in den Einstellungen auf OK.
5. Deine Daten (Spielstände, Einstellungen) liegen in `~/Library/Application Support/Stars Deluxe`,
   getrennt von einem Azahar, das du eventuell schon hast.

**Aktualisieren (Mac):** Beende Stars Deluxe, ersetze `Stars Deluxe.app` in Applications durch die
neue und starte sie (macOS fragt eventuell noch einmal nach "Open Anyway"). Deine Spielstände und
Einstellungen bleiben erhalten; das neue Plugin wird beim ersten Start an seinen Platz gelegt.

Wenn sie sich nach "Open Anyway" immer noch nicht öffnet, prüf Chip und macOS-Version unter Apple
menu > About This Mac (Apple-Menü > Über diesen Mac). Passt beides und die App schließt sich von
selbst, verraten uns die Crash Reports (Absturzberichte) der Console-App (Konsole) (der neueste
Eintrag "azahar") und `azahar_log.txt` aus `~/Library/Application Support/Stars
Deluxe/log/` den Grund: Häng beides an deinen Bericht an.

## Installation unter Windows (Community-Build)

> **Community-Build von HXW.** Stars Deluxe für Windows ist eine Community-Portierung von HXW
> (Waysel07 auf GitHub), nicht etwas, das wir uns selbst vorgenommen hatten. HXW hat die Portierung
> gebaut und seitdem den Großteil der Windows-Arbeit erledigt: alles in einem Fenster halten, der
> Vollbild-Fix, die HD-Oberfläche in der Fensteraufnahme (OBS, Discord-Streams) und Unterstützung
> für 21:9-Ultrawide. Sie wurde weniger getestet als Android und Mac und ist daher nicht perfekt:
> Wenn etwas falsch aussieht, poste in #bug-reports mit "Windows" im Titel und häng
> `azahar_log.txt` an (siehe unten).

Du brauchst 64-Bit-Windows 10 oder 11 und eine GPU mit OpenGL 4.3 oder Vulkan.

Stars Deluxe für Windows ist eine eigene App (Azahar mit eingebautem Mod), kein Mod für ein Azahar,
das du schon hast: Leg die ZIP-Datei oder ihre Dateien nicht in Azahars Ordner `mods` oder `load`.

1. Entpacke `StarsDeluxe-<version>-windows.zip` an einen beliebigen Ort (zum Beispiel `C:\Games`)
   und starte `Stars Deluxe.exe`. Sie ist nicht signiert, daher meldet SmartScreen eventuell
   "Windows protected your PC" ("Der Computer wurde durch Windows geschützt"): Klick auf **More
   info > Run anyway** (Weitere Informationen > Trotzdem ausführen). Das ist nur einmal nötig.
   Blockiert stattdessen die **Smart App Control** (Intelligente App-Steuerung) die App (es gibt
   keine Schaltfläche "Run anyway"), öffnet Windows keine unsignierten Apps, solange sie an ist. Der einzige Weg daran vorbei ist, sie unter Windows Security > App &
   browser control (Windows-Sicherheit > App- & Browsersteuerung) auszuschalten: Das musst du selbst
   entscheiden. Wir können die App nicht signieren.
2. Installiere das v1.2-Update: **File > Install Game Update...** (Datei > Spiel-Update
   installieren...) und wähl die `.cia` des Updates (oder zieh die `.cia` aufs Fenster). Dann füg
   dein Spiel hinzu: Ist die Spieleliste leer, doppelklick darauf und wähl den Ordner mit deiner
   Ultra-Sun-Datei. Doppelklick auf Ultra Sun, um zu spielen. Ist das Update noch nicht drin,
   bietet die App an, es zuerst zu installieren, und fragt dann, ob das Spiel starten soll. Das
   Plugin wird automatisch an seinen Platz gelegt.
3. Die Tastatur funktioniert sofort (die Tasten stehen unter "Controls" (Steuerung)); einen
   Controller musst du einmal einrichten: Schließ ihn an, öffne **Emulation > Configure...**
   (Emulation > Konfigurieren...), geh zu **Controls > Input** (Steuerung > Eingabe) und klick auf
   **Auto Map** (Automatisch belegen). Klick auf OK, drück innerhalb von fünf Sekunden die A-Taste
   (rechts) am Controller und klick dann in den Einstellungen auf OK.
4. Deine Daten (Spielstände, Einstellungen) liegen in `%APPDATA%\Stars Deluxe`, getrennt von einem
   Azahar, das du eventuell schon hast. Wenn du stattdessen alles neben der EXE behalten willst
   (eine portable Installation), leg vor dem ersten Start einen Ordner namens `user` neben
   `Stars Deluxe.exe` an.

**Aktualisieren (Windows):** Schließ Stars Deluxe, entpack die neue Version (sie kommt in einem
eigenen Ordner, der nach der Version benannt ist) und starte die `Stars Deluxe.exe` darin. Deine
Spielstände und Einstellungen bleiben in `%APPDATA%\Stars Deluxe`; das neue Plugin wird beim ersten
Start an seinen Platz gelegt. Wenn sie sich von selbst schließt, häng `azahar_log.txt` aus
`%APPDATA%\Stars Deluxe\log\` an deinen Bericht an.

**Portable Installation aktualisieren:** Wenn du einen Ordner `user` neben der EXE angelegt hast,
verschieb ihn vor dem ersten Start aus dem Ordner der alten Version in den neuen, neben
`Stars Deluxe.exe`. Ohne ihn startet die App leer, ohne Spiel und ohne Spielstand. Verloren ist
dann nichts: Schließ die App, verschieb den Ordner und starte sie erneut. Das Log liegt in
`user\log\`.

## Beide legendären Pokémon

In Stars Deluxe entwickelt sich das Cosmog aus dem Postgame zu **Lunala** (Cosmovum auf Level 53),
sodass ein einziger Ultra-Sun-Spielstand sowohl Solgaleo als auch Lunala enthalten kann.
Speicher-Tools wie PKHeX halten dieses Lunala in Ultra Sun eventuell für unmöglich, und Pokémon
Bank / HOME lehnt es eventuell ab; im Spiel verhält es sich wie jedes andere Pokémon.

## Shiny-Legendäre

Die Legendären und Ultrabestien, gegen die du kämpfst (Necrozma, Solgaleo, die Kapu-Pokémon...), und
Geschenke wie Typ:Null können in Stars Deluxe shiny sein: Speichere vor einem davon und mach
Soft-Resets, um zu jagen. Drück **Select** für das Stars-Deluxe-Menü, wo **Schillerchance** die
Chance pro Versuch festlegt (1 zu 8192, 4096 wie im Originalspiel, 2048, 1365 wie mit dem
Schillerpin, 1024 oder 512); der Schillerpin fügt seine zusätzlichen Versuche weiterhin obendrauf
hinzu. PKHeX hält ein shiny legendäres Pokémon eventuell für unmöglich; im Spiel ist es ein normales
Pokémon.

## Dein Spielstand

Das Spiel speichert im Ordner der App, unter
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/main`.
Bewahr eine Kopie von `main` an einem sicheren Ort auf, besonders bevor du ein Update installierst.

Stars Deluxe legt außerdem selbst ein paar Kopien an. Jedes Mal, wenn das Spiel startet und sich
dein Spielstand geändert hat, und in einer langen Sitzung etwa jede halbe Stunde, wenn du
speicherst, legt es eine Kopie in `save-copies/Ultra Sun/<date and time>/` im Ordner der App ab:
die letzten fünf und je die letzte der letzten sieben Tage, an denen du gespielt hast. Meldet das
Spiel, dass dein Spielstand beschädigt ist, oder ist etwas schiefgegangen, schließ Stars Deluxe,
nimm `main` aus der gewünschten Kopie und leg sie in den Spielstand-Ordner oben, wobei du die
vorhandene ersetzt. Die `README.txt` in `save-copies` beschreibt die Schritte. Diese Kopien liegen
auf demselben Gerät, also bewahr trotzdem eine eigene Kopie woanders auf.

## Eigenen Spielstand mitbringen

Spielst du Ultra Sun schon auf einem 3DS? Du kannst dieses Abenteuer in Stars Deluxe fortsetzen,
wenn du ein Backup **deines eigenen** Spielstands hast, erstellt mit einem Save-Manager wie
Checkpoint oder JKSM. Ein Ultra-Sun-Backup ist eine einzige Datei namens `main` (445.440 Bytes).
Stars Deluxe nutzt dieselbe Datei: Du musst nichts konvertieren. Lade niemals Spielstände anderer
Leute herunter und gib sie niemals weiter.

**Bevor du anfängst**

- Starte das Spiel einmal in Stars Deluxe und speichere, damit der Spielstand-Ordner existiert.
- Mach eine Kopie der `main`, die schon dort liegt (dein Stars-Deluxe-Fortschritt). Wenn du deinen
  3DS-Spielstand darüber kopierst, wird sie ersetzt.

**Android (AYN Thor und andere)**

1. Schließ Stars Deluxe.
2. Öffne den Spielstand-Ordner: Öffne in der App das Menü des Spiels und wähl **Open Save Data
   Folder** (Speicherdateienverzeichnis öffnen), oder geh zu
   `StarsDeluxe/sdmc/Nintendo 3DS/<long folder>/<long folder>/title/00040000/001b5000/data/00000001/`
   (die beiden langen Ordnernamen bestehen nur aus Nullen).
3. Kopier die `main` deines Backups in diesen Ordner und ersetze die vorhandene.
4. Starte das Spiel. Continue (Weiter) auf dem Titelbildschirm lädt deinen Trainer und dein Team.

**macOS**

1. Beende Stars Deluxe.
2. Klick in der Spieleliste mit der rechten Maustaste auf Ultra Sun und wähl **Open > Save Data
   Location** (Öffnen > Speicherdatenstandort) (oder nimm File > Open Stars Deluxe Folder > SDMC
   (Datei > Stars-Deluxe-Ordner öffnen > SDMC) und geh zu
   `Nintendo 3DS/.../title/00040000/001b5000/data/00000001/`).
3. Kopier die `main` deines Backups dorthin, ersetze die vorhandene und starte das Spiel.

**Windows**

1. Schließ Stars Deluxe.
2. Klick in der Spieleliste mit der rechten Maustaste auf Ultra Sun und wähl **Open > Save Data
   Location** (oder öffne `%APPDATA%\Stars Deluxe\sdmc\Nintendo 3DS\` und geh zu
   `.../title/00040000/001b5000/data/00000001/`).
3. Kopier die `main` deines Backups dorthin, ersetze die vorhandene und starte das Spiel.

**Zurück auf deinen 3DS.** Der Spielstand bleibt ein normaler Ultra-Sun-Spielstand: Das
Stars-Deluxe-Plugin ändert, was du siehst, niemals die Speicherdatei. Kopier `main` aus demselben
Ordner heraus und stell sie mit deinem Save-Manager wieder her. Behalte dein ursprüngliches
3DS-Backup, bis du das Spiel auf der Konsole geprüft hast.

**Was getestet wurde** (27. Nov. 2026, AYN Thor): Ein echter Ultra-Sun-Spielstand von der Konsole
(US, Spiel v1.2), wie oben beschrieben hineinkopiert, wurde mit Trainer, Team und Spielzeit
geladen; nach dem Speichern in Stars Deluxe und dem Herauskopieren der Datei ergab sich ein gültiger
Spielstand, der wieder geladen werden konnte. Spielstände lassen sich auch zwischen der Android- und
der Mac-Version übertragen. Noch nicht getestet: das Wiederherstellen auf einem echten 3DS,
Spielstände von europäischen oder japanischen Modulen und Spielstände der Spielversion 1.0. Nimm
einen Ultra-Sun-Spielstand: Ultra Moon ist ein anderes Spiel und wird nicht unterstützt.

## Steuerung

Alles, was das Spiel auf seinem unteren (Touch-)Bildschirm macht, liegt auf Tasten und dem oberen
Bildschirm.

**Tastatur (Mac und Windows).** Die Hinweise im Spiel zeigen die 3DS-Tasten. Auf der Tastatur sind
das:

| 3DS-Taste | Taste |
|---|---|
| A / B / X / Y | A / S / Z / X |
| L / R | Q / W |
| ZL / ZR | 1 / 2 |
| START / SELECT | M / N |
| Steuerkreuz | T (oben), F (links), G (unten), H (rechts) |
| Schiebepad | Pfeiltasten |
| C-Stick | I (oben), J (links), K (unten), L (rechts) |

"B Zurück" ist also S, "Y gedrückt halten" ist X, und das Stars-Deluxe-Menü (Select) ist N. Die
Tasten kannst du in den Einstellungen unter **Controls > Input** (Steuerung > Eingabe) ändern.

| Wo | Taste | Was sie tut |
|---|---|---|
| Zwischensequenzen | Y gedrückt halten (etwa eine halbe Sekunde) | Szenen überspringen: springt bis zur nächsten Auswahl; B stoppt es (siehe unten) |
| Oberwelt | X | Menü (eine Leiste rechts; das Spielfeld bleibt sichtbar) |
| Oberwelt | Y | Ride Pager |
| Oberwelt | R + Y | Schnellspeichern (ein kleiner Hinweis "Gesichert · Uhrzeit" oben rechts) |
| Oberwelt | ZR | Karte (die Rotom-Karte des Spiels, groß; du kannst mit offener Karte laufen, B schließt sie) |
| Oberwelt | Oben (Mac: auch ein Klick ins Spiel) | Mit Rotom reden, wenn "Rotom möchte reden" erscheint; Links / Rechts wählen seine Antworten |
| Kampf | Steuerkreuz | Befehle auf einer Raute: oben Kampf, rechts Beutel, unten Flucht, links Pokémon |
| Kampf, Attacken | Steuerkreuz, A | Die Attacken auf derselben Raute; A setzt die markierte ein |
| Kampf, Attacken | L | Die Beschreibung der Attacke |
| Kampf, Attacken | R | Z-Kraft, Mega-Entwicklung oder Ultra Burst (Necrozma mit Ultranecrozium Z) an/aus (der Name der Z-Attacke erscheint darüber) |
| Beutel | L / R | Tasche |
| Party, PC | Y | Ein Pokémon verschieben / seine Details |
| PC | L / R | Vorherige / nächste Box; gedrückt gehalten blättert es weiter (eine Box pro Durchlauf der spieleigenen Animation) |
| Pokémon Refresh | ZL gedrückt + C-Stick | Streicheln: Die Hand streichelt das Pokémon |
| Pokémon Refresh | Y | Schale mit Pokébohnen auf / zu |
| Pokémon Refresh | Links / Rechts, A | Bei offener Schale: die Hand auf eine Bohne, A füttert sie |
| Pokémon Refresh | X, dann Links / Rechts, A | Pokémon wechseln (A auf dem gewählten) |
| Pokémon Refresh | B | Die Schale schließen oder verlassen |
| Überall | L + R (Tastatur: F9; auf einem MacBook fn + F9) | Den eigenen unteren Bildschirm des Spiels zeigen (wechselt zwischen aus, klein, groß; auf den HD-Kampfseiten zwischen aus und groß); im Poké Finder, in der Kamera des Photo Club und beim Mantine Surf nur F9, da L/R dort vom Spiel belegt sind |
| Überall | ZL | Den unteren Bildschirm am Cursor berühren (der C-Stick bewegt ihn) |

Die wenigen Spielbildschirme, die noch keine HD-Version haben, zeigen den unteren Bildschirm von
selbst in einem Fenster; mit L + R geht das auch von Hand.

**Szenen überspringen.** Halte in einer Zwischensequenz Y etwa eine halbe Sekunde gedrückt (ein
Ring füllt sich, solange du hältst). Das Spiel beantwortet dann jede Meldung für dich und spielt
die Schritte der Szene schnell ab, sodass dir nichts entgeht: Du bekommst dieselben Items und
landest am selben Ort. Bei jeder Auswahl (Ja / Nein, eine Liste) und wenn du einen Namen eingeben
musst, hält es von selbst an, damit diese Entscheidungen bei dir bleiben; drück B, um es zu stoppen
und zuzuschauen. In Kämpfen tut es nichts. Ändern kannst du es unter X-Menü > Optionen > Szenen
überspringen (Halten, Drücken: einmal Y drücken, oder Aus) oder mit `cutscene_skip` in der
Einstellungsdatei.

**Iscalar → Calamanero** braucht die Konsole auf dem Kopf, während Iscalar ein Level aufsteigt
(Lv. 30+). Unter Android dreh das Gerät auf den Kopf; es nutzt den echten Bewegungssensor. Auf
einem Computer (Mac oder Windows) halt die rechte Maustaste auf dem Spielbild gedrückt, zieh etwa
160 px gerade nach oben (eine Vierteldrehung; weiter ziehen ist kein Problem, die Neigung stoppt
dort) und halte weiter gedrückt, während du Iscalar sein Sonderbonbon gibst oder den Kampf gewinnst,
durch den es ein Level aufsteigt. Wenn es sich nicht entwickelt, versuch dasselbe mit einem Zug
gerade nach unten.

## Einstellungen (`usum-onescreen.ini`)

Wird beim Spielstart gelesen. Die nützlichen:

- `party_bar = menu` (Standard, `[battle]`): Die Party-Leiste unter deinem Pokémon im Kampf
  erscheint nur, während du einen Befehl wählst (bei Attacken rückt sie auch zur Seite); `always`
  lässt sie immer sichtbar, `off` zeigt sie nie (der Befehl Pokémon listet deine Party trotzdem
  auf).
- `battle_size = small` (Standard, `[battle]`; bis beta.29 medium): zeichnet die
  Kampfanzeige (Statustafeln, Party-Leiste, Befehls- und Attackenmenüs, Meldungen) auf 80 %, jeden
  Teil zu seiner eigenen Ecke hin. `medium` zeichnet sie in voller Größe, `extra_small` auf 65 %.
  `minimal` zeichnet statt der Statustafeln eine schmale Leiste pro Pokémon: Name, Level, KP (mit
  den Zahlen auf deiner Seite), ein Status-Chip und der Shiny-Stern; keine Typen,
  Statuswertveränderungen oder Party-Leiste. Auch in den Optionen des Spiels (X-Menü > Optionen)
  als "Kampfanzeige" (Mittel / Klein / Sehr klein / Minimal) unter den eigenen Einstellungen des
  Spiels. Eine Einstellungsdatei, die noch auf dem alten Standard (medium) steht, wechselt einmalig
  auf small, beim ersten Start von beta.29 oder neuer; wählst du danach wieder Mittel,
  bleibt es dabei.
- `fps60 = field` (Standard): 60 Bilder pro Sekunde beim Laufen in der Oberwelt (Kämpfe, Menüs,
  Events und das Reiten auf einem Pokémon vom Ride Pager bleiben bei 30, so wie das Spiel sie
  gemacht hat). Die Spiellogik läuft doppelt so oft, daher braucht es den emulierten CPU-Takt der
  App auf 200% und die Auflösung auf 4x oder niedriger (beides Standardwerte der App; ab 6x fällt
  es selbst auf dem Thor unter 60, und OpenGL ist dort langsamer als Vulkan); bei 100% schaffte der
  Thor nur 35-39 fps. `fps60 = off` für die originalen 30 des Spiels.
- `edge_blur = on` (Standard) oder `off` (experimentell): die weiche Unschärfe des Spiels an den
  Bildschirmrändern; bei den höheren Auflösungen des Emulators zeigt sie sich als geisterhafter
  Rand. `off` überspringt sie (neu; sag uns Bescheid, wenn damit etwas falsch aussieht).
- `fps60_player = smooth` (Standard) oder `steady`: Mit 60 fps bewegen sich auch die Gliedmaßen
  deines eigenen Charakters mit 60; `steady` lässt sie bei den originalen 30 des Spiels (Kamera und
  Bewegung bleiben bei 60), falls dir das besser gefällt.
- `follower = off` (Standard, `[display]`) oder `on`: Das erste Pokémon deines Teams läuft dir in
  der Oberwelt hinterher (nicht beim Reiten oder auf dem Wasser). Off gibt seinen Speicher frei;
  X-Menü > Optionen > Begleiter-Pokémon schaltet es während des Spiels um (es kehrt in seinen Ball
  zurück oder kommt heraus).
- `cutscene_skip = hold` (Standard), `press` oder `off`: Y in einer Zwischensequenz gedrückt halten,
  um sie zu überspringen (siehe "Szenen überspringen" unter Steuerung), einmal Y drücken, oder nie.
- `instant_text`, `battle_messages`, `battle_bars`: schnellerer Text und schnellere Kämpfe.
- `glyphs`: die Tastensymbole (3ds, xbox, playstation, nintendo).
- `save_key`, `pc_key`, `map_key`, `panel_key`, `touch_key`: die Tastenkürzel von oben.

Lösch die Datei, um die Standardwerte zurückzubekommen.

## Bekannte Einschränkungen

- Funktionen, die Nintendos Server nutzten (GTS, Zaubertausch, Kampfzone), gibt es nicht mehr.
- QR Scanner: Die Android-App hat keinen Kamerazugriff, deshalb sieht der Scanner dort nichts. Auf
  Mac und Windows können die Kamera-Einstellungen des Emulators (System > Camera, Camera Image
  Source: Still Image (System > Kamera, Kamera-Bildquelle: Standfoto)) dem Scanner einen als
  Bilddatei gespeicherten QR-Code zeigen; selbst getestet haben wir das nicht.
- Einige selten genutzte Bildschirme sind noch die originalen des Spiels und werden in einem
  Fenster gezeigt: die Formauswahl der Pokédex-Suche, die Inseln von Poké Pelago, das Photo Album
  (seine Menüs in der Ecke, das Foto im Blick), Pokémon Refresh und die Rotom-Karte.
- Auf Smartphones sind die meisten HD-Bildschirme noch keine Touchscreens. Tippen funktioniert bei
  den Kampfbefehlen, Attacken, Zielen, der Pokémon-Liste und dem Beutel, dem X-Menü, dem Ride
  Pager, den Optionen, beim Erlernen von Attacken, bei der Party (Liste und Optionen), im Beutel
  (tipp ein Item an, tipp es noch mal an, um es zu öffnen; die Hälften des Taschennamens wechseln
  die Tasche), beim Textfeld der Oberwelt (wie A) und bei Auswahllisten sowie bei der
  HD-Namenstastatur; anderswo im Kampf und in der Oberwelt bewirkt ein Tippen nichts (nimm die
  Bildschirmtasten, siehe Schritt 6 der Android-Installation; wenn der untere Bildschirm des Spiels
  per L + R angezeigt wird, funktioniert Tippen darauf). Das Spiel läuft nur im Querformat.
- Der HD-Bildschirm des PCs ist die Pokémon-Ansicht. Sein Item-Modus und die Battle Box sind die
  originalen des Spiels: Drück L + R, um den Bildschirm des Spiels zu zeigen, dann wechselt X
  zwischen den dreien (Pokémon, Items, Battle Box); L + R noch mal, wenn du fertig bist.
- Das + des Ride Pager (ein Ritt auf dem Steuerkreuz) wird ebenfalls auf dem Bildschirm des Spiels
  festgelegt: L + R, dann + antippen.
- Das Öffnen des Pokédex dauert etwa 4 Sekunden; das meiste davon ist die eigene
  Eröffnungsanimation des Spiels.
- Die HD-Menüs sind ins Spanische, Französische, Deutsche, Italienische und brasilianische
  Portugiesisch übersetzt (von der Community; Dank unten). Sie folgen der Sprache deines Spiels;
  für Portugiesisch setz `language = pt-BR` in usum-onescreen.ini. Menütexte, die seit der letzten
  Übersetzung dazugekommen sind, erscheinen auf Englisch, bis sie übersetzt sind, und andere
  Spielsprachen bekommen englische Menüs.
- Wenn ein Pokémon in den Kampf geschickt wird, kann die Kamera schneiden, während es noch mitten
  im Sprung ist (bei einem großen Pokémon für ein Frame), oder nachdem ein kleines schon unter die
  Nahaufnahme gefallen ist. Das ist das Timing des Spiels selbst.
- Geprüft wurden wilde Kämpfe, SOS-Kämpfe, Kämpfe gegen Trainer in Einzel und Doppel, ein Battle
  Royal (dessen vier kleine KP-Leisten vom Spiel selbst stammen) und die Multi-Kämpfe des Battle
  Tree (wo du Ziele auf dem eigenen Bildschirm des Spiels wählst, der in der Ecke angezeigt wird).
  Bei zwei Gegnern zeigen die Zielkarten, wie gut die gewählte Attacke allein nach Typ trifft (eine
  Fähigkeit wie Schwebe wird nicht berücksichtigt), und nur Gegner können über die HD-Karten
  anvisiert werden (der eigene Bildschirm des Spiels, L + R, kann deinen Partner anvisieren).
- Bildschirme ohne HD-Version zeigen den eigenen Bildschirm des Spiels groß (die Flugkarte);
  Pokémon Refresh, das Photo Album, die Karten und die Festival Plaza zeigen ihn zentriert.

## Fehler melden

Melde Fehler in Stars Deluxe auf der GitHub-Issues-Seite dieses Projekts (über das Formular "Bug
report" (Fehlerbericht)), nicht bei Azahar oder beim Plugin USUM One Screen: Deren Entwickler
unterstützen diesen modifizierten Build nicht. Gib an, welches Gerät, welche App-Version, was du
getan und was du gesehen hast; ein Screenshot hilft. Füg die Logs hinzu: Unter Android drück
während des Spiels Back (oder wisch vom Bildschirmrand nach innen), um das Menü im Spiel zu öffnen,
und wähl **Protokolle exportieren**. Das speichert eine ZIP-Datei namens
`report-<date>-<time>.zip` im Ordner `reports` innerhalb des Ordners, den du als
Stars-Deluxe-Benutzerordner gewählt hast (öffne ihn mit der Dateien-App des Smartphones; er enthält
die Logs und Einstellungen, keine Spielstände). Wenn sich die App schließt, bevor du dieses Menü
erreichst, schick die Dateien selbst: `log/azahar_log.txt` und `log/azahar_log.old.txt` in deinem
Stars-Deluxe-Benutzerordner (jeder Start verschiebt das Log des letzten Laufs nach `.old`, also hol
sie dir direkt nach dem Absturz), dazu `sdmc/usum-onescreen.log`. Unter macOS häng
`usum-onescreen.log` und `usum-onescreen.ini` aus
`~/Library/Application Support/Stars Deluxe/sdmc/` sowie `azahar_log.txt` aus dessen Ordner `log/`
an. Hast du das Spiel seit dem Fehler neu gestartet? `usum-onescreen.prev.log` neben
`usum-onescreen.log` ist das Log der Sitzung davor (ab beta.10).
Häng niemals Spieldateien, Spielstände aus dem Spiel von jemand anderem oder Schlüssel an und
verlinke sie niemals.

## Nicht unterstützt, aber als funktionierend gemeldet

- **Steam Deck / Linux-PC mit Waydroid** (eine Testperson, 2. Dez.): startet nur mit **Settings >
  Graphics > Graphics API: OpenGL ES** (Einstellungen > Grafik > Grafik API: OpenGL ES) (mit Vulkan
  schließt es sich beim Start). Die Android-App läuft dort über ARM-Übersetzung, rechne also damit,
  dass sie langsamer ist als auf einem Smartphone oder Handheld. Tasten: Belege sie unter Settings >
  Controls (Einstellungen > Steuerung) (drück jede Taste, wenn du dazu aufgefordert wirst; eine
  Tastatur oder die Steuerung des Deck, so wie Waydroid sie bereitstellt, sollte genauso
  funktionieren).

## Leistung (AYN Thor, 4x-Auflösung)

Die Oberwelt läuft mit 60 fps (59.5-59.7 gemessen in den Regressionsläufen auf dem Thor); Kämpfe
und Menüs laufen mit den originalen 30 fps des Spiels. Der erste wilde Kampf nach dem Start der App
kann zu Beginn kurz ruckeln (der Emulator bereitet den Kampfcode einmal vor); spätere Begegnungen
starten flüssig. Über siebzig 30-minütige Testläufe und eine 38.8-stündige Sitzung liefen ohne
sich aufbauende Verlangsamungen. Auf Smartphones mit einer GPU unterhalb der Klasse des Thor
(Adreno unter 730, ältere Mali, PowerVR) startet die App stattdessen mit 2x und ohne Texturfilter;
ein Wert, den du selbst einstellst, bleibt erhalten. Wenn dein Gerät Probleme hat, senk zuerst die
Auflösung in den Einstellungen der App auf 1x oder 2x (eine Switch mit Android stieg so von etwa 15
auf 25-30 fps); `fps60 = off` in `usum-onescreen.ini` liefert überall die originalen 30 fps des
Spiels. Auch das Pokémon auszuschalten, das dir folgt (X-Menü > Optionen > Begleiter-Pokémon, oder
`follower = off`), hilft.

## Danke, Betatester

Danke an die Betatester im Stars-Deluxe-Discord: Eure Berichte, Clips und Logs stecken hinter
vielen der Fixes in jedem Release.

- **HXW (Waysel07)** für die Windows-Version und jeden Windows-Fix seitdem.
- **Dowflamingow** für die französische Übersetzung der Menüs.
- **Duet** für die spanische, deutsche, italienische und brasilianisch-portugiesische Übersetzung
  der Menüs.
