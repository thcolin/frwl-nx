# Image de build et de test : devkitA64, deko3d et switch-mesa viennent de l'image de base,
# on y ajoute libuam (Switch) et de quoi lancer le harness Linux (EGL, llvmpipe, gdb, ffmpeg).
#   docker build -t frwl-nx-build -f tools/docker/Dockerfile .
FROM devkitpro-mesa-rust
RUN apt-get update && apt-get install -y --no-install-recommends \
        libegl-dev libgl-dev libegl-mesa0 libgl1-mesa-dri mesa-utils-extra \
        gdb ffmpeg python3-pil lld \
    && rm -rf /var/lib/apt/lists/*
COPY tools/switch/build_libuam.sh /tmp/libuam/tools/switch/build_libuam.sh
RUN WORK=/tmp/libuam/work bash /tmp/libuam/tools/switch/build_libuam.sh && rm -rf /tmp/libuam
