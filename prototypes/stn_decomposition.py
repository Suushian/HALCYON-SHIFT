"""Offline causal fuzzy STN experiment, not a real-time plugin processor.

A shared mask is derived from channel-averaged power and applied to each
complex channel spectrum. Consequently identical/antiphase stereo remains
identical/antiphase. This is an analysis prototype, not the complete system
in Polak and Erkut: it does not perform pitch shifting or noise morphing.
"""
import numpy as np
from numpy.lib.stride_tricks import sliding_window_view


def decompose(audio, fft_size=2048, hop=512, time_frames=9,
              frequency_bins=17, lower=0.7, upper=0.8):
    """Return (sine, transient, noise), each shape (frames, channels).

    Only past/current STFT frames are used in the time median. The first
    frame's spectrum extends backwards for startup; zero-padding is used at
    audio boundaries. No claim is made that the masks identify every source.
    """
    x = np.asarray(audio, dtype=np.float64)
    if x.ndim != 2 or not 1 <= x.shape[1] <= 2 or not len(x):
        raise ValueError("audio must be a nonempty frames x 1/2 channels array")
    if not np.isfinite(x).all():
        raise ValueError("audio must be finite")
    if (fft_size < 8 or fft_size % 2 or hop < 1 or hop > fft_size // 2
            or time_frames < 1 or frequency_bins < 1 or frequency_bins % 2 != 1
            or not 0.5 <= lower < upper <= 1):
        raise ValueError("invalid STN parameters")
    # sqrt periodic Hann provides a nonzero overlap sum. The extra padding
    # ensures the original's entire extent has a positive normalization.
    window = np.sqrt(np.maximum(0, 0.5 - 0.5*np.cos(2*np.pi*np.arange(fft_size)/fft_size)))
    left = fft_size
    count = (left + len(x) + fft_size + hop - 1) // hop
    total = (count-1)*hop + fft_size
    padded = np.zeros((total, x.shape[1]))
    padded[left:left+len(x)] = x
    result = np.zeros((3, total, x.shape[1]))
    norm = np.zeros(total)
    history = []
    half = frequency_bins//2
    for frame in range(count):
        pos = frame*hop
        spectrum = np.fft.rfft(padded[pos:pos+fft_size]*window[:, None], axis=0)
        magnitude = np.sqrt(np.mean(np.abs(spectrum)**2, axis=1))
        if not history:
            history = [magnitude.copy() for _ in range(time_frames)]
        else:
            history.pop(0)
            history.append(magnitude)
        horizontal = np.median(np.stack(history), axis=0)
        vertical = np.median(sliding_window_view(np.pad(magnitude, (half, half), mode='edge'), frequency_bins), axis=1)
        denom = horizontal + vertical
        tonalness = np.divide(horizontal, denom, out=np.full_like(denom, 0.5), where=denom>1e-20)
        def fuzzy(r):
            z = np.clip((r-lower)/(upper-lower), 0, 1)
            return np.sin(z*np.pi/2)**2
        sine = fuzzy(tonalness)
        transient = fuzzy(1-tonalness)
        noise = 1-sine-transient
        masks = (sine, transient, noise)
        for j, mask in enumerate(masks):
            result[j, pos:pos+fft_size] += np.fft.irfft(spectrum*mask[:, None], n=fft_size, axis=0)*window[:, None]
        norm[pos:pos+fft_size] += window**2
    region = slice(left, left+len(x))
    return tuple(result[j, region]/norm[region, None] for j in range(3))
