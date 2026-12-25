/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef LEGACY_IPEAK_H
#define LEGACY_IPEAK_H
/* No CX-IPEAK provider in 6.1. Port DT omits the 5.4 consumer; reject others. */
struct cx_ipeak_client;
static inline struct cx_ipeak_client *cx_ipeak_register(struct device_node *np,
		const char *property)
{
	return ERR_PTR(-EOPNOTSUPP);
}
static inline void cx_ipeak_unregister(struct cx_ipeak_client *client) {}
static inline int cx_ipeak_update(struct cx_ipeak_client *client, bool vote)
{
	return client ? -EOPNOTSUPP : 0;
}
#endif
