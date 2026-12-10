#!/bin/sh
# can-monitor.sh - shows what the two ECUs send on the CAN bus, decoded.
#
#   FrmSenderCommand  0x100 every 100 ms  SENDER -> RECEIVER  CmdSetpoint (uint16, 0.01 per bit),
#                                                        CmdAlive (uint8, +1 per frame)
#   FrmReceiverStatus   0x200 every 100 ms  RECEIVER -> SENDER  StsActual (uint16, 0.01 per bit),
#                                                        StsAlive (uint8, +1 per frame)
#
# Both frames are 8 bytes, the signals little endian from byte 0. The script prints one line
# per second with the last value of each frame. A frame that has not arrived for longer than
# 0.5 s (the alive timeout of the receiving SW-C) is marked with its age, and a line is printed
# when it comes back.
#
# Settings (environment variables):
#   BUS   the bus (udp = the default group 239.192.80.1:5480, which the ECUs join with
#         PRTE_CAN_IFACE=udp, the default run environment of Run ECU)
#
# Example (in the vECU container terminal, while both ECUs run):
#   sh tools/can-monitor.sh
# Ctrl+C stops it. The raw frames: prte-canbus dump udp
set -u

BUS=${BUS:-udp}

if ! command -v prte-canbus > /dev/null 2>&1; then
    echo "can-monitor: prte-canbus not found; run this script in the PRTE vECU container" >&2
    exit 1
fi

echo "can-monitor: FrmSenderCommand 0x100 and FrmReceiverStatus 0x200 on the CAN bus. Ctrl+C stops."

# mawk (the awk of the vECU image) reads a pipe in large blocks and would print nothing while the
# frames keep coming; -W interactive makes it read line by line.
AWK=awk
if awk -W version 2>/dev/null | grep -q mawk; then
    AWK="awk -W interactive"
fi

# prte-canbus dump -t prints "(<seconds>.<microseconds>)  <bus>  <id>   [<len>]  <hex bytes>".
prte-canbus dump -t "$BUS" | $AWK '
function hex(s,    i, v) {
    v = 0
    s = toupper(s)
    for (i = 1; i <= length(s); i++) {
        v = v * 16 + index("0123456789ABCDEF", substr(s, i, 1)) - 1
    }
    return v
}
function scaled(v) {
    return sprintf("%d.%02d", int(v / 100), v % 100)
}
function age(id, now) {
    if (!(id in last)) {
        return " (not received yet)"
    }
    if (now - last[id] > 0.5) {
        return sprintf(" (no frame for %.1f s)", now - last[id])
    }
    return ""
}
function report(now) {
    command = ("100" in last) ? sprintf("setpoint %s alive %d", scaled(setpoint), cmdAlive) : "-"
    status = ("200" in last) ? sprintf("actual %s alive %d", scaled(actual), stsAlive) : "-"
    printf("%7.1f s  0x100 %s%s | 0x200 %s%s\n", now - start, command, age("100", now), status, age("200", now))
}
{
    now = substr($1, 2, length($1) - 2) + 0
    if (start == "") {
        start = now
        reported = now
    }
    id = $3
    if (id != "100" && id != "200") {
        next
    }
    for (k = 1; k <= NF; k++) {
        if ($k ~ /^\[/) {
            break
        }
    }
    if ((id in last) && now - last[id] > 0.5) {
        printf("%7.1f s  0x%s is back after %.1f s without a frame\n", now - start, id, now - last[id])
    }
    last[id] = now
    if (id == "100") {
        setpoint = hex($(k + 2)) * 256 + hex($(k + 1))
        cmdAlive = hex($(k + 3))
    } else {
        actual = hex($(k + 2)) * 256 + hex($(k + 1))
        stsAlive = hex($(k + 3))
    }
    if (now - reported >= 1) {
        reported = now
        report(now)
    }
    fflush()
}'
