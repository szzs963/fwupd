#!/bin/bash
# A gazdagepes proba: bash test/run.sh
set -e
D="$(cd "$(dirname "$0")" && pwd)"
O="${TMPDIR:-/tmp}/fwupd_test"
mkdir -p "$O"
F="-std=c99 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined"
# a mag es az MQTT-szallitas
gcc $F -I"$D" -I"$D/../src/core" -I"$D/../src/transport/mqtt" \
  "$D/test_host.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/mqtt/fwupd_mqtt.c" \
  -o "$O/test_host"
"$O/test_host"
# ugyanez tobbszintu topic-gyokerrel (MasterGood: mg/fw)
gcc $F -DfwupdTOPIC_ROOT='"mg/fw"' -I"$D" -I"$D/../src/core" -I"$D/../src/transport/mqtt" \
  "$D/test_host.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/mqtt/fwupd_mqtt.c" \
  -o "$O/test_host_mg"
"$O/test_host_mg"
# indulaskor csak a tar ervenytelenitese (D-011)
gcc $F -DfwupdSTALE_INVALIDATE -I"$D" -I"$D/../src/core" -I"$D/../src/transport/mqtt" \
  "$D/test_host.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/mqtt/fwupd_mqtt.c" \
  -o "$O/test_host_inv"
"$O/test_host_inv"
# a soros szallitas (D-006)
gcc $F -I"$D/serial" -I"$D/../src/core" -I"$D/../src/transport/serial" \
  "$D/test_serial.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/serial/fwupd_serial.c" \
  -o "$O/test_serial"
# ugyanez CLI-s porton: a sorokat az FWU parancs adja at (fwupdSERIAL_CLI)
gcc $F -DfwupdSERIAL_CLI -I"$D/serial" -I"$D/../src/core" -I"$D/../src/transport/serial" \
  "$D/test_serial.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/serial/fwupd_serial.c" \
  -o "$O/test_serial_cli"
"$O/test_serial_cli"
"$O/test_serial"
# vonal es CLI egyszerre, a valasz az utolso sor utjan (fwupdSERIAL_CLI_CMD, D-012)
gcc $F -DfwupdSERIAL_CLI_CMD -I"$D/serial" -I"$D/../src/core" -I"$D/../src/transport/serial" \
  "$D/test_serial.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/serial/fwupd_serial.c" \
  -o "$O/test_serial_clicmd"
"$O/test_serial_clicmd"
# a kozvetito (gazda) a soros szallitassal (kartya) egyutt (D-005, D-006)
gcc $F -I"$D/relay" -I"$D/../src/core" -I"$D/../src/transport/serial" -I"$D/../src/transport/mqtt" -I"$D/../src/relay" \
  "$D/test_relay.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/serial/fwupd_serial.c" "$D/../src/relay/fwupd_relay.c" \
  -o "$O/test_relay"
"$O/test_relay"
gcc $F -DfwupdTOPIC_ROOT='"mg/fw"' -I"$D/relay" -I"$D/../src/core" -I"$D/../src/transport/serial" -I"$D/../src/transport/mqtt" -I"$D/../src/relay" \
  "$D/test_relay.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/serial/fwupd_serial.c" "$D/../src/relay/fwupd_relay.c" \
  -o "$O/test_relay_mg"
"$O/test_relay_mg"
# az UDP-szallitas (D-008)
gcc $F -I"$D/udp" -I"$D/../src/core" -I"$D/../src/transport/udp" \
  "$D/test_udp.c" "$D/../src/core/fwupd_core.c" "$D/../src/core/fwupd_util.c" "$D/../src/core/fwupd_v2.c" "$D/../src/transport/udp/fwupd_udp.c" \
  -o "$O/test_udp"
"$O/test_udp"
