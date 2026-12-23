# The build image: devkitPro's public one, at the version the port was played with (GCC 15.2.0, libnx 4.12.0,
# deko3d 0.5.0, switch-mesa 20.1.0), and libuam, which has no package. From the repository's root:
#   docker build -t frwl-nx -f tools/docker/Dockerfile .
# The Linux test harness (sdk/harness/) needs Clang, EGL, llvmpipe, gdb and ffmpeg as well, 1 GB more, in a second image:
#   docker build -t frwl-nx-harness --target harness -f tools/docker/Dockerfile .
FROM devkitpro/devkita64:20260219 AS base

FROM base AS libuam
RUN apt-get update && apt-get install -y --no-install-recommends meson bison flex python3-mako
COPY tools/switch/build_libuam.sh /tmp/tools/switch/
RUN bash /tmp/tools/switch/build_libuam.sh

FROM base AS switch
COPY --from=libuam /opt/devkitpro/portlibs/switch/lib/libuam.a /opt/devkitpro/portlibs/switch/lib/
COPY --from=libuam /opt/devkitpro/portlibs/switch/include/libuam /opt/devkitpro/portlibs/switch/include/libuam

FROM switch AS harness
RUN apt-get update && apt-get install -y --no-install-recommends \
        clang libegl-dev libgl-dev libegl-mesa0 libgl1-mesa-dri gdb ffmpeg \
    && rm -rf /var/lib/apt/lists/*

# what a build without --target gives
FROM switch
