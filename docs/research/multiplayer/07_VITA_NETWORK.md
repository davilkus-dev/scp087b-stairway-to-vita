# 07. What homebrew on the PS Vita can use for networking

Research only, 2026-12-26. Nothing here ran on a Vita. A probe with every call of section 9 compiled and linked
against the pinned VitaSDK (outside the repo); that proves signatures and stubs, not behaviour.

**Evidence marks.** [H] header or stub in this repo or in `~/vitasdk`. [C] source of a public homebrew does it; how far
it was tested on hardware is only what its author says. [G] guess. [2V] only two consoles can show it.

Paths: `psp2/...` = `reference/vita/vita-headers/include/psp2/...`; `common/net.h` = `.../include/psp2common/net.h`.
The installed SDK's copies of the network headers are identical (`diff -rq`). The headers give names, types and sizes,
almost never semantics.

## 1. Short answer

| Question | Answer | Mark |
|---|---|---|
| UDP over Wi-Fi, broadcast, own IP and mask, DNS | Yes, ordinary BSD-like calls | [H][C] |
| Ad-hoc from homebrew | Yes: PSP-style library `ScePspnetAdhoc`, datagrams between MAC addresses | [C] |
| Can code scan, create or join a group itself? | No such export. No `Create`, `Join`, `Scan`, `Connect`, `EnterGameMode` | [H] |
| Is the netcheck dialog required for ad-hoc? | Yes, the only known way in; a probe with only the libraries "never saw a group" | [C] |
| Does it accept a non-Sony title id? | Shipping homebrew passes invented ids (`QUAK00001`) | [C] |
| Ad-hoc and Wi-Fi at the same time | Assume no: the radio leaves the access point | [G][2V] |
| Sockets after suspend | Assume dead: close and reopen | [G] |

## 2. Modules and stub libraries

| Need | Module to load | Link |
|---|---|---|
| sockets, resolver | `SCE_SYSMODULE_NET` 0x0001 (`psp2/sysmodule.h:28`) | `SceNet_stub` |
| Wi-Fi state, IP | same | `SceNetCtl_stub` |
| ad-hoc PDP and ctl | `SCE_SYSMODULE_PSPNET_ADHOC` 0x0043 (`psp2/sysmodule.h:94`) | `ScePspnetAdhoc_stub` (both headers) |
| netcheck and IME dialogs | none by hand; common dialog | `SceCommonDialog_stub` (already linked) |
| Vita-style matching (not used) | 0x002A (`psp2/sysmodule.h:69`) | `SceNetAdhocMatching_stub` |

`SceSysmodule_stub`, `ScePower_stub`, `SceAppUtil_stub` and `SceCommonDialog_stub` are linked today (`CMakeLists.txt:262-273`).
New: `SceNet_stub`, `SceNetCtl_stub`, `ScePspnetAdhoc_stub`. They are VitaSDK stubs, not new packages.
By the layering rule all of it belongs in `src/platform/`.

## 3. Start with a static pool

`SceNetInitParam { void *memory; int size; int flags; }`, 0xC bytes. `int sceNetInit(SceNetInitParam *)`
(`psp2/net/net.h:189`), then `sceNetCtlInit()` (`psp2/net/netctl.h:105`).

| Pool | Who |
|---|---|
| 512 KiB | gitsfa-vita, for UDP and PDP |
| 1 MiB | the VitaSDK `socket_ping` sample (`NET_PARAM_MEM_SIZE`) |
| 8 MiB | halo-ce-vita: 1 MiB was too small for its sockets with 256 KiB buffers each |

- Recommendation: `alignas(64) static` 512 KiB; one game socket with `SO_RCVBUF` 64 to 128 KiB. Alignment need: not verified.
- The pool must live as long as the library. Read its low-water mark with `sceNetGetStatisticsInfo`
  (`libnet_mem_free_min`) and log it.
- "Already up" is `SCE_NET_ERROR_EBUSY` 0x80410110 from `sceNetInit` [C] and 0x80412102 from `sceNetCtlInit` [C]
  (the second has no name in the SDK header; Vita3K calls it `NOT_TERMINATED`).
