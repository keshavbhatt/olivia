#!/usr/bin/env bash
# Builds the player library (libmpv) for the packages from the pinned sources in sources.tsv.
# FFmpeg is cut down to what a music player needs and linked into libmpv statically; mpv is built
# without its video outputs, keeping the software render API the visualizer draws from.
#
#   build-libmpv.sh linux <work dir> <prefix> [<libdir>]  libmpv.so.2, installed under DESTDIR
#   build-libmpv.sh linux-deps <work dir> <prefix>        libplacebo and libass, see below
#   build-libmpv.sh ffmpeg-flags                          the FFmpeg configure options
#   build-libmpv.sh mpv-flags                             the mpv meson options
#
# linux takes libass, libplacebo, the sound servers' client libraries, GnuTLS and zlib from the
# system through pkg-config. Where the system's libplacebo or libass is older than mpv needs
# (Ubuntu 22.04, the AppImage's base), linux-deps builds both first from the pins into
# <work dir>/deps, where linux finds them with the same work dir, and installs the two shared
# libraries into <prefix>/lib under DESTDIR with their licences. harfbuzz and fribidi are linked
# into libass and hidden there, so a program's own copies of them never meet these.
# MPV_PIPEWIRE=disabled leaves out mpv's PipeWire output where the system's PipeWire is too old
# for it; its PulseAudio output plays through PipeWire as well.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
pins="$here/sources.tsv"
jobs=$(nproc 2>/dev/null || echo 2)

ffmpeg_flags() {
    # shellcheck disable=SC2054 # the commas belong to the options
    local flags=(
        --enable-static --disable-shared --enable-pic
        --disable-programs --disable-doc --disable-debug
        --disable-autodetect --disable-iconv --disable-avdevice
        --disable-everything
        --enable-gnutls --enable-zlib
        # Online music over TLS, radio over plain HTTP too, and the listener's own files. file also
        # writes what was heard (mpv's dump-cache). udp is there because FFmpeg 8's TLS code (DTLS)
        # calls into it and libmpv would not load.
        --enable-protocol=crypto,data,file,http,httpproxy,https,tcp,tls,udp
        # Every kind of file tags.cpp lists. A dff file is read by the iff demuxer.
        --enable-demuxer=aac,aiff,ape,asf,dsf,flac,iff,matroska,mov,mp3,mpc,mpc8,mpegts,ogg,tta,wav,w64,wv
        --enable-decoder=aac,aac_latm,alac,ape,flac,mp3,mp3float,mpc7,mpc8,opus,speex,tta,vorbis,wavpack
        --enable-decoder=wmalossless,wmapro,wmav1,wmav2
        --enable-decoder=dsd_lsbf,dsd_lsbf_planar,dsd_msbf,dsd_msbf_planar,dst
        --enable-decoder=adpcm_ima_wav,adpcm_ms,pcm_alaw,pcm_mulaw,pcm_u8,pcm_s8
        --enable-decoder=pcm_f32be,pcm_f32le,pcm_f64be,pcm_f64le,pcm_s16be,pcm_s16le,pcm_s24be,pcm_s24le,pcm_s32be,pcm_s32le
        --enable-parser=aac,aac_latm,flac,mpegaudio,opus,vorbis
        # What was heard is kept as it came, in Matroska.
        --enable-muxer=matroska,matroska_audio
        --enable-bsf=null
        # The loudness meter, the volume, the equalizer and its limiter, the visualizer's graph,
        # and what lavfi inserts to convert between them.
        --enable-filter=aformat,alimiter,anull,aresample,asplit,ebur128,equalizer,firequalizer,format,fps,null,overlay,pad,scale,setpts,showcqt,showwaves,volume
    )
    printf '%s\n' "${flags[@]}"
}

mpv_flags() {
    # The FFmpeg inside stays private to libmpv, so another FFmpeg in the same process (a
    # runtime's own) never takes its place.
    local flags=(
        -Dlibmpv=true -Dcplayer=false -Dgpl=false -Dtests=false -Dbuild-date=false
        -Dauto_features=disabled -Dlua=disabled -Dgl=disabled
        "-Dpipewire=${MPV_PIPEWIRE:-enabled}" -Dpulse=enabled -Dalsa=enabled -Diconv=enabled -Dzlib=enabled
        "-Dc_link_args=-Wl,-Bsymbolic,--exclude-libs,ALL"
    )
    printf '%s\n' "${flags[@]}"
}

pin() {  # pin <name> <field: version|url|hash>
    awk -F '\t' -v name="$1" -v field="$2" '
        $1 == name { print (field == "version" ? $2 : field == "url" ? $3 : $4); found = 1 }
        END { exit !found }' "$pins"
}

fetch() {  # fetch <name>: unpacks the pinned source into $work/src/<name>, checked
    local name="$1" url hash version file
    url=$(pin "$name" url)
    hash=$(pin "$name" hash)
    version=$(pin "$name" version)
    rm -rf "$work/src/$name"
    mkdir -p "$work/dl" "$work/src/$name"
    if [[ "$url" == *.git ]]; then
        git clone --quiet --depth 1 --branch "v$version" --recurse-submodules --shallow-submodules \
            "$url" "$work/src/$name"
        [ "$(git -C "$work/src/$name" rev-parse HEAD)" = "$hash" ] ||
            { echo "$name v$version is not commit $hash" >&2; exit 1; }
    else
        file="$work/dl/${url##*/}"
        [ -f "$file" ] || curl -fsSL --retry 3 --retry-delay 5 -o "$file" "$url"
        echo "$hash  $file" | sha256sum -c --quiet - ||
            { echo "$name: $file does not match its pinned SHA-256" >&2; rm -f "$file"; exit 1; }
        tar -xf "$file" -C "$work/src/$name" --strip-components=1
    fi
}

