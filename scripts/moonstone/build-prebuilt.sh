#!/bin/bash
# SPDX-License-Identifier: GPL-2.0
#
# Build the moonstone (bloodstone) kernel outside the ROM build and export it
# as the prebuilt the ROM consumes (device/xiaomi/bloodstone-kernel/7.4).
#
# Uses the ROM tree's pinned toolchains and the same make flags as
# vendor/lineage/config/BoardConfigKernel.mk, so the result matches an
# in-ROM build.  Never falls back to host tools (~/.cargo rustc once
# silently produced a kernel without Rust).
#
#   scripts/moonstone/build-prebuilt.sh [--no-export] [--clean]
#   scripts/moonstone/build-prebuilt.sh --module <dir> [make args]
#       build an external module against the already built $OUT with the
#       same toolchain/flags (e.g. KernelSU: --module ksu/kernel CONFIG_KSU=m)
#
# KSU_SRC=<KernelSU git checkout>: also export an LKM kernelsu.ko for boot
# patching to $DEST/ksu (unsigned: the KernelSU loader patches unexported
# symbols into it, which would break a signature). Not loaded by the ROM.
#
# Env: ROM_TOP (default: three levels up), OUT (build dir),
#      DEST (prebuilt dir), JOBS.

set -euo pipefail

KSRC=$(cd "$(dirname "$0")/../.." && pwd)
ROM_TOP=${ROM_TOP:-$(cd "$KSRC/../../.." && pwd)}
OUT=${OUT:-$ROM_TOP/out/kernel-prebuilt/bloodstone}
DEST=${DEST:-$ROM_TOP/device/xiaomi/bloodstone-kernel/7.4}
JOBS=${JOBS:-$(nproc)}

CLANG_VERSION=r596125
RUST_VERSION=1.93.1
LIBCLANG=$ROM_TOP/prebuilts/clang/host/linux-x86/clang-r584948b/lib
CONFIGS="gki_defconfig moonstone.config moonstone-android.config"
DTB=qcom/moonstone/blair-moonstone-base.dtb
DTBO=qcom/moonstone/blair-moonstone-m1-overlay.dtb

export_out=1
ext_module=
ext_args=()
while [ $# -gt 0 ]; do
	case $1 in
	--no-export) export_out=0 ;;
	--clean) rm -rf "$OUT" ;;
	--module) ext_module=$(cd "$2" && pwd); shift; shift; ext_args=("$@"); break ;;
	*) echo "unknown option $1" >&2; exit 2 ;;
	esac
	shift
done

P=$ROM_TOP/prebuilts
BT=$P/build-tools/linux-x86/bin
KBT=$P/kernel-build-tools/linux-x86
CLANG=$P/clang/host/linux-x86/clang-$CLANG_VERSION
RUSTBIN=$P/rust-toolchain/linux-x86/$RUST_VERSION/bin
for d in "$CLANG/bin" "$RUSTBIN" "$LIBCLANG" "$BT" "$KBT/bin"; do
	[ -d "$d" ] || { echo "missing $d" >&2; exit 1; }
done

export PATH=$P/tools-lineage/linux-x86/bin:$BT:$CLANG/bin:$RUSTBIN:$P/clang-tools/linux-x86/bin:/usr/bin:/bin
export LD_LIBRARY_PATH=$CLANG/lib64
export HIP_PATH=none PERL5LIB=$P/tools-lineage/common/perl-base
export BISON_PKGDATADIR=$P/build-tools/common/bison
# Lineage uses the host libc for 6.11+ kernels (TARGET_KERNEL_LIBC_SYSROOT_USE=host)
SYSROOT=

AFDO=$KSRC/gki/aarch64/afdo/kernel.afdo
[ -f "$AFDO" ] || echo "no AutoFDO profile, building without" >&2

# sched_ext kfuncs need BTF from pahole >= 1.26 (KF_IMPLICIT_ARGS); the ROM
# prebuilt is 1.25, so fall back to the host pahole when it is new enough.
pahole_ok() { v=$("$1" --version 2>/dev/null | tr -dc 0-9); [ -n "$v" ] && [ "$v" -ge 126 ]; }
PAHOLE=$KBT/bin/pahole
pahole_ok "$PAHOLE" || PAHOLE=$(command -v pahole || true)
[ -n "$PAHOLE" ] && pahole_ok "$PAHOLE" || { echo "need pahole >= 1.26" >&2; exit 1; }

CCACHE=$(command -v ccache || true)
MAKE=(
	"$BT/make" -C "$KSRC" O="$OUT" -j"$JOBS"
	ARCH=arm64 LLVM=1 LLVM_IAS=1 CLANG_TRIPLE=aarch64-linux-gnu-
	CC="$CCACHE clang" LD=ld.lld
	KBUILD_BUILD_USER=kami KBUILD_BUILD_HOST=yourMom LOCALVERSION=
	TARGET_BOARD_PLATFORM=holi
	HOSTCFLAGS="$SYSROOT -I$KBT/include"
	HOSTLDFLAGS="$SYSROOT -Wl,-rpath,$KBT/lib64 -L $KBT/lib64 -L/usr/lib64 -fuse-ld=lld --rtlib=compiler-rt"
	LZ4=$KBT/bin/lz4 LEX=$BT/flex YACC=$BT/bison M4=$BT/m4
	PAHOLE="$PAHOLE" LIBCLANG_PATH="$LIBCLANG"
)
[ ! -f "$AFDO" ] || MAKE+=(CLANG_AUTOFDO_PROFILE="$AFDO")
# SM6375/SM4375: 2x Cortex-A78 + 6x Cortex-A55. Tune scheduling for the
# in-order A55 (most kernel time); ISA stays the generic GKI one.
MAKE+=(KCFLAGS="-mtune=cortex-a55")

