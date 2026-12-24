Translated from FAQ.md for Stars Deluxe 0.1.0-beta.35

# Stars Deluxe: domande frequenti e risoluzione dei problemi

Stars Deluxe è un progetto amatoriale gratuito e non ufficiale: un emulatore 3DS modificato, basato
su Azahar, che fa girare la tua copia di Pokémon Ultra Sun su un unico schermo 16:9, con i menu
ridisegnati in HD. Funziona su Android, sui Mac con Apple silicon, su Windows (build della community
di HXW) e su iPhone / iPad (build della community di goldn3). Queste sono le domande che i giocatori
fanno più spesso nei canali di aiuto del Discord, con risposte brevi. I passaggi completi per
l'installazione sono in [PLAYING.it.md](PLAYING.it.md); quando questa pagina e PLAYING.it.md non
concordano, ha ragione PLAYING.it.md.

## 1. Procurarsi i file

**Stars Deluxe include il gioco?**
No. Stars Deluxe non contiene file di gioco e non li fornisce né rimanda mai a essi. Ti servono la
tua copia di **Pokémon Ultra Sun (USA)** e il suo **aggiornamento v1.2**, entrambi estratti e
decriptati dal tuo 3DS. Possiamo aiutarti solo con file che hai estratto tu.

**Come ottengo il mio gioco e l'aggiornamento v1.2?**
Estraili dal tuo 3DS modificato con GodMode9, seguendo la guida all'estrazione su 3ds.hacks.guide.
Vanno bene sia una cartuccia sia una copia digitale (eShop), purché sia tua. Per l'aggiornamento: se
Ultra Sun sul tuo 3DS è già alla v1.2, estrai semplicemente l'aggiornamento installato; se non lo è,
aggiorna prima il gioco sul tuo 3DS, poi estrailo. Copia entrambi i file sul telefono o sul computer
(va bene un lettore di schede SD; su Android non ti serve affatto un computer).

**Non ho un 3DS. Posso giocare lo stesso?**
No, ci dispiace. Stars Deluxe funziona solo con una copia estratta dal tuo 3DS, e non possiamo
aiutarti a procurarti il gioco in nessun altro modo.

**Quali file avrò alla fine?**
- Il **gioco**: un file `.3ds` o `.cci` da una cartuccia, oppure un `.cia` da una copia digitale. È
  grande, circa 3.6-4 GB.
- L'**aggiornamento v1.2**: sempre un `.cia`, di circa 67 MB, di solito con "Update" e "v1.2" nel
  nome.

Entrambi devono essere decriptati.

**Il mio file di aggiornamento dice v2.2.0. È quello giusto?**
Sì. Alcuni strumenti mostrano l'aggiornamento v1.2 di Ultra Sun come versione 2.2.0. È il file che
ti serve.

