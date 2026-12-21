# MASHINA VST — FL Studio 9 x86 development

This branch is an independent, staged port of **MASHINA v1.0** for a native
32-bit Windows VST 2.4-compatible instrument. It neither changes nor replaces
the x64 VST3/CLAP prototype on `dev/initial-vst3-build`.

## Milestone 2: firmware panel prototype (0.2.0)

The native Win32 editor draws the real 240 × 240 firmware LCD, exposes all
14 panel buttons, seven encoders, MASTER and the 27 panel keys. It uses
the firmware's original menus and per-instance engine rather than a duplicate
parameter model. Click +/−, scroll or drag the encoder controls. Shift-click
a button to hold it while operating another control, and click it again
to release. The piano keys also act as the firmware's project and menu keys.
Closing the editor releases held inputs.

This is the first interface candidate. In the event that FL Studio suspends
processing while stopped, disable smart disable or start playback to service
the panel's input queue. The generic host parameters remain independent
track-1 control requests and are not yet synchronized back from the panel.
Opening the panel does not itself change presets or activate additional tracks.
Verify six-track editing and routing manually; complete DAW state, compatible
file import/export and persisted USER/project storage have not yet been implemented.
Do not rely on this build to preserve unsaved patches after closing the DAW.

## Milestone 1: playback prototype (0.1.0)

- Actual firmware source, MIDI receiving code, factory library and DSP — not a new implementation of the sound engines.
- No FM1, firmware package, USB connection, CLAP dependency or emulated chip required.
- Factory slots 33–128 and FULL / 22K / 11K available via two generic host parameters on track 1.
- Stereo output. The firmware runs at its original 44.1 kHz internally.
- Instance-local firmware state using ahead-of-time compiled WebAssembly module memory. The distributed DLL is native x86 machine code; no browser or Wasm VM is required.
- The first resampler is continuous linear interpolation; 44.1 kHz is a direct, no-conversion path.
- **Milestone 1 limitations:** there was no custom editor, six-track mixing/routing editor, USER/project/backup import/export, complete DAW snapshot state, host sync, or finished automation support. This is an audio/lifecycle test, not a production release. Hardware-only controls and Bluetooth/USB transport are out of scope.

## Try the candidate

1. Open the [Actions workflow](../../actions/workflows/windows-vst2.yml) on this branch.
2. Download **mashina-fl9-vst2-x86-prototype** from a run with both jobs successful. If there is no successful run, there is no verified DLL yet.
3. Unzip and place only `MASHINA.dll` in your FL Studio 9 VST plugin folder (keep the source and notices separately). Rescan instruments, then add MASHINA.
4. Start at 44.1 kHz audio and a 512- or 1024-sample buffer. Play a few notes in the Piano Roll. Open the MASHINA panel, or use the Fruity Wrapper's parameter list to access Factory preset (33–128) and Synthesis rate (0=FULL, 1=22K, 2=11K).
5. Try presets, then 22K and 11K with all keys released. Repeat at 48 kHz, with a second plugin instance, and after stop/restart. Report crashes, white noise, note cuts, crackle, latency and CPU usage.

Only the native core, normalizing/resampling behavior, DLL structure and minimal Windows host tests are automated; the actual FL Studio 9 host must be validated manually.
The candidate artifact is uploaded before Windows smoke testing solely to transfer it to the Windows runner. Use the final **prototype** artifact, not the candidate.

## Development plan

1. Audio baseline: Win32 DLL detection, stable MIDI playback and instance isolation. Test all 10 engines and three quality modes; measure latency and CPU under sustained load, including multiple instances.
2. Native editor prototype (LCD and panel controls): confirm it opens in FL Studio 9 and the real firmware menus respond.
3. Full runtime state and project persistence: encode bounded, versioned snapshots combining NOR contents and the real unsaved flat-project capture APIs; confirm restore without stale notes and malformed chunk rejection. Do not rely solely on delayed firmware autosave.
4. Refine the native editor and host parameter synchronization. Publish all synthesis, mixer, effects, EQ, modulation and macro controls; remove or disable physical-device-only functions.
5. Six tracks, MIDI channels/layers/splits/zones and rate fallback. Compare with the same firmware presets and test dense chords.
6. USER banks, all 27 projects, and compatible preset/project/MFB import/export. Reuse the firmware's validation/codec paths rather than inventing a new device backup format.
7. Host automation, high-quality sample conversion, offline rendering, timing and stress validation. Finalize ZIP and install instructions after testing on FL Studio 9/Windows 10.

Build provenance and licensing: [PROVENANCE.md](PROVENANCE.md).
