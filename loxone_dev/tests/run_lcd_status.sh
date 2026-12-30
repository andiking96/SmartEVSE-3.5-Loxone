#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
d="$(mktemp -d "$PWD/loxone_dev/tests/.lcd.XXXXXXXX")"
trap 'rm -rf "$d"' EXIT
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pedantic -I SmartEVSE-3/src loxone_dev/tests/lcd_status_test.cpp -o "$d/test"
"$d/test"
