#!/bin/bash
# Build and flash

cd ~/blackpill
make clean && make && st-flash write blackpill.bin 0x08000000
