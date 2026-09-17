#!/bin/sh
# Runs inside the cross-compile container (see tools/cross-build.sh), in a
# directory holding src/. Leaves ./RBluesky.
set -e

CXXFLAGS="-O2 -std=c++17 -Wall -Wno-multichar -Wno-unused-parameter"

case "$1" in
x86_64)
	CXX="x86_64-unknown-haiku-g++"
	LINKFLAGS=""
	;;
arm64)
	# The Haiku arm64 build tree has no populated sysroot: point one at the
	# haiku_devel package contents, and link against the haiku package's
	# libraries and gcc_syslibs' libstdc++.
	CXX="$GEN/cross-tools-arm64/bin/aarch64-unknown-haiku-g++"
	P="$GEN/objects/haiku/arm64/packaging/packages_build/minimum"
	SYSLIBS="$(ls -d "$GEN"/build_packages/gcc_syslibs-*-arm64/lib | head -1)"
	mkdir -p sysroot/boot/system lib
	ln -sfn "$P/hpkg_-haiku_devel.hpkg/contents/develop" sysroot/boot/system/develop
	ln -sfn "$SYSLIBS/libstdc++.so.6" lib/libstdc++.so
	ln -sfn "$SYSLIBS/libgcc_s.so.1" lib/libgcc_s.so
	CXX="$CXX --sysroot=$PWD/sysroot"
	LINKFLAGS="-L$P/hpkg_-haiku.hpkg/contents/lib -L$PWD/lib"
	;;
*)
	echo "usage: $0 x86_64|arm64" >&2
	exit 1
	;;
esac

export CXX CXXFLAGS
ls src/*.cpp | xargs -P 4 -I{} sh -c '$CXX $CXXFLAGS -c {} -o {}.o'
$CXX -o RBluesky src/*.o $LINKFLAGS \
	-lbe -lbnetapi -lnetwork -ltranslation -ltracker -Xlinker -soname=_APP_
