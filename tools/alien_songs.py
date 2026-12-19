#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# (v1.7.0) ALIEN's curated songs as data: each song a table of the voice library's roles (alien_smp.c XA_SONGS). This
# file is their source: notes as MIDI numbers (None: rest), patterns as digit strings. It validates them and writes
# build/gen/alien_songs.h (the XR_ rows). tools/alien_song.py renders one to a wav (through tests/asmp_test.c).
import sys, os
B36 = '0123456789abcdefghijklmnopqrstuvwxyz'
# each voice: (its C enum, its note 0 as a MIDI note, (a chord voice: three notes a step))
VOICES = {
    'kick06': ('XV_KICK06', None, 0), 'snare06': ('XV_SNARE06', None, 0), 'hat': ('XV_HAT', None, 0),
    'lead06': ('XV_LEAD06', 54, 0), 'bass06': ('XV_BASS06', 18, 0), 'arp01': ('XV_ARP01', 51, 0),
    'bass01': ('XV_BASS01', 15, 0), 'hat01': ('XV_HAT01', None, 0), 'kick01': ('XV_KICK01', None, 0),
    'snare01': ('XV_SNARE01', None, 0), 'kick02': ('XV_KICK02', None, 0), 'snare02': ('XV_SNARE02', None, 0),
    'mel02': ('XV_MEL02', 48, 0), 'bass02': ('XV_BASS02', 12, 0), '808': ('XV_808', 24, 0), 'reese': ('XV_REESE', 24, 0),
    'pluck': ('XV_PLUCK', 48, 0), 'crackle': ('XV_CRACKLE', None, 0), 'chords02': ('XV_CH02', 24, 1),
    'ep': ('XV_EP', 48, 1), 'super': ('XV_SUPER', 48, 1), 'organ': ('XV_ORGAN', 48, 1)}
ROLES = ['kick', 'snare', 'hat', 'bass', 'lead', 'pad', 'tex']
# the references' own params (the voices tuned exactly: REF06's lead and bass at F#3 / F#0 for the new songs)
P = {'kick06': (3000, 12, 45, 112), 'snare06': (2000, 100, 80, 160), 'hat06': (882, 0, 8490, 6554), 'hat02': (441, 1, 3623, 10923),
     'lead06': (17595, 0, 0, 0), 'bass06': (2199, 153, 0, 0), 'kick02': (1000, 70, 50, 80), 'snare02': (2500, 150, 0, 0),
     'mel02': (12470, 0, 0, 0), 'bass02': (1559, 0, 0, 0)}
def log2(n):
    k = n.bit_length() - 1
    assert 1 << k == n, 'a length or a step: a power of 2 (%d)' % n
    return k
def role(voice, pat=None, rp=1, notes=None, rn=1, gain=64, p=(0, 0, 0, 0), nb=0):
    return dict(voice=voice, pat=pat, rp=rp, notes=notes, rn=rn, gain=gain, p=p, nb=nb)
def nts(v, notes, nb):
    if notes is None: return None
    base, chord = VOICES[v][1], VOICES[v][2]
    out = ''
    for st in notes:
        for n in (st if chord else [st]):
            if n is None: out += '.'; continue
            k = n - base - nb
            assert 0 <= k < 36, 'note %d out of the voice %s range (base %d, nb %d)' % (n, v, base, nb)
            out += B36[k]
    return out
def row(r):
    if r is None: return '        XR_NONE,'
    v = r['voice']; e = VOICES[v][0]
    pat = r['pat']; n = nts(v, r['notes'], r['nb'])
    lp = len(pat) if pat else 1; ln = len(r['notes']) if r['notes'] else 1
    if pat: assert all(c in '0123456789.' for c in pat), pat
    q = lambda s: ss(s) if s else '0'
    log2(lp); log2(ln)
    return '        XR_(%s, %d, %d, %s, %d, %d, %s, %d, %d, %d, %d, %d, %d),' % (e, log2(r['rp']), lp, q(pat), log2(r['rn']), ln, q(n), r['nb'], r['gain'], *r['p'])
def song(name, bpm, roles, out='XO_06', gain=64, bspan=3, trs=0x07):
    return dict(name=name, bpm=bpm, roles=roles, out=out, gain=gain, bspan=bspan, trs=trs)
