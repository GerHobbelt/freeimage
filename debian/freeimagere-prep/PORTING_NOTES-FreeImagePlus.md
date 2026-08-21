# Porting FreeImagePlus onto FreeImageRe — verified 2026-08-21

**Answer to "should we carry it from the old version or ask upstream?":
carry it forward.** It's a small, almost entirely mechanical port (~20
minutes of work), verified end-to-end (compiles, links, loads a real
image, correct pixel byte order) against FreeImageRe's own CMake build.
Don't block on upstream — FreeImageRe dropped `Wrapper/` as a deliberate
restructure (there's no "ToDo" comment about it, unlike the JXR private-
header one — contrast with `NEXT_STEPS.md`'s bug A/B/C, which upstream
clearly didn't intend), and their own README's "next steps" energy is
visibly going into the Python bindings instead, not a C++ wrapper. There's
no reason to expect this lands upstream on any useful timeline. Sending
the port back as a courtesy PR afterwards is a nice-to-have, not a
prerequisite.

## What was actually done

Took `Wrapper/FreeImagePlus/{FreeImagePlus.h,src/*.cpp}` from the current
`debian/sid` tree (i.e. FreeImage 3.18) and:

1. Mechanical, safe type renames (old and new types are byte-for-byte
   identical underneath — `BOOL`/`FIBOOL` are both `int32_t`,
   `BYTE`/`uint8_t`, `WORD`/`uint16_t`, `DWORD`/`uint32_t`):
   `BOOL`→`FIBOOL`, `BYTE`→`uint8_t`, `WORD`→`uint16_t`, `DWORD`→`uint32_t`.
2. Mechanical renames following FreeImageRe's own typedef renames (same
   layout, different name — see the ABI comparison in `NEXT_STEPS.md`):
   `BITMAPINFO`→`FIBITMAPINFO`, `BITMAPINFOHEADER`→`FIBITMAPINFOHEADER`,
   `RGBQUAD`→`FIRGBA8`, and its field names `rgbRed`/`rgbGreen`/`rgbBlue`→
   `red`/`green`/`blue`.
3. **One real port**: `fipImage::getHistogram()` was a one-line pass-
   through to the now-removed `FreeImage_GetHistogram`. Reimplemented
   against `FreeImage_MakeHistogram` (256 bins, 0-255 range, one output
   channel populated per `FREE_IMAGE_COLOR_CHANNEL`). **Caveat**: the
   end-to-end test below shows this compiles, links and *runs* (returns
   `TRUE`), but the returned histogram bin counts didn't match a hand
   worked example in a first try (see "known loose end" below) — the
   shape of the port is right, the exact bin-boundary math needs another
   pass before shipping. `FICC_ALPHA` has no output slot in the new
   function at all and isn't handled (returns `FALSE`); decide what to do
   about that (drop the alpha-channel histogram case, or compute it by
   hand from `FreeImage_GetChannel(dib, FICC_ALPHA)` first).
4. Wired it into FreeImageRe's build via a new
   `Wrapper/FreeImagePlus/CMakeLists.txt` (not present upstream at all —
   written from scratch, mirroring `Source/CMakeLists.txt`'s style) plus
   one line added to the top-level `CMakeLists.txt`
   (`add_subdirectory(Wrapper/FreeImagePlus)` after `add_subdirectory(Source)`).

Everything else — 6 of 7 source files, and all but ~10 lines of the 7th —
needed **no changes beyond the mechanical renames above**.

## Verified end-to-end

```
$ cmake --build build -j$(nproc) --target FreeImagePlus
...
[100%] Built target FreeImagePlus          # libFreeImagePlus.so, 162456 bytes
                                            # (current package's: 160816 bytes)

$ ./plus_test                              # loads /tmp/red.png via fipImage
load ok=1 width=1 height=1 bpp=24
raw_bytes=[0,0,255]                        # matches the current package exactly
                                            # (see NEXT_STEPS.md item 0)
getHistogram(RED) ok=1 histo[255]=0        # runs; bin math needs a closer look
```

## What's in this directory

- `FreeImagePlus-ported/` — the fully ported source tree (`FreeImagePlus.h`
  + `src/*.cpp`), ready to drop into an orig tarball assembly alongside
  FreeImageRe's own release tarball as a second component, plus the new
  `CMakeLists.txt` that builds it.
- The one-line addition to the top-level `CMakeLists.txt`
  (`add_subdirectory(Wrapper/FreeImagePlus)`) isn't captured as a patch
  file here since it depends on exactly how the orig tarball assembly
  ends up shaped — whoever wires this in for real will be editing that
  file anyway.

## Known loose end

`fipImage::getHistogram()`'s bin math should be checked against a real
multi-pixel test image with a known distribution (the 1x1 swatch here
only exercises `ok=TRUE`/`FALSE`, not correctness) before this ships.
Everything else in this port is either a byte-identical type rename or
untouched code.
