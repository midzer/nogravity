# Performance, and comparison with the previous web version

Measured on Linux with a Radeon HD 5670 and Thorium. "Previous" is the version in `dist/`, built from the `emscripten` branch (gl4es, ASYNCIFY).

## Web: previous and new

| | Previous | New |
|---|---|---|
| Download | 39.5 MB | 35.0 MB |
| of it WebAssembly / JavaScript | 1447 / 91 kB | 987 / 99 kB |
| Main thread per frame, main menu | 12.5 ms | 0.9 ms |
| Main thread per frame, first mission | 12.6 ms | 1.3 ms |
| Buffer uploads per frame | about 370 | 2 |
| Draw calls per frame, menu / mission | 122 / 129 | 106 / 82 |
| Click to first picture, from a local server | 0.65 s | 0.8 s |
| the same on the second visit | 0.4 s | 0.6 s, without a download |
| Settings, pilots, high scores | lost | kept |
| Touch controls | none | yes |
| Picture | 640x480, stretched | the screen's resolution |
| Hidden tab | - | pauses the mission |

- Both versions reach 60 fps on this computer. The previous one's 12.5 ms include the time that it spends waiting actively for the next frame, so its real work is less than that. The processor is kept busy either way, which costs a phone's battery.
- The start takes slightly longer because the data has to be unpacked and checked. With a real connection the smaller download outweighs that: 4.5 MB take 0.7 s at 50 Mbit/s.
- While loading, the browser was never blocked for longer than 0.23 s (at the start), and 0.06 s when a mission starts.

![First mission: previous version left, new version right](images/old-and-new.jpg)

**Colours:** the previous version swapped red and blue in many pictures (space, displays, ships). So did the native Linux version with OpenGL. The software renderer shows them as on the right.

![Touch controls](images/touch.jpg)

## Benchmark

`nogravity --bench 1` plays the first of the six demos with a fixed time step for 1400 frames, without VSync, and prints how long the main thread took per frame. On the web: `?arg=--bench&arg=1`. In ms, average / 95% are faster than:

| Demo | Native, `glBegin` renderer | Native now | Web now |
|---|---|---|---|
| 1 | 1.40 / 2.09 | 0.36 / 0.66 | 0.68 / 2 |
| 2 | 2.16 / 3.16 | 0.58 / 1.03 | |
| 3 | 2.26 / 3.04 | 0.48 / 0.76 | |
| 4 | 2.47 / 3.82 | 0.55 / 0.91 | |
| 5 | 3.49 / 7.10 | 1.39 / 3.74 | 2.07 / 5 |
| 6 | 2.42 / 4.59 | 0.68 / 1.63 | |

Without `glFinish()` the graphics card works in parallel, so its time isn't part of "now".

## What helped

- **Drawing in batches** (`gl_batch.cpp`) instead of `glBegin()`/`glEnd()` for each polygon: demo 1 from 1.40 to 0.98 ms, demo 5 from 3.49 to 2.82 ms.
- **No `glFinish()`** before showing a frame: from 0.98 to 0.36 ms and from 2.82 to 1.39 ms.
- **Larger music buffers**: 32 kB instead of one for every 20 ms of music. Web, demo 1 from 0.84 to 0.68 ms, demo 5 from 2.24 to 2.07 ms.
- **Sleeping instead of waiting actively** for the next frame, see above. Not part of the benchmark.

## What didn't help, and was left out

- Link-time optimization on native: no measurable difference. The web version uses it, as it makes the files smaller.
- WebAssembly SIMD wasn't tried: transforming and lighting takes a third of the web version's time in the busiest demo, which is less than 1 ms, in code full of conditions.
