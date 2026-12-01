# Standalone ARM network kernel-contract smoke

This directory holds a standalone userspace smoke for the parent flow's **VExpress QEMU / `-duet-core-smoke` kernel**; it is not for the Kindle. It checks namespace isolation, eight xtables revisions, the NFLOG socket, a read-only stat of qtaguid and two sysctls.

**How it runs**: not on its own. `tools/build-kernel-smoke.sh` builds it and `tools/run-kernel-smoke.sh` runs it in QEMU, taking `network-smoke SUMMARY: checks=N failed=M` from the output into the receipt.

One pitfall is kept here: `create-dummy-0` was once refused with EINVAL by 3.0.35's rtnetlink pre-parser because the test message used a newer nested type flag; the fix encodes the top-level `IFLA_LINKINFO` as the bare type 18, pinned by a regression check on the shared builder. **Not covered by this suite**: UID routing, IPv6 table selection from a received RA, Wi-Fi, and Android's `netd`.

Files:

- `network-smoke.c`: the Linux syscall/netlink test entry.
- `netlink-wire.c`, `netlink-wire.h`: fixed-size UAPI message construction and bounds checks, without newer kernel internal headers.
- `isolation-guard.h`: an interface-list guard matching the Linux 3.0 ABI, with no inference from namespace inodes or symlinks.
- `wire-selftest.c`: message layout/bounds and isolation-policy checks that run on the host or on ARM; it makes no Linux network syscalls.
- `build-arm.sh`: builds only the two static programs above; it builds no kernel and does not touch the parent tree.
- `required.config`: the extra configuration this smoke needs.

## Isolation and run limits

It must be run with `--run-isolated`, as root, with a uname release containing `-duet-core-smoke`, on an ARM CPU, with the VExpress platform in `/proc/cpuinfo`. It also requires `CONFIG_MODULES=n` (checked by `/proc/modules` being absent): the xtables revision queries and the dummy kind lookup may try `request_module` on an old kernel, and without modules they cannot load a global module outside the namespace.

The parent first does a read-only `RTM_GETLINK` on a new netlink socket and requires the initial network to hold `lo` and the built-in DUMMY's `dummy0` and no `smk0/smk1`. Then `clone(CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWNET | SIGCHLD)` must succeed; before changing anything the child confirms PID 1 and a `mnt` symlink different from the parent's, and dumps the links read-only through a socket opened in its own netns. The child's set must be `lo`, or `lo` plus a DOWN `sit0` (from `CONFIG_IPV6_SIT`'s per-net initialisation); the parent's `dummy0`, the test names or anything else must not appear. Only then does it change mount propagation, mount tmpfs/proc and change links, addresses, routes, rules and sysctls. It uses only its own two dummy interfaces, no `sit0`, physical NIC, wireless, veth or TUN, no DNS or outside network, and creates no persistent file.

Patch 0300 implements `.inum` and the symlink only for `mnt`; net/uts/ipc keep 3.0's regular-file ABI. **This revision never calls readlink on the net file and never takes the proc inode of different PIDs as a namespace identity.** Network isolation rests on a successful `CLONE_NEWNET` plus the real difference between the parent's and the child's interfaces; after the child exits, the parent dumps again and checks name/index/type against the original baseline. That final check means "the parent's interface set did not change", not a netns ID the old kernel does not provide.

The UID socket test forks again inside the child namespace, changes that process's UID/GID, calls UDP `connect()` and `getsockname()` and checks the chosen source address; no application payload is sent. That is separate evidence from a route-get request carrying `RTA_UID`. The child namespace has a 60-second userspace watchdog; the parent QEMU runner still needs an overall timeout, as a userspace watchdog cannot break a kernel deadlock.

qtaguid has one stated exception: the imported old driver registers `/proc/net/xt_qtaguid` in init_net. The program only stats the ctrl node read-only before the clone, then queries the registered `owner` revision 1 in the new namespace; it does not write ctrl, install accounting rules or touch global quota values. There is no separately named `qtaguid` xtables match to query.

## Contracts covered

