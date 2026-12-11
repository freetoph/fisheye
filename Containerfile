FROM almalinux:9

RUN dnf -y install epel-release && \
    dnf config-manager --set-enabled crb && \
    dnf -y install gcc-c++ cmake make git \
        qt6-qtbase-devel opencv-devel && \
    dnf clean all

WORKDIR /src
COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && \
    cmake --build build -j"$(nproc)" && \
    ctest --test-dir build --output-on-failure

ENV QT_QPA_PLATFORM=xcb
ENTRYPOINT ["/src/build/fisheye-viewer"]
