#!/bin/bash
cd "$(dirname "$0")"
for a in $(find ../../components/cvi_mmf_sdk/cv190x/cvi_middleware ../../components/chip_cv190x_audio -name "lib*.a" 2>/dev/null); do
    n=$(basename "$a")
    t=yoc_sdk/lib/$n
    if [ ! -s "$t" ] || [ "$(stat -c%s "$t" 2>/dev/null || echo 0)" -lt 1024 ]; then
        mkdir -p yoc_sdk/lib
        cp -f "$a" "$t"
    fi
done
