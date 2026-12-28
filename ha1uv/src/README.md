# Tempest HA1UV source code

This folder is the complete source of **Tempest HA1UV v1.1.0** (build P003U, the HA1UV port of Tempest HA1G v1.1.0, build P003): the add-on code that
runs on the radio, and the scripts that hook it into the stock firmware. It builds the exact file the
[web flasher](https://tempitor.github.io/Tempest/flasher/) produces, byte for byte.

There is no manufacturer firmware here. You supply your own stock file, the same one the flasher
asks for: **`HA1UV_V1.01.14.002_20260422.bin`** (V1.01.14.002) from the
[Ailunce HA1UV software page](https://www.ailunce.com/Supports/HA1UV/Software). Every script checks the
sha256 of its input and refuses anything else.

## Build

You need Linux, macOS or WSL with:

- Python 3.9 or newer, and `pip install keystone-engine pillow capstone unicorn`
- clang, ld.lld and llvm-objcopy (LLVM 14 or newer; on Debian/Ubuntu `apt install clang lld llvm`)

Then:

```sh
cd ha1uv/src
./build.sh /path/to/HA1UV_V1.01.14.002_20260422.bin          # writes out/HA1UV_V1.01.14.002_P003U.bin
./build.sh /path/to/HA1UV_V1.01.14.002_20260422.bin out --test   # also runs the emulator checks
```

The script checks the stock file, builds each stage, and verifies the default image against the released
SHA-256 `357aba015e97891c0e777cdf21c5e3819e7b5d688bfb7cf659865257ae3e082f`. The source build
requires matching compiler output to reproduce those exact bytes. The web flasher verifies the
published bytes using its embedded release patch. With `--test`, the script runs the patched
code through the Unicorn CPU emulator.

The built `.bin` contains Retevis firmware, so keep it to yourself; share the source or a patch instead.
To flash it, use the web flasher on the stock file (it builds the same image), or any YMODEM tool
with the radio in update mode (hold PTT + SK1 at power on).

## Current LCARS build

Build `out/HA1UV_Tempest_MDC_Stream_RX.bin` with the supplied Tahoma and Keypress 3 files.
This build includes the LCARS menu and VFO updates, Fast Scan, MDC1200 mute and PTT ID decoding, and USB control.

```sh
TEMPEST_ARTIFACT_NAME=HA1UV_Tempest_MDC_Stream_RX.bin \
TEMPEST_CUSTOM_FONT=tahoma:/path/to/Tahoma.ttf \
TEMPEST_LCARS_KEYPRESS=/path/to/keyok3.mp3 \
TEMPEST_USB_CONTROL=1 TEMPEST_DMR_CAPTURE=0 \
./build.sh /path/to/HA1UV_V1.01.14.002_20260422.bin out --test
```

Install this file with the direct flasher in factory update mode. When the radio
is running, close CHIRP and disconnect the flasher from the programming port
before running these commands using Python with pyserial installed.

```sh
python3 tools/usb_control.py /dev/cu.usbserial-130 status
python3 tools/usb_control.py /dev/cu.usbserial-130 next
python3 tools/usb_control.py /dev/cu.usbserial-130 previous
python3 tools/usb_control.py /dev/cu.usbserial-130 mdc
python3 tools/usb_control.py /dev/cu.usbserial-130 mdc-frames
```

Use the serial port assigned to your cable. Status reports the selected VFO,
frequency and RX/TX state. Next and previous queue the same short key releases
as the Up and Down buttons. Use them from standby. The `mdc` action reads
sync, mute, late detection, captured-frame, and decoded-ID counts, plus the
latest mute timeline and its end reason. The `mdc-frames` action reads the four
most recent frame completions in capture order. Each record includes the tuned
frequency, FSK IRQs observed during capture, the seven FIFO payload words, how
many words were drained before the finish IRQ, and the decoder result. The
BK4819 matches the last 32 bits of the MDC sync word in hardware before
capturing the 14-byte payload. The deferred decoder tries both FIFO polarities.

For a controlled test, park on a single VFO with MDC Mute enabled and receive
several bursts with a known ID. Read the counters and frames between short
runs so older frames stay available. Leading and trailing tests can identify
different failure modes. Use `tools/mdc_audio_probe.py` to inspect 1200/1800 Hz
tone candidates in a 16-bit PCM WAV recording.

## Experimental MDC tone muting

Add `TEMPEST_MDC_DOS=1` to the build above and use
`HA1UV_Tempest_MDC_DOS.bin` for the artifact name. With MDC Mute on, the
stock receive hooks try the BK4819 single-tone detector near 1200 Hz and
1800 Hz when the DTMF detector is idle. The receive service acts on these
tones only when the BK4819 reports hardware squelch open. This check does
not wait for PL/DPL or the speaker to open. Either tone can start a
per-frequency mute without a packet. The normal hold is 125 ms. A hit with FM audio already
open and a carrier present for at least 750 ms holds for up to 225 ms so the
stock squelch has time to close. The `mdc` command reports which trigger
started the latest hold. Packet sync and the first FIFO word remain fallbacks.
The 32-bit FSK sync arrives 16 bits later than the former 16-bit sync.
The DOS tone trigger and existing hold durations are independent of that
sync timing. The DOS build uses parity correction and skips the separate
single-mark repair search. Tone detection and recovery rates need
verification on the radio.

## Paused DMR receive-audio experiment

The independent `TEMPEST_DMR_CAPTURE` build option remains available for later
testing. In that build, use a single VFO with Band Scope off and tune to an
active, unencrypted conventional DMR channel in narrow FM with RX PL/DPL off.
Turn on Monitor (long press SK2 with the default single-VFO mapping) to bypass
the BK4819 receive audio filters.

Record the accessory speaker output through a radio-compatible audio interface
as a 48 kHz mono WAV, then check for repeated sync and valid DMR frame data:

```sh
ffmpeg -v error -i ha1uv.wav -ac 1 -ar 48000 -f s16le - |
  dsdccx -fr -T3 -i - -o /dev/null -n -M dmr-status.log
```

## How it fits together

| Stage | Files | What it does |
|---|---|---|
| 1 | `tools/build_mon.py` | Monitor opens the squelch on every channel (hook in the RX status poll) |
| 1 | `tools/build_tafr.py` | Talk Around / Freq Reversal show the right frequency (display only) |
| 2 | `tools/vfo3/scope/scope.c`, `glue.S`, `link.ld`, `make_cave_clang.sh` | The add-on: S-meter, band scope, waterfall, 3-VFO screens, Side Key PTT, PTT Delay, Soft Key Bar, live tone tag, Band Scope and Theme pages, themes. Compiled for address 0x73364, after the end of the stock image |
| 3 | `tools/vfo3/scope/build_scope.py` | Appends the compiled add-on and points the stock code at it (radio tick, key handling, main screen, menus) |
| 4 | `tools/vfo3/build_vfo3.py` | Turns on the stock but disabled third VFO (Band C), 4-decimal frequencies, VFO C audio fix, V3 row in the channel list, version string `P003` |
| 5 | `tools/vfo3/logo/build_logo.py`, `logo.c` | Draws the Tempest boot logo in place of the boot picture and blocks CPS boot-picture uploads into that area. The logo shapes come from `tools/vfo3/mock_bootlogo.py` |
| 6 | `tools/vfo3/uv_vfo_count.py` | HA1UV only: sets the VFO count to 3 on an HA1UV radio too (the stage 4 patch only runs when the radio's stored model is HA1G), so the 3-VFO view and Band C work. Radio Information shows `Tempest v1.1.0` (set in stage 4) and the boot logo `v1.1.0 (stock V1.01.14.002)` (stage 5), as on the HA1G |
| | `tools/ha1g_patch.py` | Makes the patch file the web flasher uses (only the bytes Tempest changes or adds), and applies one |

Each patch script lists its patch sites and explains the stock behaviour it changes in its header.
Before writing, it checks a few original bytes at every site, so a wrong input file fails loudly.

`tools/vfo3/font.py` reads the radio's own font tables from your stock file (`HA1UV_IMG`, set by
`build.sh`), so the logo can measure text.

## How it differs from the HA1G source

The HA1G and HA1UV V1.01.14.002 firmwares are the same code apart from one model-specific function
at 0x2bbe0 and a few per-model defaults. Everything after that function sits 16 bytes higher in the
HA1UV, so every flash address in 0x2bbe0-0x73000 used here is the HA1G one plus 0x10, and the add-on
is compiled for 0x73364 instead of 0x73350. Stage 6 is the only HA1UV-only patch.

## Making changes

Edit `scope.c` (or a patch script), then run the stages by hand in the order above; `build.sh`
shows the exact commands. `build.sh` itself stops at the end because a changed build no longer
matches the P003U hash, which is expected. To share your build, make a patch for it:

```sh
python3 tools/ha1g_patch.py make STOCK.bin MY_BUILD.bin --name MYBUILD -o MYBUILD.ha1gpatch.json
python3 tools/ha1g_patch.py apply STOCK.bin MYBUILD.ha1gpatch.json OUT.bin
```

If you share a changed version, the GPL asks you to share its source too. Contributions are welcome,
see [CONTRIBUTING.md](https://github.com/Tempitor/Tempest/blob/main/CONTRIBUTING.md).

## User theme build

In WSL, use the same toolchain as the release build.

```sh
TEMPEST_CUSTOM_THEME=1 TEMPEST_CUSTOM_FONT=native-digits \
./build.sh /path/to/HA1UV_V1.01.14.002_20260422.bin out --test
```

For a local one-bit typeface, install `fonttools` in the build environment and
set `TEMPEST_CUSTOM_FONT=tahoma:/path/to/Tahoma.ttf` or
`TEMPEST_CUSTOM_FONT=verdana:/path/to/verdana.ttf`. Tempest builds each face at
its display size and supplies the original renderer with its own spacing and
equal-width digits. The 8- and 10-pixel labels and soft keys use Stock faces.
Tahoma builds use the supplied face throughout and omit the font picker. Other
experimental typeface builds can switch faces under **Font** and use the
compact LCARS layout to reserve flash space for their fonts. The normal
release build still verifies the upstream P003U hash.

To try Micro Grotesk, install `fonttools` in the build environment and set
`TEMPEST_CUSTOM_FONT='micro-grotesk:/path/to/MicroGrotesk[wght].ttf'`. The
build uses weight 500 by default. Set `TEMPEST_MICRO_GROTESK_WEIGHT=600` or
`700` to compare heavier strokes. Punctuation that is absent from the font
uses stock bitmaps. [Micro Grotesk source and license](https://github.com/eliheuer/micro-grotesk)

Under **Radio Setting → Theme**, highlight **Stock**, **Dark**, **Tactical**,
**LCARS**, or **User** and press **Select** to activate it. On the active row, the key
changes to **Customize**. Stock, Dark, Tactical, and LCARS save their own colors and
switches, and show **(Customized)** if they differ from their defaults.

Choose **Customize** on **User** for the preset picker and the shared User palette.
**LCARS → Customize → Variant** switches between TNG and Titan. TNG is the
default. Each VFO has a full-height lettered rail and matching lighter text.
The selected rail sweeps along the bottom. An active rail flashes white in RX
and red in TX. The status bar shows **SCAN** while scanning and a proportionally
filled battery pill with a charging bolt. Battery fill is green above 60%,
yellow from 30% through 60%, and red below 30%.

The four divider segments retain their palette colors. Menus use the sweeping title bar and show the current page
name. The full-screen RX view follows the receiving VFO. A single VFO can also
use the full-screen TX view.
Set `TEMPEST_LCARS_KEYPRESS=/path/to/keyok3.mp3` and install `ffmpeg` to use
[TrekCore Keypress 3](https://www.trekcore.com/audio/computer/keyok3.mp3) as the
LCARS keypad sound. This uses the existing **Key Beep** switch and plays the
recording through the local speaker after a short settling interval.
The power-on picture shows the Federation seal while LCARS is active, including
when **User** is based on LCARS. The other palettes use the Tempest splash.
**Reset to Defaults** at the end of each Customize page restores the active
theme's colors and toggles after confirmation.

- **Palette (name)** shows the current palette and opens the swatches for the main UI, menus, each VFO, the
  selected and receiving cards, and the top status bar. Its first row cycles
  presets. Editing a swatch switches to **User** and saves your overrides.
  You can switch to a named preset and return to **User** to restore them.
  The first swatch restores the base preset for that color role. The bottom
  row ranges from deep aubergine to pale lilac.
- **Reset theme to...** is inside **Palette**, directly below the preset
  selector. Press **Menu** to replace the User colors with the selected
  palette and activate **User**. Press **Exit** to return to the palette
  without changing the saved colors.
- **Minimal view** shows the channel name, or the frequency in frequency
  mode, and hides the extra VFO labels. **S-meter: Off** reclaims the 16-pixel
  signal strip while leaving the TX power display available.
- In single VFO, a long channel name can wrap to two centered lines at the
  largest size the card can fit.
- **RX/TX screen** is off by default. Turn it on to show the active channel in
  the large 24-pixel face, with two lines for longer names. The status bar
  stays visible. The bottom of the screen shows the receive frequency or
  transmit power. LCARS shows a detected PL or DPL while receive squelch is
  open. Live tone detection runs only when the
  effective receive tone is unset and channel scan is off. Programmed
  receive tones still control squelch. During channel scan, the stock decoder
  keeps its normal dwell when a coded channel might have a carrier. Set Start
  Condition to CTC/DCS in
  the active channel scan list or VFO Scan Set to keep programmed RX tones
  during scan. A channel scan using CTC/DCS requires a carrier and a
  match from the stock tone decoder to start the configured hang timer.
  MDC resumes on uncoded scan channels
  or when scanning ends. The standard full-screen transmit view shows the
  configured transmit tone, accounting for Talk Around and Frequency Reversal.
- **MDC Mute** is off by default. A match on the first 16 sync bits opens a
  mute window at the start or end of a received transmission. The detector
  uses this shorter pattern to catch bursts with a damaged sync word. False
  matches can briefly interrupt speech. The preamble can remain audible
  before the modem locks. The system interrupt services the sync latch
  and modem IRQs every tick while the receiver is active. The first FIFO
  word can also trigger a mute if the sync notification was missed.
  The stock receiver callback can service a pending IRQ between ticks.
  The fast path captures complete frames for ID decoding on the radio
  task. Either trigger holds audio for 125 ms. Dual and triple watch
  keep deadlines by frequency. When the receiver hops away, audio opens
  for the next frequency.
  If it returns before the deadline, it mutes for the remaining time.
  Band Scope pauses its sweeps while MDC is on to stay on channel.
  A complete PTT ID replaces the originating VFO's frequency and channel
  number for ten seconds. On the full-screen RX view it replaces the frequency.
  A newly decoded ID takes over and restarts the timer. The decoder can
  repair an isolated demodulation error or use the packet's parity bits
  to recover an ID, then verifies the result with CRC. A readable ID with an
  invalid CRC is marked with a question mark, such as `MDC:1777?`. Minimalist
  view keeps its metadata hidden. The receiver must stay tuned for the full
  frame to capture the ID.
- **Logging Info** is below **User** on the Theme page. It shows MDC
  matches, FM audio mutes, captured frames, and IDs, including unverified
  IDs. It keeps the eight most recent results. Use Up and Down to
  scroll the results.
- **Main soft keys** hides Menu and Exit on the User main screen by default.
  The physical keys and the menu screens keep their normal behavior.
- **VFO cards** defaults to Floating. It uses the Menu background swatch as
  the main canvas, with rounded corners and a small shadow. It keeps the
  selected and receiving VFO colors. Choose Stock for edge-to-edge cards.
- **Scan LED: Slow flash** lights the LED for about half a second, then
  turns it off for about half a second. Both Stock and Slow flash use full
  LED output during the lit phase. **Scan LED color** applies to both
  settings and supports red, green, and mixtures.
  **Scan speed: Fast** can leave a clearly empty channel after about 60 ms,
  including channels with programmed RX tones. It requires two fresh
  below-threshold RSSI samples and one final check before hopping. Uncoded
  channels can advance at 100 ms if no carrier is present. If an early check
  is inconclusive, the stock 130 ms deadline still applies. The stock
  scanner handles receive holds and PL/DPL matching. Stock scan speed is
  the default.
- The VFO display follows the visited channel during scan. When scanning
  between receptions, LCD updates can send the changed area of the display.

## Theme preview

After building the User firmware, generate a standalone HTML preview with
its matching symbol file:

```sh
python3 tools/preview_themes.py out/<firmware>.bin \
  tools/vfo3/scope/scope_cave.sym out/theme-preview.html
```

The preview runs the firmware color mapping in Unicorn and quantizes it to
RGB565. The demo channel data, fonts and widget drawing are illustrative.

## Named builds and direct flashing

For local builds or CI, set `TEMPEST_ARTIFACT_NAME` to the output filename
and run the existing emulator checks. For example, from `ha1uv/src`:

```sh
TEMPEST_ARTIFACT_NAME=HA1UV_User_Colors_Minimal_Radio-Digits.bin \
TEMPEST_CUSTOM_THEME=1 TEMPEST_CUSTOM_FONT=native-digits \
./build.sh /path/to/HA1UV_V1.01.14.002_20260422.bin out --test
```

A successful named build writes the `.bin` and its `.bin.sha256` manifest.
The stock firmware is the local input.

From the repo root, run
`python3 flasher/build_direct.py /path/to/Tempest-Direct-Flasher.html` once.
Open that HTML file in Chrome or Edge and choose the finished `.bin`. The
page shows the selected file's name, size, and SHA-256 before sending its bytes
over Web Serial. It accepts descriptive filenames and can be reused for later
builds without regenerating the page.

## License

GPL-3.0-or-later, copyright Tempitor. See
[LICENSE](https://github.com/Tempitor/Tempest/blob/main/LICENSE) and
[NOTICE](https://github.com/Tempitor/Tempest/blob/main/NOTICE).