# helpers: a chord of three MIDI notes; a bar of steps
def ch(a, b, c): return [a, b, c]
R_ = None
A = 57; C = 48  # A3, C3
SONGS = [
 # the references (REF06 REF01 REF02: their own tables in alien_smp.c, kept first)
 song('BOOMBP', 90, {
  'kick': role('kick06', '1000000010100000', 1, p=(2400, 10, 48, 96)),
  'snare': role('snare06', '0000100000001000', 1, p=(1800, 120, 72, 150), gain=56),
  'hat': role('hat', '1010101010101210', 1, p=P['hat06'], gain=44),
  'bass': role('808', '1000000010100000', 1, [33, None, None, None, None, None, None, None, 33, None, 36, None, None, None, None, None,
                                              29, None, None, None, None, None, None, None, 29, None, 31, None, None, None, None, None], 1, p=(24, 30, 14, 20), gain=50),
  'lead': role('pluck', '0010001000100010', 1, [None, None, 69, None, None, None, 67, None, None, None, 64, None, None, None, 62, None,
                                                None, None, 65, None, None, None, 64, None, None, None, 60, None, None, None, 62, None], 1, p=(140, 30, 40, 30), gain=40),
  'pad': role('ep', '1000000000000000', 4, [ch(57, 60, 64), ch(57, 60, 64), ch(53, 57, 60), ch(55, 59, 62)], 16, p=(28, 6, 0, 0), gain=40),
  'tex': role('crackle', p=(14, 20, 0, 0), gain=24)}),
 song('LOFI', 78, {
  'kick': role('kick02', '1000000100100000', 1, p=(700, 60, 48, 64), gain=48),
  'snare': role('snare06', '0000100000001000', 1, p=(1500, 130, 64, 140), gain=44),
  'hat': role('hat01', '1111111111111111', 1, gain=50),
  'bass': role('reese', None, 1, [41, 41, 41, 41, 45, 45, 43, 43], 4, p=(3, 22, 20, 0), gain=44),
  'lead': role('pluck', '0000001000000100', 1, [None, None, None, None, None, None, 72, None, None, None, None, None, None, 69, None, None,
                                                None, None, None, None, None, None, 76, None, None, None, None, None, None, 74, None, None], 1, p=(90, 25, 32, 25), gain=52),
  'pad': role('ep', '10000000', 2, [ch(57, 60, 64), ch(57, 60, 64), ch(53, 57, 64), ch(55, 59, 62)], 16, p=(18, 5, 0, 0), gain=48),
  'tex': role('crackle', p=(22, 40, 0, 0), gain=40)}),
 song('TRAP', 140, {
  'kick': role('kick06', '1000000000100000', 1, p=(2800, 12, 42, 64), gain=60),
  'snare': role('snare02', '0000000010000000', 1, p=P['snare02'], gain=64),
  'hat': role('hat', '1111111111111111111111112121212121212121', 1, p=P['hat06'], gain=40) if False else role('hat', '11111111111111112121111111112222', 1, p=P['hat06'], gain=44),
  'bass': role('808', '1000000000100000', 1, [33, None, None, None, None, None, None, None, None, None, 33, None, None, None, None, None,
                                              31, None, None, None, None, None, None, None, None, None, 36, None, None, None, None, None], 1, p=(28, 40, 6, 28), gain=38),
  'lead': role('lead06', '10100000101000001010000010000000', 2, [69, 69, 72, 69, 67, 67, 64, 64, 69, 69, 72, 72, 71, 71, 67, 67,
                                                                  69, 69, 72, 69, 67, 67, 64, 64, 65, 65, 64, 64, 62, 62, 60, 60], 2, p=P['lead06'], nb=-12, gain=100),   # (v1.8.0, the owner: an octave down)
  'tex': None}),
 song('DNB', 172, {
  'kick': role('kick02', '1000000000100000', 1, p=(1200, 80, 52, 96), gain=56),
  'snare': role('snare06', '0000100000001000', 1, p=(2200, 160, 88, 200), gain=60),
  'hat': role('hat', '10101010', 2, p=P['hat02'], gain=56),
  'bass': role('reese', None, 1, [33, 33, 33, 33, 36, 36, 31, 31], 8, p=(6, 30, 40, 0), gain=56),
  'pad': role('super', None, 1, [ch(57, 60, 64), ch(57, 60, 64), ch(55, 60, 64), ch(55, 59, 62)], 32, p=(12, 90, 400, 0), gain=26),
  'lead': None, 'tex': None}),
 song('JUNGLE', 165, {
  'kick': role('kick06', '1000000000100100', 1, p=(2600, 12, 46, 96), gain=56),
  'snare': role('snare06', '0000100001001000', 1, p=(2000, 140, 90, 180), gain=56),
  'hat': role('hat01', '1011101110111011', 1, gain=40),
  'bass': role('808', '1000000000000000', 4, [31, 31, 34, 29], 16, p=(18, 30, 4, 16), gain=60),
  'pad': role('ep', '1000000000000000', 4, [ch(55, 58, 62), ch(55, 58, 62), ch(58, 62, 65), ch(53, 57, 60)], 16, p=(16, 4, 0, 0), gain=40),
  'lead': None, 'tex': role('crackle', p=(8, 20, 0, 0), gain=20)}),
 song('DUBSTP', 140, {
  'kick': role('kick06', '1000000000000000', 1, p=(3000, 12, 42, 80), gain=60),
  'snare': role('snare06', '0000000010000000', 1, p=(1800, 110, 70, 140), gain=72),
  'hat': role('hat', '0010001000100010', 1, p=P['hat06'], gain=64),
  'bass': role('reese', None, 1, [29, 29, 29, 29, 32, 32, 27, 27], 8, p=(8, 40, 60, 1), gain=60),
  'lead': None, 'pad': None, 'tex': None}),
 song('UKG', 132, {
  'kick': role('kick02', '1000000100100000', 1, p=(1000, 70, 50, 72), gain=56),
  'snare': role('snare02', '0000100000001000', 1, p=P['snare02'], gain=44),
  'hat': role('hat', '0010011000100110', 1, p=P['hat06'], gain=46),
  'bass': role('808', '1000001000101000', 1, [33, None, None, None, None, None, 36, None, None, None, 33, None, 40, None, None, None], 1, p=(20, 20, 30, 18), gain=52),
  'pad': role('organ', '0010000100100000', 1, [ch(57, 60, 64)] * 8 + [ch(55, 59, 62)] * 8, 2, p=(12, 16, 8, 64), gain=40),
  'lead': None, 'tex': None}),
 song('HOUSE', 124, {
  'kick': role('kick06', '1000100010001000', 1, p=(2400, 12, 50, 128), gain=58),
  'snare': role('snare02', '0000100000001000', 1, p=P['snare02'], gain=40),
  'hat': role('hat', '0020002000200020', 1, p=P['hat06'], gain=64),
  'bass': role('bass06', None, 1, [None, None, 33, None, None, None, 33, None, None, None, 36, None, None, None, 33, None], 1, p=P['bass06'], gain=50),
  'pad': role('organ', '0101010101100101', 1, [ch(57, 60, 64)] * 8 + [ch(57, 62, 65)] * 8, 1, p=(10, 16, 14, 110), gain=40),   # (v1.8.0, the
                                                         # owner: offbeat stabs, short, brighter, forward; the chord 2 bars)
  'lead': None, 'tex': None}),
 song('TECHNO', 130, {
  'kick': role('kick06', '1000100010001000', 1, p=(3200, 14, 44, 96), gain=62),
  'snare': None,
  'hat': role('hat', '0010001000100010', 1, p=P['hat02'], gain=90),
  'bass': role('reese', None, 1, [None, 33, 33, 33] * 4, 1, p=(2, 26, 50, 0), gain=44),
  'lead': role('arp01', None, 1, [57, None, 60, None, 64, None, 57, None, 60, None, 63, None, 57, None, 60, None], 2, gain=120,
               p=(0, 0, 8, 90)),   # (v1.9.0, the owner: no echoes (silent until now), its own release: 4 16ths, SUSTAIN 55 %)
  'pad': None, 'tex': None}),
 song('ELECTR', 125, {
  'kick': role('kick02', '1000001000100000', 1, p=(1100, 70, 48, 96), gain=58),
  'snare': role('snare02', '0000100000001000', 1, p=P['snare02'], gain=44),
  'hat': role('hat', '1111111111111111', 1, p=P['hat02'], gain=40),
  'bass': role('bass06', None, 1, [30, None, 30, 30, None, 30, None, 33, 30, None, 30, 30, None, 35, None, 33], 1, p=P['bass06'], gain=52),
  'lead': role('lead06', '1001001010010010', 1, [66, None, None, 69, None, None, 66, None, 73, None, None, 71, None, None, 69, None], 1, p=P['lead06'], gain=40),
  'pad': None, 'tex': None}, gain=80),
 song('SYNTHW', 100, {
  'kick': role('kick06', '1000000010000000', 1, p=(2600, 12, 46, 112), gain=56),
  'snare': role('snare06', '0000100000001000', 1, p=(1600, 140, 60, 120), gain=42),
  'hat': role('hat', '1010101010101010', 1, p=P['hat02'], gain=20),
  'bass': role('pluck', '1111111111111111', 1, [33] * 16 + [29] * 16 + [31] * 16 + [28] * 16, 1, p=(40, 8, 160, 20), nb=-24, gain=60),
  'pad': role('super', None, 1, [ch(57, 60, 64), ch(53, 57, 60), ch(55, 59, 62), ch(52, 55, 59)], 16, p=(14, 160, 200, 0), gain=40),
  'lead': role('lead06', '10000000100010001000000010001000', 2, [69, 69, 72, 72, 71, 71, 67, 67, 69, 69, 64, 64, 67, 67, 66, 66,
                                                                  69, 69, 72, 72, 74, 74, 76, 76, 72, 72, 71, 71, 67, 67, 69, 69], 2, p=P['lead06'], gain=40),
  'tex': None}),
 song('CITYPP', 112, {
  'kick': role('kick02', '1000000010100000', 1, p=(900, 60, 52, 80), gain=52),
  'snare': role('snare06', '0000100000001000', 1, p=(1700, 150, 70, 140), gain=36),
  'hat': role('hat01', '1111111111111111', 1, gain=32),
  'bass': role('pluck', '1001001010010010', 1, [38, None, None, 50, None, None, 38, None, 43, None, None, 55, None, None, 43, None,
                                                40, None, None, 52, None, None, 40, None, 45, None, None, 57, None, None, 45, None], 1, p=(50, 10, 90, 30), nb=-24, gain=56),
  'pad': role('ep', '1000000010000000', 1, [ch(62, 65, 69)] * 8 + [ch(60, 64, 67)] * 8 + [ch(64, 67, 71)] * 8 + [ch(57, 62, 65)] * 8, 1, p=(22, 5, 0, 0), gain=28),
  'lead': role('pluck', '0000101000001010', 1, [None, None, None, None, 74, None, 76, None, None, None, None, None, 77, None, 76, None,
                                                None, None, None, None, 72, None, 74, None, None, None, None, None, 76, None, 74, None], 1, p=(180, 40, 40, 20), gain=22),
  'tex': None}),
 song('IDM', 120, {
  'kick': role('kick01', '1001', 1, gain=60),
  'snare': role('snare01', '0110', 2, gain=60),
  'hat': role('hat01', '1101101101101101', 1, gain=56),
  'bass': role('bass02', None, 1, [36, 36, 39, 34], 16, p=P['bass02'], gain=60),
  'lead': role('mel02', None, 1, [55, 60, 63, 62, 55, 67, 63, 58, 55, 60, 63, 65, 55, 67, 70, 62], 2, p=P['mel02'], gain=56),
  'pad': role('chords02', None, 1, [ch(31, 24, 27), ch(31, 24, 27), ch(29, 24, 31), ch(32, 24, 27)], 8, gain=56),
  'tex': None}, out='XO_02', gain=40),
 song('BRKCOR', 180, {
  'kick': role('kick06', '1000001000101001', 1, p=(3000, 12, 44, 64), gain=60),
  'snare': role('snare06', '0000100100001101', 1, p=(2400, 160, 90, 200), gain=56),
  'hat': role('hat01', '1111111111111111', 1, gain=60),
  'bass': role('reese', None, 1, [28, 28, 31, 26], 16, p=(10, 50, 50, 0), gain=48),
  'lead': role('arp01', None, 1, [64, 67, 71, 74, 64, 67, 72, 76, 62, 65, 69, 72, 60, 64, 67, 71], 1, gain=120,
               p=(0, 0, 3, 75)),   # (v1.9.0: likewise, 2 16ths over its 16ths)
  'pad': None, 'tex': None}, out='XO_01', gain=36),
 song('AMBDUB', 76, {
  'kick': role('kick02', '1000000000000000', 1, p=(600, 50, 44, 48), gain=46),
  'snare': role('snare06', '0000000010000000', 1, p=(1200, 160, 48, 100), gain=36),
  'hat': role('hat', '0000001000000010', 1, p=P['hat06'], gain=28),
  'bass': role('808', '10000000', 2, [33, None, None, None, 31, None, 36, None], 2, p=(16, 30, 3, 12), gain=48),
  'pad': role('super', None, 1, [ch(57, 60, 64), ch(53, 57, 64), ch(55, 60, 64), ch(52, 55, 60)], 32, p=(16, 70, 900, 0), gain=44),
  'lead': role('pluck', '1000100010001000', 4, [69, None, None, None, 72, None, None, None, 76, None, None, None, 74, None, None, None], 4, p=(70, 18, 10, 15), gain=44),
  'tex': role('crackle', p=(4, 30, 0, 0), gain=26)}),
 # (v1.9.8, the owner: "EXTREM has nothing extreme: it should be glitchcore, breakcore, EBM, hardbass") the EXTREM band
 song('GLTCOR', 165, {                                  # glitchcore: a blown 808, rolling hats, hyper chords, the stutters
  'kick': role('kick06', '1001000010110000', 1, p=(3800, 20, 55, 90), gain=62),
  'snare': role('snare02', '0000100000001011', 1, p=(3200, 220, 0, 0), gain=60),
  'hat': role('hat01', '1111011111110111', 1, gain=50),
  'bass': role('808', '1001000010110000', 1, [27, None, None, 27, None, None, None, None, 34, None, 27, 39, None, None, None, None], 1, p=(80, 8, 3, 110), gain=58),
  'lead': role('arp01', None, 1, [75, 79, 82, 87, 75, 79, 84, 87, 74, 77, 82, 86, 72, 75, 79, 84], 1, gain=70, p=(0, 0, 3, 75), nb=12),
  'pad': role('super', '1000000010000000', 2, [ch(63, 67, 70), ch(63, 67, 70), ch(60, 63, 67), ch(58, 62, 65)], 8, p=(26, 30, 1400, 0), gain=30),
  'tex': role('crackle', p=(90, 4, 0, 0), gain=40)}, out='XO_01', gain=44),
 song('HYPRGL', 172, {                                  # glitchcore 2: half the kicks, the clap in 16ths, a bitter lead
  'kick': role('kick06', '1000000000100100', 1, p=(4000, 24, 60, 120), gain=64),
  'snare': role('snare02', '0000100000001000', 1, p=(3400, 240, 0, 0), gain=58),
  'hat': role('hat01', '1011111110111101', 1, gain=50),
  'bass': role('reese', None, 1, [25, 25, 25, 25, 32, 32, 30, 28], 4, p=(45, 70, 80, 1), gain=52),
  'lead': role('lead06', '1111001011110010', 1, [78, 78, 81, 78, None, None, 85, None, 78, 78, 81, 83, None, None, 76, None], 1, p=P['lead06'], gain=50),
  'pad': None, 'tex': role('crackle', p=(120, 3, 0, 0), gain=44)}),
 song('BREAKC', 188, {                                  # breakcore: the chopped break, a filthy reese, the arp in clusters
  'kick': role('kick06', '1010000000100100', 1, p=(3400, 14, 48, 70), gain=62),
  'snare': role('snare06', '0000100101001011', 1, p=(2800, 200, 100, 240), gain=60),
  'hat': role('hat01', '1111111111111111', 1, gain=56),
  'bass': role('reese', None, 1, [26, 26, 27, 26, 29, 25, 26, 32], 2, p=(55, 90, 88, 1), gain=54),
  'lead': role('arp01', None, 1, [64, 65, 70, 64, 63, 76, 64, 65, 71, 64, 58, 76, 65, 64, 70, 82], 1, gain=80, p=(0, 0, 3, 75)),
  'pad': None, 'tex': role('crackle', p=(70, 8, 0, 0), gain=30)}, out='XO_01', gain=36),
 song('AMENCR', 200, {                                  # breakcore 2: the amen's skeleton at 200, the 808 sliding under it
  'kick': role('kick02', '1000001000100000', 1, p=(1400, 100, 56, 120), gain=60),
  'snare': role('snare06', '0000100100011001', 1, p=(2400, 220, 110, 230), gain=62),
  'hat': role('hat', '1111111121111111', 1, p=P['hat02'], gain=50),
  'bass': role('808', '1000001000100000', 1, [28, None, None, None, None, None, 31, None, None, None, 26, None, None, None, None, None], 1, p=(60, 12, 2, 100), gain=60),
  'lead': None,
  'pad': None,                                          # (no pad: the lines model's worst block 54 % with one)
  'tex': role('crackle', p=(50, 10, 0, 0), gain=34)}),
 song('EBM', 124, {                                     # EBM: the four on the floor, the snare on 2 and 4, the 16ths bass
  'kick': role('kick06', '1000100010001000', 1, p=(2600, 10, 46, 70), gain=62),
  'snare': role('snare06', '0000100000001000', 1, p=(2000, 130, 88, 150), gain=60),
  'hat': role('hat', '0010001000100010', 1, p=P['hat06'], gain=34),
  'bass': role('bass06', None, 1, [21, 21, 33, 21, 21, 33, 21, 33, 24, 24, 36, 24, 19, 19, 31, 19], 1, p=P['bass06'], gain=58),
  'lead': role('lead06', '1000000010000000', 2, [69, 69, 69, 69, 72, 72, 67, 67, 69, 69, 69, 69, 64, 64, 66, 66], 2, p=P['lead06'], nb=-12, gain=40),
  'pad': role('super', None, 1, [ch(57, 60, 64), ch(57, 60, 64), ch(57, 60, 64), ch(57, 60, 64)], 64, p=(10, 60, 500, 0), gain=16),
  'tex': None}),
 song('HRDBAS', 155, {                                  # hardbass: the kick on every beat, the bass on every offbeat, pumping
  'kick': role('kick06', '1000100010001000', 1, p=(4200, 22, 52, 160), gain=64),
  'snare': role('snare02', '0000100000001000', 1, p=(2600, 180, 0, 0), gain=44),
  'hat': role('hat', '0010001000100010', 1, p=P['hat06'], gain=52),
  'bass': role('808', '0010001000100010', 1, [None, None, 33, None, None, None, 33, None, None, None, 33, None, None, None, 36, None,
                                              None, None, 31, None, None, None, 31, None, None, None, 31, None, None, None, 29, None], 1, p=(20, 30, 10, 120), gain=56),
  'lead': role('lead06', '10101010101010001010101010100000', 1, [81, 81, 84, 84, 81, 81, 79, 79, 81, 81, 84, 84, 88, 88, 86, None,
                                                                  81, 81, 84, 84, 81, 81, 79, 79, 77, 77, 76, 76, 74, 74, None, None], 1, p=P['lead06'], gain=46),
  'pad': None, 'tex': None}),

 # (v1.9.9, the owner: "more variety in the radio, more IDM") the IDM band's six
 song('BOCDRF', 88, {                                   # dusty, detuned, melancholic: warped EP chords, a soft 808, a lone pluck
  'kick': role('kick02', '1000000000100000', 1, p=(700, 60, 46, 70), gain=50),
  'snare': role('snare06', '0000100000001000', 1, p=(1400, 140, 60, 150), gain=40),
  'hat': role('hat01', '0010001000100011', 1, gain=36),
  'bass': role('808', '1000000000000000', 4, [33, 33, 29, 31], 16, p=(20, 30, 3, 14), gain=50),
  'pad': role('ep', '10000000', 2, [ch(57, 60, 64), ch(57, 60, 64), ch(53, 57, 62), ch(55, 59, 62)], 16, p=(34, 4, 0, 0), gain=46),
  'lead': role('pluck', '0000000000100000', 1, [None, None, None, None, None, None, None, None, None, None, 76, None, None, None, None, None,
                                                None, None, None, None, None, None, None, None, None, None, 74, None, None, None, None, None], 1, p=(60, 20, 40, 40), gain=30),
  'tex': role('crackle', p=(30, 30, 0, 0), gain=34)}),
 song('DRILNB', 172, {                                  # drill'n'bass: the rolls, the chopped snare, the acid 808, a chromatic arp
  'kick': role('kick01', '1000000100100010', 1, gain=60),
  'snare': role('snare01', '0000100101001101', 1, gain=58),
  'hat': role('hat01', '1111111111111111', 1, gain=50),
  'bass': role('808', '1001001010010010', 1, [28, None, None, 40, None, None, 31, None, 28, None, None, 35, None, None, 33, None], 1, p=(30, 14, 8, 60), gain=54),
  'lead': role('arp01', None, 1, [64, 65, 68, 64, 71, 64, 65, 70, 64, 63, 68, 64, 75, 64, 65, 66], 1, gain=70, p=(0, 0, 3, 75)),
  'pad': None, 'tex': role('crackle', p=(20, 40, 0, 0), gain=22)}, out='XO_01', gain=40),
 song('ECHRE', 104, {                                   # angular, broken: kicks off the grid, a hat in fives, tritones
  'kick': role('kick02', '1000010010000100', 1, p=(1100, 80, 52, 90), gain=58),
  'snare': role('snare02', '0001000001000011', 1, p=(2800, 160, 0, 0), gain=48),
  'hat': role('hat', '1101010110110101', 1, p=P['hat02'], gain=40),
  'bass': role('bass02', None, 1, [24, 24, 30, 24, 29, 24, 31, 27], 2, p=P['bass02'], gain=60),
  'lead': role('mel02', None, 1, [60, 66, 61, 67, 63, 69, 58, 64, 60, 66, 70, 64, 61, 67, 59, 65], 2, p=P['mel02'], gain=50),
  'pad': None, 'tex': role('crackle', p=(80, 6, 0, 0), gain=26)}, out='XO_02', gain=40),
 song('ACIDID', 132, {                                  # acid IDM: the 303-like 16ths, the four on the floor, a held chord
  'kick': role('kick06', '1000100010001000', 1, p=(2800, 12, 44, 80), gain=60),
  'snare': role('snare02', '0000100000001000', 1, p=P['snare02'], gain=50),
  'hat': role('hat01', '0010001000100010', 1, gain=46),
  'bass': role('bass06', None, 1, [21, 33, 21, 24, 21, 36, 22, 21, 33, 21, 26, 21, 31, 21, 24, 33], 1, p=(2199, 220, 0, 0), gain=56),
  'lead': role('lead06', '1000000000001000', 2, [69, 69, 72, 72, 64, 64, 67, 67, 69, 69, 76, 76, 64, 64, 62, 62], 2, p=P['lead06'], gain=34),
  'pad': role('chords02', None, 1, [ch(33, 24, 28), ch(33, 24, 28), ch(31, 24, 26), ch(29, 24, 28)], 16, gain=40),
  'tex': None}),
 song('PLKIDM', 118, {                                  # playful, Aphex-ish: a plucked 16ths melody over broken REF01 drums
  'kick': role('kick01', '1001000010010000', 1, gain=58),
  'snare': role('snare01', '0000100000101000', 1, gain=54),
  'hat': role('hat01', '1011101110111011', 1, gain=44),
  'bass': role('bass01', None, 1, [27, 27, 34, 27, 30, 30, 37, 30, 25, 25, 32, 25, 29, 29, 36, 32], 2, gain=58),
  'lead': role('pluck', '1011010110110101', 1, [75, 79, 82, 79, 87, 82, 79, 75, 74, 77, 82, 77, 86, 82, 77, 74], 1, p=(120, 30, 30, 20), gain=34, nb=12),
  'pad': role('ep', '1000000000000000', 4, [ch(63, 67, 70), ch(63, 67, 70), ch(58, 62, 65), ch(60, 63, 67)], 16, p=(20, 5, 0, 0), gain=34),
  'tex': None}),
 song('GLASS', 96, {                                    # ambient IDM: glass bells over a warm pad and a drone, barely a beat
  'kick': role('kick02', '1000000000000000', 2, p=(600, 50, 42, 60), gain=44),
  'snare': None,
  'hat': role('hat', '0000000100000001', 1, p=P['hat02'], gain=28),
  'bass': role('bass02', None, 1, [24, 24, 22, 27], 32, p=P['bass02'], gain=52),
  'pad': role('super', None, 1, [ch(60, 64, 67), ch(60, 64, 67), ch(57, 60, 64), ch(55, 59, 62)], 32, p=(14, 50, 500, 0), gain=30),
  'lead': role('pluck', '1000010000100100', 1, [84, None, None, None, None, 91, None, None, None, None, 88, None, None, 86, None, None], 1, p=(40, 10, 70, 60), gain=34, nb=12),
  'tex': role('crackle', p=(10, 60, 0, 0), gain=24)}, bspan=1),

]
SIZES = {'kick06': 3, 'snare06': 5, 'hat': 12, 'lead06': 6, 'bass06': 10, 'arp01': 16, 'bass01': 4, 'hat01': 2, 'kick01': 3,
         'snare01': 2, 'kick02': 3, 'snare02': 5, 'mel02': 13, 'bass02': 11, '808': 4, 'reese': 7, 'pluck': 6, 'crackle': 2,
         'chords02': 4, 'ep': 8, 'super': 16, 'organ': 8}   # (alien_smp.c XA_VOICES' state words)
