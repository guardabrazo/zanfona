# Installing Zanfoña

Zanfoña installs on an **M-VAVE FM-1** with [M-Flasher](https://github.com/jvitkauskas/m-flasher)
(MIT). M-Flasher talks to the AC791N's built-in USB download mode, so it works even when the
firmware on the unit is broken. Installing firmware is at your own risk.

## 1. Get M-Flasher

Download it from <https://jvitkauskas.github.io/m-apps/flasher/>. On macOS the app is not signed:
the first start needs right-click > Open. The command line is the same executable:

```
/Applications/M-Flasher.app/Contents/MacOS/M-Flasher info
```

`tools/flash.sh` finds it there, or on `PATH` as `m-flasher`, or through `MFLASHER=/path`.
On macOS it asks for your password (it needs root for USB): use a local Terminal, not SSH.

## 2. Put the FM-1 in download mode

Connect it with a USB **data** cable, then use any of these:

- Running M-VAVE firmware, Felucca or Zanfoña: `tools/flash.sh download-mode` (or M-Flasher's
  DOWNLOAD MODE button). It sends SysEx `F0 22 24 35 7D F7`.
- Felucca or Zanfoña running: hold **OCT−** and **OCT+** for 5 s.
- With m-bootloader installed: hold **REC** while switching on.

## 3. Back up the whole flash first

```
tools/flash.sh backup
```

This writes the 1 MiB image and its `.json` into `backups/<date-time>/`, with `SHA256SUMS` next
to them. Keep the first backup forever, and somewhere outside this folder too. It is the only
copy of this unit's factory data (calibration, Bluetooth address).

## 4. Install

```
tools/flash.sh install build/zanfona.fwsc
```

The script:

1. shows the package's SHA-256 and the unit's state;
2. makes a fresh backup;
3. asks you to type `flash`;
4. runs `m-flasher firmware PKG --restart`. M-Flasher checks that the package is for an FM-1 and
   decrypts with the unit's chip key. It shows the plan (only what changes), asks for a typed
   `yes`, writes, and verifies every write.

The unit's boot area (bootloader) is never written by a firmware install.

## Returning to the official firmware

Do either of these:

- **Official package:** download M-VAVE's FM-1 `.fwsc` (V15 or V16), then
  `tools/flash.sh stock FM-1.fwsc`.
- **Your backup:** `tools/flash.sh restore backups/<first-backup>/<image>.bin`. This puts back
  exactly what was on the unit before Zanfoña.

## Optional: m-bootloader

[m-bootloader](https://github.com/jvitkauskas/m-bootloader) (MIT) replaces the stock bootloader
and adds the following:

- **REC at power-on:** download mode.
- **PLAY at power-on:** a recovery menu.
- A checksum check before it starts the firmware.
- MIDI mode for browser installers.

It boots Felucca-family images (Zanfoña is one) unaltered. It only touches the 16 KiB boot area,
which firmware installs never write, so it does not conflict with Zanfoña's layout.
Use **2.x**: 1.2 left the CPU at 320 MHz instead of 360, about 11 % slower.

Install it with M-Flasher's "Install m-bootloader", or `m-flasher bootloader`. To put the stock
bootloader back: `m-flasher bootloader --stock FM-1.fwsc` (official package).

If anything goes wrong, see [RECOVERY.md](RECOVERY.md).
