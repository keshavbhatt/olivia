# Third-party software

What Olivia is built with or carries, and under which licence. The program itself is
GPL-3.0-or-later.

| Component | Licence | Where | Used for |
|---|---|---|---|
| Qt 6.11 (Core, Gui, Network, D-Bus, Sql with its SQLite driver, Svg, Test, Widgets) | LGPL-3.0-only | the system, or the KDE runtime of the packages | the program |
| ktechpit-style | MIT | `libs/ktechpit-style` (git subtree) | the look and the shared sheets |
| Lucide icons, in ktechpit-style and the app | ISC | `libs/ktechpit-style/resources/icons`, `src/ui/resources/glyphs` | interface icons |
| KtechpitApps | MIT | `libs/ktechpit-apps` (git subtree) | "More apps from Ktechpit" |
| libmpv 2 (client API 2.5) | GPL-2.0-or-later, or LGPL-2.1-or-later when built without its GPL parts | opened while the app runs: the system's, or the one in the package | playing |
| FFmpeg 8.1, in the libmpv of the packages | LGPL-2.1-or-later | `packaging/player` builds it | reading and changing the sound |
| libass and libplacebo, beside that libmpv | ISC; LGPL-2.1-or-later | the packages | libmpv needs them |
| Deno 2.7 | MIT | the packages | the script runtime yt-dlp needs |
| mpv headers `client.h` and `render.h` 0.41.0 | ISC | `libs/mpv/include` | calling libmpv, the visualizer |
| TagLib 2.3.2 | LGPL-2.1-only or MPL-1.1 | `libs/taglib`, built into the program | reading the names and covers in music files |
| utfcpp 4.2.0, in TagLib | BSL-1.0 | `libs/taglib/3rdparty/utfcpp` | text in those files |
| yt-dlp | Unlicense; its published builds carry parts under other licences, GPL-3.0-or-later among them | fetched on the first start, checked by its SHA-256, kept in the app's data folder | finding where a song can be heard |

Services Olivia asks on the listener's behalf, each from the listener's own computer:

| Service | Terms | Used for |
|---|---|---|
| YouTube Music | no published interface; it can change at any time | songs, albums, artists, playlists, what is like a song |
| LRCLIB | free, no key | lyrics |
| SponsorBlock | data under CC BY-NC-SA 4.0 | which parts of a video are not music |
| The radio stations of `src/services/radio/stations.cpp` | their own public streams | live radio |

To use another libmpv, name its file in the environment variable `OLIVIA_LIBMPV`.

Licence texts are in `LICENSES/`; `REUSE.toml` maps every file to its licence.
