
# -----------------------------------------
# SDL3
# -----------------------------------------
FROM com-sender-sdl:3.4.22 AS sdl

# -----------------------------------------
# BUILD
# -----------------------------------------
FROM com-sender-qt:22.04 AS build

COPY --from=sdl /usr/local/ /usr/local/

RUN ldconfig

WORKDIR /src

COPY . .

RUN cmake -S . -B build \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release

RUN cmake --build build --parallel $(nproc)

# -----------------------------------------
# LINUXDEPLOY
# -----------------------------------------
WORKDIR /tools

RUN wget -q \
    https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage \
    -O linuxdeploy.AppImage \
    && wget -q \
    https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage \
    -O linuxdeploy-plugin-qt.AppImage \
    && chmod +x linuxdeploy*.AppImage

ENV APPIMAGE_EXTRACT_AND_RUN=1

# -----------------------------------------
# APPDIR
# -----------------------------------------
WORKDIR /work

RUN mkdir -p AppDir/usr/bin

RUN cp /src/build/COM_Sender AppDir/usr/bin/COM_Sender

ENV QMAKE=/usr/bin/qmake6

RUN ./../tools/linuxdeploy.AppImage \
    --appdir AppDir \
    --executable AppDir/usr/bin/COM_Sender \
    --plugin qt

# -----------------------------------------
# FLATTEN RELEASE
# -----------------------------------------
RUN mkdir -p /bundle/COM_Sender-linux_x86_64

# Executable
RUN cp AppDir/usr/bin/COM_Sender \
    /bundle/COM_Sender-linux_x86_64/COM_Sender

# Libraries
RUN mkdir -p /bundle/COM_Sender-linux_x86_64/lib

RUN cp -a AppDir/usr/lib/* \
    /bundle/COM_Sender-linux_x86_64/lib/

# Qt plugins
RUN mkdir -p /bundle/COM_Sender-linux_x86_64/plugins

RUN cp -a AppDir/usr/plugins/* \
    /bundle/COM_Sender-linux_x86_64/plugins/

# Qt configuration
RUN printf '[Paths]\nPrefix=.\nLibraries=lib\nPlugins=plugins\n' \
    > /bundle/COM_Sender-linux_x86_64/qt.conf

# -----------------------------------------
# FIX RPATH
# -----------------------------------------
RUN patchelf --set-rpath '$ORIGIN/lib' \
    /bundle/COM_Sender-linux_x86_64/COM_Sender

RUN find /bundle/COM_Sender-linux_x86_64/lib \
    -type f -name '*.so*' \
    -exec sh -c 'patchelf --set-rpath "\$ORIGIN" "$1" 2>/dev/null || true' _ {} \;

RUN find /bundle/COM_Sender-linux_x86_64/plugins \
    -type f -name '*.so' \
    -exec sh -c 'patchelf --set-rpath "\$ORIGIN/../../lib" "$1" 2>/dev/null || true' _ {} \;

# -----------------------------------------
# EXPORT
# -----------------------------------------
FROM scratch AS export

COPY --from=build /bundle/ /
