# ws6809

Native MC6809 WordStar port for OS-9 Level II, built from C and 6809 assembly.

## Build

Install GNU Make, Python 3 and LWTOOLS (`lwasm`, `lwar`, `lwlink`). Then:

```sh
make toolchain
make -j4
```

`make toolchain` installs the pinned CMOC compiler and its OS-9 libraries in
`.toolchain/`, without a system-wide installation. Toolshed's `os9` utility
must be on PATH to create the disk image; `make cmds` builds the runtime files
without that utility.

See [read.me](read.me) for complete macOS and Linux installation instructions,
compiler overrides, build targets and OS-9 usage.

## Outputs

- `cmds/`: `ws`, 21 native command modules, message resources and spelling dictionary.
- `ws.dsk`: a 2 MiB OS-9 RBF program/data disk containing `/CMDS` and `/DOCS/ALICE.TXT`.

Generated binaries, disk images and the local toolchain are excluded from Git.
The two required runtime resources are included in `resources/`.

## Run on OS-9

With the generated disk mounted as `/dd`:

```text
chx /dd/cmds
chd /dd/docs
ws ALICE.TXT
```

Use `ws -n filename` for non-document editing. The disk contains the editor and
sample document; an existing OS-9 installation is required to run it.
