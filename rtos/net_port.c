/*
 * Copyright 2017-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 @file
 @brief RTOS specific Network service implementation
 @details
*/

#include "config.h"

#include "common/log.h"
#include "common/ptp.h"

#include "os/net.h"
#include "os/clock.h"

#include "genavb/error.h"

#include "clock.h"
#include "net_mdio.h"
#include "net_phy.h"
#include "net_port.h"
#include "net_port_enet.h"
#include "net_port_enet_qos.h"
#include "net_port_enetc_ep.h"
#include "net_port_netc_sw.h"
#include "net_rx.h"
#include "ptp.h"

struct net_port ports[CFG_PORTS] = {
#if CFG_PORTS > 0
	[0] = {
		.index = 0,
		.drv_type = BOARD_NET_PORT0_DRV_TYPE,
		.drv_index = BOARD_NET_PORT0_DRV_INDEX,
		.base = BOARD_NET_PORT0_DRV_BASE,
		.phy_index = BOARD_NET_PORT0_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT0_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT0_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT0_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT0_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT0_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT0_HW_CLOCK,
#else
		.hw_clock_id = 0,
#endif
		.timer_event = {
#ifdef BOARD_NET_PORT0_1588_TIMER_EVENT_CHANNEL
			.channel = BOARD_NET_PORT0_1588_TIMER_EVENT_CHANNEL,
#else
			.channel = -1,
#endif
		},
#ifdef BOARD_NET_PORT0_PRIORITY_TX_MAP
		.map = BOARD_NET_PORT0_PRIORITY_TX_MAP,
#else
		.map = {QOS_TRAFFIC_CLASS_MAX,},
#endif
	},
#endif
#if CFG_PORTS > 1
	[1] = {
		.index = 1,
		.drv_type = BOARD_NET_PORT1_DRV_TYPE,
		.drv_index = BOARD_NET_PORT1_DRV_INDEX,
		.base = BOARD_NET_PORT1_DRV_BASE,
		.phy_index = BOARD_NET_PORT1_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT1_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT1_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT1_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT1_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT1_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT1_HW_CLOCK,
#else
		.hw_clock_id = 1,
#endif
		.timer_event = {
#ifdef BOARD_NET_PORT1_1588_TIMER_EVENT_CHANNEL
			.channel = BOARD_NET_PORT1_1588_TIMER_EVENT_CHANNEL,
#else
			.channel = -1,
#endif
		},
	},
#endif
#if CFG_PORTS > 2
	[2] = {
		.index = 2,
		.drv_type = BOARD_NET_PORT2_DRV_TYPE,
		.drv_index = BOARD_NET_PORT2_DRV_INDEX,
		.base = BOARD_NET_PORT2_DRV_BASE,
		.phy_index = BOARD_NET_PORT2_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT2_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT2_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT2_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT2_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT2_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT2_HW_CLOCK,
#else
		.hw_clock_id = 2,
#endif
		.timer_event = {
			.channel = -1,
		},
	},
#endif
#if CFG_PORTS > 3
	[3] = {
		.index = 3,
		.drv_type = BOARD_NET_PORT3_DRV_TYPE,
		.drv_index = BOARD_NET_PORT3_DRV_INDEX,
		.base = BOARD_NET_PORT3_DRV_BASE,
		.phy_index = BOARD_NET_PORT3_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT3_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT3_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT3_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT3_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT3_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT3_HW_CLOCK,
#else
		.hw_clock_id = 3,
#endif
		.timer_event = {
			.channel = -1,
		},
	},
#endif
#if CFG_PORTS > 4
	[4] = {
		.index = 4,
		.drv_type = BOARD_NET_PORT4_DRV_TYPE,
		.drv_index = BOARD_NET_PORT4_DRV_INDEX,
		.base = BOARD_NET_PORT4_DRV_BASE,
		.phy_index = BOARD_NET_PORT4_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT4_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT4_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT4_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT4_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT4_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT4_HW_CLOCK,
#else
		.hw_clock_id = 4,
#endif
		.timer_event = {
			.channel = -1,
		},
	},
#endif
#if CFG_PORTS > 5
	[5] = {
		.index = 5,
		.drv_type = BOARD_NET_PORT5_DRV_TYPE,
		.drv_index = BOARD_NET_PORT5_DRV_INDEX,
		.base = BOARD_NET_PORT5_DRV_BASE,
		.phy_index = BOARD_NET_PORT5_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT5_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT5_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT5_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT5_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT5_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT5_HW_CLOCK,
#else
		.hw_clock_id = 5,
#endif
		.timer_event = {
			.channel = -1,
		},
	},
#endif
#if CFG_PORTS > 6
	[6] = {
		.index = 6,
		.drv_type = BOARD_NET_PORT6_DRV_TYPE,
		.drv_index = BOARD_NET_PORT6_DRV_INDEX,
		.base = BOARD_NET_PORT6_DRV_BASE,
		.phy_index = BOARD_NET_PORT6_PHY_INDEX,
		.mii_mode = BOARD_NET_PORT6_MII_MODE,
		.up = false,
#ifdef BOARD_NET_PORT6_TRAFFIC_CLASS_MAX
		.traffic_class_max = BOARD_NET_PORT6_TRAFFIC_CLASS_MAX,
		.sr_class_max = BOARD_NET_PORT6_SR_CLASS_MAX,
#endif
#ifdef BOARD_NET_PORT6_HW_CLOCK
		.hw_clock_id = BOARD_NET_PORT6_HW_CLOCK,
#else
		.hw_clock_id = 6,
#endif
		.timer_event = {
			.channel = -1,
		},
	},
#endif
};

