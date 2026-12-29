# Native QEMU dependencies

The Studio source is GPL-2.0-or-later; its original ArkOS components retain their
MIT notices. `vendor/qemu/COPYING` contains the GPL v2 text. The Windows dependency
lock is `deps.sha256`; `native_deps.py` pins Linux/macOS upstream packages and
their original libraries. Packaged `native.sha256` records the resulting files.

| Component | License | Corresponding source / notices |
|---|---|---|
| PICSimLab QEMU | GPL-2.0 | <https://github.com/lcgamboa/qemu/tree/picsimlab-esp32> |
| PICSimLab release provenance | GPL-2.0 | <https://github.com/lcgamboa/picsimlab/tree/v0.9.3> |
| GLib | LGPL-2.1-or-later | <https://gitlab.gnome.org/GNOME/glib> (`COPYING`) |
| GNU libintl (gettext) | LGPL-2.1-or-later | <https://www.gnu.org/software/gettext/> |
| libgcrypt | LGPL-2.1-or-later | <https://www.gnupg.org/software/libgcrypt/> |
| libgpg-error | LGPL-2.1-or-later | <https://www.gnupg.org/software/libgpg-error/> |
| PCRE2 | BSD-3-Clause | <https://github.com/PCRE2Project/pcre2> (`LICENCE.md`) |

Linux uses system-provided dependency libraries, not the macOS copies. macOS
libraries are dynamically linked and replaceable. Packaging changes only Mach-O
loader paths and applies a local ad-hoc signature, not an Apple notarization.
The upstream ARM64 binaries require **macOS 26 or newer**. UI previews are built
separately and do not load QEMU.

These links identify upstream projects, not a claim that a moving source branch
exactly reproduces the upstream release binary. Before redistributing native
QEMU builds, retain the exact corresponding upstream source and all dependency
license texts. Do not describe an unverified native build as release-tested.
