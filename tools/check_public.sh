#!/bin/bash
# Makes sure nothing that comes from the game or from Valve is about to be published. Looks at every tracked file and the history.
cd "$(dirname "$0")/.." || exit 1; bad=0; say() { echo "NOT OK: $1"; bad=1; }
names='(^|/)(game|build|dd|shots|my games)/|\.app/|\.(dylib|so|pak|man|svb|svt|bik|mp4|ogg|dds|mesh|layout|glsl|material|bmp|png|icns|ppm|zip|tgz|gz|o|a)$|(^|/)(Torchlight2|ModLauncher|tl2)$|settings.*\.txt$|log.*\.txt$'
while read -r f; do say "in the repository: $f"; done < <(git ls-files | grep -iE "$names")
while read -r f; do say "in the history: $f"; done < <(git log --all --name-only --format= 2>/dev/null | sort -u | grep -iE "$names")
while read -r size f; do [ "$size" -gt 100000 ] && say "unusually large ($size bytes): $f"; done < <(git ls-files -z | xargs -0 stat -c '%s %n')
while read -r f; do [ -s "$f" ] && say "a program or image, not text: $f"; done < <(git ls-files -z | xargs -0 grep -LI . 2>/dev/null)
while read -r f; do say "a Steam account number: $f"; done < <(git grep -lE '7656119[0-9]{10}')
while read -r f; do say "a personal folder: $f"; done < <(git grep -lE '/home/[a-z]' -- ':!tools/check_public.sh')
[ $bad = 0 ] && echo "OK: $(git ls-files | wc -l) files, nothing from the game found."; exit $bad
