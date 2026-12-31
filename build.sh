#!/bin/bash
# Builds the game from source and your own copy of it:  ./build.sh path/to/default.xbe
# Needs Linux or WSL with git, python3, make, rsync, patch, clang, lld and llvm (18 is what the releases use).
# The result is in $WORK/out/combat-optimized.xbe
#
# WORK      where to work (default ./work; on WSL a folder inside Linux is much faster)
# TEST=1    makes our test build instead: with the network debug link (PORT_IP=192,168,1,50), benchmark player and 1080p.
#           Never give that to anyone
# HALO_GIT, OPENCE_GIT, NXDK_GIT    other places to clone from
# NXDK      a finished copy of nxdk, not built here then
set -e
cd "$(dirname "$0")"
R=$PWD
X=$1
export WORK=${WORK:-$R/work}
HALO=5dad78f93a4e62cac0c01aa05a33fc6713e088cf
OPENCE=a693b2156f1e5f4b3dac15b477570649faf0a69f
NX=29638d0b001f179b73c3513489af10ddc2986216

[ -f "$X" ] || { echo "usage: ./build.sh path/to/default.xbe"; exit 1; }
grep -q "^$(sha256sum < "$X" | cut -d' ' -f1) " build/retail.sha256 || {
	echo "This default.xbe is not one of the versions this project is made for (sha256):"
	cat build/retail.sha256
	exit 1
}
X=$(realpath "$X")
mkdir -p "$WORK"
cd "$WORK"
WORK=$PWD
mkdir -p retail out obj gen
cmp -s "$X" retail/default.xbe || cp "$X" retail/default.xbe

get() {  # folder, url, commit
	[ -d $1/.git ] || git clone -q --filter=blob:none --no-checkout "$2" $1
	git -C $1 cat-file -e $3 2>/dev/null || git -C $1 fetch -q origin $3
	git -C $1 -c core.autocrlf=false checkout -q -f $3
}

# the decompiled game with our changes
get halo "${HALO_GIT:-https://github.com/punpckhdq/halo.git}" $HALO
for p in "$R"/patches/halo/*.patch; do
	git -C halo apply --whitespace=nowarn "$p"
done

# declarations of the Xbox system functions
get opence "${OPENCE_GIT:-https://github.com/OpenCommunityEdition/OpenCE.git}" $OPENCE
rm -rf xdk
cp -r opence/port/include/xdk xdk
(cd xdk; patch -s -p1 < "$R/patches/opence-xdk.patch")

# the C library
[ -n "$NXDK" ] || {
	get nxdk "${NXDK_GIT:-https://github.com/XboxDev/nxdk.git}" $NX
	git -C nxdk submodule -q update --init lib/pdclib lib/net/lwip
	export NXDK=$WORK/nxdk
	sed -i '/lib\/net/d' $NXDK/Makefile	# not needed here, and its sources are not fetched
	(
		export PATH=$NXDK/bin:$PATH NXDK_DIR=$NXDK
		export CFLAGS=-ffile-prefix-map=$NXDK=nxdk	# no names of your folders in the game
		make -s -j8 -C $NXDK $NXDK/lib/libpdclib.lib $NXDK/lib/libxboxrt.lib > $WORK/nxdk.log 2>&1
	) || { tail -20 $WORK/nxdk.log; exit 1; }
}

rsync -a --delete "$R/src/port/" port/
rsync -a "$R/build/gen/" gen/
cp "$R"/build/{build.py,mkxbe.py,libsyms.json,halo.profdata} .
export HALO_WORK=$WORK
FLAGS="-DWIDE -O2 -flto=thin -LINK=/mllvm:-enable-ext-tsp-block-placement=true -DPAGES_LESS=20 -SMALL -SMALLSTEP -HOT=32 -BELOW=16 -LINK=/mllvm:-pgso-lwss-only=false"
[ -n "$TEST" ] || FLAGS="$FLAGS -DPORT_PLAYER"
python3 build.py $FLAGS -fprofile-use=$WORK/halo.profdata > build.log 2>&1 || { tail -20 build.log; exit 1; }
grep -E "error|undefined symbol" build.log && exit 1
python3 mkxbe.py out/halo.exe out/combat-optimized.xbe | grep "^entry"
ls -la out/combat-optimized.xbe
sha256sum out/combat-optimized.xbe
