#!/bin/bash
# Adds "Torchlight II" to the applications menu, with the game's own icon. "install_menu.sh --remove" takes it out again.
D="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; A="${XDG_DATA_HOME:-$HOME/.local/share}"; F="$A/applications/torchlight2-native.desktop"; H="$A/icons/hicolor"
if [ "$1" = --remove ]; then rm -f "$F" "$H"/*/apps/torchlight2-native.png; echo "Removed from the menu. The game and your saves are untouched."; exit; fi
for g in "$TL2_GAME" "$D/game" "$D/../macos-public_beta" "$D/.."; do p="$g/Torchlight2.app/Contents/Resources/Delvers.icns"; [ -n "$g" ] && [ -f "$p" ] && break; p=""; done
mkdir -p "$(dirname "$F")"; icon=applications-games
if [ -n "$p" ]; then rm -f "$H"/*/apps/torchlight2-native.png
  best=$(python3 - "$p" "$H" <<'P'
# an .icns file is a list of pictures; the larger ones are ordinary PNGs
import os,struct,sys
d=open(sys.argv[1],'rb').read(); i=8; best=(0,'')
while i+8<=len(d):
    n=struct.unpack('>I',d[i+4:i+8])[0]
    if n<8: break
    b=d[i+8:i+n]; i+=n
    if b[:8]==b'\x89PNG\r\n\x1a\n':
        w=struct.unpack('>I',b[16:20])[0]; o=f'{sys.argv[2]}/{w}x{w}/apps'; os.makedirs(o,exist_ok=True); o+='/torchlight2-native.png'; open(o,'wb').write(b)
        if w<=512 and w>best[0]: best=(w,o)
print(best[1])
P
); [ -n "$best" ] && icon="$best"; fi
cat > "$F" <<X
[Desktop Entry]
Type=Application
Name=Torchlight II
Comment=Torchlight II, native on ARM Linux
Exec="$D/play.sh"
Icon=$icon
Terminal=false
Categories=Game;RolePlaying;
StartupWMClass=torchlight2-native
X
chmod +x "$D/play.sh"; touch "$H" 2>/dev/null; gtk-update-icon-cache -q -t -f "$H" 2>/dev/null; update-desktop-database "$A/applications" 2>/dev/null; echo "Added \"Torchlight II\" to your applications menu."
