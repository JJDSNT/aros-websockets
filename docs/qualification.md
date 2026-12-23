# Qualification principle: port and upstream

Set by the owner on 2026-12-23. It applies to the acceptance of W2 and of every later gate.

**The goal is to bring libwebsockets to AROS with its behaviour and features preserved. Maintaining or correcting upstream as a whole is not part of it.**

1. **An upstream defect does not block acceptance.** It is one that is shown to happen with the original library at the same revision, on a reference platform, under equivalent conditions.
2. **It is documented**, with its consequences and evidence, in the [register](upstream-defects.md). It may be reported upstream.
3. **Correcting it is an additional contribution**, not an obligation of the port.
4. **Limitations of security, integrity and conformance stay visible**, whoever they come from.

## How it is applied

- *Original library* means unmodified source at the pinned commit, without the port's patches. *Equivalent conditions* means the same options that matter, the same test and the same peer. The reference is Linux x86_64.
- Until that is shown, a failure counts as the port's. A failure seen only on AROS is the port's or AROS', and is judged as such.
- Anything the port adds or changes is the port's: its patches, the mbedTLS profile, the build options, AmigaDOS path rules.
- Linux x86_64 is no reference for a failure that may depend on byte order. That needs a big-endian one.
- Results are reported with the failures counted in. Tests are not left out to reach a full score, and a feature with a known defect is not called conformant.
- Defects that affect a program's security or data are also named in the SDK's README, for those who never read this repository.
- A correction the port chooses to carry is a patch of its own, marked as such, and goes away once upstream has one. Submitting anything upstream needs the owner's authorization.
- When the base changes, the register is checked again.
