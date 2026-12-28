#!/bin/bash
# usage: check.sh <build dir> <screenshot dir> [full]   full also tests pitch and tempo processing (needs Apple's audio units)   (keeps its files out of the real Music folder)
X=$(find "$1" -name OrbitChopCheck -type f | head -1); H="${TMPDIR:-/tmp}/orbitchop-home.$$"; mkdir -p "$H/Music"
HOME="$H" CFFIXED_USER_HOME="$H" "$X" "$2" $3; r=$?; find "$H" -type f -name '*.wav' | head -3; exit $r
