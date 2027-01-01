
## Install or update

### Linux: Snap Store

[![Get it from the Snap Store](https://snapcraft.io/static/images/badges/en/snap-store-black.svg)](https://snapcraft.io/olivia)

```sh
sudo snap install olivia      # install
sudo snap refresh olivia      # update now (snaps also update by themselves)
```

### Linux: Flathub

[![Get it on Flathub](https://flathub.org/api/badge?svg&locale=en)](https://flathub.org/apps/com.ktechpit.olivia)

```sh
flatpak install flathub com.ktechpit.olivia      # install
flatpak update com.ktechpit.olivia               # update
```

Flathub publishes a new version a little later than the Snap Store.

### Linux: AppImage

Download `olivia-${VERSION}-x86_64.AppImage` below, then:

```sh
chmod +x olivia-${VERSION}-x86_64.AppImage
./olivia-${VERSION}-x86_64.AppImage
```

It needs nothing installed and runs on x86_64 distributions from 2022 on. To update, download the
file of the new release and delete the old one; your settings and music stay.
`sha256sum -c olivia-${VERSION}-x86_64.AppImage.sha256` checks the download.
