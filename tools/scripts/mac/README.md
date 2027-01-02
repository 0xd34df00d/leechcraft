# macOS scripts

- `bundle.sh <build-dir> [install-prefix]` makes a self-contained `leechcraft.app` out of a finished build, in `<build-dir>/bundle` by default.
- `dmg.sh <app> [image]` packs that app into a disk image, `leechcraft.dmg` next to it by default.
- `devrun.sh <build-dir> [install-prefix [leechcraft-args...]]` builds, installs to `<build-dir>/devrun` by default, and runs LeechCraft with Homebrew's libraries.
- `appicon.sh <output.icns>` renders the app icon; `bundle.sh` and `devrun.sh` call it.
- `machofix.py <app> <homebrew-prefix>` adds the libraries and QML modules the app needs; `bundle.sh` calls it.

Packages that Homebrew itself lacks are in [our tap](https://github.com/0xd34df00d/homebrew-leechcraft).
