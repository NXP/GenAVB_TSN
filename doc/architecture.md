Stack architecture {#architecture}
==================================

This page describes the OS independent architecture of the GenAVB/TSN stack:
how the code is layered, how protocol components are structured, and which
services they share.

Platform specific details are documented separately:
\if RTOS
see @subpage rtos_architecture for the RTOS implementation.
\endif
\if LINUX
see @subpage platform_linux for the Linux implementation.
\endif

It is aimed at readers who need to understand or modify the stack itself. Users
who only need to write an application against the stack should start from the
[public API](@ref library) and the [Initialization](@ref init) API.

# Design principles

- **One protocol implementation for all platforms.** The protocol state machines
  are written once, in OS independent code, and are shared by all supported
  platforms.
- **All OS dependencies behind an abstraction layer.** Components never call
  the OS directly; they use the interfaces declared in `os/`, which each
  platform implements in its own directory.
- **One execution context per component, driven by events.** A component owns an
  event queue and processes one event at a time, which serializes its internal
  state without requiring locks.
- **Compile time configuration.** Components, features and platform parameters
  are selected at build time so that only what is needed is linked in.

# Layered view

Each layer only depends on the layer below it.

```
+---------------------------------------------------------------+
|  Application                                                  |
+---------------------------------------------------------------+
|  Public API              include/genavb, include/<os>/_os      |
+---------------------------------------------------------------+
|  API layer               api/, api/<os>                        |
+---------------------------------------------------------------+
|  Protocol components     gptp/ srp/ avtp/ avdecc/ maap/        |
|                          hsr/ management/                      |
+---------------------------------------------------------------+
|  Common services         common/  (log, timer, ipc, srp,       |
|                          fqtss, stats, managed objects...)     |
+---------------------------------------------------------------+
|  OS abstraction (OSAL)   os/ (interface) + linux/ | rtos/      |
+---------------------------------------------------------------+
|  Operating system, network drivers, hardware                   |
+---------------------------------------------------------------+
```

# Directory layout

| Directory | Role |
| --------- | ---- |
| `include/genavb` | OS independent public API headers. |
| `include/linux/_os`, `include/rtos/_os` | Platform specific parts of the public API. |
| `api/` | Implementation of the public API. `api/linux` and `api/rtos` hold the platform specific parts, including `genavb_init()` / `genavb_exit()`. |
| `gptp/` | IEEE 802.1AS time synchronization: BMCA, port / site / media-dependent state machines, clock adjustment. |
| `srp/` | Stream Reservation Protocol: MRP base, MSRP, MVRP, MMRP and their attribute maps. |
| `avtp/` | AVTP streaming: stream handling, format encapsulation (61883/IIDC, AAF, CVF, CRF, ACF), clock domains and media clock grids. |
| `avdecc/` | IEEE 1722.1 device discovery, enumeration and control: ADP, ACMP, AECP, AEM entity model, IEEE and Milan variants. |
| `maap/` | MAAP dynamic multicast address allocation. |
| `hsr/` | High-availability Seamless Redundancy support. |
| `management/` | MAC service and management of the network interfaces. |
| `common/` | Services shared by all components: logging, timers, IPC framing, hashing, statistics, filters, FQTSS, SRP helpers, managed objects. |
| `os/` | OS abstraction *interface* only: `net.h`, `clock.h`, `timer.h`, `ipc.h`, `media.h`, `fdb.h`, `vlan.h`, `psfp.h`, ... |
| `linux/`, `rtos/` | Platform implementations of the OS abstraction interface. |
| `public/` | Helpers usable by both the stack and the application (`sr_class`, `qos`, AEM helpers). |
| `apps/` | Reference applications and tools. |
| `configs/` | Predefined feature sets selecting the `CONFIG_GENAVB_TSN_*` options. |
| `doc/` | This documentation. |

# Component model

Every protocol component is compiled in only when its `CONFIG_GENAVB_TSN_*`
option is enabled, and exposes the same pair of entry points:

- `<component>_task_init(struct <component>_config *cfg)` - creates the
  component context and its execution context, applies the configuration, and
  returns an opaque handle.
- `<component>_task_exit(void *handle)` - stops the component and releases the
  context.

`genavb_init()` calls these in a fixed order and stores the handles in
`struct genavb_handle`; `genavb_exit()` releases them in the reverse order. Each
step has a matching error path, so a failure during initialization unwinds
exactly the resources that were already acquired.

## Configuration structures

Each component is configured through its own structure (`struct fgptp_config`,
`struct srp_config`, `struct avtp_config`, `struct avdecc_config`,
`struct maap_config`, `struct hsr_config`, `struct management_config`), all
grouped in `struct genavb_config`.

The application retrieves the built-in defaults with
`genavb_get_default_config()`, modifies the fields it cares about, and installs
the result with `genavb_set_config()` before calling `genavb_init()`. Components
range-check their configuration at startup and clamp out-of-range values instead
of rejecting them.

## Event driven execution

A component does not poll and does not block on I/O. It waits on its event
queue and dispatches one event at a time:

| Event | Meaning |
| ----- | ------- |
| `EVENT_TYPE_NET_RX` | Frames are available on a receive socket. |
| `EVENT_TYPE_NET_TX_TS` | Transmit timestamps are available. |
| `EVENT_TYPE_TIMER` | An OS timer expired; handled by `os_timer_process()`. |
| `EVENT_TYPE_IPC` | An IPC message was received; handled by `ipc_rx()`. |
| `EVENT_TYPE_MEDIA` | Media data is available (AVTP only). |

Because the events of a component are serialized, its internal state is only
ever touched by one context and needs no lock.

# OS abstraction layer

The `os/` directory declares the only services a component may use. Each
platform provides its own implementation of these interfaces.

| Interface | Provides |
| --------- | -------- |
| `os/net.h` | Sockets, receive and transmit descriptors, logical ports, port status. |
| `os/clock.h` | Software clock domains and time conversion. |
| `os/timer.h` | Periodic and one-shot timers delivered as events. |
| `os/ipc.h` | Message channels between components and applications. |
| `os/media.h`, `os/media_clock.h` | Media data queues and media clock generation / recovery. |
| `os/fdb.h`, `os/vlan.h`, `os/psfp.h`, `os/scheduled_traffic.h`, `os/frame_preemption.h`, `os/frer.h`, `os/dsa.h`, `os/stream_identification.h` | Bridge and TSN hardware configuration. |
| `os/log.h`, `os/stdlib.h`, `os/string.h`, `os/assert.h` | Logging and basic runtime helpers. |

## Clock model

Time is always expressed in a clock domain identified by an `os_clock_id_t`
(`os/clock.h`): the monotonic system clocks, the local and gPTP clocks per
interface and gPTP domain, the media clock domains, and the AVTP media clock
aliases. Conversion between domains is explicit, so a timestamp is never used in
the wrong domain: gPTP steers its target clock, AVTP works in the stream media
clock domain, and the application uses the clock API to relate both to its own
time base.

# IPC service

Components and applications exchange messages through the IPC service, whose
interface and channel identifiers are defined in `common/ipc.h`.

Channels are identified by `ipc_id_t` values, always declared in groups of
three: one for commands (application to component), one for indications and
asynchronous responses (component to application), and one for synchronous
responses. Only the channels of the enabled components are instantiated.

Three channel types are supported:

- `IPC_TYPE_SINGLE_READER_WRITER` - one reader and one writer.
- `IPC_TYPE_MANY_READERS` - one writer, several readers; the writer can send to
  all readers (indications) or to a single reader (responses).
- `IPC_TYPE_MANY_WRITERS` - one reader, several writers.

IPC is the transport used by the [Control](@ref control_usage) API, so an
application can drive gPTP, SRP, MAAP, AVDECC and clock domain functionality
without being linked into the stack execution contexts.

# Stream reservation and shaping

Stream classes, their measurement intervals and their bandwidth accounting are
described once in `public/sr_class.c` and shared by SRP, AVTP and the transmit
path. FQTSS (`common/fqtss.c`) keeps track of the bandwidth reserved per traffic
class and per port, and is the point where the reservation made by SRP is turned
into a transmit shaping configuration.

# Management and statistics

`common/managed_objects.c` implements the managed object tree used to read and
write protocol variables at runtime (for example the gPTP managed objects in
`common/managed_objects_gptp.h`). `common/stats.c` provides the counter and
histogram primitives that every component uses to expose its statistics.

# Build time configuration

The set of compiled components is selected by the `CONFIG_GENAVB_TSN_*` options.
Ready-to-use profiles are provided in `configs/`, for example:

| Profile | Content |
| ------- | ------- |
| `endpoint_avb.cmake` | AVTP, AVDECC, MAAP, gPTP, SRP, management, socket, QoS. |
| `endpoint_tsn.cmake` | gPTP, SRP, management, socket. |
| `endpoint_avb_tsn.cmake` | Union of the AVB and TSN endpoint profiles. |
| `bridge.cmake`, `bridge_dsa.cmake` | Bridge configurations. |
| `hybrid_avb.cmake`, `hybrid_tsn.cmake` | Combined endpoint and bridge configurations. |

Platform and board parameters are provided on top of that profile by the
platform specific configuration described in the platform architecture pages.
