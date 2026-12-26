FROM gentoo/portage:latest AS portage

FROM gentoo/stage3:desktop

# Qt, LLVM, GCC and Rust come from the binhost or not at all, so that a binhost lagging behind a version bump fails the
# build, which keeps the previous image, rather than compiling them.
# qtwebengine needs zlib[minizip] or minizip-ng[compat], and the binhost has no build of the latter. The stage3's
# zlib lacks minizip, and portage would upgrade a zlib to satisfy that but never reinstalls the same version with other
# USE, so zlib[minizip] is asked for next to qtwebengine.
# The packages the binhost lacks are small: qxmpp, libtorrent-rasterbar, tox, libotr, djvu, liblastfm, qwt, chromaprint
# and mold.
# The tree is mounted rather than copied, so that it stays out of the image.
RUN --mount=type=bind,from=portage,source=/var/db/repos/gentoo,target=/var/db/repos/gentoo \
    getuto && \
    printf '%s\n' 'app-text/poppler qt6' 'dev-qt/qtwebengine bindist' 'sys-libs/zlib minizip' \
        > /etc/portage/package.use/leechcraft && \
    export MAKEOPTS="-j$(nproc)" \
        EMERGE_DEFAULT_OPTS="--getbinpkg --usepkg --binpkg-respect-use=y --noreplace --jobs=8 --load-average=$(nproc)" && \
    set -- \
        dev-qt/qtwebengine 'sys-libs/zlib[minizip]' \
        dev-build/cmake dev-build/ninja dev-util/ccache sys-devel/mold dev-vcs/git \
        dev-qt/qtbase \
        dev-qt/qttools \
        dev-qt/qtsvg \
        dev-qt/qtdeclarative \
        dev-qt/qtscxml \
        dev-qt/qtnetworkauth \
        dev-libs/boost \
        x11-libs/libX11 \
        x11-libs/libxkbfile \
        x11-libs/libXcomposite \
        x11-libs/libXrender \
        x11-libs/libXdamage \
        x11-libs/libxcb \
        x11-libs/xcb-util-renderutil \
        x11-libs/libXScrnSaver \
        net-libs/libtorrent-rasterbar \
        dev-libs/libmaxminddb \
        net-libs/qxmpp \
        net-libs/libotr \
        net-libs/tox \
        app-text/hunspell \
        media-libs/taglib \
        media-libs/gstreamer \
        media-libs/chromaprint \
        media-video/ffmpeg \
        media-libs/libmtp \
        'app-text/poppler[qt6]' \
        app-text/djvu \
        dev-libs/quazip \
        app-text/htmltidy \
        media-gfx/qrencode \
        sys-apps/lm-sensors \
        virtual/libudev \
        dev-libs/libnl \
        media-libs/liblastfm \
        x11-libs/qscintilla \
        x11-libs/qtermwidget \
        x11-libs/qwt && \
    emerge --pretend "$@" | tee /tmp/plan && \
    { ! grep -E '^\[ebuild[^]]*] (dev-qt/|llvm-core/(llvm|clang)-[0-9]|sys-devel/gcc-[0-9]|dev-lang/rust-[0-9])' /tmp/plan \
        || { echo 'the binhost has no build of these with this USE' >&2; exit 1; }; } && \
    rm /tmp/plan && \
    emerge "$@" \
    && rm -rf /var/cache/binpkgs/* /var/cache/distfiles/*
