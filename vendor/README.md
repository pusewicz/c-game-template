# Libraries

Each folder has the unchanged files of one library, and its license. Our options for them are in `src`:
`engine/audio/miniaudio.h`, `engine/font/stb_truetype.h` and `base/math.h`.
`tracy` has only the client, and builds only with `rake run:profile`. Its viewer must have the same version.
To update a library, copy its files again, change the version here, and run `rake check`.

| Folder | Version | Source |
|---|---|---|
| `handmade_math` | commit 661fef0893bccfe30342049e848b8d54e7430234 | https://github.com/HandmadeMath/HandmadeMath |
| `miniaudio` | 0.11.26 | https://github.com/mackron/miniaudio |
| `stb` | commit 21866938dc8288aec83f31bb02e655a0d3847cd7 | https://github.com/nothings/stb |
| `tracy` | 0.15.1, the folder `public` without the headers for graphics and other languages | https://github.com/wolfpld/tracy |
