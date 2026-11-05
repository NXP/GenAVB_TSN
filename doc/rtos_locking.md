# RTOS net_port locking {#rtos_locking}

This document describes the concurrency model around `struct net_port`
(see `gen_avb/rtos/net_port.c` and `gen_avb/rtos/net_port.h`).

The design rests on three complementary mechanisms:

- **Two serialized data-path tasks.** The net rx and net tx tasks each
  process one event at a time, so the data path is single-threaded per
  direction and most per-task state needs no lock.
- **Message passing from the control path.** The control path does not
  mutate data-path state directly; it posts events to the rx / tx task
  queues, which provides mutual exclusion without a lock.
- **Two mutexes for the remaining shared state.** A per-queue TX mutex and
  a per-port config mutex guard the accesses that genuinely cross task
  boundaries (the driver transmit path, the link-state transition, and the
  hardware configuration paths).

The sections below describe the mutexes, the threading / message-passing
model, what each lock protects, the lock ordering, and the design
decisions that make the remaining lock-free accesses safe.

## Locks

`struct net_port` carries two kinds of mutex:

- `rtos_mutex_t mutex[MAX_QUEUES]` - one mutex per transmit queue. Referred
  to below as the "per-queue TX mutex". Accessed only through the helpers
  `port_tx_lock()` / `port_tx_unlock()` and the "all" variants
  `port_tx_lock_all()` / `port_tx_unlock_all()`.
- `rtos_mutex_t config_mutex` - one mutex per physical port. Referred to
  below as the "config mutex". Serializes configuration operations that
  reach into the driver / hardware registers.

Both are plain mutexes taken with `RTOS_WAIT_FOREVER` (no trylock, no
timeout).

## Threading model

Two dedicated tasks drive the data path (see `net_task.c`):

- the net rx task, servicing `net_rx_ctx.queue`, and
- the net tx task, servicing `net_tx_ctx.queue`.

Each task is a single loop that blocks on `rtos_mqueue_receive()` and then
dispatches one event at a time. This is the key serialization mechanism:
the data path itself is single-threaded per direction, so the state each
task owns is only ever touched by that one task and needs no lock.

### Control path interacts through message passing

The control path (application / API callers such as `socket_bind()`,
`socket_unbind()`, `socket_connect()`, `socket_disconnect()`,
`socket_set_option()`, `socket_set_callback()` and the SR / QoS config
helpers) does not modify data-path state directly. Instead it packages the
request as an `struct event` and posts it with `rtos_mqueue_send()` to the
appropriate task queue:

- RX-side operations (`EVENT_SOCKET_BIND`, `EVENT_SOCKET_UNBIND`,
  `EVENT_SOCKET_OPT`, `EVENT_SOCKET_CALLBACK`) go to `net_rx_ctx.queue`.
- TX-side operations (`EVENT_SOCKET_CONNECT`, `EVENT_SOCKET_DISCONNECT`,
  `EVENT_SR_CONFIG`, `EVENT_SOCKET_CALLBACK`) go to `net_tx_ctx.queue`.

The receiving task then executes the corresponding `*_event()` handler
(e.g. `socket_bind_event()`, `socket_connect_event()`) in its own context,
interleaved with the data-path events but never concurrently with them.
Because the control request and the data path run in the same thread, the
socket / flow structures they share do not need a lock: the message queue
provides the mutual exclusion. Some control callers additionally wait for
the task to finish (via the port `event_group`, e.g. `PORT_SUCCESS` /
`PORT_TX_SUCCESS`) when they need the result synchronously.

Link state changes come from the phy poll as `EVENT_PHY_UP` /
`EVENT_PHY_DOWN` events, which are posted to *both* tasks. Each task
handles the event in its own context, so port state that is only touched
by a single task does not need a lock (see design decisions below).

## What each lock protects

### Per-queue TX mutex (`mutex[queue]`)

Intended to serialize the driver transmit path for a given queue and to
guard the `port->up` state transition. Held by:

- `port_tx()` - locks `mutex[queue]`, checks `port->up`, calls
  `drv_ops.send_frame()` for the queue, updates `stats[queue]`, unlocks.
