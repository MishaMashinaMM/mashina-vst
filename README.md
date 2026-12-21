# MASHINA VST — FL Studio 9 x86 development

This branch is an independent, staged port of **MASHINA v1.0** for a native
32-bit Windows VST 2.4-compatible instrument. It neither changes nor replaces
the x64 VST3/CLAP prototype on `dev/initial-vst3-build`.

## Milestone 4: FM1 ↔ VST complete .MFB transfer (0.4.0)

The editor's top bar has **IMPORT MFB** and **EXPORT MFB**. Those native Windows
file dialogs transfer the same MFB1 full-device format as the firmware's Web
Library: 32 USER presets (including FM6 sidecars), 27 projects, PER6 global
settings and the FPC1 unsaved live performance. Empty slots are part of the
backup. Export captures the current edits without MASHINA SAVE.

- VST to FM1: export a named .MFB file, put it in the MASHINA directory on a
  FAT32 USB stick, then restore via the FM1 GLO → SYSTEM → USB STORAGE menu
  using powered USB OTG.
- FM1 to VST: in FM1 Web Library BACKUP, save a complete device backup and
  export it as .MFB. In the specific VST instance, click IMPORT MFB and choose
  the file. Confirmation explains that its entire musical bank will be replaced.
- The plugin uses the real firmware MFB two-pass validator and commit code
  in a new isolated module. A failed import leaves the prior instance intact.
  Export uses a temporary file and only replaces the selected destination
  after the complete backup was written.
- The actual Web Library JavaScript encoder produces byte-for-byte identical
  backups in CI. Native tests include empty slots, corrupt input and distinct
  saved/unsaved audio settings; Windows tests use the real AOT module.
- MFB is a complete backup, not an individual preset or project. It does not
  carry the analog MASTER pot position, factory sounds supplied by firmware,
  FL Studio automation or transient notes/effect tails. Import preserves
  the VST's local master level; the FM1's physical master pot remains independent.
- Compatible with the exact pinned MASHINA firmware's MFB1/FPC1/PER6 layouts.
  Test on the actual FM1 before relying on a backup, and keep a separate
  known-good original. Other FM1 firmwares and legacy formats are not accepted.

## Milestone 3: independent DAW project state (0.3.0)

- Standard VST2 binary state chunks. FL Studio saves the instance's live
  six-track FPC1 performance (including **unsaved** sound/routing edits),
  current PER6 preferences, master level and complete instance-local virtual
  NOR (all 32 USER presets, FM6 data and 27 project slots).
- Bounded, versioned and checksummed RLE compression; malformed/truncated
  chunks are rejected before replacing the current engine. No raw DSP-memory
  dump, shared files or physical FM1. Active voices, held controls, momentary
  solo and effects tails intentionally start clean after recall.
- Each instance owns its own engine, chunk and editor. Restore builds a new
  isolated engine and swaps it under a short lock; audio never waits for
  compression or restoring another instance. A coincident host save can
  briefly skip a buffer, and the next block releases potentially missed notes.
- Two generic host parameters are preserved without overwriting unsaved
  sound edits from the firmware UI, even when they differ from their displayed
  values. Complete automation synchronization is a later milestone.
- DAW snapshots use a new private VST state format tied to the pinned firmware.
  It is **not** the FM1 .MFB format. Import/export of compatible standalone
  files are covered by milestone 4; migrations for future firmware formats are not yet implemented.

Test on FL Studio 9: add two MASHINA channels, select distinct factory sounds,
edit a parameter or mute/unmute a track, and save the FLP without pressing
MASHINA SAVE. Close FL Studio completely, reopen the FLP, and check both
instances' independent LCD, sounds, rate, mixer, and saved USER/project slots.
Use a copy of an important FLP until actual FL9 state recall is validated.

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
Verify six-track editing and routing manually; complete DAW state was not yet implemented in 0.2.0 (see milestone 3). Compatible
standalone file import/export remains planned.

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
3. Full runtime state and project persistence: now implemented; verify actual FL Studio 9 save/reopen with two or more synth instances before relying on it.
4. Refine the native editor and host parameter synchronization. Publish all synthesis, mixer, effects, EQ, modulation and macro controls; remove or disable physical-device-only functions.
5. Six tracks, MIDI channels/layers/splits/zones and rate fallback. Compare with the same firmware presets and test dense chords.
6. USER banks and all 27 projects: full .MFB import/export implemented in milestone 4. Individual preset/project file transfer remains planned.
7. Host automation, high-quality sample conversion, offline rendering, timing and stress validation. Finalize ZIP and install instructions after testing on FL Studio 9/Windows 10.

Build provenance and licensing: [PROVENANCE.md](PROVENANCE.md).