- Start on first entry to Multiplayer and keep it up until the process ends. galaxy-vita does this because a
  `sceNetTerm` left its other network users with a dead stack.

## 4. Non-blocking UDP

```
s = sceNetSocket("mp", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, SCE_NET_IPPROTO_UDP);      // net.h:221
int on = 1;
sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO,      &on, sizeof on);         // common/net.h:322
sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &on, sizeof on);         // common/net.h:307
sceNetBind / sceNetSendto / sceNetRecvfrom                                              // net.h:223, 233, 230
```

- `SceNetSockaddrIn` is 16 bytes: `sin_len` (set to 16), `sin_family`, `sin_port`, `sin_addr`, `sin_vport`
  (`common/net.h:424`, 0 for normal UDP), `sin_zero[6]`. Port and address in network order.
- **Errors are the return value**, `0x80410100 | errno`, not -1. "Nothing waiting" is `SCE_NET_ERROR_EAGAIN` =
  `EWOULDBLOCK` = 0x80410123. `sceNetErrnoLoc()` exists too (`net.h:263`).
- Loop on receive until EAGAIN once per tick. Treat EAGAIN on send as a lost packet.
- Others to handle: EINTR ..104, EBADF ..109, EADDRINUSE ..130, ENETDOWN ..132, ENETUNREACH ..133, ENOBUFS ..137,
  ECONNREFUSED ..13D, EHOSTUNREACH ..141, and the Vita-only EADHOC 0x804101A0, EDISABLEDIF 0x804101A1,
  ERESUME 0x804101A2 (`common/net.h:111-113`; meaning only from the names), ENOTINIT ..1C8, ENOLIBMEM ..1C9.
- Do not `sceNetConnect` a UDP socket and then `sendto`: the stack refuses it [C, halo-ce-vita].
- Keep a datagram under about 1400 bytes; fragmentation was not verified.
- Port 8730 for our host: the original server binds it (server.bb:572). An original client binds any free port
  (server.bb:122) and sends to 8730 (server.bb:139), so our host answers to the source address and port it received from.

**Broadcast.** Send to 255.255.255.255 and to the subnet broadcast `ip | ~mask`; gitsfa-vita sends both. Access points
with client isolation drop both, so manual IP entry stays needed. The original game has no answer to a discovery packet
that this lane verified; discovery is for our own hosts.

**Own address.** `sceNetCtlInetGetInfo(code, SceNetCtlInfo *)` (`netctl.h:113`), a 0x100-byte union.
`SCE_NETCTL_INFO_GET_IP_ADDRESS` = 15 and `GET_NETMASK` = 16 return **text** in `char[16]`; convert with `sceNetInetPton`.

## 5. Names without blocking

`sceNetResolverCreate(name, NULL, 0)`, `sceNetResolverStartNtoa(rid, host, &addr, timeout, retry, flags)`,
`sceNetResolverGetError`, `sceNetResolverAbort`, `sceNetResolverDestroy` (`net.h:199-204`).

- With flags 0 it blocks. Run it on its own thread; 64 KiB of stack is plenty by our other threads [G].
- To cancel: `sceNetResolverAbort(rid, 0)` from another thread, then join. Destroy after the thread ends.
- `SCE_NET_RESOLVER_ASYNC` = 1 exists, but its completion rules are undocumented. Do not use it.
- Units of `timeout`: not stated in the header; microseconds is an assumption.
- Results: ENODNS 0x804101E1, ETIMEDOUT ..1E2, ENOHOST ..1E6, ENORECORD ..1E9.
- Resolve once per session, keep the address. `platform::Thread` (`src/platform/thread.cpp:29`) fits.

## 6. Wi-Fi state

- Poll `sceNetCtlInetGetState(&state)` (`netctl.h:114`) about once a second. 0 disconnected, 1 connecting,
  2 finalizing, 3 connected.
