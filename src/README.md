# src/

Directory of the source code.

## Overview of components and directories

```
+--------------------+  +--------------------+  +--------------------+
| Windows frontend   |  | macOS frontend     |  | Linux frontend     |
| win32/             |  | mac/               |  | unix/              |
+--------------------+  +--------------------+  +--------------------+
|                    APL core (apl/), in each process                  |
+----------------------------------------------------------------------+
|           Base libraries (base/) and the settings file format        |
|                              (protocol/)                             |
+----------------------------------------------------------------------+
```

Each frontend runs the APL core in its own process. The only thing they
share is one settings file per user.

### Core

*   [apl/](apl/)
    *   The APL core: the key handling and settings shared by every
        frontend.

### Platform

*   [unix/](unix/)
    *   Linux: the IBus engine and the GTK settings dialog.
*   [win32/](win32/)
    *   Windows: the text service, the settings program and the register
        tool.
*   [mac/](mac/)
    *   macOS: the InputMethodKit app with its settings window.

### Build

*   [build_tools/](build_tools/)
    *   Utilities used for build, and the APL IME's build and test commands
        (`build_tools/aplime/`).
*   [bazel/](bazel/)
    *   Build rules and tools for Bazel build.

### Base

*   [base/](base/)
    *   Fundamental libraries for generic purposes.
*   [data/](data/)
    *   The APL key layouts, icons and test data.
*   [protocol/](protocol/)
    *   The settings file format (`config.proto`).
*   [testing/](testing/)
    *   Libraries for testing.
