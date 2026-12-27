#!/usr/bin/env bash
set -euo pipefail
cd "$1"
action=$2
port=${3:-/dev/ttyACM0}
if [[ $action == set-target ]]; then
  target=$port
elif [[ -f .car-target ]]; then
  target=$(<.car-target)
else
  echo "Run Select target first." >&2
  exit 2
fi
case "$target" in
  esp32s3|esp32c6) ;;
  *) echo "Expected esp32s3 or esp32c6" >&2; exit 2 ;;
esac
build_directory=build-$target
idf_python=
idf_py=
# Give the tool directory in $1 priority over system installations.
# Update the caller's PATH only when the directory exists so a missing
# optional tool leaves existing command lookup intact.
prepend_path() {
  # Check the path before adding it to avoid unusable search entries.
  if [ -d "$1" ]; then
    PATH="$1:$PATH"
  fi
}

# Find a versioned ESP-IDF installation with a matching Python environment.
# Set idf_python, idf_py and exported tool paths for the first usable pair
# so builds use the interpreter installed for that release. Return zero
# on success or one to let the caller try an export script instead.
configure_versioned_esp_idf() {
  local idf_directory
  local version_directory
  local tools_path
  local candidate

  # Require both the build script and its interpreter before changing PATH.
  for idf_directory in "$HOME"/.espressif/v*/esp-idf "$HOME"/esp/esp-idf; do
    if [ ! -f "$idf_directory/tools/idf.py" ]; then
      continue
    fi

    tools_path=${IDF_TOOLS_PATH:-"$HOME/.espressif/tools"}
    version_directory=$(basename "$(dirname "$idf_directory")")
    idf_python="$tools_path/python/$version_directory/venv/bin/python3"

    if [ ! -x "$idf_python" ]; then
      continue
    fi

    # Export the matched installation so child build tools share its settings.
    export IDF_PATH="$idf_directory"
    export IDF_TOOLS_PATH="$tools_path"
    export IDF_PYTHON_ENV_PATH="$tools_path/python/$version_directory/venv"
    export ESP_IDF_VERSION="${version_directory#v}"

    # Include both chip toolchains so the selected target can find its compiler.
    for candidate in \
      "$tools_path"/xtensa-esp-elf/*/xtensa-esp-elf/bin \
      "$tools_path"/riscv32-esp-elf/*/riscv32-esp-elf/bin \
      "$tools_path"/cmake/*/bin \
      "$tools_path"/ninja/* \
      "$tools_path"/esp-clang/*/esp-clang/bin
    do
      prepend_path "$candidate"
    done

    # Save the exact script path so run_idf can bypass unrelated PATH entries.
    idf_py="$idf_directory/tools/idf.py"
    export PATH
    return 0
  done

  return 1
}

# Prepare the build environment in the current shell. Reuse an active
# installation or locate one through the versioned layout and export
# scripts. Return when configured or exit with status 127 if none exists
# so callers never start a build with a missing tool.
find_esp_idf() {
  # Respect an active ESP-IDF terminal to preserve its selected version.
  if command -v idf.py >/dev/null 2>&1; then
    return
  fi

  # Prefer the versioned installation layout used by ESP-IDF v6. This avoids
  # export.sh selecting an older, missing Python environment on machines that
  # have had more than one ESP-IDF release installed.
  if configure_versioned_esp_idf; then
    return
  fi

  # Source explicit configuration in this shell so its exports persist.
  if [ -n "${ESP_IDF_EXPORT_SH:-}" ] && [ -f "$ESP_IDF_EXPORT_SH" ]; then
    # shellcheck disable=SC1090
    . "$ESP_IDF_EXPORT_SH" >/dev/null
    return
  fi

  if [ -n "${IDF_PATH:-}" ] && [ -f "$IDF_PATH/export.sh" ]; then
    # shellcheck disable=SC1091
    . "$IDF_PATH/export.sh" >/dev/null
    return
  fi

  # Search standard locations last to support older installation layouts.
  local export_script
  for export_script in "$HOME"/.espressif/v*/esp-idf/export.sh "$HOME"/esp/esp-idf/export.sh; do
    if [ -f "$export_script" ]; then
      # shellcheck disable=SC1090
      . "$export_script" >/dev/null
      return
    fi
  done

  echo "idf.py was not found." >&2
  echo "Set IDF_PATH, set ESP_IDF_EXPORT_SH, or run from an ESP-IDF terminal." >&2
  exit 127
}

# Run the ESP-IDF action and options in "$@" for the selected target.
# Use build_directory and a target-specific configuration file to keep
# the two boards' build products separate. Wait for the command and
# propagate its exit status so the task reports failures to the editor.
run_idf() {
  # Select the matched Python interpreter when discovery supplied one.
  find_esp_idf
  local -a runner=(idf.py)
  if [[ -n $idf_py ]]; then
    runner=("$idf_python" "$idf_py")
  fi
  # Preserve argument boundaries so paths with spaces reach the tool intact.
  "${runner[@]}" -B "$build_directory" -D "IDF_TARGET=$target" -D "SDKCONFIG=$PWD/sdkconfig.$target" "$@"
}

case "$action" in
  set-target)
    mkdir -p .vscode
    sed -i "s/^  CompilationDatabase: build-.*/  CompilationDatabase: $build_directory/" .clangd
    cat > .vscode/c_cpp_properties.json <<JSON
{
  "version": 4,
  "configurations": [{
    "name": "ESP-IDF",
    "compileCommands": "\${workspaceFolder}/$build_directory/compile_commands.json"
  }]
}
JSON
    printf '%s\n' "$target" > .car-target
    echo "Selected $target"
    ;;
  clean)
    if [[ -d $build_directory ]]; then
      run_idf fullclean
    fi
    ;;
  build) run_idf build ;;
  flash|monitor) run_idf -p "$port" "$action" ;;
  flash-monitor) run_idf -p "$port" flash monitor ;;
  *) exit 2 ;;
esac