- A callback exists (`sceNetCtlInetRegisterCallback`, `netctl.h:117`). It runs only from `sceNetCtlCheckCallback()`
  (`netctl.h:108`) [G]. Polling needs less. `sceNetCtlInetGetResult(event, &err)` gives the reason.
- Reasons named only in Vita3K, not in the SDK: 0x8041210D disconnected for ad-hoc use, 0x80412112 flight mode,
  0x80412113 Wi-Fi off, 0x80412114 Wi-Fi in ad-hoc use, 0x80412117 beacon lost, **0x80412118 disconnected for suspend**,
  0x80412119 communication id does not exist, 0x8041211E PSP ad-hoc join timeout.
- Compare the IP again after each reconnect: DHCP may have changed it.
- Forbid multiplayer entry when the state is not 3 and say so on screen. No system dialog is needed for LAN.

## 7. Suspend, resume and the PS button

What the port already has: `Lifecycle` registers a power callback (`src/platform/runtime.cpp:65-75`) and `Poll` turns it and
the app events into pause and resume (`runtime.cpp:94-155`).

| Event | Signal | Sockets |
|---|---|---|
| PS button, LiveArea on top | `SCE_APPMGR_SYSTEMEVENT_ON_DEACTIVATE` or `isSystemUiOverlaid` | app stops running normally; see below |
| back to the game | `ON_ACTIVATE` or `ON_RESUME` | state unknown, test the link |
| sleep | `SCE_POWER_CB_SYSTEM_SUSPEND` 0x10000 | Wi-Fi goes down |
| wake | `SCE_POWER_CB_SYSTEM_RESUME` 0x40000 | Wi-Fi reconnects some seconds later |

(`common/power.h:33-38`; an app may use only the bits of mask 0x00361180, `:48`. That mask has `APP_RESUME` 0x200000 but
not `APP_SUSPEND` 0x400000.)

- **Documented:** the event names; the error names ERESUME and "disconnected for suspend". Nothing says what a UDP socket
  returns after wake, or how long threads run behind the LiveArea. Web search found nothing either.
- **Design for the worst case:** the process is frozen and sends nothing while away. The peers must have a time-out.
- The suspend callback comes on a thread that polls callbacks. Do not count on a "goodbye" packet leaving. Try it, never need it.
- **On resume, always:** close the socket, wait for state 3 (limit about 15 s), read the IP, open and bind again, then
  rejoin with a session token. In ad-hoc the group is probably gone: end the session and return to the menu.
- A host that sleeps ends the session for everybody. The game cannot pause for one player in multiplayer.
- Automatic sleep: `KeepScreenAwake()` (`src/platform/runtime.h`) already ticks. Keep calling it in lobbies too.
- **Clocks against Wi-Fi.** `scePowerSetUsingWireless(SceBool)` and `scePowerGetUsingWireless()` exist (`psp2/power.h`).
  From memory, not from a source read here: the system ties the highest CPU clock to Wi-Fi being unused. Whether our
  D-108 profiles and the radio work together is not verified. Read the clocks back with Wi-Fi and ad-hoc active (R13).

## 8. System dialogs (netcheck, keyboard)

Common rules:

- One common dialog at a time (`SCE_COMMON_DIALOG_ERROR_BUSY` 0x80020401).
- `sceAppUtilInit` first (we have it, `src/platform/app_util.cpp:17`). gitsfa-vita saw the ad-hoc dialog fail with
  0x80100601 (AppUtil not initialised) without it.
- `sceCommonDialogSetConfigParam` before the first dialog. `message_dialog.cpp:20-23` does this.
- The frame must be drawn with `vglSwapBuffers(GL_TRUE)` while it is up. Today only
  `src/engine/render/boot_renderer.cpp:36` does; `scene_renderer.cpp:659, 1458, 1525` pass `GL_FALSE`. **The menu renderer needs a
  "dialog open" flag.** Without it the dialog is never drawn and never ends.
- Our game must ignore the pad while a dialog is open.
- Life cycle: Init, poll GetStatus each frame (0 none, 1 running, 2 finished), GetResult, Term.

