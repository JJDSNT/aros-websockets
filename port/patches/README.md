# Port patches

Applied in order to upstream `v5.1-stable` at `9710f89f8a` by `port/build-aros.sh`. Each stands on its own subject and says in its header what it does.

| Patch | Kind | Why | Check | Upstream |
|---|---|---|---|---|
| 0001 | AROS | platform support | `port/tests/run-accept.sh` | with the W5 contribution |
| 0002 | upstream defect LWS-1 | a ping went into a compressed message | `pmd-stress.py`, `run-pmd.sh`; Autobahn 12 | candidate |
| 0003 | upstream defects LWS-2, LWS-3 | extension offers refused | Autobahn 13.7 | candidate |
| 0004 | upstream defect LWS-4 | a pong for the first ping, not the latest | Autobahn 2.10 report: the pong is `payload-9`, before `payload-0` | candidate |
| 0005 | upstream defect LWS-6 | one download held up the server | `fair.py` | candidate |
| 0006 | AROS | the stack short of buffers ended or stalled connections | `slow-many.py`, `run-limits.sh NAME slow` | no: AROS only. Its buffer sizes are the program's to set (`lws_aros.h`). A workaround for AROSTCP, frozen: to go when AT-M07, AT-P02 and AT-P03 are corrected in the stack |

The defects, with their consequences, are in [docs/upstream-defects.md](../../docs/upstream-defects.md); the measurements in [W2-evidence.md](../../AI_context/research/W2-evidence.md). 0002 to 0005 also apply to unmodified upstream, without 0001. Nothing was submitted: that needs the owner's authorization, and upstream will want a test of its own kind (`minimal-examples-lowlevel/api-tests`) with each.
