#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REL_DIR="$ROOT_DIR/Releases_macOS"
VST3_DIR="$REL_DIR/VST3"
AU_DIR="$REL_DIR/AU"
APP_DIR="$REL_DIR/Standalone"

mkdir -p "$VST3_DIR" "$AU_DIR" "$APP_DIR"

JOBS="$(sysctl -n hw.ncpu 2>/dev/null || echo 8)"
ARCHS="${ROCKFIX_OSX_ARCHITECTURES:-arm64;x86_64}"
DEPLOY_TARGET="${ROCKFIX_OSX_DEPLOYMENT_TARGET:-10.15}"

# Optional pre-cloned JUCE directory to avoid re-fetching per plugin
JUCE_CACHE_DIR="${ROCKFIX_JUCE_DIR:-$ROOT_DIR/.juce_cache}"
if [[ ! -f "$JUCE_CACHE_DIR/CMakeLists.txt" ]]; then
    if [[ -f "$ROOT_DIR/JUCE/CMakeLists.txt" ]]; then
        JUCE_CACHE_DIR="$ROOT_DIR/JUCE"
    elif [[ -f "$HOME/JUCE/CMakeLists.txt" ]]; then
        JUCE_CACHE_DIR="$HOME/JUCE"
    else
        echo "=== Cloning JUCE 8.0.4 into $JUCE_CACHE_DIR ==="
        git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git "$JUCE_CACHE_DIR"
    fi
fi

PLUGINS=(
    "DrumFIX:RockFIX Drum"
    "GuitarFIX:RockFIX Guitar"
    "VocalFIX:RockFIX Vocal"
    "OthersFIX:RockFIX Others"
    "MasterFIX:RockFIX Master"
)

for entry in "${PLUGINS[@]}"; do
    DIR_NAME="${entry%%:*}"
    BUNDLE_NAME="${entry#*:}"
    PROJ_DIR="$ROOT_DIR/$DIR_NAME"
    BUILD_DIR="$PROJ_DIR/build_macos"
    ART_DIR="$BUILD_DIR/${DIR_NAME}_artefacts/Release"

    echo "=== Configuring & Building $DIR_NAME ($ARCHS) ==="
    cmake -S "$PROJ_DIR" -B "$BUILD_DIR" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES="$ARCHS" \
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$DEPLOY_TARGET" \
        -DROCKFIX_JUCE_DIR="$JUCE_CACHE_DIR"

    cmake --build "$BUILD_DIR" --config Release -j "$JOBS"

    # Copy & ad-hoc sign VST3, AU (.component), Standalone (.app)
    if [[ -d "$ART_DIR/VST3/${BUNDLE_NAME}.vst3" ]]; then
        rm -rf "$VST3_DIR/${BUNDLE_NAME}.vst3"
        cp -R "$ART_DIR/VST3/${BUNDLE_NAME}.vst3" "$VST3_DIR/"
        codesign --force --deep --sign - "$VST3_DIR/${BUNDLE_NAME}.vst3"
    else
        echo "ERROR: Missing VST3 for $DIR_NAME at $ART_DIR/VST3/${BUNDLE_NAME}.vst3" >&2
        exit 1
    fi

    if [[ -d "$ART_DIR/AU/${BUNDLE_NAME}.component" ]]; then
        rm -rf "$AU_DIR/${BUNDLE_NAME}.component"
        cp -R "$ART_DIR/AU/${BUNDLE_NAME}.component" "$AU_DIR/"
        codesign --force --deep --sign - "$AU_DIR/${BUNDLE_NAME}.component"
    else
        echo "ERROR: Missing AU for $DIR_NAME at $ART_DIR/AU/${BUNDLE_NAME}.component" >&2
        exit 1
    fi

    if [[ -d "$ART_DIR/Standalone/${BUNDLE_NAME}.app" ]]; then
        rm -rf "$APP_DIR/${BUNDLE_NAME}.app"
        cp -R "$ART_DIR/Standalone/${BUNDLE_NAME}.app" "$APP_DIR/"
        codesign --force --deep --sign - "$APP_DIR/${BUNDLE_NAME}.app"
    fi
done

# Create double-clickable macOS installer command script inside Releases_macOS
cat > "$REL_DIR/Install_RockFIX_macOS.command" <<'INSTALL_EOF'
#!/usr/bin/env bash
set -euo pipefail
SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

USER_VST3="$HOME/Library/Audio/Plug-Ins/VST3"
USER_AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$USER_VST3" "$USER_AU"

echo "Installing RockFIX VST3 plugins to $USER_VST3 ..."
for bundle in "$SRC_DIR/VST3/"*.vst3; do
    name="$(basename "$bundle")"
    rm -rf "$USER_VST3/$name"
    cp -R "$bundle" "$USER_VST3/$name"
    xattr -cr "$USER_VST3/$name" 2>/dev/null || true
    codesign --force --deep --sign - "$USER_VST3/$name" 2>/dev/null || true
    echo "  + $name"
done

echo "Installing RockFIX AU (.component) plugins to $USER_AU ..."
for bundle in "$SRC_DIR/AU/"*.component; do
    name="$(basename "$bundle")"
    rm -rf "$USER_AU/$name"
    cp -R "$bundle" "$USER_AU/$name"
    xattr -cr "$USER_AU/$name" 2>/dev/null || true
    codesign --force --deep --sign - "$USER_AU/$name" 2>/dev/null || true
    echo "  + $name"
done

killall -9 AudioComponentRegistrar 2>/dev/null || true
echo ""
echo "RockFIX installation complete! Rescan plugins in your DAW."
read -r -p "Press Enter to close..."
INSTALL_EOF
chmod +x "$REL_DIR/Install_RockFIX_macOS.command"

# Verify universal architectures
echo "=== Verifying built binaries ==="
for entry in "${PLUGINS[@]}"; do
    BUNDLE_NAME="${entry#*:}"
    BIN_PATH="$VST3_DIR/${BUNDLE_NAME}.vst3/Contents/MacOS/${BUNDLE_NAME}"
    if [[ -f "$BIN_PATH" ]]; then
        file "$BIN_PATH"
    fi
done

# Package ZIP and DMG
rm -f "$REL_DIR/RockFIX_macOS_Universal.zip" "$REL_DIR/RockFIX_macOS_Universal.dmg"
(
    cd "$REL_DIR"
    zip -r -y "RockFIX_macOS_Universal.zip" VST3 AU Standalone Install_RockFIX_macOS.command >/dev/null
)

if command -v hdiutil >/dev/null 2>&1; then
    STAGE_DIR="$REL_DIR/.dmg_stage"
    rm -rf "$STAGE_DIR"
    mkdir -p "$STAGE_DIR"
    cp -R "$VST3_DIR" "$STAGE_DIR/VST3"
    cp -R "$AU_DIR" "$STAGE_DIR/AU"
    cp -R "$APP_DIR" "$STAGE_DIR/Standalone"
    cp "$REL_DIR/Install_RockFIX_macOS.command" "$STAGE_DIR/"
    hdiutil create -volname "RockFIX macOS" -srcfolder "$STAGE_DIR" -ov -format UDZO "$REL_DIR/RockFIX_macOS_Universal.dmg" >/dev/null
    rm -rf "$STAGE_DIR"
fi

echo "=== ALL DONE! Output in $REL_DIR ==="