static unsigned int port_tx_queue_prop_num(struct tx_queue_properties *cfg, unsigned int flag)
{
	unsigned int i, num = 0;

	for (i = 0; i < cfg->num_queues; i++)
		if (cfg->queue_prop[i] & flag)
			num++;

	return num;
}

unsigned int port_tx_queue_prop_num_cbs(struct tx_queue_properties *cfg)
{
	return port_tx_queue_prop_num(cfg, TX_QUEUE_FLAGS_CREDIT_SHAPER);
}

unsigned int port_tx_queue_prop_num_sp(struct tx_queue_properties *cfg)
{
	return port_tx_queue_prop_num(cfg, TX_QUEUE_FLAGS_STRICT_PRIORITY);
}

static int port_tx_queue_config_check(struct tx_queue_properties *cap,
				      struct tx_queue_properties *cfg)
{
	int i;

	if (cfg->num_queues > cap->num_queues)
		return -1;

	for (i = 0; i < cfg->num_queues; i++) {
		if (cfg->queue_prop[i] && !(cfg->queue_prop[i] & cap->queue_prop[i]))
			return -1;
	}

	return 0;
}

int port_set_tx_queue_config(struct net_port *port, struct tx_queue_properties *cfg)
{
	if (port_tx_queue_config_check(port->tx_q_cap, cfg) < 0) {
		os_log(LOG_ERR, "port(%u) invalid config\n", port->index);
		goto err;
	}

	if (port->drv_ops.set_tx_queue_config(port, cfg) < 0) {
		os_log(LOG_ERR, "port(%u) port_set_tx_queue_config() error \n", port->index);
		goto err;
	}

	port->num_tx_q = cfg->num_queues;

	return 0;

err:
	return -1;
}

