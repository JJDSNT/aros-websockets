# Qualification principle: port and upstream

Set by the owner on 2026-12-23 and refined the same day. It applies to the acceptance of W2 and of every later gate.

**The goal is to bring libwebsockets to AROS with its behaviour and features preserved. Taking over the maintenance of upstream as a whole is not part of it.** Within that, the port aims at good software: a defect that is found is worth solving, wherever it comes from.

1. **Every defect found is investigated and, whenever reasonably possible, solved**, whatever its origin. Where it fits, the correction is offered upstream.
2. **An upstream defect does not block acceptance**, solved or not. It is one that is shown to happen with the original library at the same revision, on a reference platform, under equivalent conditions.
3. **It may stay open** when correcting it is complex, takes disproportionate effort or would widen the scope significantly. The roadmap goes on.
4. **It is documented**, with its consequences and evidence, in the [register](upstream-defects.md), and so is the reason when it stays open.
5. **Correcting it is an additional contribution** of the port, not a condition of it.
6. **Limitations of security, integrity and conformance stay visible**, whoever they come from.

## How it is applied

- *Original library* means unmodified source at the pinned commit, without the port's patches. *Equivalent conditions* means the same options that matter, the same test and the same peer. The reference is Linux x86_64.
- Until the origin of a failure is shown, it is an open item that the port's qualification has to settle. That does not class it as a defect the port introduced. A failure seen only on AROS comes from the port or from AROS, and which of them has to be shown too.
- Anything the port adds or changes is the port's: its patches, the mbedTLS profile, the build options, AmigaDOS path rules.
- Linux x86_64 is no reference for a failure that may depend on byte order. That needs a big-endian one.
- Results are reported with the failures counted in. Tests are not left out to reach a full score, and a feature with a known defect is not called conformant.
- Defects that affect a program's security or data are also named in the SDK's README, for those who never read this repository.
- A correction the port chooses to carry is a patch of its own, marked as such, and goes away once upstream has one. Submitting anything upstream needs the owner's authorization.
- When the base changes, the register is checked again.
