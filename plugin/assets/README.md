# Reference-derived visual assets

The panel and two rotating knob faces are cropped from the user-supplied `visual-reference/vintage-shifter-concept-01.png`, not downloaded artwork. Recreate them with Pillow using `python tools/prepare_reference_assets.py` from the repository root. The processing script removes the reference's painted knobs and fake pitch readout from the panel; the editor draws the real controls, scales and meter readings. The editor replaces the concept waveform with a live, scrolling history of the plug-in output. It does not implement the reference image's imagined pitch algorithms or a continuous formant/transient parameter. The static panel artwork is not an accessibility/control layer.

## Typeface

IBM Plex Sans Regular and Medium are embedded in the plug-in so the editor and its tooltips do not depend on installed system fonts. They are from IBM's Plex repository, commit `ba3013d72a8419a22c758cc51c44e04ac7ea565b`, under the SIL Open Font License 1.1; see `fonts/license.txt` for copyright and the full license. Native OS file dialogs remain system-styled.
