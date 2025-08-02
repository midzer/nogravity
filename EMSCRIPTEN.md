# Emscripten

## Build

```
emmake make
```

## Link

```
em++ -flto -O3 -fno-rtti -fno-exceptions libGL.a rlx32/src/*.o rlx32/src/linux/*.o rlx32/src/renderers/opengl/*.o rlx32/src/renderers/opengl/linux/*.o src/*.o src/Linux/*.o -o index.html -sUSE_SDL=2 -sUSE_LIBPNG -sUSE_VORBIS -sASYNCIFY -sASYNCIFY_IGNORE_INDIRECT -sASYNCIFY_ONLY=@funcs.txt -sENVIRONMENT=web -sFULL_ES2 -lGL -lopenal --preload-file NOGRAVITY.RMX --closure 1
```