# FFmpeg goes into $deps whatever DESTDIR says: the snap sets it for libmpv's own install.
build_ffmpeg() {
    fetch ffmpeg
    mkdir -p "$work/build/ffmpeg"
    local flags
    mapfile -t flags < <(ffmpeg_flags)
    (cd "$work/build/ffmpeg" &&
        "$work/src/ffmpeg/configure" --prefix="$deps" "${flags[@]}" &&
        make -j"$jobs" && make install DESTDIR=)
}

licences() {  # licences <dest>: the licence texts of what libmpv carries
    install -Dm644 "$work/src/mpv/LICENSE.LGPL" "$1/mpv/LICENSE.LGPL"
    install -Dm644 "$work/src/ffmpeg/COPYING.LGPLv2.1" "$1/ffmpeg/COPYING.LGPLv2.1"
}

build_linux() {
    local prefix="$1" libdir="${2:-lib}"
    deps="$work/deps"
    build_ffmpeg
    fetch mpv
    local flags
    mapfile -t flags < <(mpv_flags)
    PKG_CONFIG_PATH="$deps/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}" \
        meson setup "$work/build/mpv" "$work/src/mpv" --prefix="$prefix" --libdir="$libdir" \
        --buildtype=release "${flags[@]}"
    meson compile -C "$work/build/mpv" -j "$jobs"
    meson install -C "$work/build/mpv" --quiet

    local lib="${DESTDIR:-}$prefix/$libdir/libmpv.so.2"
    if objdump -p "$lib" | grep -E 'NEEDED +lib(av|sw)'; then
        echo "libmpv links a shared FFmpeg" >&2; exit 1
    fi
    if nm -D --defined-only "$lib" | grep -qE ' (av|avcodec|avformat|avfilter|swr|sws)_'; then
        echo "libmpv exports FFmpeg's functions" >&2; exit 1
    fi
    LD_LIBRARY_PATH="$deps/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
        python3 -I -c 'import ctypes, sys; v = ctypes.CDLL(sys.argv[1]).mpv_client_api_version(); print("libmpv client API", v >> 16, ".", v & 0xffff); sys.exit(v >> 16 != 2)' "$lib"
    licences "${DESTDIR:-}$prefix/share/licenses"
}

native_build() {  # native_build <name> <prefix> <options...>: builds and installs into <prefix>
    local name="$1" into="$2"; shift 2
    meson setup "$work/build/$name" "$work/src/$name" --prefix="$into" --libdir=lib \
        --buildtype=release "$@"
    meson compile -C "$work/build/$name" -j "$jobs"
    DESTDIR="" meson install -C "$work/build/$name" --quiet
}

build_linux_deps() {
    local prefix="$1" text="$work/text"
    deps="$work/deps"
    local dest="${DESTDIR:-}$prefix"
    fetch libplacebo
    native_build libplacebo "$deps" -Ddefault_library=shared -Dvulkan=disabled -Dopengl=disabled \
        -Dd3d11=disabled -Dglslang=disabled -Dshaderc=disabled -Dlcms=disabled -Ddovi=disabled \
        -Dlibdovi=disabled -Dunwind=disabled -Dxxhash=disabled -Ddemos=false -Dtests=false
    fetch fribidi
    native_build fribidi "$text" -Ddefault_library=static -Ddocs=false -Dbin=false -Dtests=false
    fetch harfbuzz
    native_build harfbuzz "$text" -Ddefault_library=static -Dauto_features=disabled -Dtests=disabled \
        -Ddocs=disabled -Dutilities=disabled
    fetch libass
    PKG_CONFIG_PATH="$text/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}" \
        native_build libass "$deps" -Ddefault_library=shared -Dauto_features=disabled -Dfontconfig=enabled \
        -Dasm=enabled -Dc_link_args="-Wl,-Bsymbolic,--exclude-libs,ALL"
    # libass.pc names harfbuzz and fribidi as private requirements; mpv's configure looks for them.
    mkdir -p "$deps/lib/pkgconfig"
    cp "$text"/lib/pkgconfig/*.pc "$deps/lib/pkgconfig/"

    mkdir -p "$dest/lib"
    cp -P "$deps"/lib/libplacebo.so.* "$deps"/lib/libass.so.* "$dest/lib/"
    local name
    for name in fribidi harfbuzz libass libplacebo; do
        find "$work/src/$name" -maxdepth 1 \( -iname 'COPYING*' -o -iname 'LICENSE*' \) \
            -type f -exec install -Dm644 -t "$dest/share/licenses/$name" {} +
    done
}

case "${1:-}" in
    ffmpeg-flags) ffmpeg_flags ;;
    mpv-flags) mpv_flags ;;
    linux)
        work=$(mkdir -p "${2:?work dir}" && cd "$2" && pwd)
        build_linux "${3:?prefix}" "${4:-lib}" ;;
    linux-deps)
        work=$(mkdir -p "${2:?work dir}" && cd "$2" && pwd)
        build_linux_deps "${3:?prefix}" ;;
    *) sed -n '2,19p' "$0" >&2; exit 2 ;;
esac