**Keyboard** (`psp2/ime_dialog.h`): `sceImeDialogParamInit`, then `sceImeDialogInit/GetStatus/GetResult/Term`.
`SceImeDialogParam` 0xA8, result 0x24 bytes. Text is **UTF-16**: `title` (max 128), `initialText`, `inputTextBuffer` of
`maxTextLength + 1` (max 2048). `type`: `BASIC_LATIN` 1 for names and room codes, `EXTENDED_NUMBER` 3 for an IP
(whether it offers a dot: not verified). `dialogMode = WITH_CANCEL` 1. Accept only `button == ENTER` (2). The buffers must
stay alive until Term. The original protocol's player name needs a filter to its own character set.

**Netcheck for LAN or internet:** the PSN modes want a PSN account. Do not use them.

## 9. Ad-hoc

### 9.1 Three stacks exist

| Stack | Addressing | Way in | State for homebrew |
|---|---|---|---|
| A. `ScePspnetAdhoc` (PDP, PTP) | MAC + port | netcheck `PSP_ADHOC_CONN` 5, `CREATE` 6, `JOIN` 7 | used by vitaQuake, VitaShell, ONElua, others |
| B. Vita native: `sceNetCtlAdhoc*` + `SCE_NET_SOCK_DGRAM_P2P` | IP + port 3658 + virtual port | netcheck `ADHOC_CONN` 1 with an NP communication id | no homebrew found using it |
| C. `SceNetAdhocMatching` | on top of B | as B | not needed |

**B in detail.** `SCE_NET_SOCK_DGRAM_P2P` = 6 (`common/net.h:332`). `sin_port` is `SCE_NET_ADHOC_PORT` 3658
(`common/net.h:400`), `sin_vport` picks the endpoint. Peers come from `sceNetCtlAdhocGetPeerList` (linked list of 8-byte
`{next, inet_addr}`), own address from `sceNetCtlAdhocGetInAddr`. The attraction: same socket calls as LAN.
The risk: the mode takes an NP communication id, and our `param.sfo` sets `ATTRIBUTE` bit 0x8000 "no communication zone"
(`CMakeLists.txt:417-419`). Vita3K knows the error "communication id does not exist". That it fails for homebrew is a guess,
but nobody was found to have shown that it works. A P2P socket without the dialog has no ad-hoc interface to use.

### 9.2 Calls of stack A

| Call | Notes |
|---|---|
| `sceNetAdhocInit(void)` | `pspnet_adhoc.h:123`. Already up: 0x80410713 |
| `sceNetAdhocctlInit(&id)` | `pspnet_adhocctl.h:74`. `SceNetAdhocctlAdhocId` 0x10: `type`, `data[9]`, padding. Already: 0x80410B07 |
| `sceNetCheckDialogInit(&param)` | `netcheck_dialog.h:111`. `SceNetCheckDialogParam` 0xE0 |
| `sceNetAdhocctlGetEtherAddr(&mac)` | `pspnet_adhocctl.h:82`. Own MAC, after the dialog |
| `sceNetAdhocPdpCreate(&mac, port, bufsize, 0)` | `pspnet_adhoc.h:130`. Returns the id |
| `sceNetAdhocPdpSend(id, &mac, port, data, len, timeout, flag)` | `:131`. MAC FF:FF:FF:FF:FF:FF is broadcast |
| `sceNetAdhocPdpRecv(id, &mac, &port, buf, &len, timeout, flag)` | `:132`. `len` in: capacity, out: size. Return is 0 or error |
| `sceNetAdhocctlGetPeerList(&buflen, buf)` | `pspnet_adhocctl.h:77`. NULL buffer asks for the size. Entry 0x98 bytes |
| `sceNetCtlAdhocGetState(&state)` | `netctl.h:122`. 0 = the group is gone |
| `sceNetCtlAdhocDisconnect()` | `netctl.h:123`. Leaves the group |
| `sceNetAdhocPdpDelete(id, 0)`, `sceNetAdhocctlTerm()`, `sceNetAdhocTerm()` | teardown |

