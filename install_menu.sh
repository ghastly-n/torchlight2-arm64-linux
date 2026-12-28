#!/bin/bash
# Adds "Torchlight II (native)" to the applications menu. "install_menu.sh --remove" takes it out again.
D="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; A="${XDG_DATA_HOME:-$HOME/.local/share}"; F="$A/applications/torchlight2-native.desktop"; I="$A/icons/hicolor/256x256/apps/torchlight2-native.png"
if [ "$1" = --remove ]; then rm -f "$F" "$I"; echo "Removed from the menu. The game and your saves are untouched."; exit; fi
for g in "$TL2_GAME" "$D/game" "$D/../macos-public_beta" "$D/.."; do p="$g/Torchlight2.app/Contents/Resources/Delvers.png"; [ -n "$g" ] && [ -f "$p" ] && break; p=""; done
mkdir -p "$(dirname "$F")" "$(dirname "$I")"; [ -n "$p" ] && cp "$p" "$I"
cat > "$F" <<X
[Desktop Entry]
Type=Application
Name=Torchlight II (native)
Comment=Torchlight II running natively on ARM Linux
Exec="$D/play.sh"
Icon=torchlight2-native
Terminal=false
Categories=Game;RolePlaying;
StartupWMClass=torchlight2-native
X
chmod +x "$D/play.sh"; update-desktop-database "$A/applications" 2>/dev/null; echo "Added \"Torchlight II (native)\" to your applications menu."
