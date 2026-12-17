"""Integration test; exercises both actual wet pitch banks via PCM16 WAV."""
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import wave

renderer, script = sys.argv[1:]
with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    source = root / 'source.wav'
    samples = [int(3000 * math.sin(2 * math.pi * 220 * i / 48000)) for i in range(48000)]
    with wave.open(str(source), 'wb') as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(48000)
        f.writeframes(struct.pack('<' + 'h' * len(samples), *samples))
    dest = root / 'test'
    command = [sys.executable, script, renderer, str(source), str(dest), '3', '--formant', '--apart']
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    assert 'main-bank' not in result.stdout and 'precision-bank' not in result.stdout
    key = (dest / 'REVEAL_AFTER_LISTENING.txt').read_text(encoding='utf-8')
    assert 'main-bank' in key and 'precision-bank' in key
    rms = []
    for label in ('A', 'B'):
        with wave.open(str(dest / (label + '.wav')), 'rb') as f:
            assert (f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getnframes()) == (1, 2, 48000, 48000)
            a = struct.unpack('<' + 'h' * 48000, f.readframes(48000))
            rms.append(math.sqrt(sum(float(x)*x for x in a)/len(a)))
    assert abs(rms[0] - rms[1]) < .1
    assert subprocess.run(command, capture_output=True).returncode != 0  # no overwrite
    assert subprocess.run([sys.executable, script, renderer, str(source), str(root/'bad'), 'nan'], capture_output=True).returncode != 0
