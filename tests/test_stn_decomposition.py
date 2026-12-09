"""Offline prototype tests, requires numpy; does not test plugin or RT safety."""
import sys
import unittest
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'prototypes'))
from stn_decomposition import decompose


class STNTest(unittest.TestCase):
    def test_reconstruction_and_stereo_relations(self):
        rng = np.random.default_rng(42)
        t = np.arange(16000)
        mono = .2*np.sin(2*np.pi*220*t/48000) + .02*rng.standard_normal(len(t))
        mono[4200] += .5
        for stereo in (np.column_stack((mono, mono)), np.column_stack((mono, -mono)), mono[:, None]):
            parts = decompose(stereo, fft_size=512, hop=128)
            np.testing.assert_allclose(sum(parts), stereo, atol=1e-12, rtol=1e-12)
            for part in parts:
                self.assertTrue(np.isfinite(part).all())
                if stereo.shape[1] == 2:
                    sign = 1 if stereo[1, 0] == stereo[1, 1] else -1
                    np.testing.assert_allclose(part[:, 0], sign*part[:, 1], atol=1e-12)

    def test_silence_short_and_bad_input(self):
        for length in (1, 7, 1536):
            parts = decompose(np.zeros((length, 1)), fft_size=128, hop=32)
            self.assertEqual([p.shape for p in parts], [(length, 1)]*3)
            self.assertEqual(max(np.max(np.abs(p)) for p in parts), 0)
        for value in (np.empty((0, 1)), np.zeros(12), np.full((3, 1), np.nan), np.zeros((3, 3))):
            with self.assertRaises(ValueError): decompose(value)
        for kwargs in ({'hop': 2048}, {'frequency_bins': 4}, {'lower': 0.4}, {'fft_size': 255}):
            with self.assertRaises(ValueError): decompose(np.zeros((12, 1)), **kwargs)

    def test_classification_nontrivial(self):
        # Validate functional distinction, not perceptual separation quality.
        t = np.arange(48000)
        tone = (.3*np.sin(2*np.pi*750*t/48000))[:, None]
        impulses = np.zeros((48000, 1)); impulses[12000::12000] = 0.9
        sine, _, _ = decompose(tone)
        _, transient, _ = decompose(impulses)
        self.assertGreater(np.linalg.norm(sine), .1*np.linalg.norm(tone))
        self.assertGreater(np.linalg.norm(transient), .1*np.linalg.norm(impulses))


if __name__ == '__main__': unittest.main()
