#!/bin/bash
# Runs the console application on scripted inputs and writes the transcript used in the report.
cd "$(dirname "$0")/.."
OUT=docs/test_outputs.txt
: > "$OUT"
run() {  # title, input (with \n)
  echo "=== $1" >> "$OUT"
  echo "--- input: $(printf '%b' "$2" | tr '\n' ' ')" >> "$OUT"
  printf '%b' "$2" | ./build/madar 2>&1 | grep -v -E '^=+ MADAR|^ [0-9]+  |^$' | sed 's/Choice: /\nChoice: /g' >> "$OUT"
  echo >> "$OUT"
}
run "T1 delete an id that does not exist"            '2\n999999999\n0\n'
run "T2 invalid numbers are rejected and re-asked"   '2\nabc\n-5\n12345\n0\n'
run "T3 duplicate id is refused"                     '1\n900001\nX\n0\n51.6\n10\n0.0005\n0\n0\n15.5\n0\n'
run "T4 eccentricity 1.7 rejected, then add + search" '1\n25544\nISS TEST\n0\n51.6\n10\n1.7\n0.0005\n0\n0\n15.5\n4\niss test\n0\n'
run "T5 search with no result"                       '4\nzzzz\n0\n'
run "T6 altitude band 900-910 km (AVL range query)"  '6\n900\n910\n0\n'
run "T7 sort by altitude descending (QuickSort)"     '5\n2\n1\n0\n'
run "T8 conjunction screening, 6 h, < 1 km"          '7\n6\n1\n0\n'
run "T9 collision probability for two objects"       '8\n900001\n900002\n7\n0\n'
run "T10 collision probability, same object twice"   '8\n900001\n900001\n7\n0\n'
run "T11 statistics and data-structure state"        '9\n0\n'
