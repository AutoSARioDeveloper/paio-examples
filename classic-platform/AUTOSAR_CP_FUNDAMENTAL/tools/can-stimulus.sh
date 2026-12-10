#!/bin/sh
# can-stimulus.sh - sends the two frames the ECU receives, on the vECU UDP CAN bus.
#
#   FrmSensorValue        0x100 every 100 ms  SensorRaw (sint16, 0.01 per bit) and
#                                             SensorAlive (uint8, +1 per frame)
#   FrmSensorCalibration  0x101 every 1 s     CalibGain (uint16, 0.001 per bit) and
#                                             CalibOffset (sint16, 0.01 per bit)
#
# Both frames are 8 bytes, the signals little endian from byte 0. SensorRaw runs a
# triangle from MIN to MAX and back in STEP per frame (defaults 20.00 .. 80.00 in 0.50
# steps: 24 s per period), so the Actuator crosses its ON (50.00) and OFF (45.00)
# thresholds twice per period.
#
# Stop the script (Ctrl+C) to see the input timeout: 0.5 s later the Sensor reports the
# value invalid, the Processor drops its average and the Actuator goes to FAULT. Start it
# again and the ECU recovers by itself.
#
# Settings (environment variables):
#   MIN, MAX, STEP   the triangle in raw units of 0.01 (2000, 8000, 50)
#   GAIN             CalibGain in units of 0.001 (1000 = 1.0)
#   OFFSET           CalibOffset in units of 0.01 (0)
#   FREEZE_ALIVE=1   keeps SensorAlive at one value: the Sensor reports the alive counter frozen
#   BUS              the bus (udp = the default group 239.192.80.1:5480, which the ECU joins
#                    with PRTE_CAN_IFACE=udp, the default run environment of Run ECU)
#
# Examples (in the vECU container terminal, from the project folder):
#   sh tools/can-stimulus.sh
#   GAIN=1500 OFFSET=-500 sh tools/can-stimulus.sh
#   FREEZE_ALIVE=1 sh tools/can-stimulus.sh
#
# The command the ECU sends (FrmActuatorCommand 0x200: ActuatorState, ActuatorLevel,
# ActuatorAlive), in another terminal:
#   prte-canbus dump udp
set -u

MIN=${MIN:-2000}
MAX=${MAX:-8000}
STEP=${STEP:-50}
GAIN=${GAIN:-1000}
OFFSET=${OFFSET:-0}
FREEZE_ALIVE=${FREEZE_ALIVE:-0}
BUS=${BUS:-udp}

if ! command -v prte-canbus > /dev/null 2>&1; then
    echo "can-stimulus: prte-canbus not found; run this script in the PRTE vECU container" >&2
    exit 1
fi
if [ "$MIN" -ge "$MAX" ] || [ "$STEP" -le 0 ]; then
    echo "can-stimulus: MIN must be below MAX and STEP above 0" >&2
    exit 1
fi

# A 16-bit value as two hex bytes, little endian (two's complement for a negative value).
le16() {
    v=$1
    if [ "$v" -lt 0 ]; then
        v=$((v + 65536))
    fi
    printf '%02X%02X' $((v & 255)) $(((v >> 8) & 255))
}

echo "can-stimulus: FrmSensorValue 0x100 every 100 ms, raw $MIN .. $MAX step $STEP;" \
     "FrmSensorCalibration 0x101 every 1 s, gain $GAIN offset $OFFSET; bus $BUS. Ctrl+C stops."

raw=$MIN
direction=1
alive=0
tick=0
while :; do
    if [ $((tick % 10)) -eq 0 ]; then
        prte-canbus send "$BUS" "101#$(le16 "$GAIN")$(le16 "$OFFSET")00000000" || exit 1
        echo "can-stimulus: raw $raw alive $alive"
    fi
    prte-canbus send "$BUS" "100#$(le16 "$raw")$(printf '%02X' "$alive")0000000000" || exit 1

    raw=$((raw + direction * STEP))
    if [ "$raw" -ge "$MAX" ]; then
        raw=$MAX
        direction=-1
    elif [ "$raw" -le "$MIN" ]; then
        raw=$MIN
        direction=1
    fi
    if [ "$FREEZE_ALIVE" != "1" ]; then
        alive=$(((alive + 1) & 255))
    fi
    tick=$((tick + 1))
    sleep 0.1
done
