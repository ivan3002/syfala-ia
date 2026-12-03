# PYNQ-Z2 Port – Summary of Changes So Far

Goal: add the **TUL PYNQ-Z2** (Zynq-7020, `xc7z020clg400-1`, on-board **ADAU1761** codec) as a new
`BOARD=PYNQ` target in Syfala. Most of the work reuses the **Zybo Z7 (Z10/Z20)** path, because the
board uses the same Zynq-7000 / Cortex-A9 processing system.

Current status (2026-12-03): **audio out and audio in both work.** `examples/faust/440volume.dsp`
plays a 440 Hz tone on the HP+MIC jack (commit 7), and `examples/cpp/templates/bypass.cpp`
passes LINE IN through to HP+MIC (commit 8). Conditions: an Ethernet cable plugged into a live
network (see commit 6), SW0/SW1 down, and for Faust targets the patched Faust compiler. See
[Open issues](#open-issues--next-steps) for what's left.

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

### 5. `c90f92c` (2026-11-26): "board now boots, audio codec successfully initialised but still no sound"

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
(An acknowledged write doesn't prove the codec *applied* it, though. See open issue 1.)

The `device: 3359556` number is not real data. It comes from a `println` bug, described under
"Findings" in commit 6.

The register values (shared with Genesys) look consistent with the PYNQ clocking:
- `R0 = 0x03`: core clock on, MCLK input = 512 × fs, PLL bypassed. With MCLK = 24.576 MHz from
  `clk_wiz_I2S`, that gives fs = 48 kHz.
- `R15 = 0x00`: codec serial port is a slave (the FPGA is I2S master).
- `R16 = 0x00`: 64 BCLK per frame, which matches the I2S transceiver.

The `linux/audio.cpp` path has **not** been updated for PYNQ (bare-metal only for now).

---

### 6. (2026-12-02): data pins, headphone enable, floating switches

| File | Change | Why |
|---|---|---|
| `source/constraints/pynq-z2.xdc` | **Swapped the I2S data pins:** `internal_codec_sd_tx` F17 → **G18**, `internal_codec_sd_rx` G18 → **F17** | Checked against the PYNQ-Z2 board file (`board.xml`): G18 = `sdada_out` (dir `out`, FPGA → codec DAC) and F17 = `sdata_in` (dir `in`, codec ADC → FPGA). Before the swap, the FPGA drove its audio onto the codec's output pin, and the DAC input was wired to an FPGA input. Confirmed in the bitstream's `main_wrapper_io_placed.rpt`. |
| `include/syfala/arm/codecs/ADAU1761Reg.h` | `R29` (left headphone volume) `0b11100110` → **`0b11100111`** | Bit 0 of R29 is **HPEN** (headphone output enable), which covers both channels. `0xE6` left it off, although the comment next to it says `0xE7` was intended. PYNQ's own ADAU1761 driver uses `0xE7`. On PYNQ-Z2 the HP jack is the only output (the line outputs aren't wired to a jack). |
| `source/constraints/pynq-z2.xdc` | Added `PULLDOWN true` to `switches[2]` (Y18) and `switches[3]` (Y19) | PYNQ-Z2 has 2 slide switches; Syfala reads 4. SW2/SW3 were on unconnected header pins and floated (LD2/LD3 flickered). **SW3 = 1 puts the ARM into "hardware" control mode**, reading controls over SPI from a PCB1 controller board that doesn't exist. SW2 selects the audio-input mux. With the pull-downs, both read 0: software (UART) control and the on-board codec input. Confirmed in the IO report (`PULLDOWN`) and on the board (LD2/LD3 dark). |

#### Findings (no code change in this repo)

- **Faust 2.89.5 crashes in Syfala's `-mem3` mode** on any DSP with a UI control
  (`ASSERT : TypingVisitor : variable 'fControl' has Typed::kNoType`). Its `-mem3` output also
  calls `faust_wrap_sub/add/mul` without defining them. Both were patched locally in `~/faust`
  (`compiler/generator/code_container.cpp`, `compiler/generator/c/c_code_container.cpp`) and
  built to `~/faust/build/bin/faust`. Use it with
  `FAUST=$HOME/faust/build/bin/faust syfala ...`. A stock Faust install will bring the crash back.
- **A failed Faust run leaves a half-written `build/syfala_ip/syfala_ip.cpp`.** `make` then treats
  it as up to date, and Vitis HLS fails with "unterminated conditional directive". Delete the
  file after any Faust failure.
- **The 125 MHz `board_clk` (H16) is unstable without an Ethernet link.** On PYNQ-Z2 this clock
  comes from the Ethernet PHY. With no cable, `clk_wiz_sys_clk` loses lock and `rst_global`
  resets the whole PL while the ARM keeps running. Symptoms: LD4 flickers then goes dark, DONE
  stays on, LRCLK (PmodA JA7) drops out, and the UART log stops after "Application ready" with
  no reboot. **With a cable to a live router or PC, it's stable.** A permanent fix is to clock
  `clk_wiz_sys_clk` from the PS's `FCLK_CLK0` instead of H16 (not done yet).
- **Timing is not met: WNS −7.055 ns, 48 endpoints**, all on `sys_clk → clk_I2S`. These are the
  2 × 24-bit audio samples handed from the Faust IP to the I2S transceiver. No Syfala board XDC
  has a CDC exception for this crossing, so it's most likely the same on Zybo. It's a data-path
  CDC and can't cause the PL resets above. It's left as is for now.
- **`println` in `include/syfala/utilities.hpp` is broken:** it passes a `va_list` to
  `xil_printf` as a regular argument. Every `%d` prints the same junk number (`3936788`,
  `3359556`, ...) and `%s` prints garbage (`'U'`). Fix: use `xil_vprintf`.
- **LD4 colours are reversed** compared with Zybo (the XDC maps `rgb_led[0..2]` = R/G/B pins in
  the opposite order). On PYNQ: green = OK, **cyan** = warning (mute/bypass), **blue** = error,
  **red** = waiting. Cosmetic: swap `rgb_led[0]` and `rgb_led[2]` to fix it.
- **Switches:** SW0 up = mute and SW1 up = bypass (silence for a DSP without inputs). Both must be
  **down** for output. **PROG** clears the PL (everything stops); **SRST** reboots and reloads
  from SD.
- **PmodA probe points** (I2S clocks mirrored as `external_codec_*`): JA7 = LRCLK (U18, 48 kHz),
  JA9 = BCLK (W18), JA10 = MCLK (W19, ~24.6 MHz). Do **not** jumper Pmod pins by hand: pin 6 is
  3.3 V, next to GND on pin 5. An accidental short made the board reset.

---

### 7. `9adbeed` (2026-12-03): "First sound out" (first audio on PYNQ)

| File | Change | Why |
|---|---|---|
| `source/arm/baremetal/arm.cpp` | Under `#if SYFALA_BOARD_PYNQ`, right after `DSP::set_arm_ok(&dsp, true)`: (1) wait 10 ms, then **re-run `ADAU1761::initialize()`**; (2) wait 100 ms, wait for `control_block` = RELEASE, then **call `control(..., force = true)` again** | **(2) is the fix that brought audio.** Reading the IP's AXI-Lite registers back showed the Faust IP running (`control_block_o_vld = 1`) but holding `arm_control_f = 0x00000000`, while the ARM's own `fControl[0]` was `0x3F800000` (1.0). The volume written by the boot-time forced `control()` never stuck, so the IP multiplied the tone by 0. Re-sending it after `arm_ok` gave `arm_control_f = 0x3F800000` and audible output. **The root cause is not confirmed.** Possibly the PL isn't fully out of reset at that point at boot (its 125 MHz clock comes from the Ethernet PHY). The 100 ms delay matches the timing of the debug build where this was shown to work. **(1):** `i2s_rst = !arm_ok` holds the I2S clock wizard in reset, so the first codec init runs without MCLK. A read-back after the re-init showed every register correct. (Commit 8 confirmed the re-init **is needed**.) |
| `include/syfala/arm/codecs/ADAU17xx.hpp`, `source/arm/baremetal/modules/audio.cpp` | New `ADAU17xx::regread(bus, codec_addr, reg, &value)`: a single-register I2C read (2-byte sub-address write, then a 1-byte read with a repeated start) | Used during debugging to read back the codec registers. Not called any more, but kept as a helper. |
| `source/bd/modules/transceiver_i2s.tcl` | **DEBUG:** `i2s_transceiver_0/sd_ch0_ch1_tx` also connected to `syfala_out_debug0` (U19 = **PmodA JA8**) | Lets you scope the I2S data sent to the codec, next to LRCLK on JA7. It showed a flat line before fix (2). Harmless, but remove it when it's no longer needed (that needs a bitstream rebuild). |

Debug results that cleared the rest of the chain (debug build, now removed from `arm.cpp`):
- ADAU1761 register read-back after init: R0, R15–R17, R22, R24, R29, R30, R35, R36, R58, R64,
  R65 and R66 **all matched** the written values.
- The IO report confirms MCLK (U5), BCLK (R18), LRCLK (T17) and data (G18) are driven outputs.
- `SW0..3 = 0 0 0 0`, so the switch pull-downs from commit 6 work.
- The scope on the HP jack showed a click when the amp powered up, then a flat line. JA8 (I2S
  data) was flat too: the FPGA was sending zero samples, which is consistent with volume = 0.

---

### 8. (2026-12-03): C++ targets, audio input works

| File | Change | Why |
|---|---|---|
| `source/arm/baremetal/arm_minimal.cpp` | Under `#if SYFALA_BOARD_PYNQ`, right after `DSP::set_arm_ok(&x, true)`: wait 10 ms, then **re-run `ADAU1761::initialize()`** (same as commit 7, item 1). Added the `ADAU17xx.hpp` and `sleep.h` includes. | `arm_minimal.cpp` is the default ARM main for C++ targets, and it didn't have the commit 7 fixes. `examples/cpp/templates/bypass.cpp` was **completely silent** without this, and **works** with it (LINE IN → HP+MIC). This confirms the ADAU1761 must be configured while MCLK is running, so the first init (before `arm_ok`, with the I2S clocks held in reset) doesn't take effect. No control re-send was added: bypass has no control registers, and `arm_minimal.cpp` has no control path. |

The bypass test also validates the **audio input path** end to end: LINE IN → codec AUX inputs
(R4–R7, 0 dB) → ADC → serial out (R59) → F17 → I2S transceiver → IP → G18 → DAC → HP.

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

> **Caveat for C++ targets (`TARGET_TYPE=cpp`):** the PYNQ fixes after `arm_ok` are only in
> some ARM mains:
>
> | ARM main | Codec re-init | Control re-send |
> |---|---|---|
> | `arm.cpp` (Faust targets) | yes (commit 7) | yes (commit 7) |
> | `arm_minimal.cpp` (default for C++ targets) | yes (commit 8) | n/a (no control path) |
> | Example ARM files passed with `--arm-target` (e.g. `examples/cpp/templates/delay-arm.cpp`, `gain-control-arm.cpp`) | **no** | **no** |
>
> Example ARM files still configure the codec and write IP registers (control values, DDR
> `mem_zone` addresses) **before** `arm_ok`. Without the codec re-init they will be **silent**
> (confirmed with bypass in commit 8). They may also lose their boot-time register writes
> (commit 7). Fix: add the same `#if SYFALA_BOARD_PYNQ` block after `DSP::set_arm_ok()`, and
> re-send any IP registers written before it.
>
> Suggested C++ test order (each is a full rebuild; Ethernet cable in, SW0/SW1 down):
> 1. ✅ `examples/cpp/templates/bypass.cpp`: LINE IN → HP. **Works** (commit 8). This validated the
>    audio input path.
> 2. `examples/cpp/templates/gain.cpp`: the same path with processing in the IP.
> 3. `examples/cpp/templates/delay-hls.cpp` + `--arm-target examples/cpp/templates/delay-arm.cpp`:
>    first test of **DDR memory** over HP0. `mem_zone` is written before `arm_ok` (see above).
> 4. `examples/cpp/fir/fir.cpp`: heavier compute load (timing and resources on the 7020).
>
> Skip `osc-synth`: its ARM side uses OSC (`lo_server`) and signals, so it's Linux-only.

1. **Find the root cause of the lost boot-time control write** (commit 7). The re-send after
   `arm_ok` works around it. Worth checking whether it goes away once the PL clock no longer
   depends on the Ethernet PHY (item 2). Don't use `simple-sinewave.dsp` for tests: it hard-codes
   `SR = 1250000`, so its pitch is wrong at 48 kHz.
2. **Make the PL clock independent of the Ethernet link:** drive `clk_wiz_sys_clk` from the PS's
   `FCLK_CLK0` on PYNQ (see commit 6 findings). Until then, keep an Ethernet cable plugged into a
   live network.
3. **Remove the JA8 debug probe** (`transceiver_i2s.tcl`, commit 7) at the next bitstream rebuild.
   (The ADAU1761 re-init after `arm_ok` turned out to be necessary; see commit 8.) A cleaner
   long-term fix would be to configure the codec once the clocks run in `Audio::initialize()`
   itself, instead of patching every ARM main.
4. **`CONTROLLER_TYPE` is still `PCB1`.** That's harmless now that SW3 is pulled down (software
   control), but a PYNQ default without a hardware controller would be cleaner.
5. Cosmetic issues:
   - `expr: syntax error: unexpected argument '0'` during `make` comes from `Makefile:94`
     (`expr $(MULTISAMPLE) \> 0` with `MULTISAMPLE` unset). It's harmless. Set `MULTISAMPLE=0` to
     silence it.
   - The blank lines and offset text in the UART output come from the `\033[2K` escape code and
     `\n` without `\r`.
   - LD4 colour order (see commit 6 findings).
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
- `include/syfala/arm/codecs/ADAU1761Reg.h`
- `include/syfala/arm/codecs/ADAU17xx.hpp`
- `source/arm/baremetal/arm.cpp`
- `source/arm/baremetal/arm_minimal.cpp`
