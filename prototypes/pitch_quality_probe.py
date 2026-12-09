#!/usr/bin/env python3
"""Exploratory spectral probe; requires numpy and the built pitch_render tool.

This is not a perceptual measure or a release gate. See prototypes/README.md.
"""
import argparse
import csv
import os
import subprocess
import sys
import tempfile
import wave

try:
    import numpy as np
except ImportError:
    sys.exit("This optional probe requires numpy (install in your own Python environment).")

SOURCES = {
    "sine": [220],
    "harmonic": [220, 440, 660, 880, 1100, 1320],
    "poly": [220, 277.18, 329.63, 440, 554.36, 659.26],
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", help="path to pitch_render executable")
    args = parser.parse_args()
    rate = 48000
    frames = 4 * rate
    times = np.arange(frames) / rate
    with tempfile.TemporaryDirectory(prefix="halcyon-quality-") as directory:
        writer = csv.writer(sys.stdout, lineterminator="\n")
        writer.writerow(["source", "pitch_semitones", "engine", "residual_db", "rms"])
        for source, frequencies in SOURCES.items():
            samples = sum((.16 / (index + 1)) * np.sin(2*np.pi*frequency*times)
                          for index, frequency in enumerate(frequencies))
            input_path = os.path.join(directory, "input.wav")
            with wave.open(input_path, "wb") as wav:
                wav.setnchannels(1)
                wav.setsampwidth(2)
                wav.setframerate(rate)
                wav.writeframes(np.int16(np.clip(samples, -1, 1)*32767).tobytes())
            for pitch in (-12, -7, 3, 7, 12):
                for engine in ("rubberband", "rubberband-medium", "signalsmith", "signalsmith-precision"):
                    output_path = os.path.join(directory, "output.wav")
                    if os.path.exists(output_path):
                        os.unlink(output_path)
                    subprocess.run([args.renderer, engine, input_path, output_path, str(pitch)], check=True)
                    with wave.open(output_path, "rb") as wav:
                        if wav.getnchannels() != 1 or wav.getsampwidth() != 2 or wav.getframerate() != rate:
                            raise RuntimeError("Unexpected render format")
                        output = np.frombuffer(wav.readframes(frames), dtype="<i2").astype(np.float64) / 32768
                    if len(output) != frames:
                        raise RuntimeError("Unexpected render length")
                    output = output[2*rate:3*rate]  # Avoid startup and truncation at the end.
                    power = np.abs(np.fft.rfft(output * np.hanning(len(output)))) ** 2
                    bins = np.fft.rfftfreq(len(output), 1/rate)
                    mask = np.zeros(len(power), dtype=bool)
                    for frequency in frequencies:
                        expected = frequency * 2**(pitch/12)
                        mask |= abs(bins - expected) < 4  # 4 Hz tolerance around each tone.
                    total = np.sum(power)
                    if total <= 0:
                        raise RuntimeError("Unexpected silent render")
                    residual = 10*np.log10(max(1e-20, (total-np.sum(power[mask]))/total))
                    rms = np.sqrt(np.mean(output*output))
                    writer.writerow([source, pitch, engine, f"{residual:.3f}", f"{rms:.6f}"])


if __name__ == "__main__":
    main()
