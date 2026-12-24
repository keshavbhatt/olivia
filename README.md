# Olivia

A music player for the desktop. Play one song and songs like it follow, in a window that takes
its colours from the cover.

Olivia 2 is being written from scratch in Qt 6 on this branch and is not ready to use. Olivia 1 is
in the history of the `master` branch.

## Build

On a Linux computer with snapd:

```
sudo snap install kde-qt6-core24-sdk kf6-core24
sudo snap install cmake --classic
scripts/dev-build.sh --tests
scripts/dev-run.sh -- --profile scratch
```

## Licence

GPL-3.0-or-later. Third-party parts are listed in `THIRD_PARTY.md`.
