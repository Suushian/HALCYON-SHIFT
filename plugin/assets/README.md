# Reference-derived visual assets

The panel and two rotating knob faces are cropped from the user-supplied `visual-reference/vintage-shifter-concept-01.png`, not downloaded artwork. Recreate them with Pillow using `python tools/prepare_reference_assets.py` from the repository root. The editor covers decorative controls and adds actual JUCE controls, meter readings and a live output peak-history display. It does not implement the reference image's imagined pitch algorithms or a continuous formant/transient parameter. The static panel artwork is not an accessibility/control layer.
