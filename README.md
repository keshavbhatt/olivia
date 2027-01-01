<p align="center"><img src="dist/screenshots/banner.png" alt="Olivia, a music player for the Linux desktop"></p>

# Olivia: music player for Linux, online and offline

Olivia is a free music player for the Linux desktop: online music, your own music files, lyrics
and a visualizer in one window that takes its colours from the album cover. Play one song, and
songs like it follow.

<p align="center">
  <a href="https://snapcraft.io/olivia"><img src="dist/screenshots/badges/snap-store.png" alt="Get it from the Snap Store" height="56"></a>
  <a href="https://flathub.org/apps/com.ktechpit.olivia"><img src="dist/screenshots/badges/flathub.png" alt="Get it on Flathub" height="56"></a>
  <a href="https://github.com/keshavbhatt/olivia/releases/latest"><img src="dist/screenshots/badges/appimage.png" alt="Download as an AppImage" height="56"></a>
</p>

<!-- screenshots:lead:begin -->
![Play one song, Olivia goes on](dist/screenshots/store/02-home.png)

<p align="center">Home: mixes made for you, songs that go with what you played and new albums, in the colours of the album cover.</p>
<!-- screenshots:lead:end -->

## Install on Linux

On any Linux distribution with [snap](https://snapcraft.io/docs/installing-snapd):

```sh
sudo snap install olivia      # install
sudo snap refresh olivia      # update now (snaps also update by themselves)
```

Start it from the applications menu, or run `olivia`.

To play music from a USB stick or another drive (under `/media`, `/run/media` or `/mnt`), allow it
once:

```sh
sudo snap connect olivia:removable-media
```

To try the newest build before it is released, and to go back:

```sh
sudo snap install olivia --edge       # not installed yet
sudo snap refresh olivia --edge       # already installed
sudo snap refresh olivia --stable     # back to the released version
```

### Flathub

```sh
flatpak install flathub com.ktechpit.olivia      # install
flatpak update com.ktechpit.olivia               # update
```

### AppImage

For a distribution without snap or Flatpak, download `olivia-<version>-x86_64.AppImage` from the
[latest release](https://github.com/keshavbhatt/olivia/releases/latest), then:

```sh
chmod +x olivia-*-x86_64.AppImage
./olivia-*-x86_64.AppImage
```

It needs nothing installed and runs on distributions from 2022 on (x86_64). It does not update
itself: download the new file when a release appears.

## Features

- **The music goes on:** play one song and songs like it follow, songs you know, songs that are
  new to you, or a mix. They stand in the queue before they play; a song or an artist you turn
  away is not picked again.
- **Online music:** search for songs, albums, artists and playlists, the top songs of 68
  countries, new albums, moods and genres.
- **Your own files:** MP3, FLAC, Ogg, Opus, M4A and WAV, by song, album, artist or folder.
  Your folders are watched for new files.
- **Offline music:** keep a song, an album, a playlist or all your liked songs, and hear them in
  Olivia without the internet.
- **Lyrics** that follow the song line by line; click a line to hear it from there.
- **Music visualizer** drawn from the sound itself, as mirror, bars or wave, also full screen.
- **Small player** that stays over your other windows, with every control, the visualizer, the
  lyrics and what comes next.
- **Playlists** in folders, with pictures of your own; import them from a link or a CSV file.
- **Sound:** a 10 band equalizer, the same loudness for every song, songs without a gap or
  fading into each other, and a sleep timer.
- **Recap:** how long you listened and to what, counted on your computer only.
- **On your desktop:** media keys and the desktop's sound menu, song messages, the tray, dark,
  light and black themes, and a command line.

<!-- screenshots:begin -->
| | |
|---|---|
| ![Lyrics that follow the song](dist/screenshots/store/01-now-playing.png)<br>Now playing: the album cover, synced lyrics that follow the song line by line, and the Mirror music visualizer. | ![A small player that does it all](dist/screenshots/store/04-small-player.png)<br>The small player with a visualizer, the line being sung, or the songs that come next; it can stay on top of other windows. |
| ![Find any song, artist or album](dist/screenshots/store/03-search.png)<br>Search for songs, albums, artists and playlists online, and in the music files on your computer. | ![Music for every mood](dist/screenshots/store/08-moods.png)<br>Browse music by mood and genre, the top songs of a country, new albums and live radio. |
| ![Whole albums, online or kept offline](dist/screenshots/store/05-album.png)<br>An album with its songs: play it, shuffle it, like it, or keep it offline to listen without the internet. | ![Playlists your way](dist/screenshots/store/06-playlists.png)<br>Your playlists with covers made from their songs: pin them, sort them into folders, or import playlists. |
| ![A visualizer for the whole screen](dist/screenshots/store/07-full-screen.png)<br>The music visualizer full screen, here the Mirror look: Mirror, Bars and Wave move with the music. | ![Your month in music](dist/screenshots/store/09-recap.png)<br>Recap: how long you listened, on which days, and your top songs of the month or the year. |
| ![Light, dark or black](dist/screenshots/store/10-light.png)<br>Liked songs in the light theme; light, dark and black all take their colours from the album cover. | |
<!-- screenshots:end -->

## Help

- [Changes](CHANGELOG.md)
- Found a bug or miss something? [Open an issue](https://github.com/keshavbhatt/olivia/issues).

## Building

Olivia is a Qt 6.11 Widgets app in C++20, built with CMake and Ninja. It plays through libmpv,
which it loads while it runs: without it everything but playing works.

On any Linux with snapd, against the KDE Qt SDK and runtime snaps:

```sh
sudo snap install kde-qt6-core24-sdk kf6-core24
sudo snap install cmake --classic
scripts/dev-build.sh --tests      # build into build/app and run the tests
scripts/dev-run.sh -- --profile scratch
```

Use `--profile <name>` for every test run, so your own settings are never touched.

## Licence

Olivia is free software under the GNU General Public License, version 3 or later
(`GPL-3.0-or-later`); see [LICENSE](LICENSE) and [LICENSING.md](LICENSING.md). The parts from
elsewhere and their licences are listed in `THIRD_PARTY.md`, and `REUSE.toml` maps every file to
its licence.
