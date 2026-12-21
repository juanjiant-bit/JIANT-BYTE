# JIANT BYTE — Manual de usuario

**Versión 1.0 (2026-11-27)** · firmware bytebeat, floatbeat y funcbeat para el M-VAVE FM-1

Este manual es para quien acaba de instalar JIANT BYTE (o lo abrió en el emulador) y quiere saber cómo tocarlo, cómo
armar temas y cómo guardar su trabajo sin perder nada. Los controles aparecen nombrados como los muestra el equipo, en
mayúsculas: **SELECT**, **OCT+**, **DRONE CLAY**.

JIANT BYTE está construido sobre JIANT FM (V10.7.37, a su vez un fork de Felucca 1.1.5.1 con el sistema de canciones de
SLOOP). De JIANT FM conserva la base: seis pistas, el secuenciador, las canciones, los efectos, MIDI, USB y el
actualizador. Todo lo demás lo reemplaza por fórmulas: cada sonido, golpe, drone y punch-in es una fórmula del tiempo.
Si venís de JIANT FM, el panel, la navegación, el secuenciador y el guardado te van a resultar conocidos; los motores
son otros (no hay ANALOG, PHASE, FM6, VOICE, WHEEL ni ANIMAL; EXT, la entrada de audio y SWARM, volvió en la v1.3b7).

