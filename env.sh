#!/usr/bin/env bash
# Optional FPGA tools: export QUARTUS_ROOTDIR and SUPRA_ROOT before sourcing.
if [[ -n ${QUARTUS_ROOTDIR:-} ]]; then export PATH="$QUARTUS_ROOTDIR/bin:$PATH"; fi
if [[ -n ${SUPRA_ROOT:-} ]]; then export PATH="$SUPRA_ROOT/bin:$SUPRA_ROOT/Bin:$PATH"; fi
