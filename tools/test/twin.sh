#!/bin/bash
# twin.sh [commit]: the harness with two GL renderers in it, this tree's and the one of an earlier commit (the last one,
# HEAD), fed the same draws and compared pixel by pixel (sdk/harness/gl_twin.h). Run in the harness image, from the
# repository. Without a commit, the earlier renderer of the last build is used again.
#   env: OUT (out/twin), JOBS (6), FLAGS (more compile and link flags, such as -fsanitize=address), OLD (the folder for
#        the earlier commit's files), PREPARE=1 (write that folder and stop, where git is)
# The earlier renderer keeps its own copy of what it is built on: the vertex assembly, the texture formats, the keys.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R"
OUT=${OUT:-out/twin}; OLD=${OLD:-$OUT/old}
mkdir -p "$OUT"
if [ -n "$1" ] || [ ! -d "$OLD" ]; then
    rm -rf "$OLD"; mkdir -p "$OLD"
    git archive "${1:-HEAD}" gl sdk/runtime/gpu | tar -x -C "$OLD"
fi
[ -n "$PREPARE" ] && exit 0

# names both would define, the earlier copy's under another one
RENAMED="CreateBackend DrawImage DrawOverlay ForgetScreenObjects screen_objects Assemble FvfInputs Format Describe DescribeSurface LevelSize
 LevelOffset FaceSize TotalSize DecodeLevel LinearColorFormat LinearDepthFormat SurfaceSize CopySurfaceMemory ParseDeclaration
 PackColor ApplyPixelConstants"
side() {  # side <new|old> <file> <function>
    echo "// written by tools/test/twin.sh"
    echo "#include <dxgiformat.h>"
    for h in algorithm array atomic bit chrono cmath cstdint cstdio cstdlib cstring deque functional map memory mutex set string thread unordered_map \
             utility vector; do echo "#include <$h>"; done
    [ "$1" = old ] && for n in $RENAMED; do echo "#define $n Old$n"; done
    echo "#define private public"
    echo "#include \"$2\""
    echo "#undef private"
    [ "$1" = old ] && for n in $RENAMED; do echo "#undef $n"; done
    cat <<END
#include "gl_twin.h"
namespace harness {
void $3(gpu::Backend* b, std::map<uint64_t, TwinTarget>& out) {
    for (auto& [key, t] : static_cast<glr::GlBackend*>(b)->targets_) out[key] = {t.data, t.gw, t.gh, t.w, t.h, t.depth, t.tex};
}
END
    [ "$1" = old ] && echo "std::unique_ptr<gpu::Backend> CreateOldBackend(glr::Host* host) { return glr::OldCreateBackend(host); }"
    echo "}"
}
put() { cat > "$1.tmp"; cmp -s "$1.tmp" "$1" && rm "$1.tmp" || mv "$1.tmp" "$1"; }
side new "$R/gl/gl_backend.cpp" NewTargets | put "$OUT/twin_new.cpp"
side old "$R/$OLD/gl/gl_backend.cpp" OldTargets | put "$OUT/twin_old.cpp"
for f in vertex texture; do
    { for n in $RENAMED; do echo "#define $n Old$n"; done
      [ $f = texture ] && printf '#define MarkDirty OldMarkDirty\n#define DirtyEpoch OldDirtyEpoch\n#define LastDirtyEpoch OldLastDirtyEpoch\n'
      echo "#include \"$R/$OLD/sdk/runtime/gpu/$f.cpp\""; } | put "$OUT/twin_old_$f.cpp"
done
# an object is rebuilt when its source is newer: these two only include theirs
for f in "$R"/gl/*.cpp "$R"/gl/*.h; do [ "$f" -nt "$OUT/twin_new.cpp" ] && touch "$OUT/twin_new.cpp"; done
JOBS=${JOBS:-6} LIBS=-lEGL LDFLAGS=$FLAGS ARCH=${ARCH:--march=armv8-a+crc+crypto} DEFS="-DXBE_SEGMENTED=1 -DXBE_GL_HARNESS -DXBE_GL_TWIN $FLAGS" \
    bash sdk/harness/build.sh -r . -g generated/game -o "$OUT" -G out/harness/gen -n frwl -e gl/gl_api.cpp -e gl/glsl.cpp \
    -e "$OUT/twin_new.cpp" -e "$OUT/twin_old.cpp" -e "$OUT/twin_old_vertex.cpp" -e "$OUT/twin_old_texture.cpp"
