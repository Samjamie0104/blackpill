#!/bin/bash
# Read USB registers via openocd telnet

(
echo "halt"
sleep 0.5
echo "mdw 0x50001000 8"
sleep 0.2
echo "mdw 0x50000910"
sleep 0.2
echo "mdw 0x50000900"
sleep 0.2
echo "mdw 0x50000918"
sleep 0.2
echo "mdw 0x50000014"
sleep 0.2
echo "mdw 0x50000018"
sleep 0.2
echo "resume"
sleep 0.2
echo "exit"
) | telnet localhost 4444 2>/dev/null
