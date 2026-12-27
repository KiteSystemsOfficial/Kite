<p align="center">
  <a href="https://github.com/KiteSystemsOfficial"><img src="https://avatars.githubusercontent.com/u/373738345?s=256&amp;v=4" width="112" height="112" alt="Kite logo"></a>
</p>

<h1 align="center">Kite OS for ARM64</h1>

Kite boots its own AArch64 kernel on QEMU’s `virt` machine. The desktop and local Gemma 4 E4B inference run directly on Kite. Opening Firefox starts a separate ARM64 Linux guest under Kite’s hypervisor.

This repository contains the source for the ARM64 development preview. The disk image, model weights, signing key and personal profiles stay outside Git. The preview targets a virtual machine and is not ready to flash to a physical board.

## Licence

The original Kite OS source code is licensed under the [GNU Affero General Public License, version 3 only](LICENSE) (`AGPL-3.0-only`). Kite comes without warranty to the extent permitted by law. The example at the end of the licence illustrates how to apply it to another program. Only version 3 applies to Kite.

You may use, modify, share and sell copies under those terms. When distributing a covered modified work, preserve the required notices, identify the changes and dates, and license the covered work under the same terms. When distributing binaries, provide the Corresponding Source as section 6 requires. If you modify Kite and users interact with that version remotely over a network, section 13 requires a prominent offer of its Corresponding Source to those users at no charge.

This licence grants no trademark rights in the Kite name or logo. Third-party materials keep their own terms. See the [Inter font licence](assets/inter/LICENSE.txt), [component notices](notices/) and [guest package list](guest/packages.json). The Gemma weights and the guest's Linux, Firefox and Debian components are separately licensed.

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

## Check changes locally

`bash tests/source.sh` checks memory operations, network policy, profile handling and backup recovery offline. On an ARM64 Mac it also tests the Wi-Fi adapter with simulated replies. In a Git checkout it checks staged paths, file permissions, package targets and common credential patterns. Review the staged diff as well. Pattern matching cannot detect every secret.

After building the disk, run the VM checks individually with `python3 -IB tests/<name>.py`. Each uses a disposable profile.

| Test | What it exercises |
| --- | --- |
| `session` | Local inference, a restart and the saved conversation |
| `security` | Encrypted backup, restore, sign-in, locking and memory cleanup |
| `integration` | Firefox page reading, Gemma and Stop, with networking off |
| `wireless` | Simulated Wi-Fi selection and cancellation, without joining a network |
| `connectivity` | Offline mode, restricted networking and pausing the connection |

Only pass `--online` to the connectivity test when you want Kite to contact Mozilla. To rebuild the browser from the pinned packages, run `./guest/build.sh --refresh`. A release does this automatically.

## Run a signed preview

The regular launcher verifies the release signature before booting. Only a maintainer with the matching external signing key can use `release.sh` with `KITE_KEY` to produce a signed preview. See [Portable.md](Portable.md) for the portable package and [notices](notices) for component licences.

The portable exporter includes the licence and component notices. Before distributing a build, arrange access to the matching source, including the scripts needed to build and install it. A private repository alone cannot provide source to recipients who lack access. Review section 6's Installation Information requirements before shipping a consumer device.
