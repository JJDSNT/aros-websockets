# W1: reusing the AROS mbedTLS port with a full profile for libwebsockets

Owner request (ISSUE-0002): compare the existing AROS port with what lws 5.1.0 needs, avoid maintaining two mbedTLS ports, keep the AROS profile and its consumers intact, and list platform changes apart from configuration changes. AROS `d02e9b6ff6`, mbedTLS 3.6.7, hosted x86_64 and amiga-m68k pairs of 2026-12-22.

## Conclusion

One port is enough. The AROS port in the main tree (`workbench/libs/mbedtls`) builds from the complete official mbedTLS source; only its configuration is partial. lws uses that same recipe, sources and adapters with a second configuration, built outside the AROS tree by `port/build-mbedtls.sh`. No mbedTLS source is copied or patched here, and nothing in AROS changes.

Location: the port is in the AROS main repository. It is not in contrib (checked at `67e1558cc`: only OpenSSL 4.0.1 there), nor in `ports` or `external-sources`.

## 1. Differences of configuration

The lws profile (`port/aros/mbedtls/lws_mbedtls_config.h`) includes the AROS configuration unchanged and only adds to it.

| Added | Why |
|---|---|
| TLS server, ALPN, session cache and tickets | HTTPS and WSS server, HTTP/2 over TLS |
| Extended master secret, encrypt-then-MAC, max fragment length, TLS 1.3 compatibility mode and PSK resumption | On in upstream's default; hardening and interoperability |
| DTLS set, with cookies, anti-replay, SRTP and connection id | `lws_gendtls` |
| File I/O, CRL and CSR parsing, certificate and CSR writing, PKCS#5 and PKCS#12 | Loading and creating certificates |
| CFB, OFB, XTS, NIST key wrap | `lws_genaes`, JOSE |
| `ECP_NIST_OPTIM` | Faster NIST curves; matters most on m68k |
| Threading (pthread) | mbedTLS' locks around its global state |

Still off, compared with upstream's default: AES-NI/AESCE, ARIA, Camellia, CMAC, DHE, deterministic ECDSA, secp192/224/256k1, Brainpool and Curve448, PSK key exchanges, renegotiation, keying material export, RIPEMD-160, SHA-3, PSA key storage, self tests. None is needed by what W1 qualifies. DTLS-SRTP in lws (WebRTC) would need the keying material export.

Archive size, x86_64: AROS profile 860 KB, lws profile 1023 KB (all three archives).

## 2. Differences of platform adaptation

| AROS adapter | Use in the lws build |
|---|---|
| `mbedtls_entropy_aros.c` (entropy.resource, fails closed) | unchanged |
| `mbedtls_platform_aros.c` (millisecond clock) | unchanged |
| `mbedtls_net_aros.c` (bsdsocket I/O) | **left out**: it defines `SocketBase` (AROS-MBEDTLS-1). lws does its own socket I/O and needs only `mbedtls_net_init()`, which `port/aros/src/lws-aros-mbedtls-net.c` supplies |

This is the only platform difference. The four lws patches that existed only because features were missing from the profile were removed.

## 3. Deficiencies of the existing port, to fix at the origin

- AROS-MBEDTLS-1: `mbedtls_net_aros.c` defines `SocketBase` instead of declaring it. Fixing it removes the exclusion above.
- AROS-MBEDTLS-2: the SDK installs upstream's default configuration, not the one the archives were built with. Consumers can compile against other structure layouts.
- AROS-MBEDTLS-3: client only. This is a choice of profile, not a defect; it no longer blocks lws.
- The AROS gcc specs search the SDK's library directory before the caller's `-L`. Archives of the same name are therefore taken from the SDK, silently.

Each is a change to AROS and needs the owner's authorization. None is made here.

## 4. Selecting a profile, and the protections

A profile is chosen by name and as a whole: its own header directory (`include/mbedtls-lws`), its own archive names (`libmbedtls-lws.a`, `libmbedx509-lws.a`, `libmbedcrypto-lws.a`) and a generated `mbedtls_profile.h` that ties them:

- at compile time, structure sizes must equal those the archives were built with;
- at link time, `MBEDTLS_PROFILE_REQUIRE` needs all three archives of the same build.

`port/tests/check-tls-link.sh` holds the evidence, 8 of 8 passing: the link map shows only the three profile archives; headers match; another profile's headers are refused at compile time; the SDK's mbedTLS, a swapped mbedcrypto and a swapped mbedx509 are refused at link time; two marked profiles are refused; consumers of the SDK's own mbedTLS still link.

### Coexistence

**Two profiles cannot be used in one program.** The archives are renamed, the `mbedtls_*` symbols are not. A program linking lws and another library built on the SDK's mbedTLS (libssh, for example) must build that library with the same profile. Two marked profiles fail to link. An unmarked one, as the SDK's is today, is caught only when it is mixed in through these headers: when another library brings it in, the linker resolves each symbol from the first archive that has it. Separate programs, and later separate shared libraries with their own copy, are not affected.

## 5. Several profiles in the AROS build system

Feasible by inspection; **not built or tested**. `%fetch` unpacks one source tree under `PORTSDIR`, and `%build_linklib` takes its own `libname` and `objdir`. `USER_CPPFLAGS`, which selects the configuration, applies to a whole mmakefile. A second profile is therefore a subdirectory with its own mmakefile that reuses the fetched source and file lists, sets another configuration and library names, and installs its headers in its own include directory. The current targets, names and consumers (libssh, sshd, the FIDO plugin, `workbench/c/security`) stay as they are.

Offering this to AROS is to be evaluated after W1, as an independent contribution, with the owner's authorization.

## 6. The aros-mcp TLS research

`JJDSNT/aros-mcp`, branch `codex/shared-tls-r1-r3`. Its findings agree with these and were used:

- it measured the layout mismatch between the default headers and the port's archives on both targets (U3), and recommended shipping archives, headers and configuration as one profile with a consumer check: done here;
- it asked for a server-enabled profile (U1) and `ECP_NIST_OPTIM` (U2): both in the lws profile;
- target entropy has to be qualified as a unit (U4): still open on m68k, see W1-evidence.md.

aros-mcp keeps its own private profile. Moving it to a shared one is a separate decision.
