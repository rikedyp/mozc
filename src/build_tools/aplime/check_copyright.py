# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

"""Checks that every file a change adds or edits carries Dyalog's copyright.

Usage: check_copyright.py BASE

Lists the files added or modified between BASE and HEAD (from their merge
base) and fails if one that can carry a comment header has no
"Copyright <year>, Dyalog Ltd." line near its top. Mozc's files keep Google's
line and gain Dyalog's below it the first time they are edited; see LICENSE.
"""

import os
import re
import subprocess
import sys

DYALOG = re.compile(r"Copyright \d{4}(-\d{4})?, Dyalog Ltd\.")

# Files that never carry a header: documents, data without comments, binary
# files, and files kept with someone else's notice.
SKIP_EXTENSIONS = {
    ".md", ".html", ".json", ".plist", ".manifest", ".txt", ".png", ".tiff",
    ".icns", ".ico", ".bmp", ".ttf", ".zip", ".lock",
}
SKIP_NAMES = {".gitignore", ".bazelrc", ".bazelversion", ".bazeliskrc", "LICENSE"}
SKIP_PATHS = {
    "src/base/dom_code_data.inc",  # Chromium's, with Chromium's notice.
}
SKIP_DIRS = ("src/third_party/",)

HEAD_LINES = 12


def changed_files(base):
    merge_base = subprocess.run(
        ["git", "merge-base", base, "HEAD"], check=True, capture_output=True,
        text=True).stdout.strip()
    out = subprocess.run(
        ["git", "diff", "--name-only", "--diff-filter=AMR", "--no-renames",
         merge_base, "HEAD"], check=True, capture_output=True,
        text=True).stdout
    return [line for line in out.splitlines() if line]


def needs_header(path):
    name = os.path.basename(path)
    if path in SKIP_PATHS or name in SKIP_NAMES or path.startswith(SKIP_DIRS):
        return False
    return os.path.splitext(name)[1].lower() not in SKIP_EXTENSIONS


def has_dyalog_line(path):
    try:
        with open(path, encoding="utf-8") as f:
            head = [next(f, "") for _ in range(HEAD_LINES)]
    except UnicodeDecodeError:
        return True  # A binary file; nothing to check.
    return any(DYALOG.search(line) for line in head)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    missing = [p for p in changed_files(sys.argv[1])
               if needs_header(p) and os.path.exists(p)
               and not has_dyalog_line(p)]
    for path in missing:
        print(f"{path}: no 'Copyright <year>, Dyalog Ltd.' line in its header")
    if missing:
        print("\nAdd Dyalog's line: in a file from Mozc, below Google's line; in a "
              "new file,\n'Copyright <year>, Dyalog Ltd.' and "
              "'SPDX-License-Identifier: BSD-3-Clause'.")
        sys.exit(1)
    print("Copyright headers: OK")


if __name__ == "__main__":
    main()
