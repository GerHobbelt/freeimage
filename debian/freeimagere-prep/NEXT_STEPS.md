# FreeImageRe transition: verified findings and open items

Evidence gathered 2026-08-21 by actually cloning
https://github.com/agruzdev/FreeImageRe (git HEAD `97e3a99`, "Merge pull
request #84 from apteryks/cmake-system-libs", merged 2026-07-01 — just
after the `v4.2.0` tag, `FREEIMAGERE_PATCH_VERSION` says 4.2.1) and
building it against Debian sid/forky's system libraries. This is not a
simulation — every claim below with "verified" was actually run in this
environment (cmake 4.3.4, gcc 16.2.0).

## Bug thread summary (https://bugs.debian.org/1121912)

- Filed 2025-12-04 by Emilio Pozuelo Monfort: freeimage is dead upstream
  (last release 2018, upstream maintainer's email bounces per #1082375),
  "many open security issues" per the security tracker, RC-severity to
  drop it from testing/unstable.
- ~20 reverse dependencies identified (apriltag, colmap, deepin-album,
  deepin-image-viewer, forge, gl-image-display, libkysdk-applications,
  mrcal, ogre-1.9/1.12, opencascade, perceptualdiff, photoqt, posterazor,
  ruby-image-science, imv, kew, dtkgui, xtrkcad, med-imaging-dev,
  science-imageanalysis-dev). Since then: ogre-1.12/ogre-14 dropped the
  freeimage build-dep entirely; opencascade did the same (uploaded
  2026-02-01, "Build without freeimage").
- 2025-12-13 Tobias Frost proposes FreeImageRe as a fork that "might be
  able to close the gap", noting an open MR there targeting some CVEs, and
  offers science-team help.
- 2026-01-17 **you** (Anton Gladky, gladk@debian.org) replied: "I will try
  to have a look and maybe upload to experimental the proposed fork." No
  further action from you is recorded in the bug since. Andreas Metzler
  asked in April if you needed help; no reply visible.
- 2026-05-19 bug forwarded upstream to the FreeImageRe repo.
- 2026-06-18 bug retitled to "freeimage: open security issues" (dropped
  "dead upstream" framing).
- No specific CVE list was ever posted to the bug itself; it points at
  https://security-tracker.debian.org/tracker/source-package/freeimage.
  FreeImageRe's own changelog (`FreeImage-Whatsnew.txt`) claims fixes for
  CVE-2021-33367, CVE-2023-47992..47997 (v0.3) and "multiple CVEs in TIFF,
  RAS, ICO, HDR, PSD, XBM, EXR, JXR plugins" (v4.0.0, unspecified).
  **Not independently verified against the security tracker's current
  list** — do that before citing "fixes all known CVEs" anywhere.

## ABI comparison against the current package (2026-08-21)

Built **both** libraries for real and ran `abidiff` (libabigail 2.10.0)
between them, plus an independent empirical pixel-order test. Not a
simulation. Method:

- Old: applied every patch in the current `debian/patches/series` to a
  worktree of the `debian/sid` branch (three of the older patches are
  themselves CRLF and needed converting to LF to apply against this
  already-LF-normalized tree — a pre-existing wrinkle in the current
  patch set, unrelated to the fork, noted for whoever next touches it),
  then built `libfreeimage-3.18.0.so` / `libfreeimageplus-3.18.0.so`
  directly via `make -f Makefile.gnu` / `Makefile.fip` with `-g -O2`
  (debug info kept, nothing stripped).
- New: built FreeImageRe (git `97e3a99`) with the four patches in
  `patches/`, `CMAKE_BUILD_TYPE=RelWithDebInfo`, and the same
  `USE_SYSTEM_*`/`FREEIMAGE_WITH_*` flags as `rules.freeimagere`.
- Compared with `abidiff --headers-dir1 <old Dist> --headers-dir2 <new
  Source> libfreeimage-3.18.0.so libFreeImage.so`. Full output saved at
  `evidence/abidiff-libfreeimage-vs-libFreeImage.txt`.

**Verdict: not safe to relink in place under the same SONAME. Safe and
straightforward as a soname-bump-and-rebuild transition.** The delta is
small and well-understood, not a wall of unknown breakage:

0. **(Most impactful, fully fixable) Default pixel byte order flipped.**
   `Source/FreeImage.h`'s `FREEIMAGE_COLORORDER` fallback changed from
   "RGB on big-endian, BGR on little-endian" (the original, and what
   every current build of this package uses) to "always RGB". This
   isn't cosmetic: it's the actual in-memory byte order of every
   24/32-bit scanline `FreeImage_GetScanLine()` returns. Confirmed with
   a synthetic 1x1 pure-red PNG: the current package's library returns
   raw bytes `[0,0,255]` (B,G,R); FreeImageRe built with upstream's
   unpatched default returns `[255,0,0]` (R,G,B) for the *identical*
   input — a silent red/blue channel swap for every color image, for
   every caller that doesn't explicitly set `FREEIMAGE_COLORORDER`
   (essentially all of them, since they've never needed to before).
   Fixed and **verified byte-for-byte identical to the current package**
   by combining `patches/restore-default-color-order.patch` (restores
   the header's auto-detection for anyone consuming the header directly)
   with `-DFREEIMAGE_COLORORDER=BGR` at configure time (the CMake cache
   default is unconditionally "RGB" regardless of the header, so both
   are needed together — see `rules.freeimagere`). This is a deliberate
   upstream default change, not a bug, so raise it with upstream as a
   compatibility discussion, not a bug report.
1. **1 removed function**: `FreeImage_GetHistogram(FIBITMAP*, DWORD*,
   FREE_IMAGE_COLOR_CHANNEL)` is gone, replaced by a differently-shaped
   `FreeImage_MakeHistogram(FIBITMAP*, uint32_t binsNumber, void* minVal,
   void* maxVal, uint32_t* histR, ...)` (multi-channel, variable bin
   count) — not a mechanical rename, callers need real porting. Grep the
   archive (codesearch.debian.net) for actual callers before assuming
   this is inconsequential.
2. **1 function with a genuine signature change**: `FreeImage_ConvertToFloat`
   gained a second parameter (`FIBOOL`, defaulted in the header for C++
   callers that recompile, but a real ABI change for anything already
   compiled against the 1-argument version).
3. **3 more functions flagged "incompatible" by abidiff**
   (`FreeImage_GetInfo`, `FreeImage_GetInfoHeader`, `FreeImage_GetPalette`)
   — but on inspection these are just typedef/struct **renames** with
   identical size and field order (`RGBQUAD`→`FIRGBA8`,
   `BITMAPINFO`→`FIBITMAPINFO`, etc.) — lower real-world risk than they
   look (recompiling against the new headers is transparent; the concern
   is only for tools/bindings that match on the old type names), but
   still exactly the kind of change Debian's `dpkg-gensymbols`/soname
   policy treats as a hard "must bump the SONAME" signal.
4. **No SONAME at all** on the built library (`libFreeImage.so`, no
   `.so.N`) — see item 2 below in the open-items list; independent of
   the above, still needs a patch regardless of the ABI verdict.
5. **1012 "added" functions**, only 27 of them real new public
   `FreeImage_*` API (additive, non-breaking, all fine). The other ~985
   are C++ internals (plugin classes, the bundled LibJXR codec, TagLib,
   CacheFile, ...) that are only visible in the dynamic symbol table
   because the new CMake build doesn't set `-fvisibility=hidden`, unlike
   the current package's Makefiles. Not an ABI break, but worth a
   `-fvisibility=hidden` patch for symbol-table hygiene and faster
   dynamic linking, matching the old build's behaviour.

**Bottom line for the "do we need a rebuild+transition" question**: yes,
formally — there's one removed symbol and one changed signature, so per
Debian's own shared-library policy the SONAME must bump (e.g.
`libfreeimage3` → `libfreeimage4`) and the ~15 remaining reverse
dependencies need a rebuild against it, same as any other upstream
version bump with minor API changes. That's a small, well-scoped,
standard transition — not a "this can't be done" situation. What it is
*not* safe to do is relink the new library under the existing
`libfreeimage3`/SONAME-3 in place: at minimum the color-order default
(if left unpatched) and the two real API changes would break existing
binaries silently or outright.

**Aside, unrelated to the fork**: reproducing the *current* package's build
from a plain `debian/sid` checkout hit two unrelated pre-existing quirks,
worth a look regardless of this transition: `debian/patches/CVE-2019-12211-13.patch`
and `debian/patches/Fix-big-endian.patch` are themselves CRLF-encoded and
fail to `quilt push` against the (LF) `+ds2` tree with "different line
endings" until converted; and `Disable-vendored-dependencies.patch`'s hunk
touching `Source/FreeImage/PluginTIFF.cpp`'s `#include` lines had the same
problem. Not blocking (worked around with `sed 's/\r$//'`), but if nobody's
rebuilt this package from a fresh checkout in a while, it's worth
confirming the *official* build pipeline (`dpkg-source -x` + `dpkg-buildpackage`,
as opposed to a live git worktree) doesn't hit the same thing.

## What's proven to work

1. **The core plan is sound.** FreeImageRe's own README states the shared
   library "is binary compatible with FreeImage 3.18 and can replace it."
   Its CMakeLists.txt gained proper `USE_SYSTEM_<LIB>` / `USE_SYSTEM_LIBS`
   switches for zlib, libjpeg, libpng, libtiff, libwebp, libraw, OpenEXR
   and libheif in a PR merged 2026-07-01 (by GitHub user `apteryks`, a
   known Guix packager) — i.e. upstream is *already* actively working on
   distro-friendliness, very recently.
2. **`libFreeImage.so` builds successfully** with:
   `cmake -DUSE_SYSTEM_ZLIB=ON -DUSE_SYSTEM_LIBJPEG=ON -DUSE_SYSTEM_LIBPNG=ON
   -DUSE_SYSTEM_LIBTIFF=ON -DUSE_SYSTEM_LIBWEBP=ON -DUSE_SYSTEM_LIBRAW=ON
   -DUSE_SYSTEM_LIBOPENEXR=ON -DUSE_SYSTEM_LIBHEIF=ON
   -DFREEIMAGE_WITH_LIBJPEGXL=OFF -DFREEIMAGE_WITH_PYTHON_BINDINGS=OFF`
   plus the patches in `patches/`, against Debian's own libjpeg-dev,
   libpng-dev, libtiff-dev, libwebp-dev, libopenexr-dev, libraw-dev,
   libheif-dev. Confirmed with a standalone test program dynamically
   linked against the result, run via `LD_LIBRARY_PATH`: it reports
   version `4.2.1`, enumerates 37 registered formats (BMP, ICO, JPEG, JNG,
   KOALA, IFF, MNG, PBM/PGM/PPM(+RAW), PCD, PCX, PNG, RAS, TARGA, WBMP,
   PSD, CUT, XBM, XPM, DDS, GIF, HDR, G3, SGI, EXR, J2K, JP2, PFM, PICT,
   RAW, WebP, JPEG-XR).
3. **Test program links successfully with `-Wl,-z,now`**, i.e. it would
   survive Debian's default `hardening=+all` (bindnow) — this matters
   because it's exactly what exposed finding #C below.
4. Yato (agruzdev's own header-only utility library, Apache-2.0, MIT-
   compatible, no copyleft concerns) built fine via its `ExternalProject`
   path for this test. For a real package it must be vendored into the
   orig tarball instead of fetched at build time (item 6 below) since it
   has no Debian package of its own.
5. Two of three legacy Debian patches for private-libtiff-header usage
   (originally `Disable-vendored-dependencies.patch`) port over to
   FreeImageRe's refactored source tree almost mechanically — same three
   files affected (`Source/Plugins/PluginG3.cpp`, `Source/Plugins/XTIFF.cpp`
   /formerly `Source/Metadata/XTIFF.cpp`/, plus `FreeImage.h`), same root
   cause (`tiffiop.h`/`transupp.h` are private headers Debian's
   libtiff-dev/libjpeg-dev don't ship). See `patches/disable-private-tiff-api-usage.patch`,
   verified to compile.
   `Fix-compatibility-with-system-libpng.patch` and
   `Use-system-jpeg_read_icc_profile.patch` (the two other structural
   patches on the current package) are **no longer needed**: FreeImageRe's
   `PluginPNG.cpp`/`PluginJPEG.cpp` already compiled cleanly against sid's
   libpng 1.6.58 / libjpeg-turbo without them (upstream already modernized
   past what those patches worked around).

## Bugs found in FreeImageRe's brand-new system-libs support (2026-07-01 PR)

These are genuine upstream bugs, not packaging-only workarounds — worth
reporting to https://github.com/agruzdev/FreeImageRe regardless of whether
Debian ships a local patch meanwhile.

- **A. `cmake/dependency.tiff.cmake` typo**: defines the alias target as
  `libTIFF` (lowercase `l`) but `Source/CMakeLists.txt` links against
  `LibTIFF` (capital `L`). CMake target names are case-sensitive; this
  makes `USE_SYSTEM_LIBTIFF=ON` fail at link time with
  `cannot find -lLibTIFF`. Fixed in `patches/fix-libtiff-alias-typo.patch`.
- **B. `cmake/dependency.webp.cmake` incomplete pkg-config module list**:
  only pulls in `libwebp`, but `PluginWebP.cpp` also calls the `WebPMux*`
  API from the separate `libwebpmux` pkg-config module. The resulting
  `libFreeImage.so` builds "successfully" (Linux allows unresolved
  symbols in a `.so` by default) but fails to link against with
  `-Wl,-z,now`/bindnow, and would `dlopen`/crash-on-call in the field.
  **This is the kind of bug that would only surface after upload**, when
  something built with Debian's default hardening actually calls a
  WebP-with-metadata code path. Fixed in `patches/fix-libwebpmux-linking.patch`.
- **C. HEIF support silently doesn't register at runtime.** `PluginHEIF.cpp`
  compiles fine and `CreatePluginHEIF` is present as an exported symbol,
  but `ldd libFreeImage.so` shows **no dependency on `libheif.so` at all**,
  and the test program's `FreeImage_GetFIFCount()`/format list did not
  include HEIF. There's a `LibHeif` C++ wrapper class in the object
  (`LibHeif::GetInstance()`) suggesting HEIF may be loaded lazily via
  `dlopen` at runtime rather than linked normally (matching the
  changelog's "2-level dependencies info reporting" note in v4.0.0), which
  would explain both observations if the runtime `dlopen` silently fails
  in this environment. **Not root-caused** — needs actual runtime
  debugging (strace the dlopen, check `GetHeifDependencyInfo()`) before
  relying on HEIF support in the packaged library.

## Open items, roughly in priority order

1. **FreeImagePlus (the C++ wrapper) — RESOLVED, carry it forward, don't
   wait on upstream.** See `PORTING_NOTES-FreeImagePlus.md` for the full
   writeup. Short version: took the old FreeImage 3.18
   `Wrapper/FreeImagePlus/` source, applied purely mechanical type
   renames (`BOOL`→`FIBOOL`, `BYTE`→`uint8_t`, `WORD`→`uint16_t`,
   `DWORD`→`uint32_t`, `RGBQUAD`→`FIRGBA8`, etc. — all byte-identical
   underlying types, matching FreeImageRe's own renames), ported the one
   real casualty (`fipImage::getHistogram()`, a thin wrapper over the now-
   removed `FreeImage_GetHistogram` — see item 2 below), and wrote a small
   `Wrapper/FreeImagePlus/CMakeLists.txt` from scratch (upstream has none
   — the whole `Wrapper/` directory is gone, not just unwired). **Built
   `libFreeImagePlus.so` successfully as part of FreeImageRe's own CMake
   tree, and ran an end-to-end test**: `fipImage::load()` on a real PNG,
   pixel access, byte order all correct and matching the current package.
   The whole port was ~20 minutes of work, all but ~10 lines of it
   mechanical. The ported tree is in `FreeImagePlus-ported/`.
   Remaining before this ships: fold it into the orig tarball assembly as
   a second component (documented in copyright as Debian-added, sourced
   from FreeImage 3.18), double-check the `getHistogram()` bin math
   against a real multi-pixel image, and — optional, not blocking — send
   the port upstream as a courtesy PR once it's shipped, since
   FreeImageRe dropping the wrapper reads like a deliberate restructure
   (their energy is visibly going into the Python bindings instead) with
   no sign it's coming back on any useful timeline.
   This also affects 3 of the current 5 binary packages
   (`libfreeimageplus3`, `libfreeimageplus-dev`, `libfreeimageplus-doc`),
   and at least one live reverse-dependency needs it specifically
   (`photoqt` build-depends on `libfreeimageplus-dev`, per the `dak rm`
   dry-run pasted into the bug) — this port removes that blocker.
2. **ABI/SONAME — DONE, see the "ABI comparison" section above for the
   full result.** `add_library(FreeImage SHARED)` in
   `Source/CMakeLists.txt` sets no `OUTPUT_NAME`/`VERSION`/`SOVERSION`, so
   as-is it installs as `libFreeImage.so` with *no* `.so.N` at all —
   nothing like the current `libfreeimage.so.3.18.0 -> .so.3 -> .so`
   scheme reverse-deps link against. `abidiff` against the current
   `libfreeimage.so.3` (with `patches/` applied and
   `-DFREEIMAGE_COLORORDER=BGR`) found 1 removed function and 1 changed
   signature — small, but enough that Debian's own shared-library policy
   calls for a SONAME bump, not keeping `libfreeimage3` as-is. Remaining
   sub-task: still add a patch setting `OUTPUT_NAME "freeimage3" VERSION
   ... SOVERSION 4` (or whatever the agreed new SONAME is) on the
   `FreeImage` CMake target (and the FreeImagePlus equivalent, once it
   exists per item 1) — nothing does this yet.
3. **No `USE_SYSTEM_LIBOPENJPEG` switch exists** in
   `cmake/dependency.openjpeg.cmake` (unlike png/tiff/webp/raw/jpeg/zlib/
   heif/yato, which all gained one in the July PR). Needed to keep JP2/J2K
   support without an unacceptable network fetch at build time. This is a
   small, mechanical patch (copy the pattern from
   `dependency.png.cmake`, target `openjp2` via `pkg_check_modules(... 
   libopenjp2)` since Debian ships `.pc` for it) — not yet written.
   `FREEIMAGE_WITH_LIBJPEGXL` has the same problem but is a much bigger
   lift (its own `ExternalProject` unconditionally builds `brotli`,
   `highway`, `lcms2` from source too) — recommend just disabling it
   (`-DFREEIMAGE_WITH_LIBJPEGXL=OFF`, as done in the verified build above)
   for a first upload and following up with upstream separately, since
   JPEG-XL is a new format the current package doesn't support anyway (no
   regression).
4. **LibJXR**: FreeImageRe vendors its own copy under `3rdParty/LibJXR`
   (small, self-contained, no network fetch, Microsoft's permissive "JPEG
   XR Device Porting Kit" license — see `3rdParty/LibJXR/LICENCE`).
   The *current* freeimage package instead strips the equivalent
   `Source/LibJXR` via `Files-Excluded` and links Debian's own
   `libjxr-dev` package (see the historical `Use-system-dependencies.patch`
   for the exact include-path/`-ljxrglue` adjustments). Decide: keep
   FreeImageRe's embedded copy (simpler, one new copyright stanza +
   probably a lintian override for the embedded-code-copy warning) or
   port the old system-libjxr patch (matches existing Debian practice,
   more work, drops one embedded copy). Leaning towards keeping the
   embedded copy for a first upload given its small size and permissive
   license, revisit later.
5. **HEIF runtime registration** — see bug C above. Root-cause before
   advertising HEIF/HEIC support in the package description.
6. **Yato must be vendored, not fetched.** No Debian package provides it.
   `USE_SYSTEM_YATO=ON` requires a CMake package config Debian doesn't
   have; the network-fetch path is obviously unacceptable for a real
   build. Practical options: (a) add a small local `YatoConfig.cmake` /
   patch `dependency.yato.cmake` to point at a vendored copy shipped in
   the orig tarball (e.g. as a second orig component `+dfsg-yato`, pinned
   to the same commit upstream's `ExternalProject_Add` currently fetches:
   `4920cfc8cf8fa2c4879f3b7679b2a1aa6092bae4`), documented in
   `debian/copyright` (Apache-2.0, no issue); or (b) pester upstream to
   tag proper Yato releases and get it packaged separately in Debian
   first. (a) is the pragmatic short-term choice.
7. **CVE audit — DONE, see `CVE-AUDIT.md`.** Short version: the tracker
   lists 46 open CVEs (not 39 — the tracker's own summary page undercounts;
   confirmed against its raw JSON). Cross-checked each one's exact affected
   function against FreeImageRe's commit history (via GitHub's commit
   search API, not just changelog claims) and against what Debian already
   unbundles: **14 confirmed fixed** by FreeImageRe (traceable commits),
   **1 more claimed** in its changelog but not commit-traceable
   (CVE-2021-33367), **8 are moot for Debian either way** (they're in
   FreeImage's *bundled* OpenEXR-2.2/OpenJPEG snapshots, which Debian's
   packaging — old and new — never ships, always linking system libs
   instead; worth flagging to the security team as not-affected
   regardless of this transition), and **23 remain genuinely open even in
   the actively-maintained fork** (own-code bugs across the TIFF, JPEG,
   RAS, TARGA, XPM, PSD, IPTC/Exif plugins and the EXR wrapper). The
   transition measurably helps but does not "close" this bug by itself —
   say so plainly in the upload changelog rather than implying otherwise.
8. **debian/copyright needs a full re-audit**, not just a header-note
   update: the fork reorganized `Source/FreeImage/*.cpp` into
   `Source/Plugins/*.cpp`, added new files (HEIF plugin, JXR 3rdParty
   tree, Yato once vendored), and the existing per-file copyright
   breakdown in the current `debian/copyright` is written against the old
   layout. Do this with a real diff-against-upstream pass, not by hand.
9. **First target is experimental**, matching what was already said in
   the bug (2026-01-17) and matching Debian practice for a source-package
   upstream swap with this many reverse-dependencies. Don't go straight
   to unstable.
10. **Version/package naming**: even if item 2's ABI check comes back
    compatible, consider whether `Standards-Version`/changelog should
    describe this explicitly as a fork transition (e.g.
    `4.2.1+dfsg1-1~exp1`) rather than silently continuing the `3.18.0+ds2`
    version series, since the fork's own versioning restarted at 4.0 "as
    next step after FreeImage 3.18" (their words, `FreeImage-Whatsnew.txt`).

## Files in this directory

- `patches/*.patch` — the four verified structural patches, DEP-3
  headers, confirmed to apply cleanly (`patch -p1 --dry-run`) against a
  fresh `git clone https://github.com/agruzdev/FreeImageRe`.
- `control.freeimagere`, `rules.freeimagere`, `watch.freeimagere` — draft
  replacements for `debian/control`, `debian/rules`, `debian/watch`.
- `evidence/abidiff-libfreeimage-vs-libFreeImage.txt` — full `abidiff`
  output behind the "ABI comparison" section above.
- This file.

None of this has been wired into the actual `debian/` build in this
branch — see `README.md` for why.
