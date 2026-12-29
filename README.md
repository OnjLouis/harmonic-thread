# Harmonic Thread

Harmonic Thread is an algorithmic MIDI synthesizer from OnjMusic. It grew out of the keys, chords, bass, and percussion in Andre Louis’s “Sing with me.” The original sounds open the Factory bank. The rest of the bank ranges from springy basses and struck metal to slow noise textures and synthetic drum kits.

[Download the plug-ins](https://github.com/OnjLouis/harmonic-thread/releases/latest)

## Plug-in formats

- Windows x64 has VST3, CLAP, and a legacy VST2-compatible DLL for hosts such as foobar2000 with a compatible MIDI component.
- macOS on Apple silicon has Audio Unit (AUv2), VST3, and CLAP. Use the AU in Logic directly or the VST3 inside Komplete Kontrol.

On Windows, put the complete VST3 bundle in `C:\Program Files\Common Files\VST3`, the CLAP file in `C:\Program Files\Common Files\CLAP`, or the legacy DLL in the folder your host scans for VST2. On macOS, put a complete bundle in the matching folder under `/Library/Audio/Plug-Ins` (`Components`, `VST3`, or `CLAP`). Install the format your host uses, then rescan in that host. To update, replace the old bundle at the same path.

The plug-in works offline and synthesizes all sounds locally. It needs no sample library, account, or companion process.

## MIDI drum parts

In desktop plug-ins, GM, GM2, GS Reset and XG System On start with drums on channel 10. Roland GS Use for Rhythm Part and Yamaha XG Part Mode messages can switch any of the 16 channels between melody and drums. After XG System On, selecting bank MSB 127 or 126 followed by a program change requests a drum kit. Returning that part to bank 0 and sending a program change restores melody. XG single-part bank and program messages also select the corresponding GM sound. Yamaha-specific variations and effects are approximated or ignored. Each drum channel can use a different kit. A program change selects a sound on that channel and leaves the assignment in place. The host must pass SysEx through to the plug-in. These messages select Harmonic Thread sounds, without emulating a Roland or Yamaha sound set.

## Signed desktop updates

Keep the complete Update folder together. You need Python 3.9 or newer, with the Python launcher on Windows or OpenSSL on Mac. Quit hosts before confirming. Open **Update Harmonic Thread.cmd** on Windows or **Update Harmonic Thread.command** in Finder on Mac. The updater checks the signed manifest and package size and SHA-256. It replaces only installed formats and shows each rollback archive. To restore, quit the host, move the replacement aside and extract its previous.zip in the original folder.

For a custom Windows VST2 path such as a foobar2000 instrument folder, keep the Update folder beside the DLL. Alternatively pass **--directory** and the quoted folder path once per custom folder. Use **--check** to verify the available release without changing anything. System-wide folders may require administrator rights. The NKS bank and Schwung module are separate.

## Ableton Move and Schwung

In Schwung Manager, open **Modules**, choose **Install Custom Module**, and paste the repository URL below.

```text
https://github.com/OnjLouis/harmonic-thread
```

You can also upload `harmonic-thread-module.tar.gz` from the [Schwung release](https://github.com/OnjLouis/harmonic-thread/releases/latest). Choose **Harmonic Thread** as a sound generator in a Schwung Signal Chain slot. All 128 Factory sounds, 128 GM instruments and eight GM kits are included. [Move controls and setup](Schwung/README.md)

## Playing and editing

Choose a preset in the plug-in or use the OnjMusic NKS pack with the VST3. Tab and Shift+Tab move between controls. Arrow keys change a focused choice or value. Press Enter on a numeric control to type its value, or F1 to read help for the focused control. Alt+Page Up or Alt+Page Down changes control page on Windows. Use Option with those keys on macOS.

The same built-in presets are available in every format. In the desktop plug-ins, Open preset and Save preset read and write portable `.htpreset` files for sharing settings and custom kits. On Move, the Set saves instrument edits, and Schwung’s My Presets menu can save reusable sounds.

## MIDI banks and program numbers

General MIDI enables 16 independently addressable parts. Bank 0 selects the 128 GM programs, with the eight GM rhythm kits on channel 10. To select any of the 128 Factory sounds, send CC0 with value 64 and CC32 with value 0, then send Program Change on that channel. Selecting this bank also enables the 16-part MIDI mode when needed. Factory kits can play on any part. Factory pitched sounds can play on channel 10.

In QWS, select bank **8192**. Use programs 1–128 in a one-based program list. The corresponding raw MIDI values are 0–127. The bank latches when Program Change arrives. Send CC0 and CC32 with value 0, followed by Program Change, to return the part to GM. Live MIDI bank selection depends on the host forwarding Bank Select and Program Change to the plug-in.

[Factory programs in MIDI order](FACTORY-PROGRAMS.md)

## Source and licence

Harmonic Thread is distributed under the GNU Affero General Public License version 3. See [the licence](LICENSE), [third-party notices](THIRD-PARTY-NOTICES.md), and [build instructions](BUILDING.md).
