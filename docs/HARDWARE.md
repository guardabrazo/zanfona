# FM-1 hardware facts for Zanfoña

Every row says where the fact comes from. **Source** = read in code (Felucca 1.8.4 at `a099e11`,
felucca-bsp `9670b5d`, M-VAVE `fm1_open`, M-Flasher, m-bootloader). **Measured** = seen on our unit.
**TO VERIFY** = not established yet; how we will establish it is given.

Paths below are relative to this repo; `bsp/` = `firmware/bsp/`.

## MCU

| Fact | Value | Status / source |
| --- | --- | --- |
| Part | JieLi **AC791N** (WL82 family), pi32v2 CPU | Source: m-bootloader `docs/SPEC.md:5`; `tools/fm1pkg_make.py:30` (`UFW_CHIP = b"AC791N"`) |
| Cores | 2 (CPU0 + CPU1 worker) | Source: `bsp/chip/fm1_cpu1.h:9`. CPU1 is beta; misreads shared RAM on some units (`fm1_cpu1.h:22-25`, `src/main.c:179-187`). Zanfoña will not depend on it. |
| System clock | **360 MHz** (HSB 180, LSB 60) under the stock bootloader and m-bootloader ≥ 2.0 | Source: `bsp/chip/fm1_clock.h:5-7`, m-bootloader SPEC §3.2. Felucca never sets the clock (the bootloader's stays). m-bootloader 1.2 left 320 MHz (11 % slower, `fm1_clock.h:8-10`). TO VERIFY on our unit: read with the cycle counter against TIMER4. |
| FPU | **Single-precision FPU very likely; double is software** | Source: JieLi's AC79 SDK builds WL82 apps with `-mcpu=r3 -mfprev1` (`apps/demo/demo_matter/board/wl82/Makefile:74-75`). With those flags the toolchain's clang emits inline FP instructions for `float` mul/add/div/convert and a library call for `double`; without them (Felucca's flags, `tools/build.py:42`) all float is soft-float library calls. **TO VERIFY on device (Phase 3):** a benchmark built with `-mcpu=r3 -mfprev1` runs a float MAC loop without a fault, and its cycles per op. Felucca's engines are fixed-point by policy (`firmware/engines/README.md:4`). |
| CPU erratum | 32×32→64 multiplies inlined next to 16-bit loads can leave a register one bit off: keep such multiplies in `noinline` helpers | Source: `bsp/docs/CPU.md:3-8` |
| SRAM | ~512 KiB map `0x01C00000–0x01C80000`; app: RAM 72 KiB @ `0x01C08000`, POOL 360 KiB @ `0x01C1A000`, RAMTEXT 24 KiB, NOINIT ~15 KiB | Source: `firmware/app.ld:16-20`. Unmodified Felucca uses `.data+.bss` 62,356 B of 73,728 and pool 326,236 B of 368,640 (our build log). |
| Flash | 1 MiB SPI NOR (Puya P25Q80H `0x856014`, or UCUN UC25HQ80 `0xB36014` on units sold from late 2026) | Source: m-bootloader SPEC:16, `m-flasher/src/boards.rs:7`, M-Flasher `docs/development.md` "Tested". TO VERIFY: `m-flasher info` on our unit shows which chip. |
| Code runs | XIP from flash (`0x02000120`, 0x8DFBC) + RAMTEXT for hot code | Source: `firmware/app.ld:16-20`. Hot DSP loops should go in `.ram_text` (flash cache misses would cost the audio ISR). |

## Audio

| Fact | Value | Status / source |
| --- | --- | --- |
| Path | ALNK0 (I2S) → external codec, double-buffered DMA | Source: `bsp/boards/fm1/fm1_audio.h:3`. Codec part TO VERIFY (not in source). |
| Format | stereo int32, 24-bit left-justified; engine mixes Q15, `OUT_SHIFT 7` | Source: `fm1_audio.h:5`, `src/audio.c:11` |
| Sample rate | **44,117.6 Hz** (24 MHz / 544); nominal 44.1 kHz | Source: `src/audio.c:9` (`DAC_TICKS 544u`); M-VAVE `fm1_open/app/board/fm1_audio.h:19` (`44118U`). The DSP core must take the rate as a parameter (tune with 44117.6). |
| Block size | **128 frames** per half-buffer (2.9 ms), rendered in sub-blocks of 32 | Source: `src/core.h:15` (`HALF_FRAMES 128`), `src/audio.c:131-135` |
| Audio interrupt | DMA half-buffer IRQ `fm1_alnk0_irq`, priority 3. TIMER5 (input scan, USB) is priority 4 and nests inside the render | Source: `src/audio.c:112,164`, `src/main.c:16` |
| CPU measure | TIMER4 ticks per half vs. the half's duration, averaged into `song.cpu_q8`, console `cpu_pct` | Source: `src/audio.c:142-145`, `src/console.c:199` |
| Reference loads | ANALOG SAW LEAD 8 voices 17 %; ADPCM ORGAN 8 voices 54 % | Source (measured by Felucca): `src/eng_adpcm.c:17-22` |

## Display

| Fact | Value | Status / source |
| --- | --- | --- |
| Panel | ST7789V-class, **240×240**, RGB565, 1.54" | Source: `src/lcd.c:3,123` |
| Bus | SPI1: PC9 CLK, PC10 DO, PC7 CS, PC8 D/C; backlight PA2 active low | Source: `bsp/boards/fm1/fm1_lcd_hw.h:3-4` |
| Bus speed | **12 MHz** (LSB 60 MHz / (4+1)) | Source: `src/lcd.c:11`. Full frame = 240×240×16 bit = 921,600 bit → **~77 ms ≈ 13 fps max** for full-screen redraws; dirty rects are mandatory. Whether a faster divider works is TO VERIFY (Phase 4). |
| Pushing | No framebuffer: draw into an off-screen strip, blit by polled DMA; lazy per-element redraws | Source: `src/lcd.c:4-8`, `src/gfx.c:3-4`, `src/ui.c:5-6` |

## Controls

### Panel layout (Felucca's `docs/controls.jpg`)

```
 LEFT GROUP (2x2)              SCREEN        RIGHT ROW
 [MASTER pot] [SELECT enc]                   [KNOB1] [KNOB2] [KNOB3] [KNOB4]
 [PRESETS enc][ALGORITHM enc]                FX SCL ENV LFO EDIT GLO
 [OCT-][OCT+]                                HOME SAVE ARP SEQ PLAY REC
 ===================== 27-key keybed F3..G5 =====================
```

So the left group is **three encoders plus the MASTER potentiometer**, not three encoders in a row.

| Fact | Value | Status / source |
| --- | --- | --- |
| Encoders | 7 | Source: `bsp/boards/fm1/fm1_input.h:173` |
| Matrix encoder index → printed label | SELECT = 0, ALGORITHM = 1, **PRESETS = 6**, KNOB1–4 = 2, 3, 4, 5 | Source: `src/panel.c:28` (comment: "printed labels"). Felucca calls the label table a best guess except PLAY/REC, and offers HARDWARE CALIBRATION (hold OCT− and OCT+ at power-on). TO VERIFY with the debug stream (Phase 1). |
| Crank (left, default) | **PRESETS, matrix encoder 6**: the leftmost encoder (bottom-left, under the MASTER pot) | Confirmed by Federico 2026-12-02 (the matrix index is still to be checked on hardware). |
| Crank (right) | KNOB4, matrix encoder 5 | Derived. TO CONFIRM. |
| MASTER | A pot, not an encoder: ADC channel 4 on PB6 | Source: `bsp/boards/fm1/fm1_adc.h:4` |
| Encoder wiring | Read through the key matrix: A/B on two adjacent columns, row PA0 (encoders 0–5) or PB7 (encoder 6, alone on its row) | Source: `fm1_input.h:177-188` |
| Encoder read now | Polled from TIMER5 at 10 kHz, one matrix column per tick, so a given encoder pin is sampled once per **11-tick frame ≈ 1.1 ms**. Decoded once per frame with the stock tables, rounded to whole detents, good to ~300 clicks/s. No edge timestamps. | Source: `fm1_input.h:13-44`, decoder `fm1__frame()` `fm1_input.h:383-436`, API `fm1_enc_take()` |
| Pulses per detent | **4 quadrature transitions per detent**; the knob rests in one state | Source: `fm1_input.h:31-33` ("M0g" measurement) |
| Detents per turn | **24** (so 96 quadrature edges per turn) | Measured: counted by hand on our unit, 2026-12-02 (PRESETS). The edge logs will confirm it. |
| Acceleration | Not in the driver; a UI option (MENU > KNOB ACCEL, off by default) | Source: `src/ui_input.c:480-491` |
| Keys | 27 note keys F3..G5 (ids 14..40) + 14 buttons (ids 0..13), 11×6 diode matrix behind 2×74HC595 (PA4 SER, PA3 SRCLK, PA1 RCLK), rows PA0, PA5–PA8, PB7 | Source: `fm1_input.h:6-9,172-193` |
| Key debounce | press after 2 frames, release after 8 | Source: `fm1_input.h:134-135` |
| Buttons (matrix id) | OCT− 0, OCT+ 1, FX 2, SCL 3, ENV 4, LFO 5, EDIT 6, GLO 7, HOME 8, SAVE 9, ARP 10, SEQ 11, PLAY 12, REC 13 | Source: `src/panel.c:27` (PLAY/REC measured; rest best guess) |
| MENU button | **None.** Felucca opens its menu by holding HOME | Source: `docs/controls.jpg`. Zanfoña: hold HOME = MENU; MASTER pot = master volume (agreed 2026-12-02). |
| Key LEDs | One single-colour LED per key/button, multiplexed with the matrix columns (LED lines PH6, PH9, PA9, PA10); **not addressable RGB**. Dim glow exists (`fm1_led_dim`, ~1/30 brightness). PLAY has a second, green LED. | Source: `fm1_input.h:8-9,40-47,243-250,779-780`, `src/ui_input.c:29-30`. Colour TO VERIFY. |

## Timers

| Fact | Value | Status / source |
| --- | --- | --- |
| µs timebase | TIMER4 free-running from 24 MHz: 41.7 ns resolution, wraps every 178.9 s. `fm1_ticks()`, `fm1_micros()`, `FM1_TICKS_PER_US 24` | Source: `bsp/chip/fm1_time.h:3-35` |
| System tick | TIMER5 10 kHz (input scan, USB poll at 2 kHz, `fm1_ms`) | Source: `bsp/chip/fm1_timer.h:3,7`, `src/timer5.c` |
| Cycle counter | `fm1_perf_cycles()` reads `C0_TL_CKCNT` (`0x1EEE218`) | Source: `bsp/chip/fm1_perf.h:25`; marked "not verified on hardware". TO VERIFY in the Phase 3 benchmark. |

## Implication for the crank driver (Phase 1)

Today each encoder pin is sampled only every ~1.1 ms, so edge timestamps would have ~1.1 ms jitter.
At 5 turns/s with D detents per turn there are 20·D edges/s (e.g. D = 20: 400 edges/s, 2.5 ms
apart), so 1.1 ms quantisation is a large fraction of an edge interval. Plan: give the crank's two
columns their own sample slots in the TIMER5 scan (the crank sampled on every tick, or every
second tick, at 0.1–0.2 ms), and stamp each transition with `fm1_ticks()`. Encoder 6 (PRESETS) has
its own row (PB7), which makes it cheap to read on every tick without disturbing the key scan.

## USB, download mode, packages

| Fact | Value | Status / source |
| --- | --- | --- |
| Download mode, keys | Hold OCT− + OCT+ > 5 s → `fm1_enter_uboot()` (writes `"usb_update_mode"` to the boot mailbox at `0x01C7FD80`, resets) | Source: `src/main.c:199-226`, `bsp/chip/fm1_sys.h:225` |
| Download mode, MIDI | SysEx `F0 22 24 35 7D F7` on USB MIDI → `usb.uboot_req` → same path | Source: `bsp/chip/usb.c:1104-1141`, `src/main.c:241-251` |
| USB serial (CDC) | `FELUCCA_CDC=1`; console `con_puts` → `cdc_out` ring, drained by `usb_poll()` | Source: `bsp/chip/usb.c:13-16`, `src/console.c:15,30,402` |
| USB MIDI out | `midi_out_try(pkt)` (ISR-safe), SysEx `ota_wire_send()` | Source: `bsp/chip/usb.c:319,1237` |
| Package | `.fwsc`: boot-area stand-in 0–0x4000, app SFC-encrypted with chip key `0x980F`, + `ota.bin` loader. App area ends at 0x93000; VM 0x93000, BTIF 0xE9000, USR 0xEA000 | Source: `tools/fm1pkg_make.py:4-14,28-29,65-68` |
| Identity | `FM-1_900` (dev), `FM-1_9XY` (release X.Y) | Source: `tools/build.py:52,398` |
| M-Flasher acceptance | Model (identity before the last `_`) must be `FM-1`/`MiniFM`; CRCs; ≤ 1 MiB; app decrypts with the unit's chip key; writes 0x4000.. only, keeps the unit's boot area | Source: `m-flasher/src/ops.rs:360-401`, `boards.rs:36`. **Verified 2026-12-02:** M-Flasher's test suite (`41a9767`, `src/tests.rs:608-612`) with our unit's backup as `fm1-stock.bin` and our build as `fm1-felucca.fwsc`: `plan_firmware` accepts it, 76/76 tests pass. |

## Measured on our unit

From the first full backup (M-Flasher 0.12.1, 2026-12-02 10:04:35, kept in `backups/`, gitignored):

| | |
| --- | --- |
| Model | FM-1 |
| Bootloader | stock (M-VAVE) at backup time |
| Firmware | FM-1 015 (stock), app checksum OK |
| Flash | `0x856014` (Puya P25Q80H, 1 MiB) |
| Chip key | `0x980F` |
| Backup SHA-256 | `bb5ccea21ce8a3f08508a1104444c928be037cc676280f49df04d7d15c896a11` |
| USB in download mode | VID `0x4C4A` (19530), PID `0x8057` (32855), product `WL80UBOOT1.00` |
