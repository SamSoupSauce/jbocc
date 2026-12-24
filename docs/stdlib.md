# Standard Library Reference (`stdlib/`)

## `base64`

### `base64/alphabet.jbo`

- **Function:** `fancu .symbol(x) namcu gasnu`
- **Function:** `fancu .value(x) namcu gasnu`

## `bytes`

### `bytes/rules.jbo`

- **Function:** `fancu .hex(x) namcu gasnu`

## `crypto`

### `crypto/aes/sbox.jbo`

- **Function:** `fancu .double(x) namcu gasnu`

### `crypto/curve25519/field.jbo`

- **Function:** `fancu .set(mem, dst, value, limbs) namcu gasnu`
- **Function:** `fancu .copy(mem, dst, src, limbs) namcu gasnu`
- **Function:** `fancu .carrypass(mem, dst, limbs) namcu gasnu`
- **Function:** `fancu .carry(mem, dst, limbs) namcu gasnu`
- **Function:** `fancu .sum(mem, dst, left, right, sign, limbs) namcu gasnu`
- **Function:** `fancu .productrow(mem, row, right, factor, limbs) namcu gasnu`
- **Function:** `fancu .mul(mem, dst, left, right, limbs) namcu gasnu`
- **Function:** `fancu .swap(mem, left, right, bit, limbs) namcu gasnu`
- **Function:** `fancu .power(mem, dst, base, isroot, limbs, bits) namcu gasnu`
- **Function:** `fancu .load(mem, dst, wire, limbs) namcu gasnu`
- **Function:** `fancu .store(mem, src, wire, limbs) namcu gasnu`

### `crypto/ed25519/points.jbo`

- **Function:** `fancu .add(mem, dst, p, q, limbs) namcu gasnu`
- **Function:** `fancu .swap(mem, p, q, bit, limbs) namcu gasnu`
- **Function:** `fancu .step(mem, dst, work, bit, limbs) namcu gasnu`
- **Function:** `fancu .multiply(mem, dst, p, scalar, limbs, bits) namcu gasnu`
- **Function:** `fancu .encode(mem, p, wire, limbs, bits) namcu gasnu`
- **Function:** `fancu .rootcheck(mem, x, numerator, denominator, limbs) jetnu gasnu`
- **Function:** `fancu .decode(mem, p, wire, limbs, bits) jetnu gasnu`

### `crypto/keccak/words.jbo`

- **Function:** `fancu .low(lo, hi, shift) namcu gasnu`

### `crypto/sha/openssl.jbo`

- **FFI:** `bartu_fancu digestlib EVP_Q_digest ptr str ptr ptr u64 ptr ptr -> i32`
- **FFI:** `bartu_fancu digestlib EVP_MD_CTX_new -> ptr`
- **FFI:** `bartu_fancu digestlib EVP_MD_CTX_free ptr -> void`
- **FFI:** `bartu_fancu digestlib EVP_get_digestbyname str -> ptr`
- **FFI:** `bartu_fancu digestlib EVP_DigestInit_ex ptr ptr ptr -> i32`
- **FFI:** `bartu_fancu digestlib EVP_DigestUpdate ptr ptr u64 -> i32`
- **FFI:** `bartu_fancu digestlib EVP_DigestFinalXOF ptr ptr u64 -> i32`

### `crypto/sha/wide-words.jbo`

- **Function:** `fancu .unsigned(x) namcu gasnu`
- **Function:** `fancu .rotatepair(lo, hi, shift) namcu gasnu`

### `crypto/sha/words.jbo`

- **Function:** `fancu .word(x) namcu gasnu`
- **Function:** `fancu .right(x, n) namcu gasnu`
- **Function:** `fancu .rotate(x, n) namcu gasnu`

### `crypto/stream/header.jbo`

- **Function:** `fancu .sequence(header) namcu gasnu`
- **Function:** `fancu .seal(header, seq, count) namcu gasnu`
- **Function:** `fancu .open(header, seq, streamin, idbytes) namcu gasnu`

### `crypto/token/linux-file.jbo`

- **FFI:** `bartu_fancu libc open str i32 -> i32`
- **FFI:** `bartu_fancu libc close i32 -> i32`
- **FFI:** `bartu_fancu libc read i32 ptr u64 -> i64`
- **FFI:** `bartu_fancu libc write i32 ptr u64 -> i64`
- **FFI:** `bartu_fancu libc fstat i32 ptr -> i32`
- **FFI:** `bartu_fancu libc geteuid -> u32`
- **FFI:** `bartu_fancu libc fsync i32 -> i32`
- **FFI:** `bartu_fancu libc mkstemp ptr -> i32`
- **FFI:** `bartu_fancu libc link ptr str -> i32`
- **FFI:** `bartu_fancu libc unlink ptr -> i32`
- **FFI:** `bartu_fancu libc strcpy ptr str -> ptr`
- **FFI:** `bartu_fancu libc strlen str -> u64`

