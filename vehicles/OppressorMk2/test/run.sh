#!/bin/bash
# Flies the built plugin through every scripted scenario, side by side (two for each processor core at most). Run build.bat and test\test.bat first.
cd "$(dirname "$0")/.." || exit 1
most=$(( $(nproc) * 2 ))
one() { d=obj/run-$1; rm -rf "$d"; mkdir -p "$d/OppressorMk2"; cp obj/ViceHook.dll obj/host.exe OppressorMk2.asi "$d/"; cp -r sounds "$d/OppressorMk2/"
  j=0; case $1 in real|ghost) j=CF0896E0;; esac
  printf '[oppressor]\r\nmodel=%s\r\njet_missile=%s\r\n[wheel]\r\nslot3=Test Car|tempesta\r\n' "$2" $j > "$d/OppressorMk2/OppressorMk2.ini"
  (cd "$d"; timeout 170 ./host.exe "$1" "$3" > out.txt 2>&1; echo "exit $?" >> out.txt); }
T=C5DFEB180225A12A
for m in radians smooth lock nosweep shell wall stuck real ghost; do
  while [ "$(jobs -rp | wc -l)" -ge "$most" ]; do wait -n; done; one $m tempesta $T &
done
while [ "$(jobs -rp | wc -l)" -gt $((most > 4 ? most - 4 : 0)) ]; do wait -n; done
one degrees coquette4 96F79E5E3405B7E9 & one pad player_story000_00 6B13B6B43F959856 &
one spawnfail lectro 0 & one jet lazer 6C0088BE0B1440A1 &
wait
grep -H -E 'FAIL|BAD|UNKNOWN|NO FILE' obj/run-*/out.txt
good=$(grep -l '^exit 0$' obj/run-*/out.txt | wc -l)
echo "$good of 13 scenarios passed, $(cat obj/run-*/out.txt | grep -c PASS) checks"
[ "$good" = 13 ]
