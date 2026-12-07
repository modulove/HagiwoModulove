# Hagiwo/Modulove

This is a collection of open source alternative firmwares for Modulove's [Sync LFO](https://modulove.io/synclfo/) and [A-RYTH-MATIK](https://modulove.io/arythmatik/).

Documentation for each alt firmware is available at [https://awonak.github.io/HagiwoModulove/](https://awonak.github.io/HagiwoModulove/). This site also provides the ability to flash the firmware to your module directly from your web browser! No need to compile or upload from the Arduino IDE!

Original open source hardware/firmware and design can be found here:

Hagiwo

* [Euclidean Rhythms](https://note.com/solder_state/n/n433b32ea6dbc)
* [Sync LFO](https://note.com/solder_state/n/n4c600f2431c3)

Modulove

* [A-RYTH-MATIK](https://github.com/modulove/A-RYTH-MATIK)
* [Sync LFO](https://github.com/modulove/CATs-Eurosynth/tree/main/Modules/HAGIWO/Sync%20LFO)

## Modulove fork: ADSR and MultiModeEnv fixes

This is the Modulove fork of [awonak/HagiwoModulove](https://github.com/awonak/HagiwoModulove), based on its release v0.13.0. Only `SyncLFO/ADSR`, `SyncLFO/MultiModeEnv`, one line of `A-RYTH-MATIK/BitGarden` and the build workflow differ from it. All other sketches build byte for byte like Adam's v0.13.0 release files.

**Why.** On the AWSM ENV module (Modulove's envelope module with the A.D.S.R and M.M.E panels) the envelope times were hard to dial in, on the Arduino Nano and worse on the LGT8F328P:

* **ADSR** mapped the knob linearly to 1..5000 ms, so 5 to 100 ms (the useful range for plucks and percussion) sat in the first 2% of the knob travel. **Now:** a cubic law, `t = 1 + 4999 * (k/1023)^3` (5 ms at 10%, 80 ms at 25%, 0.6 s at 50%, 2.1 s at 75%, 5 s at 100%). The old law is still there: build with `-DENV_TIME_LAW=0` (`1` is an exponential 2 ms to 5 s law).
* **MultiModeEnv** has no clock of its own: one table step per loop pass plus a delay, so its speed was set by how long a pass takes, mostly `analogRead()`. Fully CCW was a 16 ms jump, one step up already 160 ms, and the LGT8F328P (ADC 2 MHz, CPU 32 MHz, a pass about six times shorter) was far faster than the Nano at the fast end. **Now:** the time of a complete rise or fall comes from a cubic law and is paced by the clock, so the Nano and the LGT8F328P behave the same: 3 ms to 2.2 s (SLOW: 30 ms to 20.5 s), the maximum times, modes and curves as before. The old law is still there: build with `-DMME_TIME_LAW=0` (on the LGT8F328P it is paced to the Nano's pass length).
* **LGT8F328P knob range.** The lgt8fx core subtracts a gain correction, so a fully clockwise knob read 1016 instead of 1023 (a sustain of 253, a little less than the Nano's 255). Both sketches read their knobs through a small `knob()` helper that adds it back, in the sketch, so libModulove is untouched and stays pinned.
* **Bit Garden chance steps.** `SetProb()` truncated `100 * probability`, and in float 0.53 * 100 is 52.99999, so turning a chance up stuck at 52 % and 58 % and turning it down skipped 53 % and 59 %. **Now:** rounded. All other values are stored as before.

**Build.** `.github/workflows/build_release.yml` builds every sketch for `arduino:avr:nano`, `arduino:avr:nano:cpu=atmega328old` and `lgt8fx:avr:328` (A-RYTH-MATIK: the two Nano variants plus `.reversed`, as upstream) with arduino:avr 1.8.8, lgt8fx:avr 2.0.7 and libModulove at commit `706f9d5d477178405bd4dd5c73ca3b9becc7743b`. A push or pull request builds and uploads the `.hex` files as artifacts; a pushed tag `vX.Y.Z` creates a release with all of them. Release assets are named `<Module>_<Name>.<variant>.hex`, as in Adam's releases.

**Releases.** v0.13.1 (2026-12-07): Adam's v0.13.0 with the ADSR and MultiModeEnv fixes above, tested on the module with a Nano and with an LGT8F328P. [modulove.github.io](https://modulove.github.io) offers the files of the latest release.

## Firmware Development

### Clone the repo and dependencies

```shell
# Clone the HagiwoModulove repository
$ git clone https://github.com/awonak/HagiwoModulove.git
# Install libmodulove from GitHub using the arduino cli.
$ arduino-cli config init
$ arduino-cli config set library.enable_unsafe_install true
$ arduino-cli lib install --git-url https://github.com/awonak/libModulove.git 
# OR optionally clone libmodulove for local development
$ git clone https://github.com/awonak/libModulove.git
$ ln -s `pwd`/libmodulove ~/Arduino/libraries        
```

### Configure Visual Studio Code for your IDE

Required Extensions:

* [Arduino](https://github.com/Microsoft/vscode-arduino)
* [C/C++](https://github.com/Microsoft/vscode-cpptools)

### Configure the Arduino extension

Arduino Board Configuration: `Arduino Nano`

Select Programmer: `AVRISP mkii`

### Additional Intellisense configuration

```text
CMD + Shift + P > C/C++: Edit Configurations (JSON)
```

Within the `Arduino` configuraiton, add `-mmcu=atmega328` to the `compilerArgs` list:

```json
"compilerArgs": [
    "-mmcu=atmega328"
]
```

Next add your Arduino libraries path to the `includePath` list:

```json
"includePath": [
    "${HOME}/Arduino/libraries/**",
    "${HOME}/.arduino15/packages/arduino/hardware/avr/1.8.6/libraries/**"
]
```

To make sure the Arduino extension does not overwrite these changes, update `.vscode/arduino.json` and add the following config:

```json
    "intelliSenseGen": "disable"
```

### Additional User Settings for Arduino extension configurations.

Additional board config for an LGT8F328P Arduino Nano clone

```json
"arduino.additionalUrls": [
    "https://raw.githubusercontent.com/dbuezas/lgt8fx/master/package_lgt8fx_index.json",
],
```

You're now ready to start hacking!

### Third-party Arduino Libraries

* [Adafruit-GFX-Library](https://github.com/adafruit/Adafruit-GFX-Library)
* [Adafruit_SSD1306](https://github.com/adafruit/Adafruit_SSD1306)
* [EncoderButton](https://github.com/Stutchbury/EncoderButton)
* [AVR IO](https://github.com/avrdudes/avr-libc)
* [FastLED](https://github.com/FastLED/FastLED)
* [FlexiTimer2](https://github.com/wimleers/flexitimer2)
