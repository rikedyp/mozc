# unix/ibus

Directory for the IBus engine.

The engine (`ibus-engine-aplime`, built as `//unix/ibus:ibus_mozc`) talks to
[IBus](https://github.com/ibus/ibus) over D-Bus and runs the APL core
(`//apl:core`) in its own process. See `docs/build_aplime.md`.
