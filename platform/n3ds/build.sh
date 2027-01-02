#!/bin/bash
# Build PM2X for New Nintendo 3DS.
# Uses devkitPro when DEVKITARM is set (packages: 3ds-dev), otherwise set
# CROSS, CTRU, C3D, C2D and TOOLS by hand.
set -e
cd "$(dirname "$0")/../.."
ROOT=.; HERE=platform/n3ds # relative, so a folder name with spaces is no problem
OUT=${1:-build-n3ds}; mkdir -p "$OUT/obj"
if [ -z "$DEVKITARM" ] && [ -z "$CROSS" ]; then
  if [ ! -d "${DEVKITPRO:-/opt/devkitpro}/devkitARM" ]; then
    echo "devkitARM was not found. Install devkitPro first: https://devkitpro.org/wiki/Getting_Started"
    echo "and its 3DS packages: (dkp-)pacman -S 3ds-dev"
    exit 1
  fi
  export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}; export DEVKITARM=$DEVKITPRO/devkitARM
fi
if [ -n "$DEVKITARM" ]; then
  DEVKITPRO=${DEVKITPRO:-$(dirname "$DEVKITARM")}
  CROSS=${CROSS:-$DEVKITARM/bin/arm-none-eabi-}; TOOLS=${TOOLS:-$DEVKITPRO/tools/bin}
  INC=${INC:--I$DEVKITPRO/libctru/include}; LIBS=${LIBS:--L$DEVKITPRO/libctru/lib}; SPECS=${SPECS:-3dsx.specs}
fi
# On Windows, MSYS2 would turn this SD card path into one on C:.
export MSYS2_ARG_CONV_EXCL='-DPM2X_SOURCE_DIR'
ARCH="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mfpu=vfp -mtp=soft"
COMMON="$ARCH -I$HERE -MMD -O2 -mword-relocations -ffunction-sections -fdata-sections -D__3DS__ $INC -I$ROOT/include -w"
# newlib's int32_t is "long"; the engine mixes it with int as desktop C++ allows.
COMMON="$COMMON -U__INT32_TYPE__ -D__INT32_TYPE__=int -U__UINT32_TYPE__ -D__UINT32_TYPE__=unsigned"
FM=$ROOT/third_party/98fmplayer
CPP=$(ls "$ROOT"/src/*.cpp | grep -vE '/(fluid_gm|r36s_port)\.cpp$'; ls "$HERE"/*.cpp | grep -v /make_)
C="$ROOT/src/fm98.c $FM/fmdriver/fmdriver_pmd.c $FM/fmdriver/fmdriver_common.c $FM/fmdriver/ppz8.c $FM/libopna/opna.c $FM/libopna/opnafm.c $FM/libopna/opnassg.c $FM/libopna/opnassg-sinc-c.c $FM/libopna/opnadrum.c $FM/libopna/opnaadpcm.c $FM/libopna/opnatimer.c $(ls "$ROOT"/third_party/open_jtalk/*.c "$ROOT"/third_party/hts_engine/*.c "$ROOT"/third_party/opus/*/*.c)"
O=$ROOT/third_party/opus
OPUS="-DOPUS_BUILD -DVAR_ARRAYS -DFIXED_POINT -DDISABLE_FLOAT_API -DHAVE_LRINT -DHAVE_LRINTF -DOPUS_ARM_ASM -DOPUS_ARM_INLINE_ASM -DOPUS_ARM_INLINE_EDSP -DOPUS_ARM_INLINE_MEDIA -I$O -I$O/include -I$O/celt -I$O/silk -I$O/silk/fixed"
compile() {
  o="$OUT/obj/$(basename "$1").o"; d="${o%.o}.d"
  # Reuse an object only if nothing it was built from has changed, headers and
  # this script included: a stale object can disagree about a struct's layout.
  if [ -f "$o" ] && [ -f "$d" ] && [ "$o" -nt "$HERE/build.sh" ]; then
    stale=0
    for dep in $(sed -e 's/^[^:]*://' -e 's/\\$//' "$d"); do [ "$o" -nt "$dep" ] || { stale=1; break; }; done
    [ $stale = 0 ] && return 0
  fi
  case "$1" in
    */native_main.cpp) "${CROSS}g++" $COMMON -std=gnu++20 -Dmain=pm2x_main -c "$1" -o "$o" ;;
    *.cpp) "${CROSS}g++" $COMMON -std=gnu++20 "-DPM2X_SOURCE_DIR=\"/3ds/pm2x\"" -c "$1" -o "$o" ;;
    */opus/*) "${CROSS}gcc" $COMMON $OPUS -O3 -std=gnu11 -c "$1" -o "$o" ;;
    *) "${CROSS}gcc" $COMMON -O3 -std=gnu11 -I"$FM" -DCHARSET_UTF_8 -c "$1" -o "$o" ;;
  esac || { echo "FAILED $1"; rm -f "$o"; return 1; }
}
export -f compile; export OUT CROSS COMMON FM HERE OPUS
echo $CPP $C | tr ' ' '\n' | xargs -P"$(nproc)" -I{} bash -c 'compile {}'
"${CROSS}g++" $ARCH -specs="${SPECS}" "$OUT"/obj/*.o $LIBS -lcitro2d -lcitro3d -lctru -lm -Wl,-Map,"$OUT/pm2x.map" -o "$OUT/pm2x.elf"
"${CROSS}strip" -o "$OUT/pm2x-stripped.elf" "$OUT/pm2x.elf"
"$TOOLS/smdhtool" --create "PM2X" "Princess Maker 2 engine, bring your own game" "PM2X contributors" "$HERE/icon.png" "$OUT/pm2x.smdh"
"$TOOLS/3dsxtool" "$OUT/pm2x.elf" "$OUT/pm2x.3dsx" --smdh="$OUT/pm2x.smdh"
ls -l "$OUT/pm2x.3dsx"
# Optional installable version, when makerom is available.
if [ -n "$MAKEROM" ]; then
  "$MAKEROM" -f cia -o "$OUT/pm2x.cia" -elf "$OUT/pm2x-stripped.elf" -rsf "$HERE/pm2x.rsf" -icon "$OUT/pm2x.smdh" \
    ${BANNER:+-banner "$BANNER"} -exefslogo -target t
  ls -l "$OUT/pm2x.cia"
fi
