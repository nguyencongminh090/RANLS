# PROTO-10 — libgomo parser

Follow the [integration plan](../../features/libgomo-parser/planning.md).
Use `gomo::parse::parseGomocupLine` for engine replies and `gomo::lex` for
Yixin-only fields. Keep the 99-row limit, board validation, INFO precedence,
extension replies and raw log categories. Verify both builds and run CTest under Xvfb.