def key_of(sg):
    # (v1.9.0) the song's pitch classes (C bit 0: its melodic roles' notes) and its tonic (the bass's most held pitch
    # class, its first on a tie), for HARM FOLLOW (alien_smp.c xa_key): rsv[0], rsv[1] & 15, rsv[1] >> 4
    from fractions import Fraction
    m, hb, first = 0, [Fraction(0)] * 12, None
    for k in ('bass', 'lead', 'pad', 'tex'):
        r = sg['roles'].get(k)
        if not r or not r['notes'] or VOICES[r['voice']][1] is None: continue
        for st in r['notes']:
            for n in (st if VOICES[r['voice']][2] else [st]):
                if n is None: continue
                m |= 1 << (n % 12)
                if k == 'bass':
                    hb[n % 12] += Fraction(1, len(r['notes']))
                    if first is None: first = n % 12
    t = max(range(12), key=lambda i: hb[i])
    if first is not None and hb[first] == hb[t]: t = first
    return m & 0xFF, (m >> 8) | t << 4
SS = {}                                                 # (v1.9.9, the flash: the patterns' and the notes' strings in one
SSB = []                                                # array in the Bluetooth segment, BTAPP_RO, the slot's room)
def ss(x):
    if x not in SS:
        SS[x] = sum(len(y) + 1 for y in SSB); SSB.append(x)
    return 'XA_SS + %d' % SS[x]
