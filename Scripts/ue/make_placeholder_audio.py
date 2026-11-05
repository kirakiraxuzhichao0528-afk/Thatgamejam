# Writes clearly placeholder sounds so the audio flow can be heard before final audio exists.
# The tree notes use the planner's test pitches; final pitches and all final sounds come from the sound designer.
# Run with plain Python, then build_tables.py imports the result: py -I make_placeholder_audio.py <output folder>
import array
import math
import os
import sys
import wave

RATE = 44100
OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
LOOP_SECONDS = 16
LOOP = LOOP_SECONDS * RATE
D3, A3, D4, E4, F4, FS4, G4, A4, BB4, B4, D5, F5, A5 = 146.83, 220.0, 293.66, 330.0, 349.0, 370.0, 392.0, 440.0, 466.0, 494.0, 587.33, 698.46, 880.0


def write(name, samples):
    data = array.array('h', (int(max(-1.0, min(1.0, x)) * 32000) for x in samples))
    if sys.byteorder == 'big':
        data.byteswap()
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())


def tone(freq, seconds, gain=0.5, decay=4.0):
    n = int(seconds * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        env = min(t / 0.005, 1.0) * math.exp(-decay * t) * min((seconds - t) / 0.01, 1.0)
        out.append(gain * env * (math.sin(2 * math.pi * freq * t) + 0.25 * math.sin(4 * math.pi * freq * t)))
    return out


def melody(notes, step=0.28, gain=0.5, decay=4.0):
    n = int((len(notes) * step + 0.8) * RATE)
    out = [0.0] * n
    for k, freq in enumerate(notes):
        start = int(k * step * RATE)
        for i, x in enumerate(tone(freq, 0.8, gain, decay)):
            out[start + i] += x
    return out


def add_note(buffer, start_seconds, freq, gain, decay):
    """Adds a plucked note; a tail past the end wraps to the start, so the loop has no seam."""
    start = int(start_seconds * RATE)
    for i in range(int(3.0 * RATE)):
        t = i / RATE
        env = min(t / 0.004, 1.0) * math.exp(-decay * t)
        if env < 0.001 and t > 0.01:
            break
        buffer[(start + i) % LOOP] += gain * env * math.sin(2 * math.pi * freq * t)


def whole_cycles(freq):
    """Nearest pitch that fits the loop a whole number of times, so sustained tones loop cleanly."""
    return round(freq * LOOP_SECONDS) / LOOP_SECONDS


def stem_base():
    a, b = whole_cycles(D3), whole_cycles(A3)
    swell = 2 * math.pi / 8.0
    return [0.2 * (0.75 + 0.25 * math.sin(swell * i / RATE)) * (math.sin(2 * math.pi * a * i / RATE) + 0.6 * math.sin(2 * math.pi * b * i / RATE)) for i in range(LOOP)]


def stem_notes(events, gain, decay):
    buffer = [0.0] * LOOP
    for start, freq in events:
        add_note(buffer, start, freq, gain, decay)
    return buffer


write('S_Stem_Base', stem_base())
write('S_Stem_Wind', stem_notes([(i * 2.0 + 1.0, f) for i, f in enumerate((A5, F5, D5, F5, A5, D5, F5, D5))], 0.13, 1.5))
write('S_Stem_Wood', stem_notes([(i * 1.0, f) for i, f in enumerate((D4, F4, A4, F4, E4, G4, BB4, G4, D4, F4, A4, D5, B4, G4, E4, A3))], 0.2, 3.5))
write('S_Stem_Water', stem_notes([(i * 4.0, f) for i, f in enumerate((A4, D4, F4, A3))], 0.2, 0.9))

write('S_Sfx_Interact', tone(660, 0.12, 0.5, 18))
write('S_Sfx_Correct', melody((660, 880), 0.09, 0.45, 9))
write('S_Sfx_Error', melody((220, 185), 0.14, 0.5, 7))
write('S_Sfx_Complete', melody((D4, F4, A4, D5), 0.16, 0.45, 4))
write('S_Sfx_Hint', melody((988, 988), 0.16, 0.3, 12))

for region, broken, full in (('Wind', (A4, D5, A4), (A4, D5, F5, A5)), ('Wood', (D4, A4, F4), (D4, F4, A4, D5)), ('Water', (A3, F4, A3), (A3, D4, F4, A4))):
    write('S_Listen_%s_Broken' % region, melody(broken, 0.5, 0.35, 2.5))
    write('S_Listen_%s_Full' % region, melody(full, 0.3, 0.4, 2.5))

# Tree number -> test pitch, from the planner's table.
for number, freq in enumerate((294, 349, 330, 370, 392, 466, 440, 494), 1):
    write('S_Tree_%d' % number, tone(freq, 1.0, 0.55, 3.5))

for number, freq in enumerate((1318, 1568, 1760), 1):
    write('S_Chime_%d' % number, melody((freq, freq * 1.5), 0.08, 0.2, 5))

write('S_Water_ConfirmLeft', tone(D4, 1.0, 0.5, 3))
write('S_Water_ConfirmRight', tone(A4, 1.0, 0.5, 3))
write('S_Water_SideEcho', melody((D4, D4, D4), 0.3, 0.25, 4))
write('S_Water_Merge', melody((D4, A4, D5, F5), 0.25, 0.4, 2))

write('S_Tower_Available', tone(880, 0.25, 0.3, 10))
write('S_Tower_Deliver', melody((A3, D4, A4), 0.12, 0.4, 5))
write('S_Tower_VoiceJoin', melody((D4, A4, D5), 0.2, 0.4, 2.5))
write('S_Tower_Finale', melody((D3, A3, D4, F4, A4, D5), 0.3, 0.4, 1.5))
print('written', len(os.listdir(OUT)))
