#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
D="$PWD/build"
BASE="$PWD"
ZIG="${ZIG:-zig}"
export ZIG_GLOBAL_CACHE_DIR="$D/global" ZIG_LOCAL_CACHE_DIR="$D/cache"
mkdir -p "$D/storage"
cc_arm() {
    "${CLANG:-clang}" --target=aarch64-none-elf -march=armv8-a -O2 -ffreestanding -fno-stack-protector -ffp-contract=off -fno-builtin -fno-strict-aliasing -ffunction-sections -fdata-sections -DKITE_USER -DKITE_ARM_FAST -I"$BASE" -I"$D" -Isrc "$@"
}
link_arm() { "$ZIG" ld.lld -nostdlib -static --gc-sections -z max-page-size=4096 "$@"; }
if [[ "${1:-}" != --kernel ]]; then
    for f in security/vault; do
        "$ZIG" build-obj "$BASE/$f.zig" -target aarch64-freestanding-none -O ReleaseFast -fsingle-threaded -fPIC -fno-stack-protector -femit-bin="$D/${f##*/}.o"
    done
    cc_arm -c src/user.S -o "$D/entry.o"
    cc_arm -c src/memory.c -o "$D/memory.o"
    cc_arm -c "$BASE/kernel/main.c" -o "$D/ui.o"
    cc_arm -c "$BASE/security/storage.c" -o "$D/storage.o"
    cc_arm -c "$BASE/core/storage.c" -o "$D/kfs.o"
    cc_arm -O3 -fno-math-errno -c "$BASE/security/worker.c" -o "$D/worker.o"
    link_arm -T "$BASE/security/desktop.ld" "$D"/{entry,ui,memory}.o -o "$D/desktop.elf"
    link_arm -T "$BASE/security/desktop.ld" "$D"/{entry,storage,memory,kfs,vault}.o -o "$D/storage/desktop.elf"
    link_arm -T "$BASE/security/worker.ld" --oformat=binary "$D/worker.o" -o "$D/worker.bin"
    python3 -IB "$BASE/security/package.py" "$D"
    python3 -IB "$BASE/security/package.py" "$D/storage" storage
    cc_arm -c "$D/desktop-image.S" -o "$D/desktop-image.o"
    cc_arm -c "$D/storage/desktop-image.S" -o "$D/storage-image.o"
    cc_arm -c src/images.S -o "$D/images.o"
fi
cc_arm -c src/policy.c -o "$D/policy.o"
link_arm -T "$BASE/security/desktop.ld" "$D"/{entry,policy}.o -o "$D/policy.elf"
python3 -IB guest/link.py
cc_arm -c build/filter.S -o "$D/filter.o"
python3 -IB guest/description.py
for component in entry.S hyp.S kernel.c memory.c; do
    flags=()
    if [[ "$component" == *.c ]]; then flags=(-mgeneral-regs-only -mstrict-align -DKITE_SUPERVISOR)
        if [[ "${KITE_GUEST_LOG:-0}" == 1 ]]; then flags+=(-DKITE_GUEST_LOG); fi; fi
    cc_arm ${flags[@]+"${flags[@]}"} -c "src/$component" -o "$D/$component.o"
done
link_arm --oformat=binary -T src/kernel.ld -Map="$D/kernel.map" "$D"/{entry.S,hyp.S,kernel.c,memory.c,desktop-image,storage-image,images,filter}.o -o "$D/kernel.bin"
python3 -IB src/inspect.py
cc_arm -c src/boot.S -o "$D/reset.o"
link_arm --oformat=binary -Ttext=0 -e reset "$D/reset.o" -o "$D/kite.bin"
cp "$D/kite.bin" Kite-ARM64.bin
wc -c Kite-ARM64.bin
