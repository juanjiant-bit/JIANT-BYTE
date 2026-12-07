# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
# (JIANT 0.6.7) the two cheat sheets of the README: docs/cheatsheet/controls.html and sound.html (the JIANT look: black,
# Chakra Petch, the thermal palette, the signature), then tools/render_cheatsheets.mjs makes the PNGs and PDFs:
#   python3 tools/gen_cheatsheets.py && node tools/render_cheatsheets.mjs
# The content follows firmware/src/params.c (pages, labels) and the README's manual; update both together. The V line's
# firmware is the commit web/STABLE names on main (firmware/src/ui_lens.c, params.c); the firmware branch's own tree.
import html, os

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(R, 'docs', 'cheatsheet')
VERSION = 'v0.14'   # (JIANT BYTE's release; a rename is this one line)

HEAT = ['#22d3ee', '#3b82f6', '#8b5cf6', '#d946ef', '#ef4444', '#ff7a00', '#facc15', '#f4f1ea']

CSS = """
@font-face { font-family: Chakra; src: url('../../assets/fonts/ChakraPetch-Medium.ttf'); font-weight: 500; }
@font-face { font-family: Chakra; src: url('../../assets/fonts/ChakraPetch-SemiBold.ttf'); font-weight: 600; }
@font-face { font-family: Chakra; src: url('../../assets/fonts/ChakraPetch-Bold.ttf'); font-weight: 700; }
* { box-sizing: border-box; margin: 0; padding: 0; }
html, body { background: #000; }
body { width: 1600px; color: #f4f1ea; font-family: Chakra, sans-serif; font-weight: 500; font-size: 17px;
       line-height: 1.32; padding: 36px 56px 40px; }
header { display: flex; align-items: center; gap: 36px; }
header img { height: 150px; }
header h1 { font-size: 64px; font-weight: 700; letter-spacing: 1px; line-height: 1; }
header h2 { font-size: 26px; font-weight: 500; color: #b8b2c8; margin-top: 8px; }
header .ver { font-size: 18px; color: #7d7690; margin-top: 6px; }
.rule { height: 4px; margin: 22px 0 26px; border-radius: 2px;
        background: linear-gradient(90deg, #22d3ee, #3b82f6, #8b5cf6, #d946ef, #ef4444, #ff7a00, #facc15, #f4f1ea); }
.grid { display: grid; gap: 22px; }
.g2 { grid-template-columns: 1fr 1fr; } .g3 { grid-template-columns: 1fr 1fr 1fr; } .g4 { grid-template-columns: repeat(4, 1fr); }
.card { background: #100c16; border-radius: 12px; padding: 18px 20px 18px 24px; position: relative; }
.card::before { content: ''; position: absolute; left: 0; top: 14px; bottom: 14px; width: 5px; border-radius: 3px;
                background: var(--c); }
.card h3 { font-size: 23px; font-weight: 700; letter-spacing: .5px; color: var(--c); margin-bottom: 10px; }
.card h4 { font-size: 17px; font-weight: 600; color: #f4f1ea; margin: 12px 0 4px; letter-spacing: .4px; }
.sec { font-size: 30px; font-weight: 700; letter-spacing: 1px; margin: 30px 0 14px; display: flex; align-items: center; gap: 14px; }
.sec span { flex: 1; height: 2px; background: #2a2236; }
.k { display: inline-block; background: #2b2633; color: #f4f1ea; border-radius: 6px; padding: 0 7px; margin: 1px 1px;
     font-weight: 600; font-size: .92em; white-space: nowrap; }
.k.a { background: #ff7a00; color: #120a00; } .k.v { background: #b870ff; color: #12081c; }
.dim { color: #8f88a3; }
p + p { margin-top: 6px; }
table { width: 100%; border-collapse: collapse; }
td, th { text-align: left; vertical-align: top; padding: 5px 8px 5px 0; border-bottom: 1px solid #241d2e; }
th { color: #8f88a3; font-weight: 600; font-size: 15px; letter-spacing: .5px; }
tr:last-child td { border-bottom: 0; }
td.n { color: var(--c); font-weight: 700; white-space: nowrap; width: 1%; padding-right: 14px; }
.knobs { display: grid; grid-template-columns: repeat(4, 1fr); gap: 4px; margin-bottom: 4px; }
.col { display: flex; flex-direction: column; gap: 22px; }
.knobs span { background: #1c1624; border-radius: 6px; text-align: center; padding: 2px 0; font-weight: 600; font-size: 15px; }
.knobs span.e { color: #4a4258; }
.pages td.p { white-space: nowrap; width: 1%; padding-right: 12px; font-weight: 600; }
.kb { position: relative; height: 150px; margin: 8px 0 4px; }
.kb .w { position: absolute; bottom: 0; height: 92px; border-radius: 6px; background: #1f1a27; border: 1px solid #2f2839;
         font-size: 12.5px; font-weight: 600; text-align: center; padding: 4px 2px 0; line-height: 1.1; color: #d8d2e4; }
.kb .w b, .kb .b b { display: block; font-size: 11px; color: #6f6882; font-weight: 600; margin-bottom: 2px; }
.kb .b { position: absolute; top: 0; height: 54px; border-radius: 6px; background: #2b2633; font-size: 12px; font-weight: 600;
         text-align: center; padding: 3px 1px 0; line-height: 1.05; color: #f4f1ea; }
.kb .on { background: var(--c); color: #0b0710; border-color: transparent; }
.kb .on b { color: rgba(0, 0, 0, .55); }
footer { margin-top: 30px; color: #6f6882; font-size: 16px; display: flex; justify-content: space-between; }
ul { padding-left: 18px; } li { margin: 2px 0; }
"""

WHITE = ['F3', 'G3', 'A3', 'B3', 'C4', 'D4', 'E4', 'F4', 'G4', 'A4', 'B4', 'C5', 'D5', 'E5', 'F5', 'G5']
BLACK = [('F#3', 0), ('G#3', 1), ('A#3', 2), ('C#4', 4), ('D#4', 5), ('F#4', 7), ('G#4', 8), ('A#4', 9), ('C#5', 11),
         ('D#5', 12), ('F#5', 14)]   # (name, the white key it follows)


def e(s):
    return html.escape(s)


def k(*names, cls=''):
    return ''.join(f'<span class="k {cls}">{e(n)}</span>' for n in names)


def keyboard(whites, blacks, width=692):
    """whites / blacks: dicts note -> label (only those set are lit)"""
    ww = width / 16.0
    out = ['<div class="kb">']
    for i, n in enumerate(WHITE):
        lab = whites.get(n, '')
        out.append(f'<div class="w{" on" if lab else ""}" style="left:{i * ww:.1f}px;width:{ww - 3:.1f}px">'
                   f'<b>{n}</b>{e(lab)}</div>')
    for n, after in BLACK:
        lab = blacks.get(n, '')
        x = (after + 1) * ww - ww * 0.36
        out.append(f'<div class="b{" on" if lab else ""}" style="left:{x:.1f}px;width:{ww * 0.72:.1f}px">'
                   f'<b>{n[:-1]}</b>{e(lab)}</div>')
    out.append('</div>')
    return ''.join(out)


def card(title, color, body, extra=''):
    return f'<div class="card" style="--c:{color}" {extra}><h3>{e(title)}</h3>{body}</div>'


def knobs(*labels):
    return '<div class="knobs">' + ''.join(
        f'<span class="{"e" if l == "-" else ""}">{e(l)}</span>' for l in labels) + '</div>'


