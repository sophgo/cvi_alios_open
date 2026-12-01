# stb (vendored, header-only)

Pinned copies of three public-domain / MIT single-header libraries by Sean Barrett.
They replace the OpenCV image codecs in tdl_sdk and are the only image file I/O
used by `libtdl_core` on platforms built without OpenCV.

| File | Version | Upstream repo / commit | sha256 |
|---|---|---|---|
| `stb_image.h` | 2.30 | https://github.com/nothings/stb @ `013ac3beddff3dbffafd5177e7972067cd2b5083` | `594c2fe35d49488b4382dbfaec8f98366defca819d916ac95becf3e75f4200b3` |
| `stb_image_write.h` | 1.16 | https://github.com/nothings/stb @ `1ee679ca2ef753a528db5ba6801e1067b40481b8` | `cbd5f0ad7a9cf4468affb36354a1d2338034f2c12473cf1a8e32053cb6914a05` |
| `stb_image_resize2.h` | 2.50 | https://github.com/nothings/stb_image_resize @ `2768987dbd7119eb840104b7a3f96ff09d21a7b4` (split out of the main stb repo; do not fetch it from nothings/stb) | `7420ce124ccd746e47f66d85235eb22838b339ae0689a72d6eb2e3d32dc657d1` |

Re-download:

```
curl -sSL -o stb_image.h         https://raw.githubusercontent.com/nothings/stb/013ac3beddff3dbffafd5177e7972067cd2b5083/stb_image.h
curl -sSL -o stb_image_write.h   https://raw.githubusercontent.com/nothings/stb/1ee679ca2ef753a528db5ba6801e1067b40481b8/stb_image_write.h
curl -sSL -o stb_image_resize2.h https://raw.githubusercontent.com/nothings/stb_image_resize/2768987dbd7119eb840104b7a3f96ff09d21a7b4/stb_image_resize2.h
sha256sum stb_image.h stb_image_write.h stb_image_resize2.h   # compare with the table
```

## Usage rules inside tdl_sdk

- Exactly one translation unit defines the implementation
  (`src/framework/image/image_factory.cpp`). Everywhere else just `#include "stb_image.h"`.
- Always build with `STB_IMAGE_STATIC` / `STB_IMAGE_WRITE_STATIC` / `STBIR_STATIC`
  so no `stbi_*` symbol is exported from `libtdl_core.so`. On CV181X the IVE library
  `libcvi_ive_tpu.so` already exports an older `stbi_*` set (v2.25); exporting ours
  too would cause symbol interposition between two incompatible versions.
- `STBI_NO_THREAD_LOCALS` and `STBIR_NO_SIMD` are required for the AliOS build and
  are harmless on Linux; keep the macro list identical on both OSes.
- Other copies in the SDK tree (`oss/stb` v2.27, `ive/3rdparty/stb` v2.25) are not
  used by tdl_sdk and must not be added to its include path.

## License

Dual-licensed: MIT or public domain (Unlicense), see `LICENSE`. Choose either.

## Upstream policy

The upstream `CONTRIBUTING.md` forbids AI-generated contributions. Nothing from this
project may be submitted to nothings/stb or nothings/stb_image_resize as a PR or
issue. Local patches, if ever needed, stay in this directory and must be noted here.