def emit(f):
    for sg in SONGS:
        w = sum(SIZES[r['voice']] for r in sg['roles'].values() if r)
        assert w <= 56, '%s: %d state words, over XA_SW (56)' % (sg['name'], w)
    rows = []
    for sg in SONGS:
        rows.append('    {%s, %d, %d, 0x%02Xu, %s, %d, {0x%02X, 0x%02X, 0}, {' % (ss(sg['name']), sg['bpm'], sg['bspan'], sg['trs'], sg['out'], sg['gain'], *key_of(sg)))
        for r in ROLES: rows.append(row(sg['roles'].get(r)))
        rows[-1] = rows[-1].rstrip(',')
        rows.append('    }},')
    blob = '" "'.join(y + '\\0' for y in SSB)   # (one literal a string: its NUL never an octal escape with the next's digits)
    out = ['/* (generated by tools/alien_songs.py: the curated songs after the references; do not edit) */', '#ifndef XA_SONG_ROWS', '#define XA_NSG %du' % len(SONGS),
           'static const char XA_SS[%d] BTAPP_RO = "%s";   /* (their strings: the Bluetooth segment) */' % (sum(len(y) + 1 for y in SSB), blob), '#else']
    out += rows
    open(f, 'w').write('\n'.join(out) + '\n#endif\n')