- `SCE_NET_ADHOC_F_NONBLOCK` = 1. Empty: `WOULD_BLOCK` 0x80410709; a timed call: `TIMEOUT` 0x80410715.
- Other errors that end the link: `NOT_CONNECTED` ..70B, `DISCONNECTED` ..70C, `SOCKET_DELETED` ..707.
- **Largest datagram without fragments: 1444** (`SCE_NET_ADHOC_PDP_MFS`, `pspnet_adhoc.h:119`). Stay under it.
- PDP is like UDP: may lose packets. Order and duplicates: not documented.
- The peer entry has a 128-byte nickname, MAC and `lastRecv`. `next` is a pointer into the buffer. ONElua reads the
  result as an array of `buflen / 0x98`.
- `GetPeerInfo`, `GetAddrByName`, `GetNameByAddr`, `GetParameter` (channel, group name) are extra; use `GetParameter` in the log only.

### 9.3 What working homebrew passes

| Project | Id type | Id | Group | Mode | Dialog time-out | PDP |
|---|---|---|---|---|---|---|
| vitaQuake | RESERVED 1 | `QUAK00001` | all zero | CONN | 0 | port variable, 0x2000 |
| VitaShell | not checked | its title id | all zero | CONN one side, JOIN other | 0 / 60 s | PTP, not PDP |
| ONElua | RESERVED 1 | title id | all zero | caller picks | 0 / 10 s | PTP |
| gitsfa-vita | RESERVED 1 | `GITS00001` | all zero | CONN | 0 | 0x4747, 0x8000 |
| halo-ce-vita | RESERVED 1 | `HCEV00001` | zero or name | CONN | 0 | 0x8000 |
| galaxy-vita | RESERVED 1 | `SMGV00001` | `SMGMP001` | CONN | 60 s | 19021, 65536 |
| vril-engine | PRODUCT 0 | own | own | CONN | 10 s | not checked |

All fill `npCommunicationId.data` with the same 9 characters, `term = 0`, `num = 0`. So RESERVED, CONN and a zero group is
the most travelled path. CONN joins the group or makes it if nobody has [C, a comment in halo-ce-vita].

### 9.4 Known traps

1. **Port byte order is unclear.** vitaQuake creates with a host-order port and broadcasts to an `htons` port. Use a port
   that reads the same both ways, as gitsfa-vita does. Do not filter on the source port.
2. halo-ce-vita guards against a timed receive that returns at once (suspected, not shown). Use non-blocking calls only, from our tick.
3. Two consoles may each make their own group and not see each other (galaxy-vita warns after 30 s). [2V]
4. Teardown calls may fail once the group is lost. Log and go on; never loop on them.
5. A single odd receive error should not end the link; check `sceNetCtlAdhocGetState` once a second, two misses in a row.
6. The first byte of a sender's MAC may differ from the peer list (galaxy-vita checks for it, not shown to happen).
   Reply to the MAC taken from the received packet.
7. Flight mode or Wi-Fi off: the dialog handles it in its own words [G].

### 9.5 Vita3K

Current Vita3K finishes the PSP ad-hoc dialog modes at once with OK as a stub, and emulates only mode 1
(`SceCommonDialog.cpp`, `sceNetCheckDialogInit`). Our ad-hoc path cannot be tested there. LAN UDP can.

## 10. Recommendation: one ad-hoc design

**Stack A, PDP only, through the netcheck dialog in `PSP_ADHOC_CONN`. No second path (D-015).**

1. Enter Multiplayer, Ad-hoc: load both modules, `sceNetInit`, `sceNetCtlInit`, `sceNetAdhocInit`.
2. `sceNetAdhocctlInit` with type RESERVED, id `DAVG00087`.
3. Dialog: mode 5, group all zero, communication id `DAVG00087`, `timeoutUs` 60 s. Both players do the same.
4. Result OK: read own MAC; `PdpCreate(mac, 0x2222, 0x8000, 0)`. 0x2222 is 8738 in both byte orders.
5. The host broadcasts a small beacon twice a second (magic, protocol version, name, players, area). A client lists beacons
   and sends a join by unicast. Do not depend on the system peer list; it is for the log.
