# MASHINA SAMPLER FL9 build provenance

## Pinned inputs

| Source | Commit | License |
|---|---|---|
| MASHINA DRUM SAMPLER firmware | `1302585ad499fae2f287c9300814156835770a63` | GPL-3.0-only, with listed third-party notices |
| DISTRHO Plugin Framework | `4238e1c7f0351bbe488d79f0899c540543ac7583` | ISC; its clean-room VST2 interface uses BSD-2-Clause notice |
| WebAssembly Binary Toolkit | `3e826ecde1adfba5f88d10d361131405637e65a3` (1.0.36) | Apache-2.0 |

Emscripten 3.1.64 creates a self-contained module using the original firmware's
`web/emu/felucca_web.c` and generated data. The module has no imports. WABT
`wasm2c` turns it into C with one module instance structure and memory per plugin
instance. MinGW i686 compiles that generated code and runtime into native machine
code. DPF supplies the VST2 instrument host boundary. Using a 32-bit integer
for a pointer-sized host callback argument is essential on x86; the build applies
an explicit narrow patch to the pinned clean-room header (int64_t -> intptr_t).
The tested DLL is a self-contained native binary, not a WebAssembly interpreter.

The original `mashina-vst` main branch is only an initial README. Its previous
working x64 VST3 experiment is on `dev/initial-vst3-build` at
`27c6f12c74273d6fe1639445da7afbb408223dcd`. That branch repackages Joakim
Eriksson's MIT-licensed FM1 chip emulator. It is unaffected by this port.

## Licensing

Steinberg stopped offering its VST2 SDK and new license agreements in October
2018. The VST2-compatible boundary here uses DPF's independently implemented
interface, not Steinberg SDK code. See DPF's LICENSING.md and the included
Xaymar BSD notice. This does not establish a right to use Steinberg logos or
make broad legal assurances; obtain appropriate legal review before publishing.

MASHINA is based on JIANT and Felucca. See firmware LICENSING.md for all original
credits and notices, including FM6's Apache-2.0 MSFA, the fonts and CMU dictionary.
This port and combined plugin are GPL-3.0-only. Distribution includes the license
and corresponding source with build scripts, pinned source dependencies,
generated headers and native-translation inputs. No official M-VAVE firmware is
bundled or required. No Steinberg VST2 SDK files are included.

Links:
- https://github.com/MishaMashinaMM/mashina-sampler
- https://github.com/DISTRHO/DPF/blob/main/LICENSING.md
- https://github.com/Xaymar/vst2sdk
- https://github.com/WebAssembly/wabt/tree/1.0.36/wasm2c
- https://forums.steinberg.net/t/vst-2-sdk-discontinued/201774

FL9 milestone 3 also patches only the pinned DPF VST2 get/set chunk dispatch via `scripts/patch_dpf.py`, using the bounded MASHINA-specific binary state packet. The supplied source archive includes the patched wrapper. The VST3 branch is unchanged.

The SAMPLER port derives from the tested synthesizer FL9 branch at
`2c66db8b1baf1fd1f8aff7353709d747f13eeb45`. It uses the sampler firmware's
unified drum/sampling core, genuine boot, panel and MSB restore, and the
original 32-sound starter generator. The synthesizer and VST3 branches are
unchanged. MSB1 is tested against the sampler Web Library's independent
JavaScript encoder and the firmware's exact preflight and restoration code.
