#!/usr/bin/env bash
# Round 190yw (ledger J-fileAssociation): every OS registers the same file types, from resources/file-types.tsv.
# Fails (exit 1, naming the file) when the Linux .desktop / shared-mime-info / AppStream files, the NSIS include, the
# MSIX manifest, the macOS plist types (cmake/LynxFileTypes.cmake) or src/platform/FileTypesTable.h differ from the
# table, or when a type in the table is not in File > Open's chooser. Fix: edit the table, then
#   python3 tools/make_file_types.py
# No build needed; CI runs it in tests.yml.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
python3 "$root/tools/make_file_types.py" --check
echo "file types: every OS matches resources/file-types.tsv"
