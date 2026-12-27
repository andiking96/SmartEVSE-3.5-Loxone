#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
d="$(mktemp -d "$PWD/loxone_dev/tests/.lease.XXXXXXXX")"
trap 'rm -rf "$d"' EXIT
g++ -std=c++11 -O1 -g -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I SmartEVSE-3/src SmartEVSE-3/src/loxone_modbus_protocol.cpp SmartEVSE-3/src/loxone_lease.cpp SmartEVSE-3/src/loxone_lease_protocol.cpp loxone_dev/tests/lease_test.cpp -o "$d/lease"
ASAN_OPTIONS=detect_leaks=0 "$d/lease"
