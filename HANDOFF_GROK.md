# Handoff BYTE (JIANT /B1T3) -> Grok

## Estado (2026-12-14)
- **Público (main):** e2fececc = BYTE v1.9.5. Pantallas de la v1.8.1 con todas las funciones nuevas (RADIO CAPTURE/HARM, EUCLID reversible, CLAY punch-ins, retoques de FM V10.9.16, COUNT-IN, MIDI OUT por pista). Probada y desplegada.
- **Esta rama (grok/byte-v196):** 8eac3ea3 = v1.9.6. Porta de JIANT FM:
  - ARRANGE como grilla (V10.9.23, commit FM 5b2103c);
  - REC en ARRANGE (8d56376);
  - OCTAVE en EDIT > LEVEL (V10.9.24, dabb8c3).
  - Puede faltar correr y pasar algunas compuertas: verificá las 5 antes de publicar.
- **Referencia, no publicar:** rama ui-redesign-ref (bcc28ef7) guarda el rediseño v1.9.4 con REFORMA. La 1.9.4 tenía lag: el costo por cuadro era unas 7 veces el de la 1.8.1.

## Compuertas (todas deben pasar)
1. `bash tests/run_byte_tests.sh`
2. `rm -f build/layout.ld; AC79_SDK=$HOME/fw-AC79_AIoT_SDK JIELI_TOOLCHAIN=$HOME/.jieli/toolchain python3 tools/build.py`. Commiteá tools/audio_map.txt si cambia. Si el layout fijado del audio se desborda: `FELUCCA_REPIN=1` y commiteá tools/audio_layout.txt.
3. `node web/test_web.mjs; node web/test_backup.mjs; python3 tools/gen_editor_engines.py --check`
4. `EMU_PREVIEW=0 sh web/emu/build.sh` (con emsdk). Después corré cada `web/emu/*_test.mjs` por separado. form_panel_test ya fallaba antes.
5. `python3 tests/ui_golden.py`. Con `--update` re-graba, solo a propósito y después de mirar las pantallas.

## Reglas del firmware
- Prohibido:
  - memmove;
  - acceder a registros fuera de hal/;
  - que el core 1 escriba .eu_keep;
  - compilar fórmulas en el core de audio.
- Strings solo ASCII. Usá mul64 de core.h.
- Objetos .pool con aligned(4). misalign_scan debe dar 0.
- Márgenes que hay que respetar:
  - flash libre del slot ≥ 8192 B;
  - seg2 ≥ 4096 B;
  - RAM ≥ 512 B;
  - headroom de RAM code ≥ 2048 B;
  - segmento BT ≥ 0;
  - pool spare ≥ 8192 B.
- CPU ≤ 60 % en el peor bloque de cada core. Sin parpadeo (flicker test). El costo de UI tiene que quedar cerca del de la v1.8.1 (vis_cost).

## Publicar
1. Hacé push fast-forward de un commit probado: `git push origin <sha>:refs/heads/main`. Eso publica el sitio.
2. Revisá que https://juanjiant-bit.github.io/JIANT-BYTE/emu/build.json muestre ese commit.
3. Revisá que el instalador (https://juanjiant-bit.github.io/JIANT-BYTE/webapp/installer/) muestre la versión.
4. Mandale a Juan los links del instalador y del emulador.

## Pendiente
- Terminar de verificar la v1.9.6 y publicarla.
- Más adelante, si Juan lo pide:
  - retomar el rediseño de UI desde ui-redesign-ref, arreglando el lag con la técnica de FM V10.9.21 (commit FM 4aab47e: nada de divisiones por píxel, dibujar solo las filas de la banda);
  - reducir el CPU de RADIO;
  - portar el identificador de acordes de FM;
  - ALIEN fase 2.
- Minh (usuario) reportó que RADIO se colgó con pantalla roja en la v1.8.1. Se arregló un sospechoso en la v1.9.1. Falta la foto de la pantalla roja.
