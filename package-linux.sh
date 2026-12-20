#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $(uname -sm) == 'Linux x86_64' ]] || { echo "Requires Linux x86-64"; exit 1; }
build=${BUILD_DIR:-build-preview}
cmake -S qtquick -B "$build" -DCMAKE_BUILD_TYPE=Release -DFDSEDIT_BUILD_GUI=ON -DFDSEDIT_BUILD_TESTS=ON
cmake --build "$build" --parallel 4
(cd "$build" && ctest --output-on-failure)
name=QFDSedit-0.16-preview-linux-x86_64
stage=$(mktemp -d "$build/package.XXXXXX")
mkdir "$stage/$name"
dest="$stage/$name"
install -m755 "$build/appFDSEdit" "$dest/QFDSedit"
cp qtquick/materials.fds qtquick/diagnostics.fds qtquick/example_hrr.csv qtquick/room.fds qtquick/levels.fds README.md "$dest/"
cat > "$dest/demo.sh" <<'RUN'
#!/bin/sh
dir=$(dirname "$0")
exec "$dir/QFDSedit" "$dir/levels.fds"
RUN
cat > "$dest/software.sh" <<'RUN'
#!/bin/sh
dir=$(dirname "$0")
export QT_QUICK_BACKEND=software
exec "$dir/QFDSedit" "${1:-$dir/levels.fds}"
RUN
chmod +x "$dest/"*.sh
tar -C "$stage" -czf "$build/$name.tar.gz" "$name"
echo "$build/$name.tar.gz"
