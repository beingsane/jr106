# Jr-106

**A Roland Juno-106 for the M-VAVE SMK-37 Pro**, by **FLM Firmware Lab** (Fabio Lopes Music) — free, open-source custom firmware (GPL-3.0-only).

Jr-106 turns the SMK-37 Pro into a dedicated Juno-style instrument: one polyphonic voice modelled on the
Juno-106 (DCO with saw, pulse/PWM, sub-oscillator and noise; 4-pole VCF; 4-position HPF; ENV/GATE VCA; LFO)
and the famous chorus I / II / I+II, with the knobs, faders and pads laid out like the Juno's panel.

> **Status:** beta (v0.5). Tested on an SMK-37 Pro. The Elite and MKE-P37 builds are untested.
> Installing custom firmware is **at your own risk**. Keep a backup of your flash, and keep M-VAVE's stock
> package (V016) at hand to go back.

## Features

- **256 factory patches**: groups **A/B**, the Juno-106's 128 factory patches; groups **C/D**, the Juno-60's
  (from the factory tape) — all with their full names
- **U group**: your own edited sounds (WRITE with the BT button)
- **Knob pages** (pad 1): VCF (orange), DCO (red), FX (blue: volume, reverb, delay, drive)
- **Faders**: ADSR. **Pads**: RANGE, GROUP, PULSE, SAW, chorus OFF / I / II / I+II, LFO TRIG, HOLD, ARP
- Arpeggiator, sequencer, reverb, delay and distortion (from Felucca)

## Install

1. Update the SMK-37 Pro to M-VAVE's stock firmware **V016** first.
2. Download `jr106-smk37-pro-vX.Y.fwsc` from [Releases](../../releases).
3. Install it with the installer described in [SMK37.md](SMK37.md) (Chrome or Edge, USB).
4. To go back: install M-VAVE's stock V016 package for your model.

## Build from source

Jr-106 builds like Felucca for the SMK-37 (see [BUILDING.md](BUILDING.md) and [SMK37.md](SMK37.md)):

```sh
git clone --recurse-submodules https://github.com/fabiolopesmusic/Jr-106.git
cd Jr-106
FELUCCA_SLICE=0 FELUCCA_JUNO=1 BOARD=smk37 ./build.sh
```

The Jr-106 sources are `firmware/src/eng_juno.c` (the voice), `firmware/src/juno_chorus.c` (the chorus),
`firmware/src/juno_tables.h`, `firmware/src/juno_patches.h` (the patches) and `firmware/src/jr106.c`
(the panel and the screen). Everything else is Felucca, with the changes listed in [NOTICE-JR106.md](NOTICE-JR106.md).

## Credits

Jr-106 stands on the work of others — thank you:

- **[Felucca](https://github.com/hugelton/Felucca)** by Leo Kuroshita ([Hügelton Instruments](https://hugelton.com)) —
  the firmware Jr-106 is built on (GPL-3.0-only)
- **Felucca's SMK-37 port** by M. Geisler ([genkigenki](https://github.com/genkigenki/Felucca)) —
  the SMK-37 hardware layer (GPL-3.0-only)
- **[Ultramaster KR-106](https://github.com/kayrockscreenprinting/ultramaster_kr106)** by Karl LaRocca and
  David Mansfield — the voice model's constants, the chorus and the factory patch data (GPL-3.0)

The full list, including every library, font and sample set Felucca uses, is in [CREDITS.md](CREDITS.md).
Licences: [LICENSING.md](LICENSING.md), [LICENSE](LICENSE) and [LICENSES/](LICENSES/).

## Licence

Jr-106 is free software: GPL-3.0-only. You can use, study, change and share it under the terms of the
[GNU General Public License, version 3](LICENSE). It comes with **no warranty**.

## Trademarks

Roland, Juno, Juno-60 and Juno-106 are trademarks of Roland Corporation. M-VAVE and SMK-37 are trademarks of
their owner. Jr-106 is an independent project, not affiliated with, endorsed by or supported by Roland, M-VAVE,
Hügelton Instruments or the KR-106's authors.