## `css`

## `csv`

## `env`

### `env/env.jbo`

- **Function:** `fancu .get(name) str gasnu`
- **Function:** `fancu .set(name, val, overwrite) i32 gasnu`
- **Function:** `fancu .unset(name) i32 gasnu`
- **FFI:** `bartu_fancu libc getenv str -> str`
- **FFI:** `bartu_fancu libc setenv str str i32 -> i32`
- **FFI:** `bartu_fancu libc unsetenv str -> i32`

## `html`

## `http`

### `http/client/connect.jbo`

- **FFI:** `bartu_fancu libc sigemptyset ptr -> i32`
- **FFI:** `bartu_fancu libc sigaddset ptr i32 -> i32`
- **FFI:** `bartu_fancu libc sigprocmask i32 ptr ptr -> i32`

### `http/common.jbo`

- **Function:** `fancu .lower(c) namcu gasnu`
- **FFI:** `bartu_fancu libc time ptr -> i64`

## `io`

### `io/buffer.jbo`

- **Function:** `fancu .byte(buffer, offset) namcu gasnu`
- **FFI:** `bartu_fancu libc strcpy ptr str -> ptr`
- **FFI:** `bartu_fancu libc strlen str -> u64`

### `io/file.jbo`

- **Function:** `fancu .open(path, mode) ptr gasnu`
- **Function:** `fancu .close(handle) i32 gasnu`
- **Function:** `fancu .read(handle, buf, size, count) u64 gasnu`
- **Function:** `fancu .write(handle, buf, size, count) u64 gasnu`
- **Function:** `fancu .seek(handle, offset, whence) i32 gasnu`
- **Function:** `fancu .tell(handle) i64 gasnu`
- **Function:** `fancu .flush(handle) i32 gasnu`
- **Function:** `fancu .remove(path) i32 gasnu`
- **Function:** `fancu .rename(old_path, new_path) i32 gasnu`
- **FFI:** `bartu_fancu libc fopen str str -> ptr`
- **FFI:** `bartu_fancu libc fclose ptr -> i32`
- **FFI:** `bartu_fancu libc fread ptr u64 u64 ptr -> u64`
- **FFI:** `bartu_fancu libc fwrite ptr u64 u64 ptr -> u64`
- **FFI:** `bartu_fancu libc fseek ptr i64 i32 -> i32`
- **FFI:** `bartu_fancu libc ftell ptr -> i64`
- **FFI:** `bartu_fancu libc fflush ptr -> i32`
- **FFI:** `bartu_fancu libc remove str -> i32`
- **FFI:** `bartu_fancu libc rename str str -> i32`

### `io/log.jbo`

- **Function:** `fancu .line(message) namcu gasnu`
- **FFI:** `bartu_fancu libc puts str -> i32`
- **FFI:** `bartu_fancu libc fflush ptr -> i32`

### `io/record-file.jbo`

- **FFI:** `bartu_fancu libc fopen str str -> ptr`
- **FFI:** `bartu_fancu libc fclose ptr -> i32`
- **FFI:** `bartu_fancu libc fgetc ptr -> i32`
- **FFI:** `bartu_fancu libc fputc i32 ptr -> i32`
- **FFI:** `bartu_fancu libc ferror ptr -> i32`

### `io/stream.jbo`

- **Function:** `fancu .stream_eof(handle) i32 gasnu`
- **Function:** `fancu .stream_read_chunk(handle, buf, cap) u64 gasnu`
- **Function:** `fancu .stream_write_chunk(handle, buf, len) u64 gasnu`
- **FFI:** `bartu_fancu libc feof ptr -> i32`

## `json`

## `math`

### `math/math.jbo`

- **Function:** `fancu .abs(x) namcu gasnu`
- **Function:** `fancu .min(a, b) namcu gasnu`
- **Function:** `fancu .max(a, b) namcu gasnu`
- **Function:** `fancu .clamp(x, lo, hi) namcu gasnu`

## `net`

### `net/ipv4.jbo`

- **Function:** `fancu .endpoint(address, ip, port) namcu gasnu`
- **FFI:** `bartu_fancu libc htons u16 -> u16`
- **FFI:** `bartu_fancu libc ntohs u16 -> u16`
- **FFI:** `bartu_fancu libc inet_addr str -> u32`

### `net/resolve.jbo`

- **FFI:** `bartu_fancu crypto BIO_get_host_ip str ptr -> i32`

## `serialization`

## `signals`

### `signals/pending.jbo`

- **Function:** `fancu .pending(set) namcu gasnu`
- **FFI:** `bartu_fancu libc sigpending ptr -> i32`
- **FFI:** `bartu_fancu libc sigismember ptr i32 -> i32`

