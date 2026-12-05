#!/usr/bin/env bash
# ESP-IDF is installed separately, not copied into this repository.
if [[ -z ${IDF_PATH:-} || ! -f "$IDF_PATH/export.sh" ]]; then
 echo 'Set IDF_PATH to your ESP-IDF v6.0.1 installation, then source esp-env.sh.' >&2
 return 1
fi
source "$IDF_PATH/export.sh"
