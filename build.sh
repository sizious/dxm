#!/bin/sh
# dxm - build from a KallistiOS shell (DreamSDK): ./build.sh [loader|example|run|clean]
cd "$(dirname "$0")" || exit 1
exec make -f Makefile.dc "$@"
