RTOS stack architecture {#rtos_architecture}
============================================

This page describes the RTOS specific parts of the GenAVB/TSN stack
architecture: the tasks that are created, how they are scheduled, how the
networking service is organized, and how the stack is brought up and torn down
on an RTOS platform.

The OS independent architecture, common to all platforms, is described in
@ref architecture. That page should be read first: the layering, the component
model and the event driven execution model described there are not repeated
here.

# Tasks

On RTOS, each component and each internal service runs in its own task, created
with `rtos_thread_create()`. Priorities and stack depths are compile time
constants defined in `rtos/include/osal/config.h`, with the data path task
parameters in `rtos/net_task.c`.

| Task | Created by | Priority | Stack depth |
| ---- | ---------- | -------- | ----------- |
| net tx | `net_task_init()` | `RTOS_MAX_PRIORITY - 2` | `RTOS_MINIMAL_STACK_SIZE + 256` |
| net rx | `net_task_init()` | `RTOS_MAX_PRIORITY - 4` | `RTOS_MINIMAL_STACK_SIZE + 150` |
| AVTP | `avtp_task_init()` | `AVTP_CFG_PRIORITY` (`RTOS_MAX_PRIORITY - 6`) | `AVTP_CFG_STACK_DEPTH` |
| hr timer | `hr_timer_init()` | `RTOS_MAX_PRIORITY - 6` | `RTOS_MINIMAL_STACK_SIZE + 64` |
| gPTP | `gptp_task_init()` | `GPTP_CFG_PRIORITY` (`RTOS_MAX_PRIORITY - 8`) | `GPTP_CFG_STACK_DEPTH` |
| SRP | `srp_task_init()` | `SRP_CFG_PRIORITY` | `SRP_CFG_STACK_DEPTH` |
| AVDECC | `avdecc_task_init()` | `AVDECC_CFG_PRIORITY` | `AVDECC_CFG_STACK_DEPTH` |
| MAAP | `maap_task_init()` | `MAAP_CFG_PRIORITY` | `MAAP_CFG_STACK_DEPTH` |
| management | `management_task_init()` | `MANAGEMENT_CFG_PRIORITY` | `MANAGEMENT_CFG_STACK_DEPTH` |
| HSR | `hsr_task_init()` | `HSR_CFG_PRIORITY` | `HSR_CFG_STACK_DEPTH` |
| time keeping | `os_clock_init()` | `RTOS_MAX_PRIORITY - 8` | `RTOS_MINIMAL_STACK_SIZE` |
| media clock | `mclock_init()` | `MCLOCK_TASK_PRIORITY` | `MCLOCK_TASK_STACK_DEPTH` |
| phy | `phy_init()` | 1 | `RTOS_MINIMAL_STACK_SIZE + 128` |
| stats | `stats_task_init()` | `STATS_CFG_PRIORITY` (1) | `STATS_CFG_STACK_DEPTH` |

All priorities are expressed relatively to `RTOS_MAX_PRIORITY`, so that the
ordering is preserved whatever the RTOS priority range is. The ordering is
deliberate:

- the data path (net tx above net rx) preempts everything else, so that the
  125 us transmit and receive processing is never delayed by protocol
  processing;
- AVTP runs above the control protocols, because it has per-packet deadlines;
- gPTP, SRP, AVDECC, MAAP, management and HSR share the same priority, four
  levels below net rx (`GPTP_CFG_PRIORITY` is documented as
  `NET_RX_PRIORITY - 4`), since none of them is on a hard deadline;
- the phy and stats tasks run at the lowest priority, so that link polling and
  counter dumping never disturb traffic.

## Event queues

Each task owns an `rtos_mqueue_t` sized at compile time
(`<COMPONENT>_CFG_EVENT_QUEUE_LENGTH`, `NET_RX_EVENT_QUEUE_LENGTH`,
`NET_TX_EVENT_QUEUE_LENGTH`, all 16 by default). The gPTP queue is scaled by the
number of ports (`GPTP_CFG_EVENT_QUEUE_LENGTH * cfg->port_max`).

The queue storage is not allocated by the RTOS: the buffer is embedded in the
task context (for example `net_rx_ctx.queue_buffer`) or allocated together with
the component context in a single `rtos_malloc()` (see `gptp_ctx_alloc()`). This
keeps the number of dynamic allocations low and bounded at initialization time.

## Task startup handshake

Because a component task performs part of its own initialization, `*_task_init()`
does not return until the task has reported its status. The task signals an
`rtos_event_group_t` with a success or error bit, and `*_task_init()` blocks on
`rtos_event_group_wait()`:

```c
if (rtos_thread_create(&ctx->task, GPTP_CFG_PRIORITY, 0, GPTP_CFG_STACK_DEPTH,
                       GPTP_TASK_NAME, &gptp_task, ctx) < 0)
	goto err_task_create;

bits = rtos_event_group_wait(&ctx->event_group,
                             GPTP_TASK_SUCCESS | GPTP_TASK_ERROR, false,
                             RTOS_WAIT_FOREVER);
if (bits & GPTP_TASK_ERROR)
	goto err_event_group;
```

This makes `genavb_init()` fully synchronous: when it returns, every enabled
component is running and operational.

# Networking service

The RTOS networking service is implemented in `rtos/` and is built around two
data-path tasks plus a periodic timer, instead of relying on an OS network
stack.

## Periodic timer

`net_timer_create()` installs a single timer with a period of
`NET_RX_TX_PERIOD` (125 us). Its interrupt handler `net_timer()` does no
processing; it only posts events from ISR context and yields:

- `EVENT_QOS_SCHED` to the net tx queue (`net_tx_qos_sched()`),
- `EVENT_RX_TIMER` to the net rx queue (`net_rx_timer()`),
- a media clock interrupt notification (`mclock_interrupt()`),
- then `rtos_yield_from_isr()` so that the woken task runs immediately.

The timer is created on the best clock available, falling back in order:
`OS_CLOCK_SYSTEM_MONOTONIC_1` with recovery, `OS_CLOCK_SYSTEM_MONOTONIC` with
recovery, then `OS_CLOCK_SYSTEM_MONOTONIC` without recovery.

## net rx task

On each `EVENT_RX_TIMER`, `net_rx_task()`:

1. advances its software time by `NET_RX_TX_PERIOD`;
2. for every non-bridge port that is link up, polls the receive queues from the
   highest queue index down, up to `CFG_NET_RX_PACKETS` frames per tick
   (`port_rx()`);
3. polls the bridge ports (`bridge_rx()`, `NET_RX_BRIDGE_PACKETS` frames);
4. runs `socket_poll_all()` to deliver buffered frames to the sockets.

The same task also handles `EVENT_PHY_UP` / `EVENT_PHY_DOWN` (calling
`port_up()` / `port_down()`, and flushing the receive path on link down) and the
RX-side control events `EVENT_SOCKET_BIND`, `EVENT_SOCKET_UNBIND`,
`EVENT_SOCKET_OPT` and `EVENT_SOCKET_CALLBACK`.

The number of frames processed per tick and the tick period itself are board
tunable through `BOARD_NET_RX_PACKETS` and `BOARD_NET_RX_PERIOD_MULT`
(see @ref compile_configuration).

## net tx task

`net_tx_task()` handles `EVENT_QOS_SCHED` by running the software transmit
scheduler (`port_scheduler_event()`) and then reclaiming transmit descriptors
(`net_tx_cleanup()` / `bridge_tx_cleanup()`). It also handles the TX-side control
events `EVENT_SOCKET_CONNECT`, `EVENT_SOCKET_DISCONNECT`, `EVENT_SR_CONFIG` and
`EVENT_SOCKET_CALLBACK`.

## phy task

`rtos/net_phy.c` runs a low priority task that polls the PHYs every
`PHY_TASK_PERIOD_MS` (100 ms) and translates link changes into `EVENT_PHY_UP` /
`EVENT_PHY_DOWN` events, posted to *both* net tasks so that each keeps its own
view of the link state.

## Concurrency and locking

The RTOS concurrency model around `struct net_port` - the serialized data-path
tasks, the message passing used by the control path, the per-queue TX mutex and
the per-port config mutex - is documented in its own page: see
@subpage rtos_locking.

## Ports and drivers

Two levels of port abstraction are used:

- `struct net_port` (`rtos/net_port.h`) is a physical port. It holds the driver
  operations (`struct net_port_drv_ops`), the transmit queue configuration, the
  hardware and software clocks, the per-queue statistics and the locks.
- `struct logical_port` (`rtos/net_logical_port.h`) is the port identifier used
  by the components and by the application. It points to its physical port
  through `port->phys` and flags whether it belongs to a bridge or to an
  endpoint.

`struct net_port_drv_ops` is what isolates the SoC specifics: frame read and
send, transmit cleanup, link up and down, transmit queue and idle slope
configuration, scheduled traffic, frame preemption, FDB, VLAN, PSFP, stream
identification and statistics. Each supported controller provides its own
implementation:

| Driver | Files |
| ------ | ----- |
| ENET, ENET 1G | `net_port_enet.c`, `net_port_enet_stats.c` |
| ENET_QOS | `net_port_enet_qos.c`, `net_port_enet_qos_stats.c` |
| ENETC endpoint / pseudo endpoint | `net_port_enetc_ep.c` |
| NETC switch | `net_port_netc_sw.c`, `net_port_netc_sw_dsa.c`, `net_port_netc_sw_frer.c` |
| NETC PSFP / stream identification | `net_port_netc_psfp.c`, `net_port_netc_stream_identification.c` |
| MDIO | `net_port_enet_mdio.c`, `net_port_enet_qos_mdio.c`, `net_port_netc_mdio.c` |
| 1588 timers | `net_port_netc_1588.c` |

## Buffers

Network buffers are taken from a dedicated allocator (`rtos/net_allocator.c`)
rather than from the RTOS heap, with a fixed `NET_ALLOC_ALIGNMENT` of 64 bytes so
that descriptors and payloads are cache-line aligned for the DMA engines. IPC
messages use allocation sizes aligned with the network ones
(`IPC_BUF_SIZE`, `IPC_BUF_SIZE_LOW` in `rtos/ipc.c`) to limit heap
fragmentation.

## Transmit shaping

The transmit hierarchy is `struct port_qos` -> `struct traffic_class` ->
`struct sr_class` / `struct qos_queue` (`rtos/net_tx.h`). SR classes carry a
software credit based shaper (`struct shaper`) and are scheduled against a gPTP
derived time grid (`struct ptp_grid`, regulated by the PI controller in
`rtos/pi.c`). This is what allows AVB streams to be paced correctly on
controllers without hardware credit based shaping.

# Clocks and timers

RTOS uses a two-level clock model:

- **Hardware clocks** (`struct hw_clock`, `rtos/hw_clock.c`) wrap a free running
  counter provided by the Ethernet controller or by a timer block.
- **Software clocks** (`os_clock_id_t`, `rtos/clock.c`) are derived from a
  hardware clock and carry a ratio and offset adjustment.

Three flags in `rtos/clock.h` describe what a software clock can do:
`OS_CLOCK_FLAGS_HW_RATIO` and `OS_CLOCK_FLAGS_HW_OFFSET` when the corresponding
adjustment is applied in hardware, and `OS_CLOCK_FLAGS_SUPPORTS_REMAP` when the
clock can be remapped to another clock. This is what lets gPTP either steer the
hardware clock directly or keep a software correction on top of it.

A low priority time keeping task (`rtos/clock.c`, period `TK_PERIOD_MS`, 500 ms)
periodically reads the hardware counters so that their wrap-around is detected
before the counter rolls over.

Timer blocks are abstracted by `rtos/hw_timer.c` and implemented on GPT
(`rtos/gpt.c`), TPM (`rtos/tpm.c`), FTM (`rtos/ftm.c`) and STM (`rtos/stm.c`).
On top of them:

- the OS timer interface (`rtos/timer.c`) delivers expiries to the owning task
  as `EVENT_TYPE_TIMER` events, so timer handling stays in task context;
- the high resolution timer task (`rtos/hr_timer.c`) is used when a callback
  must run with minimal latency, above the protocol tasks.

## Media clock

Media clock generation and recovery are RTOS specific
(`rtos/media_clock.c`, `rtos/media_clock_gen_ptp.c`,
`rtos/media_clock_rec_pll.c`). Recovery measures the audio clock with a timer
block captured by stream timestamps (`rtos/gpt_rec.c`, `rtos/tpm_rec.c`) and
feeds a PI loop that tunes the audio PLL (`rtos/imx-pll.c`).

# Initialization and shutdown

On RTOS, `genavb_init()` (`api/rtos/init.c`) first brings up the OS abstraction
layer through `osal_init()`, then starts the component tasks.

`osal_init()` initializes in dependency order:

1. `stats_task_init()` - statistics task,
2. `mclock_init()`, `media_queue_init()` - media clock and media queues,
3. `hw_timer_init()`, `msgintr_init()`, `netc_1588_init()` - timer and interrupt
   infrastructure,
4. `gpt_driver_init()`, `tpm_driver_init()`, `stm_driver_init()`,
   `ftm_driver_init()` - timer blocks,
5. `port_init()`, `bridge_init()` - ports and bridges,
6. `os_clock_init()`, `hr_timer_init()` - software clocks and high resolution
   timers,
7. `net_task_init()`, `port_post_init()` - net tasks, then the port
   configuration that requires them,
8. `ipc_init()`, `fqtss_init()`, `os_random_init()`.

Component tasks are then started in order: management, gPTP, SRP (after
`common_fqtss_init()`), AVTP, AVDECC, MAAP, HSR.

Every step has a matching error label, so a failure unwinds exactly the
resources already acquired. `genavb_exit()` calls the component `*_task_exit()`
functions and then `osal_exit()`, which releases everything in the reverse
order.

# Board configuration

The stack does not probe the hardware: the board description is provided by the
application through a `genavb_sdk.h` header found in the include path. From it,
`rtos/config.h` derives the internal counters such as `CFG_PORTS`
(`BOARD_NUM_PORTS`), `CFG_NUM_PHY`, `CFG_NUM_MDIO`, `CFG_NUM_NETC_EMDIO`,
`CFG_NUM_NETC_PORT_EMDIO` and `CFG_NUM_ENET_QOS_MAC`, defaulting to 0 when the
corresponding `BOARD_*` macro is not defined.

The complete list of board level parameters is documented in
@ref compile_configuration.
