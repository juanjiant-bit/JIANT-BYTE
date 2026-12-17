// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.1b12) FUNC's library for the editor: written by tools/gen_funclib_help.py from firmware/src/fvm_lib.c and
// ui_name.c NM_LIB (the device's own help). Do not edit by hand.
export const FUNCLIB_FAMS = ["OSC", "ENV", "SEQ", "FILT", "SAT", "SPACE", "SMP", "FEEDBACK", "BITS", "CHAOS", "SWARM"];
export const FUNCLIB = [
  { name: "nw", sig: "nw(n)", help: "fase de la nota MIDI n, en vueltas (desde el t de la voz)", fam: "OSC", state: 0, line: 0, cost: 35 },
  { name: "sw", sig: "sw(n)", help: "sierra sin aliasing (polyBLEP)", fam: "OSC", state: 0, line: 0, cost: 55 },
  { name: "pl", sig: "pl(n,d)", help: "pulso, ancho d 0..1 (PWM)", fam: "OSC", state: 0, line: 0, cost: 75 },
  { name: "ss", sig: "ss(n,d)", help: "supersaw: 7 sierras a +-d semitonos, en una voz", fam: "OSC", state: 0, line: 0, cost: 360 },
  { name: "hm", sig: "hm(n,k)", help: "aditivo: k armónicos 1/j (hasta 32)", fam: "OSC", state: 0, line: 0, cost: 30 },
  { name: "fm", sig: "fm(n,r,i)", help: "FM de 2 operadores: sin(x + i sin(r x))", fam: "OSC", state: 0, line: 0, cost: 70 },
  { name: "fo", sig: "fo(x,g)", help: "wavefold, ganancia g", fam: "OSC", state: 0, line: 0, cost: 32 },
  { name: "cr", sig: "cr(x,k)", help: "bitcrush: k niveles por unidad", fam: "OSC", state: 0, line: 0, cost: 40 },
  { name: "ev", sig: "ev(a,r,c)", help: "decaimiento (1 - min(a r, 1))^c; a edad en beats", fam: "ENV", state: 0, line: 0, cost: 45 },
  { name: "du", sig: "du(a,r,c)", help: "subida / ducking min(a r, 1)^c", fam: "ENV", state: 0, line: 0, cost: 40 },
  { name: "pe", sig: "pe(a,r,c)", help: "fase de un pitch-env (bombo, tom): la integral de ev", fam: "ENV", state: 0, line: 0, cost: 60 },
  { name: "ag", sig: "ag(m,r)", help: "edad (beats) desde el último paso encendido de la máscara hex m; r pasos por beat", fam: "SEQ", state: 0, line: 0, cost: 40 },
  { name: "hx", sig: "hx(m,i)", help: "bit i (0..15) de la máscara m", fam: "SEQ", state: 0, line: 0, cost: 20 },
  { name: "sq", sig: "sq(s,r)", help: "nota base 36 del texto por el reloj (r por beat); otro carácter: silencio", fam: "SEQ", state: 0, line: 0, cost: 32 },
  { name: "sx", sig: "sx(s,i)", help: "nota base 36 del texto en el índice i", fam: "SEQ", state: 0, line: 0, cost: 30 },
  { name: "cd", sig: "cd(k,j)", help: "tono j del acorde tipo k (0..7)", fam: "SEQ", state: 0, line: 0, cost: 24 },
  { name: "hz", sig: "hz(n)", help: "nota MIDI a Hz", fam: "SEQ", state: 0, line: 0, cost: 30 },
  { name: "rf", sig: "rf(x,f,q)", help: "pasa bajos resonante de 2 polos (Hz, q 0..0.98)", fam: "FILT", state: 2, line: 0, cost: 55 },
  { name: "rh", sig: "rh(x,f,q)", help: "pasa altos resonante de 2 polos", fam: "FILT", state: 2, line: 0, cost: 58 },
  { name: "rb", sig: "rb(x,f,q)", help: "pasa banda resonante de 2 polos", fam: "FILT", state: 2, line: 0, cost: 58 },
  { name: "sl", sig: "sl(x,r)", help: "slew: r por muestra a lo sumo", fam: "FILT", state: 1, line: 0, cost: 25 },
  { name: "ds", sig: "ds(x,f)", help: "sample and hold a hz", fam: "FILT", state: 2, line: 0, cost: 30 },
  { name: "th", sig: "th(x)", help: "tanh", fam: "SAT", state: 0, line: 0, cost: 30 },
  { name: "at", sig: "at(x)", help: "atan x 2/pi", fam: "SAT", state: 0, line: 0, cost: 35 },
  { name: "ks", sig: "ks(x,n,g)", help: "Karplus-Strong en la línea de la parte (nota n, feedback g)", fam: "SPACE", state: 1, line: 1, cost: 60 },
  { name: "dl", sig: "dl(x,ms,g)", help: "comb corto, ms <= 34 (la línea de la parte)", fam: "SPACE", state: 1, line: 1, cost: 50 },
  { name: "wt", sig: "wt(k,x,m)", help: "tabla k de DRUM-W, fase x, m entre sus 4 cuadros", fam: "SMP", state: 0, line: 0, cost: 45 },
  { name: "y", sig: "y", help: "la salida anterior de la voz (feedback: sin(w+y*2)); la voz muestra a muestra", fam: "FEEDBACK", state: 1, line: 0, cost: 220 },
  { name: "tw", sig: "tw(r)", help: "un t propio de la voz que avanza r por muestra (r = 1 normal; con y, tiempo realimentado); INT", fam: "FEEDBACK", state: 1, line: 0, cost: 22 },
  { name: "fb", sig: "fb(x,b)", help: "x como float32: se borran los 23-b bits bajos de su mantisa (b 0: sólo octavas); el glitch de bits", fam: "BITS", state: 0, line: 0, cost: 30 },
  { name: "lg", sig: "lg(r)", help: "mapa logístico x r (1 - x), un paso por muestra; 0..1 (r 3.57..4 caos)", fam: "CHAOS", state: 1, line: 0, cost: 30 },
  { name: "lz", sig: "lz(s,a,b,c)", help: "Lorenz integrado por muestra: s velocidad, a sigma, b rho, c beta (un número del texto); x / 20", fam: "CHAOS", state: 3, line: 0, cost: 90 },
  { name: "ca", sig: "ca(r,x)", help: "autómata celular elemental regla r (0..255): la celda x&31, una generación cada 32 x; 0 / 1", fam: "BITS", state: 2, line: 0, cost: 28 },
  { name: "dk", sig: "dk(a)", help: "devuelve a; cada vez que la edad a vuelve a empezar (un golpe) dispara el DUCK de MASTER, como el bombo de DRUM; su parte no se duckea (dk(1): sólo eso)", fam: "SEQ", state: 1, line: 0, cost: 14 },
  { name: "bt", sig: "bt(i)", help: "cercanía 0..1 del dispositivo Bluetooth i (0..3; bt() el más cercano), suavizada; BLUETOOTH AIR", fam: "SWARM", state: 1, line: 0, cost: 26 },
  { name: "bn", sig: "bn()", help: "cuántos dispositivos hay cerca (0..4); INT", fam: "SWARM", state: 0, line: 0, cost: 12 },
  { name: "bh", sig: "bh(i)", help: "un número propio 0..1 del dispositivo i (timbre, escala); 0 sin él", fam: "SWARM", state: 0, line: 0, cost: 22 },
];
// the owner's 'definitiva' (87 BPM): a part each, RUN PLAY (the delay and the reverb its space)
export const FUNCLIB_EXAMPLES = [
  { name: "DEF KICK", text: "func{let z=ag(0x8888,4);return at(sin(39.5*z+670*pe(z,4.83,12))*ev(z,4.83,.5)*1.44)*1.3;}" },
  { name: "DEF SNARE", text: "func{let q=ag(0x0808,4);return at((rh(rnd(T),1700,.5)*(ev(q,27.6,3)/3+ev(q,3.45,2)*du(q,10.4,1.5))*2+sin(69*q+1380*pe(q,34.5,6)+138*pe(q,17.3,2))*ev(q,6.9,2)*1.7)*1.2)*1.3;}" },
  { name: "DEF HAT", text: "func{let h=(sqr(T*400)+sqr(T*270)+sqr(T*261.5)+sqr(T*185)+sqr(T*152)+sqr(T*102.5))*.5+rnd(T)*.2;let k=1+(int(P*4)%4==2);return (rh(h,7000,.4)+rb(h,4570,.7)*.2)*ev(ag(0x7777,4),3.45/k,6)*1.04*k;}" },
  { name: "DEF BASS", text: "func{let m=18.4+sx(\"aaaaaaaa666666883333555566666688\",P*2);let u=P*4%1;let g=nw(m);let q=fix(int((g-.75)*256)^153)/384;return at((sin(g*.5)-.5)*2.4+(q-lp(q,.2)+rf(q,9000/(1+u*20)+30,.67))*1.2/(1+u))*du(ag(0x8888,4),4,3);}" },
  { name: "DEF BASS PW", text: "func{let u=P*4%1;return at(lp(pl(30.05+sx(\"aaaaaaaa666666883333555566666688\",P*2)-12*(int(P*2)&1),1-u*.2)+u*.4-1,.9/(1+u*14))*.84/(1+u))*du(ag(0x8888,4),4,3)*.8;}" },
  { name: "DEF LEAD", text: "func{let F=ag(0x0D550D00+(P%32<16)*87,2);let i=P*2%64;let j=ph(hz(54.4+sin(T*1.43)*.22+sx(\"aaaahaaff88dd6655555haaff88ddiha88aaaaaaaaa\",i<32?i:i-(i<53)*11-21)));return hp(sqr(j)/(2+F*27)+(sqr(j*2)+sqr(j*4)/2)/(4+F*21),.17)*du(ag(0x8888,4),4,3)*.6;}" },
];
