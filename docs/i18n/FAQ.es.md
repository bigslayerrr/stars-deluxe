Translated from FAQ.md for Stars Deluxe 0.1.0-beta.35

# Preguntas frecuentes y solución de problemas de Stars Deluxe

Stars Deluxe es un proyecto de fans gratuito y no oficial: un emulador de 3DS modificado, basado en
Azahar, que ejecuta tu propia copia de Pokémon Ultra Sun en una sola pantalla 16:9, con los menús
redibujados en HD. Funciona en Android, en Mac con Apple silicon, en Windows (versión de la comunidad
hecha por HXW) y en iPhone / iPad (versión de la comunidad hecha por goldn3). Estas son las preguntas
que más hacen los jugadores en los canales de ayuda del Discord, con respuestas breves. Los pasos
completos de instalación están en [PLAYING.es.md](PLAYING.es.md); si esta página y PLAYING.md no
coinciden, lo correcto es lo que dice PLAYING.md.

## 1. Conseguir los archivos

**¿Stars Deluxe incluye el juego?**
No. Stars Deluxe no contiene archivos del juego y nunca los proporciona ni enlaza a ellos. Necesitas tu
propio **Pokémon Ultra Sun (USA)** y su **actualización v1.2**, los dos volcados y descifrados desde tu
propia 3DS. Solo podemos ayudarte con archivos que hayas volcado tú.

**¿Cómo consigo mi juego y la actualización v1.2?**
Vuélcalos desde tu propia 3DS modificada con GodMode9, siguiendo la guía de volcado de
3ds.hacks.guide. Valen tanto un cartucho como una copia digital (eShop), siempre que sea tuya. Para la
actualización: si Ultra Sun ya está en la v1.2 en tu 3DS, solo tienes que volcar la actualización
instalada; si no lo está, actualiza primero el juego en tu 3DS y luego vuélcala. Copia los dos
archivos a tu móvil o tu ordenador (sirve un lector de tarjetas SD; en Android no necesitas ningún
ordenador).

**No tengo una 3DS. ¿Puedo jugar igualmente?**
No, lo siento. Stars Deluxe solo funciona con una copia volcada desde tu propia 3DS, y no podemos
ayudar a conseguir el juego de ninguna otra forma.

**¿Con qué archivos me quedo al final?**
- El **juego**: un archivo `.3ds` o `.cci` de un cartucho, o un `.cia` de una copia digital. Es grande,
  de unos 3.6-4 GB.
- La **actualización v1.2**: siempre un `.cia`, de unos 67 MB, normalmente con "Update" y "v1.2" en el
  nombre.

Los dos tienen que estar descifrados.

**Mi archivo de actualización dice v2.2.0. ¿Es el correcto?**
Sí. Algunas herramientas muestran la actualización v1.2 de Ultra Sun como versión 2.2.0. Ese es el
archivo que necesitas.

