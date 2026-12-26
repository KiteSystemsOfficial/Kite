# Kite ARM64 portable preview

This kit runs Kite independently of the Mac app, Metal and Apple services. It targets QEMU’s [ARM virt machine](https://www.qemu.org/docs/master/system/arm/virt.html). It requires a 64-bit host with Python 3, OpenSSL at `/usr/bin/openssl` and `qemu-system-aarch64` on PATH, with a graphical QEMU display for interactive use. The launcher uses POSIX file locking. It has been tested on a Mac. Other hosts, including Linux with GTK, need verification.

Open a terminal in this folder. You can run an offline boot check with a disposable disk and then open the desktop with a fresh local profile.

```sh
python3 -IB run.py --tcg --check
python3 -IB run.py --tcg --offline --windowed
```

Software emulation runs one virtual processor and can take several minutes to answer. A compatible ARM64 Linux host can try `python3 -IB run.py --kvm --check` and then `python3 -IB run.py --kvm --offline`. This requires KVM with virtual EL2 support and remains untested. A compatible ARM Mac can run `python3 -IB run.py --offline` for hardware virtualisation. The processor can run Gemma without a GPU. None of these launch modes requires a model server.

Keep the files together. The test profile at `vm/Session/Personal.img` starts unencrypted. Use sample data and keep that folder private. To encrypt a new profile choose **Settings → Security → Set passphrase**. Omitting `--offline` provides a virtual network interface. Open **Settings → Check Wi-Fi** to test a connection through Mozilla over HTTPS or pause Kite’s internet access. Choose wireless networks on the host. This portable kit omits the optional Mac adapter. This development preview has a signed package and relies on a trusted host and verifier. Keep the [notices](notices/) with the kit.

**Use the image only with the launcher.** Physical ARM boards require additional firmware and driver work. Do not flash this image onto a drive.

## Licence

The original Kite OS code is licensed under the [GNU Affero General Public License, version 3 only](LICENSE) (`AGPL-3.0-only`), without warranty to the extent permitted by law. No trademark rights in the Kite name or logo are granted. Third-party components, including Inter, Gemma, Linux and Firefox, keep their own terms. See the [component notices](notices/).

This preview kit contains binaries. Anyone distributing it must also meet the applicable source distribution requirements. See sections 6 and 13 of the licence for binary distribution and remote interaction with modified versions.
