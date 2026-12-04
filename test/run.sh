#!/bin/bash
# A gazdagepes proba: bash test/run.sh
set -e
D="$(cd "$(dirname "$0")" && pwd)"
O="${TMPDIR:-/tmp}/fwupd_test"
mkdir -p "$O"
gcc -std=c99 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
  -I"$D" -I"$D/../src/core" -I"$D/../src/transport/mqtt" \
  "$D/test_host.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/mqtt/fwupd_mqtt.c" \
  -o "$O/test_host"
"$O/test_host"
