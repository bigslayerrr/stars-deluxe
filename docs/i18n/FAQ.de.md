Translated from FAQ.md for Stars Deluxe 0.1.0-beta.35

# Stars Deluxe: FAQ und Fehlerbehebung

Stars Deluxe ist ein kostenloses, inoffizielles Fanprojekt: ein modifizierter 3DS-Emulator auf Basis
von Azahar, mit dem du deine eigene Kopie von Pokémon Ultra Sun auf einem einzigen 16:9-Bildschirm
spielst, mit in HD neu gezeichneten Menüs. Er läuft unter Android, auf Macs mit Apple Silicon, unter
Windows (Community-Build von HXW) und auf iPhone / iPad (Community-Build von goldn3). Hier stehen die
Fragen, die Spieler in den Hilfe-Kanälen des Discord am häufigsten stellen, mit kurzen Antworten.
Die vollständigen Schritte zur Einrichtung stehen in [PLAYING.de.md](PLAYING.de.md); wenn diese
Seite und PLAYING.md sich widersprechen, hat PLAYING.md recht.

## 1. Die Dateien besorgen

**Ist das Spiel bei Stars Deluxe dabei?**
Nein. Stars Deluxe enthält keine Spieldateien und stellt sie niemals bereit oder verlinkt sie. Du
brauchst dein eigenes **Pokémon Ultra Sun (USA)** und sein **v1.2-Update**, beide von deinem eigenen
3DS gedumpt und entschlüsselt. Wir können nur bei Dateien helfen, die du selbst gedumpt hast.

**Wie komme ich an mein Spiel und das v1.2-Update?**
Dumpe beides von deinem eigenen gemoddeten 3DS mit GodMode9, nach der Dumping-Anleitung auf
3ds.hacks.guide. Ein Modul und eine digitale Kopie (eShop) funktionieren beide, solange es deine
ist. Zum Update: Ist Ultra Sun auf deinem 3DS schon auf v1.2, dumpe einfach das installierte Update;
wenn nicht, aktualisiere das Spiel zuerst auf deinem 3DS und dumpe es dann. Kopier beide Dateien auf
dein Smartphone oder deinen Computer (ein SD-Kartenleser geht; unter Android brauchst du überhaupt
keinen Computer).

**Ich habe keinen 3DS. Kann ich trotzdem spielen?**
Nein, leider nicht. Stars Deluxe funktioniert nur mit einer Kopie, die von deinem eigenen 3DS
gedumpt wurde, und wir können nicht helfen, das Spiel auf anderem Weg zu bekommen.

**Welche Dateien habe ich am Ende?**
- Das **Spiel**: eine `.3ds`- oder `.cci`-Datei von einem Modul oder eine `.cia` von einer digitalen
  Kopie. Sie ist groß, etwa 3.6-4 GB.
- Das **v1.2-Update**: immer eine `.cia`, etwa 67 MB, meistens mit "Update" und "v1.2" im Namen.

Beide müssen entschlüsselt sein.

**Meine Updatedatei zeigt v2.2.0. Ist das die richtige?**
Ja. Manche Tools zeigen das v1.2-Update von Ultra Sun als Version 2.2.0 an. Das ist die Datei, die
du brauchst.