**Aparece "CIA is encrypted" (el CIA está cifrado) o "Encrypted applications are not supported" (no
se admiten aplicaciones cifradas).**
Ese archivo sigue cifrado. Descífralo en tu propia 3DS modificada con GodMode9: pulsa A sobre el
archivo y luego "Decrypt file (SD output)"; la copia se guarda en `/gm9/out`. O vuelve a volcarlo
siguiendo la guía de volcado de 3ds.hacks.guide. El porqué: la entrada
[game loading changes](https://azahar-emu.org/blog/game-loading-changes/) de Azahar.

**¿Necesito también Azahar u otro emulador?**
No. Stars Deluxe es una app independiente con el emulador integrado. Descarga la versión para tu
dispositivo solo desde la página de versiones (releases) del proyecto:

- Android: `StarsDeluxe-<version>.apk` (el APK es lo único que necesitas)
- Mac: `StarsDeluxe-<version>-macos-arm64.zip`
- Windows: `StarsDeluxe-<version>-windows.zip`
- iPhone / iPad: `StarsDeluxe-0.1.0-beta.26-ios.ipa` (solo en la beta.26; las versiones posteriores
  llegan desde **Check for update** (Buscar actualización) en la app), o
  `StarsDeluxe-<version>.starsmod` para la app de TestFlight

El archivo `SHA256SUMS` de la página de versiones es una lista de sumas de verificación para comprobar
tu descarga; no lo necesitas para jugar.

## 2. Instalar la actualización v1.2

**¿Cómo instalo la actualización v1.2?**
- **Android:** termina la configuración inicial y luego, en la pantalla de inicio de la app, **Options
  (…) > Install CIA file** (Opciones (…) > Instalar archivo CIA) y elige tu actualización v1.2. Deja
  libre aproximadamente 1 GB y espera al mensaje de que se ha instalado correctamente. Cuando la
  actualización esté instalada, Stars Deluxe arranca Ultra Sun por sí sola.
- **Mac y Windows:** **File > Install Game Update...** (Archivo > Instalar actualización del juego...)
  y elige el `.cia` de la actualización (o arrastra el `.cia` a la ventana). Luego añade tu juego y
  arráncalo.

Mira [Instalar en Android](PLAYING.es.md#instalar-en-android),
[macOS](PLAYING.es.md#instalar-en-macos-apple-silicon) y
[Windows](PLAYING.es.md#instalar-en-windows-versión-de-la-comunidad).

**No encuentro Install CIA file.**
Seguramente sigues en la configuración inicial. Elige tu carpeta **Applications** (Aplicaciones), toca
**Next** (Siguiente) y termina la configuración; la opción está en **Options (…)** en la pantalla de
inicio de la app.

**He tocado instalar y parece que no pasa nada.**
En Android, el progreso de la instalación aparece como una notificación. Si no ves ninguna, Stars
Deluxe no tiene permiso para enviar notificaciones: actívalas en Settings > Apps > Stars Deluxe >
Notifications (Ajustes > Aplicaciones > Stars Deluxe > Notificaciones) de Android. La instalación
sigue igualmente, así que quédate en esa pantalla y espera al mensaje de que se ha instalado
correctamente. Si se interrumpió, vuelve a instalarla sin más.

**¿Puedo simplemente copiar la actualización en una carpeta?**
No. Copiar el `.cia` en algún sitio no lo instala. Tiene que pasar por **Install CIA file** (Android) o
**File > Install Game Update...** (Mac y Windows).

**Mi juego también es un .cia. ¿Qué hago con él?**
Un juego `.cia` también hay que instalarlo: instala primero el juego, igual que la actualización, y
luego instala la actualización v1.2. El juego necesita mucho más espacio libre que la actualización.
Un juego `.3ds` o `.cci` nunca se instala: basta con ponerlo en tu carpeta de juegos.

**Windows: he instalado la actualización, pero Stars Deluxe sigue sin verla.**
Asegúrate de que la instalaste dentro de Stars Deluxe y no en un Azahar normal: los dos guardan sus
datos en carpetas separadas. Si creaste una carpeta `user` al lado de `Stars Deluxe.exe` (una
instalación portable), ahí es donde Stars Deluxe guarda sus datos.

**¿Cómo sé si ha funcionado?**
Verás la pantalla de título de Stars Deluxe con el cielo nocturno y su propia música. Si en su lugar
arranca el juego normal, la actualización no está instalada (mira la sección 4).

## 3. El juego no aparece

**He instalado la actualización, pero no hay ningún juego en la lista.**
La actualización v1.2 por sí sola nunca aparece como un juego. La lista muestra el propio archivo del
juego:

- En Android, pon tu archivo del juego (`.3ds`, `.cci` o `.cxi`) directamente en la carpeta que
  elegiste como **Applications**, no dentro de un zip ni de una subcarpeta. Luego toca **Select
  Applications Folder** (Seleccionar carpeta de aplicaciones) y vuelve a elegir esa carpeta para que
  la lista se lea de nuevo.
- Si tu juego es un `.cia`, primero hay que instalarlo (mira la sección 2).
- El archivo tiene que estar descifrado: un juego cifrado no aparece ni arranca.

**Android dice "Can't use this folder" (No se puede usar esta carpeta).**
Android no deja que las apps usen la raíz de tu almacenamiento. Abre tu carpeta (por ejemplo
`StarsDeluxe` para la carpeta de usuario, o la carpeta con tu juego para **Applications**) y elígela
desde dentro.

**¿Qué carpeta elijo como carpeta de usuario?**
Crea una carpeta nueva llamada `StarsDeluxe` en la raíz de tu almacenamiento y usa esa. No uses la
carpeta `3ds` de Azahar, o las dos apps compartirían partidas guardadas y ajustes.

**Mac / Windows: ¿cómo añado mi juego?**
Añádelo a la lista de juegos. En Windows, haz doble clic en la lista de juegos vacía para añadir la
carpeta que contiene tu juego, o abre el archivo con **File > Load File...** (Archivo > Cargar
archivo...). Un juego `.cia`, en cambio, se instala (mira la sección 2) y después aparece en la lista.

**Se queda en el logo del cielo nocturno o en "Starting..." (Iniciando...).**
El juego está cargando: dale un minuto o dos. En Windows, "Not Responding" (No responde) también puede
significar simplemente que sigue ocupado cargando.

**El juego arranca, pero se queda en una pantalla negra.**
Las causas más habituales, por orden:

1. La actualización v1.2 no está instalada, o el archivo que instalaste no era la actualización v1.2
   de Ultra Sun (mira la sección 4).
2. El juego o la actualización siguen cifrados (mira la sección 1).
3. Windows: **New 3DS mode** (modo New 3DS) está desactivado (mira la sección 9).
4. El volcado está incompleto o dañado: vuelve a volcarlo desde tu propia 3DS.

Si no es nada de eso, envía un registro (sección 11).

## 4. "No se pudo confirmar la actualización v1.2"

**En Android apareció "No se pudo confirmar la actualización v1.2". ¿Qué significa?**
La app no encontró la actualización v1.2 de Ultra Sun donde el emulador la instala, así que Ultra Sun
podría ejecutarse como v1.0 (una pantalla negra al empezar). Lo muestra al abrir la app, o justo después
de que instales un archivo que no era la actualización. Casi siempre ese archivo era el propio juego. La
actualización es su propio `.cia` de unos 67 MB, normalmente con "Update" y "v1.2" en el nombre. Un
archivo de varios GB es el juego: ese ponlo en tu carpeta de juegos, no hace falta instalarlo. Luego
instala la actualización con **Install CIA file**, y Stars Deluxe arranca por sí sola. Si estás seguro de
que la actualización está instalada, **Iniciar igualmente** arranca el juego (aparece cuando tu juego
está en la lista).

**He instalado un archivo de 67 MB y sigue apareciendo.**
Comprueba que sea la actualización de **Ultra Sun**. La actualización de Ultra Moon tiene el mismo
tamaño, pero no funciona con Ultra Sun. Puedes comprobarlo en tu carpeta de usuario de Stars Deluxe,
en `sdmc/Nintendo 3DS/<zeros>/<zeros>/title/0004000e/`:

- una carpeta llamada `001b5000` es la actualización de Ultra Sun (correcta);
- `001b5100` es la actualización de Ultra Moon (no funciona).

Dentro de `001b5000/content`, el archivo `.app` de la actualización v1.2 de Ultra Sun ocupa
exactamente 70.115.328 bytes.

**¿Y "No se puede leer la actualización v1.2"?**
La actualización se instaló, pero su contenido sigue cifrado, o no está en un formato que el emulador
pueda abrir, así que el juego se ejecutaría como v1.0. Instala una copia de la actualización que
funcione con **Install CIA file** (sustituye a esta). La mejor es una volcada desde tu propia 3DS.
Cuando tu juego está en la lista, el mensaje también ofrece **Iniciar igualmente**, por si estás seguro
de que la actualización está bien.

**El juego muestra "Stars Deluxe is not active." (Stars Deluxe no está activo).**
El mensaje completo es "Stars Deluxe is not active. It needs the Pokemon Ultra Sun v1.2 update.
Install the update in the app, then start the game again." (Stars Deluxe no está activo. Necesita la
actualización v1.2 de Pokémon Ultra Sun. Instala la actualización en la app y vuelve a iniciar el
juego). Mientras tanto, el juego normal sigue funcionando. Instala tu actualización v1.2 (sección 2),
aunque la lista de juegos ya muestre ver. 1.2, y vuelve a iniciar el juego.

**Mac / Windows: ¿cómo puedo comprobar que la actualización está instalada de verdad?**
Arranca el juego una vez y abre `usum-onescreen.log` en la carpeta `sdmc` de tu carpeta de datos de
Stars Deluxe (Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Su primera línea dice **v2080** si la
actualización ha funcionado y **v0** si no. Si sigue diciendo v0, comprueba la carpeta y el tamaño de
la actualización como se explica arriba. Si parecen correctos, cierra la app, borra la carpeta
`title\0004000e\001b5000` e instala una copia nueva de la actualización volcada desde tu propia 3DS.

## 5. Región: solo EE. UU.

**¿Qué versión del juego necesito?**
**Pokémon Ultra Sun (USA)** con su actualización v1.2. Las copias de otras regiones, como la versión
europea, no activan Stars Deluxe.

**¿Funciona con Ultra Moon, Sun o Moon?**
No. Solo funciona Pokémon Ultra Sun. Con otro juego, la app lo ejecuta como un juego normal, con la
disposición original de dos pantallas y sin menús HD. Si tienes los dos juegos, vuelca Ultra Sun.

**¿Puedo usar un ROM hack de Ultra Sun?**
No. Stars Deluxe está hecho para Ultra Sun sin modificar con su actualización v1.2; lo más probable
es que un hack rompa los menús o que ni siquiera active Stars Deluxe.

**¿Puedo jugar en otro idioma?**
Puedes elegir el idioma del juego al empezar una partida nueva, y el texto propio del juego (nombres,
diálogos, descripciones) lo sigue. Los menús HD están traducidos al español, francés, alemán, italiano
y portugués de Brasil y también siguen el idioma del juego; algunos de los textos más nuevos todavía
aparecen en inglés. El juego no tiene portugués, así que para tener los menús en portugués pon
`language = pt-BR` en `usum-onescreen.ini`. Si juegas en japonés, coreano o chino, los menús HD
están en inglés.

## 6. Controles y mandos

**¿Cómo uso la segunda pantalla de la AYN Thor?**
Stars Deluxe está hecho para jugar en una sola pantalla: todo lo de la pantalla inferior de la 3DS se
redibuja en la pantalla principal, así que la pantalla pequeña de la Thor no se usa. Si necesitas la
propia pantalla inferior del juego, pulsa **L + R** para mostrarla en la pantalla principal (va
pasando por desactivada, pequeña, grande).

**No aparecen mis botones en pantalla.**
Aparecen solos en un móvil sin mando. Con un mando (el de una consola portátil como la AYN Thor, o uno
conectado) se quedan ocultos. Para activarlos tú, pulsa **Back** (Atrás) (o desliza desde el borde de
la pantalla) mientras juegas para abrir el menú lateral y luego **Overlay Options > Show Controller
Overlay** (Opciones de superposición > Mostrar controles en pantalla). El mismo interruptor vuelve a
ocultarlos.

**Un botón queda cortado en el borde de la pantalla, o los botones estorban.**
En el mismo menú lateral, **Overlay Options** te permite mover, cambiar de tamaño y hacer más
transparentes los botones en pantalla; **Reset Overlay** (Restablecer superposición) los devuelve a
su posición inicial. **Controles en pantalla sobre los menús**,
también en las opciones de superposición, decide si los botones se quedan encima de los menús HD
(activado por defecto).

**Los botones integrados de mi consola portátil (AYN Thor, Retroid y otras) no funcionan.**
Asígnalos en **Settings > Gamepad** (Ajustes > Mando) (pulsa cada botón cuando te lo pida).
Comprueba también que tu carpeta de usuario de Stars Deluxe sea su propia carpeta `StarsDeluxe` y no
la carpeta `3ds` de Azahar: si las dos apps comparten carpeta, comparten ajustes, controles incluidos.

**¿Puedo usar un mando en Mac o Windows?**
Sí, funcionan los mandos de Xbox y otros. Configura el tuyo en **Controls > Input** (Controles >
Entrada) de los ajustes: en Windows **Emulation > Configure...** (Emulación > Configurar...), en Mac
**Stars Deluxe > Settings...** (Stars Deluxe > Ajustes...) (Cmd+,).
También puedes jugar con el teclado.

**¿Qué hace cada botón?**
La tabla completa está en [Controles](PLAYING.es.md#controles). Los que más preguntan los jugadores:

- **X**: el menú. **R + Y** en el mundo: guardado rápido.
- **L + R** (teclado de Mac: **F9**): mostrar la propia pantalla inferior del juego.
- **ZL**: tocar la pantalla inferior en el cursor; la palanca C lo mueve.
- Pokémon Refresh: mantén **ZL** y mueve la palanca C para acariciar o cepillar; **Y** abre la
  bandeja de Poké Bean; **B** sale.

**¿Puedo tocar la pantalla en mi móvil?**
En la mayoría de las pantallas HD, sí: los comandos de combate y los movimientos, el menú X, el Equipo
y los botones de la pantalla de Datos, la Mochila, las Cajas del PC, las listas de la Pokédex, las
tiendas y más. La lista completa está en [Limitaciones conocidas](PLAYING.es.md#limitaciones-conocidas).
En el resto, usa los botones en pantalla. El juego solo se juega en horizontal.

## 7. Rendimiento: resolución, Vulkan u OpenGL, perfiles

**¿A qué velocidad debería ir?**
El mundo va a 60 fps; los combates y los menús van a los 30 fps propios del juego, como en el juego
original. El mundo a 60 fps necesita aproximadamente el doble de potencia que el original, por eso un
móvil de gama media puede ir lento.

**Va lento. ¿Qué es lo que más ayuda?**
Prueba esto por orden y luego reinicia el juego:

1. Baja la resolución: **Settings > Graphics > Internal Resolution** (Ajustes > Gráficos > Resolución
   interna) a 1x o 2x (Mac y Windows: **Graphics > Enhancements** (Gráficos > Mejoras) en los
   ajustes).
2. Desactiva el filtro de texturas (también Anime4K).
3. Pon `fps60 = off` en `usum-onescreen.ini` para tener los 30 fps originales del juego en todas
   partes. El archivo está en la carpeta `sdmc` de tu carpeta de usuario de Stars Deluxe (Android:
   `StarsDeluxe/sdmc/usum-onescreen.ini`; Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Con
   `fps60 = off`, el reloj de la CPU emulada puede bajar al 100%.

El mundo a 60 fps (`fps60 = field`) necesita el reloj de la CPU emulada al 200% y una resolución de
4x o menos. Mira [Ajustes](PLAYING.es.md#ajustes-usum-onescreenini) y
[Rendimiento](PLAYING.es.md#rendimiento-ayn-thor-resolución-4x).

**¿Vulkan u OpenGL?**
Usa el que vaya mejor en tu dispositivo.

- **Android:** **Settings > Graphics > Graphics API** (Ajustes > Gráficos > API gráfica). Vulkan suele
  ir bien en móviles y consolas portátiles con Snapdragon (Adreno). En móviles con Mali (muchos chips
  MediaTek) prueba los dos y quédate con el más rápido. Si la app se cierra **mientras el juego está
  en marcha** con Vulkan, cambia a OpenGL ES por sí sola y te lo dice (Android 11 y posterior);
  cerrarla tú antes de tiempo ya no lo provoca. Puedes volver a cambiarlo en el mismo ajuste.
- **Windows:** **Emulation > Configure... > Graphics** (Emulación > Configurar... > Gráficos). Vulkan
  suele ser el más rápido. En chips gráficos más antiguos, OpenGL puede ser el que funcione; si un
  arranque con Vulkan cierra la app, el siguiente arranque usa OpenGL y te lo dice.

**¿Por qué la app ha elegido ajustes bajos en mi móvil?**
Stars Deluxe elige sus ajustes gráficos iniciales según el dispositivo. Los móviles con una GPU por
debajo de la gama de la AYN Thor (Adreno más antiguas, Mali más antiguas, PowerVR) empiezan a 2x (1x
en los más débiles) sin filtro de texturas, algunos con OpenGL ES, y los móviles menos potentes
empiezan con el mundo a los 30 fps propios del juego. Si pones tú un valor, se mantiene. Mira
[Requisitos recomendados](PLAYING.es.md#requisitos-recomendados).

**El mundo 3D se ve pixelado, no en HD.**
La parte en HD son los menús y las pantallas de combate. El mundo 3D sigue la resolución del
emulador: sube **Internal Resolution** (prueba 2x o 3x) y activa un filtro de texturas si tu
dispositivo lo aguanta.

**Las caras y la ropa tienen manchas o bloques negros.**
Activa **Settings > Graphics > Accurate Multiplication** (Ajustes > Gráficos > Multiplicación
precisa) (Mac y Windows: **Graphics > Advanced > Accurate multiplication** (Gráficos > Avanzado >
Multiplicación precisa) en los ajustes) y reinicia el juego. En algunos móviles puede hacer que el
juego vaya un poco más lento.

**Da tirones la primera vez que voy a un sitio nuevo.**
El emulador está compilando shaders la primera vez que ve un efecto. Va más fluido a medida que
juegas, y los mismos sitios y combates van más rápido la segunda vez. El primer combate contra un
Pokémon salvaje después de abrir la app también puede dar un pequeño tirón.

**La música suena lenta.**
Eso significa que el juego va un poco por debajo de la velocidad completa: el emulador ralentiza el
sonido en vez de dejar que chisporrotee. Baja la resolución o pon `fps60 = off`.

**Hay un desenfoque suave o una neblina en el mundo.**
Es el propio desenfoque de profundidad de campo del juego, no un error; simplemente se nota más con
resoluciones altas. Si ves un borde fantasma a lo largo de los bordes de la pantalla,
`edge_blur = off` en `usum-onescreen.ini` omite el desenfoque de los bordes del juego (experimental).

## 8. Partidas guardadas: pasarlas entre dispositivos

**¿Dónde está mi partida guardada?**
Es un único archivo llamado `main`, en la carpeta de la app, en
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/`. Para abrir la carpeta:

- **Android:** mantén pulsado el juego y elige **Open Save Data Folder** (Abrir carpeta de datos de
  guardado).
- **Mac y Windows:** en la lista de juegos, haz clic derecho en Ultra Sun y elige **Open > Save Data
  Location** (Abrir > Ubicación de los datos de guardado).

**¿Cómo paso mi partida guardada a otro dispositivo?**
1. En el dispositivo nuevo, arranca el juego una vez y guarda, para que exista la carpeta de partidas
   guardadas.
2. Cierra Stars Deluxe en los dos dispositivos.
3. Haz una copia del `main` que ya está en el dispositivo nuevo y luego copia tu `main` encima.
4. Arranca el juego y elige Continue (Continuar).

Las partidas se pueden pasar entre las versiones de Android y Mac, y la carpeta de partidas guardadas
es la misma en Windows. Pasos completos:
[Trae tu propia partida guardada](PLAYING.es.md#trae-tu-propia-partida-guardada).

**¿Puedo continuar mi partida de la 3DS?**
Sí, con una copia de seguridad de tu propia partida de Ultra Sun hecha con un gestor de partidas como
Checkpoint o JKSM. Es el mismo archivo único `main` (445.440 bytes), sin nada que convertir. Tiene que
ser una partida de Ultra Sun: Ultra Moon es un juego distinto.

**¿Puedo volver a llevar mi partida a mi 3DS?**
La partida sigue siendo una partida normal de Ultra Sun: Stars Deluxe cambia lo que ves, nunca el
archivo de guardado. Copia `main` desde la misma carpeta y restáuralo con tu gestor de partidas.
Restaurarla en una 3DS real no se ha probado, así que conserva la copia de seguridad original de tu
3DS hasta que hayas comprobado el juego en la consola.

**¿Los estados guardados (save states) también se pueden pasar?**
Pasa la partida guardada del juego (`main`), no los estados guardados. Un estado guardado está ligado
a la compilación de Stars Deluxe que lo creó, así que puede que una compilación más nueva no lo cargue.

**¿Actualizar Stars Deluxe borra mi partida guardada?**
No. Tus partidas guardadas están en tu carpeta de usuario, no en la app: instala el APK nuevo encima
del antiguo (no desinstales antes), sustituye la app de Mac o descomprime la versión nueva de Windows
encima de la carpeta antigua. Aun así, haz una copia de seguridad de `main` antes de cada
actualización.

**¿Puedo usar la partida guardada de otra persona?**
No. Nunca descargues ni compartas partidas guardadas de otras personas.

## 9. Mac, Windows y iPhone / iPad

**¿Qué Mac funcionan?**
Un Mac con Apple silicon (M1 o posterior) y macOS 13.4 (Ventura) o posterior. Los Mac con Intel no son
compatibles.

**Mac: no se abre.**
La app no está firmada con una cuenta de desarrollador de Apple, así que el primer inicio se bloquea:
abre System Settings > Privacy & Security (Ajustes del Sistema > Privacidad y seguridad) y haz clic en
"Open Anyway" (Abrir igualmente) debajo del mensaje de Stars Deluxe (aparece después de haber
intentado abrir la app una vez). macOS lo vuelve a pedir una vez más cuando sustituyes la app por una
versión nueva. Si macOS dice que la app "is damaged" (está dañada), ejecuta
`xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` en Terminal. Si aun así se cierra
sola, mira [Instalar en macOS](PLAYING.es.md#instalar-en-macos-apple-silicon) para saber qué informe
de fallos y qué registro adjuntar.

**¿Hay una versión para Windows?**
Sí: una versión de la comunidad hecha por HXW (Waysel07 en GitHub). Necesita Windows 10 u 11 de 64
bits y una GPU con Vulkan u OpenGL 4.3. Es una app independiente (Azahar con el mod integrado), así
que no pongas el zip ni sus archivos en la carpeta `mods` o `load` de Azahar. Descomprime el zip donde
quieras (por ejemplo `C:\Games`) y abre `Stars Deluxe.exe`. Se ha probado menos que Android y Mac.
Pasos: [Instalar en Windows](PLAYING.es.md#instalar-en-windows-versión-de-la-comunidad).

**Windows dice "Windows protected your PC" (Windows protegió su PC), o mi antivirus lo bloquea.**
La versión no está firmada. Para SmartScreen, haz clic en **More info > Run anyway** (Más información >
Ejecutar de todas formas) (solo hace falta una vez). Si es un aviso del antivirus, comprueba tu
descarga con el `SHA256SUMS` de la página de versiones y añade una excepción para la carpeta de Stars
Deluxe.

**Windows: el juego se cierra o vuelve al juego normal al cabo de unos segundos.**
Activa **New 3DS mode**: **Emulation > Configure... > System** (Emulación > Configurar... > Sistema)
(Stars Deluxe también te lo pide si está desactivado). Ultra Sun también puede tener su propio ajuste:
haz clic derecho en él en la lista de juegos > **Properties** (Propiedades) > **System** (Sistema).
Stars Deluxe necesita la memoria extra de la New 3DS.

**Windows: ¿cómo juego a pantalla completa?**
Pulsa **F11**; con F11 o Esc sales de ella.

**Windows: ¿dónde están mis archivos?**
En `%APPDATA%\Stars Deluxe` (pega eso en la barra de direcciones del Explorador de archivos),
separados de cualquier Azahar que tengas. Una carpeta `user` al lado de `Stars Deluxe.exe`, creada
antes del primer inicio, guarda en cambio todo junto al exe.

**¿Funciona en Linux o en la Steam Deck?**
No oficialmente. Hay jugadores que han informado de que la versión de Windows funciona mediante
Proton, y la app de Android en Waydroid con **Graphics API: OpenGL ES**, más lenta que en un móvil.
Mira
[Sin soporte, pero se ha informado de que funciona](PLAYING.es.md#sin-soporte-pero-se-ha-informado-de-que-funciona).

**¿Puedo jugar en iPhone o iPad?**
Sí, con la app de la comunidad hecha por goldn3. Necesita iOS 16 o posterior. Hay dos formas de
instalarla:

- **TestFlight, sin ordenador:** instala la app Stars Emulator desde TestFlight y luego importa en ella
  el `StarsDeluxe-<version>.starsmod` de la versión.
- **Sideload:** instala `StarsDeluxe-0.1.0-beta.26-ios.ipa` (la app Stars Deluxe) desde la página de
  la versión beta.26 con tu propia herramienta de sideload. El mod viene incluido, y las versiones
  posteriores llegan desde **Check for update** (Buscar actualización) en la app.

El enlace de TestFlight y la guía completa paso a paso están en #ios-installation-guide en el Discord.

**¿Cómo paso mi partida guardada al iPhone o iPad?**
Abre el juego una vez y ciérralo. Mantén pulsado el juego y elige **Import Save**, o
**Import from Browser** para enviar la partida desde un ordenador conectado a la misma red Wi-Fi.

**¿La versión para iPhone / iPad necesita JIT?**
Va mucho mejor con JIT activado. En iOS 27, la app puede activarlo por sí sola: vincúlala una vez con
el código que muestra y activa LocalDevVPN; la primera vez, descarga la imagen de disco de
desarrollador de Apple (unos 20 MB). En versiones anteriores de iOS, usa StikDebug.

## 10. Mystery Gift: los servidores están desconectados

**¿Puedo usar Mystery Gift (Regalo Misterioso)?**
Por Internet no: Nintendo cerró los servidores en línea de 3DS en abril de 2024, así que Mystery Gift
por Internet no puede conectarse y no hay nada que recibir. Mira
[Limitaciones conocidas](PLAYING.es.md#limitaciones-conocidas).

**¿Podéis compartir Pokémon de eventos o regalos?**
No. Stars Deluxe no incluye ni comparte ningún archivo del juego, y eso incluye los regalos.

**¿Puedo usar el QR Scanner (Escáner QR)?**
En Android no: la app no tiene soporte de cámara. En Mac y Windows debería funcionar, pero no se ha
probado: guarda el código QR como imagen y luego, en **System > Camera** (Sistema > Cámara) de los
ajustes, pon **Camera Image Source** (Origen de imagen de la cámara) en **Still Image** (Imagen fija)
y elige el archivo. El botón **Lector QR** sigue en el menú X.

## 11. Cómo enviar un registro

**¿Dónde informo de un error?**
En la página de Issues de GitHub de este proyecto (el formulario "Bug report" (Informe de error)), o
en #bug-reports en el Discord (para Windows, pon "Windows" en el título). No a Azahar: sus
desarrolladores no dan soporte a esta versión modificada. Di qué dispositivo usas, la versión de la
app, qué hiciste y qué viste; una captura de pantalla o un clip corto ayudan.

**Android: ¿cómo consigo los registros?**
Mientras el juego está en marcha, pulsa **Back** (o desliza desde el borde de la pantalla) para abrir
el menú del juego y elige **Exportar registros**. Guarda un zip,
`report-<date>-<time>.zip`, en la carpeta `reports` dentro de tu carpeta de usuario de Stars Deluxe
(ábrela con la app Archivos del móvil). Contiene los registros y los ajustes, no partidas guardadas.
Publica ese zip.

**Android: la app se cierra antes de que pueda llegar a ese menú.**
Envía los propios archivos de tu carpeta de usuario de Stars Deluxe: `log/azahar_log.txt`,
`log/azahar_log.old.txt` y `sdmc/usum-onescreen.log`. Cada inicio mueve el registro de la sesión
anterior a `.old`, así que cógelos justo después del cierre. Si la app se cerró al arrancar,
`log/azahar_log.crash.txt` es el que contiene el cierre.

**Mac: ¿qué archivos?**
`usum-onescreen.log` y `usum-onescreen.ini` de `~/Library/Application Support/Stars Deluxe/sdmc/`, y
`azahar_log.txt` de su carpeta `log/`. Si la app se cierra sola, también la entrada "azahar" más
reciente de los Crash Reports (informes de fallos) de la app Console (Consola).

**Windows: ¿qué archivos?**
`%APPDATA%\Stars Deluxe\log\azahar_log.txt` y `%APPDATA%\Stars Deluxe\sdmc\usum-onescreen.log` (en la
carpeta `sdmc`, no al lado del `.3gx`). Pega `%APPDATA%\Stars Deluxe` en la barra de direcciones del
Explorador de archivos para llegar ahí.

**He reiniciado el juego desde que pasó el error.**
Los registros se reescriben en cada inicio, así que cópialos antes de reiniciar cuando puedas.
`usum-onescreen.prev.log`, junto a `usum-onescreen.log`, es el registro de la sesión anterior.

**¿Qué no debo adjuntar nunca?**
Archivos del juego, partidas guardadas del juego de otra persona o claves.
