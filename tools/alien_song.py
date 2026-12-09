#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# (v1.7.0) ALIEN's curated songs on the host: validate the tables (tools/alien_songs.py) and render a song to a wav, as
# written (no form, no variation) through the engine's own code (tests/asmp_test.c's direct mode), with its levels and
# the chirp checks (a tone's peak over the median 2.5 .. 16 kHz; the HF peak against the fundamentals).
#   python3 tools/alien_song.py NAME [SECONDS] [OUT.wav] [--solo ROLE] [--mute MASK]
import sys, os, subprocess, struct, wave
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import alien_songs as AS
NAMES = ['REF06', 'REF01', 'REF02'] + [s['name'] for s in AS.SONGS]
ROLES = AS.ROLES
def build():
    exe = os.path.join(ROOT, 'build', 'asmp')
    AS.emit(os.path.join(ROOT, 'firmware', 'src', 'alien_songs.h'))
    subprocess.run(['cc', '-std=gnu99', '-O2', '-w', '-Ibuild/gen', '-Ifirmware/src', '-Itests', '-o', exe, 'tests/asmp_test.c', '-lm'], cwd=ROOT, check=True)
    return exe
def render(exe, name, secs, mute=0, sid=None):
    g = NAMES.index(name)
    bpm = {'REF06': 87, 'REF01': 127, 'REF02': 120}.get(name) or [s for s in AS.SONGS if s['name'] == name][0]['bpm']
    raw = '/tmp/alien_song_%d.raw' % os.getpid()
    env = dict(os.environ, XA_BPM=str(bpm), XA_SECS=str(secs), XA_MUTE=str(mute | (128 | 256 if sid is None else 128)))
    if sid is not None: env['XA_SID'] = str(sid)
    subprocess.run([exe, 'direct', raw, str(g)], cwd=ROOT, env=env, check=True, stdout=subprocess.DEVNULL)
    x = np.fromfile(raw, np.int16).astype(float).reshape(-1, 2) / 32768
    os.remove(raw)
    return x
def metrics(x):
    m = x.mean(1); sr = 44100; N = 4096; w = np.hanning(N); fr = np.fft.rfftfreq(N, 1 / sr)
    hb = (fr > 2500) & (fr < 16000); lo = (fr > 80) & (fr < 1200); hi = (fr > 2000) & (fr < 12000)
    ton = []; rel = []; P = np.zeros(len(fr))
    for i in range(0, len(m) - N, 2048):
        S = np.abs(np.fft.rfft(m[i:i + N] * w)); P += S ** 2
        if np.sqrt((m[i:i + N] ** 2).mean()) > 0.003:
            b = S[hb]; ton.append(b.max() / (np.median(b) + 1e-9))
            if S[lo].max() > 1e-3: rel.append(20 * np.log10(S[hi].max() / S[lo].max()))
    P /= P.sum(); r = np.sqrt((m ** 2).mean())
    return dict(rms=20 * np.log10(r + 1e-12), peak=20 * np.log10(np.abs(m).max() + 1e-12), clip=int((np.abs(x) >= 32767 / 32768).sum()),
                cen=(P * fr).sum(), ton90=np.percentile(ton, 90) if ton else 0, rel95=np.percentile(rel, 95) if rel else -99)
def wav(x, out):
    with wave.open(out, 'wb') as f:
        f.setnchannels(2); f.setsampwidth(2); f.setframerate(44100)
        f.writeframes((np.clip(x, -1, 32767 / 32768) * 32768).astype(np.int16).tobytes())
if __name__ == '__main__':
    a = sys.argv[1:]
    exe = build()
    name = a[0]; secs = int(a[1]) if len(a) > 1 and a[1].isdigit() else 20
    out = [s for s in a if s.endswith('.wav')]
    mute = 0
    if '--solo' in a: mute = 127 & ~(1 << ROLES.index(a[a.index('--solo') + 1]))
    if '--mute' in a: mute = int(a[a.index('--mute') + 1])
    x = render(exe, name, secs, mute)
    m = metrics(x)
    print('%-7s rms %6.1f dBFS  peak %5.1f dBFS  clipped %d  centroid %5.0f Hz  tonality p90 %5.0f  HF-vs-fund p95 %5.1f dB' % (name, m['rms'], m['peak'], m['clip'], m['cen'], m['ton90'], m['rel95']))
    if out: wav(x, out[0])
