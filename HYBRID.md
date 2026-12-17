# JIANT BYTE · HYBRID

Motor experimental de síntesis modular para el FM-1. Se activa al compilar con
`FELUCCA_HYBRID=1`. El valor predeterminado es 0, por lo que los builds habituales
conservan los engines y el formato de proyectos anteriores. HYBRID usa el ID 21.
Los proyectos con HYBRID requieren un firmware compilado con la opción activa.

## Uso

Elegí HYBRID en PRESETS y un sonido inicial. PATCH selecciona la red de módulos.
EDIT 1 muestra PATCH y MACRO 1–3. EDIT 2 muestra MACRO 4, CABLE, GAIN y EDIT.
Con EDIT en ON, CABLE selecciona una conexión existente (numerada desde 1 en
el orden del JSON) y GAIN reemplaza su ganancia, de −100 a 100%. Las demás
conexiones conservan sus valores. Un número de cable inexistente no tiene efecto.
El override se guarda con los parámetros del sonido. Solo hay un override activo
por track. Para cambiar o agregar conexiones y conservar varias ediciones de
topología, editá el JSON y regenerá el banco.

RAMAS contiene bifurcaciones, sumas de varias entradas y dos retornos
independientes. Cada Z1 demora 32 muestras, unos 0,73 ms a 44,1 kHz. Los ciclos
sin Z1 se rechazan al generar el banco. Los módulos incluyen los 16 timbres
WAVE, PM, mezcla, ring, LP/HP, saturación, ganancia, SVF, ruido, LFO y BODY,
un resonador compacto inspirado en HIVE. No se incluyen los motores completos
de JIANT FM o EAR.

## Crear patches

Los JSON de `tools/hybrid_patches/` usan el formato de la versión 2 del editor
Multiruta. Cada cable define `src`, `dst`, `port` (A, B o MOD) y `gain` (−1 a 1).
Varias salidas pueden llegar al mismo puerto y una salida puede alimentar varios
destinos. Los módulos aceptan hasta cuatro macros y profundidad de modulación.
El límite es 12 módulos, 48 cables y 384 instrucciones FVM en total por patch.

Modificá un JSON existente o agregá un archivo y una entrada al final de
`manifest.json`. El orden determina los IDs guardados en los proyectos. No
reordenes ni borres entradas publicadas. Luego ejecutá

```sh
python3 tools/gen_hybrid.py
sh tests/run_hybrid.sh
```

El compilador de escritorio valida las rutas, compila las fórmulas con el FVM de
BYTE y genera `firmware/src/hybrid_factory.h` y `hybrid_limits.h`. Guardá ambos archivos
generados junto con el JSON. El dispositivo usa el banco compilado en flash y no compila fórmulas
durante el audio. Para probar también la selección y los parámetros de la UI:

```sh
HYBRID_UI=1 sh tests/run_hybrid.sh
```

La prueba de UI requiere Pillow y fontTools. Las otras pruebas requieren Python 3
y un compilador C de escritorio.

## Compilar el firmware

Con las dependencias de BUILDING.md instaladas

```sh
FELUCCA_HYBRID=1 FELUCCA_REPIN=keep ./build.sh
```

La opción de repin recalcula `tools/audio_layout.txt` para este build. Revisá
ese cambio antes de incorporarlo a otra rama. El workflow de preview ejecuta
las pruebas y construye el paquete para la rama `codex/byte-hybrid-multiruta`.

HYBRID es monofónico por track. Mantiene estado independiente para cada uno de
los seis tracks y reutiliza el espacio de trabajo FVM por núcleo. Agrega alrededor
de 16 KiB al pool de RAM, según el ABI. La memoria final, el espacio en flash y
el tiempo real deben verificarse con el build de JieLi y en un FM-1. Empezá con
un solo track HYBRID y el volumen bajo. Los patches complejos tienen un costo de
CPU mayor. El test de escritorio no garantiza el presupuesto de audio del equipo.
