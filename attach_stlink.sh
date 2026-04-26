#!/bin/bash
# Attach ST-Link to WSL and start openocd

echo "Starting openocd..."
pkill openocd 2>/dev/null
sleep 1

openocd -f interface/stlink.cfg -f target/stm32f4x.cfg &
OPENOCD_PID=$!

echo "OpenOCD PID: $OPENOCD_PID"
echo "Waiting for openocd to start..."
sleep 2

echo "Ready. Connect with: telnet localhost 4444"
echo "Press Ctrl+C to stop openocd"
wait $OPENOCD_PID