- `port_tx_cleanup_queue()` / `port_tx_cleanup()` - lock the queue mutex
  around `drv_ops.tx_cleanup()`.
- `port_up()` / `port_down()` - run in the net rx task and call
  `port_tx_lock_all()` / `port_tx_unlock_all()` to take *every* queue mutex
  while flipping `port->up` and calling `drv_ops.link_up()` / `link_down()`.

`port_tx_lock_all()` locks queues in ascending order (0 .. num_tx_q-1) and
`port_tx_unlock_all()` unlocks in descending order. Taking the whole set in
a fixed order is the mechanism that lets `port_up()`/`port_down()` exclude
all concurrent `port_tx()` callers while changing link state.

### Config mutex (`config_mutex`)

Intended to serialize configuration that programs the switch/endpoint
hardware. It is the physical port's mutex; logical-port code reaches it as
`port->phys->config_mutex`. Held by:

- `port_set_fp()` / `port_get_fp()`, `port_add_multi()` /
  `port_del_multi()`, `port_set_max_frame_size()`,
  `port_set_tx_idle_slope()` and `port_stats_get()` in `net_port.c`.
- Frame-preemption, QoS, VLAN, scheduled-traffic, PSFP, stream
  identification and NETC switch / ENETC EP driver paths
  (`qos.c`, `vlan.c`, `scheduled_traffic.c`, `psfp.c`,
  `stream_identification.c`, `net_port_netc_sw.c`, `net_port_enetc_ep.c`).

## Lock ordering

The two mutexes are never held nested: no path takes a TX queue mutex while
holding the config mutex, or the config mutex while holding a TX queue
mutex. Because they are always acquired independently, there is no deadlock
between them.

Within the per-queue TX mutex family there is a strict ordering. When more
than one queue mutex is needed, `port_tx_lock_all()` acquires them in
ascending queue index order (0 .. num_tx_q-1) and `port_tx_unlock_all()`
releases them in descending order. Single-queue callers (`port_tx()`,
`port_tx_cleanup_queue()`) only ever hold one queue mutex at a time.

## Design decisions (lock-free but safe)

### `port->up` and `port->tx_up`

`port->up` is written only in `port_up()` / `port_down()`, which run in the
net rx task under all TX queue mutexes. Its readers are safe without extra
locking:

- `port_rx()` and the rx-timer loop in `net_task.c` run in the *same* net
  rx task that writes `up`, so there is no concurrency.
- `port_tx()` reads `up` under the per-queue TX mutex, which the write path
  holds (via `port_tx_lock_all()`); this is the serialization the
  "protected by mutex" comment in `net_port.h` refers to.
- `port_status()` (control path, via `socket_port_status()`) reads `up`
  lock-free, but it only produces a status snapshot for which a momentarily
  stale value is acceptable.

`port->tx_up` is, by design, "only used by the net tx task"
(`port_tx_up()` / `port_tx_down()` and `net_tx_cleanup()`). Because it is
confined to a single task, it needs no lock. The two flags are the
message-passing pattern in action: each task keeps its own view of link
state, updated through the per-task `EVENT_PHY_UP` / `EVENT_PHY_DOWN`
events.

### RX statistics are updated without a lock

`stats[queue]` TX counters are updated under the queue mutex, while RX
counters in `port_rx()` are updated with no lock. This is deliberate: the
receive path for a given queue is single-threaded (the net rx task services
it), so there is no concurrent writer of the RX counters and no lock is
needed.

### `num_tx_q` is assigned without a lock

`num_tx_q` is the loop bound used by `port_tx_lock_all()` /
`port_tx_unlock_all()`, and it is written without a lock (in
`port_set_tx_queue_config()` and the driver init paths). This is safe
because those writes happen only at initialization, before the data path
and control path are active, and the value is then stable for the lifetime
of the port. The only caveat is that this "init-time only" invariant is
implicit: if a runtime path to change the queue count is ever added,
`num_tx_q` would be mutated while `port_tx()` and the "lock all" helpers
rely on it, which would create a lock/unlock-mismatch race. It is worth
capturing the assumption (a comment or an assert) so it is not silently
broken later.

