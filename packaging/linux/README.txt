FRACTURE (Linux x86-64, VST3), by Shortwav Labs

Install for your user (~/.vst3):        ./install.sh
Install for all users (/usr/lib/vst3):  sudo ./install.sh --system
Then rescan plug-ins in your host. Running install.sh again replaces the plug-in (an upgrade);
your presets (~/.config/Shortwav Labs/FRACTURE/Presets) are not touched.
Uninstall: delete ~/.vst3/FRACTURE.vst3 (or /usr/lib/vst3/FRACTURE.vst3).

Requirements: x86-64, glibc 2.35 or newer (Ubuntu 22.04 and later, or equivalent), and for the
editor WebKitGTK 4.1 (Debian/Ubuntu: sudo apt install libwebkit2gtk-4.1-0) with working OpenGL
for its 3D view. Audio processing works without WebKitGTK.

Check the download: sha256sum -c SHA256SUMS.txt (from the release page).
Licence: LICENSE. Third-party components: THIRD-PARTY-NOTICES.txt.
Source code: https://github.com/shortwavlabs/fracture
