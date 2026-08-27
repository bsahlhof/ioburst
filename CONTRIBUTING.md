# Contributing

Use a focused branch and include tests for every behavioral change. Run `make test`, `make sanitize`, `make coverage`, `cppcheck --enable=warning,style,performance,portability --error-exitcode=1 --std=c17 --suppress=missingIncludeSystem src/ioburst.c`, and `clang-tidy --warnings-as-errors='*' src/ioburst.c -- -std=c17 -I src` before opening a pull request.

Do not weaken synchronization errors, silently fall back from a requested sync mode, or claim physical-media durability. Contributions are licensed under Apache-2.0.
