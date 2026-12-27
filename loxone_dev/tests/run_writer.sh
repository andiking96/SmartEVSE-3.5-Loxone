#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
d="$(mktemp -d "$PWD/loxone_dev/tests/.writer.XXXXXXXX")"
trap 'rm -rf "$d"' EXIT
g++ -DLOXONE_COMPLETE=1 -std=c++11 -O1 -Wall -Wextra -Werror -pedantic \
    -I SmartEVSE-3/src loxone_dev/tests/writer_test.cpp -o "$d/writer"
"$d/writer"
