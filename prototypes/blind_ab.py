"""Prepare a local, blinded, RMS-matched A/B comparison of pitch banks.

This does not run the VST3 or prove perceptual quality. See prototypes/README.md.
"""
import argparse
import array
import math
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import tempfile
import wave


def read_pcm(path):
    with wave.open(str(path), 'rb') as f:
        channels, width, rate, frames = f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getnframes()
        if channels not in (1, 2) or width != 2 or f.getcomptype() != 'NONE' or not 8000 <= rate <= 192000:
            raise ValueError('Only mono/stereo uncompressed 16-bit WAV at 8–192 kHz is supported')
        if not rate <= frames <= 30 * rate:
            raise ValueError('Input must be between one and 30 seconds')
        data = array.array('h')
        data.frombytes(f.readframes(frames))
        if len(data) != frames * channels:
            raise ValueError('Truncated WAV')
        if sys.byteorder != 'little':
            data.byteswap()
    return (channels, rate, frames), data


def write_pcm(path, info, samples, gain):
    channels, rate, _ = info
    scaled = array.array('h', (max(-32768, min(32767, round(x * gain))) for x in samples))
    if sys.byteorder != 'little':
        scaled.byteswap()
    with wave.open(str(path), 'wb') as f:
        f.setnchannels(channels)
        f.setsampwidth(2)
        f.setframerate(rate)
        f.writeframes(scaled.tobytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('renderer', help='path to pitch_render executable')
    parser.add_argument('input', help='16-bit PCM WAV, one to 30 seconds')
    parser.add_argument('output_directory', help='new directory, must not already exist')
    parser.add_argument('pitch', type=float, help='semitones, -13 to +13')
    parser.add_argument('--formant', action='store_true')
    parser.add_argument('--apart', action='store_true')
    args = parser.parse_args()
    if not math.isfinite(args.pitch) or not -13 <= args.pitch <= 13:
        raise ValueError('pitch must be finite and between -13 and +13')
    info, _ = read_pcm(args.input)  # validate before running either renderer
    destination = Path(args.output_directory)
    if destination.exists():
        raise ValueError('output directory already exists; choose a new one')
    with tempfile.TemporaryDirectory(prefix='halcyon-ab-') as tmp:
        signals = []
        for engine in ('main-bank', 'precision-bank'):
            output = Path(tmp) / (engine + '.wav')
            command = [args.renderer, engine, args.input, str(output), str(args.pitch)]
            if args.formant:
                command.append('--formant')
            if args.apart:
                command.append('--apart')
            result = subprocess.run(command, capture_output=True, text=True)
            if result.returncode:
                raise RuntimeError('renderer failed: ' + result.stderr.strip())
            if 'warning:' in result.stderr.lower():
                raise RuntimeError('renderer reported clipping or diagnostics; reduce input level or inspect the render')
            actual, pcm = read_pcm(output)
            if actual != info:
                raise RuntimeError('renderer returned incompatible WAV')
            rms = math.sqrt(sum(float(x) * x for x in pcm) / len(pcm))
            if rms < 1.0:
                raise ValueError('output too quiet to match reliably; choose a louder/longer source')
            signals.append((engine, pcm, rms))
        target = min(x[2] for x in signals)
        # Attenuate the louder render only; no hidden peak-raising limiter.
        entries = [(name, pcm, target / rms) for name, pcm, rms in signals]
        if secrets.randbelow(2):
            entries.reverse()
        destination.mkdir()  # exclusive, never overwrite a user's earlier test
        try:
            for label, (_, pcm, gain) in zip(('A', 'B'), entries):
                write_pcm(destination / (label + '.wav'), info, pcm, gain)
            with (destination / 'REVEAL_AFTER_LISTENING.txt').open('x', encoding='utf-8') as f:
                f.write('Open only after judging A and B.\n')
                for label, (name, _, gain) in zip(('A', 'B'), entries):
                    f.write(f'{label}: {name}; RMS matching gain: {gain:.8f}\n')
                f.write(f'Pitch: {args.pitch:g} st; formant: {args.formant}; apart: {args.apart}\n')
                f.write('Same-length wet-bank renders; latency removed; whole-file RMS matched, not LUFS.\n')
        except Exception:
            shutil.rmtree(destination)
            raise
    print(f'Created A.wav and B.wav in {destination}; reveal key is separate.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, wave.Error) as exc:
        print(f'Error: {exc}', file=sys.stderr)
        sys.exit(1)