**Dice "CIA is encrypted" (il CIA è criptato) o "Encrypted applications are not supported" (le
applicazioni criptate non sono supportate).**
Quel file è ancora criptato. Decriptalo sul tuo 3DS modificato con GodMode9: premi A sul file, poi
"Decrypt file (SD output)"; la copia finisce in `/gm9/out`. Oppure estrailo di nuovo seguendo la
guida all'estrazione su 3ds.hacks.guide. Il perché: il post di Azahar
[game loading changes](https://azahar-emu.org/blog/game-loading-changes/).

**Mi serve anche Azahar o un altro emulatore?**
No. Stars Deluxe è un'app a sé con l'emulatore integrato. Scarica la versione per il tuo dispositivo
solo dalla pagina delle release del progetto:

- Android: `StarsDeluxe-<version>.apk` (l'APK è tutto ciò che ti serve)
- Mac: `StarsDeluxe-<version>-macos-arm64.zip`
- Windows: `StarsDeluxe-<version>-windows.zip`
- iPhone / iPad: `StarsDeluxe-0.1.0-beta.26-ios.ipa` (solo sulla beta.26; le release successive
  arrivano tramite **Check for update** dell'app), oppure `StarsDeluxe-<version>.starsmod` per
  l'app TestFlight

Il file `SHA256SUMS` nella pagina delle release è un elenco di checksum per controllare il tuo
download; non ti serve per giocare.

## 2. Installare l'aggiornamento v1.2

**Come installo l'aggiornamento v1.2?**
- **Android:** completa la configurazione iniziale, poi nella schermata principale dell'app
  **Options (…) > Install CIA file** (Opzioni (…) > Installa file CIA) e scegli il tuo aggiornamento
  v1.2. Tieni libero circa 1 GB e aspetta il messaggio di riuscita. Una volta installato
  l'aggiornamento, Stars Deluxe avvia Ultra Sun da solo.
- **Mac e Windows:** **File > Install Game Update...** (File > Installa aggiornamento del gioco...) e
  scegli il `.cia` dell'aggiornamento (oppure trascina il `.cia` sulla finestra). Poi aggiungi il tuo
  gioco e avvialo.

Vedi [Installazione su Android](PLAYING.it.md#installazione-su-android),
[macOS](PLAYING.it.md#installazione-su-macos-apple-silicon) e
[Windows](PLAYING.it.md#installazione-su-windows-build-della-community).

**Non trovo Install CIA file.**
Probabilmente sei ancora nella configurazione iniziale. Scegli la tua cartella **Applications**
(Applicazioni), tocca **Next** (Avanti) e completa la configurazione; l'opzione si trova in
**Options (…)** nella schermata principale dell'app.

**Ho toccato per installare e non sembra succedere nulla.**
Su Android l'avanzamento dell'installazione compare come notifica. Se non ne vedi nessuna, Stars
Deluxe non ha il permesso di inviare notifiche: attivale nelle impostazioni di Android, in
Settings > Apps > Stars Deluxe > Notifications (Impostazioni > App > Stars Deluxe > Notifiche).
L'installazione continua comunque, quindi resta su quella schermata e aspetta il messaggio di
riuscita. Se si è interrotta, basta installarlo di nuovo.

**Posso semplicemente copiare l'aggiornamento in una cartella?**
No. Copiare il `.cia` da qualche parte non lo installa. Deve passare da **Install CIA file**
(Android) o da **File > Install Game Update...** (Mac e Windows).

**Anche il mio gioco è un .cia. Cosa ci faccio?**
Anche un gioco `.cia` va installato: installa prima il gioco, nello stesso modo dell'aggiornamento,
poi installa l'aggiornamento v1.2. Il gioco richiede molto più spazio libero dell'aggiornamento. Un
gioco `.3ds` o `.cci` non si installa mai: va semplicemente nella cartella dei giochi.

**Windows: ho installato l'aggiornamento ma Stars Deluxe continua a non vederlo.**
Assicurati di averlo installato dentro Stars Deluxe, non in un normale Azahar: i due usano cartelle
dei dati separate. Se hai creato una cartella `user` accanto a `Stars Deluxe.exe` (un'installazione
portatile), è lì che Stars Deluxe tiene i suoi dati.

**Come faccio a sapere se ha funzionato?**
Vedrai la schermata del titolo di Stars Deluxe con il cielo notturno e la sua musica. Se invece parte
il gioco normale, l'aggiornamento non è installato (vedi la sezione 4).

## 3. Il gioco non compare

**Ho installato l'aggiornamento ma nell'elenco non c'è nessun gioco.**
L'aggiornamento v1.2 da solo non compare mai come gioco. L'elenco mostra il file del gioco stesso:

- Su Android, metti il file del gioco (`.3ds`, `.cci` o `.cxi`) direttamente nella cartella che hai
  scelto come **Applications**, non dentro uno zip o una sottocartella. Poi tocca **Select
  Applications Folder** (Seleziona cartella delle applicazioni) e scegli di nuovo quella cartella,
  così l'elenco viene riletto.
- Se il tuo gioco è un `.cia`, va prima installato (vedi la sezione 2).
- Il file deve essere decriptato: un gioco criptato non compare e non si avvia.

**Android dice "Can't use this folder" (Impossibile usare questa cartella).**
Android non permette alle app di usare la radice della memoria. Apri la tua cartella (per esempio
`StarsDeluxe` per la cartella utente, o la cartella con il tuo gioco per **Applications**) e
sceglila dall'interno.

**Quale cartella scelgo come cartella utente?**
Crea una nuova cartella chiamata `StarsDeluxe` nella radice della memoria e usa quella. Non usare la
cartella `3ds` di Azahar, altrimenti le due app condividerebbero salvataggi e impostazioni.

**Mac / Windows: come aggiungo il mio gioco?**
Aggiungilo all'elenco dei giochi. Su Windows, fai doppio clic sull'elenco dei giochi vuoto per
aggiungere la cartella che contiene il gioco, oppure apri il file con **File > Load File...**
(File > Carica file...). Un gioco `.cia` invece si installa (vedi la sezione 2) e poi compare
nell'elenco.

**Resta sul logo con il cielo notturno o su "Starting..." (Avvio in corso...).**
Il gioco sta caricando: dagli un minuto o due. Su Windows, anche "Not Responding" (Non risponde) può
voler dire semplicemente che sta ancora caricando.

**Il gioco si avvia ma resta su uno schermo nero.**
Le cause più comuni, in ordine:

1. L'aggiornamento v1.2 non è installato, oppure il file che hai installato non era l'aggiornamento
   v1.2 di Ultra Sun (vedi la sezione 4).
2. Il gioco o l'aggiornamento è ancora criptato (vedi la sezione 1).
3. Windows: **New 3DS mode** (modalità New 3DS) è disattivata (vedi la sezione 9).
4. La copia estratta è incompleta o danneggiata: estraila di nuovo dal tuo 3DS.

Se non è nessuna di queste, invia un log (sezione 11).

## 4. "Impossibile confermare l'aggiornamento v1.2"

**Su Android ho ricevuto "Impossibile confermare l'aggiornamento v1.2". Cosa significa?**
L'app non ha trovato l'aggiornamento v1.2 di Ultra Sun dove l'emulatore lo installa, quindi Ultra
Sun potrebbe girare come v1.0 (uno schermo nero all'avvio). Il messaggio compare quando l'app si
apre, oppure subito dopo che hai installato un file che non era l'aggiornamento. Molto spesso quel
file era il gioco stesso. L'aggiornamento è un `.cia` a sé di circa 67 MB, di solito con "Update" e
"v1.2" nel nome. Un file di diversi GB è il gioco: mettilo invece nella cartella dei giochi, non va
installato. Poi installa l'aggiornamento con **Install CIA file**, e Stars Deluxe si avvia da solo.
Se sei sicuro che l'aggiornamento sia installato, **Avvia comunque** avvia il gioco (compare quando
il tuo gioco è nell'elenco).

**Ho installato un file da 67 MB e il messaggio compare ancora.**
Controlla che sia l'aggiornamento di **Ultra Sun**. L'aggiornamento di Ultra Moon ha la stessa
dimensione ma non funziona con Ultra Sun. Puoi controllare nella tua cartella utente di Stars
Deluxe, in `sdmc/Nintendo 3DS/<zeros>/<zeros>/title/0004000e/`:

- una cartella chiamata `001b5000` è l'aggiornamento di Ultra Sun (giusto);
- `001b5100` è l'aggiornamento di Ultra Moon (non funziona).

Dentro `001b5000/content`, il file `.app` dell'aggiornamento v1.2 di Ultra Sun è di esattamente
70.115.328 byte.

**E "Impossibile leggere l'aggiornamento v1.2"?**
L'aggiornamento è installato, ma il suo contenuto è ancora criptato, o non è in una forma che
l'emulatore può aprire, quindi il gioco girerebbe come v1.0. Installa una copia funzionante
dell'aggiornamento con **Install CIA file** (sostituisce questa). La migliore è quella estratta dal
tuo 3DS. Quando il tuo gioco è nell'elenco, il messaggio offre anche **Avvia comunque**, per quando
sei sicuro che l'aggiornamento sia a posto.

**Il gioco mostra "Stars Deluxe is not active." (Stars Deluxe non è attivo.)**
Il messaggio completo è "Stars Deluxe is not active. It needs the Pokemon Ultra Sun v1.2 update.
Install the update in the app, then start the game again." (Stars Deluxe non è attivo. Serve
l'aggiornamento v1.2 di Pokemon Ultra Sun. Installa l'aggiornamento nell'app, poi avvia di nuovo il
gioco.) Nel frattempo il gioco normale continua a girare. Installa il tuo aggiornamento v1.2
(sezione 2), anche se l'elenco dei giochi mostra già ver. 1.2, poi avvia di nuovo il gioco.

**Mac / Windows: come posso controllare che l'aggiornamento sia davvero installato?**
Avvia il gioco una volta, poi apri `usum-onescreen.log` nella cartella `sdmc` della tua cartella dei
dati di Stars Deluxe (Windows: `%APPDATA%\Stars Deluxe\sdmc\`). La sua prima riga dice **v2080**
quando l'aggiornamento ha funzionato e **v0** quando no. Se dice ancora v0, controlla la cartella e
la dimensione dell'aggiornamento come sopra. Se sembrano giuste, chiudi l'app, elimina la cartella
`title\0004000e\001b5000` e installa una copia nuova dell'aggiornamento estratta dal tuo 3DS.

## 5. Regione: solo USA

**Quale versione del gioco mi serve?**
**Pokémon Ultra Sun (USA)** con il suo aggiornamento v1.2. Le copie di altre regioni, come la
versione europea, non attivano Stars Deluxe.

**Funziona con Ultra Moon, Sun o Moon?**
No. Funziona solo Pokémon Ultra Sun. Con un altro gioco l'app lo fa girare come un gioco normale,
con la disposizione originale a due schermi e senza menu HD. Se hai entrambi i giochi, estrai Ultra
Sun.

**Posso usare una ROM hack di Ultra Sun?**
No. Stars Deluxe è fatto per Ultra Sun non modificato con il suo aggiornamento v1.2; una hack
probabilmente romperebbe i menu o non attiverebbe affatto Stars Deluxe.

**Posso giocare in un'altra lingua?**
Puoi scegliere la lingua del gioco quando inizi una nuova partita, e il testo del gioco (nomi,
dialoghi, descrizioni) segue quella lingua. I menu HD sono tradotti in spagnolo, francese, tedesco,
italiano e portoghese brasiliano e seguono anch'essi la lingua del gioco; alcuni dei testi più
recenti compaiono ancora in inglese. Il gioco non ha il portoghese, quindi per i menu in portoghese
imposta `language = pt-BR` in `usum-onescreen.ini`. Se giochi in giapponese, coreano o cinese, i
menu HD sono in inglese.

## 6. Comandi e controller

**Come uso il secondo schermo dell'AYN Thor?**
Stars Deluxe è fatto per giocare su un unico schermo: tutto ciò che c'è sullo schermo inferiore del
3DS viene ridisegnato sul display principale, quindi lo schermo piccolo del Thor non viene usato. Se
ti serve lo schermo inferiore del gioco, premi **L + R** per mostrarlo sullo schermo principale
(ciclo: spento, piccolo, grande).

**I pulsanti su schermo non compaiono.**
Compaiono da soli su un telefono senza controller. Con un gamepad (una console portatile come l'AYN
Thor, o un controller collegato) restano nascosti. Per attivarli tu, premi **Back** (Indietro) (o
scorri dal bordo dello schermo) mentre giochi per aprire il menu laterale, poi **Overlay Options >
Show Controller Overlay** (Opzioni overlay > Mostra overlay del controller). Lo stesso interruttore
li nasconde di nuovo.

**Un pulsante è tagliato sul bordo dello schermo, oppure i pulsanti danno fastidio.**
Nello stesso menu laterale, **Overlay Options** ti permette di spostare, ridimensionare e rendere
più trasparenti i pulsanti su schermo; **Reset Overlay** (Ripristina overlay) li rimette dov'erano
all'inizio. **Controlli a schermo sopra i menu**, sempre nelle
opzioni dell'overlay, decide se i pulsanti restano sopra i menu HD (attivo per impostazione
predefinita).

**I pulsanti integrati della mia console portatile (AYN Thor, Retroid e altre) non funzionano.**
Assegnali in **Settings > Gamepad** (Impostazioni > Gamepad) (premi ogni pulsante quando
richiesto). Controlla anche che la tua cartella utente di Stars Deluxe sia la sua cartella
`StarsDeluxe`, non la cartella `3ds` di Azahar: se le due app condividono una cartella, condividono
le impostazioni, comandi compresi.

**Posso usare un controller su Mac o Windows?**
Sì, i controller Xbox e altri funzionano. Configura il tuo in **Controls > Input** (Controlli >
Input) nelle impostazioni: su Windows **Emulation > Configure...** (Emulazione > Configura...), su
Mac **Stars Deluxe > Settings...** (Stars Deluxe > Impostazioni...) (Cmd+,). Puoi anche giocare con
la tastiera.

**Cosa fa ciascun pulsante?**
La tabella completa è in [Comandi](PLAYING.it.md#comandi). Quelli su cui i giocatori chiedono di
più:

- **X**: il menu. **R + Y** nel mondo di gioco: salvataggio rapido.
- **L + R** (tastiera Mac: **F9**): mostra lo schermo inferiore del gioco.
- **ZL**: tocca lo schermo inferiore nel punto del cursore; il C-stick lo muove.
- Pokémon Refresh: tieni premuto **ZL** e muovi il C-stick per accarezzare o spazzolare; **Y** apre
  il vassoio dei Poké Bean; **B** esce.

**Posso toccare lo schermo del telefono?**
Sulla maggior parte delle schermate HD sì: i comandi di lotta e le mosse, il menu X, la squadra e i
pulsanti della schermata Info, la Borsa, i Box del PC, gli elenchi del Pokédex, i negozi e altro.
L'elenco completo è in [Limiti noti](PLAYING.it.md#limiti-noti). Altrove usa i pulsanti su
schermo. Il gioco si gioca solo in orizzontale.

## 7. Prestazioni: risoluzione, Vulkan o OpenGL, profili

**Quanto dovrebbe andare veloce?**
Il mondo di gioco gira a 60 fps; lotte e menu girano ai 30 fps del gioco, come nel gioco originale.
Il mondo di gioco a 60 fps richiede circa il doppio della potenza dell'originale, ed è per questo
che un telefono di fascia media può sembrare lento.

**Rallenta. Cosa aiuta di più?**
Prova questi passaggi in ordine, poi riavvia il gioco:

1. Abbassa la risoluzione: **Settings > Graphics > Internal Resolution** (Impostazioni > Grafica >
   Risoluzione interna) a 1x o 2x (Mac e Windows: **Graphics > Enhancements** nelle impostazioni).
2. Disattiva il filtro delle texture (anche Anime4K).
3. Imposta `fps60 = off` in `usum-onescreen.ini` per avere i 30 fps originali del gioco ovunque. Il
   file si trova nella cartella `sdmc` della tua cartella utente di Stars Deluxe (Android:
   `StarsDeluxe/sdmc/usum-onescreen.ini`; Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Con
   `fps60 = off`, il clock della CPU emulata può scendere al 100%.

Il mondo di gioco a 60 fps (`fps60 = field`) richiede il clock della CPU emulata al 200% e una
risoluzione di 4x o inferiore. Vedi [Impostazioni](PLAYING.it.md#impostazioni-usum-onescreenini) e
[Prestazioni](PLAYING.it.md#prestazioni-ayn-thor-risoluzione-4x).

**Vulkan o OpenGL?**
Usa quello che va meglio sul tuo dispositivo.

- **Android:** **Settings > Graphics > Graphics API** (Impostazioni > Grafica > API grafica). Di
  solito Vulkan è adatto ai telefoni e alle console portatili Snapdragon (Adreno). Sui telefoni con
  Mali (molti chip MediaTek) provali entrambi e tieni il più veloce. Se l'app si chiude
  **mentre il gioco è in esecuzione** con Vulkan, passa da sola a OpenGL ES e te lo dice (Android 11
  e successivi); se la chiudi tu prima, questo non succede più. Puoi tornare indietro nella stessa
  impostazione.
- **Windows:** **Emulation > Configure... > Graphics** (Emulazione > Configura... > Grafica). Di
  solito Vulkan è il più veloce. Sui chip grafici più vecchi OpenGL può essere quello che funziona;
  se un avvio con Vulkan chiude l'app, l'avvio successivo usa OpenGL e te lo dice.

**Perché l'app ha scelto impostazioni basse sul mio telefono?**
Stars Deluxe sceglie le impostazioni grafiche di partenza in base al dispositivo. I telefoni con una
GPU di fascia inferiore a quella dell'AYN Thor (Adreno più vecchie, Mali più vecchie, PowerVR)
partono a 2x (1x sui più deboli) senza filtro delle texture, alcuni con OpenGL ES, e i telefoni meno
potenti partono con il mondo di gioco ai 30 fps originali del gioco. Un valore che imposti tu resta.
Vedi [Requisiti consigliati](PLAYING.it.md#requisiti-consigliati).

**Il mondo 3D sembra squadrato, non in HD.**
La parte in HD sono i menu e le schermate di lotta. Il mondo 3D segue la risoluzione
dell'emulatore: alza **Internal Resolution** (prova 2x o 3x) e attiva un filtro delle texture se il
tuo dispositivo regge.

**Volti e vestiti hanno macchie o blocchi neri.**
Attiva **Settings > Graphics > Accurate Multiplication** (Impostazioni > Grafica > Moltiplicazione
accurata; Mac e Windows: **Graphics > Advanced > Accurate multiplication** nelle impostazioni) e
riavvia il gioco. Su alcuni telefoni può rendere il gioco un po' più lento.

**Va a scatti la prima volta che vado in un posto nuovo.**
L'emulatore sta compilando gli shader la prima volta che vede un effetto. Diventa più fluido man
mano che giochi, e gli stessi luoghi e le stesse lotte sono più veloci la seconda volta. Anche la
prima lotta contro un Pokémon selvatico dopo l'avvio dell'app può scattare brevemente.

**La musica va lenta.**
Significa che il gioco gira un po' sotto la piena velocità: l'emulatore rallenta il suono invece di
lasciarlo gracchiare. Abbassa la risoluzione o imposta `fps60 = off`.

**C'è una sfocatura morbida o una foschia nel mondo di gioco.**
È la sfocatura di profondità di campo del gioco stesso, non un bug; si nota di più alle risoluzioni
alte. Se vedi un bordo sdoppiato lungo i bordi dello schermo, `edge_blur = off` in
`usum-onescreen.ini` salta la sfocatura dei bordi del gioco (sperimentale).

## 8. Salvataggi: spostarli tra dispositivi

**Dov'è il mio salvataggio?**
È un unico file chiamato `main`, nella cartella dell'app, in
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/`. Per aprire la cartella:

- **Android:** tieni premuto sul gioco e scegli **Open Save Data Folder** (Apri cartella
  dei dati di salvataggio).
- **Mac e Windows:** nell'elenco dei giochi, fai clic destro su Ultra Sun e scegli **Open > Save
  Data Location** (Apri > Posizione dei dati di salvataggio).

**Come sposto il mio salvataggio su un altro dispositivo?**
1. Sul nuovo dispositivo, avvia il gioco una volta e salva, così la cartella dei salvataggi esiste.
2. Chiudi Stars Deluxe su entrambi i dispositivi.
3. Fai una copia del `main` che c'è già sul nuovo dispositivo, poi copiaci sopra il tuo `main`.
4. Avvia il gioco e scegli Continue (Continua).

I salvataggi si spostano tra la versione Android e quella Mac, e su Windows la cartella dei
salvataggi è la stessa. Passaggi completi:
[Porta il tuo salvataggio](PLAYING.it.md#porta-il-tuo-salvataggio).

**Posso continuare il mio salvataggio del 3DS?**
Sì, con un backup del tuo salvataggio di Ultra Sun fatto con un gestore di salvataggi come
Checkpoint o JKSM. È lo stesso singolo file `main` (445.440 byte), niente da convertire. Deve
essere un salvataggio di Ultra Sun: Ultra Moon è un gioco diverso.

**Posso riportare il mio salvataggio sul 3DS?**
Il salvataggio resta un normale salvataggio di Ultra Sun: Stars Deluxe cambia quello che vedi, mai
il file di salvataggio. Copia `main` fuori dalla stessa cartella e ripristinalo con il tuo gestore
di salvataggi. Il ripristino su un vero 3DS non è stato testato, quindi tieni il backup originale
del 3DS finché non hai controllato il gioco sulla console.

**Si spostano anche gli stati di salvataggio?**
Sposta il salvataggio del gioco (`main`), non gli stati di salvataggio. Uno stato di salvataggio è
legato alla build di Stars Deluxe che lo ha creato, quindi una build più recente potrebbe non
caricarlo.

**Aggiornare Stars Deluxe cancella il mio salvataggio?**
No. I tuoi salvataggi stanno nella tua cartella utente, non nell'app: installa il nuovo APK sopra
quello vecchio (non disinstallare prima), sostituisci l'app per Mac, oppure decomprimi la nuova
versione per Windows sopra la vecchia cartella. In ogni caso, fai un backup di `main` prima di ogni
aggiornamento.

**Posso usare il salvataggio di qualcun altro?**
No. Non scaricare né condividere mai i salvataggi di altre persone.

## 9. Mac, Windows e iPhone / iPad

**Quali Mac funzionano?**
Un Mac con Apple silicon (M1 o successivo) e macOS 13.4 (Ventura) o successivo. I Mac Intel non
sono supportati.

**Mac: non si apre.**
L'app non è firmata da un account sviluppatore Apple, quindi il primo avvio viene bloccato: apri
System Settings > Privacy & Security (Impostazioni di Sistema > Privacy e sicurezza) e fai clic su
"Open Anyway" (Apri comunque) sotto il messaggio su Stars Deluxe (compare dopo che hai provato ad
aprire l'app una volta). macOS lo chiede ancora una volta dopo che hai sostituito l'app con una
nuova versione. Se macOS dice che l'app "is damaged" (è danneggiata), esegui
`xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` in Terminal (Terminale). Se si
chiude ancora da sola, vedi
[Installazione su macOS](PLAYING.it.md#installazione-su-macos-apple-silicon) per il rapporto
sull'arresto anomalo e il log da allegare.

**Esiste una versione per Windows?**
Sì: una build della community di HXW (Waysel07 su GitHub). Serve Windows 10 o 11 a 64 bit e una
GPU con Vulkan o OpenGL 4.3. È un'app a sé (Azahar con la mod integrata), quindi non mettere lo zip
o i suoi file nella cartella `mods` o `load` di Azahar. Decomprimila dove vuoi (per esempio
`C:\Games`) e avvia `Stars Deluxe.exe`. È stata testata meno di Android e Mac. Passaggi:
[Installazione su Windows](PLAYING.it.md#installazione-su-windows-build-della-community).

**Windows dice "Windows protected your PC" (PC protetto da Windows), oppure il mio antivirus la
blocca.**
La build non è firmata. Per SmartScreen, fai clic su **More info > Run anyway** (Ulteriori
informazioni > Esegui comunque) (serve solo la prima volta). Per un avviso dell'antivirus, controlla
il tuo download con il file `SHA256SUMS` della pagina delle release e aggiungi un'eccezione per la
cartella di Stars Deluxe.

**Windows: il gioco si chiude o torna al gioco normale dopo qualche secondo.**
Attiva **New 3DS mode**: **Emulation > Configure... > System** (Emulazione > Configura... >
Sistema) (se è disattivata, te lo chiede anche Stars Deluxe). Ultra Sun può avere anche una sua
impostazione: fai clic destro sul gioco nell'elenco > **Properties** (Proprietà) > **System**
(Sistema). Stars Deluxe ha bisogno della memoria extra del New 3DS.

**Windows: come gioco a schermo intero?**
Premi **F11**; per uscire, F11 o Esc.

**Windows: dove sono i miei file?**
In `%APPDATA%\Stars Deluxe` (incollalo nella barra degli indirizzi di File Explorer (Esplora file)),
separati da qualsiasi Azahar tu abbia. Una cartella `user` accanto a `Stars Deluxe.exe`, creata
prima del primo avvio, tiene invece tutto accanto all'exe.

**Funziona su Linux o sullo Steam Deck?**
Non ufficialmente. Alcuni giocatori hanno segnalato che la build per Windows funziona tramite
Proton, e l'app Android in Waydroid con **Graphics API: OpenGL ES**, più lenta che su un telefono.
Vedi
[Non supportato, ma segnalato funzionante](PLAYING.it.md#non-supportato-ma-segnalato-funzionante).

**Posso giocare su iPhone o iPad?**
Sì, con l'app della community di goldn3. Richiede iOS 16 o successivo. Ci sono due modi per
installarla:

- **TestFlight, senza computer:** installa l'app Stars Emulator da TestFlight, poi importaci il
  `StarsDeluxe-<version>.starsmod` della release.
- **Sideload:** installa `StarsDeluxe-0.1.0-beta.26-ios.ipa` (l'app Stars Deluxe) dalla pagina
  della release beta.26 con il tuo strumento di sideload. Il mod è già incluso, e le release
  successive arrivano tramite **Check for update** (Cerca aggiornamenti) dell'app.

Il link di TestFlight e la guida completa passo passo sono in #ios-installation-guide sul Discord.

**Come porto il mio salvataggio su iPhone o iPad?**
Apri il gioco una volta, poi chiudilo. Tieni premuto sul gioco e scegli **Import Save**, oppure
**Import from Browser** per inviare il salvataggio da un computer sulla stessa rete Wi-Fi.

**La build per iPhone / iPad ha bisogno del JIT?**
Funziona molto meglio con il JIT attivo. Su iOS 27 l'app può attivarlo da sola: esegui
l'abbinamento una volta con il codice che mostra e attiva LocalDevVPN; la prima volta scarica
l'immagine disco per sviluppatori di Apple (circa 20 MB). Sulle versioni di iOS più vecchie, usa
StikDebug.

## 10. Mystery Gift: i server sono offline

**Posso usare Mystery Gift?**
Non via Internet: Nintendo ha chiuso i server online del 3DS ad aprile 2024, quindi Mystery Gift via
Internet non può collegarsi e non c'è niente da ricevere. Vedi
[Limiti noti](PLAYING.it.md#limiti-noti).

**Potete condividere Pokémon evento o doni?**
No. Stars Deluxe non include né condivide alcun file di gioco, e questo vale anche per i doni.

**Posso usare il QR Scanner?**
Non su Android: l'app non supporta la fotocamera. Su Mac e Windows dovrebbe funzionare, ma non è
testato: salva il codice QR come immagine, poi nelle impostazioni, in **System > Camera** (Sistema >
Fotocamera), imposta **Camera Image Source** (Origine immagine fotocamera) su **Still Image**
(Immagine fissa) e scegli il file. Il pulsante QR Scanner resta nel menu X.

## 11. Come inviare un log

**Dove segnalo un bug?**
Nella pagina GitHub Issues di questo progetto (il modulo "Bug report" (Segnalazione bug)),
oppure in #bug-reports sul Discord (per Windows, metti "Windows" nel titolo). Non ad Azahar: i suoi
sviluppatori non supportano questa build modificata. Indica il dispositivo, la versione dell'app,
cosa hai fatto e cosa hai visto; uno screenshot o una breve clip aiuta.

**Android: come ottengo i log?**
Mentre il gioco è in esecuzione, premi **Back** (o scorri dal bordo dello schermo) per aprire il
menu di gioco e scegli **Esporta log**. Salva un unico zip,
`report-<date>-<time>.zip`, nella cartella `reports` dentro la tua cartella utente di Stars Deluxe
(aprila con l'app File del telefono). Contiene i log e le impostazioni, nessun salvataggio. Pubblica
quello zip.

**Android: l'app si chiude prima che io riesca a raggiungere quel menu.**
Invia direttamente i file dalla tua cartella utente di Stars Deluxe: `log/azahar_log.txt`,
`log/azahar_log.old.txt` e `sdmc/usum-onescreen.log`. Ogni avvio sposta il log dell'ultima
esecuzione in `.old`, quindi prendili subito dopo il crash. Se l'app si è chiusa durante l'avvio,
`log/azahar_log.crash.txt` è quello che contiene il crash.

**Mac: quali file?**
`usum-onescreen.log` e `usum-onescreen.ini` da
`~/Library/Application Support/Stars Deluxe/sdmc/`, e `azahar_log.txt` dalla sua cartella `log/`.
Se l'app si chiude da sola, anche la voce "azahar" più recente nei Crash Reports (rapporti sugli
arresti anomali) dell'app Console.

**Windows: quali file?**
`%APPDATA%\Stars Deluxe\log\azahar_log.txt` e `%APPDATA%\Stars Deluxe\sdmc\usum-onescreen.log`
(nella cartella `sdmc`, non accanto al `.3gx`). Incolla `%APPDATA%\Stars Deluxe` nella barra degli
indirizzi di File Explorer per arrivarci.

**Ho riavviato il gioco dopo che si è verificato il bug.**
I log vengono riscritti a ogni avvio, quindi, quando puoi, copiali prima di riavviare.
`usum-onescreen.prev.log`, accanto a `usum-onescreen.log`, è il log della sessione precedente.

**Cosa non devo mai allegare?**
File di gioco, salvataggi del gioco di qualcun altro o chiavi.
