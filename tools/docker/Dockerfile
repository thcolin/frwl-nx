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
# deko3d : la 0.5.0 de devkitPro n'a ni l'orientation de l'axe Y, ni les correctifs de son dépôt depuis
RUN git clone -q https://github.com/fincs/dekotools.git /tmp/dekotools && cd /tmp/dekotools \
    && git checkout -q c15523cea963c04fad77a46f23c3a96d26a86ab9 \
    && meson setup build && ninja -C build install && rm -rf /tmp/dekotools
RUN git clone -q https://github.com/devkitPro/deko3d.git /tmp/deko3d && cd /tmp/deko3d \
    && git checkout -q 373bfd43d8b2d805fa2eb7d406dbb823032df958 \
    && export DEVKITPRO=/opt/devkitpro PATH=/opt/devkitpro/tools/bin:/opt/devkitpro/devkitA64/bin:$PATH \
    && make -j4 && make install && rm -rf /tmp/deko3d
