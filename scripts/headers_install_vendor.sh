#!/bin/sh
# SPDX-License-Identifier: GPL-2.0
#
# Export the vendor (techpack) UAPI headers into usr/include next to the
# kernel ones, as the QTI kernels do; the vendor HALs build against them.
# Runs after the regular header install, which would remove them otherwise.
# Same clean-up as headers_install.sh, without its upstream-only checks.

dst=usr/include

install_hdr()
{
	mkdir -p "$(dirname "$2")"
	sed -E -e '
		s/([[:space:](])(__user|__force|__iomem)[[:space:]]/\1/g
		s/__attribute_const__([[:space:]]|$)/\1/g
		s@^#include <linux/compiler.h>@@
		s/(^|[^a-zA-Z0-9])__packed([^a-zA-Z0-9_]|$)/\1__attribute__((packed))\2/g
		s/(^|[[:space:](])(inline|asm|volatile)([[:space:](]|$)/\1__\2__\3/g
		s@#(ifndef|define|endif[[:space:]]*/[*])[[:space:]]*_UAPI@#\1 @
	' "$1" > "$2.tmp" || return 1
	"${objtree}/scripts/unifdef" -U__KERNEL__ -D__EXPORTED_HEADERS__ "$2.tmp" > "$2"
	rc=$?
	rm -f "$2.tmp"
	[ $rc -le 1 ]
}

# <source dir> <destination below usr/include>
while read -r src sub; do
	[ -d "$srctree/$src" ] || continue
	for h in $(cd "$srctree/$src" && find . -name '*.h' | sort); do
		install_hdr "$srctree/$src/$h" "$dst/$sub/${h#./}" || exit 1
	done
done <<EOF
techpack/audio/include/uapi/audio .
techpack/display/include/uapi/display display
techpack/securemsm/include/uapi/linux linux
techpack/dataipa/drivers/platform/msm/include/uapi/linux linux
drivers/gpu/msm/include/uapi/linux linux
drivers/media/platform/qcom/vidc_legacy/include/uapi/vidc vidc
EOF
