# PYNQ-Z2 Port – Summary of Changes So Far

Goal: add the **TUL PYNQ-Z2** (Zynq-7020, `xc7z020clg400-1`, on-board **ADAU1761** codec) as a new
`BOARD=PYNQ` target in Syfala. Most of the work reuses the **Zybo Z7 (Z10/Z20)** path, because the
board uses the same Zynq-7000 / Cortex-A9 processing system.

Current status (2026-11-26): the bitstream builds, `boot.bin` boots from SD, and **the ADAU1761
now initialises over I2C**. Whether audio actually comes out of the headphone jack is **not yet
verified** (see [Open issues](#open-issues--next-steps)).

---

## Commit history (oldest → newest)

### 1. `05fd065` (2026-10-18): "changes here get toolchain to generate bitstream for pynq"

| File | Change | Why |
|---|---|---|
| `config/boards.mk` | Added `PYNQ` to `BOARD_SUPPORTED` and a new `PYNQ` block: part `xc7z020clg400-1`, board part `tul.com.tw:pynq-z2:part0:` rev `A.0`, `BOARD_CPP_ID := 35`, `AUDIO_CODEC_INTERNAL := ADAU1761`, `AUDIO_CODEC_EXTERNAL_MAX := 0`, same HLS clock period as Zybo (`8.137634`), and the 7020 resource counts (220 DSP, 106400 FF, 53200 LUT, 280 BRAM) | Registers the board with the build system. Reuses the Zybo linker script, since it's the same PS7 CPU. |
| `scripts/application.tcl` | `Z10 - Z20` → `Z10 - Z20 - PYNQ` in 3 switches (arch/domain/proc, FSBL domain, linker script import) | Lets Vitis build the bare-metal app for PYNQ the same way it does for Zybo. |
| `source/bd/modules/base_design.tcl` | Added `PYNQ` to every `Z10 - Z20` switch: DDR/FIXED_IO ports, `processing_system7` IP, AXI memory interconnect, sys_clk config, PS config source, HP0 connections, clocks, and address map | Builds the block design with a Zynq-7000 PS, as on Zybo. (At this point it still sourced **`zybo_ps7.tcl`**. See commit 4.) |
| `source/bd/modules/transceiver_i2s.tcl` | `ncodecs_max 0` for PYNQ; PYNQ added to the `IIC_0` PS connection | No external codecs on PYNQ. The internal codec is controlled over PS I2C0 (routed through EMIO). |
| `source/constraints/pynq-z2.xdc` (new) | Pin constraints for the 125 MHz `board_clk` (H16), 2 switches, RGB LED, 4 LEDs, 4 buttons, and the ADAU1761 pins: `internal_codec_mclk` U5, `IIC_0_sda_io` T9, `IIC_0_scl_io` U9, `internal_codec_sd_tx` F17, `internal_codec_sd_rx` G18, `internal_codec_ws_tx` T17, `internal_codec_bclk` R18, plus `adr0` M17 / `adr1` M18 | Maps Syfala's top-level ports onto real PYNQ pins. Some ports Syfala always creates have no PYNQ equivalent, so they're parked on unused pins to stop Vivado failing on unconstrained I/O: `switches[2..3]`, `external_codec_*`, `syfala_out_debug0..3` (RPi header), and `spi_*` (Arduino SPI header). |

### 2. `322bc1e` (2026-10-18): "first successful toolchain run for pynq"

| File | Change | Why |
|---|---|---|
| `include/syfala/config_common.hpp` | Added `SYFALA_BOARD_PYNQ (SYFALA_BOARD == 35)` and **added board 35 to `SYFALA_BOARD_ZYBO`** | Makes the C++ app follow the Zybo code paths (memory map, GPIO, TUI, etc.) on PYNQ. |
| `source/bd/modules/syfala_ip.tcl` | PYNQ added to the Zybo address-assignment switch | The Syfala IP's DDR address mapping is the same as on Zybo. |

Result: first full run of the toolchain (HLS → Vivado → bitstream → app). Not yet flashed.

### 3. `1724444` (2026-11-04): "added git ignore"
- `.gitignore`: added `NA/*` to ignore a local build/output folder.

### 4. `e64a960` (2026-11-04): "got app to kick start on pynq - audio codec failing to initialise though"

| File | Change | Why |
|---|---|---|
| `source/bd/ps/pynqz2_ps7.tcl` (new, ~550 lines) | A PYNQ-specific `processing_system7` configuration, apparently exported from a PYNQ-Z2 board preset: DDR `MT41J256M16 RE-125` at 525 MHz, 16-bit, with PYNQ trace delays; **UART0 on MIO 14..15**; ENET0, SD0, USB0; FCLK0 = 100 MHz; HP0 + M_AXI_GP0 enabled; I2C0 and I2C1 on **EMIO**; SPI0 on EMIO | The Zybo PS config was wrong for this board: different DDR part and timings, and **UART1** (Zybo) instead of **UART0** (PYNQ). That's why the app couldn't start or print before. With this file the app boots. |
| `source/bd/modules/base_design.tcl` | The PS config switch now sources `pynqz2_ps7.tcl` for PYNQ instead of `zybo_ps7.tcl` | Uses the new PS config. |
| `source/bd/modules/transceiver_i2s.tcl` | PYNQ block that connects `internal_codec_sd_tx`/`sd_rx` directly to `i2s_transceiver_0/sd_ch0_ch1_tx/rx` | `ncodecs_max = 0`, so the generic `foreach_n` loops that normally wire the internal codec's data lines never run. Without this, the codec's SDATA pins were left unconnected. |

Note: `pynqz2_ps7.tcl` contains a duplicated block of `PCW_ACT_*` / `CLK*_FREQ` keys near the top.
This is harmless (the last value wins), but it could be cleaned up.

---

### 5. (next commit, 2026-11-26): codec initialises on PYNQ

| File | Change | Why |
|---|---|---|
| `source/arm/baremetal/modules/audio.cpp` | `#if SYFALA_BOARD_GENESYS` → `#if SYFALA_BOARD_GENESYS \|\| SYFALA_BOARD_PYNQ` before the ADAU1761 init call | `SYFALA_BOARD_ZYBO` includes PYNQ (commit 2), so PYNQ was falling into the Zybo branch and trying to set up the **SSM2603** (Zybo's codec, address 0x1A) instead of the **ADAU1761** at 0x3B. That was the main cause of the init failure. |
| `source/bd/modules/transceiver_i2s.tcl` | In the PYNQ block: create output ports `adr0` and `adr1` and tie both to `vdd33` (logic 1) | The ADAU1761's I2C address pins are wired to FPGA pins on PYNQ (M17/M18 in the XDC). The XDC already constrained them, but no matching ports existed, so the pins were floating and the codec's I2C address was undefined. Both high gives **0x3B**, which matches `IIC_ADAU1761_SLAVE_ADDR_0` in `ADAU17xx.hpp`. |
| `source/arm/codecs/ADAU1761Reg.cpp` | `namespace ADAU1761` → `namespace Syfala::ARM::Audio::Codecs::ADAU1761` | The header (`include/syfala/arm/codecs/ADAU17xx.hpp`) declares `initialize()` in the long namespace, but the `.cpp` defined it in plain `ADAU1761`. Calling `Codecs::ADAU1761::initialize()` would therefore fail to link. |

Result: UART log on the board (booted from SD):

```
[uart] XUARTPS successfully initialized.
[status] Initializing peripherals & modules
[i2c] XIICPS (device: 3359556) successfully initialized at 400000Hz.
[i2c] XIICPS (device: 3359556) successfully initialized at 400000Hz.
[audio] Succesfully initialized on-board device
[xsyfala] XSyfala IP intercom successfully initialized.
[status] Application ready, now running...
```

This is a real success. `ADAU1761Reg.cpp` checks every register write (`REGWRITE` returns
`XST_FAILURE` on the first I2C error), so every write was acknowledged by the codec at 0x3B.

The register values (shared with Genesys) look consistent with the PYNQ clocking:
- `R0 = 0x03`: core clock on, MCLK input = 512 × fs, PLL bypassed. With MCLK = 24.576 MHz from
  `clk_wiz_I2S`, that gives fs = 48 kHz.
- `R15 = 0x00`: codec serial port is a slave (the FPGA is I2S master).
- `R16 = 0x00`: 64 BCLK per frame, which matches the I2S transceiver.

The `linux/audio.cpp` path has **not** been updated for PYNQ (bare-metal only for now).

---

## Building and booting from SD

1. Build everything as usual, then package the boot image:
   ```bash
   make boot BOARD=PYNQ
   ```
   This runs `bootgen` with `scripts/bin_generator.bif` (FSBL + bitstream + `application.elf`)
   and writes `build/sw_export/boot.bin`.
2. Copy `boot.bin` to the root of a FAT32 SD card. On WSL2, `make flash-boot` doesn't work,
   because it expects `/dev/mmcblk0` or `/dev/sda` and WSL2 can't see SD card readers. Copy from
   Windows instead, e.g. `cp build/sw_export/boot.bin /mnt/e/ && sync`, or with Explorer via
   `\\wsl$\...`.
3. Set jumper **JP1** to **SD**, insert the card and power on. The UART console is on the
   micro-USB port at 115200 baud.

Rebuild `boot.bin` after every bitstream or app change.

---

## Open issues / next steps

1. **Audio output not yet verified.** The DSP used so far is `delay-hls.cpp`, a delay effect,
   so with nothing on LINE IN, silence is the expected output. Next test: build
   `examples/faust/440volume.dsp` (a 440 Hz tone at 48 kHz, no input needed) and listen on the
   **HP+MIC** jack. Don't use `simple-sinewave.dsp`: it hard-codes `SR = 1250000`, so its pitch
   is wrong at 48 kHz.
2. **Suspected swapped I2S data pins in `pynq-z2.xdc`.** Currently `F17 (au_dout) → internal_codec_sd_tx`
   and `G18 (au_din) → internal_codec_sd_rx`. The schematic net names appear to be from the codec's
   side: `au_dout` = codec ADC output, `au_din` = codec DAC input. Genesys follows that convention
   (`sd_tx` → `aud_dac_sdata`), and PYNQ's own base overlay reportedly drives G18 as FPGA → codec.
   If so, the FPGA is currently driving the codec's output pin and the codec's DAC input is left
   floating, which would give silence. Proposed fix: `G18 → sd_tx`, `F17 → sd_rx`.
   **Check this against the PYNQ-Z2 schematic before changing it.**
3. **The board booted twice in one log** without a deliberate reset. Check whether it keeps
   restarting, which would point to a crash, watchdog or power issue.
4. If audio is still silent after 1 and 2: review the headphone output bits in R29/R30
   (`HPEN` / `HPMODE`), which were copied from the Genesys config.
5. Cosmetic issues:
   - `expr: syntax error: unexpected argument '0'` during `make` comes from `Makefile:94`
     (`expr $(MULTISAMPLE) \> 0` with `MULTISAMPLE` unset). It's harmless. Set `MULTISAMPLE=0` to
     silence it.
   - The blank lines and offset text in the UART output come from the `\033[2K` escape code and
     `\n` without `\r`.
6. Leftover from commit 4: `pynqz2_ps7.tcl` has a duplicated block of `PCW_ACT_*` / `CLK*_FREQ`
   keys that could be cleaned up.

---

## Files touched for the PYNQ port

- `config/boards.mk`
- `scripts/application.tcl`
- `include/syfala/config_common.hpp`
- `source/bd/modules/base_design.tcl`
- `source/bd/modules/syfala_ip.tcl`
- `source/bd/modules/transceiver_i2s.tcl`
- `source/bd/ps/pynqz2_ps7.tcl` (new)
- `source/constraints/pynq-z2.xdc` (new)
- `.gitignore`
- `source/arm/codecs/ADAU1761Reg.cpp`
- `source/arm/baremetal/modules/audio.cpp`