**Es heißt "CIA is encrypted" (CIA ist verschlüsselt) oder "Encrypted applications are not
supported" (Verschlüsselte Anwendungen werden nicht unterstützt).**
Diese Datei ist noch verschlüsselt. Entschlüssle sie auf deinem eigenen gemoddeten 3DS mit GodMode9:
Drück A auf der Datei, dann "Decrypt file (SD output)"; die Kopie landet in `/gm9/out`. Oder dumpe
sie neu nach der Dumping-Anleitung auf 3ds.hacks.guide. Warum, erklärt Azahars Beitrag [game loading
changes](https://azahar-emu.org/blog/game-loading-changes/).

**Brauche ich zusätzlich Azahar oder einen anderen Emulator?**
Nein. Stars Deluxe ist eine eigene App mit eingebautem Emulator. Lade die Version für dein Gerät
ausschließlich von der Release-Seite des Projekts herunter:

- Android: `StarsDeluxe-<version>.apk` (die APK ist alles, was du brauchst)
- Mac: `StarsDeluxe-<version>-macos-arm64.zip`
- Windows: `StarsDeluxe-<version>-windows.zip`
- iPhone / iPad: `StarsDeluxe-0.1.0-beta.26-ios.ipa` (nur bei beta.26; spätere Releases kommen über
  **Check for update** in der App), oder `StarsDeluxe-<version>.starsmod` für die TestFlight-App

Die Datei `SHA256SUMS` auf der Release-Seite ist eine Liste von Prüfsummen, mit denen du deinen
Download prüfen kannst; zum Spielen brauchst du sie nicht.

## 2. Das v1.2-Update installieren

**Wie installiere ich das v1.2-Update?**
- **Android:** Schließ die Ersteinrichtung ab, dann auf dem Startbildschirm der App **Options (…) >
  Install CIA file** (Optionen (…) > CIA-Datei installieren) und wähl dein v1.2-Update. Halte etwa 1
  GB frei und warte auf die Erfolgsmeldung. Sobald das Update drin ist, startet Stars Deluxe Ultra
  Sun von selbst.
- **Mac und Windows:** **File > Install Game Update...** (Datei > Spielupdate installieren...) und
  wähl die `.cia` des Updates (oder zieh die `.cia` aufs Fenster). Dann füg dein Spiel hinzu und
  starte es.

Siehe [Installation unter Android](PLAYING.de.md#installation-unter-android),
[macOS](PLAYING.de.md#installation-unter-macos-apple-silicon) und
[Windows](PLAYING.de.md#installation-unter-windows-community-build).

**Ich finde Install CIA file nicht.**
Du bist wahrscheinlich noch in der Ersteinrichtung. Wähl deinen Ordner unter **Applications**
(Anwendungen), tipp auf **Next** (Weiter) und schließ die Einrichtung ab; die Option findest du
unter **Options (…)** auf dem Startbildschirm der App.

**Ich habe auf Installieren getippt, und scheinbar passiert nichts.**
Unter Android wird der Installationsfortschritt als Benachrichtigung angezeigt. Siehst du keine,
darf Stars Deluxe keine Benachrichtigungen senden: Schalte sie in Androids Settings > Apps > Stars
Deluxe > Notifications (Einstellungen > Apps > Stars Deluxe > Benachrichtigungen) ein. Die
Installation läuft so oder so weiter, also bleib auf diesem Bildschirm und warte auf die
Erfolgsmeldung. Wurde sie unterbrochen, installier es einfach noch mal.

**Kann ich das Update einfach in einen Ordner kopieren?**
Nein. Wenn du die `.cia` irgendwohin kopierst, ist sie damit nicht installiert. Sie muss über
**Install CIA file** (Android) oder **File > Install Game Update...** (Mac und Windows) installiert
werden.

**Mein Spiel ist auch eine .cia. Was mache ich damit?**
Ein `.cia`-Spiel muss ebenfalls installiert werden: Installiere zuerst das Spiel, genauso wie das
Update, dann das v1.2-Update. Das Spiel braucht viel mehr freien Speicher als das Update. Ein
`.3ds`- oder `.cci`-Spiel wird nie installiert: Es kommt einfach in deinen Spieleordner.

**Windows: Ich habe das Update installiert, aber Stars Deluxe erkennt es trotzdem nicht.**
Achte darauf, dass du es in Stars Deluxe installiert hast, nicht in einem normalen Azahar: Die
beiden haben getrennte Datenordner. Wenn du einen Ordner `user` neben `Stars Deluxe.exe` angelegt
hast (eine portable Installation), speichert Stars Deluxe seine Daten dort.

**Woran erkenne ich, dass es geklappt hat?**
Du siehst den Stars-Deluxe-Titelbildschirm mit Nachthimmel und eigener Musik. Startet stattdessen
das normale Spiel, ist das Update nicht drin (siehe Abschnitt 4).

## 3. Das Spiel wird nicht angezeigt

**Ich habe das Update installiert, aber in der Liste ist kein Spiel.**
Das v1.2-Update allein erscheint nie als Spiel. Die Liste zeigt die Spieldatei selbst:

- Unter Android leg deine Spieldatei (`.3ds`, `.cci` oder `.cxi`) direkt in den Ordner, den du als
  **Applications** gewählt hast, nicht in eine ZIP-Datei oder einen Unterordner. Tipp dann auf
  **Select Applications Folder** (Anwendungsordner auswählen) und wähl denselben Ordner noch einmal,
  damit die Liste neu eingelesen wird.
- Ist dein Spiel eine `.cia`, muss es zuerst installiert werden (siehe Abschnitt 2).
- Die Datei muss entschlüsselt sein: Ein verschlüsseltes Spiel wird nicht angezeigt und startet
  nicht.

**Android meldet "Can't use this folder" (Dieser Ordner kann nicht verwendet werden).**
Android lässt Apps nicht die oberste Ebene deines Speichers verwenden. Öffne deinen Ordner (zum
Beispiel `StarsDeluxe` für den Benutzerordner oder den Ordner mit deinem Spiel für **Applications**)
und wähl ihn von innen aus.

**Welchen Ordner wähle ich als Benutzerordner?**
Leg ganz oben in deinem Speicher einen neuen Ordner namens `StarsDeluxe` an und nimm diesen. Nimm
nicht Azahars Ordner `3ds`, sonst würden sich beide Apps Spielstände und Einstellungen teilen.

**Mac / Windows: Wie füge ich mein Spiel hinzu?**
Füg es zur Spieleliste hinzu. Unter Windows doppelklickst du auf die leere Spieleliste, um den
Ordner mit deinem Spiel hinzuzufügen, oder du öffnest die Datei mit **File > Load File...** (Datei >
Datei laden...). Ein `.cia`-Spiel wird stattdessen installiert (siehe Abschnitt 2) und erscheint
dann in der Liste.

**Es bleibt beim Nachthimmel-Logo oder bei "Starting..." (Wird gestartet...) stehen.**
Das Spiel lädt: Gib ihm ein oder zwei Minuten. Unter Windows kann "Not Responding" (Keine
Rückmeldung) auch einfach heißen, dass es noch mit dem Laden beschäftigt ist.

**Das Spiel startet, bleibt aber auf einem schwarzen Bildschirm.**
Die häufigsten Ursachen, der Reihe nach:

1. Das v1.2-Update ist nicht drin, oder die installierte Datei war nicht das v1.2-Update von Ultra
   Sun (siehe Abschnitt 4).
2. Das Spiel oder das Update ist noch verschlüsselt (siehe Abschnitt 1).
3. Windows: **New 3DS mode** (New-3DS-Modus) ist aus (siehe Abschnitt 9).
4. Der Dump ist unvollständig oder beschädigt: Dumpe ihn neu von deinem eigenen 3DS.

Ist es nichts davon, schick ein Log (Abschnitt 11).

## 4. "Update v1.2 nicht bestätigt"

**Unter Android habe ich "Update v1.2 nicht bestätigt" (Couldn't confirm the v1.2 update) bekommen.
Was bedeutet das?**
Die App hat das v1.2-Update von Ultra Sun nicht dort gefunden, wo der Emulator es installiert,
daher läuft Ultra Sun eventuell als v1.0 (ein schwarzer Bildschirm beim Start). Die Meldung
erscheint, wenn sich die App öffnet, oder direkt nachdem du eine Datei installiert hast, die nicht
das Update war. Meistens war diese Datei das Spiel selbst. Das Update ist eine eigene `.cia` von
etwa 67 MB, meistens mit "Update" und "v1.2" im Namen. Eine Datei mit mehreren GB ist das Spiel:
Leg sie stattdessen in deinen Spieleordner, sie muss nicht installiert werden. Installiere dann das
Update mit **Install CIA file**, und Stars Deluxe startet von selbst. Wenn du sicher bist, dass das
Update drin ist, startet **Trotzdem starten** (Start anyway) das Spiel (die Schaltfläche erscheint,
wenn dein Spiel in der Liste ist).

**Ich habe eine 67-MB-Datei installiert und bekomme es trotzdem.**
Prüf, ob es das Update für **Ultra Sun** ist. Das Update für Ultra Moon ist genauso groß,
funktioniert aber nicht mit Ultra Sun. Prüfen kannst du das in deinem Stars-Deluxe-Benutzerordner,
unter `sdmc/Nintendo 3DS/<zeros>/<zeros>/title/0004000e/`:

- ein Ordner namens `001b5000` ist das Update für Ultra Sun (richtig);
- `001b5100` ist das Update für Ultra Moon (funktioniert nicht).

In `001b5000/content` ist die `.app`-Datei des v1.2-Updates von Ultra Sun genau 70.115.328 Bytes
groß.

**Und "Das Update v1.2 kann nicht gelesen werden" (The v1.2 update can't be read)?**
Das Update wurde installiert, aber sein Inhalt ist noch verschlüsselt oder liegt nicht in einer Form
vor, die der Emulator öffnen kann, daher würde das Spiel als v1.0 laufen. Installiere mit **Install
CIA file** eine funktionierende Kopie des Updates (sie ersetzt diese). Am besten ist eine, die von
deinem eigenen 3DS gedumpt wurde. Ist dein Spiel in der Liste, bietet die Meldung außerdem
**Trotzdem starten** an, für den Fall, dass du sicher bist, dass das Update in Ordnung ist.

**Das Spiel zeigt "Stars Deluxe is not active." (Stars Deluxe ist nicht aktiv.)**
Die vollständige Meldung lautet "Stars Deluxe is not active. It needs the Pokemon Ultra Sun v1.2
update. Install the update in the app, then start the game again." (Stars Deluxe ist nicht aktiv. Es
braucht das v1.2-Update von Pokemon Ultra Sun. Installiere das Update in der App und starte das
Spiel dann neu.) Das normale Spiel läuft währenddessen weiter. Installiere dein v1.2-Update
(Abschnitt 2), auch wenn die Spieleliste schon ver. 1.2 anzeigt, und starte das Spiel dann neu.

**Mac / Windows: Wie kann ich prüfen, ob das Update wirklich drin ist?**
Starte das Spiel einmal und öffne dann `usum-onescreen.log` im Ordner `sdmc` deines
Stars-Deluxe-Datenordners (Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Die erste Zeile zeigt
**v2080**, wenn das Update geklappt hat, und **v0**, wenn nicht. Steht dort immer noch v0, prüf
Updateordner und Größe wie oben. Sieht beides richtig aus, schließ die App, lösch den Ordner
`title\0004000e\001b5000` und installiere eine frische Kopie des Updates, gedumpt von deinem eigenen
3DS.

## 5. Region: nur USA

**Welche Version des Spiels brauche ich?**
**Pokémon Ultra Sun (USA)** mit seinem v1.2-Update. Kopien aus anderen Regionen, etwa die
europäische Version, schalten Stars Deluxe nicht ein.

**Funktioniert es mit Ultra Moon, Sun oder Moon?**
Nein. Nur Pokémon Ultra Sun funktioniert. Ein anderes Spiel führt die App als normales Spiel aus,
mit dem originalen Layout auf zwei Bildschirmen und ohne HD-Menüs. Hast du beide Spiele, dumpe Ultra
Sun.

**Kann ich einen ROM-Hack von Ultra Sun verwenden?**
Nein. Stars Deluxe ist für das unveränderte Ultra Sun mit seinem v1.2-Update gebaut; ein Hack würde
wahrscheinlich die Menüs kaputt machen oder Stars Deluxe gar nicht erst einschalten.

**Kann ich in einer anderen Sprache spielen?**
Du kannst die Sprache des Spiels wählen, wenn du ein neues Spiel beginnst, und der Text des Spiels
selbst (Namen, Dialoge, Beschreibungen) folgt ihr. Die HD-Menüs sind ins Spanische, Französische,
Deutsche, Italienische und brasilianische Portugiesisch übersetzt und folgen ebenfalls der Sprache
des Spiels; einige der neuesten Texte erscheinen noch auf Englisch. Das Spiel hat kein
Portugiesisch, setz also für Menüs auf Portugiesisch `language = pt-BR` in `usum-onescreen.ini`.
Wenn du das Spiel auf Japanisch, Koreanisch oder Chinesisch spielst, sind die HD-Menüs auf Englisch.

## 6. Steuerung und Controller

**Wie nutze ich den zweiten Bildschirm des AYN Thor?**
Stars Deluxe ist dafür gemacht, auf einem Bildschirm gespielt zu werden: Alles vom unteren
Bildschirm des 3DS wird auf dem Hauptdisplay neu gezeichnet, deshalb wird der kleine Bildschirm des
Thor nicht genutzt. Brauchst du den eigenen unteren Bildschirm des Spiels, drück **L + R**, um ihn
auf dem Hauptdisplay zu zeigen (wechselt zwischen aus, klein, groß).

**Meine Bildschirmtasten werden nicht angezeigt.**
Auf einem Smartphone ohne Controller erscheinen sie von selbst. Mit einem Gamepad (ein Handheld wie
der AYN Thor oder ein verbundener Controller) bleiben sie ausgeblendet. Um sie selbst einzuschalten,
drück beim Spielen **Back** (Zurück) (oder wisch vom Bildschirmrand nach innen), um das Seitenmenü
zu öffnen, dann **Overlay Options > Show Controller Overlay** (Overlay-Optionen > Controller-Overlay
anzeigen). Mit demselben Schalter blendest du sie wieder aus.

**Eine Taste ist am Bildschirmrand abgeschnitten, oder die Tasten sind im Weg.**
Im selben Seitenmenü kannst du die Bildschirmtasten mit **Overlay Options** verschieben, ihre Größe
ändern und sie transparenter machen; **Reset Overlay** (Overlay zurücksetzen) setzt sie an ihren
Ausgangsplatz zurück. **Bildschirmtasten über Menüs** (On-screen controls over menus), ebenfalls in
den Overlay-Optionen, legt fest, ob die Tasten über den HD-Menüs liegen bleiben (standardmäßig an).

**Die eingebauten Tasten meines Handhelds (AYN Thor, Retroid und andere) funktionieren nicht.**
Belege sie unter **Settings > Gamepad** (Einstellungen > Gamepad) (drück jede Taste, wenn du dazu
aufgefordert wirst). Prüf außerdem, ob dein Stars-Deluxe-Benutzerordner ein eigener Ordner
`StarsDeluxe` ist und nicht Azahars Ordner `3ds`: Teilen sich die beiden Apps einen Ordner, teilen
sie sich auch die Einstellungen, die Steuerung eingeschlossen.

**Kann ich auf dem Mac oder unter Windows einen Controller benutzen?**
Ja, Xbox-Controller und andere funktionieren. Richte deinen in den Einstellungen unter **Controls >
Input** (Steuerung > Eingabe) ein: unter Windows **Emulation > Configure...** (Emulation >
Konfigurieren...), auf dem Mac **Stars Deluxe > Settings...** (Stars Deluxe > Einstellungen...)
(Cmd+,). Du kannst auch mit der Tastatur spielen.

**Was macht welche Taste?**
Die vollständige Tabelle steht unter [Steuerung](PLAYING.de.md#steuerung). Die, nach denen Spieler
am häufigsten fragen:

- **X**: das Menü. **R + Y** in der Oberwelt: Schnellspeichern.
- **L + R** (Mac-Tastatur: **F9**): den eigenen unteren Bildschirm des Spiels zeigen.
- **ZL**: den unteren Bildschirm am Cursor berühren; der C-Stick bewegt ihn.
- Pokémon Refresh: Halte **ZL** gedrückt und beweg den C-Stick, um zu streicheln oder zu bürsten;
  **Y** öffnet die Schale mit Poké Beans; **B** verlässt Pokémon Refresh.

**Kann ich auf meinem Smartphone den Bildschirm antippen?**
Auf den meisten HD-Bildschirmen ja: Kampfbefehle und Attacken, das X-Menü, die Party und die Tasten
des Berichts, der Beutel, die PC-Boxen, die Pokédex-Listen, die Läden und mehr. Die vollständige
Liste steht unter [Bekannte Einschränkungen](PLAYING.de.md#bekannte-einschränkungen). Anderswo nimm
die Bildschirmtasten. Das Spiel läuft nur im Querformat.

## 7. Leistung: Auflösung, Vulkan vs. OpenGL, Profile

**Wie schnell sollte es laufen?**
Die Oberwelt läuft mit 60 fps; Kämpfe und Menüs laufen mit den eigenen 30 fps des Spiels, wie im
Originalspiel. Die Oberwelt mit 60 fps braucht etwa doppelt so viel Leistung wie das Original,
deshalb kann sich ein Mittelklasse-Smartphone langsam anfühlen.

**Es läuft langsam. Was hilft am meisten?**
Probier diese Schritte der Reihe nach und starte das Spiel dann neu:

1. Senk die Auflösung: **Settings > Graphics > Internal Resolution** (Einstellungen > Grafik >
   Interne Auflösung) auf 1x oder 2x (Mac und Windows: **Graphics > Enhancements** in den
   Einstellungen).
2. Schalte den Texturfilter aus (auch Anime4K).
3. Setz `fps60 = off` in `usum-onescreen.ini`, für die originalen 30 fps des Spiels überall. Die
   Datei liegt im Ordner `sdmc` deines Stars-Deluxe-Benutzerordners (Android:
   `StarsDeluxe/sdmc/usum-onescreen.ini`; Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Mit
   `fps60 = off` kann der emulierte CPU-Takt auf 100% heruntergehen.

Die Oberwelt mit 60 fps (`fps60 = field`) braucht den emulierten CPU-Takt auf 200% und eine
Auflösung von 4x oder niedriger. Siehe
[Einstellungen](PLAYING.de.md#einstellungen-usum-onescreenini) und
[Leistung](PLAYING.de.md#leistung-ayn-thor-4x-auflösung).

**Vulkan oder OpenGL?**
Nimm das, was auf deinem Gerät besser läuft.

- **Android:** **Settings > Graphics > Graphics API** (Einstellungen > Grafik > Grafik-API). Vulkan
  passt meistens zu Smartphones und Handhelds mit Snapdragon (Adreno). Auf Smartphones mit Mali
  (viele MediaTek-Chips) probier beides aus und behalte das schnellere. Schließt sich die App
  **während das Spiel läuft** mit Vulkan, wechselt sie von selbst zu OpenGL ES und sagt dir das
  (Android 11 und neuer); schließt du sie früh selbst, passiert das nicht mehr. In derselben
  Einstellung kannst du zurückwechseln.
- **Windows:** **Emulation > Configure... > Graphics** (Emulation > Konfigurieren... > Grafik).
  Vulkan ist meistens am schnellsten. Auf älteren Grafikchips kann OpenGL das sein, was
  funktioniert; schließt ein Start mit Vulkan die App, nutzt der nächste Start OpenGL und sagt dir
  das.

**Warum hat die App auf meinem Smartphone niedrige Einstellungen gewählt?**
Stars Deluxe wählt seine anfänglichen Grafikeinstellungen je nach Gerät. Smartphones mit einer GPU
unterhalb der Klasse des AYN Thor (ältere Adreno, ältere Mali, PowerVR) starten mit 2x (die
schwächsten mit 1x) und ohne Texturfilter, manche mit OpenGL ES, und schwächere Smartphones starten
mit der Oberwelt in den originalen 30 fps des Spiels. Ein Wert, den du selbst einstellst, bleibt
erhalten. Siehe [Empfohlene Systemanforderungen](PLAYING.de.md#empfohlene-systemanforderungen).

**Die 3D-Welt sieht klotzig aus, nicht nach HD.**
HD sind die Menüs und die Kampfbildschirme. Die 3D-Welt folgt der Auflösung des Emulators: Erhöhe
**Internal Resolution** (versuch 2x oder 3x) und schalte einen Texturfilter ein, wenn dein Gerät
mithält.

**Gesichter und Kleidung haben schwarze Flecken oder Blöcke.**
Schalte **Settings > Graphics > Accurate Multiplication** (Einstellungen > Grafik > Genaue
Multiplikation; Mac und Windows: **Graphics > Advanced > Accurate multiplication** in den
Einstellungen) ein und starte das Spiel neu. Auf manchen Smartphones kann das Spiel dadurch etwas
langsamer werden.

**Es ruckelt, wenn ich zum ersten Mal irgendwo Neues hinkomme.**
Der Emulator baut Shader, wenn er einen Effekt zum ersten Mal sieht. Beim Spielen wird es flüssiger,
und dieselben Orte und Kämpfe sind beim zweiten Mal schneller. Auch der erste wilde Kampf nach dem
Start der App kann kurz ruckeln.

**Die Musik spielt zu langsam.**
Das heißt, das Spiel läuft etwas unter voller Geschwindigkeit: Der Emulator verlangsamt den Ton,
statt ihn knistern zu lassen. Senk die Auflösung oder setz `fps60 = off`.

**In der Oberwelt liegt eine weiche Unschärfe oder ein Schleier.**
Das ist die eigene Tiefenunschärfe des Spiels, kein Fehler; bei hohen Auflösungen fällt sie nur
stärker auf. Siehst du einen geisterhaften Rand an den Bildschirmrändern, überspringt
`edge_blur = off` in `usum-onescreen.ini` die Randunschärfe des Spiels (experimentell).

## 8. Spielstände: zwischen Geräten übertragen

**Wo ist mein Spielstand?**
Er ist eine einzige Datei namens `main`, im Ordner der App unter
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/`. So öffnest du den
Ordner:

- **Android:** Halte das Spiel gedrückt und wähl **Open Save Data Folder**
  (Spielstand-Ordner öffnen).
- **Mac und Windows:** Klick in der Spieleliste mit der rechten Maustaste auf Ultra Sun und wähl
  **Open > Save Data Location** (Öffnen > Speicherort der Spielstände).

**Wie übertrage ich meinen Spielstand auf ein anderes Gerät?**
1. Starte das Spiel auf dem neuen Gerät einmal und speichere, damit der Spielstand-Ordner existiert.
2. Schließ Stars Deluxe auf beiden Geräten.
3. Mach eine Kopie der `main`, die schon auf dem neuen Gerät liegt, und kopier dann deine `main`
   darüber.
4. Starte das Spiel und wähl Continue (Weiter).

Spielstände lassen sich zwischen der Android- und der Mac-Version übertragen, und unter Windows ist
der Spielstand-Ordner derselbe. Alle Schritte: [Eigenen Spielstand
mitbringen](PLAYING.de.md#eigenen-spielstand-mitbringen).

**Kann ich meinen 3DS-Spielstand weiterspielen?**
Ja, mit einem Backup deines eigenen Ultra-Sun-Spielstands, erstellt mit einem Save-Manager wie
Checkpoint oder JKSM. Es ist dieselbe einzelne Datei `main` (445.440 Bytes), du musst nichts
konvertieren. Es muss ein Ultra-Sun-Spielstand sein: Ultra Moon ist ein anderes Spiel.

**Kann ich meinen Spielstand zurück auf meinen 3DS bringen?**
Der Spielstand bleibt ein normaler Ultra-Sun-Spielstand: Stars Deluxe ändert, was du siehst, niemals
die Speicherdatei. Kopier `main` aus demselben Ordner heraus und stell sie mit deinem Save-Manager
wieder her. Das Wiederherstellen auf einem echten 3DS wurde noch nicht getestet, also behalte dein
ursprüngliches 3DS-Backup, bis du das Spiel auf der Konsole geprüft hast.

**Lassen sich Savestates auch übertragen?**
Übertrag deinen Spielstand aus dem Spiel (`main`), keine Savestates. Ein Savestate ist an den
Stars-Deluxe-Build gebunden, der ihn erstellt hat, daher kann ein neuerer Build ihn eventuell nicht
laden.

**Löscht ein Update von Stars Deluxe meinen Spielstand?**
Nein. Deine Spielstände liegen in deinem Benutzerordner, nicht in der App: Installiere die neue APK
über die alte (deinstalliere vorher nicht), ersetze die Mac-App oder entpack die neue
Windows-Version über den alten Ordner. Sichere trotzdem vor jedem Update `main`.

**Kann ich den Spielstand von jemand anderem benutzen?**
Nein. Lade niemals Spielstände anderer Leute herunter und gib sie niemals weiter.

## 9. Mac, Windows und iPhone / iPad

**Welche Macs funktionieren?**
Ein Mac mit Apple Silicon (M1 oder neuer) und macOS 13.4 (Ventura) oder neuer. Intel-Macs werden
nicht unterstützt.

**Mac: Die App öffnet sich nicht.**
Die App ist nicht mit einem Apple-Entwicklerkonto signiert, deshalb wird der erste Start blockiert:
Öffne System Settings > Privacy & Security (Systemeinstellungen > Datenschutz & Sicherheit) und
klick unter der Meldung zu Stars Deluxe auf "Open Anyway" ("Dennoch öffnen") (die Meldung erscheint,
nachdem du einmal versucht hast, die App zu öffnen). macOS fragt noch einmal, nachdem du die App
durch eine neue Version ersetzt hast. Wenn macOS meldet, die App "is damaged" ("ist beschädigt"),
führ `xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` im Terminal aus. Schließt sie
sich danach immer noch von selbst, steht unter [Installation unter
macOS](PLAYING.de.md#installation-unter-macos-apple-silicon), welchen Absturzbericht und welches Log
du anhängen sollst.

**Gibt es eine Windows-Version?**
Ja, einen Community-Build von HXW (Waysel07 auf GitHub). Er braucht 64-Bit-Windows 10 oder 11 und
eine GPU mit Vulkan oder OpenGL 4.3. Er ist eine eigene App (Azahar mit eingebautem Mod), also leg
die ZIP-Datei oder ihre Dateien nicht in Azahars Ordner `mods` oder `load`. Entpack ihn an einen
beliebigen Ort (zum Beispiel `C:\Games`) und starte `Stars Deluxe.exe`. Er wurde weniger getestet
als Android und Mac. Schritte: [Installation unter
Windows](PLAYING.de.md#installation-unter-windows-community-build).

**Windows meldet "Windows protected your PC" ("Der Computer wurde durch Windows geschützt"), oder
mein Virenscanner blockiert es.**
Der Build ist nicht signiert. Bei SmartScreen klick auf **More info > Run anyway** (Weitere
Informationen > Trotzdem ausführen) (nur einmal nötig). Bei einer Warnung des Virenscanners prüf
deinen Download anhand der `SHA256SUMS` auf der Release-Seite und füg eine Ausnahme für den
Stars-Deluxe-Ordner hinzu.

**Windows: Das Spiel schließt sich oder wechselt nach ein paar Sekunden zurück zum normalen Spiel.**
Schalte **New 3DS mode** ein: **Emulation > Configure... > System** (Emulation > Konfigurieren... >
System) (Stars Deluxe fordert dich auch dazu auf, wenn er aus ist). Ultra Sun kann außerdem eine
eigene Einstellung haben: Rechtsklick darauf in der Spieleliste > **Properties** (Eigenschaften) >
**System**. Stars Deluxe braucht den zusätzlichen Arbeitsspeicher des New 3DS.

**Windows: Wie spiele ich im Vollbild?**
Drück **F11**; mit F11 oder Esc verlässt du es wieder.

**Windows: Wo sind meine Dateien?**
In `%APPDATA%\Stars Deluxe` (füg das in die Adressleiste des File Explorer (Datei-Explorer) ein),
getrennt von einem Azahar, das du eventuell hast. Ein Ordner `user` neben `Stars Deluxe.exe`,
angelegt vor dem ersten Start, hält stattdessen alles neben der EXE.

**Läuft es unter Linux oder auf dem Steam Deck?**
Nicht offiziell. Spieler haben gemeldet, dass der Windows-Build über Proton läuft und die
Android-App in Waydroid mit **Graphics API: OpenGL ES**, langsamer als auf einem Smartphone. Siehe
[Nicht unterstützt, aber als funktionierend
gemeldet](PLAYING.de.md#nicht-unterstützt-aber-als-funktionierend-gemeldet).

**Kann ich auf iPhone oder iPad spielen?**
Ja, mit der Community-App von goldn3. Sie braucht iOS 16 oder neuer. Es gibt zwei Wege, sie zu
installieren:

- **TestFlight, ohne Computer:** Installiere die App Stars Emulator über TestFlight und importiere dann
  die `StarsDeluxe-<version>.starsmod` aus dem Release.
- **Sideload:** Installiere `StarsDeluxe-0.1.0-beta.26-ios.ipa` (die App Stars Deluxe) von der
  Release-Seite von beta.26 mit deinem eigenen Sideloading-Tool. Der Mod ist eingebaut, und spätere
  Releases kommen über **Check for update** (Nach Update suchen) in der App.

Den TestFlight-Link und die vollständige Schritt-für-Schritt-Anleitung findest du
in #ios-installation-guide im Discord.

**Wie bekomme ich meinen Spielstand aufs iPhone oder iPad?**
Starte das Spiel einmal und beende es wieder. Halte das Spiel gedrückt und wähle **Import Save** oder
**Import from Browser**, um den Spielstand von einem Computer im selben WLAN zu senden.

**Braucht der Build für iPhone / iPad JIT?**
Mit eingeschaltetem JIT läuft er viel besser. Unter iOS 27 kann die App es selbst einschalten:
Kopple sie einmal mit dem Code, den sie anzeigt, und schalte LocalDevVPN ein; beim ersten Mal lädt
sie Apples Developer Disk Image herunter (etwa 20 MB). Unter älteren iOS-Versionen nimm StikDebug.

## 10. Mystery Gift: Die Server sind offline

**Kann ich Mystery Gift benutzen?**
Nicht über das Internet: Nintendo hat die Online-Server des 3DS im April 2024 abgeschaltet, deshalb
kann sich Mystery Gift über das Internet nicht verbinden, und es gibt nichts abzuholen. Siehe [Bekannte
Einschränkungen](PLAYING.de.md#bekannte-einschränkungen).

**Könnt ihr Event-Pokémon oder Geschenke teilen?**
Nein. Stars Deluxe enthält und teilt keine Spieldateien, und dazu gehören auch Geschenke.

**Kann ich den QR Scanner benutzen?**
Nicht unter Android: Die App unterstützt keine Kamera. Auf dem Mac und unter Windows sollte es
funktionieren, ist aber ungetestet: Speichere den QR-Code als Bild, stell dann in den Einstellungen
unter **System > Camera** (System > Kamera) **Camera Image Source** (Bildquelle der Kamera) auf
**Still Image** (Standbild) und wähl die Datei aus. Der Eintrag QR-Scanner bleibt im X-Menü.

## 11. So schickst du ein Log

**Wo melde ich einen Fehler?**
Auf der GitHub-Issues-Seite dieses Projekts (über das Formular "Bug report" (Fehlerbericht)) oder
in #bug-reports im Discord (bei Windows schreib "Windows" in den Titel). Nicht bei Azahar: Dessen
Entwickler unterstützen diesen modifizierten Build nicht. Gib an, welches Gerät, welche App-Version,
was du getan und was du gesehen hast; ein Screenshot oder ein kurzer Clip hilft.

**Android: Wie bekomme ich die Logs?**
Drück während des Spiels **Back** (oder wisch vom Bildschirmrand nach innen), um das Menü im Spiel
zu öffnen, und wähl **Protokolle exportieren** (Export logs). Das speichert eine ZIP-Datei,
`report-<date>-<time>.zip`, im Ordner `reports` innerhalb deines Stars-Deluxe-Benutzerordners (öffne
ihn mit der Dateien-App des Smartphones). Sie enthält die Logs und Einstellungen, keine Spielstände.
Poste diese ZIP-Datei.

**Android: Die App schließt sich, bevor ich dieses Menü erreiche.**
Schick die Dateien selbst aus deinem Stars-Deluxe-Benutzerordner: `log/azahar_log.txt`,
`log/azahar_log.old.txt` und `sdmc/usum-onescreen.log`. Jeder Start verschiebt das Log des letzten
Laufs nach `.old`, also hol sie dir direkt nach dem Absturz. Hat sich die App beim Starten
geschlossen, ist `log/azahar_log.crash.txt` die Datei mit dem Absturz.

**Mac: Welche Dateien?**
`usum-onescreen.log` und `usum-onescreen.ini` aus `~/Library/Application Support/Stars Deluxe/sdmc/`
sowie `azahar_log.txt` aus dessen Ordner `log/`. Wenn sich die App von selbst schließt, außerdem den
neuesten Eintrag "azahar" in den Crash Reports (Absturzberichte) der Console-App (Konsole).

**Windows: Welche Dateien?**
`%APPDATA%\Stars Deluxe\log\azahar_log.txt` und `%APPDATA%\Stars Deluxe\sdmc\usum-onescreen.log` (im
Ordner `sdmc`, nicht neben der `.3gx`). Füg `%APPDATA%\Stars Deluxe` in die Adressleiste des File
Explorer ein, um dorthin zu kommen.

**Ich habe das Spiel seit dem Fehler neu gestartet.**
Die Logs werden bei jedem Start neu geschrieben, kopier sie also, wenn möglich, vor dem Neustart.
`usum-onescreen.prev.log` neben `usum-onescreen.log` ist das Log der Sitzung davor.

**Was sollte ich niemals anhängen?**
Spieldateien, Spielstände aus dem Spiel von jemand anderem oder Schlüssel.
