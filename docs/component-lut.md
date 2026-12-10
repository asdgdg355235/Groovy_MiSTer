# Groovy native component correction

The `feature/component-3d-lut` branch starts at analog-triggers revision `6d7aaa9d5fa95fa9e9764ade0525f90867e70f19`. The three shared LUT modules match the Template implementation. The command numbers, byte layout, CRC, vertex order and interpolation arithmetic are defined in the [MCL3 v1 specification](https://github.com/asdgdg355235/Template_MiSTer/blob/12d966dd0dd081ef5b4052246a165313835a5a30/docs/component-lut-v1.md).

## Signal path

`Groovy.sv` drives `CLK_VIDEO` from the reconfigurable core PLL. The checked-in PLL's nominal output is 82.753648 MHz. `ce_pix` selects new source pixels. `video_mixer #(640, 0, 1)` enables RGB gamma before scan doubling. The shared HPS_BUS high bit masks the gamma enable only while the native YPbPr correction is active. The VGA scanline and OSD stages precede the LUT. Composite and YC retain their existing encoders.

The LUT issues a sample every video clock, including repeated core pixels. The native wrapper has seven register stages compared with three for the original component encoder. The difference at the nominal clock is approximately 48.34 ns. The Groovy `sys/vga_pwm.v` output register adds one more edge in the six-bit GPIO path, even with PWM off. While correction is active the low SDIO bits, HSync, VSync, CSync and DE receive the same final delay. The original Pr/Y/Pb pin order, blanking and sync-on-green selection apply.

Groovy's raster counts and field parity feed `rtl/hps_ext.v` from the core, upstream of VGA scanlines, OSD and the output LUT. The frame-skip decisions, status snapshots, controller forwarding and LZ4/UDP services keep their original inputs. There is a fixed output offset between those counters and the DAC. No extra scanline or frame is queued.

With PWM enabled, a six-bit channel increments when the two-bit phase is less than the byte's two low bits, unless the six-bit code is already 63. HSync or CSync resets phase to 3. Use the PWM profile only on the six-bit connector with the Groovy OSD PWM setting on. Use PWM off on an eight-bit adapter.

## Build both ARM executables

The base repository is `psakhis/Main_MiSTer`. The build pins `0272823a66cb7c601256406a2e80e8c6b2e93e13` and overlays this branch's `hps_linux/src` into two fresh directories. Its `user_io.h`, `shmem.cpp` and `support.h` match the overlay base blobs. The overlay supplies the branch-specific menu, controller, input, networking and Groovy sources. The XDP build takes the Linux UAPI headers and libelf from the overlay. Each variant compiles its own objects. The build script only writes local output.

On x86-64 Linux with Git, Make, tar and curl installed, run the following from this checkout.

```sh
tool=gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf
curl -fLO "https://developer.arm.com/-/media/Files/downloads/gnu-a/10.2-2020.11/binrel/$tool.tar.xz"
echo "102825ae56c9e00142d06f35d2bdd3299edb6060e84a275a25b095e66fd3fc2a  $tool.tar.xz" | sha256sum -c -
tar -xf "$tool.tar.xz"
export PATH="$PWD/$tool/bin:$PATH"
JOBS=4 ./hps_linux/build-component.sh "$PWD/build-arm"
sha256sum build-arm/MiSTer_groovy*
```

| Executable | SHA-256 from two clean local builds |
| --- | --- |
| MiSTer_groovy | `ce7641bc341804712c31d0f15d975f02bb6ec9cb55e738b2f95571728c0713dd` |
| MiSTer_groovy_XDP | `6d1f5aba71da15ab48ae38072f05b730c2150cfe1771b3568e2e910552be4549` |

Both files are stripped ARM EABI5 Linux executables. The matching copies are in `hps_linux/` and `hps_linux/src/`. The existing XDP kernel, BPF object and libelf runtime requirements still apply. See [the Groovy installation notes](../hps_linux/readme.txt).

## Install and activate

1. Compile the FPGA locally from this branch with `quartus_sh --flow compile Groovy`. `Groovy.qsf` enables both `MISTER_DEBUG_NOHDMI=1` and `MISTER_COMPONENT_LUT=1`. Inspect Fitter and TimeQuest before putting the RBF on the MiSTer. The checked-in historical RBFs predate this feature.
2. Put the locally verified core in the usual core directory and copy the matching ARM executable to `/media/fat/`. Keep the existing `[Groovy]` entry in `MiSTer.ini` with `main=MiSTer_groovy`, or select `main=MiSTer_groovy_XDP` on an XDP installation. Set the analog video mode to `vga_mode=ypbpr`.
3. Copy the converter's `.mcl` file to `/media/fat/gamma/`. Open **Video Processing**, choose **Select .mcl file**, and select the file. Selection validates and enables the LUT. **Component 3D LUT** toggles it, and the file row can select a replacement. Each core saves its selected path and enable state under `config/<core>_component.cfg`.
4. A disabled table restores the original gamma preference. The menu hides the component controls on a core that does not return the v1 signature. A failed transfer leaves the native path bypassed. A reset invalidates the active table. Reloading the core reapplies the saved selection through the loader.

## Verification

The converter's `tests/component_rtl.py` compiles the production C++ parser and uploader into a host trace generator. The SystemVerilog bench replays those transactions on separate 10 ns and 14 ns clocks and checks all 36 interpolated bits. It covers wrong CRC, short chunks, invalid offsets, early commit, reset, activation, continuous pixels, bypass, blanking and field timing. Groovy's PWM bench compares each registered pin code against a phase model.

```sh
iverilog -g2012 -s component_pwm_tb -o /tmp/component-pwm tests/component_pwm_tb.sv sys/vga_pwm.v
vvp /tmp/component-pwm

git clone https://github.com/psakhis/Main_MiSTer.git /tmp/component-main
git -C /tmp/component-main checkout --detach 0272823a66cb7c601256406a2e80e8c6b2e93e13
g++ -std=c++14 -Wall -Wextra -Werror -I/tmp/component-main -Ihps_linux/src \
    hps_linux/src/component_config.cpp hps_linux/src/component_file.cpp \
    hps_linux/tests/component_config_test.cpp -o /tmp/component-config
/tmp/component-config /path/to/component.mcl
```

On hardware, verify that progressive and interlaced rasters retain lock while loading and toggling. Scope the first and last active pixels and sync-on-green against a color bar pattern. Check the low-bit wiring with PWM off on an eight-bit adapter. Check analog trigger travel, keyboard/mouse forwarding, raster acknowledgements and the selected UDP/XDP mode during streaming. Measure black, gray ramps, primaries and white on the actual component input before assigning physical color accuracy to either LUT.
