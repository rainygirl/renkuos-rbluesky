#!/bin/sh
# Cross-compile R Bluesky for x86_64 or arm64 Haiku on a workstation with
# Docker, producing dist/<arch>/RBluesky without resources. Resources and
# attributes are added on Haiku by the pkgman recipe.
#
#   tools/cross-build.sh x86_64    # haiku/cross-compiler:x86_64-r1beta4 image
#   tools/cross-build.sh arm64     # a container with a Haiku arm64 build tree
#
# arm64 needs a running container that has already built Haiku for arm64 (the
# cross toolchain, the haiku and haiku_devel package contents, gcc_syslibs):
#   ARM64_CONTAINER   default haiku-builder
#   ARM64_GENERATED   default /root/renku-arm64-work/generated.arm64
set -e

ARCH="$1"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$HERE/dist/$ARCH"
mkdir -p "$OUT"

case "$ARCH" in
x86_64)
	( cd "$HERE" && tar cf - src tools/cross-compile.sh ) \
		| docker run --rm -i --platform linux/amd64 \
			haiku/cross-compiler:x86_64-r1beta4 \
			sh -c 'mkdir -p /work && cd /work && tar xf - && sh tools/cross-compile.sh x86_64 >&2 && tar cf - RBluesky' \
		| tar xf - -C "$OUT"
	;;
arm64)
	CONTAINER="${ARM64_CONTAINER:-haiku-builder}"
	GEN="${ARM64_GENERATED:-/root/renku-arm64-work/generated.arm64}"
	WORK="/tmp/rbluesky-cross-$$"
	( cd "$HERE" && tar cf - src tools/cross-compile.sh ) \
		| docker exec -i -e GEN="$GEN" "$CONTAINER" \
			sh -c "mkdir -p $WORK && cd $WORK && tar xf - && sh tools/cross-compile.sh arm64 >&2 && tar cf - RBluesky; rm -rf $WORK" \
		| tar xf - -C "$OUT"
	;;
*)
	echo "usage: $0 x86_64|arm64" >&2
	exit 1
	;;
esac

file "$OUT/RBluesky"
