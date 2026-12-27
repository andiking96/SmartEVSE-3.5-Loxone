#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
d="$(mktemp -d "$PWD/loxone_dev/tests/.build.XXXXXXXX")"
trap 'rm -rf "$d"' EXIT
g++ -std=c++11 -O1 -g -Wall -Wextra -Werror -pedantic \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I SmartEVSE-3/src SmartEVSE-3/src/loxone_modbus_protocol.cpp \
    loxone_dev/tests/protocol_test.cpp -o "$d/protocol_test"
ASAN_OPTIONS=detect_leaks=0 "$d/protocol_test"
