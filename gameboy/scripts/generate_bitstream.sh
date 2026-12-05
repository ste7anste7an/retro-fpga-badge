#!/usr/bin/env bash
set -Eeuo pipefail

usage() {
    echo "Usage: $(basename -- "$0") [--name NAME]"
    echo 'Build the AG10KL144H Game Boy bitstream inside the devcontainer.'
    echo 'Output: bitstreams/NAME.bin (default: gameboy.bin).'
}

name=gameboy
while (( $# )); do
    case "$1" in
        --name)
            if (( $# < 2 )); then
                echo '--name requires an output basename.' >&2
                exit 2
            fi
            name=$2
            shift 2
            ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [[ ! $name =~ ^[a-zA-Z0-9_][a-zA-Z0-9_.-]*$ ]]; then
    echo 'Output name must be a basename using letters, numbers, underscores, dots, or hyphens.' >&2
    exit 2
fi
name=${name%.bin}

for tool in quartus_sh af_setup af_run; do
    if ! command -v "$tool" >/dev/null; then
        echo "Missing $tool. Run this script inside the configured devcontainer." >&2
        exit 1
    fi
done

repo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$repo_dir/ESP/build"
build_dir="$(mktemp -d "$repo_dir/ESP/build/bitstream-XXXXXX")"
temporary_output=
trap 'echo "Bitstream build failed. Logs and intermediate files: $build_dir" >&2' ERR
trap 'if [[ -n $temporary_output ]]; then rm -f -- "$temporary_output"; fi' EXIT

# Preserve relative RTL paths while keeping generated Quartus files in build/.
cp -a "$repo_dir/RTL" "$build_dir/RTL"
mkdir "$build_dir/FPGA" "$build_dir/agm"
cp "$repo_dir/FPGA/board.qsf" "$build_dir/FPGA/"
cp "$repo_dir/FPGA/rtl.qpf" "$repo_dir/FPGA/rtl.qsf" "$repo_dir/FPGA/rtl.sdc" "$build_dir/FPGA/"

echo "Build directory: $build_dir"
cd "$build_dir/FPGA"
quartus_sh --flow compile rtl 2>&1 | tee "$build_dir/quartus.log"
# EP4CE22 is only the Quartus synthesis front-end (it has enough M9Ks).
# AGM board pads differ from the Intel package. Quartus auto-places placeholder
# I/Os; restore every real AG10KL144H location from board.qsf for Supra.
python3 "$repo_dir/scripts/restore_board_pins.py" "$build_dir/FPGA"


cd "$build_dir/agm"
af_setup --design rtl --top_module top --device AG10KL144H \
    --migrate "$build_dir/FPGA" 2>&1 | tee "$build_dir/supra-setup.log"
test -s af_quartus.tcl
quartus_sh -t af_quartus.tcl 2>&1 | tee "$build_dir/quartus-export.log"
# Quartus 25.1 names the ModelSim export directory "questa".
if [[ ! -s "$build_dir/FPGA/simulation/modelsim/rtl.vo" &&
      -s "$build_dir/FPGA/simulation/questa/rtl.vo" ]]; then
    ln -s questa "$build_dir/FPGA/simulation/modelsim"
fi
cp "$repo_dir/FPGA/supra.asf" "$build_dir/agm/rtl.asf"
af_run 2>&1 | tee "$build_dir/supra-run.log"
test -s rtl.bin
python3 "$repo_dir/scripts/verify_timing.py" "$build_dir/supra-run.log"

# Replace the published artifact only after every build stage succeeds.
mkdir -p "$repo_dir/bitstreams"
temporary_output="$(mktemp "$repo_dir/bitstreams/.${name}.XXXXXX")"
cp rtl.bin "$temporary_output"
chmod 0644 "$temporary_output"
mv -f -- "$temporary_output" "$repo_dir/bitstreams/$name.bin"
temporary_output=
echo "Bitstream: $repo_dir/bitstreams/$name.bin"
echo 'ESP32 upload format: BIN'
