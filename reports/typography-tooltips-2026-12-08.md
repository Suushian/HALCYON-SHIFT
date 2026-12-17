# Typography and tooltip refresh

- Added embedded IBM Plex Sans Regular and Medium, replacing painted reference labels with editable JUCE text and applying the typeface to the main panel, value boxes, buttons, combo box, popup menu, waveform and advanced panel. It is local to the editor, not the host's global look-and-feel. Native file chooser dialogs remain system-styled.
- Replaced default hover help with a rounded, dark, amber-accented control guide. It uses the same embedded typeface, wraps long text and positions itself inside the editor near screen edges. The normal 600 ms delay and control behaviour are unchanged.
- The font's SIL OFL 1.1 license is included in the VST3 bundle as `Contents/Resources/IBM-Plex-OFL.txt`; provenance and license are recorded under `plugin/assets/fonts/`.
- No DSP, parameter, project-state or plug-in identifier changes.

## Verification

Windows CI, code commit `3745a4b`: https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48405427444 — plugin and DSP jobs passed. Tests confirm embedded faces, slider value-box font, tooltip look-and-feel inheritance, edge positioning, wrapping, background rendering, existing controls and packaged font license. Linux default tests 8/8 and syntax compilation passed. CI produced main and tooltip snapshots, but this sandbox cannot retrieve the artifact from its storage host, so the actual Windows render has not been manually reviewed here.

- Test VST3: https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48405427444/artifacts/16336313305
- UI snapshots: https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48405427444/artifacts/16336138715

Test in FL Studio with normal and high-DPI scaling: hover over each knob and text box, check that the popup stays inside the editor and remains legible, edit values, open/close Advanced, inspect the mode menu and reopen the editor. Real-host usability and visual approval are still pending.
