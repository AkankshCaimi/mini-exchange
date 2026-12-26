#!/bin/sh
# Runs a benchmark several times and prints the median and spread of each line.
# Usage: scripts/bench.sh <program> [runs]
set -eu

program=$1
runs=${2:-10}
results=$(mktemp)
trap 'rm -f "$results"' EXIT

if [ "$(uname)" = Darwin ]; then
    machine=$(sysctl -n machdep.cpu.brand_string)
else
    machine=$(sed -n 's/^model name[^:]*: //p' /proc/cpuinfo | head -n 1)
fi

echo "$(basename "$program")"
echo "Machine: ${machine:-unknown}, $(uname -sm), $(date +%Y-%m-%d), $runs runs"

i=0
while [ "$i" -lt "$runs" ]; do
    "$program" >> "$results"
    i=$((i + 1))
done

printf '%-22s %10s %10s %10s  %s\n' name median min max unit
# The program prints one line per result: name, value, unit.
for name in $(awk '!seen[$1]++ { print $1 }' "$results"); do
    unit=$(awk -v name="$name" '$1 == name { print $3; exit }' "$results")
    awk -v name="$name" '$1 == name { print $2 }' "$results" | sort -n | awk -v name="$name" -v unit="$unit" '
        { value[NR] = $1 }
        END {
            middle = int((NR + 1) / 2)
            median = NR % 2 ? value[middle] : (value[middle] + value[middle + 1]) / 2
            printf "%-22s %10.2f %10.2f %10.2f  %s\n", name, median, value[1], value[NR], unit
        }'
done
