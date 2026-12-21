# MASHINA SAMPLER — FL Studio 9 (VST2 x86)

A native 32-bit Windows VST2 instrument based on the actual
[MASHINA DRUM SAMPLER firmware](https://github.com/MishaMashinaMM/mashina-sampler)
(main commit 1302585ad499fae2f287c9300814156835770a63). Separate instrument
from MASHINA Synth, no hardware required. Version 0.1.0.

## Install and play

1. Download the **mashina-sampler-fl9-vst2-x86** artifact from the successful
   build on branch `dev/fl9-sampler-vst2-x86`.
2. Extract the ZIP and copy **MASHINA-SAMPLER.dll** into FL Studio 9's
   configured VST plugins folder. Rescan plugins.
3. Open MASHINA SAMPLER as an instrument. The factory starter bank and kit are
   installed automatically. Start with MIDI notes 36–51, channel 1 for G1,
   channel 2 for G2 (change each group's channel in GLO).
4. Click panel controls; drag/scroll encoders or click their −/+ halves.
   Shift-click a button to hold it, click it again to release. The native
   firmware LCD and LED feedback are used. SEL switches group, SEQ opens
   the sample browser, PLAY auditions, LFO opens the sample-name grid, REC
   opens MIDI CC macros.

## Full musical backup exchange

- **IMPORT MSB**: select a hardware-compatible MSB1 file. Replace all
  eight USER kits, shared sample bank (32 samples), live performance,
  routing, mixer, FX and macros in just this instance. The import is
  validated in a fresh candidate; a failure retains the previous instance.
- **EXPORT MSB**: export the same musical records as the FM1 Web Library,
  including unsaved live edits. Copy the file into the root
  `MASHINA-DRUM-SAMPLER` folder of a FAT32 USB stick and restore it using
  the hardware's GLO → USB STORAGE menu. Back up the device first.
- To bring a hardware setup into FL Studio, use its matching Web Library's
  BACKUP tab and **Export USB Backup (.MSB)**, then IMPORT MSB in the VST.
- The MSB format intentionally excludes global hardware settings,
  Bluetooth pairings and master pot position. MSB import retains the VST's
  master value and initializes its other device preferences to defaults.
  FL project chunks additionally preserve virtual preferences and master
  value. Audio samples are embedded; no external paths are required.

## Scope and checks

32 sample slots, two 16-pad groups, A/B layers, per-pad edits, EQ and FX,
eight kits, 64 CC macros and the original firmware's 60-layer adaptive
ceiling. Independent plugin instances. The sample bank has the same
490,496-byte PCM8 capacity and supported sample rates as hardware; no
hardware-specific radio/USB/storage functions are implemented on the PC.
Use the Web Library to assemble custom sample collections and export MSB
for import; direct WAV/SMP loading is not in this version.

The AOT backend uses 44.1 kHz internally, as the hardware does; the host
adapter handles other rates via streaming linear interpolation. No claim
of identical latency to FM1 or sustained maximum polyphony on every PC.
No generic preset/rate controls from the synth: use the real sampler
panel and MIDI CC. FL Studio 9 testing on the user's laptop is still
required. Automated checks run native source tests, the unmodified Web
Library MSB encoder, maximum-sized and empty sample bank round-trips,
state packet tests, and an actual 32-bit Windows VST2 host smoke test.

See [PROVENANCE.md](PROVENANCE.md) for pinned sources and build details.
GPL-3.0-only, with accompanying dependency notices.