int port_set_tx_idle_slope(struct net_port *port, uint64_t idle_slope, unsigned int queue)
{
	int rc = 0;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	if (port->drv_ops.set_tx_idle_slope(port, idle_slope, queue) < 0) {
		os_log(LOG_ERR, "port(%u) set_tx_idle_slope() error\n", port->index);
		rc = -1;
	}

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

int port_status(struct net_port *port, struct net_port_status *status)
{
	if (port->up) {
		status->up = true;
		phy_port_status(port->phy_index, status);
	} else {
		status->up = false;
		status->full_duplex = false;
		status->rate = 0;
	}

	return GENAVB_SUCCESS;
}

int port_add_multi(struct net_port *port, uint8_t *addr)
{
	int rc;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	rc = port->drv_ops.add_multi(port, addr);

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

int port_del_multi(struct net_port *port, uint8_t *addr)
{
	int rc;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	rc = port->drv_ops.del_multi(port, addr);

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

static inline void ptp_hdr_to_data(struct ptp_hdr *ptp, struct ptp_frame_data *ptp_data)
{
	if (ptp) {
		ptp_data->version = ptp->version_ptp;
		memcpy(&ptp_data->src_port_id, &ptp->source_port_id, sizeof(struct ptp_port_identity));
		ptp_data->sequence_id = ntohs(ptp->sequence_id);
		ptp_data->message_type = ptp->msg_type;
	} else {
		ptp_data->version = 0;
		memset(&ptp_data->src_port_id, 0, sizeof(struct ptp_port_identity));
		ptp_data->sequence_id = 0;
		ptp_data->message_type = 0;
	}
}

static inline void __port_rx(struct net_rx_ctx *net, struct net_port *port, struct net_rx_desc *desc,
									unsigned int index, uint64_t cycles, unsigned int queue)
{
	desc->ts64 = hw_clock_cycles_to_time(port->hw_clock, cycles) - port->rx_tstamp_latency;
	desc->ts = (uint32_t)desc->ts64;
	port->stats[queue].rx++;
	eth_rx(net, desc, &ports[index]);
}

unsigned int port_rx(struct net_rx_ctx *net, struct net_port *port, unsigned int n, unsigned int queue)
{
	uint32_t length;
	uint64_t cycles;
	struct net_rx_desc *desc;
	unsigned int read = 0;
	unsigned int port_index;
	int rc;

	if (!port->up)
		return 0;

	while (read < n) {
			if (port->drv_ops.read_frame_zero_copy) {
					rc = port->drv_ops.read_frame_zero_copy(port, &desc, &port_index, &cycles, queue);
					if (rc == 1)
						__port_rx(net, port, desc, port_index, cycles, queue);
					else if (rc < 0)
						port->stats[queue].rx_err++;
					else
						break;
			} else {
				rc = port->drv_ops.get_rx_frame_size(port, &length, queue);
				if (rc == 1) {
					desc = net_pool_rx_alloc(length);
					if (!desc) {
						port->stats[queue].rx_alloc_err++;
						break;

					}
					desc->len = length;

					if (!port->drv_ops.read_frame(port, (uint8_t *)desc + desc->l2_offset,
									  length, &port_index, &cycles, queue)) {
						__port_rx(net, port, desc, port_index, cycles, queue);
					} else {
						port->stats[queue].rx_err++;
						net_rx_free(desc);
					}
				} else if (rc < 0) {
					port->stats[queue].rx_err++;
					port->drv_ops.read_frame(port, NULL, 0, &port_index, NULL, queue);
				} else {
					break;
				}
		}

		read++;

		rtos_mutex_unlock(&net->mutex);
		/* Explicit preemption point, to allow socket synchronous receive */
		rtos_mutex_lock(&net->mutex, RTOS_WAIT_FOREVER);
	}

	return read;
}

static inline void port_tx_lock(struct net_port *port, unsigned int queue)
{
	rtos_mutex_lock(&port->mutex[queue], RTOS_WAIT_FOREVER);
}

static inline void port_tx_unlock(struct net_port *port, unsigned int queue)
{
	rtos_mutex_unlock(&port->mutex[queue]);
}

static void port_tx_lock_all(struct net_port *port)
{
	int i;

	for (i = 0; i < port->num_tx_q; i++)
		port_tx_lock(port, i);
}

static void port_tx_unlock_all(struct net_port *port)
{
	int i;

	for (i = port->num_tx_q - 1; i >= 0; i--)
		port_tx_unlock(port, i);
}

void port_tx_cleanup_queue(struct net_port *port, unsigned int queue)
{
	port_tx_lock(port, queue);
	port->drv_ops.tx_cleanup(port, queue);
	port_tx_unlock(port, queue);
}

void port_tx_cleanup(struct net_port *port)
{
	unsigned int queue;

	for (queue = 0; queue < port->num_tx_q; queue++) {
		port_tx_lock(port, queue);
		port->drv_ops.tx_cleanup(port, queue);
		port_tx_unlock(port, queue);
	}
}

int port_tx(struct net_port *port, struct net_tx_desc **desc, unsigned int n, unsigned int queue)
{
	int i = 0;

	port_tx_lock(port, queue);

	if (port->up) {

		port->stats[queue].tx += n;
		for (i = 0; i < n; i++) {
			if (port->drv_ops.send_frame(port, desc[i], queue) < 0) {
				port->stats[queue].tx_err += n - i;
				break;
			}
		}
	}

	port_tx_unlock(port, queue);

	return i;
}

void port_tx_up(struct net_port *port)
{
	port->tx_up = true;

	if (port->logical_port->is_bridge)
		return;

	port_qos_up(port);

	rtos_event_group_set(&port->event_group, PORT_TX_SUCCESS);
}

void port_tx_down(struct net_port *port)
{
	port->tx_up = false;

	if (port->logical_port->is_bridge)
		return;

	port_qos_down(port);

	rtos_event_group_set(&port->event_group, PORT_TX_SUCCESS);
}

void port_up(struct net_port *port)
{
	port_tx_lock_all(port);

	if (port->up)
		goto out;

	port->drv_ops.link_up(port);

	port->up = true;

	if (port->phy_index != -1)
		phy_get_ts_latency(port->phy_index, &port->rx_tstamp_latency, &port->tx_tstamp_latency);

out:
	port_tx_unlock_all(port);

	os_log(LOG_INFO, "port(%u) up, speed:%x, duplex:%x\n", port->index, port->phy_speed, port->phy_duplex);

	rtos_event_group_set(&port->event_group, PORT_SUCCESS);
}

int port_set_st_config(struct net_port *port, struct genavb_st_config *config)
{
	int rc;

	if (port->drv_ops.set_st_config)
		rc = port->drv_ops.set_st_config(port, config);
	else
		rc = -GENAVB_ERR_ST_NOT_SUPPORTED;

	return rc;
}

int port_get_st_config(struct net_port *port, genavb_st_config_type_t type,
		       struct genavb_st_config *config, unsigned int list_length)
{
	int rc;

	if (port->drv_ops.get_st_config)
		rc = port->drv_ops.get_st_config(port, type, config, list_length);
	else
		rc = -GENAVB_ERR_ST_NOT_SUPPORTED;

	return rc;
}

int port_st_set_max_sdu(struct net_port *port, struct genavb_st_max_sdu *queue_max_sdu, unsigned int n)
{
	int rc;

	if (port->drv_ops.st_set_max_sdu)
		rc = port->drv_ops.st_set_max_sdu(port, queue_max_sdu, n);
	else
		rc = -GENAVB_ERR_ST_MAX_SDU_NOT_SUPPORTED;

	return rc;
}

int port_st_get_max_sdu(struct net_port *port, struct genavb_st_max_sdu *queue_max_sdu)
{
	int rc;

	if (port->drv_ops.st_get_max_sdu)
		rc = port->drv_ops.st_get_max_sdu(port, queue_max_sdu);
	else
		rc = -GENAVB_ERR_ST_MAX_SDU_NOT_SUPPORTED;

	return rc;
}

unsigned int port_st_max_entries(struct net_port *port)
{
	unsigned int max_entries = 0;

	if (port->drv_ops.st_max_entries)
		max_entries = port->drv_ops.st_max_entries(port);

	return max_entries;
}

int port_set_fp(struct net_port *port, unsigned int type, struct genavb_fp_config *config)
{
	int rc;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	if (port->drv_ops.set_fp)
		rc = port->drv_ops.set_fp(port, type, config);
	else
		rc = -GENAVB_ERR_FP_NOT_SUPPORTED;

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

int port_get_fp(struct net_port *port, unsigned int type, struct genavb_fp_config *config)
{
	int rc;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	if (port->drv_ops.get_fp)
		rc = port->drv_ops.get_fp(port, type, config);
	else
		rc = -GENAVB_ERR_FP_NOT_SUPPORTED;

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

int port_set_max_frame_size(struct net_port *port, uint16_t size)
{
	int rc;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	if (port->drv_ops.set_max_frame_size)
		rc = port->drv_ops.set_max_frame_size(port, size);
	else
		rc = -GENAVB_ERR_NOT_SUPPORTED;

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

int port_stats_get_number(struct net_port *port)
{
	return port->drv_ops.stats_get_number(port);
}

int port_stats_get_strings(struct net_port *port, const char **buf, unsigned int buf_len)
{
	return port->drv_ops.stats_get_strings(port, buf, buf_len);
}

int port_stats_get(struct net_port *port, uint64_t *buf, unsigned int buf_len)
{
	int rc;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	rc = port->drv_ops.stats_get(port, buf, buf_len);

	rtos_mutex_unlock(&port->config_mutex);

	return rc;
}

/* Unlocked variant, the caller must hold port->config_mutex. */
unsigned int __port_priority_to_traffic_class(struct net_port *port, uint8_t priority)
{
	return port->map[priority & 0x7U];
}

unsigned int port_priority_to_traffic_class(struct net_port *port, uint8_t priority)
{
	unsigned int tclass;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	tclass = __port_priority_to_traffic_class(port, priority);

	rtos_mutex_unlock(&port->config_mutex);

	return tclass;
}

int port_set_priority_to_traffic_class_map(struct net_port *port, const uint8_t *map)
{
	int i, rc = GENAVB_SUCCESS;

	if (!map)
		goto err;

	for (i = 0; i < QOS_PRIORITY_MAX; i++)
		if (map[i] >= port->traffic_class_max)
			goto err;

	rtos_mutex_lock(&port->config_mutex, RTOS_WAIT_FOREVER);

	memcpy(port->map, map, sizeof(port->map));

	rtos_mutex_unlock(&port->config_mutex);

	return rc;

err:
	return -GENAVB_ERR_INVALID;
}

__init static void port_set_priority_to_traffic_class_map_default(struct net_port *port)
{
	const uint8_t *map;

	map = priority_to_traffic_class_map(port->traffic_class_max, port->sr_class_max);

	port_set_priority_to_traffic_class_map(port, map);
}

void port_down(struct net_port *port)
{
	port_tx_lock_all(port);

	if (!port->up)
		goto out;

	port->drv_ops.link_down(port);

	port->up = false;

out:
	port_tx_unlock_all(port);

	os_log(LOG_INFO, "port(%u) down\n", port->index);

	rtos_event_group_set(&port->event_group, PORT_SUCCESS);
}

static void port_phy_callback(void *data, unsigned int type, unsigned int speed, unsigned int duplex)
{
	struct net_port *port = data;
	struct event e;

	port->phy_speed = speed;
	port->phy_duplex = duplex;

	e.type = type;
	e.data = port;

	if (type == EVENT_PHY_DOWN) {
		/* Stop software tx first */
		rtos_mqueue_send(&net_tx_ctx.queue, &e, RTOS_MS_TO_TICKS(10));
		rtos_event_group_wait(&port->event_group, PORT_TX_SUCCESS, true, RTOS_MS_TO_TICKS(10));

		/* Stop driver rx/tx and flush software tx */
		rtos_mqueue_send(&net_rx_ctx.queue, &e, RTOS_MS_TO_TICKS(10));
		rtos_event_group_wait(&port->event_group, PORT_SUCCESS, true, RTOS_MS_TO_TICKS(10));
	} else {
		rtos_mqueue_send(&net_rx_ctx.queue, &e, RTOS_MS_TO_TICKS(10));
		rtos_event_group_wait(&port->event_group, PORT_SUCCESS, true, RTOS_MS_TO_TICKS(10));

		rtos_mqueue_send(&net_tx_ctx.queue, &e, RTOS_MS_TO_TICKS(10));
		rtos_event_group_wait(&port->event_group, PORT_TX_SUCCESS, true, RTOS_MS_TO_TICKS(10));
	}
}

__init static int net_port_map_traffic_class_to_hw_queues(struct net_port *port)
{
	struct tx_queue_properties *tx_q_cap = port->tx_q_cap;
	unsigned int tc_num[CFG_TRAFFIC_CLASS_MAX] = {0, };
	struct tx_queue_properties tx_q_cfg;
	struct net_tc *tc;
	int i, j;

	os_log(LOG_INFO, "port(%u) num tc: %u, num sr: %u, num hw queues: %u\n",
	       port->index, port->traffic_class_max, port->sr_class_max, tx_q_cap->num_queues);

	/*
	 * Try to assign each traffic class to a dedicated hardware queue, starting with higher
	 * priority traffic classes. When not possible, assign to same hardware queue.
	 * Traffic classes mapped to dedicated hardware queue can use hardware packet scheduling.
	 * SR traffic classes always use software scheduling, but can use hardware CBS when mapped
	 * to a dedicated hardware queue (that supports CBS).
	 */

	if (tx_q_cap->num_queues > port->traffic_class_max)
		tx_q_cfg.num_queues = port->traffic_class_max;
	else
		tx_q_cfg.num_queues = tx_q_cap->num_queues;

	/* Assign traffic classes to hardware queues, top to bottom */
	/* Lower traffic classes may be assigned to same hardware queue */
	for (i = port->traffic_class_max - 1, j = tx_q_cfg.num_queues - 1; i >= 0; i--) {
		tc = &port->tc[i];

		tc->hw_queue_id = j;
		tc->flags = 0;

		tx_q_cfg.queue_prop[j] = tx_q_cap->queue_prop[j];

		/* Track number of traffic classes assigned to an hardware queue */
		tc_num[j]++;

		if (j > 0)
			j--;
	}

	for (j = 0; j < port->sr_class_max; j++) {

		i = port_priority_to_traffic_class(port, sr_prio_pcp(j));
		if (i < 0)
			goto err;

		tc = &port->tc[i];
		tc->flags |= TC_FLAGS_SR;
	}

	for (i = 0; i < port->traffic_class_max; i++) {
		tc = &port->tc[i];

		/* Check if traffic class has a dedicated hardware queue */
		if (tc_num[tc->hw_queue_id] == 1)
			tc->flags |= TC_FLAGS_HW_SP;

		if (tc->flags & TC_FLAGS_SR) {
			if ((tc->flags & TC_FLAGS_HW_SP) && (tx_q_cfg.queue_prop[tc->hw_queue_id] & TX_QUEUE_FLAGS_CREDIT_SHAPER))
				tc->flags |= TC_FLAGS_HW_CBS;
			else
				tx_q_cfg.queue_prop[tc->hw_queue_id] &= ~TX_QUEUE_FLAGS_CREDIT_SHAPER;

			/* Sr classes are always scheduled in software */
			tc->flags &= ~TC_FLAGS_HW_SP;
		} else {
			tx_q_cfg.queue_prop[tc->hw_queue_id] &= ~TX_QUEUE_FLAGS_CREDIT_SHAPER;
		}
	}

	if (port_set_tx_queue_config(port, &tx_q_cfg) < 0) {
		os_log(LOG_ERR, "port_set_tx_queue_config() error\n");
		goto err;
	}

	for (i = 0; i < port->traffic_class_max; i++) {
		tc = &port->tc[i];

#if !defined(CONFIG_GENAVB_TSN_QOS)
		if (!(tc->flags & TC_FLAGS_HW_SP))
			os_log(LOG_INFO, "tc(%u) disabled, requires CONFIG_GENAVB_TSN_QOS enabled\n", i);
#endif

		os_log(LOG_INFO, "tc(%u)->hw_queue_id: %u, flags: %x, hw queue prop: %x\n",
		       i, tc->hw_queue_id, tc->flags, tx_q_cfg.queue_prop[tc->hw_queue_id]);
	}

	return 0;

err:
	return -1;
}

__exit static void __port_pre_exit(struct net_port *port)
{
	if (port->phy_index != -1)
		phy_disconnect(port->phy_index);

	if (port->drv_ops.pre_exit)
		port->drv_ops.pre_exit(port);
}

__init static int __port_post_init(struct net_port *port)
{
	port->hw_clock = hw_clock_get(clock_to_hw_clock(port->clock[PORT_CLOCK_LOCAL]));
	if (!port->hw_clock)
		goto err_clock;

	if (port->drv_ops.post_init) {
		if (port->drv_ops.post_init(port) < 0)
			goto err_init;
	}

	if (port->phy_index != -1) {
		if (phy_connect(port->phy_index, &port_phy_callback, port) < 0) {
			os_log(LOG_ERR, "port(%u) phy connect failed\n", port->index);
			goto err_connect;
		}
	} else {
		/* Phy less MAC support */
		port_phy_callback(port, EVENT_PHY_UP, port->phy_speed, port->phy_duplex);
	}

	/* Actual MAC setup is done on phy up (polled from net rx task) */

	return 0;

err_connect:
	__port_pre_exit(port);

err_init:
err_clock:
	return -1;
}

__init int port_post_init(void)
{
	int i, j;

	for (i = 0; i < CFG_PORTS; i++)
		if (__port_post_init(&ports[i]) < 0) {
			os_log(LOG_ERR, "__port_post_init() port(%u) failed\n",
			       ports[i].index);
			goto err;
		}

	return 0;

err:
	for (j = 0; j < i; j++)
		__port_pre_exit(&ports[j]);

	return -1;
}

__exit void port_pre_exit(void)
{
	int i;

	for (i = 0; i < CFG_PORTS; i++)
		__port_pre_exit(&ports[i]);
}

__init static int __port_init(struct net_port *port)
{
	int i;

	switch (port->drv_type) {
	case ENET_t:
	case ENET_1G_t:
		port->drv_ops.init = &enet_init;
		break;

	case ENET_QOS_t:
		port->drv_ops.init = &enet_qos_init;
		break;

	case ENETC_1G_t:
	case ENETC_PSEUDO_1G_t:
		port->drv_ops.init = &enetc_ep_init;
		break;

	case NETC_SW_t:
		port->drv_ops.init = &netc_sw_port_init;
		break;

	default:
		os_log(LOG_ERR, "port(%u) invalid driver type: %u\n", port->index, port->drv_type);
		goto err_type;
		break;
	}

	if (BOARD_NetPort_Get_MAC(port->logical_port->id, port->mac_addr) < 0) {
		os_log(LOG_ERR, "port(%u) get MAC failed\n", port->index);
		goto err_get_mac;
	}

	memset(&port->stats, 0, sizeof(port->stats));

	if (rtos_mutex_init(&port->config_mutex) < 0) {
		os_log(LOG_ERR, "rtos_mutex_init() port(%u) failed\n", port->index);
		goto err_semaphore_create;
	}

	for (i = 0; i < MAX_QUEUES; i++) {
		if (rtos_mutex_init(&port->mutex[i]) < 0) {
			os_log(LOG_ERR, "rtos_mutex_init() port(%u) failed\n", port->index);
			goto err_semaphore_create;
		}
	}

	if (rtos_event_group_init(&port->event_group) < 0) {
		os_log(LOG_ERR, "rtos_event_group_init() port(%u) failed\n", port->index);
		goto err_group_create;
	}

	port->up = false;
	port->tx_up = false;

	/* Default traffic class, sr class configuration */
	if (!port->traffic_class_max) {
		if (port->logical_port->is_bridge) {
			port->traffic_class_max = QOS_TRAFFIC_CLASS_MAX;
			port->sr_class_max = QOS_SR_CLASS_MAX;
		} else {
			port->traffic_class_max = CFG_TRAFFIC_CLASS_MAX;
			port->sr_class_max = CFG_SR_CLASS_MAX;
		}
	}

	if (port->index || (port->map[0] == QOS_TRAFFIC_CLASS_MAX))
		port_set_priority_to_traffic_class_map_default(port);

	port->clock[PORT_CLOCK_GPTP_0] = logical_port_to_gptp_clock(port->logical_port->id, 0);
	port->clock[PORT_CLOCK_GPTP_1] = logical_port_to_gptp_clock(port->logical_port->id, 1);
	port->clock[PORT_CLOCK_LOCAL] = logical_port_to_local_clock(port->logical_port->id);
	port->clock_st_psfp = port->clock[PORT_CLOCK_GPTP_0];

	/* Default mapping of clocks to hardware clocks */
	/* Individual drivers may override it in the driver specific port init function */
	clock_to_hw_clock_set(port->clock[PORT_CLOCK_LOCAL], HW_CLOCK_PORT_BASE + port->hw_clock_id);
	clock_to_hw_clock_set(port->clock[PORT_CLOCK_GPTP_0], HW_CLOCK_PORT_BASE + port->hw_clock_id);
	clock_to_hw_clock_set(port->clock[PORT_CLOCK_GPTP_1], HW_CLOCK_PORT_BASE + port->hw_clock_id);

	if (port->drv_ops.init(port) < 0) {
		os_log(LOG_ERR, "port drv_ops->init() port(%u) failed\n", port->index);
		goto err_drv_init;
	}

	if (!port->logical_port->is_bridge) {
		if (net_port_map_traffic_class_to_hw_queues(port) < 0) {
			os_log(LOG_ERR, "net_port_map_traffic_class_to_hw_queues() port(%u) failed\n", port->index);
			goto err_drv_init;
		}
	}

	os_log(LOG_INIT, "port(%u, %p): mac_addr(%02x:%02x:%02x:%02x:%02x:%02x)\n",
		port->index, port, port->mac_addr[0], port->mac_addr[1], port->mac_addr[2],
		port->mac_addr[3], port->mac_addr[4], port->mac_addr[5]);

	return 0;

err_drv_init:
err_group_create:
err_semaphore_create:
err_get_mac:
err_type:
	return -1;
}

__exit static void __port_exit(struct net_port *port)
{
	port->drv_ops.exit(port);
}

__init int port_init(void)
{
	int i, j;

	logical_port_init();
	phy_init();

	for (i = 0; i < CFG_PORTS; i++)
		if (__port_init(&ports[i]) < 0) {
			os_log(LOG_ERR, "__port_init() port(%u) failed\n",
			       ports[i].index);
			goto err;
		}

	mdio_init();

	return 0;

err:
	for (j = 0; j < i; j++)
		__port_exit(&ports[j]);

	return -1;
}

__exit void port_exit(void)
{
	int i;

	mdio_exit();

	for (i = 0; i < CFG_PORTS; i++)
		__port_exit(&ports[i]);

	phy_exit();
}
