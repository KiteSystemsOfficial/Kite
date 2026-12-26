# Kite OS for ARM64

Kite boots its own AArch64 kernel on QEMU’s `virt` machine. The desktop and local Gemma 4 E4B inference run directly on Kite. Opening Firefox starts a separate ARM64 Linux guest under Kite’s hypervisor.

This repository contains the source for the ARM64 development preview. The disk image, model weights, signing key and personal profiles stay outside Git. The preview targets a virtual machine and is not ready to flash to a physical board.

## Build on an ARM64 Mac

Use Clang with the `aarch64-none-elf` target, Zig 0.14.1, Python 3.9 or newer, Bash, `ar`, `curl`, `dtc`, `zstd` and `qemu-system-aarch64`. Set `ZIG` to the compiler path if needed. The first guest build downloads and verifies the ARM64 packages listed in [guest/packages.json](guest/packages.json).

```sh
bash tests/source.sh
./guest/build.sh
./build.sh
```

The build produces `Kite-ARM64.bin` and the Firefox runtime. To assemble a full disk, point `KITE_MODEL` at the exact local GGUF in the [model notice](notices/Gemma-NOTICE.txt). The packager checks the file size and SHA-256 digest. The boot test uses a temporary profile with networking off.

```sh
KITE_MODEL=/path/to/gemma.gguf python3 -IB src/pack.py
python3 -IB tests/boot.py hvf
```

On a Mac with nested virtualisation, `python3 -IB tests/nested.py` checks that Firefox displays a frame and attaches the page reader. The optional ARM64 VM devices in [host/macos](host/macos) provide GPU and Wi-Fi integration for local testing.

## Run a signed preview

The regular launcher verifies the release signature before booting. Only a maintainer with the matching external signing key can use `release.sh` with `KITE_KEY` to produce a signed preview. See [Portable.md](Portable.md) for the portable package and [notices](notices) for component licences.