### `signals/wait.jbo`

- **Function:** `fancu .wait() namcu gasnu`
- **FFI:** `bartu_fancu libc sigemptyset ptr -> i32`
- **FFI:** `bartu_fancu libc sigaddset ptr i32 -> i32`
- **FFI:** `bartu_fancu libc sigprocmask i32 ptr ptr -> i32`
- **FFI:** `bartu_fancu libc sigwait ptr ptr -> i32`
- **FFI:** `bartu_fancu libc exit i32 -> void`

## `socket`

### `socket/posix.jbo`

- **Function:** `fancu .tcp() namcu gasnu`
- **Function:** `fancu .udp() namcu gasnu`
- **Function:** `fancu .local() namcu gasnu`
- **Function:** `fancu .readable(watch, descriptor, timeout) namcu gasnu`
- **FFI:** `bartu_fancu libc socket i32 i32 i32 -> i32`
- **FFI:** `bartu_fancu libc bind i32 ptr u32 -> i32`
- **FFI:** `bartu_fancu libc listen i32 i32 -> i32`
- **FFI:** `bartu_fancu libc accept i32 ptr ptr -> i32`
- **FFI:** `bartu_fancu libc connect i32 ptr u32 -> i32`
- **FFI:** `bartu_fancu libc close i32 -> i32`
- **FFI:** `bartu_fancu libc getsockname i32 ptr ptr -> i32`
- **FFI:** `bartu_fancu libc setsockopt i32 i32 i32 ptr u32 -> i32`
- **FFI:** `bartu_fancu libc send i32 ptr u64 i32 -> i64`
- **FFI:** `bartu_fancu libc recv i32 ptr u64 i32 -> i64`
- **FFI:** `bartu_fancu libc sendto i32 ptr u64 i32 ptr u32 -> i64`
- **FFI:** `bartu_fancu libc recvfrom i32 ptr u64 i32 ptr ptr -> i64`
- **FFI:** `bartu_fancu libc poll ptr u32 i32 -> i32`
- **FFI:** `bartu_fancu libc socketpair i32 i32 i32 ptr -> i32`

### `socket/raw.jbo`

- **Function:** `fancu .raw(protocol) namcu gasnu`

## `time`

### `time/time.jbo`

- **Function:** `fancu .now() i64 gasnu`
- **Function:** `fancu .sleep_ms(ms) i32 gasnu`
- **FFI:** `bartu_fancu libc time ptr -> i64`
- **FFI:** `bartu_fancu libc usleep u32 -> i32`

## `tls`

### `tls/openssl.jbo`

- **FFI:** `bartu_fancu ssl TLS_client_method -> ptr`
- **FFI:** `bartu_fancu ssl SSL_CTX_new ptr -> ptr`
- **FFI:** `bartu_fancu ssl SSL_CTX_free ptr -> void`
- **FFI:** `bartu_fancu ssl SSL_CTX_set_default_verify_paths ptr -> i32`
- **FFI:** `bartu_fancu ssl SSL_CTX_set_verify ptr i32 ptr -> void`
- **FFI:** `bartu_fancu ssl SSL_new ptr -> ptr`
- **FFI:** `bartu_fancu ssl SSL_free ptr -> void`
- **FFI:** `bartu_fancu ssl SSL_set_fd ptr i32 -> i32`
- **FFI:** `bartu_fancu ssl SSL_set1_host ptr str -> i32`
- **FFI:** `bartu_fancu ssl SSL_ctrl ptr i32 i64 str -> i64`
- **FFI:** `bartu_fancu ssl SSL_connect ptr -> i32`
- **FFI:** `bartu_fancu ssl SSL_get_verify_result ptr -> i64`
- **FFI:** `bartu_fancu ssl SSL_write ptr ptr i32 -> i32`
- **FFI:** `bartu_fancu ssl SSL_read ptr ptr i32 -> i32`
- **FFI:** `bartu_fancu ssl SSL_get_error ptr i32 -> i32`
- **FFI:** `bartu_fancu ssl SSL_shutdown ptr -> i32`

### `tls/server.jbo`

- **FFI:** `bartu_fancu ssl TLS_server_method -> ptr`
- **FFI:** `bartu_fancu ssl SSL_CTX_use_certificate_chain_file ptr str -> i32`
- **FFI:** `bartu_fancu ssl SSL_CTX_use_PrivateKey_file ptr str i32 -> i32`
- **FFI:** `bartu_fancu ssl SSL_CTX_check_private_key ptr -> i32`
- **FFI:** `bartu_fancu ssl SSL_accept ptr -> i32`
- **FFI:** `bartu_fancu ssl SSL_pending ptr -> i32`

## `unix`

## `xml`

## `yaml`

