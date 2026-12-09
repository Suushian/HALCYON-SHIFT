"""Small stdlib-only integration test for the offline WAV renderer."""
import math
import os
import struct
import subprocess
import sys
import tempfile
import wave

exe = sys.argv[1]
with tempfile.TemporaryDirectory() as folder:
    for channels in (1, 2):
        source = os.path.join(folder, f"input-{channels}.wav")
        samples = [int(12000 * math.sin(2 * math.pi * 220 * i / 48000)) for i in range(48000)]
        with wave.open(source, "wb") as w:
            w.setnchannels(channels)
            w.setsampwidth(2)
            w.setframerate(48000)
            if channels == 1:
                frames = b"".join(struct.pack("<h", sample) for sample in samples)
            else:
                right = [int(9000 * math.sin(2 * math.pi * 330 * i / 48000)) for i in range(48000)]
                frames = b"".join(struct.pack("<hh", a, b) for a, b in zip(samples, right))
            w.writeframes(frames)
        rendered = {}
        for engine in ("signalsmith", "signalsmith-precision", "rubberband", "rubberband-medium"):
            dest = os.path.join(folder, f"{engine}-{channels}.wav")
            subprocess.run([exe, engine, source, dest, "3"], check=True)
            with wave.open(dest, "rb") as w:
                assert (w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()) == (channels, 2, 48000, 48000)
                audio = struct.unpack("<" + "h" * (channels * 48000), w.readframes(48000))
                assert max(abs(x) for x in audio) > 100
                rendered[engine] = audio
            # Existing output is never overwritten.
            assert subprocess.run([exe, engine, source, dest, "3"], capture_output=True).returncode != 0
        # Actual plugin pitch banks (without the processor stages) support
        # both controls and must preserve the zero-pitch input exactly.
        for engine in ("main-bank", "precision-bank"):
            for pitch in ("0", "3"):
                dest = os.path.join(folder, f"{engine}-{channels}-{pitch}.wav")
                subprocess.run([exe, engine, source, dest, pitch, "--formant", "--apart"], check=True)
                with wave.open(dest, "rb") as w:
                    audio = w.readframes(48000)
                    assert (w.getnchannels(), w.getnframes()) == (channels, 48000)
                if pitch == "0":
                    assert audio == frames
                else:
                    assert max(abs(x) for x in struct.unpack("<"+"h"*(channels*48000),audio)) > 100
        # The window configurations must be observably different, but this
        # simple signal is not a perceptual quality test.
        assert max(abs(a - b) for a, b in zip(rendered["rubberband"], rendered["rubberband-medium"])) > 100
        # Test both optional Rubber Band controls together and separately.
        for idx, flags in enumerate((("--formant",), ("--apart",), ("--formant", "--apart"))):
            dest = os.path.join(folder, f"flags-{channels}-{idx}.wav")
            subprocess.run([exe, "rubberband-medium", source, dest, "3", *flags], check=True)
            with wave.open(dest, "rb") as w:
                assert (w.getnchannels(), w.getnframes()) == (channels, 48000)
                audio = struct.unpack("<" + "h" * (channels * 48000), w.readframes(48000))
                assert max(abs(x) for x in audio) > 100
                if idx == 0 or channels == 2:
                    assert max(abs(a-b) for a,b in zip(audio,rendered["rubberband-medium"])) > 100
    for engine in ("signalsmith", "signalsmith-precision"):
        assert subprocess.run([exe, engine, source, os.path.join(folder,"bad.wav"), "3", "--formant"], capture_output=True).returncode != 0
    assert subprocess.run([exe, "rubberband", source, os.path.join(folder,"bad.wav"), "3", "--apart", "--apart"], capture_output=True).returncode != 0
    assert subprocess.run([exe, "rubberband", source, os.path.join(folder,"bad.wav"), "3", "--invalid"], capture_output=True).returncode != 0
    assert subprocess.run([exe, "invalid", source, os.path.join(folder,"bad.wav"), "3"], capture_output=True).returncode != 0
    assert subprocess.run([exe, "signalsmith", source, os.path.join(folder,"bad.wav"), "nan"], capture_output=True).returncode != 0