if [ -n "$ext_module" ]; then
	[ -f "$OUT/Module.symvers" ] || { echo "build the kernel in $OUT first" >&2; exit 1; }
	"${MAKE[@]}" M="$ext_module" INSTALL_MOD_STRIP=1 "${ext_args[@]}" modules
	"${MAKE[@]}" M="$ext_module" INSTALL_MOD_PATH="$OUT/ext-staging" INSTALL_MOD_STRIP=1 "${ext_args[@]}" modules_install
	find "$OUT/ext-staging" -name '*.ko' -newer "$OUT/Module.symvers" -print
	exit 0
fi

mkdir -p "$OUT"
"${MAKE[@]}" $CONFIGS

# Guard the options the ROM depends on.
for opt in RUST ASHMEM_RUST ANDROID_BINDER_IPC_RUST ANDROID_USB_CONFIGFS_F_ACC CMDLINE_EXTEND DEBUG_INFO_BTF SCHED_CLASS_EXT MODVERSIONS INTERCONNECT_QCOM_OSM_L3; do
	grep -q "^CONFIG_$opt=y" "$OUT/.config" || { echo "CONFIG_$opt is not =y" >&2; exit 1; }
done

"${MAKE[@]}" Image modules dtbs
"${MAKE[@]}" headers_install
rm -rf "$OUT/staging"
"${MAKE[@]}" INSTALL_MOD_PATH="$OUT/staging" INSTALL_MOD_STRIP=1 modules_install

release=$(cat "$OUT/include/config/kernel.release")
echo "built $release"
[ $export_out = 1 ] || exit 0

# Export.  Modules are stripped before signing by modules_install, so the ROM
# must not strip them again (BOARD_DO_NOT_STRIP_VENDOR_MODULES).
rm -rf "$DEST"/{Image,dtb,dtbo.img,vendor_modules,kernel-uapi-headers.tar.gz,KERNEL_COMMIT,System.map,config}
mkdir -p "$DEST/dtb" "$DEST/vendor_modules"
cp "$OUT/arch/arm64/boot/Image" "$DEST/Image"
cp "$OUT/arch/arm64/boot/dts/$DTB" "$DEST/dtb/"
python3 "$ROM_TOP/system/libufdt/utils/src/mkdtboimg.py" create "$DEST/dtbo.img" \
	--page_size=2048 "$OUT/arch/arm64/boot/dts/$DTBO"   # same header as the in-ROM cfg_create
find "$OUT/staging/lib/modules/$release" -name '*.ko' -exec cp {} "$DEST/vendor_modules/" \;
tar -C "$OUT/usr" -czf "$DEST/kernel-uapi-headers.tar.gz" include
cp "$OUT/System.map" "$DEST/System.map"
cp "$OUT/.config" "$DEST/config"
{
	echo "release: $release"
	echo "commit:  $(git -C "$KSRC" rev-parse HEAD)$(git -C "$KSRC" diff --quiet HEAD || echo ' (dirty)')"
	echo "branch:  $(git -C "$KSRC" rev-parse --abbrev-ref HEAD)"
	echo "clang:   $CLANG_VERSION, rust $RUST_VERSION, afdo $([ -f "$AFDO" ] && echo gki || echo none), -mtune=cortex-a55, pahole $("$PAHOLE" --version) ($PAHOLE)"
} > "$DEST/KERNEL_COMMIT"
echo "exported to $DEST ($(ls "$DEST/vendor_modules" | wc -l) modules)"

if [ -n "${KSU_SRC:-}" ]; then
	"${MAKE[@]}" M="$KSU_SRC/kernel" CONFIG_KSU=m KBUILD_MODPOST_WARN=1 modules
	mkdir -p "$DEST/ksu"
	llvm-strip --strip-debug -o "$DEST/ksu/kernelsu.ko" "$KSU_SRC/kernel/kernelsu.ko"
	{
		echo "kernelsu.ko for $release (LKM, unsigned)"
		echo "source:  $(git -C "$KSU_SRC" remote get-url origin 2>/dev/null) $(git -C "$KSU_SRC" describe --tags 2>/dev/null)"
		echo "version: $((30000 + $(git -C "$KSU_SRC" rev-list --count HEAD))) (manager must match)"
		echo "local:   $(git -C "$KSU_SRC" diff --stat | tail -1)"
	} > "$DEST/ksu/VERSION"
	echo "exported $DEST/ksu/kernelsu.ko"
fi
