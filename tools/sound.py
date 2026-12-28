#!/usr/bin/env python3
"""Validate and embed the edited PCM clips once for all three targets."""
from array import array
from pathlib import Path
import sys
import wave

names = ('tide', 'tap', 'shot', 'block', 'hit', 'coins', 'award')
dest = Path('build/sound.inc')
with dest.open('w', encoding='ascii') as f:
    lengths = []
    for name in names:
        with wave.open(f'assets/sound/{name}.wav', 'rb') as w:
            assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (16000, 1, 2)
            values = array('h', w.readframes(w.getnframes()))
            if sys.byteorder != 'little':
                values.byteswap()
            assert len(values) == w.getnframes() and 1000 < max(map(abs, values)) < 16000
            if name == 'tide':
                assert len(values) == 320000 and abs(values[0] - values[-1]) < 1200
            else:
                assert 500 < len(values) < 16000 and abs(values[-1]) < 16
            lengths.append(len(values))
        f.write(f'static const int16_t {name}[]={{\n')
        for i in range(0, len(values), 32):
            f.write(','.join(map(str, values[i:i+32])) + ',\n')
        f.write('};\n')
    f.write('const Clip sounds[Clips]={\n')
    for name, length in zip(names, lengths):
        f.write(f'    {{{name},{length}}},\n')
    f.write('};\n')
print(f'PASS {len(names)} game clips, {sum(lengths)*2} bytes PCM, {lengths[0]/16000:g} second loop')
