# Harmonic Thread for Schwung

Harmonic Thread uses the same sample-free synth engine and banks as the desktop instrument. It contains 128 Factory sounds, 128 General MIDI instruments and eight General MIDI kits. Each Signal Chain instance has independent audio, edits and Set recall.

In Schwung Manager, use **Modules**, then upload `harmonic-thread-module.tar.gz`. On Move, open Schwung Signal Chain and choose **Harmonic Thread** as a sound generator. To play kits from the pads, use a chromatic layout in the octave covering MIDI notes 35 through 81. An external MIDI controller can play those notes directly.

## Move controls

- Turn Jog to change presets within the current bank. Click or press Menu to browse the three banks or open the editing menus.
- Hold Shift and turn Jog on the home screen to change the eight-knob page. Touch a knob to hear the parameter and its current value. Hold Shift while turning for fine adjustment.
- In a menu, Jog moves focus. Click opens a menu or enters editing. Jog changes the value while editing. Click again or press Menu to finish. Shift and click speaks help for the selected item.
- In **Drum pads**, assign a percussion sound to any MIDI note and edit its tuning, decay, colour, level, pan and choke group. In **MIDI parts**, turn on General MIDI and choose an instrument for any of the 16 channels.
- Bank Select followed by Program Change on the same MIDI channel selects a sound. Bank 0 plays General MIDI, including kits on channel 10. Bank 8192 selects Factory sounds. In the Signal Chain slot, set **Receive Channel** to **All** and preserve incoming MIDI channels if you need multiple parts.
- Complete GS rhythm assignments and XG Part Mode messages can select multiple drum parts when the host forwards SysEx. The MIDI parts menu follows the assignment.
- Save the Set to retain knob settings, MIDI part selections and drum-pad edits. On Schwung versions that offer the native **My Presets** menu, you can also save reusable sounds there.

## Build

Use Python 3 and Zig with the JUCE revision in [Building Harmonic Thread](../BUILDING.md) and Schwung's `src/host/plugin_api_v1.h`. The target is 64-bit ARM Linux with glibc 2.34. Build outside the source tree.

```text
python Schwung/build.py --juce path/to/JUCE --abi path/to/schwung/src/host --out path/to/build --test
```

The `--test` option adds a separate ABI executable, which accepts the path to `dsp.so`. It is for running on Move or a compatible ARM Linux host. The archive contains the native module and its UI, help and license files.

When replacing the installed binary with a later build, restart Schwung after saving the Set. The module frees its instances when closed and keeps the shared runtime code mapped until the host exits.
