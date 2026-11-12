# Embedded FreeInk dependencies

This directory contains the FreeInk sources used by eegoread, tracked as ordinary
files in the same repository. There is no external SDK checkout or update step.
Unused standalone book-engine, board helper and peripheral libraries have been
removed. Shared driver internals still contain some inherited board support;
the only supported firmware build here is EEGO A4.

See [provenance](VENDORED.md), [hardware](docs/eego-a4-support.md),
[UI](docs/freeink-ui.md), and [tests](docs/testing.md).
Preserve [LICENSE](LICENSE), [NOTICE](NOTICE) and third-party licenses.