def _unused_emit_old(f):
    out = []
    for sg in SONGS:
        out.append('    {"%s", %d, %d, 0x%02Xu, %s, %d, {0x%02X, 0x%02X, 0}, {' % (sg['name'], sg['bpm'], sg['bspan'], sg['trs'], sg['out'], sg['gain'], *key_of(sg)))
        for r in ROLES: out.append(row(sg['roles'].get(r)))
        out[-1] = out[-1].rstrip(',')
        out.append('    }},')
    open(f, 'w').write('\n'.join(out) + '\n#endif\n')
def cpu_check():
    # the static barrier: each song (the 3 references first, then SONGS) in the lines CPU model, radio + a chop, its
    # governor on (as the device runs); tests/cpu_lines_test.py fails a song whose own share of the worst block (both
    # cores, less the same block of the project without ALIEN, scene 612) is over 55 %, or a core over 100 %
    import os, subprocess
    env = dict(os.environ)
    scenes = ['6%02x' % k for k in range(3 + len(SONGS))]
    return subprocess.call([sys.executable, 'tests/cpu_lines_test.py'] + scenes, env=env)
if __name__ == '__main__':
    if '--cpu' in sys.argv: sys.exit(cpu_check())
    emit(sys.argv[1] if len(sys.argv) > 1 else 'firmware/src/alien_songs.h')
    print('alien_songs: %d songs' % len(SONGS))
