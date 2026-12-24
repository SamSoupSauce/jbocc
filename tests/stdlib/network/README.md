# Network and record checks

Run from the repository root after [building jbocc](../../README.md).
These commands use only local endpoints. The client and TLS checks use
OpenSSL 3 on Linux. The manifests list JBO files in evaluation order.

## Serialization and signals

Each record test prints true twice, once for the maximum u32 and zero
round trip and once for atomic rejection of a truncated record.

    cat $(cat tests/network/json.sources) > .build/json-test.jbo
    .build/jbocc --run .build/json-test.jbo
    cat $(cat tests/network/binary.sources) > .build/binary-test.jbo
    .build/jbocc --run .build/binary-test.jbo

This check prints "pending TERM consumed" and exits successfully.

    cat packages/unix/linux-glibc.jbo packages/io/log.jbo packages/signals/wait.jbo tests/signals.jbo > .build/sig.jbo
    .build/jbocc --run .build/sig.jbo

## UDP, UNIX and raw IPv4

The first test exchanges four bytes over ephemeral UDP loopback and a
UNIX stream pair. The second binds a filesystem socket, connects and
accepts, then unlinks only the path it successfully bound. Both print true.
The raw test reports availability and requires no privilege changes.
An unavailable result leaves successful raw operation unverified.

    cat packages/unix/linux-glibc.jbo packages/net/ipv4.jbo packages/socket/posix.jbo tests/network/sockets.jbo > .build/sockets.jbo
    .build/jbocc --run .build/sockets.jbo
    cat packages/unix/linux-glibc.jbo packages/socket/posix.jbo tests/network/path.jbo packages/net/local.jbo tests/network/local.jbo > .build/local.jbo
    .build/jbocc --run .build/local.jbo
    cat packages/unix/linux-glibc.jbo packages/socket/posix.jbo packages/socket/raw.jbo tests/network/raw.jbo > .build/raw.jbo
    .build/jbocc --run .build/raw.jbo

## HTTP

Run the default daemon in another terminal. The client prints true after
checking both the response status and the decoded JSON field. The three
curl calls should report 404, 405 and 400 respectively.

    cat $(cat tests/network/client.sources) > .build/client.jbo
    .build/jbocc --run .build/client.jbo
    curl -i http://127.0.0.1:8787/missing
    curl -i -X POST http://127.0.0.1:8787/health
    curl -i -H 'Host:' http://127.0.0.1:8787/health

Stop the daemon before running the TLS variant on the same port.

## HTTPS

Generate a disposable localhost certificate in the ignored build folder.
Use these test paths only for local testing. The server expects a PEM
chain and key. Do not commit the private key.

    openssl req -x509 -newkey rsa:2048 -nodes -keyout .build/local.key -out .build/local.pem -days 1 -subj /CN=localhost -addext subjectAltName=DNS:localhost
    cat $(cat tests/network/https.sources) > .build/https-server.jbo
    .build/jbocc --run .build/https-server.jbo

In another terminal, run the trusted case, the untrusted case and the
mismatched hostname case. Expect true, false and false. The trust override
applies to the single process only.

    sed 's/^secure = 0/secure = 1/' .build/client.jbo > .build/secure-client.jbo
    SSL_CERT_FILE=.build/local.pem .build/jbocc --run .build/secure-client.jbo
    .build/jbocc --run .build/secure-client.jbo
    sed 's/^hostname = "localhost"/hostname = "127.0.0.1"/' .build/secure-client.jbo > .build/badhost.jbo
    SSL_CERT_FILE=.build/local.pem .build/jbocc --run .build/badhost.jbo