def page(title, sub, body, name):
    doc = f"""<!doctype html><html><head><meta charset="utf-8"><title>JIANT BYTE · {e(title)}</title>
<style>{CSS}</style></head><body>
<header><img src="signature.png" alt="JIANT BYTE signature"><div>
<h1>JIANT BYTE · {e(title)}</h1><h2>{e(sub)}</h2>
<div class="ver">firmware {VERSION} · M-VAVE FM-1 · juanjiant-bit.github.io/JIANT-BYTE</div></div></header>
<div class="rule"></div>
{body}
<footer><span>GPL-3.0 · built on JIANT FM, a fork of Felucca (Hügelton Instruments) · song mode from SLOOP</span>
<span>JIANT BYTE {VERSION}</span></footer>
</body></html>"""
    with open(os.path.join(OUT, name), 'w') as f:
        f.write(doc)


def sec(t):
    return f'<div class="sec">{e(t)}<span></span></div>'


# ------------------------------------------------------------------------------------------------ 1. CONTROLS ---
def controls():
    b = []
    b.append(sec('NAVIGATION · SIX RULES'))
    rules = [
        ('1', 'SELECT WALKS THE PAGES', 'Every page of the section in one chain, a page a detent, stopping at both ends. '
         'No levels, no zoom.', 'FX: SENDS → DIST → AUTO PAN → BUSES → DELAY → DELAY 2 → … → EQ'),
        ('2', 'THE BUTTON: IN, OR ON', 'From another section: the page you were last on there. Already inside: the '
         'first page of the next group (round).', 'FX › DELAY 2: FX → REVERB · EDIT › FILTER: EDIT → AUTO KNOBS'),
        ('3', 'PRESETS LOADS SOUNDS', 'Always the track\'s sounds, by a list: the first turn opens it, PRESETS scrolls, '
         'OCT+ loads, OCT− (or a few seconds) closes. K1 track · K2 engine · K3 FACTORY/USER/FAVORITE · K4 type. '
         'The SEQ step: SEQ held + PRESETS.', 'FX › DELAY: PRESETS ▶ PRESETS ▶ OCT+'),
        ('4', 'KNOB 1 PICKS', 'The step, the bar, the slot, the stage, the operator, the kit\'s sound, the row. The track: '
         'always ALGORITHM.', 'SEQ › STEP: K1 = all 64 steps · SEQ › BAR: K1 = the bar'),
        ('5', 'HOLD = THE LAYER', 'Held + SELECT: HOME ALIEN WRITE · EDIT SEQ LFO FX their dice · GLO the tempo · ENV SCL ARP '
         'SAVE their chain.', 'SEQ + G5 CLR STEP · SAVE + C5 NAME'),
        ('6', 'THE SCREEN SAYS WHERE', 'Tabs on top: the section\'s groups, the one shown lit, a dot a page. Footer: '
         'SECTION · GROUP · page and n/N. HOME + OCT+: HELP, a line of the page\'s keys.', 'FX · DELAY · DELAY 2   6/17'),
    ]
    b.append('<div class="grid g3">' + ''.join(
        card(f'{n} · {t}', HEAT[int(n) + 1], f'<p>{e(d)}</p><p class="dim">{e(x)}</p>') for n, t, d, x in rules) + '</div>')
    b.append(sec('THE PANEL'))
    rows = [
        ('MASTER', 'Master volume.'),
        ('SELECT', '<b>Walks the section\'s pages</b>, a page a detent, stopping at the ends (the MENU: every row). Held with a button: '
                   'HOME <b>ALIEN WRITE</b>; EDIT · SEQ · LFO · FX their <b>dice</b> (OK keeps, CANCEL back); GLO the tempo; ENV · SCL · ARP · SAVE their chain.'),
        ('PRESETS', '<b>Always sounds, by a list</b> on every page: the first turn opens it, PRESETS scrolls, <b>OCT+ loads</b>, OCT− or a few '
                    'seconds untouched close it. K1 the track, K2 the next engine, K3 FACTORY · USER · FAVORITE, K4 the type (BASS LEAD PAD …); '
                    'REC a favourite; ● the sound edited, not saved. Held with a button: <b>EDIT</b> the next engine\'s first sound, '
                    '<b>SEQ</b> the step (its number large), <b>HOME</b> the tempo.'),
        ('ALGORITHM', 'Selects the track from any page: T1–T4, or T1–T6 with TRACKS 6. MENU: the tabs. A layer held: MAP · KNOBS · STATE.'),
        ('KNOB 1–4', 'The four columns on screen; KNOB 1 picks (step, bar, slot, row). Fast sweeps the whole range, slow fine-tunes. With a layer held: '
                     'the layer\'s.'),
        ('OCT− · OCT+', 'The keyboard\'s octave (both together: back to 0); on DRUM the kit stays put: +1/+2/+3 ratchet x2/x4/x8, −1 SHORT, −2 GHOST, −3 FLAM, each sound its own (grid KNOB 3 HIT). On action pages and dialogs: back / confirm.'),
        ('PLAY', 'Start / stop. GLO + PLAY: restart from the top.'),
        ('REC', 'Arms live recording on the selected track (notes and knob moves, overdub).'),
        ('HOME', 'Tap: HOME (on HOME the next group: LIFE · MACROS · LIVE MIX · TRACKS · TIMELINE · ARRANGE · PARTS). <b>Hold: the MENU.</b> '
                 '+ OCT+: HELP on / off. + PRESETS: the tempo.'),
        ('KEYS', '27 keys play the selected track in its scale; with a layer held they become that layer\'s.'),
    ]
    t = '<table>' + ''.join(f'<tr><td class="n">{e(n)}</td><td>{d}</td></tr>' for n, d in rows) + '</table>'
    pb = [
        ('HOME', 'LIFE (the voices alive, the tracks moving each other)  |  MACROS (M1–M4 over the beings)  |  LIVE MIX (FILTER · SPACE · CLIP · DUCK on the mix)  |  TRACKS (every track a lane: K1 track, LEVEL PAN REV; GLO + black key mute, + white key solo)  |  TIMELINE  |  ARRANGE  |  PARTS (tracks × parts: a head the part, a cell the track)', 'MENU'),
        ('EDIT', 'SOUND: EDIT 1 · EDIT 2 (FORM: STATES · RULES, then TIMBRE · HARMONY · LAYERS · CLOCK)  |  TONE: FILTER · FILTER 2 · TONE  |  VOICES: VOICES · VOICES 2 · VOICES 3  |  AUTO KNOBS (last). DRUM: KIT: KIT · KIT 2 · KIT 3 · KIT 4  |  SOUND: SOUND 1–4  |  LEVELS 1–2  |  TONE: KIT LFO · FILTER · STEREO · VOICES', 'INIT · RECALL · sound mutes'),
        ('SEQ', 'STEP  |  PATTERN: LENGTH · RHYTHM · TRACK  |  EUCLID: EUCLID · MODES · MUTATE  |  PLAYHEADS  |  STRETCH  |  STEP COND: STEP COND · COND 2  |  LOCKS: LOCKS · LYRICS  |  TRACK GEN', 'SEQ EDIT'),
        ('FX', 'TRACK: SENDS · DIST · AUTO PAN  |  BUSES  |  DELAY: DELAY 1–3  |  REVERB 1–2  |  CHORUS  |  SLICER: SLICER · SLICER IN 1–2 · SL PITCH  |  MASTER · TAPE · EQ · BALANCE',
         'PUNCH-IN FX · the lane at the foot'),
        ('GLO', 'MIX: MIXER · BUS SENDS  |  COMP: COMP · COMP 2  |  SETUP: GLOBAL · SYSTEM · PORTS (at power-on GLO opens MIXER)', 'MUTE · SOLO · LEVEL · TAP'),
        ('ENV', 'ENV: ENV · ENV DEST · ENV 2', '—'),
        ('LFO', 'LFO: LFO · LFO 2 · LFO DEST  |  STEP MOD: STEP MOD · STEP MOD 2  |  MATRIX', 'MACROS M1–M4 (stay latched)'),
        ('SCL', 'SCALE  |  CHORD  |  SCENE', 'ROOT by key'),
        ('ARP', 'ARP: ARP · ARP 2', '—'),
        ('SAVE', 'TOOLS (CLEAR PROJECT first)  |  PROJECTS (pick · LOAD · ERASE · SAVE; NAME: K3 SONG / LOOP; where SAVE opens)  |  PART SLOTS  |  USER  |  PRESETS (from outside, USER / PART SLOTS come armed)', 'SONG layer · C5 NAME'),
        ('REC', '(transport)', 'CLEAR · CLICK · held alone: UNDO'),
    ]
    t2 = ('<table class="pages"><tr><th>BUTTON</th><th>GROUPS (A TAP: THE NEXT) · PAGES (SELECT)</th><th>HOLD</th></tr>' +
          ''.join(f'<tr><td class="n">{e(n)}</td><td>{e(p)}</td><td class="dim">{e(h)}</td></tr>' for n, p, h in pb) +
          '</table>')
    b.append('<div class="grid g2">' + card('KNOBS AND TRANSPORT', HEAT[0], t) +
             card('SECTIONS', HEAT[2], t2 + '<p style="margin-top:10px">' + k('BUTTON', cls='v') +
                  ' from elsewhere: the page last shown; inside: the next group. ' + k('SELECT', cls='v') +
                  ' walks every page of the section.</p>') + '</div>')

    b.append(sec('LAYERS · HOLD A BUTTON'))
    fx_w = {'F3': 'REP 1/8', 'G3': 'REP 1/16', 'A3': 'REP 1/32', 'B3': 'REVERSE', 'C4': 'TAPE STOP', 'D4': 'OCT−', 'E4': 'OCT+',
            'F4': '½ TEMPO', 'G4': 'WOBBLE', 'A4': 'DLY 1/16', 'B4': 'STUT 1/8', 'C5': 'STUT 1/16', 'D5': 'ATK+', 'E5': 'ARP',
            'F5': 'RAND', 'G5': 'COMB'}
    fx_b = {'F#3': 'PITCH UP', 'G#3': 'PITCH DN', 'A#3': 'FREEZE', 'C#4': 'REV ALL', 'D#4': 'DLY ALL', 'F#4': 'RING',
            'G#4': 'LOOP 3', 'A#4': 'LIFE MAX',
            'C#5': 'LOOP 5', 'D#5': 'LOOP 7', 'F#5': 'GLITCH'}
    glo_w = {'F3': 'SOLO 1', 'G3': 'SOLO 2', 'A3': 'SOLO 3', 'B3': 'SOLO 4', 'C4': 'SOLO 5', 'D4': 'SOLO 6',
             'E4': 'ALL', 'F4': 'TAP', 'G4': 'UNDO'}
    glo_b = {'F#3': 'M1', 'G#3': 'M2', 'A#3': 'M3', 'C#4': 'M4', 'D#4': 'M5', 'F#4': 'M6', 'G#4': 'KICK',
             'A#4': 'SNR', 'C#5': 'HAT', 'D#5': 'PERC'}
    sv_w = {'F3': 'PLAY A', 'G3': 'PLAY B', 'A3': 'PLAY C', 'B3': 'PLAY D', 'C4': 'STORE A', 'D4': 'STORE B',
            'E4': 'STORE C', 'F4': 'STORE D', 'C5': 'NAME', 'D5': 'LOOP/ SONG', 'E5': 'SONG REC', 'G5': 'SONG'}
    ed_w = {'F3': 'INIT', 'G3': 'RECALL'}
    ed_b = {'F#3': 'BD', 'G#3': 'SD', 'A#3': 'CP', 'C#4': 'CH', 'D#4': 'OH', 'F#4': 'TM', 'G#4': 'RS', 'A#4': 'CB'}
    b.append('<div class="grid g2">')
    b.append(card('FX · PUNCH-IN EFFECTS', HEAT[5], keyboard(fx_w, fx_b) +
                  '<p>A key plays its effect while held (MENU FX LATCH ON: toggles); hold FX and let go untouched: <b>LOCKED</b> '
                  'open, FX again unlocks; OCT- all off. REPEAT, REVERSE, TAPE STOP, GLITCH and the note ones in on the next 1/16, the rest at once. '
                  'F#3 G#3 glide the mix an octave up / down over a bar; A#3 freezes the reverb; C#4 D#4 full wet (only reverb / delay); '
                  'F#4 ring mod on the root; A#4 <b>LIFE MAX</b> (LIFE at 100 % while held); G4 <b>WOBBLE</b> (a low-pass every 1/8), '
                  'A4 <b>DLY 1/16</b> (echoes building, dying out when let go), G5 <b>COMB</b> (resonant at the root). G#4 C#5 D#5 loop the last 3 / 5 / 7 steps; '
                  'F#5 <b>GLITCH</b>: ratchets, rolls, reverse, octaves, dropouts, crush and tape-stop slivers on the 1/16 grid, a 4-bar phrase. With REC armed and playing the note ones record into the section\'s lane, drawn along the screen\'s foot '
                  'while FX is held; REC + FX clears it. <b>FX + PRESETS</b> right: the knobs are the lane\'s (LEN RES - CLEAR), left: the FX KNOBS.</p>'
                  '<h4>FX KNOBS</h4>' + knobs('FILTER', 'CRUSH', 'THROW', 'DEPTH')))
    b.append(card('GLO · MIX', HEAT[1], keyboard(glo_w, glo_b) +
                  '<p>Black 1–6 mute T1–T6 (latched), 7–10 the DRUM-X groups. White: solo while held, E4 unmutes all, '
                  'F4 tap tempo, G4 <b>UNDO</b> the last big change (again: redo; V10.7: also REC held alone and let go). SELECT: the tempo. PLAY: restart.</p><h4>KNOBS</h4>' +
                  knobs('LEVEL T1', 'LEVEL T2', 'LEVEL T3', 'LEVEL T4') +
                  '<p class="dim" style="margin-top:4px">T5 or T6 selected: the knobs are T3–T6.</p>'))
    b.append(card('SAVE · SONG', HEAT[6], keyboard(sv_w, {}) +
                  '<p>PLAY A–D on the next bar (several in one hold: a quick chain), STORE the part into A–D. '
                  'OCT+ stores the playing part, OCT− recalls it. C5 renames (USER, PART SLOTS, PROJECTS). On the SONG page KNOB 4 stores a scene.</p>'
                  '<h4>KNOBS</h4>' + knobs('SONG 1–8', '-', '-', '-')))
    b.append(card('EDIT · SOUND', HEAT[3], keyboard(ed_w, ed_b) +
                  '<p>INIT: the factory sound (DRUM: the kit too). RECALL: the sound stored in the section. On a DRUM '
                  'track black 1–8 mute each DRUM-X sound.</p><h4>KNOBS</h4>' + knobs('EDIT 1', 'EDIT 2', 'EDIT 3', 'EDIT 4')))
    b.append('</div>')
    small = [
        ('LFO · MACROS', HEAT[2], 'Knobs M1–M4; they stay latched when let go (LFO again: off). F3 rolls new routes, '
                                  'G3 clears them (only tracks that sound). LFO + SELECT: the track\'s LFO diced.', ('M1', 'M2', 'M3', 'M4')),
        ('SCL · SCALE', HEAT[0], 'Any key sets the ROOT. ROOT and SCALE are every melodic track\'s (and RESO\'s).',
         ('ROOT', 'SCL', 'OFS', 'PIT')),
        ('SEQ · TOOLS', HEAT[4], 'On the SEQ pages: F3 CLEAR · G3 REVERSE · A3 B3 SHIFT · F4 CLR AUTO (the automation) · G5 CLR STEP (LOCKS: the record). DRUM: G4 CLR · A4 REV · B4 FILL the lane (black 1–8 pick it).',
         ('LEN', 'DIV', 'SWING', 'GATE')),
        ('REC · RECORD', '#ef4444', 'F3 CLEAR the track (at once; GLO + G4 undoes it), G3 the metronome CLICK.', ('CLICK', '-', '-', '-')),
    ]
    b.append('<div class="grid g4" style="margin-top:22px">' + ''.join(
        card(t, c, f'<p>{e(d)}</p><h4>KNOBS</h4>' + knobs(*kn)) for t, c, d, kn in small) + '</div>')

    b.append(sec('COMBOS'))
    combos = [
        (k('HOME', cls='v') + ' + ' + k('SELECT', cls='v'), 'ALIEN WRITE: the radio into the tracks (SHIFT + KEEP on an ALIEN part too).'),
        (k('EDIT · SEQ · LFO · FX', cls='v') + ' + ' + k('SELECT', cls='v'), 'Their dice: sound · sequence · LFO · effects (KEEP? OK / CANCEL).'),
        (k('ENV · SCL · ARP · SAVE', cls='v') + ' + ' + k('SELECT', cls='v'), 'Into that section and along its chain.'),
        (k('SEQ') + ' + ' + k('G5'), 'CLR STEP: the cursor step and its locks (LOCKS: deletes the record).'),
        (k('SAVE') + ' + ' + k('C5'), 'NAME: rename the slot, the section, the project.'),
        (k('REC') + ' + ' + k('FX') + k('EDIT') + k('ENV') + k('LFO') + k('SCL') + k('ARP') + k('GLO'),
         'Clear that part\'s automation on the selected track (FX: the punch-in lane too).'),
        (k('SEQ') + ' + ' + k('REC'), 'CLEAR ALL SEQUENCES? (OCT+ confirms).'),
        (k('SAVE') + ' + ' + k('OCT+') + ' / ' + k('OCT−'), 'Store / recall the playing section.'),
        (k('GLO') + ' + ' + k('PLAY'), 'Restart from the top.'),
        (k('GLO') + ' + ' + k('SELECT'), 'Tempo (from any page).'),
        (k('STEP HELD', cls='a') + ' + ' + k('KNOB'), 'A parameter lock on that step (roll, grid).'),
        (k('HOME', cls='a') + ' held', 'MENU, four tabs DISPLAY · CONTROL · AUDIO · SYSTEM (ALGORITHM the tab, PRESETS the row, OCT−/+ the value; '
         'each knob its card): skins (AIR · COLORS), SCOPE, the seven palettes (JIANT SELVA CONTRAST BRASA ABISAL HUESO NEON), knob accel, FX latch, hold time, USB level; '
         'SYSTEM › USB: AUDIO · STEREO · STEMS · IN+OUT · STEMS+IN · <b>HOST</b> (a USB-MIDI keyboard or a USB audio interface, '
         'on a powered hub; never saved); SYSTEM › BLUETOOTH: OFF · ON (MIDI, app JIANT FM-1) · AIR (PROX and SWARM from the devices around), '
         'OCT+ the PROX page (FAR / NEAR from 2.5 s, HOLD STILL). CONTROL › <b>VELOCITY</b> · VEL MIN · <b>AFTERTOUCH</b> · VEL LEARN '
         '(V10.6z7, F3..C5); AUDIO › <b>OCT BEND</b> (a note held + OCT− vibrato, OCT+ bend).'),
    ]
    t3 = '<table>' + ''.join(f'<tr><td style="white-space:nowrap;width:1%;padding-right:18px">{a}</td><td>{d}</td></tr>'
                             for a, d in combos) + '</table>'
    b.append(card('BUTTONS TOGETHER', HEAT[7], t3))

    b.append(sec('EVERY PAGE · KNOB 1 – 4'))
    fams = [
        ('ENV', HEAT[0], [('ENV', 'ATK DEC SUS REL'), ('ENV DEST', 'FILTER PITCH SHAPE LOOP'), ('ENV 2', 'ATK DEC SUS REL'),
                          ('ENV 2 →', 'a second ADSR: MOD SRC ENV2, any DEST (V10.22)')]),
        ('LFO', HEAT[1], [('LFO', 'RATE WAVE MODE FADE'), ('LFO 2', 'PHASE - - -'), ('LFO DEST', 'PITCH FILTER SHAPE AMP'), ('MATRIX', 'SLOT SRC DEST AMT'),
                          ('PROX (BT)', 'SRC PROX: the phone\'s distance (AIR: a hand, no phone) · MENU › SYSTEM › BLUETOOTH, OCT+: OCT− FAR, OCT+ NEAR; K1 MIN, K2 MAX, K3 SPD (V10.61)'),
                          ('FOLLOW', 'SRC FOLLOW: the audio input\'s envelope (EXT, V10.54), any track, any DEST'),
                          ('STEP MOD', 'STEP LEVEL LEN SLEW'), ('STEP MOD 2', 'DIV - - -')]),
        ('FX', HEAT[5], [('SENDS', 'DIST CHORUS DLY REV'), ('BUSES', 'DLY REV CHO SLC'), ('DIST', 'TYPE TONE NOISE -'), ('AUTO PAN', 'DEPTH RATE SYNC WAVE'), ('SLICER', 'MODE PAT RATE DEPTH'),
                         ('SLICER IN', 'T1 T2 T3 T4'), ('SLICER IN2', 'T5 T6 FX -'), ('SL PITCH', 'STEP PITCH LEN QUANT'),
                         ('DELAY', 'TIME FEEDBK TONE MIX'), ('DELAY 2', 'WIDE PITCH SPRAY MOD'), ('DELAY 3', ['TYPE', 'PING', 'DRIVE', 'R TIME']),
                         ('REVERB', 'TYPE SIZE DAMP PRE/AIR'), ('REVERB 2', 'MOD RATE FILT WIDE'), ('GATE', 'REV DLY - -'),
                         ('CHORUS', 'RATE DEPTH STEREO -'), ('FX + PRESETS', 'LEN RES REC CLEAR (the punch-in lane, FX held)'), ('MASTER', 'CLIP PUNCH DUCK REL'), ('TAPE', 'TAPE WOW - -'),
                         ('EQ', ['LOW', 'LO MID', 'HI MID', 'HIGH']), ('BALANCE', 'AMOUNT - - -')]),
        ('EDIT', HEAT[3], [('EDIT 1', 'E1 E2 E3 E4'), ('EDIT 2', 'E5 E6 E7 E8'), ('EXT', 'SOURCE GAIN GATE MODE'), ('SHAPE', 'WIDTH RING BITS RATE'), ('SWARM', 'SIDE RATE MOVE TONE'), ('SWARM 2', 'SIDE NOISE MOD NOW'),
                           ('MORPH', 'MORPH DRIFT - -'), ('ROTOR', 'DEPTH DUST - -'),
                           ('WORDS', 'LANG LYRIC CONS (OCT+ TYPE)'), ('RETRIG', 'RTRG - - -'), ('OPERATOR', 'OP COARSE FINE OUTPUT'),
                           ('OP ENV', 'OP STAGE RATE LEVEL'), ('OPERATOR 2', 'OP MODE DETUNE KEY VEL'), ('FILTER', 'TYPE CUT RES DRIVE'),
                           ('VOICES', 'POLY GLIDE GL MODE PRIO'), ('VOICES 2', 'ALLOC UNISON VEL IMAGE'), ('VOICES 3', 'CRUSH LIFE - -'), ('AUTO KNOBS', 'KNOB VALUE SRC AMT'), ('KIT 3', 'BP FEEDBK HANDS -'), ('KIT 4', 'KEY MAP - - -'),
                           ('KIT LFO', 'RATE DEPTH SHAPE RAND'), ('LEVELS', 'KICK SNARE CLAP HATCL'),
                           ('LEVELS 2', 'HATOP TOM RIM BELL'), ('SOUND', 'SOUND SIDE PITCH PMOD'),
                           ('SOUND 2', 'SOUND DECAY NOISE COLOR'), ('SOUND 3', 'SOUND MODE PM.TYPE DRIVE'),
                           ('SOUND 4', 'SOUND LAYER FEEDBK SEND'), ('STEREO', 'IMAGE - - - (DRUM-X; a synth: VOICES 2 IMAGE, in POLY)')]),
        ('SCL · ARP', HEAT[2], [('SCALE', 'ROOT SCALE KEY SNAP TRANSP'), ('CHORD', 'CHORD VOICING STRUM -'), ('SCENE', 'ON TRACK ROLE CHORD'), ('ARP', 'MODE RATE OCT GATE'),
                                ('ARP 2', 'ARP SWG PROB HOLD ORDER')]),
        ('SEQ', HEAT[4], [('LENGTH', 'LEN DIV SWING GATE'), ('RHYTHM', 'SPAN FIT - -'), ('STRETCH', 'x/÷ REPEAT NUDGE ROTATE'), ('NUDGE', 'OCT− blue: the whole sequence by steps · OCT+ red: the cursor step in 64ths (MICRO)'), ('PLAYHEADS', 'HEAD RATE DIR INTVL'),
                          ('TRACK', 'PITCH CHANCE HUMAN REC Q'), ('EUCLID', 'HITS STEPS ROTATE VARY'), ('EUCLID · DRUM', 'HITS STEPS ROTATE LANE'), ('EUCLID · DRUM ALL', 'DENSITY STEPS ROTATE LANE'),
                          ('MODES', 'MOTION HARMONY OCTAVE SLIDE'), ('MODES · DRUM', 'ACCENT GHOST RATCHET VARY'), ('MUTATE', 'EVERY AMOUNT MODE WHAT'),
                          ('STEP', 'STEP NOTE TIME VEL'), ('STEP · DRUM', 'STEP LANE HIT ACC'), 
                          ('LOCKS · TOP', 'ALL PLAY LOCK REC · OCT+ CLEAR ALL'), ('LOCKS', 'ROW STEP PARAM VALUE · LOCK / REC'),
                          ('STEP COND', 'STEP TYPE VAL EVERY'), ('COND 2', 'STEP TYPE VAL EVERY')]),
        ('HOME · GLO · SAVE', HEAT[6], [('LIFE', 'LIFE FILTER PITCH FX · LIFE 0: still'), ('MACROS', 'M1 M2 M3 M4 · BPM large · HOME+SELECT dice'), ('TRACKS', 'TRACK LEVEL PAN REV'), ('LIVE MIX', 'FILTER SPACE CLIP DUCK'),
                                 ('KEYS', 'RATE LOOP DENS DJ FILT (the keys: live modifiers)'), ('RAILS', 'TARGET RATE LOOP DENS'),
                                 ('MIXER', 'LEVEL PAN MUTE G.SWING'), ('GLOBAL', 'BPM G.SWING CLOCK TUNE'), ('COMP', 'ACTION LENGTH COND VALUE'), ('COMP 2', 'the global lane: its TRACKS, MONO / POLY'),
                                 ('SYSTEM', 'TRACKS LOAD ROUTE CPU'), ('PORTS', ['USB', 'TRS IN', 'BT', '-']), ('PRESETS', 'TRACK ENG SOURCE TYPE · OCT+ load, OCT- close, REC fav'),
                                 ('USER', 'SLOT LOAD ERASE SAVE'), ('PROJECTS', 'PROJECT LOAD ERASE SAVE'), ('PART SLOTS', 'PART LOAD ERASE SAVE'), ('ARRANGE', 'ROW PART BARS SCENE (OCT+ adds a row, OCT− deletes the one picked)'), ('TIMELINE', 'ROW PART BARS VAR · T1–T6: FROM'), ('PARTS', 'TRACK PART ROW LOOP/SONG · OCT+ go, OCT− song / stop'),
                                 ('TOOLS', 'K1 TARGET (PROJECT TRACK SOUND SONG SYSTEM) · K2 the action · hold OCT+ a second; CLEAR PROJECT (SAVE\'s first page): OCT+ asks, the saved copy kept')]),
    ]

    def ptable(rows):
        out = '<table class="pages">'
        for p, ks in rows:
            parts = ks if isinstance(ks, list) else ks.split(' ')   # (a list: a label with a space, R TIME)
            if len(parts) == 4:
                cells = knobs(*parts)
            else:
                cells = f'<span class="dim">{e(ks if isinstance(ks, str) else " ".join(ks))}</span>'
            out += f'<tr><td class="p">{e(p)}</td><td>{cells}</td></tr>'
        return out + '</table>'
    cards = {n: card(n, c, ptable(r)) for n, c, r in fams}
    b.append('<div class="grid g3"><div class="col">' + cards['ENV'] + cards['LFO'] + cards['SCL · ARP'] + '</div>' +
             cards['FX'] + cards['EDIT'] + '</div>')
    b.append('<div class="grid g2" style="margin-top:22px">' + cards['SEQ'] + cards['HOME · GLO · SAVE'] + '</div>')
    page('CONTROLS', 'every button, knob, layer, combo and page', ''.join(b), 'controls.html')


