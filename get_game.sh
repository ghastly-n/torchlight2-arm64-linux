#!/bin/bash
# Downloads the Mac beta of Torchlight II that this project is made for (1.27.0.1, 1.9 GB), from your own Steam account.
# DepotDownloader shows a QR code: scan it with the Steam app on your phone. Nothing is saved about your account.
set -e; cd "$(dirname "$0")"; case $(uname -m) in aarch64) a=arm64;; *) a=x64;; esac
[ -x dd/DepotDownloader ] || { curl -fLO https://github.com/SteamRE/DepotDownloader/releases/download/DepotDownloader_3.4.0/DepotDownloader-linux-$a.zip; unzip -qo DepotDownloader-linux-$a.zip -d dd; chmod +x dd/DepotDownloader; rm DepotDownloader-linux-$a.zip; }
dd/DepotDownloader -app 200710 -depot 200714 -manifest 3139918246337634520 -branch public_beta -os macos -qr -dir game
