# BAD (TEBLID) and HashSIFT binary descriptors - "Revisiting Binary Local Image Description for
# Resource Limited Devices" (Suarez, Buenaposada, Baumela, RA-L 2021). CPU only.
#
# Build:   docker build --progress=plain -t efficient-descriptors .
# Demo:    docker run --rm efficient-descriptors
#          (headless: upstream homography_demo under Xvfb, then docker/headless_demo comparing
#           BAD / HashSIFT / ORB on both bundled image pairs; ends with "[demo] RESULT: PASS|FAIL")
# Images:  docker run --rm -v "$PWD/out:/out" -e DEMO_OUTPUT_DIR=/out efficient-descriptors
# Upstream demos with windows (Linux X11 host):
#          xhost +local:docker
#          docker run --rm -it -e DISPLAY=$DISPLAY -v /tmp/.X11-unix:/tmp/.X11-unix \
#              efficient-descriptors ./stereo_demo [hashsift]
#
# The descriptors use the released (pre-trained) parameters in BAD.cpp and HashSiftWeights*.h;
# training code is not part of the repository.

FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

# OpenCV 4.5.4 from Ubuntu 22.04 (README asks for OpenCV 4, tested with 4.5.2)
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake pkg-config libopencv-dev xvfb xauth \
    && rm -rf /var/lib/apt/lists/*

COPY . /opt/efficient-descriptors
WORKDIR /opt/efficient-descriptors/build

# Upstream targets (homography_demo, stereo_demo) plus the headless driver
RUN cmake -DCMAKE_BUILD_TYPE=Release .. \
    && make -j"$(nproc)" \
    && g++ -O3 -std=c++14 -DUPM_BAD_PARALLEL -DUPM_PARALLEL_SIFT -DUPM_PARALLEL_HASH_SIFT \
           -I.. ../docker/headless_demo.cpp ../BAD.cpp ../HashSIFT.cpp ../PatchSIFT.cpp \
           -o headless_demo $(pkg-config --cflags --libs opencv4) \
    && chmod +x ../docker/run_demo.sh

RUN useradd -m demo && chown -R demo /opt/efficient-descriptors/build
USER demo

CMD ["/opt/efficient-descriptors/docker/run_demo.sh"]