6. Send and receive non-blocking in the simulation tick. Header plus data at most 1400 bytes on every transport.
7. Leave: `PdpDelete`, `sceNetCtlAdhocDisconnect`, `AdhocctlTerm`, `AdhocTerm`. Keep `sceNet` up.
8. Sleep or a lost group: end the session, show the reason, back to the menu.

**Transport interface.** An address is 8 opaque bytes (IPv4 + port, or MAC + port); `Open`, `Close`, `Send`, `Broadcast`, `Recv`,
`Self`. UDP and PDP are two transports for two features (LAN and ad-hoc), chosen by the player in the menu. That is not
a fallback: neither replaces the other when it fails. The owner should confirm this reading of D-015.

The session above it must not store IP addresses. An original client cannot join ad-hoc: it needs UDP and an IP.
Remote play cannot run during ad-hoc.

The sources in section 12 were read only; several are GPL. Write our code from the headers and this table, do not copy.

## 11. Risks and the test plan

| # | Risk | Cheap test |
|---|---|---|
| R1 | Our id `DAVG00087` with RESERVED is refused by `AdhocctlInit` or the dialog | one Vita, log codes |
| R2 | Dialog not drawn or freezes our renderer | one Vita |
| R3 | The two consoles land in different groups | two Vitas, start together and 20 s apart |
| R4 | Broadcast PDP does not arrive, or port order is wrong | two Vitas, count beacons |
| R5 | Loss, delay, jitter at 20 to 60 packets a second | two Vitas, sequence numbers, 1 m and 10 m |
| R6 | More than two players | three Vitas; the group's limit is not verified |
| R7 | Wi-Fi does not come back after leaving ad-hoc | one Vita: ad-hoc, leave, then LAN |
| R8 | Socket after sleep and after the PS button | one Vita and a PC sending UDP: log each return code |
| R9 | How long threads run behind the LiveArea | same set-up: PC logs when packets stop |
| R10 | Broadcast blocked by the access point | manual IP always available |
| R11 | Network pool or buffer too small | log `sceNetGetStatisticsInfo` |
| R13 | The D-108 clocks drop, or Wi-Fi fails, when both are in use | one Vita: log the four clocks during play on LAN |
| R12 | Memory and CPU cost of the modules | not verified; compare the memory log before and after |

**Do first:** a small ad-hoc probe screen for R1 to R5 and R7 to R9, before the ad-hoc session code is written.
R1, R2, R7, R8, R9 and R13 need one console. R3 to R5 need two.

## 12. Sources and what was not verified

Read on 2026-12-26 at HEAD, nothing added to the repo:
[vitaQuake](https://github.com/Rinnegatamante/vitaQuake) (`source/menu.c`, `source/net_adhoc_psp2.c`),
[VitaShell](https://github.com/TheOfficialFloW/VitaShell) (`netcheck_dialog.c`, `adhoc_dialog.c`, `main_context.c`),
[ONEluaVita](https://github.com/esmjanus/ONEluaVita) (`modules/adhoc/main.c`),
[gitsfa-vita](https://github.com/arielxflores/gitsfa-vita) (`engine/src/net_tr.h`),
[halo-ce-vita](https://github.com/ChupathingyCE/halo-ce-vita) (`port/vita/host/vita_net.c`),
[galaxy-vita](https://github.com/CBOC-Vita-Lab/galaxy-vita) (`net/src/vlink_vita_radio.cpp`),
[vril-engine](https://github.com/nzp-team/vril-engine) (`source/platform/psp2/sys_psp2.c`),
[Vita3K](https://github.com/Vita3K/Vita3K) (`SceCommonDialog.cpp`, `SceNetCtl.cpp`, `p2psocket.cpp`).

Not verified: any behaviour on our console; whether these projects' ad-hoc works today with two Vitas (vitaQuake is named as
working on hardware by two of the others; galaxy-vita's own comments still list open questions); firmware differences;
the group's player limit; range and rate; whether PSP or PS TV can join; resolver units; pool alignment;
stack B with a homebrew id.
