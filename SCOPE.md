# eegoread scope

Personal firmware for one EEGO A4, with the same application code in the host
simulator. Reading, library, file transfer, Sudoku and chess are intentional.

Keep the stack small and the code easy to navigate. Remove unused infrastructure
and dependencies only after checking firmware and simulator callers. Preserve
the owner's interface, books, reading positions and device recovery path.

No other board targets, upstream merge compatibility, release machinery or new
services are required. Keep dependency versions pinned and attribution intact.
Changes to product behavior need a concrete owner requirement; repository
cleanup should preserve behavior. Hardware performance must be measured.
