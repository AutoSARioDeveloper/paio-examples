#!/bin/sh
# lin-monitor.sh - shows what goes over the LIN bus LinBody, decoded: the frames of BCM (the LIN
# master) and of the slaves SWITCH and LAMP, the event-triggered and sporadic slots, and the
# diagnostic frames.
#
#   FrmLightCommand      0x10  BCM -> SWITCH, LAMP    LightMode, CommandCounter
#   FrmBacklightRequest  0x11  BCM -> SWITCH          BacklightLevel   (sporadic slot)
#   FrmSelfTestRequest   0x12  BCM -> LAMP            SelfTestCode     (sporadic slot)
#   FrmSwitchStatus      0x20  SWITCH -> BCM          SwitchPosition, response_error (bit 8)
#   FrmLampStatus        0x21  LAMP -> BCM            LampBrightness, response_error (bit 8)
#   FrmSwitchToLamp      0x22  SWITCH -> LAMP         DimRequest
#   FrmBodyEvent         0x30  event-triggered: byte 0 the PID of 0x31 or 0x32, then its data
#   FrmMasterRequest     0x3C  the MRF (LinTp request to NAD 10)
#   FrmSlaveResponse     0x3D  the SRF (LinTp response of NAD 10)
#
# The script prints one line per second with the last value of each frame; an empty response
# (a header no slave answered) is shown as "-". A diagnostic frame is printed on its own line
# when it passes.
#
# Settings (environment variables):
#   BUS   the bus (default udp: the group 239.192.82.1:5580, which the ECUs join with
#         PRTE_LIN_IFACE=udp)
#
# Example (in the vECU container terminal, while the three ECUs run):
#   sh tools/lin-monitor.sh
# Ctrl+C stops it. The raw frames: prte-linbus dump -t
set -u

BUS=${BUS:-udp}

if ! command -v prte-linbus > /dev/null 2>&1; then
    echo "lin-monitor: prte-linbus not found; run this script in the PRTE vECU container" >&2
    exit 1
fi

if [ "$BUS" = "udp" ]; then
    TARGET=""
else
    TARGET="$BUS"
fi

echo "lin-monitor: 0x10 0x11 0x12 0x20 0x21 0x22 0x30, MRF 0x3C, SRF 0x3D on LinBody. Ctrl+C stops."

# mawk (the awk of the vECU image) reads a pipe in large blocks and would print nothing while the
# frames keep coming; -W interactive makes it read line by line.
AWK=awk
if awk -W version 2>/dev/null | grep -q mawk; then
    AWK="awk -W interactive"
fi

# prte-linbus dump -t prints "(<seconds>.<microseconds>) slot <n> pid 0x<pid> id 0x<id> parity OK
# responses <n> data <hex bytes> checksum 0x<c> <model> <OK|BAD>"; a header without a response
# has "responses 0".
# shellcheck disable=SC2086
prte-linbus dump -t $TARGET | $AWK '
function hex(s,    i, v) {
    v = 0
    s = toupper(s)
    for (i = 1; i <= length(s); i++) {
        v = v * 16 + index("0123456789ABCDEF", substr(s, i, 1)) - 1
    }
    return v
}
function show(id) {
    return (id in text) ? text[id] : "-"
}
function report(now) {
    printf("%7.1f s  10 %s | 20 %s | 21 %s | 22 %s | 11 %s | 12 %s | 30 %s\n", now - start,
        show("10"), show("20"), show("21"), show("22"), show("11"), show("12"), show("30"))
}
{
    now = substr($1, 2, length($1) - 2) + 0
    if (start == "") {
        start = now
        reported = now
    }
    id = ""
    responses = 0
    n = 0
    for (k = 1; k <= NF; k++) {
        if ($k == "id") {
            id = toupper(substr($(k + 1), 3))
        } else if ($k == "responses") {
            responses = $(k + 1) + 0
        } else if ($k == "data") {
            for (j = k + 1; j <= NF && $j != "checksum"; j++) {
                d[++n] = hex($j)
            }
        }
    }
    if (responses == 0 || n == 0) {
        if (id == "30" || id == "11" || id == "12") {
            text[id] = "-"
        }
    } else if (id == "10") {
        text[id] = sprintf("mode %d counter %d", d[1], d[2])
    } else if (id == "11") {
        text[id] = sprintf("backlight %d", d[1])
    } else if (id == "12") {
        text[id] = sprintf("selftest %d", d[1])
    } else if (id == "20") {
        text[id] = sprintf("position %d error %d", d[1], d[2] % 2)
    } else if (id == "21") {
        text[id] = sprintf("brightness %d error %d", d[1], d[2] % 2)
    } else if (id == "22") {
        text[id] = sprintf("dim %d", d[1])
    } else if (id == "30") {
        text[id] = sprintf("pid 0x%02X code %d", d[1], d[2])
        printf("%7.1f s  event 0x30: pid 0x%02X (%s) code %d\n", now - start, d[1],
            (d[1] % 64 == 49) ? "SWITCH button" : "LAMP fault", d[2])
    } else if (id == "3C" || id == "3D") {
        line = ""
        for (j = 1; j <= n; j++) {
            line = line sprintf(" %02X", d[j])
        }
        printf("%7.1f s  %s%s\n", now - start, (id == "3C") ? "MRF" : "SRF", line)
    }
    if (now - reported >= 1) {
        reported = now
        report(now)
    }
    fflush()
}'
