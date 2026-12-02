# Recovering an FM-1

In order of preference.

## 1. M-Flasher + your full backup (main path)

The AC791N's mask ROM has a USB download mode that no firmware can break. M-Flasher uses it.

1. Enter download mode. Use whichever works:
   - Firmware still runs: hold **OCT−** + **OCT+** for 5 s, or `tools/flash.sh download-mode`.
   - m-bootloader installed: hold **REC** while switching on (or **PLAY** for its recovery menu,
     which opens by itself when the firmware does not start).
   - Neither of those: the stock bootloader cannot enter download mode from the keys. Go to 3.
2. `tools/flash.sh restore backups/<first-backup>/<image>.bin`, or
   `tools/flash.sh stock FM-1.fwsc` with M-VAVE's official package.

## 2. m-bootloader MIDI mode

With m-bootloader installed, its MIDI mode takes an installer from a browser (Felucca's web
installer, for example) with no firmware running. It can also make a full backup.

## 3. Last resort: FM-1 Transporter (RP2040 on the USB lines)

[FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter) (MIT) reads and writes the
flash through a small RP2040 board wired to the FM-1's USB data lines. Use it when the unit cannot
reach download mode over its own USB connection.

Wiring for a **Seeed XIAO RP2040** (recommended):

| XIAO | FM-1 |
| --- | --- |
| D6 (GP0) | USB D+ |
| D7 (GP1) | USB D− |
| GND | GND |

**Do not connect VBUS**: the FM-1 runs on its battery.

1. Flash the Transporter UF2 for the XIAO: hold BOOTSEL, plug it in, copy the UF2 to `RPI-RP2`.
2. Get `wl82loader.bin` from [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool). It is not
   bundled with Transporter.
3. Use the web app at <https://kurogedelic.github.io/FM-1-transporter/web/> (Chrome or Edge), or the
   CLI (needs `pyserial`):

   ```
   python3 tools/fm1t.py --loader wl82loader.bin info
   python3 tools/fm1t.py --loader wl82loader.bin dump rescue-dump.bin
   python3 tools/fm1t.py --loader wl82loader.bin write --package FM-1_vNN.fwsc --ref backups/<first>/<image>.bin --write
   ```

   Without `--write` it only checks. If there is no working firmware, run `fm1t.py rekey` first,
   then switch the FM-1 on.
4. Transporter only writes `0x4000–0x93000`. Power-cycle the FM-1 afterwards.

## What we never do

- Write the boot area (0–0x4000) except through M-Flasher's bootloader action.
- Flash without a backup made in the same session.
- Lose the first backup: it holds this unit's factory data.