| Check | What it proves | What it does not |
|---|---|---|
| `socket(AF_NETLINK, NETLINK_NETFILTER)` | the NFNETLINK socket protocol can be created | NFLOG group subscription, log events or a full netd start |
| dual-stack owner rev1, quota2 rev3, IDLETIMER target rev1, NFLOG target rev0 queries | those families/revisions are registered | counting accuracy, quota alerts, idle notification timing, iptables rules installing |
| read-only stat of the qtaguid ctrl node + owner rev1 | the qtaguid provider's interface exists and the owner ABI is registered | tagging, statistics or Android's network policy working |
| dual-stack UID rule add/dump | `FRA_UID_RANGE=20` start/end and extended table numbers round-trip | a successful add alone does not prove the UID is used for matching |
| reversed/invalid UID and short/long payloads refused | bad ranges/ABI are not silently taken as an unrestricted rule | every netlink error path |
| delete with mismatched range/table refused; absent from the dump after an exact delete | delete uses both the UID range and `FRA_TABLE` and does not ignore tables above 255 | concurrent rule changes or restore after a restart |
| root-only rule, RTA_UID route lookup for two app UID ranges, unreachable outside | UID route selection works by range and table | newer `kuid_t`/user-namespace semantics, a full VPN |
| UDP connect + source address for real UID 10000/10010, A->B->A | socket UID flow and per-UID route selection; catches partial IPv4 cache-key mixing | real data transfer, TCP lifetime, PMTU, VPN, Wi-Fi or TLS |
| a rule dump without a UID selector has no UID attribute | the encoding of an unrestricted rule keeps that meaning | every semantic of arbitrary policy rules |
| `accept_ra_rt_table` default inheritance, negative offset, positive table, 0/main, a change not moving old prefixes | table selection and actual routing table content through the shared `addrconf_prefix_route()` via an explicit IPv6 address | **no RA packet is received**; PIO/RIO/default RA updates, withdrawal, expiry and multi-interface races are not checked |

The errno values are taken from the source on purpose: a short UID range payload returns `ERANGE` at the minimum-length check of Lab126 3.0.35's `lib/nlattr.c`; other invalid ranges return `EINVAL` from the candidate logic. The old IPv6 GETROUTE can succeed with `RTN_UNREACHABLE` when there is no route, so the out-of-range check recognises both that route type and an `ENETUNREACH` ACK. The old xtables revision getsockopt can return the highest revision as a non-negative number (1 or 3, say), so success is `>= 0`, not `== 0`.

## Joining the parent flow

The parent script, referenced read-only:

`<repository>/tools/build-kernel-smoke.sh`

It ends its configuration with `# CONFIG_NETDEVICES is not set`. To join this smoke, merge `required.config` **after** that override (or change the parent's configuration generation the same way) to enable `CONFIG_NETDEVICES=y` and `CONFIG_DUMMY=y`, and include the five reviewed network patches and `kernel-candidate/android81-netd-sta.fragment`. No physical network driver is needed; keep `CONFIG_MODULES=n`.

It can be built inside `lima-duet` from a copy of this directory:

```sh
./build-arm.sh
```

By default it calls only `/home/builder/toolchains/musl-arm/bin/musl-gcc` and writes to `build/` here. `NETWORK_SMOKE_CC` and `NETWORK_SMOKE_OUT` name a prepared read-only compiler and an isolated output directory. It uses `-std=gnu99 -static -Os -Wall -Wextra -Werror`, and no binder/ashmem headers, so the parent's `-include linux/types.h` is not needed.

The parent cpio list adds the static `network-smoke` and optionally `network-wire-selftest`. The parent init's `run()` passes no arguments; this program needs the equivalent of:

```c
execl("/network-smoke", "/network-smoke", "--run-isolated", (char *)0);
```

and its exit code counts towards the suite's failures. Only 0 means every kernel-contract check passed; 64 is a usage error, 77 a platform/module guard refusal, 124 the child watchdog. Never remove the guard and run it on a Kindle or a development machine's own system.

What the host can check covers only the wire codec:

```sh
clang -std=c99 -Wall -Wextra -Werror wire-selftest.c netlink-wire.c -o validation/wire-selftest-host
./validation/wire-selftest-host
bash -n build-arm.sh
```

`validation/host-checks.json` records the scope of the current checks; `validation/legacy-netns-revision.json` keeps the first version's real failure apart from the current revision's unverified state. The Linux translation unit still has to be checked and run with the real musl-arm compiler. Copying the build inputs must include `isolation-guard.h`.

## Sources and the verification still required

`source-manifest.json` pins the local Amazon 3.0.35 headers and implementation checked, the UID/RA candidates and the parent smoke build entry. The UAPI numbers come from those files and Android 8.1's UID ABI, not from guessing old interfaces after modern Linux structures.

Acceptance should keep the final kernel.config, patch SHAs, ARM ELF information, binary SHAs, the whole QEMU stdout and exit code, and the host/QEMU platform identity. Even when everything passes, the accurate conclusion is "these syscall and isolation kernel contracts pass on the VExpress test kernel", not that device hardware, Android netd, Wi-Fi or real networking work.
