# Durability model

For an owned `--output` file, ioburst fills memory from stdin, writes the complete burst, requests synchronization, optionally tees the completed burst, and then resumes reads. This creates upstream pipe backpressure during the write/sync phase.

On POSIX, `auto` calls `fdatasync()` and `full` calls `fsync()`. On Windows both call `FlushFileBuffers()`. Errors are terminal and never converted to success. A synchronization mode other than `none` requires a regular file.

The operating system can report a successful flush while a remote filesystem, disk controller, or physical device retains data in volatile state. ioburst therefore reports operating-system synchronization, not a universal power-loss guarantee.
