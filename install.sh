#!/bin/bash
# Installs the newest PRISM Audio Unit for the current user.
# Run in Terminal:  curl -fsSL https://raw.githubusercontent.com/enemy-alias/prism/main/install.sh | bash
set -e
COMP="$HOME/Library/Audio/Plug-Ins/Components"; TMP="$(mktemp -d)"; mkdir -p "$COMP"
echo "Downloading PRISM..."
curl -fsSL "https://github.com/enemy-alias/prism/releases/latest/download/PRISM-AU.zip" -o "$TMP/au.zip"
ditto -x -k "$TMP/au.zip" "$TMP/au"
rm -rf "$COMP/PRISM.component"
ditto "$TMP/au/PRISM.component" "$COMP/PRISM.component"
xattr -dr com.apple.quarantine "$COMP/PRISM.component" 2>/dev/null || true
rm -rf "$TMP"
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Checking the plug-in..."
if auval -v aumu Prsm Intm > /tmp/prism-auval.txt 2>&1; then
  echo "PRISM $(defaults read "$COMP/PRISM.component/Contents/Info" CFBundleShortVersionString) is installed and validated. Restart Logic, then choose Instrument > AU Instruments > inter_mission > PRISM."
else
  echo "Installed, but validation failed. Last lines of the report:"; tail -12 /tmp/prism-auval.txt; exit 1
fi
