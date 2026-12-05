# Building from source

## ESP32 application only

Prebuilt FPGA images are included; Quartus/Supra are unnecessary unless changing
HDL. Use ESP-IDF **v6.0.1** with its ESP32-S3 toolchain, Git, CMake, Ninja, Bash
and Python. ESP-IDF installs the appropriate compiler/Python dependencies:

```bash
mkdir -p ~/esp
cd ~/esp
git clone --branch v6.0.1 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3
. ./export.sh
cd /path/to/retro-fpga-badge
./scripts/build.sh
```

Alternatively set `IDF_PATH` to an existing v6.0.1 checkout and source
`esp-env.sh`. On Windows use the ESP-IDF installer and run the Python packaging
script with IDF's environment; the provided build wrapper assumes Bash.

The wrapper regenerates the original setup ROM, builds `combined/ESP`, and
exports browser images/manifests into `site/`. No system ROM download is needed.
Outputs: `site/firmware/app.bin`, `bootloader.bin`, `partitions.bin`, `storage.bin`,
SHA256SUMS, and `site/{initial,update}.json`.
`storage.bin` is an empty SPIFFS filesystem matching 64-byte object names.

For configuration: `idf.py -C combined/ESP menuconfig`. Preserve the 8 MB flash,
2 MiB app, and shared storage partition geometry for compatible app updates.
Both FPGA images, original Game Boy demo and setup monitor are embedded in app.bin.

## GitHub build

The included **Build firmware** Action uses `espressif/esp-idf-ci-action@v1`
with ESP-IDF v6.0.1. Push the repository or run it manually under Actions.
Download the `retro-fpga-badge-firmware` artifact. It contains an updated `site/`
folder; replace the checked-in site files before publishing those new binaries.
The Pages workflow deliberately deploys the checked-in release, not an
unreviewed CI artifact. FPGA vendor tools are not downloaded by CI.

## FPGA images

Both cores target **AG10KL144H**. Intel part numbers in Quartus projects are
synthesis front-end devices; Supra maps the result to the actual AGM FPGA.
Use Quartus **25.1 Standard/Lite** with Cyclone support and **AGM Supra
2026.03.b0-a052d0a8** (separate vendor installations). Install vendor prerequisites
per their distributions. Optional tests use GCC/G++, Icarus Verilog and Verilator.

```bash
export QUARTUS_ROOTDIR=/path/to/quartus
export SUPRA_ROOT=/path/to/supra
source ./env.sh
# Commands must now be found: quartus_sh, af_setup, af_run.
./starter/scripts/generate_bitstream.sh --name trs80-volume
cp starter/bitstreams/trs80-volume.bin starter/bitstreams/trs80.bin
./gameboy/scripts/generate_bitstream.sh
source ./esp-env.sh
./scripts/build.sh
```

The Game Boy script restores the actual board pin locations after Quartus
synthesis and verifies timing. Both scripts preserve failed intermediate logs
under ignored `ESP/build/` directories. Large vendor tools and binary backups
are not needed in Git. For all stages: `./scripts/build.sh --fpga` with both
IDF and FPGA tools already exported.

Generate Game Boy demo/startup from original source:
`python3 gameboy/scripts/make_roms.py`. Rebuild the ESP app afterward.

## Tests

```bash
./scripts/test.sh
```

Requires GCC and Icarus Verilog. It checks controller decode/mapping/migration,
reconnect matching, backlight policy, and execution of the original setup ROM
in the real TV80/TRS-80 RTL. It also checks firmware-manifest hashes/ranges and
exclusion of commercial system/game images. Browser tests are in `tests/` and
use Python websockets plus desktop Chrome. Their mocked serial transport never
writes a physical device. Historical `*/tests/hardware*.py` need adaptation to
your badge IP and can reset a running emulator; they are not part of this test.
Some original Level II integration tests require a separately supplied ROM.
