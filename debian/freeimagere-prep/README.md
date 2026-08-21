# FreeImageRe packaging prep (Debian #1121912)

This directory is **not** part of the current source package build. It is a
staging area of *verified* material for switching the `freeimage` source
package's upstream from the dead, CVE-riddled FreeImage 3.18 to the
actively maintained fork **FreeImageRe** (https://github.com/agruzdev/FreeImageRe),
as discussed in https://bugs.debian.org/1121912.

Everything under `patches/` was actually applied and **built successfully**
against a real clone of FreeImageRe (git HEAD 97e3a99, i.e. just after the
v4.2.0 tag / FreeImageRe 4.2.1-dev) on 2026-08-21, using Debian sid/forky's
own libjpeg-dev, libpng-dev, libtiff-dev, libwebp-dev, libopenexr-dev,
libraw-dev and libheif-dev — see NEXT_STEPS.md for the exact cmake
invocation and what was and wasn't verified.

**The current package was also rebuilt from scratch and `abidiff`'d
against it** (see NEXT_STEPS.md's "ABI comparison" section and
`evidence/`). Short version: not safe to relink under the same SONAME
(1 removed function, 1 changed signature, and — the big one — a silently
flipped default red/blue byte order that's fixed by
`patches/restore-default-color-order.patch` +
`-DFREEIMAGE_COLORORDER=BGR`), but entirely tractable as a normal
soname-bump-and-rebuild transition.

**FreeImagePlus (the C++ wrapper) is also resolved**: FreeImageRe dropped
`Wrapper/` entirely, so it was ported forward from the old FreeImage 3.18
source instead of waiting on upstream — almost entirely mechanical type
renames, verified to build and run correctly as part of FreeImageRe's own
CMake tree (see `PORTING_NOTES-FreeImagePlus.md` and
`FreeImagePlus-ported/`).

## Contents

- `patches/` — four small patches (git-diff format, DEP-3 headers), applied
  and build-tested against upstream. Verified with `patch -p1 --dry-run`
  against a fresh clone.
- `FreeImagePlus-ported/` — the FreeImagePlus C++ wrapper, ported from
  FreeImage 3.18 onto FreeImageRe's headers, with its own new
  `CMakeLists.txt` (upstream has none). See `PORTING_NOTES-FreeImagePlus.md`.
- `control.freeimagere`, `rules.freeimagere`, `watch.freeimagere` — draft
  replacements for the corresponding `debian/*` files, to be renamed into
  place once the orig tarball is actually switched over (see NEXT_STEPS.md
  for why this hasn't been done in this branch yet).
- `evidence/` — full `abidiff` output against the current package.
- `NEXT_STEPS.md` — the concrete, evidence-based list of what is proven to
  work, what is still open, and suggested decisions for each open item.

## Why this isn't just `debian/` already

Swapping the upstream source of an existing package with ~20 reverse
dependencies is a one-way door. This prep keeps the actual `debian/`
directory (still building the old 3.18.0+ds2 source) untouched until:

1. The `FreeImagePlus-ported/` source is actually folded into the orig
   tarball assembly (it's verified working, just not wired into a real
   build yet — see `PORTING_NOTES-FreeImagePlus.md`).
2. An orig tarball construction procedure (repack script / `Files-Excluded`)
   is agreed and the copyright file is properly re-audited against the new
   source tree.
3. The SONAME bump the ABI comparison calls for (see below) is actually
   applied, and the ~15 reverse-dependencies transition plan is scoped.

Per the bug thread, the intended first landing spot is **experimental**,
not unstable directly.
