// Standard-library primitives. Only the storage domain maps the key and work area.
const std = @import("std");
const crypto = std.crypto;
const Cipher = crypto.aead.chacha_poly.XChaCha20Poly1305;
const Argon = crypto.pwhash.argon2;
export fn derive(out: *[32]u8, pass: [*]const u8, n: u32, salt: *const [16]u8, space: [*]u8) c_int {
    if (n < 15 or n > 96) return 0;
    const work = space[0 .. 21 * 1024 * 1024];
    defer crypto.secureZero(u8, work);
    var pool = std.heap.FixedBufferAllocator.init(work);
    Argon.kdf(pool.allocator(), out, pass[0..n], salt, .{.t=2,.m=20480,.p=1}, .argon2id) catch return 0;
    return 1;
}
export fn keyMatches(a: *const [32]u8, b: *const [32]u8) c_int {
    return @intFromBool(crypto.timing_safe.eql([32]u8,a.*,b.*));
}
export fn seal(data: [*]u8, n:u32, header: *[80]u8, key:*const [32]u8) void {
    Cipher.encrypt(data[0..n],header[64..80],data[0..n],header[0..64],header[40..64].*,key.*);
}
export fn unseal(data:[*]u8,n:u32,header:*const [80]u8,key:*const [32]u8) c_int {
    Cipher.decrypt(data[0..n],data[0..n],header[64..80].*,header[0..64],header[40..64].*,key.*) catch return 0;
    return 1;
}