# ------------------------------------------------------------------------------------------- 2. SOUND & FX ---
def sound():
    b = []
    b.append(sec('ENGINES · EDIT 1 / EDIT 2'))
    eng = [   # (JIANT BYTE v0.14: the four engines, as src/engines.c ENGINE_ORDER shows them)
        ('FORM', HEAT[4], 'STATE A · STATE B · MORPH · COLOR', 'GROOVE · DENSITY · SEED · EVOLVE',
         'A part that plays itself: melody, bass, chords and drums from formulas. <b>36 states</b> (01 SCORE … 22 NESTED EQ, '
         '23 STRUM 332 … 36 ACID); <b>MORPH composes</b>: between A and B each step takes its melody, each section its '
         'progression, from one or the other. <b>TIMBRE</b>: STYLE (AUTO, BYTE FLOAT FUNC HYBRID, <b>WOBBLE REESE GROWL RING '
         'SCREECH ACID</b>: a character bass) · DRIVE · TONE · WOBBLE (1/2 … 1/16, STEPS, JUMPS, BAR). <b>HARMONY</b>: HARMONY '
         '(AUTO CLASSIC DEGREES FAMILY PEDAL BITS: chords in the scale\'s degrees) · PROGRESS (AXIS II-V-I VAMP DESCEND FOURTHS '
         'EPIC POP CIRCLE) · CHORD · VOICING (CLOSE LEAD OPEN +BASS DROP QUARTAL NEAR WIDE). <b>LAYERS</b>: DRUMS DETUNE OCTAVE '
         'LEVEL. <b>CLOCK</b>: RUN (NOTE / SONG) RATE CYCLE SWING. Key and scale: SCL\'s, the song\'s. <b>SELECT</b> dices all of '
         'FORM, SEQ + SELECT its composition.'),
        ('DRUM-X', '#ff7a00', 'MORPH · TUNE · TONE · DECAY', 'NOISE · MOD ENV · FOLD · DRIVE',
         '8 sounds BD SD CP CH OH TM RS CB, sides A / B: <b>MORPH</b> morphs the kit; each lane a drum voice or a formula. The kit '
         'first: <b>KIT 3</b> BP FEEDBK, <b>KIT LFO</b> RATE DEPTH SHAPE RAND. Then a sound (KNOB 1 the sound): SIDE PITCH PMOD · '
         'DECAY NOISE COLOR · MODE PM.TYPE DRIVE · <b>LAYER</b> FEEDBK <b>SEND</b>. LEVELS and <b>STEREO</b> IMAGE.'),
        ('WAVE', HEAT[1], 'A · POS · WARP · AMT', 'B · MIX · DETUNE · SUB',
         'A parametric wavetable of formulas: two formulas A and B, <b>POS</b> sweeps them, <b>WARP</b> bends the phase (sync, '
         'mirror, quantise, FM) by AMT; three detuned voices (DETUNE) and a SUB.'),
        ('MATH', HEAT[0], 'CHIP · WAVE · ALGO · VAR', 'MOTION · GRIT · BEND · LOOP',
         'Formulas as voices. <b>BYTE</b> (48 bytebeats), <b>FLOAT</b> (48 floatbeats: GRIT is FBK), <b>USER</b> (your own text, '
         'or one SEED invents), <b>FUNC</b> (SONG / BEAT: the formula is the arrangement). <b>CAOS</b> folds, jumps and feeds '
         'the time back; <b>TIME</b> (EDIT › TIME, with RTRG and CAOS) <b>LOCK</b> (the rhythm C4\'s on every key) · KEY · SYNC · FIJO; MOTION a note value of the tempo.'),
        ('HIVE', HEAT[5], 'MATERIAL · DECAY · BRIGHT · STIFF', 'SOURCE · FORMULA · GRAIN · LENGTH',
         'A body something BYTE strikes or blows (v1.4.4). <b>MATERIAL</b>: BAR BELL SKIN PLATE GLASS WOOD, <b>BYTES</b> (the '
         'formula\'s bytes its modes), <b>STRNG</b> (the strings of before). <b>SOURCE</b>: MATH (a formula), <b>TRACK</b> (the '
         'other parts: the song plays it; LISTEN, LEVEL), PAD (the kit\'s). <b>LENGTH</b> past 96 <b>BLOW</b>. <b>TOUCH</b>: '
         'PLACE · SPREAD · BITE · VAR (STRNG: TUNE). HOME: MATERIAL DECAY BRIGHT PLACE.'),
    ]
    ORDER = ['FORM', 'DRUM-X', 'WAVE', 'MATH', 'HIVE']   # (src/engines.c ENGINE_ORDER: PRESETS, KNOB 2 ENG)
    eng.sort(key=lambda r: ORDER.index(r[0]))
    t = '<table><tr><th>ENGINE</th><th>EDIT 1</th><th>EDIT 2</th><th>WHAT TO KNOW</th></tr>'
    for n, c, e1, e2, d in eng:
        t += (f'<tr><td class="n" style="--c:{c}">{e(n)}</td><td style="width:22%">{knobs(*e1.split(" · "))}</td>'
              f'<td style="width:22%">{knobs(*e2.split(" · "))}</td><td>{d}</td></tr>')
    t += '</table>'
    b.append(card('ENGINES', HEAT[7], t))
    b.append('<div class="grid g3" style="margin-top:22px">')
    b.append(card('FILTER · EVERY ENGINE', HEAT[3], knobs('TYPE', 'CUT', 'RES', 'DRV') +
                  '<p style="margin-top:8px"><b>LP · HP · BP · COMB · COMB- · LP24</b> (LP24: four poles; DRV takes it from clean to a growl and a scream). COMB rings tuned to the note (COMB-: hollow, odd harmonics): CUT moves it '
                  '±32 st, RES how much it rings. MATH: per voice; the others: on the track, following '
                  'LFO / ENV DEST FLT (DRV drives the track into the filter; DRUM-X: the track\'s DIST).</p>'
                  + knobs('NOISE', 'RATE', 'MODE', 'DEST') +
                  '<p style="margin-top:8px"><b>FILTER 2</b>: a modulator, NOISE its depth (±3.5 oct on CUT, ±1 oct on pitch); MODE '
                  '<b>SOFT · STEP</b> random, gliding or held (RATE 0.4 .. 320 Hz), <b>METAL</b> audio-rate at a RATIO of the note '
                  '(x0.5 .. x4: on pitch, FM), <b>BREAK</b> in time (DIV 1/8 .. 1/32), <b>DUST</b> spikes (RATE: density); <b>DEST</b> '
                  'FILT · F75 · MIX · P75 · PITCH. <b>FILTER 3</b>: KEY tracking 0 .. 100 %. '
                  'MOD source <b>F.NOISE</b>: the raw modulator. LP24 with DRV: level kept, RES top sings.</p>'))
    b.append(card('VOICE · PLAYING', HEAT[2], knobs('VCE', 'GLD', 'GLMOD', 'PRIO') +
                  '<p style="margin-top:8px">POLY · MONO · LEG · UNI · DRONE (held after the key, the next note glides; '
                  'its key again lets it go, its keys lit); glide and its mode; LAST / LOW / HIGH priority. '
                  '<b>8 voices</b> shared by the six tracks (MONO and LEGATO keep their note). <b>EDIT › VOICES 2 IMAGE</b> (V10.49; was its STEREO page): '
                  'in POLY each voice its own place across the stereo field, drawn on the page (V10.52).</p>'))
    b.append(card('DICE', HEAT[5], '<p><b>EDIT + SELECT</b>: a random factory preset of the engine, every '
                  'parameter moved up to a quarter of its range. <b>FORM</b>: its own dice, all of it coherent (states, timbre, harmony, rules, clock); SEQ + SELECT its composition alone. DRUM-X: both sides of every sound around the factory '
                  'kit. Heard at once: OCT+ OK keeps it, OCT- CANCEL brings the sound back. SEQ / LFO / FX + SELECT: the sequence, the LFO, the effects, the same way. HOME + SELECT (or SHIFT + KEEP on an ALIEN part): <b>ALIEN WRITE</b>, what the radio plays written into the other tracks: SCOPE (SONG: sections A–D and rows, a draft; LOOP: the section now) · ROLES (3–5) · INTO (FREE, ALL) · SOUND (ALIEN: each style its own sounds, else the station timbre; GEN). OCT+ writes, OCT- cancels. GLO + G4 undoes.</p>'))
    b.append('</div>')

    b.append(sec('MODULATION'))
    b.append('<div class="grid g3">')
    b.append(card('ENV · LFO', HEAT[0],
                  '<h4>ENV</h4>' + knobs('ATK', 'DEC', 'SUS', 'REL') + '<h4>ENV DEST</h4>' + knobs('FLT', 'PIT', 'SHP', 'LOOP') +
                  '<p style="margin-top:6px">LOOP: held, the envelope cycles from the sustain: an ADSR-shaped LFO. '
                  '<b>ENV 2</b> (V10.22): a second ADSR, MOD SRC ENV2 on any destination.</p>'
                  '<h4>LFO</h4>' + knobs('RATE', 'WAVE', 'MODE', 'FADE') + '<p class="dim">SIN TRI SAW SQR S&amp;H '
                  '<b style="color:#f4f1ea">DRIFT</b> (V10.36: a smooth random wander; at 4BAR–16BAR pads breathe) · '
                  'RATE up to 16BAR · MODE TRIG / FREE · LFO 2: PHASE</p>'
                  '<h4>LFO DEST</h4>' + knobs('PIT', 'FLT', 'SHP', 'AMP')))
    b.append(card('MOD MATRIX · 4 SLOTS A TRACK', HEAT[2],
                  knobs('SLOT', 'SRC', 'DST', 'AMT') +
                  '<h4>SOURCES</h4><p>' + k('LFO', 'ENV', 'VEL', 'KEY', 'RAND', 'MODW', 'AT', 'EXPR', 'M1', 'M2', 'M3', 'M4',
                                             'STEP', 'NOISE', 'PROX', 'ENV2', 'FOLLOW', 'OCT+', 'OCT-') + '</p>'
                  '<h4>DESTINATIONS</h4><p>' + k('PITCH', 'CUT', 'SHP', 'AMP', 'PAN', 'DIST', 'CHO', 'DLY', 'REV', 'RATE',
                                                  'VIB', 'E1…E8', 'CLIP', 'PNCH', 'D.TIM', 'D.FB', 'D.TON', 'D.MIX', 'R.SIZ', 'R.DMP', 'C.RAT', 'C.DEP', 'F.CUT', 'LEVEL', 'LIFE') + '</p>'
                  '<h4>FORM\'S OWN (A FORM TRACK)</h4><p>' + k('STYLE', 'DRIVE', 'TONE', 'WOBBLE', 'HARMONY', 'PROGRESS', 'OCTAVE', 'CHORD',
                                                  'VOICING', 'DRUMS', 'DETUNE', 'SWING', 'RATE', 'CYCLE') + '</p>'
                  '<p style="margin-top:6px">E1…E8: the engine\'s own EDIT knobs. CLIP / PNCH: the master. D. R. C.: the DELAY, REVERB and CHORUS buses (a STEP source on D.TIM sequences the delay time). '
                  '<b>PROX</b>: how close the Bluetooth phone is (or AIR: a hand); MENU › SYSTEM › BLUETOOTH, OCT+: FAR / NEAR, MIN MAX SPD. '
                  '<b>FOLLOW</b>: the audio input\'s envelope (an input opens a filter, ducks a pad). '
                  '<b>OCT+ / OCT-</b>: the expression keys (a note held + OCT): routed, they sweep / wobble the DEST instead of the pitch. '
                  '<b>LIFE</b> / <b>BEING</b>: the track\'s breath, its being\'s swim (HOME › LIFE); <b>T1–T6 ENV</b>: a track\'s level; DEST <b>LIFE</b>: how much it lives.</p>'))
    b.append(card('STEP MOD · MACROS', HEAT[1],
                  '<h4>STEP MOD · A CV SEQUENCER PER TRACK</h4>' + knobs('STEP', 'LVL', 'LEN', 'SLEW') +
                  '<p style="margin-top:6px">16 levels, DIV on STEP MOD 2, in time with the transport. Use it from MATRIX, '
                  'SRC STEP.</p><h4>MACROS M1–M4</h4><p>Hold LFO: the knobs are M1–M4, latched until LFO again. Each '
                  'session starts with 2 random routes a track; F3 rolls new ones, G3 clears. By hand: MOD, '
                  'SRC M1…M4. Saved with the project.</p>'))
    b.append('</div>')
    b.append('<div class="grid g3" style="margin-top:22px">')
    b.append(card('SEQUENCER', HEAT[4],
                  '<p>64 steps a track, up to 4 notes a step, piano roll and drum grid. One chain (V10.6): STEP (the roll / grid, K1 all 64 steps) · LENGTH · TRACK · EUCLID · MODES · MUTATE · PLAYHEADS · STRETCH · COMP · COMP 2 · LOCKS; SELECT walks, SEQ jumps to the next group, PRESETS loads a pattern. <b>Hold a step + turn a knob</b>: '
                  'a parameter lock. STEP K4 <b>VEL</b> (V10.8): 1–127, then ACC, SLD, A+S. Step recording: hold a chord + KNOB 1 its length; + ARP: arpeggiated (K1 rate, K2 order, K3 oct). COMP / COMP 2: two components a step, each ACTION · LENGTH · CONDITION · VALUE: ARP, SEQ, OCT+, OCT−, RATCH, STUT, MUTE, TRANS, RAND, LOCK, <b>RAMP</b> (V10.6v, JUMP\'s place: the step\'s lock glides there over 1–32 steps or 1–16 bars, LIN EXP LOG S STEPS ZIGZAG), SOUND (a kit\'s SHORT / GHOST / FLAM), BEND, SHIFT, CHORD, <b>TRIG</b> (MUTE the other way: plays only when its CONDITION holds, TRIG 4:4 the 4th pass); CONDITION ALWAYS, 25 / 50 / 75 %, 1ST, FILL, PRE, NEI (and their !), N:M, ELSE (C2: MONO). REC keeps lengths, legato (SLIDE) and velocity; GATE 100 % for new tracks (V10.6z4). TRACK: PITCH, CHANCE thins the whole track, HUMAN one amount (velocity, timing, gate, decay / release), REC Q. STRETCH / REPEAT act as the knob turns; ROTATE reads the sequence from another step; NUDGE in red (OCT+) moves the cursor step off the grid in 64ths (REC Q 0 % records where you played, to the 64th). <b>EUCLID</b> (V10.6; V10.16 VARY in four turns A A\' A\'\' B, and <b>MUTATE</b>: EVERY 1–16 bars, AMOUNT, ORBIT / DRIFT / PULSE, GROOVE / RHYTHM / FEEL / ALL, OCT+ now, OCT− the anchor): HITS, STEPS 2–64, ROTATE write the track\'s pattern live; K4 LANE (DRUM-X: each sound its own; V10.7 <b>ALL</b>, the default: K1 DENSITY 1–8 writes a whole kit, a lane picked writes only that lane) or VARY; MODES adds ACCENT GHOST RATCHET VARY (DRUM-X) or MOTION HARMONY OCTAVE SLIDE; notes in the track\'s SCL, else the key the other tracks fit (FROM Tn), else NEW KEY; OCT+ a new variation, OCT− the one before. REC + knobs while playing: '
                  'automation (64 records a section; LOCKS plays, clears and edits them, each a LOCK or a REC). EUCLID starts at 0 and '
                  'transforms the track\'s own sequence, giving it back as it was at rest (V10.28–V10.31). STRETCH › NUDGE: OCT− the '
                  'whole sequence by steps, OCT+ the cursor step in 64ths (V10.25). Longer than 16 steps, the roll follows the playhead (V10.47).</p>'
                  '<h4>LENGTH · TRACK</h4>' + knobs('LEN', 'DIV', 'SWG', 'GATE') + knobs('PIT', 'CHN', 'HUM', 'RECQ')))
    b.append(card('SCALE · ARP', HEAT[0],
                  '<p><b>ROOT and SCALE</b> are every melodic track\'s: CHR MAJ MIN DOR MIX PEN MPEN HARM PHRY LYD LOC MEL '
                  'BLUES WHOLE DIMHW DIMWH. KEY SNAP snaps keys or the sequence, <b>TRANSP</b> (SCALE KNOB 4) moves '
                  'every sequence along the scale. <b>CHORD</b>: a key plays a chord (TRIAD 7TH ADD9 SUS2 SUS4 in key, '
                  'MAJ MIN 7 MAJ7 MIN7 POWER), VOICING LEAD leads each to the next, STRUM as a harp. <b>SCENE</b> (V10.24): each track a '
                  'role (KEEP CHORD ARP BASS LEAD DRUM; BASS / LEAD a PATTERN, DRUM a STYLE or GEN) and one key plays them all; OCT+ dices the roles, REC records each.</p><h4>ARP MODES</h4><p class="dim">OFF UP DN UPDN RND ORD REPEAT DNUP '
                  'UP+8 CONV DIVG PINKY THUMB WALK CHORD <b style="color:#f4f1ea">TRNS</b> (the keys transpose the '
                  'sequence)</p>'))
    b.append(card('SONGS', HEAT[6],
                  '<p><b>6 projects × 4 sections (A–D)</b> (V10.6p; 8 before), a song of up to 16 rows by bars (HOME › ARRANGE, OCT+ adds a row, OCT− deletes one, PLAY plays; END: STOP, x2–x8, LOOP), SLOOP style. '
                  '<b>TIMELINE</b> (V10.6o; on HOME since V10.7.32, after MACROS): the song as blocks, the row picked opened by track: K1 row K2 part K3 bars K4 the track\'s <b>VAR</b> (MUTE THIN FILL HALF REV SHIFT OCT± VAR 1–4), F3–D4 mutes, F4–B4 <b>FROM</b> A–D, PLAY loops the row. <b>PARTS</b> (CLIPS\' grid, V10.7.32): 6 tracks × 4 parts; a part\'s head: OCT+ loops it, OCT− the song; a cell: OCT+ on the next bar, OCT− the track stops; REC writes the rows. A sound changed while the song plays stays (V10.6z8; EDIT › RECALL). '
                  'Each row can hold a <b>scene</b>: mutes, DRUM-X group mutes, macros and MIDI punch-ins. SAVE held '
                  'plays sections live on the next bar, stores them, records the song (SONG REC). Each section keeps its '
                  'sounds, steps, motion, kit and its SLICER.</p>'))
    b.append('</div>')

    b.append(sec('EFFECTS'))
    b.append('<div class="grid g3">')
    b.append(card('PER TRACK', HEAT[5], '<h4>FX · SENDS</h4>' + knobs('DST', 'CHO', 'DLY', 'REV') +
                  '<h4>DIST</h4>' + knobs('DST', 'TYPE', 'TONE', 'NOISE') +
                  '<p style="margin-top:6px">SOFT · HARD · FOLD · RECT · AMP. <b>CRUSH</b> (bits, rate): EDIT › VOICES 3, the track\'s, DIST on or off.</p>'
                  '<h4>AUTO PAN</h4>' + knobs('DEPTH', 'RATE', 'SYNC', 'WAVE') +
                  '<p style="margin-top:6px">The track\'s pan swung L–R around its PAN. SYNC <b>BEAT</b>: RATE 4 BARS … 1/32, '
                  'in time with the bar; <b>FREE</b>: in Hz. SIN · TRI · SAW · SQR · S&amp;H, never a click.</p>'))
    b.append(card('SLICER · ONE ON A BUS', HEAT[3], knobs('SLCR', 'PAT', 'RATE', 'DEPTH') +
                  '<p style="margin-top:6px">OFF · GATE · STUT, 16 patterns, 1/8 … 32T. <b>SLICER IN</b>: T1–T6 and '
                  '<b>FX</b> (the delay / reverb / chorus returns) ON / OFF: everything on = the whole mix chopped after '
                  'the effects. <b>SL PITCH</b>: the repeats\' 16-step pitch (±24 st, tape style, QNT SCL to the scale).</p>'))
    b.append(card('DELAY · CHORUS', HEAT[1], '<h4>DLY</h4>' + knobs('TIME', 'FDBK', 'TONE', 'MIX') +
                  '<h4>DLY 2</h4>' + knobs('WIDE', 'PITCH', 'SPRY', 'MOD') + '<h4>DLY 3</h4>' + knobs('TYPE', 'PING', 'DRIVE', 'R TIME') +
                  '<p style="margin-top:6px">Synced (4BAR … 1/32; V10.8 dotted 1/4D 1/8D 1/16D) or free (5 ms – 2.95 s; past 0.74 s darker); PITCH / SPRY: a grain delay. '
                  'TYPE ANALOG / DIGITAL, PING-PONG, DRIVE the loop. <b>R TIME</b> (V10.49): the right echo\'s time as a ratio of TIME '
                  '(=L, x1/2, x2/3, x3/4, x4/3, x3/2, x2: 1/8 with x3/2 is 3/16); not with PING or the grains.</p>'
                  '<h4>CHORUS</h4>' + knobs('RATE', 'DEPTH', 'STER', '-') +
                  '<p style="margin-top:6px">STER: 0 as always, down to mono, up to twice as wide.</p>'))
    b.append('</div>')
    rv = [
        ('ROOM', 'Classic room', 'decay', 'darkens', 'chorus on the tail', 'its speed', 'stereo'),
        ('SPRING', 'Amp spring tank', 'length · decay', 'darkens', 'wobble', 'wobble speed', 'stereo'),
        ('SHIMR', 'Up an octave on every pass; <b>PRE → AIR</b> (±24 st: down darker and lower, up airier and higher)', 'decay', 'darkens', 'how much shimmer', '—', '—'),
        ('RESO', '4 strings tuned to the scale; <b>PRE → PITCH</b> (0–14 steps up), <b>DAMP → FOLW</b> (OFF / T1–T6: the '
                 'chord follows that track\'s notes)', 'how long they ring', 'FOLW', 'past half: the chord opens', '—', '—'),
        ('CLOUD', 'Granular wash; SIZE max <b>freezes</b> it; <b>PRE → AIR</b> (±24 st: the cloud down / up, darker / airier)', 'decay · freeze', 'darkens', 'grains pitched + chorus',
         'grain density', 'grain spread'),
    ]
    t = ('<table><tr><th>TYPE</th><th>WHAT IT IS</th><th>SIZE</th><th>DAMP</th><th>MOD</th><th>RATE</th><th>WIDE</th></tr>' +
         ''.join(f'<tr><td class="n">{e(a)}</td><td>{b_}</td><td>{e(c)}</td><td>{e(d)}</td><td>{e(f)}</td><td>{e(g)}</td>'
                 f'<td>{e(h)}</td></tr>' for a, b_, c, d, f, g, h in rv) + '</table>')
    b.append('<div class="grid g2" style="margin-top:22px;grid-template-columns:2fr 1fr">')
    b.append(card('REVERB · FIVE MODELS', HEAT[2], knobs('TYPE', 'SIZE', 'DAMP', 'PRE') + knobs('MOD', 'RATE', 'FILT', 'WIDE') +
                  '<div style="margin-top:10px">' + t + '</div>'))
    b.append(card('MASTER', HEAT[6], knobs('CLIP', 'PNCH', 'DUCK', 'REL') +
                  '<p style="margin-top:8px"><b>CLIP</b> saturates without getting louder. <b>PNCH</b> drives the drums: '
                  'denser body. <b>DUCK</b>: the kick pulls the rest down (REL its release). An always-on '
                  '<b>leveler</b> (slow 2:1, −9…+6 dB) before the limiter keeps patches at a steady volume.</p>'
                  '<h4>TAPE</h4>' + knobs('TAPE', 'WOW', '-', '-') +
                  '<p style="margin-top:6px">After MASTER: TAPE saturates, darkens the highs and lifts the lows; WOW the '
                  'wow and flutter (par9: much stronger at 100).</p>'
                  '<h4>EQ · 4 BANDS (par9)</h4>' + knobs('LOW', 'LO MID', 'HI MID', 'HIGH') +
                  '<p style="margin-top:6px">−12…+12 dB, wide and gentle (~200 Hz, 1 kHz, 4 kHz); at 0 it costs nothing. The page draws the curve '
                  '(SCOPE ON: the master live behind it); EQ and TAPE change only when a project loads.</p>'
                  '<h4>PUNCH-IN FX (FX HELD)</h4><p>REPEAT 1/8 · 1/16 · 1/32 (1/8 from 41 BPM, 1/16 from 21: V10.59), REVERSE, TAPE STOP, PITCH UP / DOWN, FREEZE, REV ALL, DLY ALL, RING, LIFE MAX, LOOP 3 / 5 / 7, GLITCH on the grid; '
                  'WOBBLE, DLY 1/16, COMB; on the notes: OCT−/+, ½ TEMPO, STUTTER, ATK+, ARP, RANDOM. FX KNOBS: FILTER CRUSH THROW DEPTH (FX + PRESETS: the lane\'s). '
                  'Recordable per section.</p>'))
    b.append('</div>')
    page('SOUND · FX · MOD', 'engines, effects, modulation, sequencer and songs', ''.join(b), 'sound.html')


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    controls()
    sound()
    print('docs/cheatsheet/controls.html, sound.html')
