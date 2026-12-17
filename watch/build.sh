#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${WAVESHARE:?Set WAVESHARE to a checkout of waveshareteam/ESP32-S3-Touch-AMOLED-2.06}"
fqbn='esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=32M,PartitionScheme=app13M_data7M_32MB,PSRAM=opi'
mkdir -p build
arduino-cli compile -j 5 --fqbn "$fqbn" --library "$WAVESHARE/examples/arduino/libraries/Arduino_GFX" --build-path "$PWD/build" SAIL
cp build/SAIL.ino.bin windows/SAIL-OTA.bin
# Retain the bootloader, partition table, bootstrap data and first app only.
head -c "$((65536 + $(wc -c < build/SAIL.ino.bin)))" build/SAIL.ino.merged.bin > windows/SAIL-USB.bin
(cd windows && sha256sum SAIL-*.bin > firmware.sha256)