> **Antes de instalar**
>
> - Probalo primero en el [emulador](https://juanjiant-bit.github.io/JIANT-BYTE/emu/).
> - En un FM-1 real, **hacé un backup con el editor de JIANT FM antes de instalar**. JIANT BYTE guarda sus proyectos
>   aparte de los de JIANT FM, pero el backup es la única copia segura.
> - Si algo suena mal, se cuelga o se reinicia, contalo en
>   [un issue](https://github.com/juanjiant-bit/JIANT-BYTE/issues): qué estabas haciendo, en qué página, con qué
>   motores y cuántas pistas. MENU › SYSTEM › ABOUT muestra la versión y el último crash.

Si vas a leer un solo capítulo, leé [Guardar y cargar](#14-guardar-y-cargar). Si querés que suene ya, andá a
[Inicio rápido](#0-inicio-rápido).

## Contenido

- [Qué hay de nuevo en la v1.4](#qué-hay-de-nuevo-en-la-v14) (y en la [v1.0](#qué-hay-de-nuevo-en-la-v10))
0. [Inicio rápido](#0-inicio-rápido)
1. [El panel](#1-el-panel)
2. [La pantalla](#2-la-pantalla)
3. [Páginas y capas](#3-páginas-y-capas)
4. [Motores](#4-motores): [MATH](#41-math), [RADIO](#42-radio-la-radio-generativa), [WAVE](#43-wave), [DRUM-W](#44-drum-w), [las páginas comunes](#45-las-páginas-comunes), [HIVE](#46-hive), [EXT: AUDIO IN y SWARM](#47-ext-audio-in-y-swarm), [ALIEN](#48-alien-la-radio-de-fórmulas-sampleada)
5. [LIFE](#5-life)
6. [El generador](#6-el-generador)
7. [El secuenciador](#7-el-secuenciador) (con [DRONE CLAY](#drone-clay-el-sonido-que-se-modela))
8. [ARRANGE: temas, partes y escenas](#8-arrange-temas-partes-y-escenas)
9. [Dados y UNDO](#9-dados-y-undo)
10. [Efectos y master](#10-efectos-y-master)
11. [Modulación y macros](#11-modulación-y-macros)
12. [Tocar en vivo](#12-tocar-en-vivo) (con [PUNCH SEQ](#punch-seq-los-punch-in-en-la-grilla))
13. [Sistema: TRACKS, LOAD y el MENU](#13-sistema-tracks-load-y-el-menu)
14. [Guardar y cargar](#14-guardar-y-cargar)
15. [MIDI y USB](#15-midi-y-usb)
16. [Herramientas web](#16-herramientas-web)
17. [CPU y rendimiento](#17-cpu-y-rendimiento)
18. [Problemas y preguntas frecuentes](#18-problemas-y-preguntas-frecuentes)

---

## Qué hay de nuevo en la v1.7.0

- **ALIEN, nuevo**: una **radio sintética hecha de fórmulas** (la máquina de MATH, con las fórmulas de referencia del
  dueño portadas elemento por elemento) que **tocás como un sampler**. 18 géneros (ambient, dub, lo-fi, boom bap, trap,
  dubstep, drum & bass, jungle, breakcore, IDM, footwork, UK garage, house, city pop, synthwave, electro, techno,
  gabber), cada canción con su forma, transiciones entre canciones, y **ninguna canción se repite** cada vez que prendés
  la radio. **OCT+ mantenido + blanca** captura lo que suena; la blanca lo toca como una voz, sin tocar el transporte, la
  canción ni las otras pistas; REC lo graba como notas (nunca TIE). Ver [ALIEN](#48-alien-la-radio-de-fórmulas-sampleada).
- **La radio que compone se llama ahora RADIO** (motor 18, era ALIEN): todo igual; un proyecto viejo con ALIEN la carga
  como RADIO.

## Qué hay de nuevo en la v1.6.0

- **ALIEN, la radio B**: la radio **compone** y los motores del sistema la tocan. Ocho estilos (AMBIENT, DUB TECHNO,
  DEEP HOUSE, TECHNO, GABBER, BREAKCORE, IDM, HIP HOP), 32 estaciones cada uno; cada tema un loop de cuatro secciones
  (intro, groove, break, drop) en filas; lo que suena es lo que queda escrito en las pistas (KEEP se lo queda, RADIO
  OFF vuelve a tu proyecto). Las capturas son estilo + semilla. Las voces de antes de ALIEN (cantante, coros, locutor,
  fórmulas) y ALIEN WRITE se retiraron. **BREAKCORE** rehecho. Ver [ALIEN](#42-alien-la-radio-generativa).

## Qué hay de nuevo en la v1.5.1

- **ALIEN**: al dejar una pista ALIEN (otro motor, otro sonido, un sonido de usuario, un proyecto, NEW PROJECT) ya no
  queda sonando la nota de su radio en el sonido nuevo (antes no la paraban ni MUTE ni borrar las notas: había que
  apagar el FM-1). **MUTE** en una pista ALIEN calla su radio y sus capturas.
- **El instalador** encuentra un FM-1 con el **V15 oficial** como lo hace el de JIANT FM (los nombres de puerto de
  Windows, un nombre desconocido, una respuesta lenta).
- **SWARM: MODE >T1 .. >T6** (como en JIANT FM): las notas del enjambre tocan el motor de otra pista. Ver
  [EXT: AUDIO IN y SWARM](#47-ext-audio-in-y-swarm).

## Qué hay de nuevo en la v1.5.0

- **El ARP nuevo: armónico y euclidiano**, con un **arpegiador de timbre (MOD)**, en dos páginas: **ARP** (MODE, HITS,
  STEPS, OCT) y **MOD** (RATE, GATE, DEST, AMT); **OCT+ mantenido** en cualquiera de las dos: ROT, SRC, E2, SWG. **HOLD**
  es ahora un gesto: **dos toques del botón ARP** (el LED queda encendido). Modos nuevos **HARM**, **INV** y **STACK**;
  OCT hacia arriba, abajo o al centro. Con HITS 0 y AMT 0 es el ARP de siempre: tus canciones suenan igual. Ver
  [El ARP](#el-arp-armónico-euclidiano-y-su-mod). Y los ocho modos de JIANT FM (el mismo núcleo en los dos firmwares):
  **SPIRAL**, **SKIP**, **MIRROR**, **BOUNCE**, **STAIR**, **CHAOS**, **TRIAD** y **SHUFFL**.
- **(v1.4.9) La radio de ALIEN al instante**: una estación que sintonizás arranca en su próximo tiempo fuerte con su
  bombo, su acorde y sus pads (sin silencio de entrada); la estática desde el primer bloque del dial; las capturas desde
  el tiempo fuerte de su compás. Estaciones versión 6 (pads con movimiento); una captura de antes suena igual. La radio
  usa menos CPU. Ver [ALIEN](#42-alien-la-radio-generativa).
- **SCL › SCENE se quitó** (el modo multitímbrico: una tecla para todas las pistas con rol). Un proyecto guardado con
  SCENE abre con las pistas tal como estaban. Las **escenas** de las filas del SONG siguen igual.

## Qué hay de nuevo en la v1.4.8

- **IDEAS en HOME**: en HOME, **OCT+ mantenido** (medio segundo) tira una idea nueva en todas las pistas, con sonidos
  al azar; **OCT− mantenido** vuelve a la anterior. Tocados, OCT+ y OCT− siguen cambiando la octava. Ver
  [IDEAS: el generador mínimo de HOME](#ideas-el-generador-mínimo-de-home).

## Qué hay de nuevo en la v1.4.4

- **HIVE nuevo**: un cuerpo de doce modos (BAR, BELL, SKIN, PLATE, GLASS, WOOD, BYTES) o las cuerdas de antes (STRNG),
  golpeado o soplado por una fórmula de MATH, por **el sonido de las otras pistas** (TRACK: el tema lo toca) o por un
  pad del kit de DRUM-W. Hasta cuatro voces, doce presets nuevos. Los proyectos y sonidos con el HIVE de antes abren
  como STRNG, con el sonido más cercano. Ver [HIVE](#46-hive).

## Qué hay de nuevo en la v1.4

La v1.4 junta todo lo que vino después de la v1.2.1 (las betas v1.3 y v1.4) en una sola versión.

- **ALIEN**, la radio generativa, un motor nuevo (en el lugar de FUNC): un dial donde cada posición es una estación que
  toca canciones generadas, cantadas o habladas en idiomas terrestres o inventados. Las **capturas** guardan un momento
  de una estación en una tecla blanca y lo tocan como un sample. Ver [ALIEN](#42-alien-la-radio-generativa).
- **FUNC y DRUM-F se retiraron.** Un proyecto con una parte FUNC o DRUM-F la carga como ALIEN (el resto del proyecto
  queda igual). La v1.3 es la última versión con FUNC y DRUM-F: el instalador la sigue ofreciendo.
- **DRUM-W**: las páginas **SNARE** (BODY, TUNE, WIRES, LENGTH: el cuerpo y la bordona de la caja), **KICK** (CLICK,
  DRIVE y el DUCK de cada parte) y **CURVE** (SWEEP, SNAP, METAL, CUBE: las leyes de las referencias, ver
  [DRUM-W](#44-drum-w)). En 0 cada pad suena como antes.
- **WAVE**: dos WARP que son voces enteras, **XOR3** y **OCT3** (ver [WAVE](#43-wave)).
- **GLO › GLOBAL ENVELOPE**: estira o acorta el envolvente de todas las pistas a la vez (ver
  [GLOBAL ENVELOPE](#global-envelope-el-envolvente-de-todas-las-pistas-a-la-vez)).
- **HOME › EYES**, en el lugar de VIS: tres dibujos de BYTE que se turnan cada dos compases (la órbita de HOME, los
  cuadrados de MATH y la órbita de fase de WAVE), con el color del nivel de las pistas.
- El **generador visual** (HOME › VIS) y el **salvapantallas** (MENÚ › PANTALLA › SAVER) no están en esta versión: su
  lugar en la memoria lo usan los paneles nuevos de ALIEN y HIVE, y EYES. Los proyectos y ajustes guardados con ellos
  cargan igual (sus valores se ignoran).
- **HIVE** tiene un panel nuevo: los modos del cuerpo (ver [HIVE](#46-hive)).
- **Las colas del sonido** se oyen limpias hasta el silencio: el master y la salida al DAC guardan los bits bajos que
  antes se perdían.
- **Wavetables de usuario** (v1.3), **LIFE** de JIANT FM, **EXT** de vuelta, **REVERB › ROOM** nuevo: ver más abajo
  en cada capítulo.
- **Emulador**: graba el master o los stems en WAV y exporta la canción como **MIDI** (una pista por parte, o un
  archivo por pista) o el proyecto.

## Qué hay de nuevo en la v1.0

La v1.0 (2026-11-27) es la primera versión publicada de JIANT BYTE. Lo nuevo desde la última beta:

- **FUNC es un motor propio** (retirado en la v1.4: ver arriba), con veintiún recetas (nuevas: **PSY**, **DSTEP**, **MELODY**, un **ACID** de 303 y
  **FUSE**, antes BANK: dos de una paleta de 65, recetas o fórmulas del banco, con un MORPH entre ellas), **RATE**
  (1/4X a 4X, en la grilla), una receta encima (**EXTRA**, **LAYER**), **MOTION** (la fórmula mueve su propio
  estéreo y su timbre), **GROOVE** (DENSITY, SWING, COMPLEX, RANGE) y las **teclas**: secciones, fills, mutaciones
  **momentáneas** (NOTES, RHYTHM, SWAP, FREEZE: actúan mientras las mantenés y al soltar vuelve la fórmula como está
  escrita) y el **mapa de teclas** en pantalla mientras mantenés una. Las recetas suenan al mismo nivel y no hacen
  clicks al girar las perillas.
- **HIVE**, un motor nuevo: un enjambre de cuatro cuerdas que se pulsan o se frotan, un drone que vive (rediseñado en la
  v1.1b9). Ver [HIVE](#46-hive).
- **WAVE**: **FRAMES** (POS se lee entre ocho cuadros, suave o escalonado), **UNISON** de hasta siete voces (o en
  octavas, o en quintas) con WIDTH y BLEND, los WARP espectrales **SMEAR, SKEW, SHEPRD, DISPRS**, **WSEQ** (una secuencia
  de cuadros) y 29 presets.
- **MATH**: con TIME en **SYNC**, **LOOP** es una división musical del tiempo de la canción (4 BAR a 1/32), alineada con
  el compás.
- **GAIN en todos los motores** (EDIT › MORE, KNOB 4: 0 a +12 dB, limpio) y **KEY TRK NOTE** en el filtro (el corte en el
  semitono, el pico de la resonancia en la nota).
- **GEN**: **GEN 4** con **MOOD** (de **CALM** a **DANCE**) y **RADIO** (al terminar una pieza arranca la siguiente);
  CALM más corto y suave, **EXPLORE** más musical, el bajo debajo de la batería, y movimiento entre las
  secciones en todos los géneros.
- **SCL › HARMONY**: una progresión que siguen todas las fuentes melódicas, con **EXTENS** y progresiones de jazz. Ver
  [Escala y acordes](#escala-y-acordes-scl).
- **El secuenciador**: el reloj exacto (ninguna DIV se desfasa de otra) y **RESYNC** (SEQ mantenido + PLAY mientras
  suena: todas las pistas desde el paso 1 en el compás siguiente); **EUCLID melódico** (ROLE MELODY, CHORDS, BASS, ARP);
  el **ARP en la grilla**; **PARTS › STATE** LOCK / JAM / OVER. Ver [El secuenciador](#7-el-secuenciador) y
  [PARTS](#parts).
- **DRONE CLAY**: cada modulador con su RATE en la grilla del compás, los HITs una batería sobre cualquier motor, las
  teclas grabadas en un loop de dos compases.
- **CPU**: el trabajo de audio repartido en los dos núcleos y el código que corre cada bloque en RAM. Si igual se pasa,
  el **alivio de carga** aliviana el sonido de a una etapa: **el sonido nunca se corta**. Ver
  [CPU y rendimiento](#17-cpu-y-rendimiento).
- **MENU › DISPLAY › PANEL** (AUTO, A, B) para los FM-1 de fines de 2026 con otra pantalla.
- **Web**: JIANT Studio (instalar, editar, la pantalla en grande, RADIO, grabar), el emulador que responde al editor
  entero, y un instalador más seguro (primero las advertencias, después tres pasos).
- **Se fueron** FM6 y VOICE, que quedaban de JIANT FM. Los proyectos que los usaban cargan igual.

### De las betas anteriores

**FORM ya no es un motor: ahora es DRONE CLAY**, un secuenciador que puede tener cualquier pista. Prendés **CLAY** en
**SEQ › DRONE CLAY** y la pista toca un drone muy grave con su propia voz, mientras cuatro moduladores (golpes, tablas,
gestos, notas y FM, cada uno con su ritmo euclídeo) lo van modelando a través de cualquier perilla de su sonido. Con
CLAY prendido cada tecla toca su nota y golpea el MOD elegido (grabando, en su línea), con una tarjeta que dice qué hace. Ver
[DRONE CLAY](#drone-clay-el-sonido-que-se-modela).

**PUNCH SEQ** (GLO): cuatro filas de punch-in de 16 pasos que tocan solas con el transporte, sobre todas las pistas.
Ver [PUNCH SEQ](#punch-seq-los-punch-in-en-la-grilla).

**DRUM-W** reemplaza a DRUM-X: ocho pads hechos de wavetables. Ver [DRUM-W](#44-drum-w).

**La pantalla nueva.** El arranque **ORBIT** (la esfera de HOME que se arma punto por punto, los satélites de las seis
pistas entrando en órbita, JIANT BYTE escrito), HOME como órbita, y cada página dibujando lo que hace: **CHORD** nombra el
acorde entero, **SCALE** gira la escala en una esfera, **ENV** apila las envolventes, el **DELAY** es un túnel, DRUM-W un
radar, MATH un censo de su fórmula. Ver [La pantalla](#2-la-pantalla).

**Más cosas:**

- **WAVE** dibuja cada fórmula una vez en una tabla de verdad y la lee: el mismo sonido con mucha menos CPU.
- **STRETCH** estira una secuencia melódica en proporción: pasar de 4 a 64 pasos mantiene cada nota tan larga como su
  paso. Un golpe de batería sigue siendo un golpe.
- **CHORD** con los nombres de JIANT FM, y te dice por qué un acorde no suena (una pista DRUM, una voz que no es POLY).
- **Sin click al encender**: la salida espera a que el audio ande y después sube de a poco.
- **CPU más liviana** en los motores, en la cadena del master y en DRONE CLAY. **MENU › SYSTEM › ABOUT** muestra cuánto
  tarda cada motor por bloque de audio.
- **Se fueron**: el motor FORM (ahora DRONE CLAY), **SEQ › MUTATE**, **GLO › COMP** (los componentes globales), el
  carril grabado de punch-in de la capa FX (ahora está PUNCH SEQ), **FILTER 2** (el modulador de ruido del filtro),
  **FX › BALANCE** y los motores de JIANT FM que quedaban sin usar. Los proyectos que los usaban cargan igual: una
  pista FORM vieja carga como WAVE con sus moduladores en DRONE CLAY.

---

## 0. Inicio rápido

### Probarlo sin instalar nada

Abrí el **emulador** en el navegador: <https://juanjiant-bit.github.io/JIANT-BYTE/emu/>. Es el mismo código que corre en
el FM-1, con sonido. Apretá **Switch on**. Se toca con el mouse, con una pantalla táctil o con el teclado de la
computadora (ver [Herramientas web](#16-herramientas-web)).

### Instalarlo en el FM-1

1. **Hacé un backup** con el editor de JIANT FM si tenés música en el equipo.
2. Abrí el **instalador web** en Chrome o Edge en una computadora:
   <https://juanjiant-bit.github.io/JIANT-BYTE/webapp/installer/>
3. Conectá el FM-1 **directo** con un cable USB de datos (sin hub).
4. Apretá **Install** y no desenchufes el cable mientras escribe.

Si tu FM-1 tiene otro firmware custom (Felucca, Skiff, baudgirl…), volvé primero al oficial: ver
[Problemas y preguntas](#18-problemas-y-preguntas-frecuentes).

### Tu primer sonido (1 minuto)

1. Encendé el equipo. Aparece el arranque **ORBIT** (la esfera, los satélites, **JIANT BYTE**) y después llegás a
   **HOME**, a la página **MACROS**: la órbita de las pistas.
2. Un proyecto nuevo arranca así: **T1 WAVE** (INIT WAVE), **T2 DRUM-W** (ACOUSTIC), **T3 WAVE** (SUB BASS), **T4 MATH**
   (MATH KEYS), **T5 WAVE** (SAW PAD) y **T6 MATH** (BYTEBEAT). Con **TRACKS 4**, el valor de fábrica, suenan T1–T4. Las
   secuencias arrancan vacías.
3. Tocá las teclas: suena la pista elegida. Para oír algo que se mueve solo, probá [DRONE CLAY](#drone-clay-el-sonido-que-se-modela)
   en T1: **SEQ**, SELECT hasta **DRONE CLAY**, KNOB 1 en **ON** y **PLAY**.
4. Girá **ALGORITHM** hasta **T3** o **T4** y tocá las teclas.
5. Girá **PRESETS**: se abre la lista de sonidos. Seguí girando para elegir y apretá **OCT+** para cargar. **EDIT
   mantenido + PRESETS** salta al primer sonido del motor siguiente.
6. Apretá **EDIT** y girá **KNOB 1–4**: son los parámetros del motor de la pista.
7. ¿No te gusta? Mantené **EDIT** y girá **SELECT**: el sonido se tira a los dados. **OCT+** lo deja, **OCT−** lo
   devuelve.

### Tu primer tema (5 minutos)

1. Poné una pista en **RADIO** (EDIT + PRESETS) y girá el **DIAL**: la radio escribe la estación en las otras pistas
   (batería, bajo, acordes, melodía) con sus secciones, filas, tempo y sonidos, y la toca. Cuando te guste, apretá
   **KEEP** (una negra de RADIO): es tu tema.
2. ¿No te convence? Seguí girando. Para volver a lo de antes: **SHIFT + NEXT** (RADIO OFF).
3. ¿Te gusta? **Pará** (PLAY), apretá **SAVE** y girá **SELECT** hasta **PART SLOTS**. Girá **KNOB 4** a la derecha
   hasta que su tarjeta diga **OCT+**, apretá **OCT+**, escribí un nombre (o dejá el que te ofrece) y apretá **OCT+**
   otra vez. La pantalla dice **SAVED**.
4. Hacé una variación (cambiá pasos, muteá una pista) y guardala en la parte **B**: en PART SLOTS, **KNOB 1** hasta
   **B**, después KNOB 4 y OCT+ como antes.
5. Andá a **HOME › ARRANGE** (tocá HOME hasta llegar). **OCT+** agrega una fila; **KNOB 2** su parte y **KNOB 3** sus
   compases. Agregá una fila para A y otra para B y apretá **PLAY**.

Ese es todo el ciclo: **hacer música → guardarla en una parte → encadenar partes en ARRANGE**.

---

## 1. El panel

### Encoders y perillas

| Control | Qué hace |
| --- | --- |
| **SELECT** | Recorre las páginas de la sección, una por paso, en una sola cadena; frena en la primera y en la última. En el MENU recorre sus filas. Con un botón mantenido: **HOME** abre GEN, **EDIT / SEQ / LFO / FX** tiran los dados de esa parte, **GLO** cambia el tempo, **ENV / SCL / ARP / SAVE** recorren la cadena de esa sección. |
| **ALGORITHM** | Elige la pista desde cualquier página: T1–T6 (T1–T4 con TRACKS 4). En el MENU, la pestaña siguiente. Con una capa mantenida, su vista: MAP, KNOBS, STATE. |
| **PRESETS** | Siempre sonidos, con una lista: el primer giro la abre sobre cualquier página (no carga nada), PRESETS la recorre, **OCT+** carga, **OCT−** o unos segundos sin tocar la cierran. Con un botón mantenido: **EDIT** salta al primer sonido del motor siguiente o anterior, **SEQ** mueve el paso, **HOME** el tempo. Nunca cambia de página ni de pista. |
| **KNOB 1–4** | Las cuatro tarjetas de la pantalla. Si una página elige algo (un paso, un slot, un sonido del kit, una fila), lo elige **KNOB 1**. Rápido recorre todo el rango, despacio ajusta fino (MENU › CONTROL › KNOB ACCEL lo apaga). |
| **MASTER** | El volumen de salida. |

### Botones

| Botón | Toque | Mantener |
| --- | --- | --- |
| **HOME** | La sección HOME. Adentro, el grupo siguiente, en ronda: **LIFE → MACROS → LIVE MIX → TRACKS → TIMELINE → ARRANGE → PARTS**. Al encender abre en MACROS. | Unos 0,7 s: el **MENU**. Mantenido + SELECT: **GEN**. |
| **EDIT** | La sección EDIT (el sonido de la pista). Adentro, el grupo siguiente. | Capa **EDIT**: INIT, RECALL, mutes de los sonidos del kit. Mantenido + SELECT: los **dados de sonido**. Mantenido + KNOB 1–4: un cambio momentáneo que vuelve al soltar. |
| **SEQ** | La sección SEQ. Adentro, el grupo siguiente. | Capa **SEQ EDIT**: la selección y una acción sobre ella; **G5** CLR STEP. Mantenido + SELECT: los **dados de secuencia**. |
| **FX** | La sección FX. Adentro, el módulo siguiente. | Capa de **FX punch-in** (ver [Tocar en vivo](#12-tocar-en-vivo)). Mantenido + SELECT: los dados de efectos. |
| **LFO** | La sección LFO: LFO → STEP MOD → MATRIX. | Capa **MACRO**: KNOB 1–4 son M1–M4. Mantenido + SELECT: los dados del LFO. |
| **ENV** | La sección ENV (ENV · ENV DEST · ENV 2). | — |
| **SCL** | La sección SCL: SCALE → CHORD → HARMONY. | Capa **SCL**: las teclas fijan la tónica. |
| **ARP** | La sección ARP: de otra sección, su página; adentro, de ARP a MOD y vuelta. **Dos toques**: HOLD sí / no (el LED fijo mientras está). | — |
| **GLO** | La sección GLO: MIXER → PUNCH SEQ → SETUP → ENVELOPE. | Capa **GLO**: mutes, solos, tap tempo, **UNDO** (G4). Mantenido + SELECT: el tempo. |
| **SAVE** | La sección SAVE: TOOLS → PROJECTS → PART SLOTS → USER → PRESETS. | Capa **SAVE**: tocar y guardar partes en vivo; **C5** NAME. |
| **PLAY** | Arranca y para. | ~0,7 s: **PANIC**, corta todo el sonido. |
| **REC** | Arma o desarma la grabación en la pista elegida. | Capa **REC**. Mantenido solo y soltado sin tocar nada más: **UNDO**. |
| **OCT− / OCT+** | La octava del teclado (−3 a +3; los dos juntos vuelven a 0). En páginas de acción y diálogos: **OCT−** = atrás / NO, **OCT+** = hacerlo / YES. | — |

### Las teclas

27 teclas de **F3 a G5** (16 blancas, 11 negras). Tocan la pista elegida. Con una capa mantenida son atajos de esa
capa; en la grilla de batería son pasos y carriles; en la pantalla NAME escriben.

Las teclas F3..C5 leen la **velocidad** (qué tan fuerte tocás) y el **aftertouch** (apretar más una tecla ya abajo, la
fuente **AT** de la matriz). La fila de arriba (C#5..G5) no tiene sensor y toca con el promedio de tus golpes
recientes. La curva se elige en MENU › CONTROL › VELOCITY; cada tecla aprende tu toque mientras tocás (VEL LEARN).

### Combinaciones útiles

| Combinación | Resultado |
| --- | --- |
| **GLO** + **PLAY** | Reinicia desde el principio sin parar. |
| **PLAY** mantenido | **PANIC**: para el transporte y corta todas las notas, también las colgadas de MIDI. |
| **GLO** + **SELECT** | El tempo, desde cualquier página. |
| **GLO** + **G4** | **UNDO** del último cambio grande (otra vez: rehacer). |
| **SEQ** + **REC** | **CLEAR ALL SEQUENCES?**: los pasos y la automatización de todas las pistas. |
| **REC** + **FX / EDIT / ENV / LFO / SCL / ARP / GLO** | Borra la automatización de esa parte en la pista elegida. |
| **SAVE** + **OCT+** / **OCT−** | Guarda la música en la parte que está sonando / la recupera como quedó guardada. |
| **HOME** + **SELECT** | En una parte RADIO: **KEEP** (la estación queda como tu tema). |
| En HOME, **OCT+** / **OCT−** mantenido | **IDEAS**: una idea nueva en todas las pistas / la idea anterior (tocados: la octava). |
| **EDIT / SEQ / LFO / FX** + **SELECT** | Los dados: sonido, secuencia, LFO, efectos. |
| **EDIT** + **PRESETS** | El primer sonido del motor siguiente o anterior. |
| **SEQ** + **G5** | **CLR STEP**: borra el paso del cursor y sus locks. |
| **SAVE** + **C5** | **NAME**: renombra el slot, la parte o el proyecto. |
| Un paso mantenido + **KNOB 1–4** | Un parameter lock en ese paso. |
| Una nota mantenida + **OCT−** / **OCT+** | Teclas de expresión: OCT− hace entrar un vibrato, OCT+ dobla la nota hacia arriba (MENU › AUDIO › OCT BEND); al soltar vuelven solas. |
| **OCT− + OCT+** al encender | HARDWARE CALIBRATION. |
| **OCT− + OCT+** 5 s con el equipo andando | Modo de actualización, con cuenta regresiva; soltá para cancelar. |

---

## 2. La pantalla

### El aspecto

La pantalla de JIANT BYTE es como un registrador de vuelo: rótulos en etiquetas, colores térmicos y telemetría que se
mueve con el sonido. Los colores funcionan como una cámara térmica: frío (azul, violeta) es poco, caliente (rojo,
naranja, amarillo, blanco) es mucho. Lo que está sonando o lo que acabás de tocar se pone **amarillo**.

**Cada pista tiene su color**: 1 amarillo, 2 naranja, 3 rojo, 4 magenta, 5 violeta, 6 azul. En las páginas de una
pista, arriba aparece una barra de su color con **TRACK N / MOTOR**.

**MENU › DISPLAY › COLOR** cambia la paleta: **JIANT** (la de fábrica) y C64, CONTRAST, AMIGA, CGA, GAMEBOY, ATARI y
BYTE.

![El arranque ORBIT](byte-boot.png)

**El arranque, ORBIT**: la esfera de HOME se arma punto por punto, los satélites de las seis pistas entran en su
órbita, se cierra una mira amarilla y se escribe **JIANT BYTE**, con la versión en una etiqueta amarilla. El equipo
arranca sin click: la salida queda apagada hasta que el audio ya corre y después sube de a poco.

### Las partes de la pantalla

- **Encabezado** (arriba): la pista elegida en su color, el estado del transporte, los **BPM**, el punto de REC; al medio
  qué es la página (la pista y su motor, o el proyecto en las páginas del tema); a la derecha el **medidor de carga**
  (barritas) y la batería. Los mensajes aparecen al medio ("SAVED", "DRONE CLAY ON"…).
- **Pestañas**: los **grupos** de la sección; el actual encendido.
- **Tarjetas**: las cuatro son KNOB 1–4: el nombre en una etiqueta arriba, el valor debajo y una fila de celdas que se
  encienden en colores térmicos. La perilla que acabás de girar toma el color de la pista. Una tarjeta vacía quiere
  decir "acá ahora no hay nada". Una acción armada (SAVE, LOAD, ERASE…) dice **OCT+**: apretá OCT+ para hacerla.
- **Panel** (al medio): el dibujo de la página (ver abajo).
- **Pie**: la sección y la página en una etiqueta, y a la derecha el lugar de la página en la cadena, por ejemplo
  **DRONE CLAY 13/19**.

### Lo que dibuja cada página

| Página | Qué se ve |
| --- | --- |
| **HOME** | La **órbita**: una esfera de alambre que gira y cada pista un satélite en su órbita, tan grande como suena, con una estela de su color; su etiqueta (número y motor) en una columna. LIFE dibuja las conexiones entre ellas |
| **MATH** | El **censo** de la fórmula: sus bytes a lo largo de una curva de Hilbert, cada uno con su calor, y un osciloscopio al lado |
| **WAVE** | La **órbita de fase**: el ciclo de la fórmula en POS dibujado contra sí mismo, y la mezcla de A y B |
| **DRUM-W** | Un **radar**: cada pad un sector con su tabla dibujada en redondo; un golpe enciende su sector |
| **DRONE CLAY** | **Telemetría**: OUT (el drone) y los cuatro moduladores como trazos de lo que suman ahora, con su SHAPE y su DEST |
| **CHORD** | El acorde con su **nombre entero** y grande (D MAJ ADD9, C MIN7…), sus notas en dos octavas de teclas con sus intervalos y los siete grados con la calidad de su acorde |
| **SCALE** | La escala en una **esfera** que gira, la tónica en el color de la pista, la nota que suena en amarillo; al lado la nota, la escala y sus grados |
| **ENV** | Las **capas**: las envolventes de las últimas notas apiladas en perspectiva, cada una tan alta como su velocidad, con los valores de A D S R |
| **LFO** | Un **satélite** en su órbita según la fase, escribiendo la onda |
| **FOCUS** | Un parámetro grande, con su barra térmica y cuánto lo mueve la matriz |
| **DELAY** | Un **túnel**: cada eco un cuadro en perspectiva hacia el centro |
| **REVERB** | La cola como una matriz térmica |
| **MIXER, SENDS** | Columnas de celdas térmicas por pista |
| **PUNCH SEQ** | Las cuatro filas con sus pasos, el cabezal y **NOW:** con lo que está sonando |

![CHORD, SCALE, ENV y PUNCH SEQ](byte-graphs.png)

### Diálogos y mensajes

Antes de cualquier cosa destructiva aparece una pregunta: **OCT− NO**, **OCT+ YES**. Los dados muestran **BEFORE** y
**NOW** lado a lado y debajo **SELECT: DICE AGAIN · OCT− CANCEL · OCT+ OK**.

Los mensajes aparecen como una píldora chica cerca del pie del panel, sin tapar la página. Con **MENU › DISPLAY › HELP**
el encabezado dice qué hace la perilla mientras la girás.

---

## 3. Páginas y capas

### Cómo funciona la navegación: seis reglas

Todas las secciones se manejan igual: lo aprendés una vez y ya las conocés todas.

1. **SELECT recorre las páginas.** Pasa por todas las páginas de la sección en una sola cadena, una por paso, y frena en
   la primera y en la última.
2. **El botón de la sección entra o salta.** Desde otra sección te devuelve a la última página donde estabas ahí. Si ya
   estás adentro, salta a la **primera página del grupo siguiente** (y da la vuelta).
3. **PRESETS carga sonidos.** Siempre, en todas las secciones, con su lista. Nunca cambia de página ni de pista.
4. **KNOB 1 elige.** Si una página elige algo, lo elige KNOB 1. La pista es siempre de **ALGORITHM**.
5. **Mantener abre la capa.** Mantener un botón abre su capa de atajos (más allá del tiempo HOLD, MENU › CONTROL › HOLD,
   0,4 s de fábrica). Un mapa muestra qué hace cada tecla; soltá y volvés.
6. **La pantalla dice dónde estás.** Las pestañas son los grupos; el pie dice **SECCIÓN · GRUPO · página** y **n/N**.

Cada sección recuerda la página donde la dejaste. Algunas páginas solo aparecen cuando corresponden (las de DRUM-W en una
pista de batería, SLICER y CHORUS no con LOAD ECO); la cadena las saltea.

### Las secciones y sus cadenas

| Sección | Grupos (el botón) · páginas (SELECT) |
| --- | --- |
| **HOME** | **LIFE**: LIFE — **MACROS**: MACROS — **LIVE MIX**: LIVE MIX — **TRACKS**: TRACKS — **TIMELINE**: TIMELINE — **ARRANGE**: ARRANGE — **PARTS**: PARTS — **GEN**: GEN 1 · GEN 2 · GEN 3 |
| **EDIT** (MATH, WAVE) | **SOUND**: FORMULA · MOTION · TIME (MATH) o WAVE · OSC B (WAVE) — **TONE**: FILTER · TONE — **FOCUS**: FOCUS — **PLAY**: PLAY · MORE |
| **EDIT** (DRUM-W) | **PLAY**: PLAY — **PAD**: WAVE · SHAPE · MOVE · BODY · NOISE — **KIT**: COLOR · MIX |
| **SEQ** | **STEP**: STEP — **PATTERN**: LENGTH · RHYTHM · TRACK — **EUCLID**: EUCLID · MODES — **PLAYHEADS**: PLAYHEADS — **STRETCH**: STRETCH — **STEP COND**: STEP COND · COND 2 — **LOCKS**: LOCKS — **TRACK GEN**: TRACK GEN — **CLAY**: DRONE CLAY · CLAY MOD 1–4 · CLAY DECAY · CLAY TIME |
| **FX** | **TRACK**: SENDS · DIST · AUTO PAN — **BUSES**: BUSES — **DELAY**: DELAY · DELAY 2 · DELAY 3 — **REVERB**: REVERB · REVERB 2 · GATE — **CHORUS**: CHORUS — **SLICER**: SLICER · SLICER IN · SLICER IN2 · SL PITCH — **MASTER**: MASTER · TAPE · EQ |
| **GLO** | **MIXER**: MIXER · BUS SENDS — **PUNCH SEQ**: PUNCH SEQ — **SETUP**: GLOBAL · SYSTEM · PORTS — **ENVELOPE**: GLOBAL ENVELOPE |
| **ENV** | **ENV**: ENV · ENV DEST · ENV 2 |
| **LFO** | **LFO**: LFO · LFO 2 · LFO DEST — **STEP MOD**: STEP MOD · STEP MOD 2 — **MATRIX**: MATRIX |
| **SCL** | **SCALE**: SCL — **CHORD**: CHORD — **PROG**: HARMONY |
| **ARP** | **ARP** · **MOD** |
| **SAVE** | **TOOLS**: TOOLS — **PROJECTS**: PROJECTS — **PART SLOTS**: PART SLOTS — **USER**: USER — **PRESETS**: PRESETS |

Las dos primeras páginas de EDIT llevan el nombre que les da el motor: **FORMULA / MOTION** en MATH y **WAVE / OSC B** en
WAVE.

### Las páginas de HOME

- **LIFE**: las pistas se mueven entre sí (FILTER, TIMBRE, STEREO, FX). Ver [LIFE](#5-life).
- **MACROS**: **KNOB 1–4** son las macros **M1–M4** del proyecto. La órbita de las pistas gira en el panel; al girar una macro,
  arriba se ve adónde va ("NO ROUTE" si no va a ningún lado: armala en LFO › MATRIX).
- **LIVE MIX**: el osciloscopio de la mezcla y cuatro modificadores globales para tocar en vivo: **FILTER** (el DJ
  FILTER: a la izquierda un pasabajos, a la derecha un pasaaltos, al medio apagado), **SPACE** (el delay y la reverb de
  toda la mezcla juntos), **DRIVE** (el CLIP del master) y **DUCK** (cuánto bombea la mezcla con el bombo). Con **EDIT**
  mantenido son momentáneos.
- **TRACKS**: cada pista como un carril con su patrón; **KNOB 1** la pista, **KNOB 2** LEVEL, **KNOB 3** PAN, **KNOB 4**
  REV. Mute: **GLO + tecla negra** (F#3 = T1…); solo: **GLO + tecla blanca** sostenida (F3 = T1…).
- **EYES** (v1.4, en el lugar de VIS): tres dibujos de BYTE que se turnan: la órbita de HOME (las pistas como satélites,
  tan grandes como suenan), los cuadrados de una fórmula de MATH (el CENSUS) y la órbita de fase de WAVE, en el color del
  nivel de las pistas. Con la canción sonando cambia cada dos compases, justo en el primer paso; parado, cada unos
  ocho segundos. Las perillas son las de LIVE MIX.
- **TIMELINE, ARRANGE, PARTS**: las páginas del tema. Ver [ARRANGE](#8-arrange-temas-partes-y-escenas).
- **HOME + SELECT**: la radio de RADIO: KEEP. Ver [RADIO](#42-radio-la-radio-generativa).
- **OCT+ mantenido**: una idea nueva en todas las pistas; **OCT− mantenido**, la anterior. Ver
  [IDEAS](#ideas-el-generador-mínimo-de-home).

### Cada página y sus cuatro perillas

"—" es una tarjeta vacía. Las páginas de los motores están en [Motores](#4-motores).

**ENV** (por pista)

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| ENV | ATK | DEC | SUS | REL |
| ENV DEST | FILTER | PITCH | SHAPE | LOOP |
| ENV 2 | ATK | DEC | SUS | REL |

**LFO** (por pista)

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| LFO | RATE | WAVE | MODE (TRIG / FREE) | FADE |
| LFO 2 | PHASE | — | — | — |
| LFO DEST | PITCH | FILTER | SHAPE | AMP |
| STEP MOD | STEP (1–16) | LEVEL | LEN | SLEW |
| STEP MOD 2 | DIV | — | — | — |
| MATRIX | SLOT (1–4) | SRC | DEST | AMT |

**EDIT**: las páginas de los motores y las comunes están en [Motores](#4-motores).

**FX**

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| SENDS | DIST | CHORUS | DLY | REV |
| DIST | TYPE | TONE | NOISE | DIST |
| AUTO PAN | DEPTH | RATE | SYNC | WAVE |
| BUSES | DLY (MIX del delay) | REV (SIZE de la reverb) | CHO (DEPTH del chorus) | SLC (DEPTH del SLICER) |
| DELAY | TIME | FEEDBK | TONE | MIX |
| DELAY 2 | WIDE | PITCH | SPRAY | MOD |
| DELAY 3 | TYPE | PING | DRIVE | R TIME |
| REVERB | TYPE | SIZE | DAMP | PRE |
| REVERB 2 | MOD | RATE | FILT | WIDE |
| GATE (v1.1b7) | REV (el GATE de la reverb) | DLY (el GATE del delay) | — | — |
| CHORUS | RATE | DEPTH | STEREO | — |
| SLICER | MODE | PAT | RATE | DEPTH |
| SLICER IN | T1 | T2 | T3 | T4 |
| SLICER IN2 | T5 | T6 | FX | — |
| SL PITCH | STEP | PITCH | LEN | QUANT |
| MASTER | CLIP | PUNCH | DUCK | REL |
| TAPE | TAPE | WOW | — | — |
| EQ | LOW | LO MID | HI MID | HIGH |

**SCL**

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| SCL | ROOT | SCALE | KEY SNAP | TRANSP |
| CHORD | CHORD | VOICING | STRUM | — |

**GLO**

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| MIXER | LEVEL | PAN | MUTE | G.SWING |
| BUS SENDS | CHORUS | DLY | REV | — |
| PUNCH SEQ | ROW | EFFECT | LEN | RES |
| GLOBAL | BPM | G.SWING | CLOCK | TUNE |
| SYSTEM | TRACKS | LOAD | ROUTE | CPU |
| GLOBAL ENVELOPE | ATK | DEC | SUS | REL |

**ARP** (por pista)

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| ARP | MODE | HITS | STEPS | OCT |
| MOD | RATE | GATE | DEST | AMT |
| *OCT+ mantenido* | ROT | SRC | E2 | SWG |

Ver [El ARP](#el-arp-armónico-euclidiano-y-su-mod) en el capítulo del secuenciador.

**SAVE** y **HOME › TIMELINE / ARRANGE / PARTS**: ver [Guardar y cargar](#14-guardar-y-cargar) y
[ARRANGE](#8-arrange-temas-partes-y-escenas).

### Las capas (mantené el botón)

Mientras mantenés un botón, las teclas y las perillas cambian de función y un mapa muestra qué hace cada tecla. Girá
**ALGORITHM** con el botón mantenido para pasar entre **MAP · KNOBS · STATE**. Las capas:

- **EDIT**: **F3** INIT (el sonido de fábrica del motor), **G3** RECALL (el sonido como está guardado en la parte), teclas
  negras 1–8 mutean los pads del kit en una pista DRUM-W. KNOB 1–4 mantenidas: el cambio vuelve al soltar.
- **GLO**: teclas negras 1–6 mutean T1–T6, blancas F3.. hacen solo mientras las mantenés, teclas negras 7–10 mutean los
  grupos del kit (KICK, SNARE, HAT, PERC), **F4** TAP tempo, **G4** UNDO.
- **SCL**: las teclas fijan la tónica.
- **SEQ** (SEQ EDIT, de JIANT FM): la pantalla muestra el roll (en un kit, sus carriles) con los pasos seleccionados
  marcados. **La selección** es de cada pista y queda hasta que la cambiás: mantené dos o más teclas de paso en el roll
  (STEP) y dice **SEL 5-8**; una sola la saca. Con SEQ mantenido: **KNOB 1** INICIO, **KNOB 2** FIN (**A3**: MOVER y
  ANCHO), **G3** u **OCT−** TODOS LOS PASOS, **B3 … E4** el compás 1 … 4. Sin selección, todo actúa sobre los pasos
  1..LEN. **KNOB 3** elige la **ACCIÓN** y **KNOB 4** su monto; **OCT+** (o **D5**) la hace: STRETCH (x1–x4), SQUEEZE
  (/2–/4), REPEAT (x2–x8, FILL), NUDGE, ROTATE, SHIFT (la selección se mueve con las notas), REVERSE, DUP, COPY, PASTE
  (OVER o INSERT), CLEAR, CLR AUTO, CLR STEP, VEL RND, NOTE RND, HUMANIZE, TRANSP, OCTAVE, THIN, INVERT, STUTTER (x2–x4),
  ARP (UP, DOWN, UP+DN, RANDOM sobre los TIE de un acorde), MUTATE, GEN (TRACK GEN dentro de la selección, el género en
  KNOB 4) y RANDOM (en una grilla de 1/4 a 1/32). Las de notas no van en un kit: NOTES ONLY. **Los movimientos** (STRETCH,
  NUDGE, ROTATE, SHIFT, TRANSP, OCTAVE) los hace KNOB 4 solo, de a un paso de la perilla: la tarjeta muestra el total del
  giro y a los 1,5 s quieta vuelve a 0 (STRETCH a x1); las notas quedan donde las dejaste. Un giro es un punto de UNDO
  (GLO + G4). Teclas: **F3** CLEAR, **F4** CLR AUTO, **C5** DUP, **E5** COPY, **F5** PASTE, **G5** CLR STEP; **C#5 / D#5**
  NUDGE < / >; **F#5** deshace la última edición diciendo cuál ("UNDO STRETCH x2 5-8") y devuelve la selección; otra vez,
  la rehace. En una pista DRUM-W **G4** CLR, **A4** REV, **B4** FILL sobre el carril elegido con las negras 1–8. **REC**
  mantenido SEQ: CLEAR ALL; **PLAY** tocando: RESYNC. LEN, DIV, SWING y GATE están en SEQ › PATTERN. Teclas de paso
  mantenidas + **EDIT** borran los locks de esos pasos.
- **REC**: CLEAR, CLICK, UNDO, REC Q, **C4** QUANT.
- **SAVE**: tocar y guardar partes en vivo (ver [ARRANGE](#tocar-partes-en-vivo-capa-save)); **C5** NAME.
- **LFO** (MACRO): KNOB 1–4 son M1–M4; **F3** tira rutas de macro nuevas, **G3** las borra.
- **FX**: los punch-in (ver [Tocar en vivo](#12-tocar-en-vivo)).

---

## 4. Motores

JIANT BYTE tiene siete motores. En la lista de PRESETS van en este orden, en una lista continua: **DRUM-W → WAVE →
MATH → RADIO → ALIEN → HIVE → EXT**, y de vuelta a DRUM-W. **EDIT mantenido + PRESETS** salta al primer sonido del motor siguiente o anterior.

| Motor | Qué es |
| --- | --- |
| **DRUM-W** | La batería: ocho pads, cada uno dos wavetables A y B unidas por una estructura, con su envolvente, su LFO, su cuerpo y su ruido. |
| **WAVE** | Un wavetable donde cada tabla es una fórmula: dos osciladores A y B, POS los recorre, WARP dobla la fase, tres voces desafinadas y un sub. |
| **MATH** | Fórmulas como voces: BYTE (48 bytebeats), FLOAT (48 floatbeats) y USER (una fórmula propia o inventada por el generador). |
| **RADIO** | Una radio que compone: un dial de ocho estilos; la estación se escribe en las otras pistas y la tocan sus motores; las blancas sus capturas. |
| **ALIEN** | (v1.7.0) Una radio sintética hecha de fórmulas, tocada como un sampler: capturás lo que suena en una blanca y lo tocás, lo cortás en rebanadas y lo secuenciás. |
| **HIVE** | Un cuerpo que golpea o sopla una fórmula, el resto del tema o un pad: barras, campanas, pieles, vidrio, madera, bytes o las cuerdas de antes. |
| **EXT** | (v1.3b7, de vuelta) Una señal de afuera como pista: la entrada de audio USB (AUDIO IN) o los dispositivos Bluetooth de alrededor (SWARM). Va último en la lista. |

Todos los motores de síntesis tienen **GAIN** (EDIT › MORE, KNOB 4): de 0 a +12 dB, limpio, antes del nivel y los
efectos. DRUM-W tiene el suyo en COLOR.

Una fórmula lee el tiempo `t` y devuelve una muestra. **Bytebeat** trabaja con enteros, 8 bits a la vez: ritmo, melodía
y suciedad salen de desplazamientos de bits y lógica (`t*(42&t>>10)`). **Floatbeat** trabaja con fracciones: senos,
fases y filtros hacen tonos, pads, campanas y texturas (`sin(w+sin(w*2)*A)`). Todo corre en una pequeña máquina de
fórmulas que se compila en el instrumento y trabaja en punto fijo, en los dos núcleos del FM-1.

¿Y FORM? Ya no es un motor: su compositor es ahora **DRONE CLAY**, un secuenciador que cualquier pista puede prender
(ver [DRONE CLAY](#drone-clay-el-sonido-que-se-modela)). Un proyecto o un preset de usuario viejo con una pista FORM la
carga como WAVE, con sus moduladores en DRONE CLAY.

Las páginas que comparten MATH y WAVE (FILTER, TONE, FOCUS, PLAY, MORE) se explican al final del capítulo, en
[Las páginas comunes](#45-las-páginas-comunes).

### 4.1 MATH

MATH toca fórmulas como voces. **WAVE** (KNOB 2 de FORMULA) elige el tipo: **BYTE**, **FLOAT** o **USER**.
Las páginas cambian según el tipo.

**BYTE y FLOAT**

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| FORMULA | CHIP | WAVE | ALGO | VAR |
| MOTION | MOTION | GRIT (BYTE) / FEEDBK (FLOAT) | BEND | LOOP |
| TIME | TIME | RTRG | CAOS | SPEED |
| MORPH | ALGO | ALGO B | MORPH | — |

- **CHIP**: la resolución. BYTE: **4BIT, 4B/2** (4 bits sostenidos dos muestras), **8BIT, 1BIT**. FLOAT: **4BIT, 4B/2,
  FULL** (suave, el de fábrica), **1BIT**.
- **ALGO**: la fórmula. BYTE: **B01–B48**; FLOAT: **F01–F48**.
- **VAR**: la variable de la fórmula (las que la leen cambian con ella).
- **MOTION**: el tiempo lento de la fórmula (su ritmo, su frase) como valor de nota del tempo: **LIBRE** (a su propio
  paso), después **1/32** hasta **4** compases, rectos, con puntillo (.) y tresillos (T).
- **GRIT** (BYTE): las muestras sostenidas más tiempo, un reductor de frecuencia. **FEEDBK** (FLOAT): la salida vuelve al
  tiempo de la fórmula, de un brillo a un caos.
- **MORPH** (v1.2b1): una segunda fórmula del mismo banco (**ALGO B**) y la mezcla de A a B (**MORPH**; en 0 suena A
  sola, como antes). En BYTE es un crossfade simple; en FLOAT, B se calcula una muestra de cada 8 (con la línea entre
  ellas) y FEEDBK actúa sólo sobre A. Usa los lugares de SEED B y MUTA de USER, que BYTE y FLOAT no usaban.
- **BEND**: dobla el tiempo de la fórmula.
- **LOOP**: encierra el tiempo en una ventana corta que se repite con la nota: la evolución larga de la fórmula queda
  como un tono afinado. Con TIME en **SYNC**, los primeros valores son divisiones musicales (**4 BAR, 2 BAR, 1 BAR, 1/2,
  1/4, 1/8, 1/16, 1/32**): una ventana del tiempo de la canción alineada con el compás; arriba de esas, el tono como
  siempre.
- **SPEED**: la velocidad de la cinta, de **1/256X** a **16X**, con **1X** (como siempre) en el centro: multiplica el
  avance de `t`, así que la altura y el ritmo se mueven juntos, encima de la nota, de MOTION y de LOCK. A la izquierda
  8 pasos por octava (8 octavas para abajo: a 1/256X la fórmula casi se detiene y se oye su evolución lenta), a la
  derecha 16 (4 octavas para arriba). Con TIME en **SYNC** o **FIJO** el reloj de la canción también va por SPEED (en
  las octavas, sobre el compás); las ventanas de LOOP siguen siendo las de la canción. A 16X sobre notas muy agudas `t`
  no pasa de 8 por muestra.
- **RTRG** (en **TIME** y en **MORE**): **ON** (de fábrica) arranca la fórmula desde el principio en cada nota, para que
  la voz toque afinada; con **OFF** el tiempo lento sigue de una nota a la otra. Vale con cualquier TIME.

Los presets de MATH, en el orden de la lista: para tocar, **MATH KEYS, MATH BASS, MATH PAD, MATH LEAD, MATH BELL, FLOAT
PAD**; experimentos, **BYTEBEAT, BYTE VAR, BYTE BENT, BYTE TONE, FLOAT ARP**; y **INIT FLOAT**.

**USER: fórmulas de semillas mezcladas** (v1.1b12)

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| FORMULA | CHIP (hasta FULL) | WAVE | SEED A (0–191) | MEZCLA (0–127) |
| USER | SEED A | SEED B (0–191) | MEZCLA | MUTA (0–127) |
| MOTION | MOTION | GRIT / FEEDBK | BEND | LOOP |

Con WAVE en **USER**, cada semilla aporta cuatro roles:
- **RITMO**: compuertas y patrones euclidianos.
- **TONO**: la forma de onda.
- **NOTAS**: la tabla de notas y la escala.
- **ESPACIO**: capas de bits.

**MEZCLA** pasa los roles de la semilla A a la B de a uno, en un orden propio de cada par. Mientras un rol cambia de
dueño, sus números se deslizan y sus notas cambian de a una; su estructura cambia recién al final. Con MEZCLA en 0 suena
solo A; en 127, solo B. **MUTA** de 1 a 63 empuja los números (más lejos cuanto más alto); de 64 a 127 toma un rol de las
referencias de Juan.

Cada fórmula se juzga antes de sonar, en el núcleo de la interfaz y nunca en el del audio. Se descartan las mudas, las
trabadas, las que tienen demasiada continua y las que cuestan demasiada CPU, así que un sonido nunca se corta por CPU. Si
ninguna pasa en 12 intentos, suena una rampa (`t`). Las mismas perillas dan siempre la misma fórmula, y el proyecto
guarda las perillas (SEED B y MUTA viajan con la parte). SEED A y MEZCLA son destinos de la matriz: un LFO sobre ellas
recorre fórmulas o mezclas, con un fundido corto.

**OCT+** en la página USER **FIJA** la fórmula: la que está sonando pasa a ser el texto propio de la parte y suena tal
cual, sin que las perillas la muevan. Otro OCT+ la **LIBERA**: vuelve la fórmula de las perillas.

Un proyecto anterior carga sin problemas, pero sus partes USER suenan con el generador nuevo a partir de la misma SEED:
no es la fórmula de antes.

Todavía no están en el instrumento (no hay lugar en la flash): SEED C y D y el dueño de cada rol. Están hechos y
probados fuera del instrumento. FLOAT USER y las formas raras de RAREZA usaban la librería de FUNC y se retiraron con
ella (v1.4.8); la perilla RAREZA se guarda y se mezcla como siempre.

**TIME, RTRG y CAOS** (la página **TIME**, después de MOTION; v1.1b11)

El `t` de la fórmula son dos relojes: sus 8 bits bajos corren a la velocidad de la nota (la altura) y los de arriba son
el tiempo lento (el ritmo, la frase). **TIME** decide a qué paso corre el tiempo lento:

- **LOCK** (de fábrica): al paso de C4, sea cual sea la tecla. La tecla cambia solo la altura; el ritmo queda igual en
  todo el teclado. En C4 suena idéntico a KEY.
- **KEY** (antes UNSYNC): al paso de la nota. La tecla acelera toda la fórmula, ritmo incluido (MATH como era).
- **SYNC**: el reloj de la canción es dueño del ritmo (`t >> 13`, un tiempo de negra), la tecla solo de la altura. Con
  SYNC, LOOP es una división musical.
- **FIJO**: la canción es dueña de todo; la tecla solo dispara.

Con MOTION en un valor de nota (1/32 .. 4), LOCK y KEY corren el tiempo lento a ese valor del tempo desde la nota.
**RTRG** (KNOB 2) arranca el tiempo de nuevo en cada nota, con cualquier TIME. **CAOS** (KNOB 3) lleva cualquier fórmula
de como está escrita (0) a rota (127): tramos del tiempo plegados, saltados, realimentados; en vivo, el punch-in **CAOS
MAX** pone todas las fórmulas en CAOS 127 mientras lo mantenés.

Los presets de fábrica y los sonidos nuevos cargan LOCK. Los proyectos y sonidos guardados antes de v1.1b11 cargan como
estaban (KEY, SYNC o FIJO) y suenan igual. Un LOCK guardado y abierto en un firmware anterior se lee como KEY: igual en
C4. El generador pone SYNC en sus partes de MATH. CAOS sigue en las partes de WAVE (página FRAMES).

### 4.2 RADIO: la radio generativa

(v1.7.0: se llamaba ALIEN; un proyecto con una parte ALIEN de antes la carga como RADIO, igual que siempre.)
(v1.6.0) RADIO es una **radio que compone**. No tiene voces propias: cuando sintonizás una estación, **escribe las otras
pistas** (sonidos, patrones, mezcla, efectos, cuatro secciones y las filas del SONG) y las tocan los motores del sistema
(DRUM-W, WAVE, MATH, HIVE). Lo que suena es exactamente lo que queda escrito.

**El dial** (87.5 a 113.0, una sola perilla: **DIAL**) tiene 256 estaciones: **ocho estilos** de 32 estaciones cada uno,
en un anillo donde los vecinos se parecen: **AMBIENT**, **DUB TECHNO**, **DEEP HOUSE**, **TECHNO**, **GABBER**,
**BREAKCORE**, **IDM** y **HIP HOP**. Cada estación es un estilo y una semilla: siempre el mismo tema.

**Un tema** es un loop de cuatro secciones de cuatro compases: **A INTRO**, **B GROOVE**, **C BREAK**, **D DROP**,
encadenadas en 7 a 11 filas con muteos, FILL y VAR al final de cada frase. Cada estilo tiene sus tonalidades y modos, su
tempo, su kit, su bajo (el bombo afinado a la tónica, el sub debajo de 60 Hz), su sidechain y sus efectos; la batería
repite sus compases y la melodía su motivo de dos compases (pregunta y respuesta), que el DROP retoma y desarrolla.
**BREAKCORE** corta un amen a 172–188 BPM (re-secuenciado en corcheas, fusas, rolls de caja, cortes con barrido
invertido, una caída a medio tiempo en el BREAK), con un bombo largo y profundo, un reese de sub, pads oscuros y saturación.

**Sintonizar**: girá el DIAL. La música para, suena la **estática** de la radio, y cuando el dial se queda quieto (unas
décimas de segundo) la estación se escribe y arranca desde su primera fila, con su primer golpe entero. La primera vez,
la radio guarda tu proyecto: **RADIO OFF** lo trae de vuelta tal como estaba (y la canción guardada, intacta). Mientras
la radio está encendida el tema es un borrador: **KEEP** se queda con él (es tu proyecto ahora: SAVE para guardarlo).

**Las teclas** (las de la parte RADIO elegida):

- **Blancas: 16 capturas.** Con la radio encendida, una blanca vacía **captura** la estación (estilo, semilla y la fila
  donde estaba: 4 bytes, guardados con el proyecto). Una blanca con captura la **vuelve a escribir y tocar** desde su
  fila. **OCT+ mantenido + blanca** graba encima; **OCT− mantenido (o SHIFT) + blanca** la borra.
- **Negras**: **SEEK <** y **SEEK >** (el estilo anterior / siguiente del anillo), **STATIC** (mantenida: la estática
  sobre la estación), **NEXT** (la estación siguiente del mismo estilo), **KEEP**, **UNDO** (con la radio encendida: RADIO
  OFF) y **SHIFT**. **SHIFT + NEXT**: RADIO ON / OFF.
- **HOME + SELECT**: en una parte RADIO, KEEP (o RADIO ON si está apagada); en otra, la vuelve RADIO.

**El panel** (estilo mínimo): arriba **RADIO 104.7** (o **RADIO OFF**), la estación (**TECHNO 8**), la sección que suena y
su fila, la tónica y el tempo; en el centro el dial, un anillo con los sigilos de los ocho estilos y el sintonizado bajo la
aguja, que la estática sacude; abajo las 16 capturas, cada una con el sigilo de su estilo.

**Las pistas que escribe son pistas comunes**: muteá cualquiera y queda muda aunque pasen las filas (el mute que hacés
mientras suena el tema manda sobre el de la fila); editá sus sonidos y sus pasos como siempre. Las capturas no son notas:
con REC, las blancas de la parte RADIO no graban nada (sintonizan). Si la parte RADIO pasa a otro motor (otro preset,
el selector) o abrís otro proyecto, la radio se apaga, la música para y se sueltan todas las notas; lo escrito queda
(UNDO lo deshace).

Con MENU › TRACKS 4 la radio escribe tres pistas (batería, bajo, acordes); con TRACKS 6, cinco (+ melodía y arpegio).
Un proyecto de antes (v1.4–v1.5.0) carga sin problemas: sus capturas pasan al estilo más cercano con su semilla (suenan
distinto: es otra radio).

### 4.3 WAVE

WAVE es un wavetable como los sintes de wavetable por software, pero cada tabla la dibuja una ecuación. **POS** recorre
los "cuadros" que dibuja la fórmula. WAVE dibuja cada fórmula una vez en una tabla de 128 puntos (y la vuelve a dibujar de
a poco cuando movés POS), y todas las voces de la pista la leen: suena igual que la fórmula escrita y cuesta mucho menos.
BITS, STEP y NOISE, CAOS y una pista de una sola voz siguen calculando la fórmula exacta.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| WAVE | A | POS | WARP | AMT |
| OSC B | B | MIX | DETUNE | SUB |
| UNISON | VOICES (AUTO, 1–7, n OCT, n 5TH) | WIDTH | BLEND | DETUNE (cuánto se separan) |
| FRAMES | FRAMES (SMOOTH, STEP, SEQ, SEQ ST) | RATE (de WSEQ) | CAOS | — |
| WSEQ | — | FRAME (el del paso) | LEN | GLIDE |

- **A** y **B**: la tabla de cada oscilador, una de dieciséis fórmulas:

  | Nombre | Qué hace POS |
  | --- | --- |
  | **SINE** | un seno puro |
  | **FM2** | un modulador 2:1, POS su índice |
  | **FMR** | la relación y el índice suben con POS |
  | **TRISY** | un triángulo sincronizado hacia arriba |
  | **SAWSQ** | de sierra a cuadrada |
  | **DRIVE** | un seno saturado |
  | **RING** | anillado con un parcial |
  | **FOLD** | plegado |
  | **ODD** | crecen los parciales impares |
  | **PULSE** | POS el ancho del pulso |
  | **STEP** | un seno escalonado, menos escalones hacia abajo |
  | **BITS** | el byte de la fase XOR el de POS |
  | **FORMT** | un seno sincronizado en una ventana |
  | **NOISE** | un ciclo de ruido, más fino hacia arriba |
  | **SINTR** | de seno a un triángulo una octava arriba |
  | **SATUR** | dos parciales en fase, saturados |

- **POS**: la posición (la variable A de la fórmula). Es también el destino **SHP** de la matriz.
- **WARP**: cómo se dobla la fase antes de la fórmula: **OFF, SYNC, BEND, MIRROR, QUANT, FM** (B dentro de la fase de A),
  o el espectro: **SMEAR** (cada armónico se derrama en los de arriba), **SKEW** (los armónicos estirados hacia arriba),
  **SHEPRD** (seis octavas bajo una campana: subir POS no termina nunca), **DISPRS** (cada armónico girado). **AMT** es
  su cantidad. Dos WARP son voces enteras, de las referencias: **XOR3** (tres fases, dos de ellas saltando una octava
  cada dos semicorcheas, por un modelador XOR y un pasabajos que cae en cada semicorchea) y **OCT3** (tres cuadradas a
  una octava de distancia con vibrato, cada una cayendo con su propio tiempo); A, B, MIX, DETUNE y SUB no las tocan.
- **MIX**: de A a B.
- **DETUNE**: en 0 una voz; subiendo, tres voces abiertas alrededor de la nota.
- **SUB**: un seno una octava abajo.
- **FRAMES**: la fórmula se dibuja en hasta ocho cuadros a lo largo de POS y se lee entre ellos muestra a muestra: el
  LFO, la envolvente, la matriz o WSEQ mueven POS sin redibujar nada. **STEP** salta al cuadro más cercano; **SEQ** toca
  la secuencia de **WSEQ** (los pasos del STEP MOD como cuadros, con su LEN y su GLIDE).
- **UNISON**: hasta siete voces abiertas (**AUTO**: una con DETUNE en 0, si no tres), en octavas (**n OCT**, como un
  SHIMMER) o en quintas (**n 5TH**); **WIDTH** las abre en el estéreo, **BLEND** saca la del centro. El nivel queda igual
  con cualquier cantidad.

Presets de WAVE: **INIT WAVE, FM KEYS, SAW PAD, SYNC LEAD, SUB BASS, BIT TABLE, FM BELL, FORMANT, REESE, ACID BASS, FM
GROWL, 808 BOOM, WOBBLE, SWEEP PAD, MORPH PAD, GLASS PAD, PWM STRNG, SUPERSAW, SHIMMER, DARK DRONE, FM PLUCK, METAL PLK,
YAH LEAD, CHIME, NOISE RISE, SHEPARD, PPG STEP, WAVE SEQ, HYPER SAW**.

### 4.4 DRUM-W

DRUM-W es la batería de BYTE: ocho pads, **BD SD CP CH OH TM RS CB** (bombo, caja, palmas, hat cerrado, hat abierto,
tom, rim, cencerro). Cada pad son dos **wavetables** (las mismas dieciséis fórmulas de WAVE), **A** y **B**, unidas por una
estructura, con una envolvente y un LFO que mueven la posición, un cuerpo (afinación y barrido) y un ruido filtrado.

**Los kits**: DRUM-W (el de fábrica), 909 CLUB, 808 BOOM, LOFI DUST, INDUSTRIAL, ACOUSTIC, DUB ROOTS, TECHNO RAW,
BREAKS, HIP HOP, LATIN PERC y FLOAT KIT. Cargar uno carga el kit completo en la parte. Hay **un kit por parte**,
compartido por todas las pistas DRUM-W: si otra pista toca DRUM-W, recorrer kits en una pista distinta lo deja como está
("KIT OF T4 KEPT").

Las páginas van en tres grupos: **PLAY** (todo el kit), **PAD** (un pad: KNOB 1 lo elige) y **KIT**.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| PLAY | WT POS | MORPH | DECAY | STRIKE |
| WAVE | PAD | TABLE A | POS | TABLE B |
| SHAPE | PAD | STRUCT | AMOUNT | RATIO |
| MOVE | PAD | ENV | DECAY | LFO |
| BODY | PAD (con su lado A / B) | PITCH | SWEEP | DECAY |
| NOISE | PAD | NOISE | CUTOFF | TYPE |
| COLOR | ATTACK | FOLD | GAIN | CUTOFF |
| MIX | PAD | LEVEL | STEREO | METAL |
| SEND | PAD | BUS (OFF, CHO, DLY, REV) | AMOUNT | TONE (el tono del kit) |
| SNARE | BODY | TUNE | WIRES | LENGTH |
| KICK | CLICK | DRIVE | PART | DUCK |
| CURVE | SWEEP | SNAP | METAL | CUBE |

- **PLAY**: perillas para todo el kit mientras toca. **WT POS** (v1.2b1, antes FEEDBK) corre a la vez el lugar de cada pad
  en sus tablas (y el de su lado B), plegándose al final de la tabla; en 0 el kit suena tal como fue diseñado. Es destino
  de la matriz. **MORPH** lleva cada pad de su lado A a su lado B.
- **WAVE**: las dos tablas del pad y dónde está su posición (**POS**). Cada kit de fábrica trae además su propio
  **tono** (cuánto corre las posiciones y aclara el ruido de todos los pads), fijo y guardado con el kit en el proyecto:
  antes lo movía la perilla WAVE de PLAY, que sonaba como un FM lento sobre la afinación (ver abajo).
- **SHAPE**: cómo se unen A y B: **STRUCT** **MIX, FM, RING, SYNC** o **FOLD**; **AMOUNT** cuánto; **RATIO** la relación de
  B (1/2 a 8).
- **MOVE**: la envolvente que mueve la posición al golpe (**ENV**, su **DECAY**) y un **LFO**.
- **BODY**: la afinación, el barrido (**SWEEP**) y el decay del lado que estás editando.
- **NOISE**: el ruido, su corte y su **TYPE** (blanco, rosa, marrón, violeta o resonante, con filtro HP, BP o LP).
- **COLOR**: el kit entero: **ATTACK** (la subida de un ADSR), **FOLD**, **GAIN** (de limpio a +12 dB) y **CUTOFF**.
- **MIX**: el nivel del pad, el estéreo del kit y **METAL**, un pasabanda sobre los metales.
- **SNARE**: el cuerpo de la caja (**BODY**, su afinación **TUNE**) y su bordona (**WIRES**, **LENGTH**). En 0 la caja
  suena como antes.
- **KICK**: **CLICK** (un golpe de ruido al principio) y **DRIVE**; **PART** y **DUCK** eligen cuánto bombea cada parte
  con el bombo (**MASTER**: el DUCK del master).
- **CURVE**: las leyes de las referencias en lugar del pad, cada perilla cuánto: **SWEEP** el bombo (un seno que cae
  hiperbólico; en el bombo, PMOD es la velocidad del barrido), **SNAP** la caja, **METAL** los hats (seis cuadradas),
  **CUBE** el ducking del master. En 0 (OFF) el kit suena como antes.

La página PLAY dibuja el kit como un radar: cada pad un sector con su tabla, y el que suena se enciende.

**Mutes**: GLO mantenido + teclas negras 7–10 mutean los grupos KICK, SNARE, HAT, PERC; EDIT mantenido + teclas negras
1–8 mutean cada pad. **EDIT + SELECT** tira los dados del kit. **EDIT + F3** (INIT) trae de vuelta el kit de fábrica.

Los punch-in blancos de las fórmulas (HALF, WOBBLE, REPEAT, STEP, BITS, MIRROR, SCRAMBLE) también actúan en DRUM-W:
cambian cómo se recorren los pasos y al soltar vuelven a tiempo.

El kit se guarda con cada parte del proyecto, no con los presets de usuario.

**FEEDBK en lugar de WAVE.** Hasta la 1.0, la primera perilla de PLAY era **WAVE**: corría a la vez el lugar de cada pad
en sus tablas y el corte del ruido. Como varias tablas son de fase o de sync (FM2, FMR, TRISY, FORMT, RING), moverse en
ellas cambia el índice de modulación y qué parcial domina (en el bombo, de ~40 a ~130 Hz; en el tom, de ~140 a ~690 Hz),
y en los pads con ruido de pasabanda o resonante (caja, rim) mover el corte es mover un pico afinado: todo eso se oía
como un FM lento sobre la altura en cada pad. Ahora esa perilla es **FEEDBK** y el lugar queda donde lo puso el kit.
Un proyecto anterior abre sonando igual: el WAVE que tenía su pista DRUM-W pasa a ser el tono del kit y FEEDBK empieza en
0. Un preset de usuario de DRUM-W anterior carga con FEEDBK en 0. Desde la v1.2b1 esa perilla es **WT POS**: el valor de
FEEDBK de un proyecto se lee como WT POS. La página **SEND** volvió: el envío de cada pad (BUS y AMOUNT) y, en KNOB 4, el
**TONE** del kit.

### 4.5 Las páginas comunes

Valen para MATH, WAVE y HIVE. Los grupos de EDIT son **SOUND** (las páginas del motor), **TONE** (FILTER, TONE), **FOCUS** y
**PLAY** (PLAY, MORE).

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| FILTER | TYPE | CUT | RES | IMAGE |
| TONE | KEY TRK | CRUSH | LIFE | — |
| FOCUS | el parámetro (E1–E8) | su valor | SRC (el slot de la matriz que apunta a él) | AMT |
| PLAY | POLY | GLIDE | UNISON | VEL |
| MORE (MATH) | RTRG | GL MODE | UNISON | GAIN |
| MORE (WAVE, HIVE) | VOICES | — | — | GAIN |

**FILTER**: **TYPE** LP, HP, BP, **COMB**, **COMB-** (filtros peine afinados a la nota: CUT los mueve, RES es cuánto
resuenan; COMB metálico, COMB- hueco, de armónicos impares) o **LP24** (un pasabajos de 24 dB/oct); **CUT**; **RES**;
**IMAGE** (las voces repartidas en el estéreo).

**TONE**: **KEY TRK** (el corte sigue a la nota, 0–100 %; un paso más allá de 100 %, **NOTE**: el corte cae en el
semitono de la nota y el pico de la resonancia sobre ella), **CRUSH** (el reductor de bits de la pista) y **LIFE** (el
LIFE de esta pista, ver [LIFE](#5-life)).

**FOCUS**: un parámetro del motor en grande, con su barra térmica y cuánto lo mueve la matriz; abajo los ocho con sus
barras. **KNOB 1** lo elige, **KNOB 2** lo ajusta, **KNOB 3** la fuente del slot de la matriz que apunta a él (subirla
desde OFF toma un slot libre), **KNOB 4** el AMT.

**PLAY**: **POLY** (POLY, MONO, LEG, UNI, DRONE), **GLIDE**, **UNISON** (cuánto se abren las voces de UNI) y **VEL**
(cuánta velocidad le llega al sonido: 0 % toca todo parejo). **DRONE** deja sonar la nota al soltarla; la siguiente se
desliza hasta ahí. Para apagarlo, tocá otra vez sola la tecla de una nota que suena, o MUTE.

**MORE**: en MATH **RTRG** y **GL MODE** (RATE o TIME: cómo se mide el glide); en WAVE y HIVE **VOICES** (cuántas
voces puede usar la pista, 1–8: menos voces, menos CPU). En todos, **GAIN** (KNOB 4): de 0 a +12 dB, limpio, hacia la
rodilla suave; no distorsiona.

### 4.6 HIVE

HIVE es **un cuerpo que algo de BYTE golpea o sopla** (v1.4.4: el motor nuevo, el CUERPO de la investigación; las
cuerdas de antes son uno de sus materiales). La **fuente** es una fórmula de MATH (B01..B48), **el sonido de las otras
pistas** (el tema la toca) o un **pad del kit de DRUM-W**; el **cuerpo** son doce modos resonantes (el cuerpo de la caja
de DRUM-W, de dos modos, llevado a doce), cada uno a su razón de la nota, o **las cuerdas** de HIVE. Cada voz tiene su
cuerpo (hasta 4 voces); las cuerdas son de la parte: las teclas que mantenés las afinan.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| BODY | MATERIAL | DECAY | BRIGHT | STIFF |
| STRIKE | SOURCE | FORMULA / LISTEN / PAD | GRAIN / LEVEL / PITCH | LENGTH |
| TOUCH | PLACE | SPREAD | BITE | VAR / TUNE |
| MOTION | RATE (del LFO) | SHAPE (LFO DEST) | FILTER (LFO DEST) | FILTER (ENV DEST) |

En HOME las cuatro perillas de HIVE son **MATERIAL, DECAY, BRIGHT, PLACE**.

- **MATERIAL**: de qué está hecho el cuerpo. **BAR** (una barra libre: 1, 2,76, 5,40...: gamelan, glockenspiel),
  **BELL** (una campana: el zumbido una octava abajo, la tercera menor), **SKIN** (una membrana: tom, timbal, bombo
  afinado), **PLATE** (una placa), **GLASS** (un cuenco de vidrio: largo, parejo), **WOOD** (madera: marimba, los agudos
  mueren rápido), **BYTES** (las razones de los modos son **los bytes de la fórmula**: cada fórmula y cada VAR es otro
  instrumento) y **STRNG** (las cuatro cuerdas de HIVE: ver abajo).
- **DECAY**: cuánto suena el cuerpo (60 dB), de 30 ms a unos 30 s, por el material (la campana y el vidrio el doble,
  la piel y la madera la mitad). En STRNG es el de antes: igual en todo el teclado y pasado 100 **SELF**, se sostienen
  solas.
- **BRIGHT**: la dureza del golpe (de fieltro a acero) y cuánto más rápido mueren los modos de arriba. En STRNG, TONE.
- **STIFF**: estira los modos de arriba (de afinado a metálico, inarmónico). En STRNG, el de antes.
- **SOURCE**: **MATH** (una fórmula), **TRACK** (las otras pistas, el bloque anterior: lo que lee una fórmula como
  O1..O6) o **PAD** (un pad del kit, como lo toca DRUM-W).
- **FORMULA** (MATH): B01..B48, las de MATH BYTE, compiladas como las compila MATH (al cambiarla, el golpe espera
  un bloque, 1,5 ms, a que esté lista). **LISTEN** (TRACK): **ALL**, **DRUMS** (las partes DRUM-W) o **T1..T6**.
  Nunca se escucha a sí misma, ni a otra HIVE que escucha (sin realimentación). **PAD** (PAD): KICK, SNARE, CLAP, HAT C,
  HAT O, TOM, RIM, BELL.
- **GRAIN** (MATH): la velocidad de la fórmula, de 500 Hz a 122 kHz (8 kHz al medio). **LEVEL** (TRACK): cuánto entra.
  **PITCH** (PAD): la altura del pad.
- **LENGTH**: el golpe, de medio milisegundo a 120 ms (la misma energía a cualquier largo). Pasado **96, BLOW**: la
  fuente sopla (o frota) mientras la tecla está apretada, más fuerte hacia arriba, y el golpe se apaga: en 127, solo
  el soplo. Con TRACK, en 127 el cuerpo resuena con el tema mientras mantenés.
- **PLACE**: dónde se golpea: los modos con un nodo ahí suenan menos (en el borde brillante, al medio hueco). En STRNG,
  el de antes.
- **SPREAD**: desafina los modos (batidos, de una campana a un coro de metales). En STRNG, SWARM: hasta la mitad
  desafina las cuerdas, pasada la mitad cada una mueve el largo de su pareja (de un batido a un aullido).
- **BITE**: el cuerpo saturado (x1 a x8): más denso y fuerte, de un tom a un golpe de gabber. En STRNG, dentro del lazo.
- **VAR**: la variable de la fórmula (B17..B31, B43..B48 la usan) y, en BYTES, otro instrumento. **TUNE** (STRNG): la
  afinación de los pares: **5+9**, **UNI**, **4+8**, **OCT**, **MIN7**, **MAJ7**, **TRI**, **SUB**.
- **MOTION**: el LFO de la pista (RATE, y la profundidad de LFO DEST en SHAPE y en FILTER) y ENV DEST en FILTER. SHAPE
  mueve SPREAD; FILTER (CUT) mueve BRIGHT (en los cuerpos, la dureza del golpe).

La velocidad es la fuerza del golpe. Las ocho perillas son destinos de la matriz, sin saltos al moverlas. El panel
muestra los modos como barras, cada una en su lugar sobre la nota (todo el material de un borde al otro), tan altas como
suenan, con una línea tan larga como DECAY; arriba la fuente (la fórmula, las pistas que escucha o el pad) y el
material con sus modos. Con STRNG son las cuatro cuerdas en los intervalos de TUNE.

Presets: **GAMELAN, MARIMBA, CAMPANA, VIDRIO** (un cuenco soplado), **SIMPATIA** (las cuerdas que toca el tema: mantené
un acorde y el bombo y los hats salen afinados en él), **ARCO** (cuerdas frotadas, un drone en DRONE), **KOTO**,
**PIEL 808** (una piel que golpea el KICK del kit: un bombo afinado), **BAJO CUERPO** (una piel soplada que ondula con
el LFO), **METAL ROTO**, **CHAPA** (una barra que golpea la SNARE del kit, toda BITE) y **BYTES**. GEN usa HIVE en más
o menos una de cada cuatro canciones, para un pad o una textura (VIDRIO, ARCO o SIMPATIA según el género), con SPREAD
según COMPLEX y el envío al delay según el espacio del género.

**Proyectos y sonidos de antes de la v1.4.4** (las cuerdas, v1.1b9 a v1.4.3) abren como **STRNG** con el sonido más
cercano: DECAY, SWARM (SPREAD), STIFF, TONE (BRIGHT), PLACE y BITE quedan igual; TUNE igual; **STRIKE** pasa a una
fórmula, un GRAIN y un LENGTH (PLUCK: B02, GRIT: B10, KNOCK y NOISE: B06 cortos, FELT: B08 lento, PULSE: B02 y un poco
soplado, RAIN: B07 soplado, NONE: B06 soplado); **BOW** pasa a BLOW (LENGTH 96 en adelante); **HOLD ON** pasa a la
voz **DRONE** de la pista (STOP, MUTE o PANIC la sueltan, como antes); **BLOOM** pasa al envío al delay de la pista
(TIME queda en el delay). Un proyecto o un sonido guardado con la v1.4.4 lleva una marca y abre tal cual.

El nombre que muestra (el sonido suena con sus propios valores convertidos):

| Antes | Ahora | Antes | Ahora | Antes | Ahora |
|---|---|---|---|---|---|
| DRONE QUINTA | ARCO | CHELO | ARCO | ABISMO | ARCO |
| VIDRIO | VIDRIO | COLMENA | SIMPATIA | PLACA | METAL ROTO |
| KOTO | KOTO | AULLIDO | ARCO | SITAR | KOTO |
| CAMPANA | CAMPANA | TANPURA | KOTO | LLUVIA | SIMPATIA |

### 4.7 EXT: AUDIO IN y SWARM

EXT volvió en la v1.3b7 (de la 0.16 a la v1.3b3 no estaba: una pista EXT sonaba como MATH). Es el motor 15 de siempre:
**un proyecto viejo con pistas EXT abre y suena como EXT**, con sus valores. Va último en PRESETS (después de HIVE) y
en el orden de PROGRAM CHANGE (los números de los demás motores no cambian).

**AUDIO IN.** El FM-1 no tiene entrada de línea analógica: su entrada es la de audio USB. Dos maneras:

- **Desde una computadora**: MENU › SYSTEM › USB en **IN+OUT** (o **STEMS+IN**). Lo que la computadora reproduce hacia el
  FM-1 entra por ahí (44,1 kHz estéreo).
- **Una interfaz de audio** class-compliant en el puerto USB: MENU › SYSTEM › USB en **HOST** (la misma que sirve para un
  teclado USB-MIDI). Una fuente de línea, un micrófono o un sinte entran por la interfaz.

Sin una pista EXT, lo que entra por USB IN+OUT se mezcla en la última pista viva, como antes. Con una pista EXT la entrada
va sólo a ella y pasa por toda su cadena: FILTER, DIST, LEVEL, PAN, los envíos, los mutes y la matriz.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| EDIT 1 (INPUT) | SOURCE: IN 1, IN 2, 1+2, STEREO, SWARM | GAIN (64 = 0 dB, 127 = +12 dB) | GATE (una compuerta de ruido) | MODE: THRU / KEYS |
| EDIT 2 (COLOR) | WIDTH (el ancho de STEREO) | RING (con KEYS: multiplica por un seno a la altura de la nota) | BITS | RATE (muestras retenidas: 1 .. 32) |

- **THRU**: suena todo el tiempo. **KEYS**: sólo mientras suena una nota, con su envolvente (ATK DEC SUS REL); los pasos
  del secuenciador la abren y la cierran: un trance gate. Dos pistas EXT pueden tomar IN 1 e IN 2 cada una.
- La fuente **FOLLOW** de la matriz (LFO › MATRIX) es la envolvente de la entrada: la entrada puede abrir el filtro de
  otra pista, mover un envío, etc.
- En EDIT, la pantalla muestra los dos medidores de la entrada (encendidos los que toma SOURCE), la línea del GATE y
  FOLLOW en el medio.
- Presets: IN 1, IN 2, IN 1+2, STEREO IN, MIC GATE, SPACE IN, TRANCE GATE, RING IN, CRUSH IN.

**SWARM** (SOURCE en SWARM). Un drone hecho del entorno: con MENU › SYSTEM › BLUETOOTH en **AIR** (el escáner), cada
dispositivo que se oye alrededor (celulares, relojes, auriculares, computadoras) es una voz, ocho como mucho. Su nota sale
de su dirección (en la ROOT / SCALE de la pista), su volumen de su señal, cada anuncio es un golpe en la grilla del tempo,
y cada familia (Apple, Microsoft, Google / Samsung / relojes) tiene su timbre. Encima toca una **voz principal** cuya
melodía sigue la cercanía: con un celular conectado en ON, PROX; si no, el dispositivo más cercano. Sin nadie alrededor
suenan los relojes del propio FM-1: SWARM nunca queda mudo.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| EDIT 1 | SOURCE | PLUCK (0 drone .. golpe en cada anuncio) | FM (los bytes del dispositivo como modulador) | MODE: THRU / KEYS (las teclas lo transportan y lo abren) / >T1 .. >T6 |
| EDIT 2 | IMAGE (cada golpe en el panorama) | DRIFT (cada golpe dobla la altura) | OCTAVE (octavas; pasada la mitad, grados de la escala) | CHAOS (el techo de la modulación cruzada, el fold y el ring) |
| SWARM | SIDE: FAR / NEAR | RATE (1/1 .. 1/32) | MOVE (pedal, vecinas, arpegio, saltos) | TONE |
| SWARM 2 | SIDE | NOISE | MOD | NOW (dónde está la mezcla FAR .. NEAR, y quién la da: PROX, AIR o SELF) |

FAR y NEAR son dos estados, como las A / B de un sonido: la cercanía los mezcla. Cuantos más dispositivos, más profunda la
modulación (CHAOS es el techo). Presets: SWARM, SWARM PLUCK, SWARM CHOIR. SWARM y una entrada USB pueden sonar a la vez en
dos pistas.

(v1.5.1, como en JIANT FM) **MODE >T1 .. >T6**: el enjambre toca el motor de esa pista (por ejemplo una pista MATH) y sus
propias voces callan. Cada golpe de un dispositivo en la grilla es una nota en esa pista (la de su dirección, con el paseo
de OCTAVE; en una pista DRUM, un pad), con su nivel como velocidad y el largo de PLUCK (2,5 pasos .. medio paso); la voz
principal también. Una nota por voz (nueve como mucho, menos si la pista tiene menos voces). Elegir la propia pista de
SWARM es como THRU. Al volver a THRU / KEYS, o si la pista deja SWARM, las notas se sueltan.

**CPU.** Una pista EXT con la entrada en THRU cuesta ~1 % de un núcleo; SWARM con seis dispositivos ~13 % (nueve voces FM
por muestra). Sin una pista EXT, nada de esto corre.

**En el emulador**: abajo del panel, **EXT: AUDIO IN and SWARM**: el micrófono o la entrada de línea de la computadora
(el navegador pide permiso), o una señal de prueba (un diente de sierra a la izquierda, una cuadrada a la derecha, un
cuarto de segundo sí y uno no), y un enjambre Bluetooth simulado (tres dispositivos que se acercan y se alejan; el
deslizador fija la cercanía del primero).

---

### 4.8 ALIEN: la radio de fórmulas, sampleada

(v1.7.0) ALIEN es una **radio sintética**: no escribe en otras pistas, **suena dentro de su propia parte**, hecha de
fórmulas de la máquina de MATH (las referencias del dueño portadas elemento por elemento: el bombo de seno barrido hasta
~45 Hz, la caja de ruido menos su pasabajos más un tono, los hats de cuadradas y ruido, el bajo XOR3, el lead de los bits
de la fase, los pads lejanos con novena, el sidechain cúbico, drones y cuerdas). Y la tocás **como un sampler**.

**La radio** (página **RADIO**: **DIAL**, **BAND**, **LEN**, **MODE**):

- **DIAL** elige la estación (87.5 a 113.0). Cada estación es un **género** y una semilla: su carácter es siempre el
  mismo (su género, su tónica, su paleta), pero **las canciones que pasa son siempre nuevas**: cada vez que prendés la
  radio empieza otra tanda, que no se repite nunca.
- **BAND**: **OFF** (la radio callada; las capturas siguen sonando), **ALL** (todo el anillo: estaciones vecinas, géneros
  vecinos, y veinte estaciones seguidas recorren todos), o una banda: **CHILL**, **DUSTY**, **BREAKS**, **CLUB**,
  **RETRO**, **GLITCH**.
- Los 18 géneros, en el anillo: AMBNT, DUB, LOFI, BOOMBP, TRAP, DUBSTP, DNB, JUNGLE, BRKCOR, IDM, FTWORK, UKG, HOUSE,
  CITYPP, SYNTHW, ELECTR, TECHNO, GABBER. Cada uno es una fila de una tabla (tempo, swing o medio tiempo, patrones de
  bombo, caja y hats, bajo, acordes, melodía, sidechain y plantillas), no código por género.
- Cada canción tiene su **forma**: de 3 a 8 secciones (intro, verso, estribillo, break, subida, drop, puente, final) de 2
  a 16 compases, con elementos que entran y salen, medio tiempo y un cambio de tono. Entre canciones: un corte, un
  fundido, un encime, estática o un interludio.
- **El tempo es el del proyecto** (a x1/2, x1 o x2, el más cercano al del género), así lo que capturás entra en tu
  secuencia.
- **LEN**: el largo de una captura (un tiempo, 1, 2 o 4 compases). **MODE**: **GATE** (la captura se corta al soltar) o
  **1SHOT** (suena hasta su final).

**Capturar y tocar** (las teclas de la parte ALIEN elegida):

- **OCT+ mantenido + blanca**: captura lo que está sonando en esa blanca (16 lugares). No guarda audio: guarda dónde
  estaba la radio (12 bytes: la canción, el compás, el paso, el largo), y como las fórmulas son deterministas, la
  captura suena **igual, bit a bit, cada vez**. **OCT− mantenido + blanca** la borra.
- **Una blanca** toca su captura como una **voz** de la parte, desde su principio: **no reinicia la canción, ni la
  radio, ni el transporte, ni toca las otras pistas**. La misma blanca otra vez corta a la anterior con un fundido de
  menos de 1 ms. Hasta tres capturas a la vez.
- **Página CHOP** (**SLOT**, **SLICES**, **PITCH**, **LEVEL**): SLOT elige la captura que editás; **SLICES 4 / 8** la
  corta en rebanadas en blancas consecutivas (como un sampler de breaks); **SLICES PITCH** toca esa captura en todas las
  teclas, transpuesta desde C3 (más aguda, más rápida, como una cinta); **PITCH** la transpone en semitonos; **LEVEL** su
  volumen.
- **Secuenciar**: con **REC** (en vivo o paso a paso) las blancas se graban como notas: qué captura o rebanada, en qué
  paso, con su largo y su velocidad. **Nunca un TIE.** Después se editan, mueven, ratchetean, con probabilidad y micro
  timing como cualquier nota.

**La pantalla**: la estación (su género y número), la banda y la frecuencia; la sección y el compás de la canción; la
forma de onda de la radio; y las 16 capturas como pads (llenos si tienen algo, encendidos mientras suenan, el SLOT
elegido enmarcado).

Una sola parte ALIEN suena a la vez (la primera); las capturas se guardan con el proyecto (un firmware anterior las
ignora y toca la parte como su motor 0).

## 5. LIFE

LIFE hace que **las pistas se muevan entre sí** con su sonido: cada pista cambia según lo que suenan las otras. Es el LIFE
de **JIANT FM** (desde BYTE v1.3b6): cuatro perillas con nombres claros, todas en 0 de fábrica, y cada una se escucha
sola. No es un efecto encima de la mezcla: mueve el filtro, el timbre, el paneo y los envíos de cada pista, bloque a
bloque, y después los devuelve a como estaban. Los sonidos, los presets y los proyectos no se reescriben nunca.

### HOME › LIFE

Es la primera página de HOME (tocá HOME desde MACROS hasta dar la vuelta, o SELECT a la izquierda).

| Perilla | Control | Qué hace |
| --- | --- | --- |
| **KNOB 1** | **FILTER** | El filtro de cada pista se mueve con las otras: las notas de las otras lo mueven en un sentido, los golpes de un kit (DRUM-W) en el otro. Con el filtro abierto (como en casi todos los sonidos de BYTE) las otras notas lo cierran y los golpes lo abren; con el filtro cerrado, al revés. En MATH, FUNC, DRUM-F y HIVE es el filtro de las voces; en WAVE y DRUM-W, el CUTOFF de la pista. |
| **KNOB 2** | **TIMBRE** | El timbre de cada pista se mueve con las otras. En las fórmulas (MATH, WAVE) es el **intercambio de fórmulas** de BYTE: una voz toma números, fragmentos de onda y fase (LINK) de las otras notas que suenan a la vez. En DRUM-W mueve el COLOR del kit; en HIVE, su forma. |
| **KNOB 3** | **STEREO** | Cada pista se corre por el estéreo empujada por el sonido de sus vecinas (cuanto más fuerte suenan, más lejos), una para cada lado, balanceándose al ritmo que marca la anterior. En silencio vuelve a su PAN. |
| **KNOB 4** | **FX** | Los envíos a la **REVERB** y al **DELAY** de cada pista respiran con las otras. |

**Todo en 0 es apagado, bit por bit**, y no gasta CPU. Hasta 60 cada perilla crece pareja; de 60 a 100 se curva y en 100
llega a unas 2,5 veces más: **en 100 es extremo**. Al girar una perilla el pie de pantalla la dice entera, por ejemplo
**LIFE STEREO 40 %**.

### Quién mueve a quién

- Las pistas forman una **ronda** (las que no están muteadas, en orden; la última vuelve a la primera). A cada pista la
  mueve sobre todo **la anterior** en la ronda (cuatro veces más que las demás); con dos pistas, cada una a la otra.
- Los **golpes de un kit** (DRUM-W) empujan en un sentido y las **notas** de las otras pistas en el otro.
- Con **una sola pista sonando** no hay nadie que la mueva: FILTER, STEREO y FX no hacen nada. TIMBRE sí puede
  intercambiar entre notas de la misma pista (un acorde).
- Mute y solo sacan a la pista de la ronda.

La pantalla dice **LIFE** en grande con **ON** u **OFF** debajo, y dibuja una línea de cada pista a la que mueve, más
brillante y gruesa cuanto más fuerte suena la que mueve (las de TIMBRE, entre las notas que se están intercambiando). Arriba
a la derecha, cuántas líneas hay.

### El LIFE de cada pista

**EDIT › TONE, KNOB 3** es el LIFE propio de la pista, 0–100 % (100 de fábrica): cuánto la mueve LIFE (las cuatro
perillas). En 0 la pista queda afuera: no la mueven (y en TIMBRE tampoco da). En la matriz, **LIFE** es una fuente (la
respiración de la pista), **BEING** otra (su altura en la página LIFE) y **LIFE** un destino (el LIFE de la pista,
sumado); DRONE CLAY también lo tiene como destino.

### Para escucharlo

1. Hacé sonar dos o tres pistas a la vez: un kit, un bajo de MATH y un pad de WAVE, por ejemplo.
2. HOME › LIFE: subí **FILTER** a 30–50. Los golpes del kit abren el filtro del bajo y el pad lo cierra.
3. Subí **STEREO**: cada pista se va para un lado cuando las otras suenan.
4. **TIMBRE** cambia las fórmulas que suenan juntas; **FX** hace respirar la reverb y el delay.
5. Muteá una pista para escuchar qué aportaba.

### Lo que conviene saber

- **El generador arranca siempre con LIFE en 0**, en todas sus formas (LOOP, PARTS, SONG, MY LOOP).
- LIFE se guarda con el proyecto (las cuatro perillas y el LIFE de cada pista).
- **Proyectos viejos** (hasta v1.3b3, el LIFE de antes: LIFE NUM FRAG LINK): su LIFE abre como **TIMBRE** (era el
  intercambio de fórmulas), FILTER, STEREO y FX en 0, y el LIFE de cada pista como estaba. NUM, FRAG y LINK quedan en
  su balance de fábrica (65, 60, 40); un proyecto con los tres en 0 (LIFE no hacía nada) abre apagado. Un firmware
  anterior abre un proyecto nuevo con LIFE apagado.
- **LIFE MAX** (FX mantenido + **A#4**) pone las cuatro al 100 % mientras lo mantenés (y el intercambio de TIMBRE con
  NUM, FRAG y LINK al 100 %), sin guardarlo.
- Con mucha carga, la protección le saca el intercambio de TIMBRE a todas las pistas menos a la elegida (con un
  deslizamiento) y se lo devuelve unos 2 s después de que se calma. Ver [CPU y rendimiento](#17-cpu-y-rendimiento).

---

## 6. El generador

Hay tres generadores: la **radio de RADIO**, que escribe en las pistas el tema de la estación que sintonizás (ver
[RADIO](#42-radio-la-radio-generativa)), **TRACK GEN**,
que escribe solo la pista elegida, y (v1.4.8) las **IDEAS** de HOME, un loop al azar en todas las pistas. (v1.4.2: la pantalla GEN, sus piezas, FORM, MY LOOP y RESOUND salieron: RADIO es el
único generador de temas. Las partes de GEN siguen en SEQ + SELECT y TRACK GEN.)

### IDEAS: el generador mínimo de HOME

(v1.4.8) En HOME, **mantené OCT+** medio segundo: BYTE tira una idea en todas las pistas que no estén muteadas. Una
tarjeta la nombra, por ejemplo **IDEA 03** y debajo **124 BPM  D DORIAN**. Otra vez OCT+ mantenido: otra idea. **OCT−
mantenido** vuelve a la anterior tal cual era (las últimas ocho); antes de la primera, a la música que tenías antes de
empezar (es el punto de **UNDO**: GLO + G4 también la trae). OCT+ y OCT− **tocados** siguen moviendo la octava (al
soltarlos).

- **T1** el bajo, **T2** la batería, **T3–T5** los acordes, la melodía y el arpegio (en un orden que cambia con cada
  idea), **T6** la percusión (con MENU › TRACKS 6).
- **La batería**: un kit de fábrica de **DRUM-W**; cada carril es un ritmo de **SEQ › EUCLID** (HITS, STEPS y ROTATE
  propios: el bombo, el backbeat, los hats, y a veces clap, tom, rim y campana sobre 6, 8, 12 o 16 pasos), con ACCENT,
  GHOST, RATCHET y VARY al azar.
- **Las pistas melódicas**: el **ROLE** de EUCLID (BASS, CHORDS, MELODY, ARP) en una tonalidad y una armonía
  compartidas: la progresión de **SCL › HARMONY** (la del género, si el modo la acepta) mueve a todas juntas.
- **Los sonidos**: para cada rol, un motor y un preset que le quedan (**WAVE**, **MATH** o **HIVE**; nunca EXT ni RADIO),
  con la mezcla y el OTT de GEN para que no sature. El tempo, dentro del rango del género.
- **Las pistas muteadas no se tocan**: su parte, su sonido, su OTT y, si es una batería, el kit. Si una pista melódica
  muteada tiene escala (SCL), la idea nueva va en su tonalidad: muteá lo que te gusta y volvé a tirar el resto.
- Todo sale de una semilla: la misma idea, con las mismas pistas muteadas, sale igual byte por byte. Los ajustes quedan
  en **SEQ › EUCLID** de cada pista, para seguir girando desde ahí.
- Si está sonando, el transporte para, se escribe la idea y vuelve a sonar desde el principio. Con una canción en
  marcha (filas de SONG) no tira: pará primero.

### La radio a las pistas

(v1.6.0) RADIO-WRITE-KEEP se retiró: la radio ya escribe las pistas al sintonizar, y **KEEP** se queda con lo escrito. Ver
[RADIO](#42-radio-la-radio-generativa).

### TRACK GEN: una sola pista (SEQ › TRACK GEN)

La última página de SEQ escribe el patrón de la pista elegida con las reglas del generador, sin tocar las otras.

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- |
| **GENRE** | **SEED** | **ROLE** (BASS, CHORDS, LEAD, ARP) o, en una pista DRUM-W, **COMPLEX** | **ENERGY** |

**OCT+** escribe la pista. Respeta la tonalidad de la canción y el bombo de la pista de batería. No funciona con un tema
sonando (**STOP SONG TO EDIT**).

---

## 7. El secuenciador

Cada pista tiene su propio patrón de **64 pasos** con su largo (LEN), división (DIV), swing y gate, así que patrones de
distinto largo giran unos contra otros. Además de los pasos, cada pista puede tener [DRONE CLAY](#drone-clay-el-sonido-que-se-modela),
un drone que se modela solo.

**El reloj es exacto.** El tempo cae justo y todas las divisiones están en una misma grilla: pistas con DIV distintas,
el click y el MIDI clock de salida no se desfasan nunca (cero muestras después de diez minutos). El lugar de cada pista
sale del transporte, así que si cambiás LEN, DIV, STEPS de EUCLID o el swing mientras suena, la pista vuelve a fase en el
paso siguiente. **RESYNC**: **SEQ mantenido + PLAY** mientras suena lleva todas las pistas al paso 1 en el compás
siguiente.

**El ARP en la grilla.** Tocando (o en la cuenta), el primer paso de un arpegio espera la grilla de su RATE, y una nota
de arpegio grabada cae en su paso.

### El ARP armónico euclidiano y su MOD

(v1.5.0) Cada pista tiene un arpegiador que toca las notas que mantenés (y, con SCL › HARMONY encendido, la 7ª y la 9ª
del acorde del compás) en un **patrón euclidiano**, y que puede mover el **timbre** del sonido golpe a golpe. El botón
**ARP** abre su página **ARP**; otro toque, **MOD**; **dos toques rápidos** prenden o apagan **HOLD** (las notas quedan
sonando al soltar las teclas; el LED del botón queda fijo). En una pista RADIO el botón dice **RADIO: NO ARP**.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **ARP**, qué y cuándo | **MODE** | **HITS** (0 = todos los pasos) | **STEPS** 1–32 | **OCT** 1–4 × UP / DN / CTR |
| **MOD**, cómo suena | **RATE** | **GATE** | **DEST** | **AMT** −100…100 % |
| *OCT+ mantenido* (en cualquiera) | **ROT** | **SRC** | **E2** | **SWG** |

- **El ritmo, E(HITS, STEPS)**: HITS golpes repartidos lo más parejo posible en STEPS pasos de RATE (E(5,8): X.X.XX.X);
  **ROT** gira el patrón. **HITS 0** (o igual a STEPS) es cada paso: el ARP de siempre. **Los silencios no gastan notas**:
  cada golpe toca la siguiente del orden, así un E(5,8) sobre un Cm7 en dos octavas recorre las ocho notas en ocho
  golpes (polirritmo 5 contra 8). La mitad de los golpes, repartidos también en euclides, son **acentos** (+16 de
  velocidad).
- **MODE** (el orden): UP, DN, UPDN, RND, **ORD** (como las tocaste: ocupa el lugar del viejo ORDER), REPEAT, DNUP, UP+8,
  CONV, DIVG, PINKY, THUMB, WALK, CHORD y los nuevos **HARM** (recorre los tonos del acorde; cada pasada empieza un tono
  más arriba: las inversiones suben por OCT), **INV** (las inversiones suben y vuelven) y **STACK** (dos notas por golpe,
  una tercera de por medio); después los ocho de JIANT FM (el mismo núcleo en los dos firmwares): **SPIRAL** (desde la
  nota del medio hacia afuera, arriba y abajo por turno: C Eb G Bb da Eb G C Bb), **SKIP** (salta por la lista con un
  paso primo con su largo: cada nota una vez por ciclo), **MIRROR** (sube hasta la primera nota una octava sobre la de
  arriba y baja, sin repetir los extremos), **BOUNCE** (sube y baja, girando en los extremos y en cada acento; con HITS 0
  es UPDN), **STAIR** (UP, cada ciclo empieza una nota más tarde), **CHAOS** (un mapa logístico sobre la lista: sin
  bucles cortos, el mismo para la misma semilla), **TRIAD** (la tríada quebrada de cada nota en la lista: C G C', Eb Bb
  Eb', …) y **SHUFFL** (cada nota una vez por ciclo, en otro orden cada ciclo); después TRNS y las fórmulas E:3X … E:HASH (la nota de una ecuación del paso). RND y WALK
  tienen su propio azar repetible: **OCT−** en ARP o MOD (con RND, WALK o SRC RND) da otra semilla.
- **OCT**: 1 a 4 octavas, **UP** (de abajo hacia arriba, como siempre), **DN** (de arriba hacia abajo) o **CTR** (0, +1,
  −1, +2).
- **MOD, el arpegiador de timbre**: cada golpe calcula un valor de **SRC** por **AMT** y lo sostiene hasta el golpe
  siguiente. **SRC**: **STEP** (una rampa sobre el patrón, la de fábrica), NOTE (qué tono del acorde), OCT (qué octava),
  ACC (el acento), **E2** (un segundo euclides de E2 golpes sobre 2 × STEPS) y RND. **DEST**: **TIMB** (WAVE: POS; MATH:
  VAR; HIVE: su forma; DRUM-W: WT POS), **DEC** (el DECAY del ENV; HIVE y DRUM-W el suyo), **PAN**, **CUT** (el corte del
  filtro), sus mezclas **T+D, T+P, D+P, T+D+P**, y en la nota misma **VEL**, **GATE**, **RATCH** (golpes x2 / x3 en el
  paso) y **OCT** (una octava arriba o abajo). **AMT 0** apaga el MOD: el sonido bit a bit como antes. Con **REC** armado
  el ARP graba sus notas (un ratchet con el RATCH del paso) y, si la pista **ya tiene un lock** en ese destino, graba
  también los locks del MOD; si no, no crea locks nuevos. El MOD no manda MIDI CC (las notas sí salen por MIDI OUT).
- **PROB** y **ORDER** siguen guardados y activos (salieron del panel: el raleo se hace con HITS, o con SRC RND en
  VEL / GATE). Las páginas muestran el anillo del euclides (los acentos más grandes, el paso que suena en amarillo,
  E(h,n) y ROT al medio), las notas de dos ciclos sobre lo que mantenés (sin teclas, un Cm7) y, en MOD, el valor de
  cada golpe en TIMBRE, DECAY y PAN (o el destino elegido).
- **Compatibilidad**: los modos 1–14 son los de siempre, con HITS 0 y AMT 0 tocan las mismas notas y el render es el
  mismo bit a bit. Lo único distinto: **ORD** toca siempre en el orden tocado (antes, con ORDER NOTE, tocaba como UP), y
  RND / WALK usan su propio azar. Los ajustes nuevos se guardan con el proyecto (bloque 'A' 'P', al final: un firmware
  anterior carga el proyecto y lo ignora); un proyecto anterior carga con los valores de fábrica.

### La cadena de SEQ

| Grupo | Páginas | Para qué |
| --- | --- | --- |
| **STEP** | STEP | Escribir pasos: el piano roll (melódica) o la grilla (batería). |
| **PATTERN** | LENGTH · RHYTHM · TRACK | El largo, la división, el swing y el gate; SPAN y FIT; la altura, CHANCE, HUMAN y REC Q de la pista. |
| **EUCLID** | EUCLID · MODES | Patrones euclídeos y sus modos. |
| **PLAYHEADS** | PLAYHEADS | Tres cabezales más sobre el mismo patrón. |
| **STRETCH** | STRETCH | Estirar, repetir, empujar y rotar el patrón. |
| **STEP COND** | STEP COND · COND 2 | Hasta dos componentes por paso. |
| **LOCKS** | LOCKS | La automatización y los locks, como lista. |
| **TRACK GEN** | TRACK GEN | El generador de la pista. |
| **CLAY** | DRONE CLAY · CLAY MOD · CLAY RHYTHM · CLAY TIME | El drone que se modela (ver [DRONE CLAY](#drone-clay-el-sonido-que-se-modela)). |

Todas las páginas muestran el mismo piano roll del compás, con las filas de la escala teñidas, el cursor y el cabezal;
cada página dibuja lo suyo encima. **SEQ mantenido + PRESETS** mueve el paso; PRESETS solo carga sonidos.

| Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| STEP (melódica) | STEP (los 64) | NOTE | TIME | VEL |
| STEP (batería) | STEP | LANE | HIT | ACC |
| LENGTH | LEN | DIV | SWING | GATE |
| RHYTHM | SPAN | FIT | — | — |
| TRACK | PITCH | CHANCE | HUMAN | REC Q |
| EUCLID | HITS (batería: DENSITY) | STEPS | ROTATE | ROLE (batería: LANE) |
| MODES | CONTOUR (batería: ACCENT) | RANGE (batería: GHOST) | MOTIF (batería: RATCHET) | VARY |
| PLAYHEADS | HEAD | RATE | DIR | INTERVAL |
| STRETCH | STRETCH | REPEAT | NUDGE | ROTATE |
| STEP COND | ACTION | LENGTH | CONDITION | VALUE |
| COND 2 | ACTION | LENGTH | CONDITION | VALUE |
| LOCKS | ROW | STEP | PARAM | VALUE |
| TRACK GEN | GENRE | SEED | ROLE / COMPLEX | ENERGY |
| DRONE CLAY | CLAY (OFF / ON) | DRONE (C0–C3 en la tónica) | PITCH (−24…+36) | RATE |
| CLAY MOD | MOD (1–4) | DEST | SHAPE | AMOUNT |
| CLAY RHYTHM | MOD (1–4) | RATE | EUCLID | DECAY |
| CLAY TIME | RUN (SONG / FREE) | SEED | KEYS (ON / OFF) | — |

### Escribir pasos

- **SEQ › STEP** en una pista melódica es un **piano roll**: KNOB 1 el paso, KNOB 2 la nota, KNOB 3 **TIME**, KNOB 4
  **VEL**. Un paso guarda hasta cuatro notas.
- **TIME** es un solo recorrido: REST ← TIE ← NOTE → 2 ST → … → 16 ST. A la derecha alarga la nota (los pasos siguientes
  se vuelven TIEs), a la izquierda la acorta hasta volverla TIE y después REST (REST borra el paso). La nota siguiente
  frena el alargue (**NEXT NOTE**).
- **VEL**: 1–127 la velocidad del paso; pasado 127, **ACC** (acento), **SLD** (slide) y **A+S**.
- **Grabación por pasos**: en STEP, con el transporte **parado**, apretá **REC** (**KEYS WRITE STEPS**). Tocá una nota o un
  acorde: entra en el paso del cursor y al soltar el cursor avanza. Con las teclas apretadas, **KNOB 1** (o SELECT) fija
  cuántos pasos dura. Con las teclas apretadas, **ARP** escribe el acorde arpegiado (KNOB 1 la resolución, KNOB 2 el
  orden, KNOB 3 las octavas).
- **SEQ + G5** (CLR STEP) borra el paso del cursor y sus locks.
- En una pista **DRUM-W**, STEP es una **grilla**: las teclas blancas son los 16 pasos de la página, las negras 1–8 eligen
  el carril (y lo tocan), la negra 9 mantenida es ACC, las negras 10 y 11 cambian de página cuando LEN pasa de 16. **KNOB 3
  HIT** recorre --, ON, x2, x4, x8, SHORT, GHOST, FLAM.

### Grabación en vivo

Apretá **REC** (no en STEP con el transporte parado): la pista queda armada y arranca el transporte. Lo que tocás se
graba en overdub, cuantizado a los pasos. Los movimientos de perilla en la pista elegida se graban como
**automatización**. Se graba la duración de cada nota, el legato (como SLIDE en una pista LEG o UNI) y la velocidad.
**REC Q** (TRACK, KNOB 4; 100 % de fábrica) cuantiza dónde empiezan las notas y su duración (hacia el paso entero, o
medio paso para las cortas): en 0 % conserva tu timing. **REC + C4** (**QUANT**) aplica REC Q después, a lo ya grabado
en la pista (se deshace con UNDO). MENU › AUDIO
tiene **CLICK**, **CLICK LEVEL** y **COUNT-IN**.

### Parameter locks y LOCKS

Mantené un paso (en STEP) y girá una perilla: ese valor queda **lockeado** en ese paso. **SEQ › LOCKS** muestra arriba
una fila con **PLAY** (la automatización ON / OFF), cuántos LOCK y REC hay y **OCT+** CLEAR ALL; debajo los registros como
lista (LOCK, REC o RAMP, su paso, su parámetro y su valor), que se editan con las cuatro perillas.

### EUCLID y MODES

**EUCLID** reparte **HITS** golpes en **STEPS** pasos, **ROTATE** los corre; en batería **LANE** elige el carril (ALL: todo
el kit, la primera perilla es la densidad). En melódica, **ROLE** dice qué toca cada golpe, en la escala y la armonía:
**MELODY**, **CHORDS** (la tríada del compás), **BASS** (las raíces en los tiempos) o **ARP** (las notas del acorde por
turno). **MODES** en melódica: **CONTOUR** (WALK, UP, DOWN, ARCH, WAVE, LEAP, RANDOM), **RANGE** (2–15 notas), **MOTIF**
(OFF, 2, 3, 4, 8: la figura repetida transportada) y **VARY**; en batería ACCENT, GHOST, RATCHET y VARY.

En EUCLID, **OCT+** muta el patrón desde su ancla (tanto como VARY) y **OCT−** vuelve al ancla; **OCT+ mantenido +
KNOB 4** es **EVERY** (OFF, 1, 2, 4, 8 compases): muta solo, en el compás, mientras suena.

### STRETCH

**STRETCH** estira el patrón, **REPEAT** lo repite, **NUDGE** lo empuja y **ROTATE** lo rota. En una pista melódica el
estiramiento es proporcional: cada nota se alarga en la misma medida (sus pasos quedan ligados), así que pasar de 4 a
64 pasos mantiene cada nota tan larga como su paso. En una pista de batería un golpe sigue siendo un golpe.

### Componentes de paso (STEP COND · COND 2)

Hasta dos por paso, cada uno con **ACTION** (qué hace: arpegio, ratchet, salto, sonido…), **LENGTH** (1–32 pasos que
cubre), **CONDITION** (en qué pasadas del patrón actúa) y **VALUE**. En el roll, un paso con componentes lleva una marca
arriba.

### Copiar y pegar

En el roll o la grilla, mantené las teclas de los pasos y girá **SELECT**: se copian. Una tecla de paso + **REC** los pega
desde ese paso.

### DRONE CLAY: el sonido que se modela

DRONE CLAY era el compositor del viejo motor FORM; ahora es un secuenciador más de la pista, y cualquier pista lo
puede tener. La idea: **un solo sonido que nunca para y que cuatro moduladores van amasando como plastilina**.

![DRONE CLAY: la telemetría del drone y los cuatro moduladores, la página de un modulador y la tarjeta de una
tecla](byte-drone-clay.png)

**Cómo empezar**

1. Elegí una pista de WAVE o MATH (un pad o un bajo largo funcionan muy bien).
2. **SEQ** y **SELECT** hasta **DRONE CLAY** (o tocá SEQ hasta el grupo **CLAY**).
3. Girá **KNOB 1** a **ON**: la pista arranca limpia (v1.2), un drone en C1 sostenido y los cuatro moduladores listos
   (un KICK sobre el corte, un arpegio de notas, un triángulo lento y un hat sobre la forma) pero sin EUCLID ni línea:
   no golpean hasta que los toques con las teclas o les des un EUCLID. La pantalla dice **DRONE CLAY ON**.
4. Apretá **PLAY**. En **RUN SONG** suena con el transporte; en **RUN FREE** suena siempre.

**DRONE CLAY** (la página): **CLAY** lo prende; **DRONE** la nota del drone, de **C0** a **C3** sobre la tónica de la
canción; **PITCH** lo sube o lo baja (de **−24** a **+36** semitonos, el drone y las notas de los gestos, como el FREQ del
viejo FORM); **RATE** si el drone se sostiene (**HOLD**) o se vuelve a tocar en cada paso de una resolución (ver abajo).

**Las resoluciones** (el RATE del drone y el de cada modulador), siempre en la grilla del compás, con el primer paso en
el primer tiempo de cada compás: primero las rectas **1/64, 1/32, 1/16, 1/8, 1/4, 1/2, 1BAR, 2BAR, 4BAR**; después las
con puntillo **1/32D … 1/2D**, los tresillos **1/32T … 1/2T** y al final las polirrítmicas **1/5, 1/10, 1/20, 1/7, 1/14,
1/28** (cinco o siete por compás).

**CLAY MOD** y **CLAY RHYTHM**: **KNOB 1** es **MOD**, el modulador que editan las otras perillas (1 a 4, se recorre
como las secuencias; es también el que golpean las teclas). **CLAY MOD**: DEST, SHAPE, AMOUNT. **CLAY RHYTHM**:
RATE (su propia resolución: cada modulador anda a la suya, no a la del drone), EUCLID, DECAY. **CLAY TIME**: **RUN**
**SONG** o **FREE**, y **SEED**, la semilla de los FUSE.

Cada modulador tiene

- **DEST**: adónde va. Las perillas del sonido de la pista con su propio nombre (en WAVE: A, POS, WARP…), y además
  PITCH, CUTOFF, SHAPE, VOLUME, PAN, DIST, CHORUS, DELAY, REVERB, LFO RATE, VIBRATO, VOICE CUT, LEVEL y LIFE.
- **SHAPE**: qué forma toma. Cinco familias:

  | Familia | Formas | Qué hacen |
  | --- | --- | --- |
  | **HITS** | KICK, SNARE, HAT, OPEN HAT, CLAP, RIM, TOM, ZAP, BITHAT, NOISE DN, SWELL, CRASH | un golpe de batería con la voz de la pista, en cualquier motor: su altura (el KICK cae de G3 a G1), su ruido, el CUTOFF, y el drone que baja entre golpes según el AMOUNT; además mueve su DEST. En una pista DRUM-W toca el pad del kit |
  | **TABLES** | SINE, S&H, DRIFT, SPRING, STAIRS, BOUNCE, EXP UP, LOG DN, CHAOS, SWEEP, RND GATE, TRIPLET | curvas que se repiten |
  | **GESTURES** | RAMP UP, RAMP DN, TRI, GATE, ENV UP, ENV DN, RISER, STUTTER, STUT UP, DOWN, UP, REST | gestos que suben, bajan o tartamudean |
  | **NOTES** | ARP UP, ARP DN, ARP UPDN, ARP RND, CHORD m, CHORD M, SUS4, m7, CLUSTER, +OCT, +5TH, GLIDE DN | notas de verdad en la voz, sobre la escala, dos octavas arriba del drone |
  | **FM** | FM x1/2, x1, x1.5, x2, x3, x5, x7 | una onda sobre el DEST a esa razón del paso (x7: siete veces por paso) |

- **EUCLID**: cuándo golpea, en pasos de su RATE: **--** (solo las teclas y su línea), **FUSE** (dos euclídeos
  fundidos que cambian solos), **1/1** (cada paso) o un euclídeo fijo: primero los rectos (**1/4**, **3/8**, **5/16**…),
  después **5/12, 7/12** y al final los polirrítmicos (**2/5**, **3/7**…). Golpea en el primer paso de su ciclo, en fase
  con las otras pistas.
- **AMOUNT**: cuánto. **DECAY**: cuánto dura el gesto (en un HIT, el largo del golpe).
- **RATE**: su resolución.

**Las teclas** (v1.2, como JIANT FM V10.8.79). Con CLAY prendido y **KEYS ON** (CLAY TIME), **cada tecla toca su nota
como siempre** (REC la graba en los pasos, OCT es la octava) **y además golpea el MOD elegido** en las páginas de CLAY:
su SHAPE, con la velocidad de la tecla. No hay nada que memorizar: no hay bancos de gestos en OCT, ni teclas de MOD,
LATCH, x2, /2, INV o grados del drone. Con **KEYS OFF** las teclas son solo notas. En **SCL › QUANT WHITE** las negras
pasan mientras las KEYS de CLAY están prendidas (llegan a CLAY: el golpe).

**Grabar: la línea de cada MOD.** Con **REC** armado y el transporte andando, el golpe de la tecla se escribe también en
la **línea** de ese MOD: 32 pasos de su RATE, un golpe por paso, en el paso en que está ahora. Un MOD con línea toca su
línea **en lugar de su EUCLID**; girar su **EUCLID** borra la línea y vuelve el euclídeo. **REC + F3**, **SEQ + REC**
y CLEAR borran todo DRONE CLAY (ajustes y líneas); se guarda con el proyecto (un proyecto viejo carga su loop grabado
como golpes en las líneas).

**En RADIO** las teclas son siempre de RADIO (sus capturas y sus acciones): DRONE CLAY no golpea con ellas, aunque
sus EUCLID y sus líneas siguen sonando. En una pista de batería las teclas son sus pads.

Cada tecla muestra una **tarjeta** por un momento: en las páginas de CLAY el panel muestra la forma grande, su
modulador y su DEST y qué hace en palabras ("DEST UP, FALLS IN HALF A STEP"), y abajo **REC** (el golpe quedó en la
línea), **LINE** (el MOD toca su línea) o **EUCLID**; en las otras páginas, un mensaje.

**Con cualquier motor.** WAVE, MATH (BYTE, FLOAT, USER) y DRUM-W. Con **RATE HOLD** el drone se sostiene aunque
el sonido de la pista sea un pluck (su envolvente no decae mientras CLAY lo tiene); con un RATE se vuelve a tocar en cada
paso, con su propia envolvente. Una perilla de destino (CUTOFF, las del sonido, los envíos…) que está por encima de la
mitad se mueve hacia abajo, y por debajo hacia arriba: una rampa o un golpe siempre tienen lugar para moverla. En
**DRUM-W** el drone es el bombo del kit, tocado en cada paso del RATE (HOLD: cada compás) y afinado por DRONE, PITCH y el
grado; los HITS tocan el pad que corresponde (KICK el bombo, SNARE el redoblante, HAT el hat…).

**DRONE CLAY y el resto.** En una pista **MONO** o **LEGATO**, la nota de un paso o de una tecla toma la voz y después
vuelven el drone y las notas de los gestos: el secuenciador y DRONE CLAY conviven. Un punch-in sobre el tiempo o la
altura (HALF, REPEAT, OCT…) reinicia la composición en su primer golpe; al soltarlo vuelve a la grilla del transporte.
Muteada o parada (en RUN SONG), la pista deja de sonar. DRONE CLAY se guarda con el proyecto.

### Escala y acordes (SCL)

- **SCL**: **ROOT**, **SCALE** (CHR, MAJ, MIN, DOR, MIX, PEN, MPEN, HARM, PHRY, LYD, LOC, MEL, BLUES, WHOLE, DIMHW, DIMWH),
  **KEY SNAP** (OFF, SNAP, WHITE, SEQ: las teclas, y con SEQ también los pasos, a la escala) y **TRANSP** (todas las
  secuencias tantos grados arriba o abajo).
- **La tonalidad es de la canción**: ROOT, SCALE y KEY SNAP son los mismos en todas las pistas melódicas; cambiarlos en
  una los cambia en todas. DRONE CLAY y GEN la siguen. Una pista de batería no tiene escala.
- **CHORD**: una tecla toca un acorde (**CHORD**, **VOICING**, **STRUM**). La página lo nombra entero (D MAJ ADD9, C
  MIN7…), muestra sus notas en las teclas con sus intervalos y los acordes de los siete grados, y te dice por qué no suena
  si no puede (una pista DRUM, o una voz que no es POLY).
- **HARMONY** (después de CHORD): una **progresión** que siguen, mientras suena, todas las fuentes melódicas: las notas
  del secuenciador (y su ARP), PLAYHEADS, el ARP en vivo, EUCLID melódico y el drone de DRONE CLAY. La batería
  nunca. **KNOB 1 PROG** (OFF o una de 46, las de GEN incluidas, con progresiones de jazz de raíces cromáticas),
  **KNOB 2 LENGTH** (de 1/4 a 4 compases por acorde), **KNOB 3 EXTENS** (séptimas, después novenas, add9 / sus2 / sus4,
  oncenas y trecenas, diatónicas, acorde por acorde) y **KNOB 4 SKIP** (la pista que no la sigue). La página muestra una
  tarjeta por acorde ("D-9", "CM9", "C#13") con el que suena en amarillo. Se guarda con el proyecto; un tema de GEN la
  apaga (sus notas ya traen la progresión).

### Borrar

- **SEQ + G5**: el paso del cursor.
- **REC + F3** (capa REC): la secuencia de la pista.
- **SEQ + REC**: **CLEAR ALL SEQUENCES?**, todas las pistas.
- **SAVE › TOOLS**: CLEAR SEQ, CLEAR PROJECT.

---

## 8. ARRANGE: temas, partes y escenas

### Las piezas

- Un **proyecto** es un tema. Hay **6 proyectos**.
- Cada proyecto tiene **4 partes, A–D**. Una parte es una foto completa de la música: el sonido, los pasos y la
  automatización de cada pista, el kit DRUM-W, el SLICER, las macros, el tempo y los efectos
  globales.
- Cada proyecto tiene un **arreglo**: hasta **16 filas**, cada una una parte que suena **1–64 compases**, con una
  **escena** opcional, y una regla de **END**.
- En una fila, cada pista puede tocar su pista de otra parte (**FROM**) y una **variación** (**VAR**).

### Tu primer tema, paso a paso

1. **Hacé un loop** (grabalo, escribí pasos, usá EUCLID o TRACK GEN).
2. **Guardalo como A**: mantené **SAVE** y apretá **C4** (**STORED A**). Funciona sonando; llega a la flash cuando
   parás.
3. **Hacé B, C, D**: cambiá la música y guardá con SAVE + **D4**, **E4**, **F4**. SAVE + **F3–B3** vuelve a tocar una
   parte.
4. **Abrí el tema**: pará y andá a **HOME › TIMELINE**. Sin filas dice **NO ROWS: OCT+ ADDS ONE**.
5. **Agregá filas**: **OCT+** agrega una (copia de la elegida, después de ella). **KNOB 1** la fila, **KNOB 2** su parte,
   **KNOB 3** sus compases.
6. **Por pista (opcional)**: elegí la pista con **ALGORITHM**; **F4–B4** hacen que toque la parte A–D en esta fila (FROM),
   **KNOB 4** su VAR; **F3–D4** mutean T1–T6 en la fila.
7. **END y escenas** en **ARRANGE**: KNOB 1 más allá de la última fila es **+ ADD** y después **END** (KNOB 2: **STOP**,
   **x2–x8** o **LOOP**). Una escena: dejá los mutes y las macros como los querés, KNOB 1 en la fila, **KNOB 4** a la
   derecha (**SCENE STORED**).
8. **Tocalo**: parado, **PLAY** en ARRANGE. Desde cualquier otra página: SAVE + **D5** (**PLAY: THE SONG**) y PLAY toca
   el tema; SAVE + D5 otra vez vuelve al loop.
9. **Borrá una fila**: parado, KNOB 1 en la fila, **OCT−**: **DELETE SONG ROW?**, OCT+ la borra. No se deshace.
10. **O grabalo en vivo**: SAVE + **E5** (**SONG REC**) y tocá las partes con SAVE + F3–B3: cada una queda como una fila
    con sus compases y una escena.

### ARRANGE

Arriba las cuatro partes del proyecto (la que suena dice **NOW**), las filas como fichas (**A16**: la parte y sus
compases) y debajo todo el tema como una tira con su largo y su END.

| Perilla | Sobre una fila | Sobre END |
| --- | --- | --- |
| KNOB 1 | la fila | |
| KNOB 2 | su parte A–D | STOP, x2 … x8, LOOP |
| KNOB 3 | sus compases (1–64) | |
| KNOB 4 | a la derecha guarda una escena, a la izquierda la borra | |
| OCT+ | agrega una fila | |
| OCT− | **DELETE SONG ROW?** | |

- Cuando el tema termina (o lo parás) vuelve la música que tenías antes de PLAY.
- Un sonido que cambiás mientras suena el tema se queda en las partes que siguen; al parar vuelve la música de antes con
  tus sonidos encima.
- Una fila sobre una parte vacía no arranca: **PATTERN A EMPTY**.
- Con un tema sonando no se editan pasos (**SONG PLAYS: STOP IT TO EDIT**).
- El arreglo se guarda solo, unos 2 s después de un cambio con el transporte parado.

### TIMELINE

El tema como bloques y, debajo, **la fila elegida abierta pista por pista**: la parte que toca cada una, su VAR, si está
muteada.

| Control | En TIMELINE |
| --- | --- |
| KNOB 1 | la fila |
| KNOB 2 | la parte de la fila |
| KNOB 3 | sus compases |
| KNOB 4 | la **VAR** de la pista de ALGORITHM en esta fila |
| F3 … D4 | mutear T1 … T6 en esta fila |
| F4 … B4 | el **FROM** de la pista de ALGORITHM: la parte A … D |
| OCT+ / OCT− | copiar la fila / borrarla |
| PLAY | parado: la fila elegida en loop; otra vez: el tema sigue desde ahí |

| VAR | Qué toca la pista, solo en esta fila |
| --- | --- |
| -- | sus pasos tal cual |
| MUTE | nada |
| THIN | sin las semicorcheas de contratiempo |
| FILL | el último tiempo lleno, un redoble hacia la fila siguiente |
| HALF | su primera mitad dos veces |
| REV | al revés |
| SHIFT | una corchea tarde |
| OCT+ / OCT− | una octava arriba / abajo |
| VAR 1–4 | mutaciones, cada una más fuerte; la misma fila suena siempre igual |

### PARTS

Las pistas × las cuatro partes como grilla, para lanzar partes y patrones.

| Control | En PARTS |
| --- | --- |
| KNOB 1 | **ALL** (las cabeceras de las partes) o **T1 … T6** (las celdas de una pista) |
| KNOB 2 | la parte A–D |
| KNOB 3 | una de las filas de la parte en el tema |
| KNOB 4 | **STATE**: qué hace el arranque de una parte con lo que cambiaste (abajo) |
| OCT+ | una cabecera: la parte en loop desde el compás siguiente; una celda: ese patrón en esa pista |
| OCT− | una cabecera: vuelve al tema desde la fila de KNOB 3; una celda: esa pista para |
| F3 … B3 | una parte entera |
| REC | SONG REC: cada lanzamiento queda escrito como una fila |

**STATE** (se guarda con el tema; los temas viejos cargan LOCK) decide qué pasa con los valores de las pistas cuando
arranca una parte (una fila del tema, un salto en vivo, CLIPS): **LOCK** trae la parte como está guardada (como
siempre); **JAM** no trae nada, así editás las partes al vuelo; **OVER** guarda en la parte lo que cambiaste, en el
compás, y la misma parte sigue sonando así (KNOB 4 muestra "OVER" con una marca mientras guarda). LEN, DIV y MUTE son
siempre los de la parte.

### Escenas

Una escena se guarda por fila y, cuando la fila arranca, recupera los mutes de pista, los mutes de grupo del kit, las
macros M1–M4 y los punch-in mantenidos. PUNCH SEQ y DRONE CLAY son del proyecto. Sigue vigente en las filas siguientes que no tienen escena.

### Tocar partes en vivo (capa SAVE)

Mantené **SAVE**:

- **F3–B3**: tocar la parte A–D (sonando: en el compás siguiente). Dos o más en la misma mantenida: una **cadena
  rápida**, por turno.
- **C4–F4**: guardar la música en A–D, sonando.
- **OCT+**: guardar en la parte que suena. **OCT−**: recuperarla como quedó guardada.
- **D5**: **LOOP / SONG**: en SONG, PLAY toca el arreglo desde cualquier página.
- **E5**: **SONG REC**.
- **G5**: saltar a ARRANGE.
- **KNOB 1**: otro proyecto; cambia al soltar SAVE (solo parado) y carga su parte A.

---

## 9. Dados y UNDO

Los dados cambian una parte de la pista elegida y te la hacen escuchar al instante bajo **KEEP DICED …?**: **SELECT**
otra vez tira de nuevo, **OCT+ OK** la deja, **OCT− CANCEL** devuelve lo que había. El resto sigue sonando.

| Gesto | Qué tira |
| --- | --- |
| **HOME + SELECT** | En una parte RADIO: **KEEP** (ver [RADIO](#42-radio-la-radio-generativa)). En HOME › MACROS, las rutas de las macros. |
| **EDIT + SELECT** | **El sonido.** MATH y WAVE: un preset de fábrica del motor y después cada parámetro movido hasta un cuarto de su rango. DRUM-W: el kit alrededor del de fábrica (**KIT DICED**). |
| **SEQ + SELECT** | **La secuencia**: la parte que escribiría el generador para esa pista (batería, bajo, pad, lead o arpegio, según lo que suena), sobre la armonía del tema si la hizo GEN. Nunca la misma dos veces seguidas. |
| **LFO + SELECT** | El LFO de la pista, apuntado sobre todo al filtro. |
| **FX + SELECT** | El drive y los envíos de la pista, a veces un AUTO PAN, y la reverb y el delay compartidos. |

Si el kit de la parte lo toca otra pista, los dados de sonido en una pista DRUM-W lo dejan como está (**KIT OF T? KEPT**).

### UNDO (GLO + G4)

Un paso atrás sobre el **último cambio grande**; otra vez, rehacer. El transporte sigue. También: **REC mantenido solo**
más que HOLD y soltado sin tocar nada más.

**UNDO cubre**: la radio de RADIO (RADIO OFF), un sonido tirado a los dados, una pista borrada, CLEAR ALL SEQUENCES, CLEAR PROJECT, INIT y RECALL,
borrar la automatización y una parte cargada con SAVE › PART SLOTS › LOAD.

**UNDO no cubre**: saltos de parte y cadenas rápidas, cambiar de proyecto con la capa SAVE, CLEAR SONG, borrar una fila,
SONG REC, lo que está guardado en la flash, los presets elegidos con PRESETS, los giros comunes de perilla. No anda con
un tema sonando. Guarda un solo paso, en RAM: se pierde al apagar.

---

## 10. Efectos y master

FX es una cadena de páginas en siete grupos: **TRACK · BUSES · DELAY · REVERB · CHORUS · SLICER · MASTER**. SELECT las
recorre; un toque de FX salta al módulo siguiente. Las páginas TRACK son de la pista elegida; el resto, de toda la
mezcla.

### Por pista

- **SENDS**: **DIST** (la cantidad de distorsión) y los envíos **CHORUS**, **DLY** y **REV**.
- **DIST**: **TYPE**, **TONE** (más oscuro / más brillante), **NOISE** (ruido montado sobre la señal distorsionada) y
  **DIST**. DIST tiene que estar arriba de 0 para que TONE y NOISE actúen. Los TYPE:

  | TYPE | Qué es |
  | --- | --- |
  | **SOFT** | saturación suave |
  | **HARD** | recorte duro |
  | **FOLD** | un plegador suave: redondo abajo, pliegues arriba |
  | **RECT** | rectificador |
  | **AMP** | un amplificador de guitarra: limpio, crunch, lead |
  | **STEPS** | la señal en escalones: una fórmula |
  | **XOR** | los bits de la señal, XOR: una fórmula |
  | **SFOLD** | un plegado por fórmula |
  | **SAT** | una saturación por fórmula |

- **CRUSH** (EDIT › TONE): menos bits y menos frecuencia de muestreo, que se mueve para no silbar. Funciona con
  DIST apagado o prendido.
- **AUTO PAN**: el paneo oscilando alrededor del PAN: **DEPTH** (0 apagado), **RATE**, **SYNC** (BEAT: divisiones a
  tempo; FREE: Hz), **WAVE**.

### Delay

- **DELAY**: **TIME** (divisiones a tempo 4BAR … 1/32, con puntillo y tresillo, o tiempos libres de 5 ms a ~3 s),
  **FEEDBK** (pasado 100 % los ecos se sostienen y saturan suave), **TONE** (abajo del centro un pasabajos, arriba un corte
  de graves, los dos resonantes: los ecos se angostan en cada pasada, estilo dub), **MIX**. Los tiempos largos oscurecen
  la cola, como una cinta.
- **DELAY 2**: **WIDE** (el eco derecho más tarde), **PITCH** y **SPRAY** (el delay de granos: cada repetición más
  aguda o más grave, desde lugares al azar), **MOD** (wow y flutter).
- **DELAY 3**: **TYPE** (ANALOG, DIGITAL, REVERS), **PING** (ping-pong), **DRIVE** (saturación dentro del lazo), **R
  TIME** (el tiempo del eco derecho como proporción de TIME).

### Reverb

**REVERB › TYPE** elige el modelo; **SIZE** es el decaimiento; KNOB 3 y KNOB 4 cambian según el tipo.

| TYPE | Qué es | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- |
| **ROOM** | sala clásica | DAMP | PRE |
| **SPRING** | resortes de amplificador | DAMP | PRE |
| **SHIMR** | shimmer: sube una octava en cada pasada | DAMP | AIR |
| **RESO** | cuatro cuerdas afinadas a la escala | FOLLOW (una pista) | PITCH |
| **CLOUD** | nube granular; SIZE al máximo la congela | DAMP | AIR |

**REVERB 2**: **MOD**, **RATE**, **FILT** (el tono de la entrada), **WIDE**. En BYTE la reverb ROOM (con MOD y WIDE) y la
red de CLOUD trabajan a media frecuencia: cuestan la mitad. Con **LOAD LITE**, SHIMMER y CLOUD suenan como ROOM y RESO
como SPRING; con **LOAD ECO** todas como SPRING.

**GATE** (v1.1b7, como JIANT FM V10.8.44 / V10.8.74), la tercera página de REVERB, después de REVERB 2: **KNOB 1 REV**
el gate de la reverb, **KNOB 2 DLY** el del delay, 0..127 cada uno (KNOB 3 y 4 vacíos). Cada retorno pasa por un gate que
abre su propia entrada: abierto mientras lo que se le manda suena (sobre ~-36 dB), se sostiene GATE / 64 de un pulso
después de que cae (16: un 1/16, 64: un pulso, 127: dos) y se cierra: la cola de la reverb se corta en ~6 ms (la caja de
los 80), el MIX y el FEEDBK del delay van a 0 (sus repeticiones mueren con él). En 0 (como viene y como abre todo
proyecto anterior) no corre nada: el sonido es el de antes, bit por bit. La página lo dibuja con su nombre grande (OFF
debajo con los dos en 0) y dos columnas de celdas en la paleta térmica, tan altas como cada GATE. Atajo: en REVERB o
en DELAY, **OCT+** sostenido y **KNOB 4** mueven el mismo GATE (su tarjeta dice GATE mientras lo sostenés; OCT+ solo
sigue siendo la octava). Se guarda con el proyecto (bloque 'G' 'T'); el editor / Studio lo lee y escribe como ids
especiales 0x54, 0x55.

### Chorus

**RATE**, **DEPTH**, **STEREO** (de mono a casi el doble de ancho). Con LOAD ECO no hay chorus.

### SLICER

Uno solo, en un bus. **SLICER**: **MODE** (OFF, GATE, STUT), **PAT** (1–16), **RATE** (1/8 … 32T), **DEPTH**. **SLICER IN /
IN2**: qué entra (T1–T6 y FX, los retornos). **SL PITCH**: las repeticiones siguen una secuencia de afinación de 16
pasos. Cada parte guarda su SLICER. Con LOAD ECO no hay SLICER.

### MASTER

- **MASTER**: **CLIP** (saturación que agrega carácter, no volumen), **PUNCH** (engorda las pistas de batería), **DUCK**
  (el bombo baja todo lo demás) y **REL** (su release).
- **TAPE**: **TAPE** (saturación de cinta) y **WOW**.
- **EQ**: cuatro bandas, **LOW**, **LO MID**, **HI MID**, **HIGH**, ±12 dB.
- **El DJ FILTER** está en HOME › LIVE MIX (KNOB 1 FILTER): al medio apagado, a la izquierda un pasabajos, a la derecha un
  pasaaltos. Se graba como automatización.

---

## 11. Modulación y macros

### Envolventes y LFO

- **ENV**: ATK, DEC, SUS, REL. **ENV DEST**: la envolvente hacia FILTER, PITCH y SHAPE; **LOOP ON** vuelve al ataque al
  llegar al sustain (una envolvente que se repite mientras mantenés la nota).
- **ENV 2**: un segundo ADSR que no va a ningún lado solo: elegilo como fuente **ENV2** en la matriz.
- **LFO**: **RATE** (en Hz; girado a la izquierda pasado el más lento queda a tempo: 16BAR … 1/32), **WAVE** (SIN, TRI,
  SAW, SQR, S&H, DRIFT), **MODE** (**TRIG**: una frase nueva lo reinicia en PHASE; **FREE**: corre libre), **FADE**. **LFO
  2**: PHASE. **LFO DEST**: PITCH, FILTER, SHAPE, AMP.
- **STEP MOD**: un secuenciador de modulación de 16 pasos por pista. KNOB 1 el paso, KNOB 2 su nivel, LEN y SLEW; DIV en
  STEP MOD 2. Usalo con la fuente **STEP**.

### La matriz (LFO › MATRIX)

Cuatro slots por pista: **KNOB 1** el slot, después **SRC**, **DEST** y **AMT**. AMT 64 con la fuente a tope recorre todo el
rango del parámetro.

**Fuentes**: OFF, LFO, ENV, VEL, KEY, RAND, MODW (CC1), AT (aftertouch), EXPR (CC11), **M1–M4** (las macros), **STEP**,
**NOISE** (un vagar suave), PROX, **ENV2**, IN ENV, **T1 ENV … T6 ENV** (el seguidor de envolvente de cada pista: una pista
moviendo otra), **OCT+ / OCT-** (las teclas de expresión), **LIFE** (la respiración
de la pista) y **BEING** (la altura de su ser).

**Destinos**:

| Grupo | Destinos |
| --- | --- |
| El sonido | PITCH, CUT, SHP, AMP, PAN, DIST, LEVEL, F.CUT |
| Los envíos | CHO, DLY, REV |
| El LFO | L.RATE, L.PIT |
| El motor | **E1–E8**, con el nombre de cada parámetro (en MATH: CHIP, WAVE, ALGO, VAR…; en WAVE: A, POS, WARP…) |
| El master | CLIP, PNCH |
| Los buses | D.TIM, D.FB, D.TON, D.MIX (delay), R.SIZ, R.DMP (reverb), C.RAT, C.DEP (chorus) |
| LIFE | LIFE (el LIFE de la pista) |

Ideas: en MATH USER, un LFO S&H sobre **ALGO** (SEED) recorre fórmulas nuevas a tempo; **T2 ENV** (el bombo) sobre
**POS** de un WAVE lo hace morder con cada golpe. Para modular con golpes, gestos y notas, usá
[DRONE CLAY](#drone-clay-el-sonido-que-se-modela).

### Macros M1–M4

- **Mantené LFO**: KNOB 1–4 son M1–M4 y el mapa muestra adónde va cada una ("NO ROUTE: MOD SRC" si no va a ningún lado).
- Soltá: quedan **enganchadas** (el encabezado dice LATCH) y KNOB 1–4 siguen moviéndolas en cualquier página, hasta que
  apretás LFO de nuevo.
- En **HOME › MACROS** KNOB 1–4 también son M1–M4.
- Con la capa MACRO, **F3** tira rutas nuevas en las pistas que suenan y **G3** las borra. Las rutas al azar nunca van a
  PITCH. Las rutas son slots comunes de la matriz (SRC M1–M4).
- **Una macro puede ser una ecuación.** Girada a la izquierda pasado 0, la macro deja de ser la perilla y pasa a ser una
  fórmula a tempo: **TRI, SIN, RAMP, DECAY, RISE, SQR, STEP, S&H, S&HBR, DRIFT, BITS, FAST, SEQ, GATE**. Por ejemplo DECAY
  cae en cada tiempo, S&H da un valor nuevo cada corchea, BITS cruza las semicorcheas con los tiempos. Se guarda con el
  proyecto.
- Los valores de las macros se guardan con cada parte.

---

## 12. Tocar en vivo

### FX punch-in (mantené FX)

Mantené **FX**: las teclas son efectos momentáneos sobre toda la mezcla mientras las mantenés. Las de búfer (REPEAT,
REVERSE, TAPESTOP, GLITCH) entran en la semicorchea siguiente (al instante si está parado); las demás al instante. Al
soltar, salen.

**Teclas blancas**

| Tecla | Efecto |
| --- | --- |
| **F3 · G3 · A3** | **RPT 1/8 · RPT 1/16 · RPT 1/32**: lo último en loop |
| **B3** | **REVERSE**: cada semicorchea, la anterior al revés |
| **C4** | **TAPESTOP**: la mezcla frena hasta pararse |
| **D4 … F5** | los punch-in **de las fórmulas** (abajo) |
| **G5** | **COMB**: un filtro peine grave (A1 en la tónica C, hasta ~104 Hz en B) que se mece solo |

**Los punch-in de las fórmulas (D4 … F5).** Transforman el tiempo `t` de las fórmulas de MATH y WAVE mientras
los mantenés (o mientras los toca [PUNCH SEQ](#punch-seq-los-punch-in-en-la-grilla)). En DRUM-W cambian cómo se recorren los pasos y
en DRONE CLAY el tiempo de su composición. OCT − y OCT + mueven la altura de todos los motores. Se pueden
combinar.

| Tecla | Nombre | Qué hace |
| --- | --- | --- |
| D4 | **OCT −** | todo una octava abajo (cualquier motor) |
| E4 | **OCT +** | todo una octava arriba (cualquier motor) |
| F4 | **HALF** | el ritmo de la fórmula a la mitad, la altura igual |
| G4 | **WOBBLE** | el tiempo se mece, unas dos veces por segundo |
| A4 | **REPEAT** | el primer octavo de cada compás, una y otra vez |
| B4 | **STEP 8** | el ritmo congelado de a corcheas, el tono sigue |
| C5 | **STEP 16** | lo mismo, de a semicorcheas |
| D5 | **BITS** | el tiempo mezclado consigo mismo (xor): otro patrón |
| E5 | **MIRROR** | hacia adelante y hacia atrás, medio segundo cada vez |
| F5 | **SCRAMBLE** | los tiempos del compás desordenados |

Probalo: hacé sonar un bytebeat de MATH, mantené FX y apretá B4 o E5.

**Teclas negras**

| Tecla | Efecto |
| --- | --- |
| **F#3 · G#3** | **PITCH UP · PITCH DN**: la mezcla sube o baja de a poco, a tempo |
| **A#3** | **FREEZE**: la mezcla congelada en un drone |
| **C#4 · D#4** | **REV ALL · DLY ALL**: todo a la reverb o al delay, el seco muteado |
| **F#4** | **CAOS MAX**: todas las fórmulas de MATH y WAVE en CAOS 127 |
| **G#4 · C#5 · D#5** | **LOOP 3 · LOOP 5 · LOOP 7**: cada pista repite sus últimos 3, 5 o 7 pasos |
| **A#4** | **LIFE MAX**: HOME › LIFE al 100 % (FILTER, TIMBRE, STEREO, FX) |
| **F#5** | **GLITCH**: cortes, ratchets y escalones sobre las semicorcheas |

**Las perillas con FX mantenido**: **KNOB 1** FILTER (pasabajos a la izquierda, pasaaltos a la derecha), **KNOB 2**
CRUSH, **KNOB 3** THROW (la mezcla seca a los envíos), **KNOB 4** DEPTH (el nivel de los efectos de búfer).

**Para secuenciarlos**: [PUNCH SEQ](#punch-seq-los-punch-in-en-la-grilla) (GLO) los toca solos sobre la grilla.

**MENU › CONTROL › FX LATCH ON**: un toque prende el efecto, otro lo apaga (para cuando no podés mantener FX, una tecla y
una perilla a la vez); **FX + OCT−** apaga todo.

### PUNCH SEQ: los punch-in en la grilla

**GLO › PUNCH SEQ** (su propia pestaña, entre MIXER y SETUP) secuencia los punch-in: **cuatro filas**, cada una un
efecto, de **16 pasos** cada una. Las filas se pueden superponer.

| Perilla | Qué hace |
| --- | --- |
| **KNOB 1** ROW | la fila (1–4) |
| **KNOB 2** EFFECT | el efecto de la fila: OCT−, OCT+, HALF, WOB, REP, S8, S16, BITS, MIR, SCR, LOOP 3, LOOP 5, LOOP 7, CAOS MAX o LIFE MAX |
| **KNOB 3** LEN | cuántos pasos, 4–16 |
| **KNOB 4** RES | cuánto dura cada paso: 1/32, 1/16, 1/8 o 1/4 |

- Las **16 teclas blancas** prenden y apagan los pasos de la fila elegida; las **teclas negras 1–4** eligen la fila.
- Con el transporte andando, los pasos encendidos actúan sobre **todas las pistas**, exactamente como si mantuvieras la
  tecla en la capa FX. Una tecla que mantenés en vivo sigue sumando su efecto encima.
- La página muestra cada fila con su efecto, sus pasos, el cabezal y abajo **NOW:** lo que está sonando.
- Se guarda con el proyecto. **CLEAR ALL** y **CLEAR PROJECT** la vacían.

### GLOBAL ENVELOPE: el envolvente de todas las pistas a la vez

**GLO › GLOBAL ENVELOPE** (su propia pestaña, después de SETUP) estira o acorta cada etapa del envolvente de **todas las
pistas** a la vez, en proporción: cada pista conserva su forma, todas cambian por el mismo factor.

| Perilla | Qué hace |
| --- | --- |
| **KNOB 1** ATK | el ataque de todas las pistas |
| **KNOB 2** DEC | el decay de todas las pistas, y el DECAY de los golpes de un kit DRUM-W |
| **KNOB 3** SUS | el nivel de sustain de todas las pistas (multiplicado, hasta el máximo) |
| **KNOB 4** REL | el release de todas las pistas |

- En el medio, **OFF**: cada pista suena exactamente como está. Hacia la derecha estira hasta **X3.97**, hacia la
  izquierda acorta hasta **X0.25**; cada paso es un paso de la perilla ENV de la pista, así el factor es el mismo en todas.
- Actúa sobre la página **ENV** de cada pista (WAVE, MATH, RADIO, HIVE, EXT; ENV DEST la sigue; el ENV de un kit) y
  sobre el **DECAY** de los golpes de DRUM-W. No toca **ENV 2** ni los envolventes propios de los pads de
  DRUM-W (MOD ENV).
- No mueve ninguna perilla: se aplica bloque a bloque, como la matriz de modulación.
- Se guarda con el proyecto; un proyecto anterior y **CLEAR PROJECT** lo dejan en OFF.

### Mutes y solos

- **GLO + tecla negra 1–6**: mutea o devuelve T1–T6. **GLO + tecla blanca** sostenida: solo de esa pista.
- **GLO + teclas negras 7–10**: mutea los grupos del kit (KICK, SNARE, HAT, PERC).
- **EDIT + teclas negras 1–8** en una pista DRUM-W: mutea cada pad.
- En **HOME › TRACKS** se ve todo de un vistazo.

### Para tocar en vivo

- **HOME › LIVE MIX**: FILTER, SPACE, DRIVE y DUCK sobre toda la mezcla.
- **Las partes** desde la capa SAVE: F3–B3 en el compás siguiente, cadenas rápidas (ver
  [ARRANGE](#tocar-partes-en-vivo-capa-save)).
- **DRONE CLAY**: con CLAY prendido cada tecla toca su nota y golpea el MOD elegido (ver [DRONE CLAY](#drone-clay-el-sonido-que-se-modela)).
- **PUNCH SEQ** toca los punch-in solos mientras vos tocás otros encima.
- **EDIT + KNOB** mueve una perilla de forma momentánea: vuelve al soltar EDIT.
- **Las macros** enganchadas (LFO) para mover varias cosas con una perilla.

---

## 13. Sistema: TRACKS, LOAD y el MENU

### TRACKS (GLO › SYSTEM, KNOB 1)

- **4** (de fábrica): suenan T1–T4; **T5 y T6 duermen**: conservan todo y no consumen nada. Si les llega una nota, la
  pantalla dice **T5-T6 ASLEEP** y **GLO>SYSTEM>TRACKS 6**.
- **6**: suenan las seis. Vigilá el medidor de carga.

### LOAD (GLO › SYSTEM, KNOB 2)

| LOAD | Qué cambia mientras suena |
| --- | --- |
| **FULL** (de fábrica) | todo como está configurado |
| **LITE** | SHIMMER y CLOUD suenan como ROOM, RESO como SPRING, el delay de granos como uno común; la pantalla se dibuja más liviana |
| **ECO** | LITE, más: todas las reverbs como SPRING, sin SLICER ni CHORUS (sus páginas se ocultan), como máximo 4 voces por pista y 6 en total; la protección de carga actúa antes |

LOAD solo cambia cómo se calcula: los proyectos conservan su configuración. TRACKS y LOAD son del equipo, no del
proyecto. **CPU** (KNOB 4 de SYSTEM) muestra la carga de audio.

### Otras páginas de SETUP

- **GLOBAL**: **BPM** (40–240), **G.SWING**, **CLOCK** (INT, USB+BT, TRS: sigue el clock y el start / stop de esa
  entrada), **TUNE** (±50).
- **ROUTE** (SYSTEM, KNOB 3): **CH1-6** (los canales 1–6 tocan las pistas 1–6) o **SEL** (todos tocan la elegida).
- **PORTS**: el estado de USB, TRS IN y Bluetooth. No se edita nada.

### El MENU (mantené HOME)

**SELECT** recorre las filas (DISPLAY → CONTROL → AUDIO → SYSTEM), **ALGORITHM** salta de pestaña, una perilla u
**OCT+ / OCT−** cambian el valor. **HOME** lo cierra y guarda la configuración.

| Pestaña | Fila | Valores |
| --- | --- | --- |
| DISPLAY | COLOR | **JIANT** y las paletas retro |
| DISPLAY | SCOPE | OFF, ON: las páginas EDIT con la carta del osciloscopio |
| DISPLAY | LARGE | OFF, ON: tarjetas grandes |
| DISPLAY | ANIM | ON, OFF |
| DISPLAY | LEDS | OFF, DIM LO, **DIM HI**, INV |
| DISPLAY | SCREEN OFF | **NEVER**, 5, 15, 30, 60 MIN |
| DISPLAY | HELP | ON, OFF: el encabezado dice qué hace la perilla mientras la girás |
| DISPLAY | PRESETS | SCROLL, MENU: cómo se abre la lista de PRESETS |
| DISPLAY | PANEL | **AUTO**, A, B: la pantalla del equipo (abajo) |
| CONTROL | HOLD | 0.3 s, **0.4 s**, 0.5 s, 0.6 s: cuánto tarda en abrir una capa |
| CONTROL | KNOB ACCEL | **ON**, OFF |
| CONTROL | FX LATCH | **OFF**, ON |
| CONTROL | BPM LOCK | OFF, ON: la radio de RADIO conserva el tempo |
| CONTROL | SCALE LEDS | OFF, ON: las teclas de la escala encendidas |
| CONTROL | MIDI OUT | **KEYS**, CLOCK, ALL, OFF |
| CONTROL | MIDI MAP | FACTORY, CUSTOM ADD, CUSTOM |
| CONTROL | LEARN | OFF, SEL TRACK, FIXED TRK, CLEAR ALL: arma el MIDI LEARN al cerrar |
| CONTROL | VELOCITY | OFF, SOFT, **NORMAL**, HARD |
| CONTROL | VEL MIN | la velocidad del toque más suave |
| CONTROL | AFTERTOUCH | OFF, 1 … 10: cuánta presión hace falta |
| CONTROL | VEL LEARN | **ON**, OFF, RESET |
| AUDIO | SPEAKER EQ | FLAT, LOWCUT, BASS+ |
| AUDIO | USB LEVEL | MASTER, FIXED, −6 … −24 dB |
| AUDIO | CLICK | OFF, REC, ON |
| AUDIO | CLICK LEVEL | LOW, MID, HIGH |
| AUDIO | COUNT-IN | OFF, 1 BAR, 2 BARS |
| AUDIO | TRACKS | **4**, 6 |
| AUDIO | CPU LOAD | ECO, LITE, **FULL** |
| AUDIO | OCT BEND | OFF, 1 … 12 ST (**2 ST**) |
| SYSTEM | USB | AUDIO, STEREO, STEMS, IN+OUT, STEMS+IN |
| SYSTEM | RESTORE LAST | **OFF**, ON: la última sesión vuelve al encender |
| SYSTEM | CPU CORES | 1 CORE, **2 CORES** (desde el próximo arranque) |
| SYSTEM | CPU CLOCK | **360 MHZ**, 320 MHZ (desde el próximo arranque) |
| SYSTEM | BLUETOOTH | OFF, ON (MIDI por Bluetooth) |
| SYSTEM | CALIBRATION | OCT+ abre HARDWARE CALIBRATION |
| SYSTEM | ABOUT | OCT+ abre: versión, AUDIO LOAD (NOW, PEAK, LATE, SHED), cuánto tarda cada motor por bloque de audio y su pico (PK), la etapa del alivio de carga (GUARD), LAST CRASH, créditos |

**PANEL**: algunos FM-1 de fines de 2026 traen otra pantalla, con la que los colores se ven lavados. **AUTO** (de
fábrica) usa **B** en esos equipos y **A** en los demás; A y B lo fuerzan. El cambio es inmediato. B es nuevo y todavía
no se probó en todos los equipos: si los colores se ven mal, elegí A. Mantené **OCT− + SAVE** al encender para arrancar
con A.

---

## 14. Guardar y cargar

Este es el capítulo para leer con atención. JIANT BYTE guarda cosas distintas en lugares distintos.

### El panorama

- **La música** es lo que suena ahora, en RAM: sonidos, pasos, automatización, efectos, tempo, LIFE, las capturas de RADIO y
  el kit, DRONE CLAY y PUNCH SEQ.
- Las **partes** (A–D de cada uno de los 6 proyectos) son donde **guardás** la música, en la flash.
- El **arreglo** es del proyecto y se guarda solo.
- Los **presets de usuario** (32) guardan sonidos sueltos.
- La **configuración** (el MENU, TRACKS, LOAD) se guarda sola.
- El **autoguardado** es una copia de seguridad de la música; **no** es un guardado en una parte y **no** ocurre al
  apagar.

| Qué | Dónde | Cómo se guarda | ¿Sobrevive al apagado? |
| --- | --- | --- | --- |
| La música actual | RAM | guardala en una parte; el autoguardado guarda una copia | solo por el autoguardado |
| Una **parte** | flash | **SAVE › PART SLOTS › SAVE** (parado) o la capa SAVE (C4–F4, OCT+) | sí (desde la capa: cuando parás) |
| El **arreglo** | flash | solo, ~2 s después de un cambio, parado | sí |
| **Presets de usuario** U01–U32 | flash | **SAVE › USER › SAVE** (parado) | sí |
| **Configuración** | flash | sola (el MENU al cerrarlo) | sí |
| El **autoguardado** | flash | 10 s sin cambios, parado, como mucho una vez por minuto | sí, si RESTORE LAST está en ON |
| **UNDO** | RAM | — | no |

Los proyectos de JIANT BYTE están **aparte** de los de JIANT FM: instalar BYTE no los mezcla.

### El autoguardado

Escribe una copia **10 segundos después del último cambio**, solo con el transporte parado y nada mantenido, y como
mucho una vez por minuto. **No guarda al apagar**: si cambiás algo y apagás enseguida, ese cambio se pierde. Al encender,
el equipo arranca como un proyecto nuevo; con **MENU › SYSTEM › RESTORE LAST ON** vuelve la última sesión (**RESTORED**).
Viene en OFF. Después de un cuelgue, el autoguardado no se restaura.

### La cadena de SAVE

| Página | Qué muestra | Perillas |
| --- | --- | --- |
| **TOOLS** | las herramientas por alcance: PROJECT (**CLEAR PROJECT**), TRACK (CLEAR SEQ), SOUND (INIT SOUND), SONG (DELETE ROW, CLEAR SONG), SYSTEM (**CPU TEST**) | TARGET, ACTION, —, DO (**OCT+ mantenido un segundo**) |
| **PROJECTS** | los seis proyectos con sus cuatro partes | PROJECT, LOAD, ERASE, SAVE |
| **PART SLOTS** | las cuatro partes del proyecto abierto | PART, LOAD, ERASE, SAVE |
| **USER** | los 32 lugares de usuario | SLOT, LOAD, ERASE, SAVE |
| **PRESETS** | la lista de sonidos | TRACK, ENG, SOURCE (FACTORY / USER / FAVORITE), TYPE |

Para hacer una acción: girá su perilla a la derecha (la tarjeta se tiñe y dice **OCT+**) y apretá **OCT+**. Al encender,
SAVE abre en PROJECTS. **USER** y **PART SLOTS** llegan con su SAVE ya elegido: **SAVE, OCT+, OCT+** guarda.

### Guardar una parte

1. **Pará** (guardar necesita el transporte parado: si no, **STOP TO SAVE**).
2. **SAVE** y **SELECT** hasta **PART SLOTS**.
3. **KNOB 1**: la parte A–D.
4. **KNOB 4** a la derecha (SAVE elegido) y **OCT+**.
5. Si la parte tiene algo: **OVERWRITE …?**, OCT+.
6. Se abre la pantalla **NAME**: editá el nombre o no, y **OCT+** escribe (**OCT−** cancela sin escribir).
7. **SAVED**.

Para guardar en **otro proyecto**, elegilo antes en **PROJECTS** con **KNOB 1**: elegir no lo abre ni cambia la música.
El nombre del proyecto es el de su parte A.

### Guardar un tema entero o un loop (PROJECTS › SAVE)

En **PROJECTS**, **KNOB 4 SAVE** sobre el proyecto elegido abre NAME, donde **KNOB 3** elige qué se escribe:

- **SONG**: el tema entero: las partes A–D, el tempo, las filas, END, escenas, FROM y VAR.
- **LOOP**: solo la música de ahora, en la A del destino; se borran sus B–D y su arreglo.

### Cargar y borrar

- **Cargar**: PROJECTS (KNOB 1 el proyecto, después **LOAD**) o PART SLOTS (KNOB 1 la parte, **KNOB 2 LOAD**), **OCT+**
  (**LOADED**). Para la reproducción y reemplaza la música (también el tempo y los efectos). **GLO + G4** la deshace.
- **Borrar una parte**: PART SLOTS, KNOB 1 en la parte, **KNOB 3 ERASE**, OCT+ y OCT+.
- **Borrar un proyecto**: PROJECTS, **ERASE** sobre él. Para borrar la música y conservar lo guardado: TOOLS › CLEAR
  PROJECT.

### Guardado rápido mientras suena

Mantené **SAVE** y apretá **C4–F4** (la parte A–D) u **OCT+** (la que suena). Queda en RAM al instante y pasa a la flash
cuando **parás**. Pará antes de apagar.

### Poner nombres (NAME)

Se abre al guardar, y con **SAVE + C5** en USER, PART SLOTS o PROJECTS. Hasta 12 caracteres.

| Control | Hace |
| --- | --- |
| Teclas blancas | letras al estilo teléfono (AB, CD, EF…), después dígitos; tocá de nuevo para el siguiente |
| **F# / A#** | cursor a la izquierda / derecha |
| **G#** | espacio |
| **C#** | borrar |
| **D#** | letras / números |
| KNOB 1 / KNOB 2 | el cursor / el carácter |
| OCT+ / OCT− | escribir / cancelar |

### Presets de usuario (SAVE › USER)

32 lugares para sonidos sueltos: el motor, sus parámetros y un patrón de 16 pasos.
**No** guarda el kit DRUM-W (te avisa) ni las capturas de RADIO: eso vive en las partes del proyecto. Tus presets aparecen al
recorrer PRESETS, después de los de fábrica (o con SOURCE USER).

### Preguntas sobre guardar

- **Apagué y perdí los últimos cambios.** El autoguardado espera 10 s parado y nunca guarda al apagar. Guardá en una parte.
- **Dice STOP TO SAVE.** Escribir la flash pausa el audio un instante: solo parado.
- **Dice SAVED (NO FLASH).** No se detectó la flash: quedó solo en RAM. Reiniciá; si sigue, ver
  [Problemas](#18-problemas-y-preguntas-frecuentes).
- **Dice PART FULL.** Una parte tiene un tamaño fijo; una música muy cargada puede no entrar. La guardada queda intacta.
  Acortá patrones o borrá automatización.
- **¿Se guarda el arreglo?** Sí, solo.
- **¿Puedo hacer un backup?** Sí, con el editor web o JIANT Studio (ver [Herramientas web](#16-herramientas-web)).

---

## 15. MIDI y USB

- **USB** es MIDI y audio class-compliant: la salida le llega a la computadora como una entrada de audio. El nombre USB es
  **FM-1**.
- **MIDI IN** por USB y por el jack **TRS**. **ROUTE** decide qué pista toca cada canal. Las notas entrantes en una pista
  armada se graban igual que las teclas.
- **MIDI OUT** (por USB y Bluetooth; MENU › CONTROL › MIDI OUT), cada pista por su canal (T1 = canal 1 …):
  - **KEYS**: las teclas.
  - **CLOCK**: además el clock (24 por negra) con START / STOP.
  - **ALL**: además todo lo que toca el FM-1 (secuenciador, arpegiador, punch-in) y los movimientos de perilla como NRPN.
  - **OFF**: nada.
- **PROGRAM CHANGE**: el programa *n* carga en esa pista el sonido *n* + 1 de la lista, con los motores en este orden:
  **MATH, DRUM-W, WAVE** (no el orden de la pantalla). Llega a los primeros 128 sonidos.
- **Canal 16, el de la canción**: los programas **0–3** saltan a la parte **A–D** (sonando: en el compás siguiente); **16–21**
  cargan el proyecto **1–6** (parado).
- **Clock**: GLO › GLOBAL › CLOCK en USB+BT o TRS sigue el clock de esa entrada.
- **Controladores**: CC5 glide, CC7 nivel, CC10 paneo, CC71 resonancia, CC74 corte, CC72 release, CC73 attack, CC75 decay,
  CC91 reverb, CC93 chorus, CC94 delay, **CC16–23** los ocho parámetros del motor (E1–E8). CC1,
  CC11 y el aftertouch son fuentes de la matriz (MODW, EXPR, AT). Pitch bend, sustain (CC64), CC120 y CC123 funcionan.
- **NRPN**: todos los parámetros que se pueden automatizar tienen uno, con hasta 14 bits (ver [NRPN.md](NRPN.md)).
- **MIDI LEARN**: MENU › CONTROL › LEARN arma el aprendizaje al cerrar el MENU; mové un CC y después la perilla.
- **No se puede** sacar MIDI por el jack TRS: es solo de entrada.

---

## 16. Herramientas web

Todo está en <https://juanjiant-bit.github.io/JIANT-BYTE/>.

### Emulador — <https://juanjiant-bit.github.io/JIANT-BYTE/emu/>

El mismo código que corre en el FM-1, con sonido. Apretá **Switch on**. Se toca con el mouse, una pantalla táctil o el
teclado de la computadora (o, desde JIANT Studio, con un teclado MIDI):

| Teclado | En el FM-1 |
| --- | --- |
| fila **Z … /** (blancas) y **S D F H J L ; '** (negras) | las teclas F3 … A#4 |
| fila **Q … O** | las teclas B4 … G5 |
| **1 … =** | los doce botones, en el orden del panel |
| **[ ]** | OCT− / OCT+ |
| **↑ ↓** | SELECT |
| **← →** | ALGORITHM |

El emulador tiene además un editor de texto para las fórmulas de MATH debajo del instrumento. Es ideal para aprender las
capas sin el equipo.

**Grabar y exportar** (la barra debajo del instrumento): **● REC** graba el master (WAV) o los stems mientras tocás;
**CANCIÓN** renderiza la canción entera como **STEMS**, **AUDIO** o **MIDI** (un archivo por pista o la canción con una
pista por parte, con su tempo); **EXPORTAR PROYECTO** guarda el proyecto como archivo.

### Instalador — <https://juanjiant-bit.github.io/JIANT-BYTE/webapp/installer/>

Chrome o Edge en una computadora, con el FM-1 conectado directo por un cable USB de datos. **Hacé un backup antes** con el
editor de JIANT FM. Si el FM-1 tiene otro firmware custom, volvé primero al oficial. El instalador muestra primero todas
las advertencias, para leerlas y aceptarlas una vez, y después instala en tres pasos; mientras escribe, les pide a las
otras páginas MIDI (el editor, JIANT Studio) que suelten el FM-1.

### Editor — <https://juanjiant-bit.github.io/JIANT-BYTE/webapp/editor/>

Hace backup de los proyectos y sonidos del FM-1 y los edita desde la computadora. Para el backup de **JIANT FM** antes de
instalar BYTE, usá el editor de JIANT FM.

### JIANT Studio — <https://juanjiant-bit.github.io/JIANT/studio/>

Todo en una página, para JIANT BYTE y JIANT FM, desde una computadora o un teléfono Android: instalar, editar el FM-1 o
el emulador, ver la **pantalla** del FM-1 en grande (el espejo de pantalla, con una guía de la página que muestra), tocar
el emulador con un teclado MIDI,
grabar el master o los stems en WAV y lo que tocás en MIDI. Habla con el FM-1 por el protocolo del editor
([web/EDITOR_PROTOCOL.md](../web/EDITOR_PROTOCOL.md)).

---

## 17. CPU y rendimiento

El FM-1 tiene poca CPU y las fórmulas son caras. JIANT BYTE se protege solo, pero conviene saber qué pasa y qué hacer.

### Qué es caro

- **Muchas voces**: acordes largos, colas de release, unísono.
- **LIFE alto** con muchas notas superpuestas.
- **La reverb CLOUD y SHIMMER**, el delay de granos.
- **Seis pistas** en lugar de cuatro.

JIANT BYTE usa **los dos núcleos** del FM-1: las pistas se reparten entre ellos, y el código que el audio corre en cada
bloque está en RAM, no en la flash, que es mucho más lenta. WAVE lee sus fórmulas de tablas, MATH y WAVE corren a media
frecuencia donde no se pierde nada, una fórmula se compila antes de su primera nota (nunca dentro del audio) y DRONE CLAY
solo calcula sus moduladores en las pistas que lo tienen prendido. **MENU › SYSTEM › ABOUT** muestra cuánto tarda cada
motor (WAVE: su tabla, su fórmula exacta y la lectura; DRUM-W: sus moduladores y su cuerpo) en microsegundos por bloque,
con su pico (**PK**).

### La protección de carga

El encabezado tiene un **medidor de carga** (cinco barritas). Cuando la carga de audio promedio pasa del **85 %** (65 %
con LOAD ECO), o se queda arriba del 92 % varios bloques seguidos, la protección se dispara. Un pico solo nunca la
dispara. Disparada, lo que hace y lo que vas a oír:

**El sonido nunca se corta.** Disparada, la protección primero **aliviana el sonido de a una etapa**, empezando por lo
que menos se oye:

| Etapa | Qué hace | Qué se oye |
| --- | --- | --- |
| 1 TIGHT | CLOUD y SHIMMER con la mitad de sus granos, las colas más cortas | reverbs de granos más finas |
| 2 DLY | los filtros del delay largo más cortos | casi nada |
| 3 WAVE3 | el unísono de WAVE hasta tres voces (con un fundido) | un unísono menos ancho |
| 4 HIVE | los cuerpos de HIVE con seis modos (de doce) | un poco menos de brillo arriba |
| 5 WAVE1 | el unísono de WAVE a la voz del centro | sin unísono |
| 6 QUART | MATH a un cuarto de frecuencia | menos brillo arriba |

Toma una etapa más mientras siga pasada, y devuelve una después de medio segundo de calma (si vuelve a necesitarla
pronto, espera más: no bombea). Recién con todas las etapas puestas hace lo de antes:

| Qué hace | Qué se oye |
| --- | --- |
| Limita las voces a las que ya suenan: una nota nueva toma la voz de una cola | colas que se cortan antes |
| El TIMBRE de LIFE se va, con un deslizamiento, de todas las pistas menos la elegida | las otras pistas vuelven a su timbre propio |

Cuando se calma, devuelve una voz cada medio segundo; LIFE vuelve unos 2 s después. **ABOUT** muestra la etapa
(**GUARD**: la de ahora y la más honda).

### Qué hacer si escuchás clicks o cortes

1. **TRACKS 4** (GLO › SYSTEM).
2. **LOAD LITE** o **ECO**.
3. Bajá **VOICES** en las pistas que no necesitan muchas (EDIT › MORE en WAVE: 1–8).
4. Bajá **TIMBRE** en HOME › LIFE, o poné el LIFE de las pistas que no lo necesitan en 0.
5. Una reverb más liviana (ROOM o SPRING en lugar de CLOUD o SHIMMER).
6. Mirá **MENU › SYSTEM › ABOUT › AUDIO LOAD**: **LATE** son bloques de audio que llegaron tarde, **SHED** voces que la
   protección soltó. Una foto de esa pantalla ayuda cuando reportás un problema.

**SAVE › TOOLS › CPU TEST** toca una canción de prueba pesada para medir.

---

## 18. Problemas y preguntas frecuentes

### Instalar

- **El navegador no tiene WebMIDI / no pasa nada al apretar Install.** Usá Chrome o Edge en una computadora. En iPhone y
  iPad no se puede (Apple no permite WebMIDI).
- **No se permitió el acceso a MIDI.** Ícono a la izquierda de la dirección › Configuración del sitio › Dispositivos MIDI
  › Permitir. Recargá.
- **No encuentra el FM-1.** Prendido, cable USB de **datos**, conectado directo sin hub. Probá otro cable.
- **Otro programa usa el puerto MIDI.** Cerrá la app de M-VAVE, tu DAW, MIDI-OX y otras pestañas con el editor; volvé a
  conectar y recargá.
- **Tiene otro firmware custom** (Felucca, Skiff, baudgirl). No instales encima: volvé primero al firmware oficial y
  después instalá.
- **Se cortó a mitad de camino.** No apagues el FM-1. Volvé a conectar el cable y apretá el mismo botón otra vez.
- **La pantalla quedó negra.** Si la computadora lo ve como **WL80UBOOT**, está en el modo de arranque: el instalador lo
  puede volver a escribir (probá otro cable). Para entrar a propósito: **OCT− + OCT+** 5 s con el equipo andando.

### Tocar

- **Cada tecla mueve el sonido además de tocar la nota.** Tiene DRONE CLAY prendido con KEYS ON: cada tecla golpea el
  MOD elegido. Ponelo en **KEYS OFF** (SEQ › CLAY TIME) para tocar solo notas.
- **Elegí un acorde y no suena.** La página CHORD te dice por qué: una pista DRUM no toca acordes, y la voz tiene que
  estar en POLY (EDIT › PLAY).
- **Un proyecto viejo tenía una pista FORM.** Carga como WAVE con sus moduladores en DRONE CLAY.
- **Cambié la escala en una pista y cambió en todas.** Es así: la tonalidad es de la canción.
- **LIFE no hace nada.** Hacen falta dos o más pistas sonando (o, para TIMBRE, notas a la vez), una perilla de
  HOME › LIFE arriba de 0 y el LIFE de la pista arriba de 0. El generador lo deja en 0.
- **T5 o T6 no suenan.** TRACKS está en 4: GLO › SYSTEM › TRACKS **6**.
- **Las perillas mueven M1–M4 en lugar de la página.** Las macros están enganchadas: apretá **LFO**.
- **SELECT no cambia el tempo.** El tempo es **GLO + SELECT** (o F4 TAP de la capa GLO, o GLOBAL › BPM).
- **Dice SONG PLAYS: STOP IT TO EDIT.** Está sonando un tema: paralo (o SAVE + D5 para volver al loop).
- **Un tema no arranca: PATTERN A EMPTY / ADD A SONG ROW.** Una fila apunta a una parte vacía, o no hay filas.
- **Me quedó una nota colgada.** **PLAY** mantenido: PANIC.
- **Las teclas o un botón hacen otra cosa.** HARDWARE CALIBRATION: OCT− + OCT+ al encender (o MENU › SYSTEM ›
  CALIBRATION).

### El firmware

- **Dice SAFE START.** Un arranque colgado se reinició; este toca con un núcleo y el próximo encendido normal vuelve a
  dos.
- **Pantalla roja "CRASH" con números.** Sacale una foto y anotá la versión (MENU › SYSTEM › ABOUT); el equipo se
  reinicia solo. El último crash queda en **ABOUT › LAST CRASH**.
- **Se cuelga de vez en cuando.** Probá, unas horas cada cosa: **MENU › SYSTEM › CPU CORES 1 CORE**, después **CPU
  CLOCK 320 MHZ**. Si sigue, la foto, la versión y LAST CRASH.
- **Clicks y cortes.** Ver [CPU y rendimiento](#17-cpu-y-rendimiento).
- **Quiero volver a JIANT FM o al oficial.** Usá el instalador correspondiente; los proyectos de BYTE quedan aparte.

---

JIANT BYTE es software libre (GPL-3.0-only), de Juan Jiant, sobre JIANT FM y Felucca (Hügelton Instruments) con el sistema
de canciones de SLOOP. M-VAVE y FM-1 son marcas de sus dueños; JIANT BYTE no está afiliado a ellos.
