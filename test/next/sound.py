#!/usr/bin/env python3
"""Records what comes out of the Next and compares it with the original's speaker in the simulated
Spectrum: the title tune, and each different note that a short play has. Both go through the same
filter, up to 7 kHz, because the samples of the play have one value for each video line. Then the
loudness. --again takes the last recording."""
import os
import subprocess
import sys
import wave

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(ROOT)
os.makedirs('build/test', exist_ok=True)
TAPE, WAV, HZ = 'original/IMPOSBAL.TAP', 'build/test/sound.wav', 48000
subprocess.run(['cc', '-O2', '-o', 'build/test/speaker', 'test/sim/speaker.c', 'test/sim/z80.c', 'test/sim/original.c'], check=True)
if '--again' not in sys.argv:
    subprocess.run(['test/next/stage.sh', 'sound', '20.5 down m;21.2 up m;+0 notes 7;+1.2 down p;+3 down m', '29'], check=True,
                   env=dict(os.environ, BALL_WAV=os.path.abspath(WAV)))
with wave.open(WAV) as w:
    assert w.getframerate() == HZ
    out = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, w.getnchannels())[:, 0] / 32768


def soft(x):
    """Without what is under 60 Hz and over 7 kHz."""
    f = np.fft.rfft(x - x.mean(), 2 * len(x))
    hz = np.fft.rfftfreq(2 * len(x), 1 / HZ)
    f[(hz < 60) | (hz > 7000)] = 0
    return np.fft.irfft(f)[:len(x)]


def original(seconds, *args):
    """The speaker as sound, 0 or 1, from its changes."""
    lines = subprocess.run(['build/test/speaker', TAPE, *args], stdout=subprocess.PIPE, text=True).stdout.split('\n')
    x, level, at = np.zeros(int(seconds * HZ) * 8), 0, 0
    for l in lines:
        if l and 'end' not in l:
            t, v = l.split()
            k = min(len(x), int(int(t) / 3.5e6 * HZ * 8))
            x[at:k], at, level = level, k, int(v)
    x[at:] = 0 if args[0] != 'tune' else level
    return x.reshape(-1, 8).mean(1)


def match(heard, want):
    """The best likeness, 0 to 1, and where it is."""
    n = len(heard) + len(want)
    c = np.fft.irfft(np.fft.rfft(heard, n) * np.conj(np.fft.rfft(want, n)), n)[:len(heard) - len(want)]
    sums = np.concatenate([[0], np.cumsum(heard ** 2)])
    size = (sums[len(want):] - sums[:-len(want)])[:len(c)]
    c = c / np.sqrt(np.maximum(size, 1e-3) * (want ** 2).sum())
    k = int(np.argmax(c))
    return c[k], k


bad = False
start = int(np.argmax(np.abs(np.diff(out[12 * HZ:]))) + 12 * HZ) + 50
out = np.concatenate([np.full(start, out[start]), out[start:]])     # without the start of the DACs
tune, heard = soft(original(6, 'tune', '56')), soft(out)
likes, places = [], []
for t in np.arange(0, 5.5, .25):            # quarter seconds, each near its time
    piece = tune[int(t * HZ):int((t + .25) * HZ)]
    from_ = max(0, start + int((t - .05) * HZ))
    like, k = match(heard[from_:from_ + len(piece) + HZ // 5], piece)
    likes.append(like)
    places.append((from_ + k) / HZ - t)
at = int(np.median(places) * HZ)
spread = (max(places) - min(places)) * 1000
# a drum is noise from the refresh register, which is another one here
print('tune: %.2f like the original in the mean, %.2f at worst, all within %.1f ms' % (np.mean(likes), min(likes), spread))
bad |= np.mean(likes) < .8 or spread > 8
part = out[at:][:5 * HZ]
print('tune: %.1f dB, %.3f from low to high' % (20 * np.log10(part.std()), np.ptp(part)))

seen = {}
for line in open('build/test/sound.txt'):
    w = line.split()
    if w[:2] == ['log', 'note'] and w[3] not in seen:
        t = float(w[2])
        want = original(.032, w[3])
        like, at = match(soft(out[int(t * HZ):int((t + .065) * HZ)]), soft(want))
        seen[w[3]] = like
        heard = out[int(t * HZ) + at:][:len(want)]
        limit = .5 if w[3] == '80' else .85         # the refresh register is another
        print('note %s: %.2f like the original, %.3f from low to high' % (w[3], like, np.ptp(heard)))
        bad |= like < limit and w[3] != '80'
bad |= len(seen) < 5
print('NOT THE SAME' if bad else 'the sounds are the same')
sys.exit(1 if bad else 0)
