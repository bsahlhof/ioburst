# ioburst

`ioburst` copies standard input in discrete memory bursts. It pauses input while each completed burst is written and synchronized to an owned durable output file.

It is designed for controlled ingest and storage experiments—not as a substitute for end-to-end storage durability guarantees.

## Why use it?

ioburst was created for long local snapshot streams, such as writing `zfs send` output to a file on the same storage system. Rather than continuously interleaving source reads with destination writes, it fills a memory burst, pauses the producer through normal pipe backpressure, writes and synchronizes that burst, then repeats. This can reduce disk-head contention on some storage layouts; measure your own workload before relying on any performance result.

## Install

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix /usr/local
```

Or use `make` and `make install`.

## Usage

```sh
zfs send pool/data@snapshot | ioburst --memory 256MiB > snapshot.zfs
producer | ioburst > output.bin
producer | ioburst --output archive.bin
producer | ioburst --memory 256MiB --output archive.bin --tee | consumer
producer | ioburst --sync=none | consumer
```

`> PATH` is standard shell redirection: ioburst synchronizes the regular file connected to stdout, but the shell controls creation and truncation. `--output PATH` makes ioburst create the target and refuse to overwrite it unless `--force` is explicit. `--tee` sends each burst to stdout only after the owned output file has been written and synchronized.

## Durability modes

| Mode | POSIX | Windows | Valid targets |
|---|---|---|---|
| `auto` | `fdatasync()` | `FlushFileBuffers()` | Regular files only |
| `full` | `fsync()` | `FlushFileBuffers()` | Regular files only |
| `none` | No synchronization | No flush | Files and streams |

The default, `auto`, prioritizes data durability and required metadata. `full` also requests all associated file metadata on POSIX. A pipe, terminal, socket, or other stream is not a synchronizable file target; use `--sync=none` for stream forwarding.

Successful completion means the operating system accepted the requested synchronization. Filesystem, remote-storage, controller, and hardware caches may impose additional durability limits. See [durability documentation](docs/DURABILITY.md).

## Development

```sh
make test
make sanitize
```

The project uses Apache-2.0. Read [CONTRIBUTING.md](CONTRIBUTING.md) before submitting changes.

More detail: [usage](docs/USAGE.md), [durability](docs/DURABILITY.md), and [releasing](docs/RELEASING.md).

Maintained by [Brad Sahlhoff](https://github.com/bsahlhof).
