#!/bin/bash
# Leo: builds the typefaces Leo's own screens are set in (IBM Plex Sans and
# IBM Plex Mono, SIL OFL). The stock interface fonts are untouched; these are
# registered next to them in src/main.cpp under the ids in src/leo/LeoFonts.h.
#   bash convert-leo-fonts.sh     (python must have the packages in requirements.txt)

set -e
cd "$(dirname "$0")"
PLEX=../builtinFonts/source/IBMPlex

build() {  # name size file
  python fontconvert.py "$1" "$2" "$PLEX/$3" > "../builtinFonts/$1.h"
  echo "Generated ../builtinFonts/$1.h"
}

# Medium, not Regular: on a 1-bit screen the Regular's thin strokes drop out.
build leo_mono_8 8 IBMPlexMono-Medium.ttf
build leo_sans_10_regular 10 IBMPlexSans-Medium.ttf
build leo_sans_10_bold 10 IBMPlexSans-Bold.ttf
build leo_sans_12_regular 12 IBMPlexSans-Medium.ttf
build leo_sans_12_bold 12 IBMPlexSans-Bold.ttf
