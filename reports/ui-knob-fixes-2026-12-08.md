# UI knob regression fixes — 2026-12-08

Product engine, plug-in ID, parameter IDs and state schema are unchanged.

## Findings and changes

- JUCE image drawing inherits the current graphics alpha. Hover and scale painting could leave a translucent colour, causing the knob image itself to fade. Knob drawing now explicitly selects full opacity within a saved graphics state.
- The reference artwork contained painted knobs and fixed indicators underneath the live controls; the original large-knob crop also included part of the fixed outer dial. The preparation script removes the baked controls from the panel and extracts only the moving face. The UI draws the stationary scales separately. This is a likely source of the reported second indicator, not proof of a host parameter reset.
- Slider and toggle indicators now follow their actual values immediately rather than interpolating independently. Hover still animates. Opening Advanced no longer briefly shows controls at zero opacity.
- Pitch text input rejects malformed and out-of-range integer representations instead of treating them as zero; valid numeric values are clamped to the existing parameter range.

## Verification and limits

Windows workflow for code commit `54550d7`: https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48386572669 — plugin and DSP jobs passed. Regression tests cover image opacity, no amber pointers in the cleared panel, immediate visual values, UI/parameter updates, a synthetic JUCE drag and gesture, and malformed input. The workflow includes an offscreen UI snapshot. The artifact could not be downloaded in this sandbox because the artifact storage host is unreachable, so no manual inspection of the fully rendered Windows snapshot was possible.

Linux DSP tests 1–19 passed before the overall test command timed out; tests 20–23 passed separately. Syntax-only compilation of editor and tests passed locally. These are automated tests, not a real FL Studio session. Whether a real host writes automation or restores a value after dragging remains unverified; the UI changes do not suppress host automation.

Test VST3 from the successful Windows run: https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48386572669/artifacts/16326844497

## FL Studio check

Back up a project and test first in a new project. Hover and drag pitch, mix, character, fine, stereo and advanced input/output controls; confirm one pointer, steady opacity, and matching displayed/host values after several seconds. Test formant and bypass, close/reopen Advanced, type valid and invalid pitch values, save/reopen a project, and repeat with and without an automation clip or linked controller. If a value returns, note whether both the numeric value and the FL Studio parameter move, and whether automation or a controller is linked; that distinguishes a host/parameter change from a drawing artifact. Existing phase-one host validation and remaining product roadmap work are not complete solely by passing these UI checks.
