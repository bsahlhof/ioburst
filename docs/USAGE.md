# Usage

`ioburst [OPTIONS] < input > output`

Shell redirection works with the default `auto` synchronization mode when stdout is a regular file:

```sh
producer | ioburst > output.bin
zfs send pool/data@snapshot | ioburst --memory 256MiB > snapshot.zfs
```

The snapshot example is the original use case: alternating read and write phases can reduce concurrent read/write contention when the stream source and destination share storage. Results depend on the pool, devices, memory size, compression, and workload; benchmark before adopting a setting.

Use `--output` when ioburst should protect against accidental overwrite. To retain a downstream pipeline without implying that ioburst can flush the downstream tool's output:

```sh
producer | ioburst --output captured.bin --tee | analyzer
```

For pure stream buffering, explicitly disable synchronization:

```sh
producer | ioburst --sync=none | consumer
```

- `-m, --memory SIZE`: integer bytes, `K`/`KiB`, `M`/`MiB`, or `G`/`GiB`; minimum 4096 bytes.
- `> PATH`: shell-managed regular-file output; shell redirection may truncate an existing file before ioburst starts.
- `-o, --output PATH`: create and own a regular output file. Existing paths fail unless `--force` is supplied.
- `--force`: allow truncation of the explicit output file.
- `--tee`: forward each synchronized owned-file burst to stdout; requires `--output`.
- `--sync auto|full|none`: select synchronization policy. Default: `auto`.
- `--no-sync`: alias of `--sync=none`.
- `-q, --quiet`: suppress telemetry.
- `-h, --help`, `-V, --version`: print information and exit successfully.

Exit codes: `0` success; `64` command-line error; `65` invalid output target; `71` allocation failure; `73` output-open failure; `74` I/O or synchronization failure; `130` interrupt after a completed burst.
